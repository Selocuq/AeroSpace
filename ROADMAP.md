# AeroSpace — Yol Haritası & Uygulanabilir Gelecek Fikirleri (`ROADMAP`)

Bu dosya, proje boyunca konuşulan ancak henüz koda/donanıma geçirilmemiş **uygulanabilir fikirleri, iyileştirme önerilerini ve sonraki adım planlarını** tek yerde toplar.

---

## 1. Deney & Bilimsel Doğrulama

- [ ] **Tek Parça Havalandırma İyileşme Kaydı (`E15+`):**
  - Pencere açılmadan 2 dk önce kaydı başlat → `VENT` komutunu aç → `15 dk` çapraz havalandırma yap → pencere kapandıktan sonra 5 dk daha devam et.
  - Grafikte yeşil gölgeli `Ventilation Active` alanı ve otomatik **`% düşüş`** (`≥ %40` hedef) hesabı doğrudan görünecektir.
- [ ] **Laboratuvar Referans Doğrulaması *(erişim sağlandığında)*:**
  - **Dijital Multimetre (DMM):** Arduino `5V` pininin gerçek yük altı voltajı ve MQ-135 modülü arkasındaki SMD `RL` yük direncinin ölçülmesi.
  - **Kalibrasyonlu Dijital Termo-Higrometre (ör. Testo/Fluke):** DHT11 ile yan yana 15–20 dk ölçüm alıp yazılımdaki `tempOffset` ve nem hata payının gerçek veriyle belirlenmesi.
  - **Taşınabilir NDIR $\text{CO}_2$ / IAQ Ölçer *(labda varsa)*:** 1–2 saatlik tek kapalı oda + havalandırma deneyinde AeroSpace (`Rs/Rs_baz`) ile gerçek $\text{CO}_2$ (ppm) eğrilerinin aynı eksende kıyaslanması.
- [ ] **`GeorgK` T/RH Düzeltmesi A/B Deneyi:**
  - Aynı veride `THCOMP OFF` vs `THCOMP ON` karşılaştırması yaparak DHT11 ile yapılan düzeltmenin gerçekten baz kaymasını azaltıp azaltmadığının test edilmesi.
- [ ] **Zaman ve Mekan Karşılaştırmaları:**
  - Öğle vs akşam/gece inversiyonu farkı (`E01`, `E06`, `E12`, `E13` verilerini tamamlayan gündüz/sabah ölçümleri).
  - Küçük kapalı yurt odası vs geniş koridor/fuar salonu davranışı.

---

## 2. Web Dashboard & Analiz Aracı İyileştirmeleri

- [ ] **Deney Geçmişi Tablosu (Trial Log):**
  - Dashboard'ın altında kayıtlı tüm deneylerin filtrelenebilir özet tablosu (`No | Saat | Mekan | Havalandırma | MQ Min/Ort/Tepe | T/RH | Not | PNG`).
- [ ] **2 Deney Kıyaslama Grafiği ("Öncesi vs Sonrası"):**
  - Seçilen iki kaydı (ör. `E13 Kapalı` vs `E14 Havalandırıldı`) tek tıkla yan yana / üst üste 300 DPI kıyaslama PNG'sine dönüştürme.
- [ ] **Ayarlanabilir Hareketli Ortalama Penceresi (`MQ_BUF_SIZE`):**
  - Kısa dış hava/rüzgar sıçramalarını daha fazla yumuşatmak için `10` örneklik pencereyi `20` veya `30`'a çıkarabilme (veya seri komutla ayarlama).
- [ ] **Otomatik `CAL` Zamanlayıcı / İsteğe Bağlı `tempOffset` Kalibrasyonu:**
  - Dashboard üzerinden referans termometre değeri girildiğinde yeni `OFFSET`'in otomatik hesaplanması.

---

## 3. Donanım & Mekanik İyileştirmeler (`v3.0`)

- [ ] **3D Yazıcıyla Havalandırmalı Kutu Üretimi:**
  - Emirhan'ın 3D modeline göre konvektif hava akışlı koruyucu muhafaza basılması.
  - MQ-135 ısıtıcısı (~300 °C) ile DHT11 arasına fiziksel **ısıl ayırıcı bölme** konulması (sıcaklık ofseti ihtiyacını azaltır).
- [ ] **Kablo Karmaşasını Azaltma:**
  - Breadboard'dan delikli plakete (lehimli prototip) geçiş veya **Arduino Nano** kullanarak USB-B kablo ağırlığı/eğilme sorununun çözülmesi.
  - Kutu içinde powerbank / güç girişinin sabitlenmesi ve LCD'nin ön yüze gömülmesi.
- [ ] **Alternatif Sensör Kıyaslaması / Yükseltme:**
  - **Gerçek $\text{CO}_2$ (NDIR):** `SCD40` / `SCD41`, `SCD30` veya `MH-Z19B/C`.
  - **Dijital VOC / eCO₂ (I2C):** `CCS811` *(ilk proposal'da vardı)*, `SGP30` veya `BME680`.
  - **Daha Hassas Sıcaklık & Nem:** `BME280`, `SHT31` veya `DHT22`.

---

## 4. Video, Sunum & GitHub Pages Tamamlama

- [ ] **Video Linklerinin Eklenmesi:**
  - Kurulum videosu (*Circuit Assembly*), çalışan prototip demosu ve yurt odası havalandırma testi videolarının YouTube Unlisted olarak yüklenmesi ve `README.md` + `docs/index.html` placeholder'larının güncellenmesi.
- [ ] **Fuar Günü Hızlı Hazırlık Listesi:**
  - Cihazı masada **10–15 dk önceden** aç.
  - Salon havasına oturunca `7–10.5 sn` buton basıp **`CAL`** yap.
  - Jüri sunumunda `DEMO ON` (30 sn hatırlatma) veya kalabalık gürültüde `QUIET [Q]` kullan.
- [ ] **GitHub Pages Görsel İyileştirme:**
  - Yeni `E01–E14` grafiklerinden en güçlü 2–3 tanesinin `docs/assets/` içine seçilip web vitrininde öne çıkarılması.
