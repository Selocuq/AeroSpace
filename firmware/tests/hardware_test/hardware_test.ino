#include <DHT.h>

const int PIN_MQ135  = A0;
const int PIN_DHT    = A1;
const int PIN_BUZZER = A2;
const int PIN_BUTTON = A3;

DHT dht11(PIN_DHT, DHT11);
DHT dht22(PIN_DHT, DHT22);

int detectedDhtType = 0; // 0 = araniyor, 11 = DHT11, 22 = DHT22
bool tryDht22Next = false;
unsigned long lastReadMs = 0;
bool lastButtonState = HIGH;

void setup() {
  Serial.begin(9600);
  delay(500);

  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  dht11.begin();
  dht22.begin();

  Serial.println(F("=== CANLI SENSOR TESTI (A1=DHT, A0=MQ135, A3=BUTON, A2=BUZZER) ==="));
  digitalWrite(PIN_BUZZER, HIGH);
  delay(100);
  digitalWrite(PIN_BUZZER, LOW);
}

void readDhtAndPrint() {
  float h = NAN, t = NAN;

  if (detectedDhtType == 11) {
    h = dht11.readHumidity();
    t = dht11.readTemperature();
  } else if (detectedDhtType == 22) {
    h = dht22.readHumidity();
    t = dht22.readTemperature();
  } else {
    if (!tryDht22Next) {
      h = dht11.readHumidity();
      t = dht11.readTemperature();
      if (!isnan(h) && !isnan(t)) detectedDhtType = 11;
      tryDht22Next = true;
    } else {
      h = dht22.readHumidity();
      t = dht22.readTemperature();
      if (!isnan(h) && !isnan(t)) detectedDhtType = 22;
      tryDht22Next = false;
    }
  }

  if (isnan(h) || isnan(t)) {
    Serial.print(F("DHT(A1): OKUNAMADI"));
  } else {
    Serial.print(F("DHT"));
    Serial.print(detectedDhtType);
    Serial.print(F("(A1): "));
    Serial.print(t, 1);
    Serial.print(F(" C, %"));
    Serial.print(h, 1);
  }
}

void loop() {
  bool btn = digitalRead(PIN_BUTTON);
  if (lastButtonState == HIGH && btn == LOW) {
    Serial.println(F(">>> [BUTON] BASILDI! (A3 = LOW)"));
    digitalWrite(PIN_BUZZER, HIGH);
    delay(120);
    digitalWrite(PIN_BUZZER, LOW);
  }
  lastButtonState = btn;

  if (millis() - lastReadMs >= 2500) {
    lastReadMs = millis();

    int mqRaw = analogRead(PIN_MQ135);
    Serial.print(F("MQ135(A0): "));
    Serial.print(mqRaw);
    Serial.print(F(" | "));
    readDhtAndPrint();
    Serial.print(F(" | Buton(A3): "));
    Serial.println(btn == LOW ? F("BASILI") : F("SERBEST"));
  }
}
