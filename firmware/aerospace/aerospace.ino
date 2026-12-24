#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <EEPROM.h>
#include <avr/pgmspace.h>
#include <math.h>
#include "mq135_model.h"

// ======================== PIN TANIMLARI ========================
const uint8_t PIN_MQ135  = A0;
const uint8_t PIN_DHT    = A1;
const uint8_t PIN_BUZZER = A2;
const uint8_t PIN_BUTTON = A3;
const uint8_t LCD_ADDR   = 0x27; // SDA/SCL (AREF ustu -> dahili A4/A5)

// ======================== DONANIM NESNELERI ====================
DHT dht(PIN_DHT, DHT11);
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);

// ======================== ENUM VE YAPILAR ======================
enum OpMode : uint8_t {
  MODE_NORMAL = 0, // [N] Standart pencere havalandirmasi
  MODE_WINTER = 1, // [W] Kisa capraz havalandirma (3-5 dk)
  MODE_QUIET  = 2  // [Q] Gece/gurultu modu (buzzer kapali)
};

enum AlertLevel : uint8_t {
  LEVEL_GOOD = 0,
  LEVEL_WARN = 1,
  LEVEL_CRIT = 2
};

enum AlertSource : uint8_t {
  SRC_NONE = 0,
  SRC_GAS  = 1,
  SRC_HUM  = 2,
  SRC_TEMP = 3
};

struct Config {
  uint8_t  magic;
  int16_t  baseline;      // Temiz hava MQ-135 bazi (varsayilan mq135_model.h -> 90)
  float    warnRatio;     // Rs/Rs_baz uyari orani (varsayilan 0.73 ~ 1000 ppm)
  float    critRatio;     // Rs/Rs_baz kritik orani (varsayilan 0.57 ~ 2000 ppm)
  float    baseTempC;     // Kalibrasyon anindaki sicaklik (C)
  float    baseHumPct;    // Kalibrasyon anindaki bagil nem (% RH)
  float    tempOffset;    // DHT11 sicaklik ofseti (varsayilan -2.5 C)
  uint16_t logIntervalS;  // Seri CSV kayit araligi (sn, varsayilan 5)
  uint8_t  mode;          // OpMode
  uint8_t  demoMode;      // 0 = normal (5 dk hatirlatma), 1 = demo (30 sn)
  uint8_t  thComp;        // 0 = GeorgK T/RH duzeltmesi kapali, 1 = acik
};

const uint8_t CFG_MAGIC = 0xA6;
Config cfg;

// ======================== ZAMAN SABITLERI ======================
const unsigned long MQ_SAMPLE_MS       = 500;
const unsigned long DHT_SAMPLE_MS      = 2500;
const unsigned long LCD_REFRESH_MS     = 500;
const unsigned long ALERT_PAGE_FLIP_MS = 3000;
const unsigned long PAGE_TIMEOUT_MS    = 10000;
const unsigned long SNOOZE_DURATION_MS = 15UL * 60UL * 1000UL; // 15 dk
const unsigned long REMIND_NORMAL_MS   = 5UL * 60UL * 1000UL;  // 5 dk
const unsigned long REMIND_DEMO_MS     = 30UL * 1000UL;        // 30 sn
const uint8_t       MAX_ALERT_BURSTS   = 4;

// ======================== FILTRE VE SENSOR DURUMU ==============
const uint8_t MQ_BUF_SIZE = 10;
int     mqBuf[MQ_BUF_SIZE];
uint8_t mqIdx   = 0;
uint8_t mqCount = 0;
long    mqSum   = 0;

int   mqRaw      = MQ_DEFAULT_BASELINE;
int   mqAvg      = MQ_DEFAULT_BASELINE;
int   mqPeak     = MQ_DEFAULT_BASELINE;
float mqRatio    = 1.0f;
int   mqEco2     = (int)MQ_ECO2_BASE_PPM;
float tempC      = NAN;
float humPct     = NAN;
bool  dhtValid   = false;

AlertLevel  gasLevel     = LEVEL_GOOD;
AlertLevel  humLevel     = LEVEL_GOOD;
AlertLevel  tempLevel    = LEVEL_GOOD;
AlertLevel  overallLevel = LEVEL_GOOD;
AlertSource activeSource = SRC_NONE;

// ======================== ALARM & BUZZER DURUMU ================
bool          snoozed         = false;
unsigned long snoozeUntilMs   = 0;
uint8_t       burstCount      = 0;
unsigned long lastBurstMs     = 0;

// Bloklamayan buzzer desen oynatici
uint8_t       bzRepeatsLeft   = 0;
unsigned int  bzOnMs          = 150;
unsigned int  bzOffMs         = 120;
bool          bzIsOn          = false;
unsigned long bzTimerMs       = 0;

// ======================== HAVALANDIRMA ZAMANLAYICI =============
bool          ventActive      = false;
unsigned long ventStartMs     = 0;
int           ventPeakMq      = 0;
bool          ventGoalHit     = false;

// ======================== LCD & BUTON DURUMU ===================
uint8_t       uiPage          = 0; // 0=Ana, 1=Talimat, 2=Istatistik/Vent
unsigned long lastInteraction = 0;
unsigned long flashUntilMs    = 0;
char          flashLine0[17]  = "";
char          flashLine1[17]  = "";

bool          btnLastReading  = HIGH;
bool          btnStableState  = HIGH;
unsigned long btnDebounceMs   = 0;
unsigned long btnPressStartMs = 0;
uint8_t       btnHoldStage    = 0; // 0=kisa, 1=mod, 2=vent, 3=cal, 4=iptal

// ======================== ZAMANLAYICILAR =======================
unsigned long lastMqMs        = 0;
unsigned long lastDhtMs       = 0;
unsigned long lastLcdMs       = 0;
unsigned long lastLogMs       = 0;
bool          warmupDone      = (MQ_WARMUP_MS == 0UL);

bool isWarmingUp(unsigned long now) {
  return !warmupDone && (now < MQ_WARMUP_MS);
}

// Seri komut tamponu
char    cmdBuf[36];
uint8_t cmdLen = 0;

// ======================== YARDIMCI FONKSIYONLAR ================
void loadDefaultConfig() {
  cfg.magic        = CFG_MAGIC;
  cfg.baseline     = MQ_DEFAULT_BASELINE;
  cfg.warnRatio    = MQ_DEFAULT_WARN_RATIO;
  cfg.critRatio    = MQ_DEFAULT_CRIT_RATIO;
  cfg.baseTempC    = MQ_DEFAULT_BASE_TEMP;
  cfg.baseHumPct   = MQ_DEFAULT_BASE_HUM;
  cfg.tempOffset   = -2.5f;
  cfg.logIntervalS = 5;
  cfg.mode         = MODE_NORMAL;
  cfg.demoMode     = 0;
  cfg.thComp       = MQ_DEFAULT_TH_COMP;
}

void saveConfig() {
  EEPROM.put(0, cfg);
}

void loadConfig() {
  EEPROM.get(0, cfg);
  if (cfg.magic != CFG_MAGIC || cfg.baseline < 20 || cfg.baseline > 950 ||
      isnan(cfg.warnRatio) || isnan(cfg.critRatio) ||
      cfg.warnRatio < 0.30f || cfg.warnRatio > 0.95f ||
      cfg.critRatio < 0.20f || cfg.critRatio > (cfg.warnRatio - 0.05f) ||
      isnan(cfg.baseTempC) || isnan(cfg.baseHumPct) ||
      cfg.logIntervalS < 1 || cfg.logIntervalS > 600 ||
      cfg.mode > MODE_QUIET || cfg.thComp > 1) {
    loadDefaultConfig();
    saveConfig();
  }
}

void triggerBuzzerPattern(uint8_t count, unsigned int onMs, unsigned int offMs) {
  if (count == 0) return;
  bzRepeatsLeft = count;
  bzOnMs        = onMs;
  bzOffMs       = offMs;
  bzIsOn        = true;
  bzTimerMs     = millis();
  digitalWrite(PIN_BUZZER, HIGH);
}

void updateBuzzer(unsigned long now) {
  if (bzRepeatsLeft == 0) return;
  if (bzIsOn) {
    if (now - bzTimerMs >= bzOnMs) {
      digitalWrite(PIN_BUZZER, LOW);
      bzIsOn = false;
      bzTimerMs = now;
      bzRepeatsLeft--;
    }
  } else {
    if (now - bzTimerMs >= bzOffMs) {
      digitalWrite(PIN_BUZZER, HIGH);
      bzIsOn = true;
      bzTimerMs = now;
    }
  }
}

void playAlertPattern(AlertSource src) {
  if (src == SRC_GAS) {
    triggerBuzzerPattern(3, 140, 110); // 3 kisa bip = Gaz
  } else if (src == SRC_HUM) {
    triggerBuzzerPattern(2, 140, 110); // 2 kisa bip = Nem
  } else if (src == SRC_TEMP) {
    triggerBuzzerPattern(1, 450, 100); // 1 uzun bip = Sicaklik
  }
}

void showFlashP(const char* l0_P, const char* l1_P, unsigned long durMs) {
  strncpy_P(flashLine0, l0_P, 16); flashLine0[16] = '\0';
  strncpy_P(flashLine1, l1_P, 16); flashLine1[16] = '\0';
  flashUntilMs = millis() + durMs;
}

void showFlashRAM(const char* l0, const char* l1, unsigned long durMs) {
  strncpy(flashLine0, l0, 16); flashLine0[16] = '\0';
  strncpy(flashLine1, l1, 16); flashLine1[16] = '\0';
  flashUntilMs = millis() + durMs;
}

void lcdPrintRow(uint8_t row, const char* text) {
  char padded[17];
  uint8_t i = 0;
  while (i < 16 && text[i] != '\0') {
    padded[i] = text[i];
    i++;
  }
  while (i < 16) padded[i++] = ' ';
  padded[16] = '\0';
  lcd.setCursor(0, row);
  lcd.print(padded);
}

void lcdPrintRowP(uint8_t row, const char* text_P) {
  char buf[17];
  strncpy_P(buf, text_P, 16);
  buf[16] = '\0';
  lcdPrintRow(row, buf);
}

char modeChar() {
  if (cfg.mode == MODE_WINTER) return 'W';
  if (cfg.mode == MODE_QUIET)  return 'Q';
  return 'N';
}

const __FlashStringHelper* modeNameF() {
  if (cfg.mode == MODE_WINTER) return F("WINTER");
  if (cfg.mode == MODE_QUIET)  return F("QUIET");
  return F("NORMAL");
}

const char* modeNameP() {
  if (cfg.mode == MODE_WINTER) return PSTR("WINTER");
  if (cfg.mode == MODE_QUIET)  return PSTR("QUIET");
  return PSTR("NORMAL");
}

const __FlashStringHelper* levelNameF(AlertLevel lv) {
  if (lv == LEVEL_CRIT) return F("CRIT");
  if (lv == LEVEL_WARN) return F("WARN");
  return F("GOOD");
}

const char* levelNameP(AlertLevel lv) {
  if (lv == LEVEL_CRIT) return PSTR("CRIT");
  if (lv == LEVEL_WARN) return PSTR("WARN");
  return PSTR("GOOD");
}

// ======================== SENSOR & ESIK MANTIGI ================
void updateMqMetrics() {
  mqRatio = mqCalcRatio(
      mqAvg, cfg.baseline,
      cfg.thComp == 1,
      dhtValid ? tempC : NAN, dhtValid ? humPct : NAN,
      cfg.baseTempC, cfg.baseHumPct);
  mqEco2 = mqCalcEco2(mqRatio);
}

void sampleMQ135() {
  mqRaw = analogRead(PIN_MQ135);
  if (mqCount < MQ_BUF_SIZE) {
    mqBuf[mqIdx] = mqRaw;
    mqSum += mqRaw;
    mqCount++;
  } else {
    mqSum -= mqBuf[mqIdx];
    mqBuf[mqIdx] = mqRaw;
    mqSum += mqRaw;
  }
  mqIdx = (mqIdx + 1) % MQ_BUF_SIZE;
  mqAvg = (int)(mqSum / mqCount);
  if (mqAvg > mqPeak) mqPeak = mqAvg;
  if (ventActive && mqAvg > ventPeakMq) ventPeakMq = mqAvg;
  updateMqMetrics();
}

void sampleDHT() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {
    humPct   = h;
    tempC    = t + cfg.tempOffset;
    dhtValid = true;
    updateMqMetrics();
  }
}

void evaluateLevels(unsigned long now) {
  float warnExit = cfg.warnRatio + MQ_HYST_RATIO;
  float critExit = cfg.critRatio + MQ_HYST_RATIO;
  if (warnExit > 0.98f) warnExit = 0.98f;
  if (critExit > cfg.warnRatio) critExit = cfg.warnRatio;

  // 1) MQ-135 Rs/Rs_baz oran histerezisi (dusuk oran = kirli hava)
  if (gasLevel == LEVEL_GOOD) {
    if (mqRatio <= cfg.critRatio)      gasLevel = LEVEL_CRIT;
    else if (mqRatio <= cfg.warnRatio) gasLevel = LEVEL_WARN;
  } else if (gasLevel == LEVEL_WARN) {
    if (mqRatio <= cfg.critRatio)      gasLevel = LEVEL_CRIT;
    else if (mqRatio > warnExit)       gasLevel = LEVEL_GOOD;
  } else {
    if (mqRatio > warnExit)            gasLevel = LEVEL_GOOD;
    else if (mqRatio > critExit)       gasLevel = LEVEL_WARN;
  }

  // 2) Nem histerezis (Ideal 35-60, High Warn 61-69, High Crit >=70;
  //    Dusuk Kritik: NORMAL/QUIET <30%, WINTER [W] <25%)
  if (dhtValid) {
    float humLowCrit = (cfg.mode == MODE_WINTER) ? 25.0f : 30.0f;
    float humLowExit = humLowCrit + 3.0f;
    if (humLevel == LEVEL_CRIT) {
      if (humPct >= humLowExit && humPct <= 66.0f) {
        humLevel = (humPct >= 35.0f && humPct <= 60.0f) ? LEVEL_GOOD : LEVEL_WARN;
      }
    } else if (humLevel == LEVEL_WARN) {
      if (humPct < humLowCrit || humPct >= 70.0f)   humLevel = LEVEL_CRIT;
      else if (humPct >= 36.0f && humPct <= 58.0f) humLevel = LEVEL_GOOD;
    } else {
      if (humPct < humLowCrit || humPct >= 70.0f)   humLevel = LEVEL_CRIT;
      else if (humPct < 35.0f || humPct > 60.0f)   humLevel = LEVEL_WARN;
    }

    // 3) Sicaklik histerezis (Ideal 19-25, Warn 17-18.9/25.1-27.9, Crit <17 veya >=28)
    if (tempLevel == LEVEL_CRIT) {
      if (tempC >= 17.5f && tempC <= 27.0f) {
        tempLevel = (tempC >= 19.0f && tempC <= 25.0f) ? LEVEL_GOOD : LEVEL_WARN;
      }
    } else if (tempLevel == LEVEL_WARN) {
      if (tempC < 17.0f || tempC >= 28.0f)         tempLevel = LEVEL_CRIT;
      else if (tempC >= 19.5f && tempC <= 24.5f)   tempLevel = LEVEL_GOOD;
    } else {
      if (tempC < 17.0f || tempC >= 28.0f)         tempLevel = LEVEL_CRIT;
      else if (tempC < 19.0f || tempC > 25.0f)     tempLevel = LEVEL_WARN;
    }
  }

  // Genel seviye ve oncelikli kaynak: GAS > HUM > TEMP
  AlertLevel prevOverall = overallLevel;
  overallLevel = LEVEL_GOOD;
  activeSource = SRC_NONE;

  if (gasLevel == LEVEL_CRIT)       { overallLevel = LEVEL_CRIT; activeSource = SRC_GAS;  }
  else if (humLevel == LEVEL_CRIT)  { overallLevel = LEVEL_CRIT; activeSource = SRC_HUM;  }
  else if (tempLevel == LEVEL_CRIT) { overallLevel = LEVEL_CRIT; activeSource = SRC_TEMP; }
  else if (gasLevel == LEVEL_WARN)  { overallLevel = LEVEL_WARN; activeSource = SRC_GAS;  }
  else if (humLevel == LEVEL_WARN)  { overallLevel = LEVEL_WARN; activeSource = SRC_HUM;  }
  else if (tempLevel == LEVEL_WARN) { overallLevel = LEVEL_WARN; activeSource = SRC_TEMP; }

  // Snooze suresi doldu mu?
  if (snoozed && (long)(now - snoozeUntilMs) >= 0) {
    snoozed = false;
  }

  // Normale donunce alarm sayaci ve snooze sifirlanir
  if (overallLevel != LEVEL_CRIT) {
    burstCount = 0;
    snoozed    = false;
    return;
  }

  // Ilk acilis isinma suresi (varsayilan 60 sn) boyunca buzzer sessiz kalir
  if (isWarmingUp(now)) {
    burstCount = 0;
    return;
  }

  // Kritik duruma yeni gecildiyse veya hatirlatma zamani geldiyse
  unsigned long remindMs = cfg.demoMode ? REMIND_DEMO_MS : REMIND_NORMAL_MS;
  bool canSound = (cfg.mode != MODE_QUIET) && !snoozed && (burstCount < MAX_ALERT_BURSTS);

  if (canSound) {
    if (prevOverall != LEVEL_CRIT || burstCount == 0) {
      playAlertPattern(activeSource);
      burstCount = 1;
      lastBurstMs = now;
    } else if (now - lastBurstMs >= remindMs) {
      playAlertPattern(activeSource);
      burstCount++;
      lastBurstMs = now;
    }
  }
}

int calcVentDropPct() {
  int denom = ventPeakMq - cfg.baseline;
  if (denom <= 10) return 0;
  long pct = ((long)(ventPeakMq - mqAvg) * 100L) / denom;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return (int)pct;
}

void updateVentilationTimer(unsigned long now) {
  if (!ventActive) return;
  int dropPct = calcVentDropPct();
  if (!ventGoalHit && dropPct >= 40) {
    ventGoalHit = true;
    if (cfg.mode != MODE_QUIET) triggerBuzzerPattern(2, 80, 80);
    showFlashP(PSTR("VENT GOAL >=40%!"), PSTR("AIR RECOVERED"), 3000);
    Serial.println(F("# EVENT: VENT_GOAL_REACHED (>=40% drop)"));
  }
  if ((now - ventStartMs) >= 900000UL) {
    Serial.print(F("# EVENT: VENT_15M_DONE drop_pct="));
    Serial.println(dropPct);
    ventActive = false;
    if (dropPct >= 40) {
      showFlashP(PSTR("VENT DONE: GOOD"), PSTR("DROP >= 40% OK"), 3500);
    } else {
      showFlashP(PSTR("VENT 15m LOW!"), PSTR("CHECK AIRFLOW"), 3500);
    }
  }
}

void toggleVentTimer() {
  if (!ventActive) {
    ventActive  = true;
    ventStartMs = millis();
    ventPeakMq  = mqAvg;
    ventGoalHit = false;
    uiPage      = 2;
    lastInteraction = millis();
    if (cfg.mode != MODE_QUIET) triggerBuzzerPattern(1, 90, 60);
    showFlashP(PSTR("VENT TIMER START"), PSTR("GOAL: -40% / 15m"), 2000);
    Serial.println(F("# EVENT: VENT_STARTED"));
  } else {
    int dropPct = calcVentDropPct();
    ventActive = false;
    char l0[17], l1[17];
    strcpy_P(l0, PSTR("VENT TIMER STOP"));
    snprintf_P(l1, sizeof(l1), PSTR("DROP: %d%%"), dropPct);
    showFlashRAM(l0, l1, 2000);
    Serial.print(F("# EVENT: VENT_STOPPED drop_pct="));
    Serial.println(dropPct);
  }
}

// ======================== KALIBRASYON YARDIMCISI ===============
void calibrateBaseline(bool fromButton) {
  cfg.baseline = mqAvg;
  mqPeak       = mqAvg;
  if (dhtValid) {
    cfg.baseTempC  = tempC;
    cfg.baseHumPct = humPct;
  }
  saveConfig();
  updateMqMetrics();

  if (cfg.mode != MODE_QUIET) {
    triggerBuzzerPattern(2, 90, 70);
  }
  char l0[17], l1[17];
  strcpy_P(l0, PSTR("CALIBRATED OK!"));
  snprintf_P(l1, sizeof(l1), PSTR("NEW BASE: %d"), cfg.baseline);
  showFlashRAM(l0, l1, 2500);

  if (fromButton) Serial.print(F("# EVENT: CAL_BTN baseline="));
  else            Serial.print(F("# OK: baseline="));
  Serial.print(cfg.baseline);
  Serial.print(F(" baseT="));
  Serial.print(cfg.baseTempC, 1);
  Serial.print(F(" baseH="));
  Serial.println(cfg.baseHumPct, 1);
}

// ======================== BUTON KONTROLU =======================
// Birakma tabanli (release-based) kademeli kontrol:
//   <1.5s  : Sessize al (CRIT ise 15m) veya LCD sayfa degistir
//   1.5-3.5s: Mod degistir (Normal -> Winter -> Quiet)
//   3.5-7s : Havalandirma sayacini baslat/durdur
//   7-10.5s: Temiz hava kalibrasyonu (CAL -> EEPROM)
//   >=10.5s: Iptal (guvenlik icin hicbir islem yapilmaz)
void handleButton(unsigned long now) {
  bool reading = digitalRead(PIN_BUTTON);
  if (reading != btnLastReading) {
    btnDebounceMs = now;
    btnLastReading = reading;
  }

  if (now - btnDebounceMs > 40) {
    if (reading != btnStableState) {
      btnStableState = reading;
      if (btnStableState == LOW) {
        btnPressStartMs = now;
        btnHoldStage    = 0;
      } else {
        uint8_t actStage = btnHoldStage;
        btnHoldStage = 0;
        lastInteraction = now;

        if (actStage == 0) {
          if (overallLevel == LEVEL_CRIT && !snoozed && cfg.mode != MODE_QUIET) {
            snoozed = true;
            snoozeUntilMs = now + SNOOZE_DURATION_MS;
            bzRepeatsLeft = 0;
            digitalWrite(PIN_BUZZER, LOW);
            showFlashP(PSTR("ALARM MUTED 15m"), PSTR("VENTILATE ROOM!"), 2000);
            Serial.println(F("# EVENT: ALARM_SNOOZED_15M"));
          } else {
            uiPage = (uiPage + 1) % 3;
          }
        } else if (actStage == 1) {
          cfg.mode = (cfg.mode + 1) % 3;
          saveConfig();
          if (cfg.mode != MODE_QUIET) triggerBuzzerPattern(1, 70, 50);
          char l0[17], l1[17];
          snprintf_P(l0, sizeof(l0), PSTR("MODE: %S"), modeNameP());
          if (cfg.mode == MODE_NORMAL)      strcpy_P(l1, PSTR("VENT 10-15m WIN"));
          else if (cfg.mode == MODE_WINTER) strcpy_P(l1, PSTR("BURST 3-5m W+D"));
          else                              strcpy_P(l1, PSTR("BUZZER MUTED"));
          showFlashRAM(l0, l1, 2000);
          Serial.print(F("# EVENT: MODE="));
          Serial.println(modeNameF());
        } else if (actStage == 2) {
          toggleVentTimer();
        } else if (actStage == 3) {
          calibrateBaseline(true);
        } else {
          showFlashP(PSTR("ACTION CANCELLED"), PSTR("NO CHANGE MADE"), 1500);
          Serial.println(F("# EVENT: BTN_CANCELLED"));
        }
      }
    }

    if (btnStableState == LOW) {
      unsigned long held = now - btnPressStartMs;
      uint8_t newStage = 0;
      if (held >= 10500UL)     newStage = 4;
      else if (held >= 7000UL) newStage = 3;
      else if (held >= 3500UL) newStage = 2;
      else if (held >= 1500UL) newStage = 1;

      if (newStage != btnHoldStage) {
        btnHoldStage = newStage;
        if (cfg.mode != MODE_QUIET) {
          if (newStage == 1)      triggerBuzzerPattern(1, 40, 40);
          else if (newStage == 2) triggerBuzzerPattern(2, 40, 60);
          else if (newStage == 3) triggerBuzzerPattern(1, 150, 50);
        }
      }
    }
  }
}

// ======================== LCD EKRAN CIZIMI =====================
void renderLCD(unsigned long now) {
  char l0[17];
  char l1[17];

  // Butona basili tutulurken canli kademe onizlemesi
  if (btnStableState == LOW && btnHoldStage > 0) {
    if (btnHoldStage == 1) {
      lcdPrintRowP(0, PSTR("HOLD: MODE"));
      lcdPrintRowP(1, PSTR("RELEASE TO NEXT"));
    } else if (btnHoldStage == 2) {
      lcdPrintRowP(0, PSTR("HOLD: VENT TIMER"));
      lcdPrintRowP(1, PSTR("RELEASE TO TOGGL"));
    } else if (btnHoldStage == 3) {
      lcdPrintRowP(0, PSTR("HOLD: CALIBRATE!"));
      lcdPrintRowP(1, PSTR("RELEASE=NEW BASE"));
    } else {
      lcdPrintRowP(0, PSTR("ACTION CANCELLED"));
      lcdPrintRowP(1, PSTR("RELEASE BUTTON"));
    }
    return;
  }

  if ((long)(flashUntilMs - now) > 0) {
    lcdPrintRow(0, flashLine0);
    lcdPrintRow(1, flashLine1);
    return;
  }

  if (uiPage != 0 && !ventActive && (now - lastInteraction >= PAGE_TIMEOUT_MS)) {
    uiPage = 0;
  }

  // Acilis isinma suresinde Sayfa 0 geri sayim gosterir
  if (uiPage == 0 && isWarmingUp(now)) {
    unsigned long remSec = (MQ_WARMUP_MS - now + 999UL) / 1000UL;
    snprintf_P(l0, sizeof(l0), PSTR("WARMUP %02lu:%02lu [%c]"), remSec / 60UL, remSec % 60UL, modeChar());
    snprintf_P(l1, sizeof(l1), PSTR("AQ:%-4d ~%4dppm"), mqAvg, mqEco2);
    lcdPrintRow(0, l0);
    lcdPrintRow(1, l1);
    return;
  }

  int r100 = (int)(mqRatio * 100.0f + 0.5f);

  if (uiPage == 0 && overallLevel != LEVEL_GOOD) {
    bool showTip = ((now / ALERT_PAGE_FLIP_MS) % 2 == 1);
    if (!showTip) {
      if (activeSource == SRC_GAS) {
        strcpy_P(l0, overallLevel == LEVEL_CRIT ? PSTR("! STALE AIR !") : PSTR("AIR: HEAVY"));
        snprintf_P(l1, sizeof(l1), PSTR("~%4d R:%d.%02d [%c]"), mqEco2, r100 / 100, r100 % 100, modeChar());
      } else if (activeSource == SRC_HUM) {
        strcpy_P(l0, humPct >= 60.0f ? PSTR("! HIGH HUMID !") : PSTR("! LOW HUMID !"));
        snprintf_P(l1, sizeof(l1), PSTR("RH:%d%%  AQ:%d"), (int)(humPct + 0.5f), mqAvg);
      } else {
        strcpy_P(l0, tempC >= 25.0f ? PSTR("! TOO WARM !") : PSTR("! TOO COLD !"));
        int t10 = (int)(tempC * 10.0f);
        snprintf_P(l1, sizeof(l1), PSTR("T:%d.%dC AQ:%d"), t10 / 10, abs(t10 % 10), mqAvg);
      }
    } else {
      if (cfg.mode == MODE_WINTER) {
        strcpy_P(l0, PSTR("BURST VENT 3-5m"));
        strcpy_P(l1, PSTR("WIN + DOOR OPEN"));
      } else if (cfg.mode == MODE_QUIET) {
        strcpy_P(l0, PSTR("OPEN DOOR SIDE"));
        strcpy_P(l1, PSTR("(QUIET MODE)"));
      } else {
        strcpy_P(l0, PSTR("OPEN WINDOW 10m"));
        if (snoozed) strcpy_P(l1, PSTR("MUTED (CHECK!)"));
        else if (overallLevel == LEVEL_CRIT) strcpy_P(l1, PSTR("BTN: MUTE 15m"));
        else strcpy_P(l1, PSTR("REFRESH AIR SOON"));
      }
    }
    lcdPrintRow(0, l0);
    lcdPrintRow(1, l1);
    return;
  }

  if (uiPage == 0) {
    snprintf_P(l0, sizeof(l0), PSTR("AIR:%-4S %4dppm"), levelNameP(overallLevel), mqEco2);
    if (dhtValid) {
      int t10 = (int)(tempC * 10.0f);
      snprintf_P(l1, sizeof(l1), PSTR("%2d.%dC %2d%%   [%c]"),
                 t10 / 10, abs(t10 % 10), (int)(humPct + 0.5f), modeChar());
    } else {
      snprintf_P(l1, sizeof(l1), PSTR("DHT:--.-C   [%c]"), modeChar());
    }
  } else if (uiPage == 1) {
    snprintf_P(l0, sizeof(l0), PSTR("MODE:%-6S %S"), modeNameP(), cfg.demoMode ? PSTR("DM") : PSTR("  "));
    if (cfg.mode == MODE_WINTER)      strcpy_P(l1, PSTR("BURST 3-5m W+D"));
    else if (cfg.mode == MODE_QUIET)  strcpy_P(l1, PSTR("QUIET: DOOR VENT"));
    else                              strcpy_P(l1, PSTR("VENT 10-15m WIN"));
  } else {
    if (ventActive) {
      unsigned long sec = (now - ventStartMs) / 1000UL;
      int dropPct = calcVentDropPct();
      snprintf_P(l0, sizeof(l0), PSTR("VENT %02lu:%02lu -%2d%%"), sec / 60UL, sec % 60UL, dropPct);
      snprintf_P(l1, sizeof(l1), PSTR("PK:%d -> AQ:%d"), ventPeakMq, mqAvg);
    } else {
      snprintf_P(l0, sizeof(l0), PSTR("BASE:%-3d AQ:%-4d"), cfg.baseline, mqAvg);
      snprintf_P(l1, sizeof(l1), PSTR("R:%d.%02d  ~%4dppm"), r100 / 100, r100 % 100, mqEco2);
    }
  }

  lcdPrintRow(0, l0);
  lcdPrintRow(1, l1);
}

// ======================== SERI CSV & KOMUTLAR ==================
void logCSV(unsigned long now) {
  unsigned long ventSec = ventActive ? (now - ventStartMs) / 1000UL : 0;
  int dropPct = ventActive ? calcVentDropPct() : 0;

  Serial.print(now);
  Serial.print(',');
  Serial.print(modeNameF());
  Serial.print(',');
  Serial.print(levelNameF(overallLevel));
  Serial.print(',');
  Serial.print(mqRaw);
  Serial.print(',');
  Serial.print(mqAvg);
  Serial.print(',');
  Serial.print(cfg.baseline);
  Serial.print(',');
  Serial.print(mqAvg - cfg.baseline);
  Serial.print(',');
  if (dhtValid) {
    Serial.print(tempC, 1);
    Serial.print(',');
    Serial.print(humPct, 1);
  } else {
    Serial.print(F("NAN,NAN"));
  }
  Serial.print(',');
  Serial.print(ventSec);
  Serial.print(',');
  Serial.print(dropPct);
  Serial.print(',');
  Serial.print(snoozed ? 1 : 0);
  Serial.print(',');
  Serial.print(mqRatio, 3);
  Serial.print(',');
  Serial.println(mqEco2);
}

void printStatus() {
  Serial.print(F("# STATUS base="));
  Serial.print(cfg.baseline);
  Serial.print(F(" warnR="));
  Serial.print(cfg.warnRatio, 2);
  Serial.print(F(" (A0="));
  Serial.print(mqRatioToAdc(cfg.baseline, cfg.warnRatio));
  Serial.print(F(") critR="));
  Serial.print(cfg.critRatio, 2);
  Serial.print(F(" (A0="));
  Serial.print(mqRatioToAdc(cfg.baseline, cfg.critRatio));
  Serial.print(F(") thComp="));
  Serial.print(cfg.thComp ? F("ON") : F("OFF"));
  Serial.print(F(" baseT="));
  Serial.print(cfg.baseTempC, 1);
  Serial.print(F(" baseH="));
  Serial.print(cfg.baseHumPct, 1);
  Serial.print(F(" offset="));
  Serial.print(cfg.tempOffset, 1);
  Serial.print(F(" ratio="));
  Serial.print(mqRatio, 3);
  Serial.print(F(" eCO2="));
  Serial.println(mqEco2);
}

void printHelp() {
  Serial.println(F("# === AEROSPACE v2.0 SERI KOMUTLARI ==="));
  Serial.println(F("# CAL | BASE <n> | STATUS | RESET | HELP"));
  Serial.println(F("# VENT | MUTE | MODE N|W|Q | DEMO ON|OFF"));
  Serial.println(F("# WARN <r> | CRIT <r> | THCOMP ON|OFF"));
  Serial.println(F("# OFFSET <f> | LOG <sn>"));
}

void processCommand(char* line) {
  for (uint8_t i = 0; line[i]; i++) {
    if (line[i] >= 'a' && line[i] <= 'z') line[i] -= 32;
  }

  if (strcmp_P(line, PSTR("HELP")) == 0) {
    printHelp();
  } else if (strcmp_P(line, PSTR("STATUS")) == 0) {
    printStatus();
  } else if (strcmp_P(line, PSTR("CAL")) == 0) {
    calibrateBaseline(false);
  } else if (strncmp_P(line, PSTR("BASE "), 5) == 0) {
    int b = atoi(line + 5);
    if (b >= 20 && b <= 950) {
      cfg.baseline = (int16_t)b;
      saveConfig();
      updateMqMetrics();
      char l0[17], l1[17];
      strcpy_P(l0, PSTR("BASE UPDATED"));
      snprintf_P(l1, sizeof(l1), PSTR("NEW BASE: %d"), cfg.baseline);
      showFlashRAM(l0, l1, 2000);
      Serial.print(F("# OK: baseline="));
      Serial.print(cfg.baseline);
      Serial.print(F(" warnA0="));
      Serial.print(mqRatioToAdc(cfg.baseline, cfg.warnRatio));
      Serial.print(F(" critA0="));
      Serial.println(mqRatioToAdc(cfg.baseline, cfg.critRatio));
    }
  } else if (strcmp_P(line, PSTR("VENT")) == 0) {
    toggleVentTimer();
  } else if (strcmp_P(line, PSTR("MUTE")) == 0) {
    snoozed = true;
    snoozeUntilMs = millis() + SNOOZE_DURATION_MS;
    bzRepeatsLeft = 0;
    digitalWrite(PIN_BUZZER, LOW);
    showFlashP(PSTR("ALARM MUTED 15m"), PSTR("VIA SERIAL"), 2000);
    Serial.println(F("# OK: muted 15m"));
  } else if (strncmp_P(line, PSTR("MODE "), 5) == 0) {
    char m = line[5];
    if (m == 'N') cfg.mode = MODE_NORMAL;
    else if (m == 'W') cfg.mode = MODE_WINTER;
    else if (m == 'Q') cfg.mode = MODE_QUIET;
    saveConfig();
    Serial.print(F("# OK: mode="));
    Serial.println(modeNameF());
  } else if (strcmp_P(line, PSTR("DEMO ON")) == 0) {
    cfg.demoMode = 1;
    saveConfig();
    showFlashP(PSTR("DEMO MODE: ON"), PSTR("REMIND: 30 sec"), 2000);
    Serial.println(F("# OK: demo=ON"));
  } else if (strcmp_P(line, PSTR("DEMO OFF")) == 0) {
    cfg.demoMode = 0;
    saveConfig();
    showFlashP(PSTR("DEMO MODE: OFF"), PSTR("REMIND: 5 min"), 2000);
    Serial.println(F("# OK: demo=OFF"));
  } else if (strcmp_P(line, PSTR("THCOMP ON")) == 0) {
    cfg.thComp = 1;
    saveConfig();
    updateMqMetrics();
    showFlashP(PSTR("T/RH COMP: ON"), PSTR("GEORGK FORMULA"), 2000);
    Serial.println(F("# OK: thComp=ON"));
  } else if (strcmp_P(line, PSTR("THCOMP OFF")) == 0) {
    cfg.thComp = 0;
    saveConfig();
    updateMqMetrics();
    showFlashP(PSTR("T/RH COMP: OFF"), PSTR("RAW Rs/Rs_baz"), 2000);
    Serial.println(F("# OK: thComp=OFF"));
  } else if (strncmp_P(line, PSTR("WARN "), 5) == 0) {
    float v = atof(line + 5);
    if (v >= 0.30f && v <= 0.95f && v > (cfg.critRatio + 0.05f)) {
      cfg.warnRatio = v;
      saveConfig();
      Serial.print(F("# OK: warnRatio="));
      Serial.print(cfg.warnRatio, 2);
      Serial.print(F(" (A0="));
      Serial.print(mqRatioToAdc(cfg.baseline, cfg.warnRatio));
      Serial.println(')');
    }
  } else if (strncmp_P(line, PSTR("CRIT "), 5) == 0) {
    float v = atof(line + 5);
    if (v >= 0.20f && v < (cfg.warnRatio - 0.05f)) {
      cfg.critRatio = v;
      saveConfig();
      Serial.print(F("# OK: critRatio="));
      Serial.print(cfg.critRatio, 2);
      Serial.print(F(" (A0="));
      Serial.print(mqRatioToAdc(cfg.baseline, cfg.critRatio));
      Serial.println(')');
    }
  } else if (strncmp_P(line, PSTR("OFFSET "), 7) == 0) {
    cfg.tempOffset = atof(line + 7);
    saveConfig();
    Serial.print(F("# OK: tempOffset="));
    Serial.println(cfg.tempOffset, 1);
  } else if (strncmp_P(line, PSTR("LOG "), 4) == 0) {
    int s = atoi(line + 4);
    if (s >= 1 && s <= 600) {
      cfg.logIntervalS = s;
      saveConfig();
      Serial.print(F("# OK: logIntervalS="));
      Serial.println(cfg.logIntervalS);
    }
  } else if (strcmp_P(line, PSTR("RESET")) == 0) {
    loadDefaultConfig();
    saveConfig();
    updateMqMetrics();
    showFlashP(PSTR("CONFIG RESET"), PSTR("DEFAULTS LOADED"), 2000);
    Serial.println(F("# OK: defaults restored"));
  } else if (line[0] != '\0') {
    Serial.println(F("# Bilinmeyen komut. HELP yazin."));
  }
}

void pollSerialCommands() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      cmdBuf[cmdLen] = '\0';
      processCommand(cmdBuf);
      cmdLen = 0;
    } else if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = c;
    }
  }
}

// ======================== SETUP & LOOP =========================
void setup() {
  Serial.begin(9600);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  loadConfig();
  mqRaw = mqAvg = mqPeak = cfg.baseline;
  dht.begin();

  Wire.begin();
  Wire.setWireTimeout(3000, true);
  lcd.init();
  lcd.backlight();
  lcd.clear();

  lcdPrintRowP(0, PSTR("AeroSpace v2.0"));
  lcdPrintRowP(1, PSTR("Rs/Rs_baz Model"));

  for (uint8_t i = 0; i < MQ_BUF_SIZE; i++) {
    sampleMQ135();
    delay(50);
  }
  mqPeak = mqAvg;
  sampleDHT();
  updateMqMetrics();

  if (cfg.mode != MODE_QUIET) {
    triggerBuzzerPattern(1, 90, 60);
  }

  Serial.println(F("# AeroSpace v2.0 Basladi (HELP yazin)"));
  printStatus();
  Serial.println(F("ms,mode,state,mq_raw,mq_avg,baseline,delta,temp_c,hum_pct,vent_sec,vent_drop_pct,muted,rs_ratio,eco2_ppm"));
}

void loop() {
  unsigned long now = millis();

  updateBuzzer(now);
  handleButton(now);
  pollSerialCommands();

  if (now - lastMqMs >= MQ_SAMPLE_MS) {
    lastMqMs = now;
    sampleMQ135();
    if (!warmupDone && now >= MQ_WARMUP_MS) {
      warmupDone = true;
      mqPeak = mqAvg;
      showFlashP(PSTR("WARMUP COMPLETE"), PSTR("MONITORING ON"), 1500);
      Serial.println(F("# EVENT: WARMUP_DONE"));
    }
    evaluateLevels(now);
    updateVentilationTimer(now);
  }

  if (now - lastDhtMs >= DHT_SAMPLE_MS) {
    lastDhtMs = now;
    sampleDHT();
    evaluateLevels(now);
  }

  if (now - lastLcdMs >= LCD_REFRESH_MS) {
    lastLcdMs = now;
    renderLCD(now);
  }

  if (now - lastLogMs >= (unsigned long)cfg.logIntervalS * 1000UL) {
    lastLogMs = now;
    logCSV(now);
  }
}
