# AeroSpace — Hızlı Kurulum ve Video Çekimi Kablolama Kılavuzu

Bu rehber, **AeroSpace (`firmware/aerospace/aerospace.ino` v2.0)** devresini breadboard üzerine hızlıca toplamak ve kurulum videosu çekerken adım adım anlatım listesi olarak kullanmak için hazırlanmıştır.

---

## 1. Arduino Uno Pin Özet Tablosu

| Bileşen | Bileşen Bacağı | Arduino Uno Pini | Breadboard Satırı | Notlar |
| :--- | :---: | :---: | :---: | :--- |
| **Güç Rayı** | `+` / `−` | `5V` / `GND` | Satır `1` + **`29 ↔ 31`** | **Satır 30'daki kopukluk mutlaka köprülenmeli!** |
| **MQ-135** | `VCC` | `5V` (`+` rayı) | Satır `5–8` | **Doğrudan** bağla (seri direnç **yok**) |
| **MQ-135** | `GND` | `GND` (`−` rayı) | Satır `5–8` | — |
| **MQ-135** | `DO` | *Boş* | — | Takılırsa analog ölçüm çalışmaz |
| **MQ-135** | `AO` | **`A0`** | Satır `5–8` | Analog gaz/IAQ çıkışı |
| **DHT11** *(ızgara sana dönük, soldan sağa)* | `1 (VCC)` | `5V` (`+` rayı) | Satır `22` | MQ-135 ısıtıcısından uzak tut (`~5 cm`) |
| **DHT11** | `2 (DATA)` | **`A1`** | Satır `23` | **+ aynı satırdan `10 kΩ` direnç `→ +5V`** |
| **DHT11** | `3 (NC)` | *Boş* | Satır `24` | Kullanılmaz |
| **DHT11** | `4 (GND)` | `GND` (`−` rayı) | Satır `25` | — |
| **Aktif Buzzer** | `+` (uzun / işareti) | **`A2`** | Satır `36–39` | `HIGH` olunca öter |
| **Aktif Buzzer** | `−` | `GND` (`−` rayı) | Satır `36–39` | Aynı GND rayına bağla |
| **Buton** | Bacak 1 | **`A3`** | Satır `50` | `INPUT_PULLUP` (basılınca `LOW`) |
| **Buton** | Bacak 2 (çapraz) | `GND` (`−` rayı) | Satır `52` | Bacak 1 ile **farklı satırda** olmalı |
| **16×2 I2C LCD (`0x27`)** | `GND` | `GND` (`−` rayı) | Satır `58–60` ucu | 4 kablolu I2C adaptör |
| **16×2 I2C LCD (`0x27`)** | `VCC` | `5V` (`+` rayı) | Satır `58–60` ucu | — |
| **16×2 I2C LCD (`0x27`)** | `SDA` | **`SDA`** (`AREF` üstü) | — | Dahili olarak `A4` ile aynıdır |
| **16×2 I2C LCD (`0x27`)** | `SCL` | **`SCL`** (`SDA` üstü) | — | Dahili olarak `A5` ile aynıdır |

---

## 2. Adım Adım Kurulum Sırası (Video Çekim Akışı)

1. **Güç Rayları & Satır 30 Köprüsü**
   - Arduino `5V` → Breadboard `+` rayı (Satır `1` tarafı)
   - Arduino `GND` → Breadboard `−` rayı (Satır `1` tarafı)
   - **Kritik adım:** 830 noktalı breadboard'un `+` ve `−` rayları **Satır 30'da elektriksel olarak bölünmüştür**. İki kısa jumper kablo ile:
     - `+` rayı: **Satır `29 ↔ 31`**
     - `−` rayı: **Satır `29 ↔ 31`**
   - *(Video notu: "Breadboard'un ortasındaki güç rayı kesintisini atlamak için köprü ekliyoruz" diye vurgula.)*

2. **MQ-135 Gaz Sensörü (Satır `5–8`)**
   - `VCC` → `+` rayı (`5V` doğrudan, **araya direnç koyma**; ısıtıcı ~150 mA çeker).
   - `GND` → `−` rayı.
   - `DO` → **boş bırak**.
   - `AO` → Arduino **`A0`**.

3. **DHT11 Sıcaklık & Nem Sensörü (Satır `22–25`)**
   - Mavi **ızgaralı yüz sana dönük**, bacakları soldan sağa say:
     - **1. bacak (`VCC`)** → `+` rayı (`5V`).
     - **2. bacak (`DATA`)** → Arduino **`A1`**, **ve aynı satırdan** bir **`10 kΩ` pull-up direnci** ile `+` rayına (`5V`) bağla.
     - **3. bacak (`NC`)** → boş.
     - **4. bacak (`GND`)** → `−` rayı.
   - *(İpucu: MQ-135'in sıcaklığından etkilenmemesi için aralarında en az 4–5 cm bırak.)*

4. **Aktif Buzzer (Satır `36–39`)**
   - Üstünde **`+`** işareti olan bacak → Arduino **`A2`**.
   - Diğer bacak (`−`) → `−` rayı (`GND`).

5. **Tactile Push Button (Satır `50–52`)**
   - Butonu breadboard orta yarığının üstüne oturt.
   - Bir bacak (**Satır `50`**) → Arduino **`A3`**.
   - Karşı/çapraz bacak (**Satır `52`**) → `−` rayı (`GND`).
   - *(Harici direnç gerekmez; kodda `INPUT_PULLUP` aktiftir.)*

6. **16×2 I2C LCD Ekran — `0x27` (Satır `58–60` ucu)**
   - `GND` → `−` rayı.
   - `VCC` → `+` rayı (`5V`).
   - `SDA` → Arduino **`SDA`** (`AREF` pininin hemen üstündeki pin).
   - `SCL` → Arduino **`SCL`** (`SDA` pininin üstündeki pin).
   - *(Ekranda kutu görünür ama yazı silikse arkadaki mavi kontrast potansiyometresini yavaşça çevir.)*

---

## 3. Hızlı Kontrol & Sık Yapılan Hatalar

- [ ] **Satır 30 köprüsü takılı mı?** (Takılı değilse Satır 31–60'taki buzzer, buton ve LCD güç almaz.)
- [ ] **MQ-135'te `AO` mu `A0`'a gidiyor?** (`DO` takılırsa değer sürekli `0` veya sabit kalır.)
- [ ] **MQ-135 `VCC` hattında direnç yok mu?** (Seri direnç ısıtıcıyı beslemez.)
- [ ] **DHT11'in `10 kΩ` pull-up direnci `DATA` (`A1`) ile `+5V` arasında mı?** (Yoksa `NAN` okunur.)
- [ ] **Buton kabloları farklı satırlarda mı?** (Aynı satırdaysa sürekli basılı veya tepkisiz olur.)
- [ ] **Buzzer `−` bacağı ortak `−` rayına mı bağlı?** (Karşı taraftaki `GND` rayı köprülenmediyse ötmez.)
- [ ] **USB-B kablosu Arduino'ya sonuna kadar oturdu mu?** (Gevşekse `/dev/ttyUSB0` görünmez.)

---

## 4. Kurulum Sonrası 30 Saniyelik Doğrulama

1. Arduino'yu bilgisayara tak ve **`v2.0`** firmware'ini yükle:
   ```bash
   arduino-cli upload -p /dev/ttyUSB0 --fqbn arduino:avr:uno /home/selocuq/Projeler/ArduinoUno/firmware/aerospace
   ```
2. Canlı paneli başlat:
   ```bash
   python3 /home/selocuq/Projeler/ArduinoUno/tools/dashboard.py
   ```
   Tarayıcıda `http://localhost:8765` açılır.
3. LCD'de **`AeroSpace v2.0`**, ardından **`AIR:GOOD  ...ppm`** ve DHT11 sıcaklık/nem değerlerinin göründüğünü doğrula.
4. Tüm devre takılıyken **10–15 dk ısındıktan** sonra, pencere açık temiz havada:
   - Dashboard'dan **`CAL`** butonuna bas, **veya**
   - Fiziksel butonu **`7–10.5 sn`** (`HOLD: CALIBRATE!`) basılı tutup bırak.
   - *(Tam yük altındaki yeni baz değeri EEPROM'a kalıcı kaydedilir.)*
