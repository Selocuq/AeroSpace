#!/usr/bin/env python3
"""
AeroSpace — Live Interactive Web Dashboard, Serial Controller & CSV Logger
(Sifir harici bagimlilik: sadece Python standart kutuphanesi + plot_csv.py)

Kullanim:
    python3 tools/dashboard.py
    python3 tools/dashboard.py --port /dev/ttyUSB0 --http-port 8765
"""

import argparse
import collections
import datetime
import http.server
import json
import os
import re
import select
import socketserver
import sys
import termios
import threading
import time
import urllib.parse

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
LOG_DIR = os.path.abspath(os.path.join(SCRIPT_DIR, "..", "data", "trials"))
META_PATH = os.path.join(LOG_DIR, "trials_meta.json")
UI_PATH = os.path.join(SCRIPT_DIR, "dashboard_ui.html")
sys.path.insert(0, SCRIPT_DIR)

from plot_csv import generate_plot

CSV_HEADER = [
    "wall_time", "ms", "mode", "state", "mq_raw", "mq_avg",
    "baseline", "delta", "temp_c", "hum_pct", "vent_sec", "vent_drop_pct", "muted",
    "rs_ratio", "eco2_ppm"
]

DEFAULT_LOCATIONS = ["YurtZeminOda", "AcikHava-Bahce", "Koridor", "FuarSalonu"]
DEFAULT_SETUPS = ["FullSistem-YildizToprak", "FullSistem-OrtakToprak", "SadeceMQ135"]
VENT_LABELS = {
    "Kapali": "Kapalı",
    "Havalandiriliyor": "Havalandırılıyor",
    "Havalandirildi": "Havalandırıldı",
    "AcikHava": "Açık Hava",
}

_TR_MAP = str.maketrans("çğıöşüÇĞİÖŞÜ", "cgiosuCGIOSU")


def _safe_slug(text, fallback="item"):
    s = (text or "").translate(_TR_MAP)
    s = re.sub(r"[^A-Za-z0-9\-_]+", "-", s).strip("-_")
    return s or fallback


def _calc_fallback_ratio_eco2(mq_avg, baseline):
    def norm_rs(adc):
        adc = max(1, min(1022, adc))
        return (1023.0 / float(adc)) - 1.0
    r_base = norm_rs(baseline)
    ratio = norm_rs(mq_avg) / r_base if r_base > 0.001 else 1.0
    ratio = max(0.05, min(3.0, ratio))
    eco2 = int(round(max(300.0, min(9999.0, 420.0 * (ratio ** -2.769)))))
    return ratio, eco2


def load_meta():
    if not os.path.isfile(META_PATH):
        return {}
    try:
        with open(META_PATH, "r", encoding="utf-8") as f:
            data = json.load(f)
        return data if isinstance(data, dict) else {}
    except (OSError, json.JSONDecodeError):
        return {}


def save_meta(meta):
    os.makedirs(LOG_DIR, exist_ok=True)
    tmp_path = META_PATH + ".tmp"
    with open(tmp_path, "w", encoding="utf-8") as f:
        json.dump(meta, f, ensure_ascii=False, indent=2)
    os.replace(tmp_path, META_PATH)


def next_trial_id():
    os.makedirs(LOG_DIR, exist_ok=True)
    max_n = 0
    pat = re.compile(r"^E(\d+)_", re.IGNORECASE)
    for fname in os.listdir(LOG_DIR):
        m = pat.match(fname)
        if m:
            max_n = max(max_n, int(m.group(1)))
    meta = load_meta()
    for info in meta.values():
        tid = str(info.get("id", ""))
        m2 = re.match(r"^E(\d+)$", tid, re.IGNORECASE)
        if m2:
            max_n = max(max_n, int(m2.group(1)))
    return f"E{max_n + 1:02d}"


def get_presets():
    meta = load_meta()
    locs = list(DEFAULT_LOCATIONS)
    setups = list(DEFAULT_SETUPS)
    notes = []
    # En son eklenenlerden geriye dogru
    for info in reversed(list(meta.values())):
        loc = (info.get("location") or "").strip()
        if loc and loc not in locs:
            locs.append(loc)
        setup = (info.get("setup") or "").strip()
        if setup and setup not in setups:
            setups.append(setup)
        note = (info.get("notes") or "").strip()
        if note and note not in notes:
            notes.append(note)
    return {"locations": locs[:15], "setups": setups[:10], "notes": notes[:12]}


class SerialBridge:
    def __init__(self, port="/dev/ttyUSB0", baud=9600):
        self.port = port
        self.baud = baud
        self.fd = None
        self.connected = False
        self.last_error = ""
        self.lock = threading.Lock()
        self.history = collections.deque(maxlen=600)
        self.console = collections.deque(maxlen=60)
        self.latest = None

        # CSV kayit durumu
        self.recording = False
        self.rec_file = None
        self.rec_path = None
        self.rec_rows = 0
        self.rec_start_ts = None
        self.rec_target_sec = 0
        self.rec_auto_plot = True
        self.rec_meta = None
        self.last_csv_path = None
        self.last_plot_path = None

        # Guncel bilinen Rs/Rs_baz esik oranlari (grafik cizgileri icin)
        self.warn_ratio = 0.73
        self.crit_ratio = 0.57

        self._stop = False
        self._thread = threading.Thread(target=self._run, daemon=True)

    def start(self):
        os.makedirs(LOG_DIR, exist_ok=True)
        self._thread.start()

    def stop(self):
        self._stop = True
        self.stop_recording(auto_reason="shutdown")
        self._close_port()

    def _open_port(self):
        fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        attrs = termios.tcgetattr(fd)
        baud_const = getattr(termios, f"B{self.baud}", termios.B9600)
        attrs[4] = attrs[5] = baud_const
        attrs[0] = 0
        attrs[1] = 0
        attrs[2] = (attrs[2] & ~termios.CSIZE) | termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        return fd

    def _close_port(self):
        with self.lock:
            if self.fd is not None:
                try:
                    os.close(self.fd)
                except OSError:
                    pass
                self.fd = None
            self.connected = False

    def send_command(self, cmd):
        cmd = cmd.strip()
        if not cmd:
            return False, "Bos komut"
        with self.lock:
            if not self.connected or self.fd is None:
                return False, "Arduino bagli degil"
            try:
                os.write(self.fd, (cmd + "\n").encode("utf-8"))
                ts = datetime.datetime.now().strftime("%H:%M:%S")
                self.console.append(f"[{ts}] >> {cmd}")
                # Lokal esik takibi
                up = cmd.upper()
                if up.startswith("WARN "):
                    try:
                        v = float(up.split()[1])
                        if 0.30 <= v <= 0.95:
                            self.warn_ratio = v
                    except (ValueError, IndexError):
                        pass
                elif up.startswith("CRIT "):
                    try:
                        v = float(up.split()[1])
                        if 0.20 <= v <= 0.90:
                            self.crit_ratio = v
                    except (ValueError, IndexError):
                        pass
                elif up == "RESET":
                    self.warn_ratio = 0.73
                    self.crit_ratio = 0.57
                return True, "Gonderildi"
            except OSError as e:
                return False, str(e)

    def start_recording(self, opts=None):
        opts = opts or {}
        now = datetime.datetime.now()
        stamp = now.strftime("%Y%m%d_%H%M")

        trial_id = _safe_slug(opts.get("trial_id") or next_trial_id(), next_trial_id())
        location = (opts.get("location") or "YurtZeminOda").strip()
        ventilation = (opts.get("ventilation") or "Kapali").strip()
        ventilation_label = (opts.get("ventilation_label") or VENT_LABELS.get(ventilation, ventilation)).strip()
        setup = (opts.get("setup") or "FullSistem-YildizToprak").strip()
        notes = (opts.get("notes") or "").strip()

        try:
            target_sec = max(0, int(opts.get("target_sec") or 0))
        except (ValueError, TypeError):
            target_sec = 0
        auto_plot = bool(opts.get("auto_plot", True))

        safe_loc = _safe_slug(location, "Oda")
        safe_vent = _safe_slug(ventilation, "Durum")
        base_name = f"{trial_id}_{safe_loc}_{safe_vent}_{stamp}"
        path = os.path.join(LOG_DIR, base_name + ".csv")
        if os.path.exists(path):
            path = os.path.join(LOG_DIR, f"{base_name}_{now.strftime('%S')}.csv")
        fname = os.path.basename(path)

        with self.lock:
            if self.rec_file is not None:
                try:
                    self.rec_file.close()
                except OSError:
                    pass
            self.rec_file = open(path, "w", encoding="utf-8", buffering=1)
            self.rec_file.write(",".join(CSV_HEADER) + "\n")
            self.rec_path = path
            self.last_csv_path = path
            self.rec_rows = 0
            self.rec_start_ts = time.time()
            self.rec_target_sec = target_sec
            self.rec_auto_plot = auto_plot
            self.recording = True
            self.rec_meta = {
                "id": trial_id,
                "location": location,
                "ventilation": ventilation,
                "ventilation_label": ventilation_label,
                "setup": setup,
                "notes": notes,
                "timestamp": now.isoformat(timespec="seconds"),
                "target_sec": target_sec,
                "rows": 0,
            }
            meta = load_meta()
            meta[fname] = self.rec_meta
            save_meta(meta)
            ts = now.strftime("%H:%M:%S")
            dur_str = f" (hedef {target_sec} sn)" if target_sec > 0 else ""
            self.console.append(f"[{ts}] [REC] Basladi: {fname}{dur_str}")
        return path

    def stop_recording(self, auto_reason=None):
        plot_name = None
        should_plot = False
        csv_path = None
        rows = 0
        warn_r = self.warn_ratio
        crit_r = self.crit_ratio

        with self.lock:
            csv_path = self.rec_path
            rows = self.rec_rows
            elapsed = int(round(time.time() - self.rec_start_ts)) if self.rec_start_ts else 0
            should_plot = self.recording and self.rec_auto_plot and csv_path is not None and rows >= 2
            if self.rec_file is not None:
                try:
                    self.rec_file.close()
                except OSError:
                    pass
                self.rec_file = None
            if self.recording:
                fname = os.path.basename(csv_path) if csv_path else ""
                if fname:
                    meta = load_meta()
                    if fname in meta:
                        meta[fname]["rows"] = rows
                        meta[fname]["duration_sec"] = elapsed
                        save_meta(meta)
                ts = datetime.datetime.now().strftime("%H:%M:%S")
                why = " [hedef süre doldu]" if auto_reason == "target_reached" else ""
                self.console.append(f"[{ts}] [REC] Durdu{why} ({rows} satir, {elapsed} sn)")
            self.recording = False
            self.rec_path = None
            self.rec_start_ts = None
            self.rec_target_sec = 0
            self.rec_meta = None

        if should_plot:
            try:
                out = generate_plot(csv_path, warn_ratio=warn_r, crit_ratio=crit_r, force_ratio=False)
                plot_name = os.path.basename(out)
                with self.lock:
                    self.last_plot_path = out
                    ts = datetime.datetime.now().strftime("%H:%M:%S")
                    self.console.append(f"[{ts}] [PNG] Otomatik olusturuldu: {plot_name}")
            except Exception as e:
                with self.lock:
                    ts = datetime.datetime.now().strftime("%H:%M:%S")
                    self.console.append(f"[{ts}] [PNG] Hata: {e}")

        return csv_path, plot_name

    def _check_auto_stop(self):
        hit = False
        with self.lock:
            if self.recording and self.rec_target_sec > 0 and self.rec_start_ts:
                if (time.time() - self.rec_start_ts) >= self.rec_target_sec:
                    hit = True
        if hit:
            self.stop_recording(auto_reason="target_reached")

    def _handle_line(self, line):
        line = line.strip()
        if not line:
            return
        ts = datetime.datetime.now().strftime("%H:%M:%S")

        if line.startswith("#") or line.startswith("ms,"):
            with self.lock:
                self.console.append(f"[{ts}] {line}")
            return

        parts = line.split(",")
        if len(parts) < 12:
            with self.lock:
                self.console.append(f"[{ts}] {line}")
            return

        try:
            temp_val = None if parts[7] in ("NAN", "nan", "") else float(parts[7])
            hum_val = None if parts[8] in ("NAN", "nan", "") else float(parts[8])
            mq_avg = int(parts[4])
            baseline = int(parts[5])
            if len(parts) >= 14:
                rs_ratio = float(parts[12])
                eco2_ppm = int(round(float(parts[13])))
            else:
                rs_ratio, eco2_ppm = _calc_fallback_ratio_eco2(mq_avg, baseline)
            sample = {
                "wall_time": datetime.datetime.now().isoformat(timespec="seconds"),
                "time_str": ts,
                "ms": int(parts[0]),
                "mode": parts[1],
                "state": parts[2],
                "mq_raw": int(parts[3]),
                "mq_avg": mq_avg,
                "baseline": baseline,
                "delta": int(parts[6]),
                "temp_c": temp_val,
                "hum_pct": hum_val,
                "vent_sec": int(parts[9]),
                "vent_drop_pct": int(parts[10]),
                "muted": int(parts[11]),
                "rs_ratio": rs_ratio,
                "eco2_ppm": eco2_ppm,
            }
        except ValueError:
            return

        with self.lock:
            self.latest = sample
            self.history.append(sample)
            if self.recording and self.rec_file is not None:
                row = [
                    sample["wall_time"], str(sample["ms"]), sample["mode"], sample["state"],
                    str(sample["mq_raw"]), str(sample["mq_avg"]), str(sample["baseline"]),
                    str(sample["delta"]),
                    "NAN" if temp_val is None else f"{temp_val:.1f}",
                    "NAN" if hum_val is None else f"{hum_val:.1f}",
                    str(sample["vent_sec"]), str(sample["vent_drop_pct"]), str(sample["muted"]),
                    f"{sample['rs_ratio']:.3f}", str(sample["eco2_ppm"])
                ]
                self.rec_file.write(",".join(row) + "\n")
                self.rec_rows += 1

    def _run(self):
        buf = b""
        while not self._stop:
            self._check_auto_stop()
            if not self.connected:
                try:
                    fd = self._open_port()
                    with self.lock:
                        self.fd = fd
                        self.connected = True
                        self.last_error = ""
                        ts = datetime.datetime.now().strftime("%H:%M:%S")
                        self.console.append(f"[{ts}] [USB] Baglandi: {self.port}")
                    buf = b""
                except OSError as e:
                    with self.lock:
                        self.last_error = str(e)
                    time.sleep(1.0)
                    continue

            try:
                r, _, _ = select.select([self.fd], [], [], 0.5)
                if r:
                    chunk = os.read(self.fd, 512)
                    if not chunk:
                        raise OSError("Seri port kapandi")
                    buf += chunk
                    while b"\n" in buf:
                        raw_line, buf = buf.split(b"\n", 1)
                        self._handle_line(raw_line.decode("utf-8", errors="ignore"))
            except OSError as e:
                with self.lock:
                    self.last_error = str(e)
                    ts = datetime.datetime.now().strftime("%H:%M:%S")
                    self.console.append(f"[{ts}] [USB] Baglanti kesildi: {e}")
                self._close_port()
                time.sleep(1.5)

    def get_state(self):
        self._check_auto_stop()
        with self.lock:
            csv_files = sorted(
                [f for f in os.listdir(LOG_DIR) if f.endswith(".csv")],
                reverse=True
            )[:25]
            elapsed = int(time.time() - self.rec_start_ts) if (self.recording and self.rec_start_ts) else 0
            return {
                "connected": self.connected,
                "port": self.port,
                "error": self.last_error,
                "latest": self.latest,
                "history": list(self.history)[-180:],
                "console": list(self.console)[-30:],
                "recording": self.recording,
                "rec_file": os.path.basename(self.rec_path) if self.rec_path else None,
                "rec_rows": self.rec_rows,
                "rec_elapsed_sec": elapsed,
                "rec_target_sec": self.rec_target_sec,
                "rec_auto_plot": self.rec_auto_plot,
                "rec_meta": self.rec_meta,
                "last_csv": os.path.basename(self.last_csv_path) if self.last_csv_path else (csv_files[0] if csv_files else None),
                "last_plot": os.path.basename(self.last_plot_path) if self.last_plot_path else None,
                "csv_files": csv_files,
                "next_id": next_trial_id(),
                "presets": get_presets(),
                "warn_ratio": self.warn_ratio,
                "crit_ratio": self.crit_ratio,
            }


BRIDGE = None


class DashboardHandler(http.server.BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return  # Terminali temiz tut

    def _send_json(self, obj, code=200):
        data = json.dumps(obj).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def _read_json(self):
        length = int(self.headers.get("Content-Length", "0") or 0)
        if length <= 0:
            return {}
        raw = self.rfile.read(length)
        try:
            return json.loads(raw.decode("utf-8"))
        except json.JSONDecodeError:
            return {}

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path in ("/", "/index.html"):
            with open(UI_PATH, "rb") as f:
                data = f.read()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        elif parsed.path == "/api/state":
            self._send_json(BRIDGE.get_state())
        elif parsed.path.startswith("/logs/"):
            fname = os.path.basename(urllib.parse.unquote(parsed.path[6:]))
            fpath = os.path.join(LOG_DIR, fname)
            if not os.path.isfile(fpath):
                self.send_error(404)
                return
            ctype = "image/png" if fname.endswith(".png") else "text/csv; charset=utf-8"
            with open(fpath, "rb") as f:
                data = f.read()
            self.send_response(200)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        else:
            self.send_error(404)

    def do_POST(self):
        parsed = urllib.parse.urlparse(self.path)
        body = self._read_json()

        if parsed.path == "/api/cmd":
            ok, msg = BRIDGE.send_command(body.get("cmd", ""))
            self._send_json({"ok": ok, "message": msg}, 200 if ok else 400)

        elif parsed.path == "/api/record/start":
            path = BRIDGE.start_recording(body)
            self._send_json({"ok": True, "file": os.path.basename(path)})

        elif parsed.path == "/api/record/stop":
            path, plot_name = BRIDGE.stop_recording()
            self._send_json({
                "ok": True,
                "file": os.path.basename(path) if path else None,
                "plot": plot_name,
            })

        elif parsed.path == "/api/plot":
            fname = body.get("file") or BRIDGE.get_state().get("last_csv")
            if not fname:
                self._send_json({"ok": False, "message": "Henuz CSV kaydi yok!"}, 400)
                return
            csv_path = os.path.join(LOG_DIR, os.path.basename(fname))
            if not os.path.isfile(csv_path):
                self._send_json({"ok": False, "message": "CSV dosyasi bulunamadi."}, 404)
                return
            try:
                title = body.get("title") or None
                out = generate_plot(
                    csv_path, title=title,
                    warn_ratio=BRIDGE.warn_ratio, crit_ratio=BRIDGE.crit_ratio,
                    force_ratio=False
                )
                with BRIDGE.lock:
                    BRIDGE.last_plot_path = out
                self._send_json({"ok": True, "plot": os.path.basename(out)})
            except Exception as e:
                self._send_json({"ok": False, "message": str(e)}, 400)
        else:
            self.send_error(404)


class ReusableTCPServer(socketserver.ThreadingMixIn, socketserver.TCPServer):
    allow_reuse_address = True


def main():
    global BRIDGE
    parser = argparse.ArgumentParser(description="AeroSpace Live Dashboard & CSV Logger")
    parser.add_argument("--port", default="/dev/ttyUSB0", help="Arduino seri portu (varsayilan /dev/ttyUSB0)")
    parser.add_argument("--baud", type=int, default=9600, help="Baud rate (varsayilan 9600)")
    parser.add_argument("--http-port", type=int, default=8765, help="Web arayuz portu (varsayilan 8765)")
    args = parser.parse_args()

    BRIDGE = SerialBridge(port=args.port, baud=args.baud)
    BRIDGE.start()

    print("============================================================")
    print(f"  AeroSpace Live Dashboard: http://localhost:{args.http_port}")
    print(f"  Arduino Port: {args.port} ({args.baud} baud)")
    print(f"  CSV & PNG Kayit Klasoru: {LOG_DIR}")
    print("  Durdurmak icin Ctrl+C")
    print("============================================================")

    server = ReusableTCPServer(("127.0.0.1", args.http_port), DashboardHandler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nKapatiliyor...")
    finally:
        BRIDGE.stop()
        server.server_close()


if __name__ == "__main__":
    main()
