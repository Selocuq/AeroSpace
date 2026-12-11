# AeroSpace — Sistem Tasarımı, Eşikler, Kullanım ve Test Kılavuzu

Bu belge, **AeroSpace (GLB 300 — Group 8)** prototipinin kesinleştirilen çalışma kurallarını, eşik değerlerini, buzzer/LCD/buton davranışlarını ve Hafta 4 test protokolünü unutmamak ve poster/kod tutarlılığını korumak için özetler.

---

## 1. Doğrulanmış Donanım Pin Şeması (Arduino Uno)

| Bileşen | Arduino Pini | Notlar |
| :--- | :---: | :--- |
| **MQ-135 Gaz Sensörü (`AO`)** | `A0` | Doğrudan `5V` ve `GND` (seri direnç yok); temiz hava baz değeri `~264` |
| **DHT11 Sıcaklık & Nem** | `D2` | `DATA` üzerinde `10 kΩ` pull-up direnci (`5V`'a) |
| **Aktif Buzzer (`+`)** | `D6` | `HIGH` yapınca öter |
| **Buton** | `D7` | `INPUT_PULLUP` (basılınca `LOW`) |
| **16×2 I2C LCD (`0x27`)** | `A4` (`SDA`), `A5` (`SCL`) | 4 kablolu I2C adaptör (`GND, VCC, SDA, SCL`) |
| **Güç** | `5V` / `GND` | Breadboard `1–29` arası aktif ray (30. satırda ray ayrımı var!) |

---

## 2. Eşik Değerleri ve Histerezis

### A. MQ-135 Hava Kalitesi (`0–1023`, Temiz Hava Bazı $B$ + Artış $\Delta$)
- **Örnekleme & Filtreleme:** `10` örneklik hareketli ortalama (rolling average).
- **Baz Kalibrasyonu ($B$):** Varsayılan `264`. Seri porttan `CAL` komutu ile (veya temiz havada) anlık güncellenebilir ve EEPROM'a kaydedilir.

| Seviye | Tetik Eşiği | Çıkış (Histerezis) | Örnek ($B = 264$) |
| :--- | :---: | :---: | :---: |
| 🟢 **NORMAL (`GOOD`)** | `< B + 60` | — | `< 324` |
| 🟡 **UYARI (`WARN`)** | `≥ B + 60` | `< B + 45` | `324 – 403` (çıkış `< 309`) |
| 🔴 **KRİTİK (`BAD!`)** | `≥ B + 140` | `< B + 115` | `≥ 404` (çıkış `< 379`) |

### B. DHT11 Sıcaklık & Nem (ASHRAE 55 / WHO Konfor Sınırları)
- **Sıcaklık Ofseti:** MQ-135 ısıtıcısına yakınlıktan kaynaklanan +2–3 °C farkı dengelemek için yazılımda ayarlanabilir ofset (varsayılan `-2.5 °C`, `OFFSET=...` ile değiştirilebilir; kutuda mesafe ayrılınca `0.0` yapılabilir).

| Parametre | 🟢 İdeal | 🟡 Uyarı | 🔴 Kritik |
| :--- | :---: | :---: | :---: |
| **Sıcaklık (`°C`)** | `19.0 – 25.0` | `17.0 – 18.9` veya `25.1 – 27.9` | `< 17.0` veya `≥ 28.0` |
| **Nem (`% RH`)** | `35 – 60` | `30 – 34` veya `61 – 69` | `< 30` veya `≥ 70` |

---

## 3. Buzzer Kuralları (Aralıklı Cueing — Sürekli Ötmez)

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
  AIR:GOOD  AQ:265
  23.5C  47%  [N]
  ```
- **Sayfa 2 (Havalandırma Talimatı — Moda Göre):**
  - `[N]` Normal: `MODE:NORMAL` / `VENT 10-15m WIN`
  - `[W]` Kış/Soğuk: `MODE:WINTER` / `BURST 3-5m W+D`
  - `[Q]` Gece/Sessiz: `MODE:QUIET(MUTE)` / `DOOR SIDE VENT`
- **Sayfa 3 (İstatistik / Havalandırma Sayacı):**
  - Normalde: `BASE:264  PK:310` / `RAW:265  +1`
  - Havalandırma sayacı aktifken: `VENT 04:12  -42%` / `PK:410 -> AQ:348`
- *(10 saniye butona basılmazsa otomatik Sayfa 1'e döner.)*

### Kritik / Uyarı Durumunda LCD (Her 3 Saniyede 2 Ekran Dönüşümlü)
- **Ekran A (Sorun):** `! STALE AIR !` / `AQ:420 (+156)` *(veya `! HIGH HUMID !`, `! LOW HUMID !`, `! TOO WARM !`, `! TOO COLD !`)*
- **Ekran B (Talimat):**
  - `[N]`: `OPEN WINDOW 10m` / `BTN: MUTE 15m`
  - `[W]`: `BURST VENT 3-5m` / `WIN + DOOR OPEN`
  - `[Q]`: `OPEN DOOR SIDE` / `(QUIET MODE)`

### Tek Buton (`D7`) Kontrolleri
- **Kısa Basma (`< 1 sn`):**
  - Kritik alarm aktifse → **15 dk Sustur (`MUTED 15m`)**
  - Alarm yoksa → **LCD sayfaları arasında geçiş (`1 → 2 → 3 → 1`)**
- **Uzun Basma (`1.5 – 3.5 sn`):**
  - **Mod Değiştir:** `Normal [N]` → `Winter [W]` → `Quiet [Q]` *(+ 1 kısa onay bipi)*
- **Çok Uzun Basma (`≥ 4 sn`):**
  - **Havalandırma Zamanlayıcısını Başlat / Durdur** *(tepe değeri kaydeder, canlı `% düşüş` hesaplar; 15 dk içinde `≥ %40` düşüş hedefini takip eder)*

---

## 5. Seri Port Komutları (USB Üzerinden Ayar & Veri Kaydı)

`9600 baud` üzerinden CSV formatında veri akışı sağlar (`ms,mode,state,mq_raw,mq_avg,baseline,delta,temp_c,hum_pct,vent_sec,vent_drop_pct,muted`).
Serial Monitor üzerinden gönderilebilecek komutlar:
- `CAL` → Mevcut MQ-135 ortalamasını yeni temiz hava bazı (`B`) yapar (EEPROM'a kaydeder).
- `VENT` → Havalandırma zamanlayıcısını başlatır / durdurur.
- `MUTE` → Buzzer'ı 15 dk susturur.
- `MODE N` / `MODE W` / `MODE Q` → Mod değiştirir.
- `DEMO ON` / `DEMO OFF` → Demo modu (hatırlatma aralığı `30 sn`, normalde `5 dk`).
- `WARN <delta>` → Uyarı artış eşiğini değiştirir (varsayılan `60`).
- `CRIT <delta>` → Kritik artış eşiğini değiştirir (varsayılan `140`).
- `OFFSET <deger>` → Sıcaklık ofsetini ayarlar (varsayılan `-2.5`, ör. `OFFSET 0`).
- `LOG <sn>` → Seri kayıt aralığını ayarlar (varsayılan `5` sn, ör. `LOG 30`).
- `RESET` → Varsayılan ayarlara döner.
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
