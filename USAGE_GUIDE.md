# AeroSpace — Güncel Kullanım ve Kalibrasyon Yönergesi (`v2.0`)

Bu kılavuz, **AeroSpace** prototipinin güncel çalışma mekanizmasını (`firmware/aerospace/aerospace.ino` + `mq135_model.h`), modlarını, ölçümlerin anlamını, tek buton kullanımını ve baseline kalibrasyon sürecini özetler.

---

## 1. Çalışma Mekanizması (4 Aşamalı Döngü + `WARMUP`)

Cihaz bloklamayan (`millis()`) bir döngüyle sürekli şu 4 adımı yürütür:

1. **Sense (Ölç):**
   - **MQ-135 (`A0`)** her **`0.5 sn`**'de okunur ve son **`10`** örneğin hareketli ortalaması (`mqAvg`) alınır.
   - **DHT11 (`A1`)** her **`2.5 sn`**'de sıcaklık (`°C`) ve bağıl nem (`% RH`) okur.
2. **Alert (Uyar):**
   - Yalnızca **`CRIT`** seviyesinde ve **`QUIET [Q]`** modu kapalıyken buzzer öter (`WARN` seviyesinde buzzer sessizdir, sadece LCD uyarır).
   - **Açılış Isınma Koruması (`WARMUP`):** İlk açılışta **`60 saniye`** boyunca (`MQ_WARMUP_MS` in `mq135_model.h`) buzzer kesinlikle ötmez; LCD geri sayım gösterir (`WARMUP 00:59 [N]`), CSV kaydı devam eder.
   - **Otomatik Susma:** Kritik durum sürerse **`5 dk`** arayla *(Demo modunda `30 sn`)* en fazla **`4 kez`** hatırlatır ve sonrasında **otomatik susar** (LCD uyarısı kalır).
3. **Guide (Yönlendir):**
   - 16×2 LCD ekran her `3 sn`'de ölçüm ekranı ile seçili moda uygun havalandırma talimatı arasında geçiş yapar.
4. **Log (Kaydet):**
   - USB seri porttan (`9600 baud`) her **`5 sn`**'de (ayarlanabilir) 14 sütunlu CSV satırı basar:
     `ms,mode,state,mq_raw,mq_avg,baseline,delta,temp_c,hum_pct,vent_sec,vent_drop_pct,muted,rs_ratio,eco2_ppm`

---

## 2. Çalışma Modları (`[N]`, `[W]`, `[Q]`)

Modlar butonu **`1.5 – 3.5 sn`** basılı tutarak veya seri porttan `MODE N|W|Q` ile değiştirilir (EEPROM'da saklanır):

| Mod | Gösterim | Buzzer | LCD Talimatı | Kullanım Senaryosu |
| :--- | :---: | :---: | :--- | :--- |
| **Normal** | `[N]` | Açık (`< %30` nem CRIT) | `OPEN WINDOW 10m` | Gündüz normal oda havalandırması |
| **Winter** | `[W]` | Açık (`< %25` nem CRIT) | `BURST VENT 3-5m` / `WIN + DOOR OPEN` | Kışın ısıtmalı kuru odada kısa çapraz havalandırma (`%25–34` sessiz `WARN`) |
| **Quiet** | `[Q]` | **Kapalı** | `OPEN DOOR SIDE` / `(QUIET MODE)` | Gece uyku saatleri, ders çalışma veya kalabalık fuar salonu |

> **Demo Modu (`DEMO ON` / `DEMO OFF`):** Fuar sunumunda hatırlatma aralığını `5 dk` yerine **`30 sn`**'ye indirir.

---

## 3. Ölçümlerin Anlamı ve Mevcut Eşikler

### A. MQ-135 Gaz / Hava Durgunluğu (`Rs / Rs_baz` Oran Modeli)
Cihaz, temiz hava bazına (`B`) göre boyutsuz direnç oranını ve bundan türetilen **`eCO₂` vekil indeksini** hesaplar:
$$\frac{R_s}{R_{s,\text{baz}}} = \frac{\frac{1023}{A_0} - 1}{\frac{1023}{B} - 1}, \qquad \text{eCO}_2 \approx 420 \cdot \left(\frac{R_s}{R_{s,\text{baz}}}\right)^{-2.769}$$

| Seviye | Tetik (`Rs / Rs_baz`) | Çıkış (Histerezis `+0.05`) | Yaklaşık `eCO₂` | Örnek (`B = 90`) | Buzzer |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **`GOOD`** | `> 0.73` | — | `< ~1000 ppm` | `< 119` | Sessiz |
| **`WARN`** | `≤ 0.73` | `> 0.78` | `~1000–2000 ppm` | `119 – 149` | Sessiz (sadece LCD) |
| **`CRIT`** | `≤ 0.57` | `> 0.62` | `≥ ~2000 ppm` | `≥ 150` | **3 kısa bip** |

> **Önemli not:** MQ-135 gerçek bir NDIR $\text{CO}_2$ sensörü değildir; $\text{CO}_2$'ye ek olarak VOC, nefes nemi, parfüm/alkol ve ev içi gazlara da tepki verir. Çok kapalı odada `eCO₂` değerinin `9999` üst sınırına dayanması bu çapraz duyarlılıktan kaynaklanan bir indeks doygunluğudur, odada kelimenin tam anlamıyla %1 saf $\text{CO}_2$ olduğu anlamına gelmez.

### B. DHT11 Sıcaklık & Bağıl Nem (Mevcut Ayarlar)

| Parametre | İdeal (`GOOD`) | Uyarı (`WARN`, sessiz) | Kritik (`CRIT`) | Buzzer Deseni |
| :--- | :---: | :---: | :---: | :---: |
| **Sıcaklık (`°C`)** | `19.0 – 25.0` | `17.0 – 18.9` veya `25.1 – 27.9` | `< 17.0` veya `≥ 28.0` | **1 uzun bip** |
| **Nem (`% RH`)** | `35 – 60` | `30 – 34` *(Kış `[W]`: `25 – 34`)* veya `61 – 69` | `< 30` *(Kış `[W]`: `< 25`)* veya `≥ 70` | **2 kısa bip** |

- **Öncelik sırası:** `Gaz > Nem > Sıcaklık`.
- **Sıcaklık ofseti:** Varsayılan `-2.5 °C` (`OFFSET <f>` ile ayarlanır).
- **GeorgK T/RH düzeltmesi:** `mq135_model.h` içinde hazırdır, varsayılan **KAPALI** (`THCOMP OFF`).

---

## 4. Tek Fiziksel Buton (`A3`) ve LCD Sayfaları

### Buton Kontrolü (Bırakma Tabanlı + Canlı LCD Önizlemeli)
Butona basılı tutarken LCD o anki kademeyi canlı gösterir; **bıraktığınız anda** ekrandaki işlem uygulanır:

| Basılı Tutma | LCD Önizleme | Bırakınca Yapılan İşlem |
| :--- | :--- | :--- |
| `< 1.5 sn` | *(normal)* | `CRIT` varsa **15 dk sustur**, yoksa LCD sayfasını değiştir (`1→2→3→1`) |
| `1.5 – 3.5 sn` | `HOLD: MODE` | Mod değiştir (`Normal → Winter → Quiet`) |
| `3.5 – 7.0 sn` | `HOLD: VENT TIMER` | Havalandırma zamanlayıcısını başlat / durdur (`≥ %40` düşüş hedefi) |
| **`7.0 – 10.5 sn`** | **`HOLD: CALIBRATE!`** | **Anlık temiz havayı yeni baz (+ DHT11 T/RH) olarak EEPROM'a kaydet** |
| `≥ 10.5 sn` | `ACTION CANCELLED` | Güvenlik iptali (hiçbir ayar değişmez) |

### Normal Durumda LCD Sayfaları
- **Sayfa 1 (Ana):** `AIR:GOOD  420ppm` / `23.5C 42%   [N]`
- **Sayfa 2 (Mod):** `MODE:NORMAL` / `VENT 10-15m WIN`
- **Sayfa 3 (İstatistik / Havalandırma):** `BASE:90  AQ:92` / `R:0.98  ~ 445ppm` *(havalandırma aktifken `VENT 04:12 -42%`)*

---

## 5. Baseline Kalibrasyonu (`CAL` ve `BASE`) Yönergesi

1. **Tam sistem kuralı:** Kalibrasyonu mutlaka tüm bileşenler (MQ-135, DHT11, LCD, Buzzer, Buton) ve **yıldız topraklama** bağlı haldeyken yapın.
2. **Ön ısınma:** Cihazı açtıktan sonra **`10–15 dakika`** ısınmasını bekleyin (`AQ` değeri 2–3 dk boyunca `±2` içinde sabitlenmeli).
3. **Temiz hava ortamı:** Pencereyi açıp odayı 10–15 dk havalandırın; cihazı doğrudan rüzgar almayan bir masaya koyup **1–2 metre uzaklaşın**.
4. **Kaydetme:**
   - **Fiziksel buton:** `7 – 10.5 sn` basılı tutup `HOLD: CALIBRATE!` görünce bırakın, **veya**
   - **Dashboard / Seri port:** `CAL` komutunu gönderin (anlık `mqAvg` + geçerliyse DHT11 T/RH EEPROM'a kaydedilir).
   - **Elle sabit değer:** İsterseniz `BASE 90` gibi doğrudan sayı da verebilirsiniz.
5. **Ne zaman tekrar kalibre edilir?**
   - Normal kullanımda: Haftada bir veya oda/kablolama/güç kaynağı değiştiğinde.
   - Kontrollü deneyde: Deney başında temiz havada 1 kez.
   - Fuar salonunda: Cihazı 10–15 dk önceden açıp salon havasına oturunca `CAL` yapın (ardından nefes/kolonya ile canlı `GOOD → WARN → CRIT` geçişini gösterebilirsiniz).

---

## 6. PC Kontrol Paneli, Seri Komutlar ve Grafik Aracı

### Başlatma Komutları
```bash
# Canlı web arayüzü & CSV kayıt (http://localhost:8765)
python3 tools/dashboard.py

# Herhangi bir CSV'den 300 DPI PNG grafik üretme
python3 tools/plot_csv.py data/trials/<dosya>.csv

# Özel başlık veya manuel oran eşiği ile çizim
python3 tools/plot_csv.py data/trials/<dosya>.csv --title "AeroSpace — Yurt Testi" --warn-ratio 0.73 --crit-ratio 0.57
```

### Seri Port Komutları (`9600 baud`)
| Komut | Açıklama |
| :--- | :--- |
| `CAL` | Anlık `mqAvg` (+ T/RH) değerini EEPROM'a yeni baz kaydeder |
| `BASE <n>` | Bazı elle ayarlar (`20–950`, ör. `BASE 90`) |
| `STATUS` | Tüm ayarları, eşdeğer `A0` eşiklerini, `ratio` ve `eCO₂` değerini yazdırır |
| `WARN <r>` / `CRIT <r>` | Uyarı / Kritik `Rs/Rs_baz` oranını değiştirir (varsayılan `0.73` / `0.57`) |
| `THCOMP ON` / `OFF` | Opsiyonel GeorgK sıcaklık/nem düzeltmesini açar / kapatır |
| `MODE N` / `W` / `Q` | Mod değiştirir (`Normal`, `Winter`, `Quiet`) |
| `DEMO ON` / `OFF` | Demo modunu açar (`30 sn`) / kapatır (`5 dk`) |
| `VENT` | Havalandırma zamanlayıcısını başlatır / durdurur |
| `MUTE` | Alarmı 15 dk susturur |
| `OFFSET <f>` | DHT11 sıcaklık ofsetini ayarlar (varsayılan `-2.5`) |
| `LOG <sn>` | CSV kayıt aralığını ayarlar (varsayılan `5` sn) |
| `RESET` | `firmware/aerospace/mq135_model.h` varsayılanlarına döner |
| `HELP` | Kısa komut listesini gösterir |

*(Kod içi tüm varsayılan sabitleri tek yerden elle düzenlemek için: [`firmware/aerospace/mq135_model.h`](firmware/aerospace/mq135_model.h).)*
