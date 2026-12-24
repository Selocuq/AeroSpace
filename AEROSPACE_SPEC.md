# AeroSpace — Sistem Tasarımı, Eşikler, Kullanım ve Test Kılavuzu

Bu belge, **AeroSpace (GLB 300 — Group 8)** prototipinin kesinleştirilen çalışma kurallarını, eşik değerlerini, buzzer/LCD/buton davranışlarını ve Hafta 4 test protokolünü unutmamak ve poster/kod tutarlılığını korumak için özetler.

---

## 1. Doğrulanmış Donanım Pin Şeması (Arduino Uno)

| Bileşen | Arduino Pini | Notlar |
| :--- | :---: | :--- |
| **MQ-135 Gaz Sensörü (`AO`)** | `A0` | Satır `5–8`, doğrudan `5V` ve `GND`; burn-in sonrası temiz hava baz değeri `~90` (önceki: `264 → 135 → 90`) |
| **DHT11 Sıcaklık & Nem** | `A1` | Satır `22–25`, `DATA` üzerinde `10 kΩ` pull-up direnci (`5V`'a) |
| **Aktif Buzzer (`+`)** | `A2` | Satır `36–39`, `HIGH` yapınca öter |
| **Buton** | `A3` | Satır `50–52`, `INPUT_PULLUP` (basılınca `LOW`) |
| **16×2 I2C LCD (`0x27`)** | `SDA`, `SCL` (`AREF` üstü) | Satır `58–60` ucunda, 4 kablolu I2C adaptör (`GND, VCC, SDA, SCL`; dahili `A4`/`A5`) |
| **Güç** | `5V` / `GND` | Satır `1` besleme + `29 ↔ 31` ray köprüsü (tüm `1–60` aktif!) |

---

## 2. Eşik Değerleri ve Histerezis

### A. MQ-135 Hava Kalitesi (`Rs / Rs_baz` Oran Modeli + `eCO₂` Vekil İndeksi)
- **Modüler Ayar Dosyası:** Tüm varsayılan sabitler [`firmware/aerospace/mq135_model.h`](firmware/aerospace/mq135_model.h) içindedir.
- **Örnekleme & Filtreleme:** `10` örneklik hareketli ortalama (rolling average).
- **Baz Kalibrasyonu ($B$):** Varsayılan **`90`** (`~10 saat` burn-in sonrası temiz hava değeri). Fiziksel butonu `7–10.5 sn` basılı tutarak veya seri porttan `CAL` / `BASE <n>` komutuyla EEPROM'a kalıcı kaydedilir.
- **Normalize Direnç Oranı:**
  $$\frac{R_s}{R_{s,\text{baz}}} = \frac{\frac{1023}{A_0} - 1}{\frac{1023}{B} - 1}, \qquad \text{eCO}_2 \approx 420 \cdot \left(\frac{R_s}{R_{s,\text{baz}}}\right)^{-2.769}$$
  *(Kart üzerindeki $R_L$ direnci ve besleme voltajı $V_c$ oran içinde sadeleşir; düşük oran daha kirli havayı gösterir.)*
- **Opsiyonel T/RH Düzeltmesi (GeorgK):** `GeorgK/MQ135` polinom katsayıları (`CORA..CORD`) modülde hazırdır ancak GeorgK'nin kendi `TODO` uyarısı ve DHT11 toleransı nedeniyle **varsayılan olarak KAPALI** (`THCOMP OFF`) gelir.

| Seviye | Tetik Eşiği (`Rs/Rs_baz`) | Çıkış (Histerezis `+0.05`) | Yaklaşık `eCO₂` | Örnek (`B = 90`) |
| :--- | :---: | :---: | :---: | :---: |
| 🟢 **NORMAL (`GOOD`)** | `> 0.73` | — | `< ~1000 ppm` | `< 119` |
| 🟡 **UYARI (`WARN`)** | `≤ 0.73` | `> 0.78` | `~1000–2000 ppm` | `119 – 149` (çıkış `< 112`) |
| 🔴 **KRİTİK (`CRIT`)** | `≤ 0.57` | `> 0.62` | `≥ ~2000 ppm` | `≥ 150` (çıkış `< 140`) |

#### MQ-135 Baz Değeri Neden Değişir? (`264 → 135 → ~90`)
- **Ölçülen gerçek evrim:**
  - Hafta 3 (yepyeni, `<1 saat` çalışma, `~29.3 °C`, `%47 RH`): **`~264`**
  - Hafta 4 (birkaç saat çalışma, `~26.4 °C`, `%29–31 RH`): **`~135`**
  - Hafta 5 (`~9.5 saat` gece burn-in sonrası, pencere açık): **`~90–95`** *(nefes testi: `95 → 168 → 95`)*
- **Teknik sebebi (SnO₂ sensör fiziği):**
  1. **İlk ısınma & burn-in (yaşlanma):** Yeni bir MQ-135'teki üretim kalıntıları ilk 10–24 saatlik ısıtmada temizlenirken sensör direnci yükselir ve analog çıkış `264 → 90` bandına iner.
  2. **Nem ve sıcaklık bağımlılığı:** SnO₂ yüzeyi su buharına ve sıcaklığa da duyarlıdır (datasheet Fig. 4).
  3. **Modül ve besleme toleransı:** USB port / power bank voltaj farkı baz değeri birkaç puan kaydırabilir.
- **Mühendislik çözümü:** Eski sabit `+60 / +140` eşiği `B = 264` ile `B = 90` arasında tutarsız davranır. `Rs / Rs_baz` oranına geçilmesi sayesinde **her temiz hava bazında (`90`, `135` veya `264`) aynı fiziksel eşikte** tutarlı tepki alınır.

---

### B. DHT11 Sıcaklık & Nem (ASHRAE 55 / WHO Konfor Sınırları)
- **Sıcaklık Ofseti:** MQ-135 ısıtıcısına yakınlıktan kaynaklanan +2–3 °C farkı dengelemek için yazılımda ayarlanabilir ofset (varsayılan `-2.5 °C`, `OFFSET=...` ile değiştirilebilir; kutuda mesafe ayrılınca `0.0` yapılabilir).

| Parametre | 🟢 İdeal | 🟡 Uyarı | 🔴 Kritik |
| :--- | :---: | :---: | :---: |
| **Sıcaklık (`°C`)** | `19.0 – 25.0` | `17.0 – 18.9` veya `25.1 – 27.9` | `< 17.0` veya `≥ 28.0` |
| **Nem (`% RH`)** | `35 – 60` | `30 – 34` *(Kış `[W]`: `25 – 34`)* veya `61 – 69` | `< 30` *(Kış `[W]`: `< 25`)* veya `≥ 70` |

---

## 3. Buzzer Kuralları (Aralıklı Cueing — Sürekli Ötmez)

- **Açılış Isınma Koruması (`WARMUP`):** İlk açılışta **`60 saniye`** (`MQ_WARMUP_MS` in `mq135_model.h`) boyunca buzzer kesinlikle ötmez; LCD'de geri sayım gösterilir ve CSV kaydı devam eder.
- **🟡 Uyarı seviyesinde buzzer ÖTMEZ** (yalnızca LCD uyarır).
- **Yalnızca 🔴 KRİTİK seviyede** ve **Quiet (`[Q]`) modu kapalıyken** öter.
- **Öncelik ve Bip Desenleri:**
  1. 💨 **Gaz (MQ-135) Kritik:** `3 kısa bip` (`bip-bip-bip`)
  2. 💧 **Nem Kritik:** `2 kısa bip` (`bip-bip`)
  3. 🌡️ **Sıcaklık Kritik:** `1 uzun bip` (`biiip`)
- **Tekrarlama & Otomatik Susturma:**
  - Kritik duruma geçince **1 desen** çalar ve susar.
  - Durum düzelmezse **5 dakikada bir** *(Demo modunda **30 saniyede bir**)* tekrar eder.
  - **En fazla 4 hatırlatma** sonrası buzzer **otomatik susar** (odada kimse yoksa rahatsızlık vermez), ancak **LCD uyarısı kalıcı olarak ekranda kalır**.

---

## 4. 16×2 LCD Ekran Akışı ve Buton Kontrolleri

### LCD Sayfaları (Normal Durumda)
- **Sayfa 1 (Ana Ekran):**
  ```text
  AIR:GOOD  420ppm
  23.5C 47%   [N]
  ```
- **Sayfa 2 (Havalandırma Talimatı — Moda Göre):**
  - `[N]` Normal: `MODE:NORMAL` / `VENT 10-15m WIN`
  - `[W]` Kış/Soğuk: `MODE:WINTER` / `BURST 3-5m W+D`
  - `[Q]` Gece/Sessiz: `MODE:QUIET` / `QUIET: DOOR VENT`
- **Sayfa 3 (İstatistik / Havalandırma Sayacı):**
  - Normalde: `BASE:90  AQ:92` / `R:0.98  ~ 445ppm`
  - Havalandırma sayacı aktifken: `VENT 04:12 -42%` / `PK:168 -> AQ:120`
- *(10 saniye butona basılmazsa otomatik Sayfa 1'e döner.)*

### Kritik / Uyarı Durumunda LCD (Her 3 Saniyede 2 Ekran Dönüşümlü)
- **Ekran A (Sorun):** `! STALE AIR !` / `~2150 R:0.55 [N]` *(veya `! HIGH HUMID !`, `! LOW HUMID !`, `! TOO WARM !`, `! TOO COLD !`)*
- **Ekran B (Talimat):**
  - `[N]`: `OPEN WINDOW 10m` / `BTN: MUTE 15m`
  - `[W]`: `BURST VENT 3-5m` / `WIN + DOOR OPEN`
  - `[Q]`: `OPEN DOOR SIDE` / `(QUIET MODE)`

### Tek Buton (`A3`) Kontrolleri — Bırakma Tabanlı + Canlı LCD Önizlemeli
Basılı tutarken LCD her kademeyi canlı gösterir; **butonu bıraktığınız anda** ekrandaki işlem uygulanır:
- **Kısa Basma (`< 1.5 sn`):**
  - Kritik alarm aktifse → **15 dk Sustur (`MUTED 15m`)**
  - Alarm yoksa → **LCD sayfaları arasında geçiş (`1 → 2 → 3 → 1`)**
- **`1.5 – 3.5 sn` (`HOLD: MODE`):**
  - **Mod Değiştir:** `Normal [N]` → `Winter [W]` → `Quiet [Q]` *(1 kısa geçiş tıkı)*
- **`3.5 – 7.0 sn` (`HOLD: VENT TIMER`):**
  - **Havalandırma Zamanlayıcısını Başlat / Durdur** *(2 kısa geçiş tıkı; 15 dk içinde `≥ %40` düşüş hedefini takip eder)*
- **`7.0 – 10.5 sn` (`HOLD: CALIBRATE!`):**
  - **Temiz Hava Kalibrasyonu (`CAL`):** O anki `mqAvg` (+ DHT11 geçerliyse sıcaklık/nem) değerini eski bazın yerine **EEPROM'a kaydeder** *(1 belirgin onay bipi)*
- **`≥ 10.5 sn` (`ACTION CANCELLED`):**
  - **Güvenlik İptali:** Bırakınca hiçbir değişiklik yapılmaz.

---

## 5. Seri Port Komutları (USB Üzerinden Ayar & Veri Kaydı)

`9600 baud` üzerinden 14 sütunlu CSV formatında veri akışı sağlar:
`ms,mode,state,mq_raw,mq_avg,baseline,delta,temp_c,hum_pct,vent_sec,vent_drop_pct,muted,rs_ratio,eco2_ppm`

Serial Monitor üzerinden gönderilebilecek komutlar:
- `CAL` → Mevcut MQ-135 ortalamasını (+ DHT11 varsa T/RH) yeni temiz hava bazı (`B`) yapar ve EEPROM'a kaydeder.
- `BASE <n>` → Temiz hava bazını elle ayarlar (`20–950`, ör. `BASE 90`, EEPROM'a kaydeder).
- `STATUS` → Kayıtlı tüm konfigürasyonu, eşdeğer `A0` eşiklerini, `ratio` ve `eCO₂` değerini yazdırır.
- `WARN <r>` → Uyarı `Rs/Rs_baz` oranını değiştirir (varsayılan `0.73`).
- `CRIT <r>` → Kritik `Rs/Rs_baz` oranını değiştirir (varsayılan `0.57`).
- `THCOMP ON` / `THCOMP OFF` → Opsiyonel GeorgK sıcaklık/nem düzeltmesini açar / kapatır (varsayılan `OFF`).
- `VENT` → Havalandırma zamanlayıcısını başlatır / durdurur.
- `MUTE` → Buzzer'ı 15 dk susturur.
- `MODE N` / `MODE W` / `MODE Q` → Mod değiştirir.
- `DEMO ON` / `DEMO OFF` → Demo modu (hatırlatma aralığı `30 sn`, normalde `5 dk`).
- `OFFSET <deger>` → Sıcaklık ofsetini ayarlar (varsayılan `-2.5`, ör. `OFFSET 0`).
- `LOG <sn>` → Seri kayıt aralığını ayarlar (varsayılan `5` sn, ör. `LOG 30`).
- `RESET` → `mq135_model.h` varsayılan ayarlarına döner.
- `HELP` → Tüm komutları listeler.

---

## 6. Hafta 4 Gerçekçi Test Protokolü

### Sabit Test Kıstasları
- Her testten önce MQ-135 için **en az 5 dakika ön ısınma**.
- Cihaz masa yüksekliğinde (~75 cm), pencere rüzgarının doğrudan vurmadığı sabit konumda.
- Seri CSV kayıt aralığı: **5 veya 10 saniye**.

### 3 Aşamalı Test Seti
1. **Test A — Isınma & Kararlılık (`30–45 dk`):** Soğuk açılıştan baz değere iniş ve hareketli ortalama filtresinin gürültü azaltma performansı.
2. **Test B — Kapalı Oda Bayatlama & Havalandırma İyileşmesi (`60–90 dk`):**
   - `30–45 dk` kapalı oda (2–3 kişi) → eşik geçişi ve tepki süresi (`≤ 10 sn`).
   - `15 dk` çapraz havalandırma (pencere + kapı) → **≥ %40 düşüş** hedefinin doğrulanması.
   - 2–3 farklı ortam kıyaslaması: (1) Temiz dış hava/pencere açık baz, (2) Küçük kapalı yurt odası (~10 m²), (3) Geniş oda/koridor.
3. **Test C — Hızlı Stres / Fuar Demo Testi (`5 dk`):** Kontrollü nefes veya 15–20 cm uzaktan kolonya/alkol buharı ile `≤ 10 sn` alarm tetikleme, LCD talimat, butonla susturma ve toparlanma testi.

---

## 7. Dosya Yapısı ve Hızlı Komutlar

- **Ana Firmware:** `firmware/aerospace/aerospace.ino` (`arduino-cli compile --fqbn arduino:avr:uno firmware/aerospace`)
- **Donanım Testleri:** `firmware/tests/hardware_test/hardware_test.ino`, `firmware/tests/lcd_test/lcd_test.ino`
- **Canlı Arayüz & Grafik Araçları:** `python3 tools/dashboard.py` (arayüz: `http://localhost:8765`), `python3 tools/plot_csv.py data/trials/<dosya>.csv`
- **Deney Verileri & Grafikler:** `data/trials/`
- **GitHub Pages Vitrini:** `docs/index.html` & `docs/assets/`
