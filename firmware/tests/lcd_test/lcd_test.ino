#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C* lcd = nullptr;
uint8_t lcdAddr = 0;
unsigned long lastTick = 0;
unsigned long secondsElapsed = 0;

uint8_t scanI2C() {
  Serial.println(F("I2C taramasi basliyor..."));
  uint8_t foundAddr = 0;
  int count = 0;

  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();
    if (err == 0) {
      Serial.print(F("  -> I2C cihaz bulundu! Adres: 0x"));
      if (addr < 16) Serial.print('0');
      Serial.println(addr, HEX);
      if (foundAddr == 0) foundAddr = addr;
      count++;
    }
  }

  if (count == 0) {
    Serial.println(F("  [HATA] Hicbir I2C cihaz bulunamadi!"));
    Serial.println(F("  Kontrol: VCC->5V, GND->GND, SDA->A4, SCL->A5"));
  }
  return foundAddr;
}

void setup() {
  Serial.begin(9600);
  delay(500);
  Serial.println(F("========================================"));
  Serial.println(F("      1602A I2C LCD TESTI BASLIYOR"));
  Serial.println(F("========================================"));

  // I2C hat kontrolu (SDA=A4, SCL=A5)
  pinMode(A4, INPUT_PULLUP);
  pinMode(A5, INPUT_PULLUP);
  delay(10);
  Serial.print(F("Hat durumu -> SDA(A4)="));
  Serial.print(digitalRead(A4) ? F("HIGH(OK)") : F("LOW(KISA DEVRE/GUC YOK!)"));
  Serial.print(F(" | SCL(A5)="));
  Serial.println(digitalRead(A5) ? F("HIGH(OK)") : F("LOW(KISA DEVRE/GUC YOK!)"));

  Wire.begin();
  Wire.setWireTimeout(3000, true);

  lcdAddr = scanI2C();

  if (lcdAddr != 0) {
    lcd = new LiquidCrystal_I2C(lcdAddr, 16, 2);
    lcd->init();
    lcd->backlight();
    lcd->clear();

    // Arka isik testi (1 kez kirpma)
    lcd->setCursor(0, 0);
    lcd->print(F("AeroSpace LCD OK"));
    lcd->setCursor(0, 1);
    lcd->print(F("I2C: 0x"));
    if (lcdAddr < 16) lcd->print('0');
    lcd->print(lcdAddr, HEX);
    lcd->print(F("  t=0s"));

    delay(400);
    lcd->noBacklight();
    delay(300);
    lcd->backlight();

    Serial.println(F("[OK] LCD baslatildi ve yazi gonderildi!"));
    Serial.println(F("Not: Yazi gorunmuyorsa arkadaki mavi kontrast vidasini cevirin."));
  }
}

void loop() {
  if (lcd == nullptr) {
    // Cihaz bulunamadiysa 3 saniyede bir tekrar tara
    if (millis() - lastTick >= 3000) {
      lastTick = millis();
      lcdAddr = scanI2C();
      if (lcdAddr != 0) {
        lcd = new LiquidCrystal_I2C(lcdAddr, 16, 2);
        lcd->init();
        lcd->backlight();
        lcd->clear();
        lcd->setCursor(0, 0);
        lcd->print(F("AeroSpace LCD OK"));
        Serial.println(F("[OK] LCD sonradan bulundu ve baslatildi!"));
      }
    }
    return;
  }

  if (millis() - lastTick >= 1000) {
    lastTick = millis();
    secondsElapsed++;

    lcd->setCursor(0, 1);
    lcd->print(F("I2C: 0x"));
    if (lcdAddr < 16) lcd->print('0');
    lcd->print(lcdAddr, HEX);
    lcd->print(F("  t="));
    lcd->print(secondsElapsed);
    lcd->print(F("s   "));

    Serial.print(F("LCD guncellendi -> t="));
    Serial.print(secondsElapsed);
    Serial.println(F("s"));
  }
}
