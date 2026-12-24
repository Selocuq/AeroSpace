#!/usr/bin/env python3
"""
AeroSpace — Poster-Quality (300 DPI) CSV Time-Series Plotter

Kullanim:
    python3 tools/plot_csv.py data/trials/deney.csv
    python3 tools/plot_csv.py data/trials/deney.csv --title "Test B - Dorm Room 1"
"""

import argparse
import csv
import datetime
import json
import os
import sys

os.environ.setdefault("MPLCONFIGDIR", "/tmp/matplotlib-aerospace")

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


def ratio_to_adc(base, ratio):
    b = max(1.0, min(1022.0, float(base)))
    r_base = (1023.0 / b) - 1.0
    adc = 1023.0 / (r_base * max(0.05, float(ratio)) + 1.0)
    return max(1.0, min(1022.0, adc))


def ratio_to_eco2(ratio):
    r = max(0.05, float(ratio))
    return int(round(max(300.0, min(9999.0, 420.0 * (r ** -2.769)))))


def load_csv(path):
    rows = []
    has_ratio = False
    with open(path, "r", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        if reader.fieldnames and "rs_ratio" in reader.fieldnames:
            has_ratio = True
        for r in reader:
            try:
                ms = float(r["ms"])
                mq_raw = float(r["mq_raw"])
                mq_avg = float(r["mq_avg"])
                baseline = float(r["baseline"])
                temp_c = float(r["temp_c"]) if r["temp_c"] not in ("NAN", "", "nan") else np.nan
                hum_pct = float(r["hum_pct"]) if r["hum_pct"] not in ("NAN", "", "nan") else np.nan
                vent_sec = float(r.get("vent_sec", 0) or 0)
                vent_drop = float(r.get("vent_drop_pct", 0) or 0)
                state = r.get("state", "GOOD")
                rs_ratio = float(r["rs_ratio"]) if r.get("rs_ratio") not in (None, "", "NAN", "nan") else np.nan
                eco2_ppm = float(r["eco2_ppm"]) if r.get("eco2_ppm") not in (None, "", "NAN", "nan") else np.nan
                rows.append({
                    "ms": ms,
                    "mq_raw": mq_raw,
                    "mq_avg": mq_avg,
                    "baseline": baseline,
                    "temp_c": temp_c,
                    "hum_pct": hum_pct,
                    "vent_sec": vent_sec,
                    "vent_drop": vent_drop,
                    "state": state,
                    "rs_ratio": rs_ratio,
                    "eco2_ppm": eco2_ppm,
                })
            except (ValueError, KeyError):
                continue
    return rows, has_ratio


def load_trial_meta(csv_path):
    meta_path = os.path.join(os.path.dirname(os.path.abspath(csv_path)), "trials_meta.json")
    if not os.path.isfile(meta_path):
        return None
    try:
        with open(meta_path, "r", encoding="utf-8") as f:
            data = json.load(f)
        return data.get(os.path.basename(csv_path))
    except (OSError, json.JSONDecodeError):
        return None


def _fmt_meta_date(ts_str):
    if not ts_str:
        return ""
    for fmt in ("%Y-%m-%dT%H:%M:%S", "%Y-%m-%dT%H:%M"):
        try:
            return datetime.datetime.strptime(ts_str, fmt).strftime("%d.%m.%Y %H:%M")
        except ValueError:
            continue
    return ts_str


def generate_plot(csv_path, out_path=None, title=None, subtitle=None,
                  warn_delta=60, crit_delta=140,
                  warn_ratio=None, crit_ratio=None, force_ratio=False):
    rows, has_ratio = load_csv(csv_path)
    if len(rows) < 2:
        raise ValueError(f"Grafik cizmek icin en az 2 veri satiri gerekli (bulunan: {len(rows)}).")

    use_ratio = has_ratio or force_ratio
    w_ratio = 0.73 if warn_ratio is None else float(warn_ratio)
    c_ratio = 0.57 if crit_ratio is None else float(crit_ratio)

    # Zaman eksenini baslangictan itibaren dakika cinsinden hesapla (reset varsa monotonlestir)
    t_min = []
    offset_ms = 0.0
    prev_ms = rows[0]["ms"]
    t0 = rows[0]["ms"]
    for r in rows:
        cur = r["ms"]
        if cur < prev_ms:
            offset_ms += prev_ms
        t_min.append((cur + offset_ms - t0) / 60000.0)
        prev_ms = cur

    t_min = np.array(t_min)
    mq_raw = np.array([r["mq_raw"] for r in rows])
    mq_avg = np.array([r["mq_avg"] for r in rows])
    baseline = float(np.median([r["baseline"] for r in rows]))
    temp_c = np.array([r["temp_c"] for r in rows])
    hum_pct = np.array([r["hum_pct"] for r in rows])
    vent_sec = np.array([r["vent_sec"] for r in rows])

    if out_path is None:
        base, _ = os.path.splitext(csv_path)
        out_path = base + ".png"

    meta = load_trial_meta(csv_path)
    if title is None:
        if meta and meta.get("id"):
            vent_lbl = meta.get("ventilation_label") or meta.get("ventilation") or ""
            loc = meta.get("location") or ""
            if vent_lbl:
                title = f"AeroSpace — {meta['id']} · {loc} ({vent_lbl})"
            else:
                title = f"AeroSpace — {meta['id']} · {loc}"
        else:
            title = f"AeroSpace — {os.path.basename(csv_path)}"

    if subtitle is None and meta:
        parts = []
        d_str = _fmt_meta_date(meta.get("timestamp", ""))
        if d_str:
            parts.append(d_str)
        if meta.get("notes"):
            parts.append(meta["notes"])
        if meta.get("setup"):
            parts.append(meta["setup"])
        subtitle = "  |  ".join(parts)

    plt.rcParams.update({
        "font.size": 10,
        "axes.edgecolor": "#cbd5e1",
        "axes.linewidth": 0.9,
    })

    has_sub = bool(subtitle)
    fig, (ax1, ax2) = plt.subplots(
        2, 1, figsize=(10.5, 8.0 if has_sub else 7.7), sharex=True,
        gridspec_kw={"height_ratios": [1.35, 1.0], "hspace": 0.36}
    )
    fig.patch.set_facecolor("white")
    fig.subplots_adjust(top=0.79 if has_sub else 0.815, bottom=0.075, left=0.085, right=0.915)

    # ---- PANEL 1: MQ-135 Air Stagnation ----
    ax1.plot(t_min, mq_raw, color="#94a3b8", alpha=0.55, lw=1.0, label="MQ-135 Raw (A0)")
    ax1.plot(t_min, mq_avg, color="#0284c7", lw=2.2, label="MQ-135 Rolling Avg (10-sample)")

    if use_ratio:
        warn_y = ratio_to_adc(baseline, w_ratio)
        crit_y = ratio_to_adc(baseline, c_ratio)
        w_ppm = ratio_to_eco2(w_ratio)
        c_ppm = ratio_to_eco2(c_ratio)
        ax1.axhline(baseline, color="#16a34a", ls="--", lw=1.2, label=f"Baseline ({baseline:.0f}, ~420 ppm)")
        ax1.axhline(warn_y, color="#d97706", ls="--", lw=1.2, label=f"Warning (R≤{w_ratio:.2f} ≈ {warn_y:.0f}, ~{w_ppm} ppm)")
        ax1.axhline(crit_y, color="#dc2626", ls="--", lw=1.2, label=f"Critical (R≤{c_ratio:.2f} ≈ {crit_y:.0f}, ~{c_ppm} ppm)")
    else:
        warn_y = baseline + warn_delta
        crit_y = baseline + crit_delta
        ax1.axhline(baseline, color="#16a34a", ls="--", lw=1.2, label=f"Baseline ({baseline:.0f})")
        ax1.axhline(warn_y, color="#d97706", ls="--", lw=1.2, label=f"Warning (+{warn_delta} = {warn_y:.0f})")
        ax1.axhline(crit_y, color="#dc2626", ls="--", lw=1.2, label=f"Critical (+{crit_delta} = {crit_y:.0f})")

    # Y eksenine rahat bosluk birak (tepe veya duz cizgiler cerceveye yapismasin)
    y1_all = np.concatenate([mq_raw, mq_avg, np.array([baseline, warn_y, crit_y])])
    y1_min = float(np.nanmin(y1_all))
    y1_max = float(np.nanmax(y1_all))
    y1_span = max(20.0, y1_max - y1_min)
    y1_lo = max(0.0, y1_min - y1_span * 0.12)
    y1_hi = min(1023.0, y1_max + y1_span * 0.15)
    ax1.set_ylim(y1_lo, y1_hi)

    # Havalandirma aktif bolgelerini vurgula ve ozet metnini hazirla
    eco2_vals = np.array([r["eco2_ppm"] for r in rows], dtype=float)
    has_eco2 = use_ratio and not np.all(np.isnan(eco2_vals))
    eco2_peak_str = f" (~{np.nanmax(eco2_vals):.0f} ppm)" if has_eco2 else ""

    vent_mask = vent_sec > 0
    if np.any(vent_mask):
        ax1.fill_between(
            t_min, y1_lo, y1_hi,
            where=vent_mask, color="#22c55e", alpha=0.12, label="Ventilation Active"
        )
        max_drop = max(r["vent_drop"] for r in rows)
        stats_text = f"Peak: {np.max(mq_avg):.0f}{eco2_peak_str}  |  Max Vent Recovery: {max_drop:.0f}%"
        stats_bg = "#f0fdf4"
        stats_edge = "#16a34a"
    else:
        stats_text = f"Min: {np.min(mq_avg):.0f}  |  Mean: {np.mean(mq_avg):.1f}  |  Peak: {np.max(mq_avg):.0f}{eco2_peak_str}"
        stats_bg = "#f8fafc"
        stats_edge = "#cbd5e1"

    # Ana baslik, alt baslik ve ozet seridi grafik alaninin TAMAMEN disinda
    if has_sub:
        fig.suptitle(title, fontsize=12.5, fontweight="bold", y=0.978, color="#0f172a")
        fig.text(
            0.5, 0.940, subtitle,
            ha="center", va="center", fontsize=8.8, color="#475569"
        )
        stats_y = 0.896
    else:
        fig.suptitle(title, fontsize=12.5, fontweight="bold", y=0.975, color="#0f172a")
        stats_y = 0.922
    fig.text(
        0.5, stats_y, stats_text,
        ha="center", va="center", fontsize=9.2,
        fontweight="bold" if np.any(vent_mask) else "normal",
        color="#0f172a",
        bbox=dict(boxstyle="round,pad=0.35", facecolor=stats_bg, edgecolor=stats_edge, lw=0.9)
    )

    ax1.set_ylabel("MQ-135 Analog (0–1023)", fontweight="bold", color="#0f172a")
    ax1.grid(True, linestyle=":", alpha=0.6)
    ax1.legend(
        loc="lower left", bbox_to_anchor=(0.0, 1.03),
        ncol=3, fontsize=8.3, frameon=True,
        facecolor="#f8fafc", edgecolor="#e2e8f0"
    )

    # ---- PANEL 2: DHT11 Temperature & Humidity ----
    ax2_r = ax2.twinx()

    ax2.plot(t_min, temp_c, color="#ea580c", lw=2.0, label="Temperature (°C)")
    ax2.axhspan(19, 25, color="#fed7aa", alpha=0.22, label="Ideal Temp (19–25°C)")
    ax2.set_ylabel("Temperature (°C)", fontweight="bold", color="#ea580c")
    ax2.tick_params(axis="y", labelcolor="#ea580c")

    ax2_r.plot(t_min, hum_pct, color="#2563eb", lw=2.0, ls="-.", label="Humidity (% RH)")
    ax2_r.axhspan(35, 60, color="#bfdbfe", alpha=0.20, label="Ideal RH (35–60%)")
    ax2_r.set_ylabel("Relative Humidity (%)", fontweight="bold", color="#2563eb")
    ax2_r.tick_params(axis="y", labelcolor="#2563eb")

    # Panel 2 y eksenlerine rahat bosluk birak (duz cizgiler sinira yapismasin)
    valid_t = temp_c[~np.isnan(temp_c)]
    if len(valid_t):
        t_lo = min(19.0, float(np.min(valid_t)))
        t_hi = max(25.0, float(np.max(valid_t)))
        t_pad = max(1.0, (t_hi - t_lo) * 0.14)
        ax2.set_ylim(t_lo - t_pad, t_hi + t_pad)
    else:
        ax2.set_ylim(17.0, 27.0)

    valid_h = hum_pct[~np.isnan(hum_pct)]
    if len(valid_h):
        h_lo = min(35.0, float(np.min(valid_h)))
        h_hi = max(60.0, float(np.max(valid_h)))
        h_pad = max(4.0, (h_hi - h_lo) * 0.14)
        ax2_r.set_ylim(max(0.0, h_lo - h_pad), min(100.0, h_hi + h_pad))
    else:
        ax2_r.set_ylim(25.0, 70.0)

    ax2.set_xlabel("Elapsed Time (minutes)", fontweight="bold", color="#0f172a")
    ax2.grid(True, linestyle=":", alpha=0.6)

    # Ortak legend (Panel 2 disinda, ustte)
    handles1, labels1 = ax2.get_legend_handles_labels()
    handles2, labels2 = ax2_r.get_legend_handles_labels()
    ax2.legend(
        handles1 + handles2, labels1 + labels2,
        loc="lower left", bbox_to_anchor=(0.0, 1.03),
        ncol=4, fontsize=8.3, frameon=True,
        facecolor="#f8fafc", edgecolor="#e2e8f0"
    )

    fig.savefig(out_path, dpi=300, bbox_inches="tight", pad_inches=0.18)
    plt.close(fig)
    return out_path


def main():
    parser = argparse.ArgumentParser(description="AeroSpace CSV -> 300 DPI PNG grafik cizici")
    parser.add_argument("csv_file", help="Girdi CSV dosya yolu")
    parser.add_argument("-o", "--output", help="Cikti PNG yolu (opsiyonel)")
    parser.add_argument("--title", help="Grafik basligi (opsiyonel)")
    parser.add_argument("--subtitle", help="Alt baslik / deney notu (opsiyonel)")
    parser.add_argument("--warn-delta", type=int, default=60, help="Uyari artis esigi (eski CSV icin, varsayilan 60)")
    parser.add_argument("--crit-delta", type=int, default=140, help="Kritik artis esigi (eski CSV icin, varsayilan 140)")
    parser.add_argument("--warn-ratio", type=float, default=None, help="Uyari Rs/Rs_baz orani (orn. 0.73)")
    parser.add_argument("--crit-ratio", type=float, default=None, help="Kritik Rs/Rs_baz orani (orn. 0.57)")
    args = parser.parse_args()

    force_ratio = (args.warn_ratio is not None) or (args.crit_ratio is not None)
    out = generate_plot(
        args.csv_file, args.output, args.title, args.subtitle,
        args.warn_delta, args.crit_delta,
        args.warn_ratio, args.crit_ratio,
        force_ratio=force_ratio
    )
    print(f"[OK] Grafik olusturuldu: {out}")


if __name__ == "__main__":
    main()
