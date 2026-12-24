#ifndef MQ135_MODEL_H
#define MQ135_MODEL_H

#include <Arduino.h>
#include <math.h>

// =====================================================================
// === EL ILE DUZENLENEBILECEK AYARLAR (Tum MQ-135 sabitleri burada) ===
// =====================================================================

// 1) Varsayilan temiz hava bazi (A0 analog degeri, 0-1023)
//    Elle degistirip yuklemek icin sadece bu sayiyi guncelleyin.
//    Not: Seri porttan `BASE <n>` veya 7 sn buton basili tutma ile
//    EEPROM'a yazilan deger bu varsayilanin ustune yazar.
static const int16_t MQ_DEFAULT_BASELINE   = 90;

// 2) Referans kalibrasyon kosullari (DHT11 okuma varsa CAL sirasinda guncellenir)
static const float   MQ_DEFAULT_BASE_TEMP  = 22.0f;  // °C
static const float   MQ_DEFAULT_BASE_HUM   = 35.0f;  // % RH

// 3) Bilimsel Rs / Rs_baz esik oranlari (dusuk oran = daha kirli hava)
//    Referans: Hanwei/Winsen MQ-135 Fig. 3 + Davide Gironi power-law egimi
//      B = 90 iken: 0.73 -> ~119 A0 (~1000 ppm eCO2)
//                   0.57 -> ~150 A0 (~2000 ppm eCO2)
static const float   MQ_DEFAULT_WARN_RATIO = 0.73f;
static const float   MQ_DEFAULT_CRIT_RATIO = 0.57f;

//    Histerezis payi: Alarmdan cikis icin oranın bu kadar toparlanmasi gerekir
static const float   MQ_HYST_RATIO         = 0.05f;

// 4) eCO2 vekil indeksi (proxy) sabitleri:
//      eCO2 ≈ MQ_ECO2_BASE_PPM * (Rs / Rs_baz)^(-MQ_POWER_EXPONENT)
static const float   MQ_ECO2_BASE_PPM      = 420.0f;  // Dis ortam temiz hava referansi
static const float   MQ_POWER_EXPONENT     = 2.769f;  // Hanwei Fig. 3 / Gironi CO2 egimi (b)

// 5) GeorgK (GeorgK/MQ135) sicaklik & nem duzeltmesi:
//    0 = KAPALI (varsayilan; GeorgK'nin kendi TODO uyarisi ve DHT11 +/-2C, +/-5%RH
//        toleransi nedeniyle deney disi gurultuyu buyutmemesi icin kapali gelir)
//    1 = ACIK   (seri porttan `THCOMP ON` / `THCOMP OFF` ile de degistirilebilir)
static const uint8_t MQ_DEFAULT_TH_COMP    = 0;

//    GeorgK/MQ135 polinom katsayilari (20C, 33%RH civarina gore yaklasim):
//      factor = CORA * t^2 - CORB * t + CORC - (h - 33.0) * CORD
static const float   MQ_CORA               = 0.00035f;
static const float   MQ_CORB               = 0.02718f;
static const float   MQ_CORC               = 1.39538f;
static const float   MQ_CORD               = 0.0018f;

// 6) Acilis isinma suresi (ms) — bu sure boyunca buzzer kesinlikle OTMEZ
//    (LCD geri sayim gosterir, CSV kaydi devam eder).
//    0UL yapilirsa kapatilir; 90000UL yapilirsa 90 sn olur.
static const unsigned long MQ_WARMUP_MS    = 60000UL;  // 60 sn

// =====================================================================
// === HESAPLAMA FONKSIYONLARI (Gerekmedikce degistirmeyin) ============
// =====================================================================

// Boyutsuz sensor direnci: Rs / RL = (1023 / ADC) - 1
// RL ve besleme voltaji (Vc), oran alindiginda birbirini goturur.
static inline float mqNormRs(int adc) {
  if (adc < 1)    adc = 1;
  if (adc > 1022) adc = 1022;
  return (1023.0f / (float)adc) - 1.0f;
}

// GeorgK sicaklik ve nem duzeltme katsayisi
static inline float mqTHFactor(float tempC, float humPct) {
  if (isnan(tempC) || isnan(humPct)) return 1.0f;
  if (tempC < 5.0f)   tempC = 5.0f;
  if (tempC > 45.0f)  tempC = 45.0f;
  if (humPct < 15.0f) humPct = 15.0f;
  if (humPct > 90.0f) humPct = 90.0f;

  float f = (MQ_CORA * tempC * tempC) - (MQ_CORB * tempC) + MQ_CORC
            - ((humPct - 33.0f) * MQ_CORD);
  if (f < 0.65f) f = 0.65f;
  if (f > 1.50f) f = 1.50f;
  return f;
}

// Temiz hava bazina gore normalize Rs / Rs_baz orani
static inline float mqCalcRatio(int adcNow, int adcBase,
                                bool thComp,
                                float tNow, float hNow,
                                float tBase, float hBase) {
  float rsNow  = mqNormRs(adcNow);
  float rsBase = mqNormRs(adcBase);
  if (rsBase <= 0.001f) return 1.0f;

  float ratio = rsNow / rsBase;
  if (thComp && !isnan(tNow) && !isnan(hNow)) {
    float fBase = mqTHFactor(tBase, hBase);
    float fNow  = mqTHFactor(tNow, hNow);
    if (fNow > 0.01f) {
      ratio *= (fBase / fNow);
    }
  }

  if (ratio < 0.05f) ratio = 0.05f;
  if (ratio > 3.0f)  ratio = 3.0f;
  return ratio;
}

// eCO2 vekil indeksi (ppm) — laboratuvar CO2 olcumu degil, trend/uyari indeksidir
static inline int mqCalcEco2(float ratio) {
  if (ratio < 0.05f) ratio = 0.05f;
  float ppm = MQ_ECO2_BASE_PPM * pow(ratio, -MQ_POWER_EXPONENT);
  if (ppm < 300.0f)  ppm = 300.0f;
  if (ppm > 9999.0f) ppm = 9999.0f;
  return (int)(ppm + 0.5f);
}

// Verilen hedef Rs / Rs_baz oranina karsilik gelen A0 (0-1023) degerini hesapla
static inline int mqRatioToAdc(int adcBase, float targetRatio) {
  if (targetRatio < 0.05f) targetRatio = 0.05f;
  float rsTarget = mqNormRs(adcBase) * targetRatio;
  int adc = (int)(1023.0f / (rsTarget + 1.0f) + 0.5f);
  if (adc < 1)    adc = 1;
  if (adc > 1022) adc = 1022;
  return adc;
}

#endif // MQ135_MODEL_H
