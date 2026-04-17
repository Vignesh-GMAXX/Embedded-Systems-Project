#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <HardwareSerial.h>
#include <string.h>
#include <stdlib.h>

// ===== VEGA FIX =====
TwoWire Wire = TwoWire(0);
HardwareSerial espUart(1);

// ===== LCD =====
LiquidCrystal_I2C lcd27(0x27, 16, 4);
LiquidCrystal_I2C lcd3F(0x3F, 16, 4);
LiquidCrystal_I2C *lcd = NULL;
bool lcdReady = false;

const uint32_t UART_BAUD = 115200;

// ===== BUZZER =====
const int BUZZER_PIN = 10;
const bool BUZZER_ACTIVE_HIGH = true;
const unsigned long BUZZER_ON_MS = 250;

// ===== BUTTONS =====
const int BTN_T1_CLEAR = 11;
const int BTN_T2_CLEAR = 12;

// ===== DATA =====
char table1Order[32] = "Co:0 Te:0 Bi:0";
char table2Order[32] = "Co:0 Te:0 Bi:0";

char rxLine[64];
size_t rxIndex = 0;

int lastV1 = -1;
int lastV2 = -1;
int lastV3 = -1;
int lastV4 = -1;

unsigned long buzzerOffAt = 0;

// ===== LCD DETECT =====
uint8_t detectLcdAddress() {
  const uint8_t candidates[] = {0x27, 0x3F};

  for (size_t i = 0; i < sizeof(candidates); i++) {
    Wire.beginTransmission(candidates[i]);
    if (Wire.endTransmission() == 0) return candidates[i];
  }
  return 0;
}

// ===== LCD INIT =====
void initLcdIfPresent() {
  uint8_t addr = detectLcdAddress();

  if (addr == 0) {
    lcdReady = false;
    Serial.println("LCD not found");
    return;
  }

  lcd = (addr == 0x27) ? &lcd27 : &lcd3F;

  lcd->init();
  lcd->backlight();
  lcd->clear();

  lcdReady = true;
}

// ===== DISPLAY =====
void updateLcd() {
  if (!lcdReady || lcd == NULL) return;

  lcd->clear();

  lcd->setCursor(0, 0);
  lcd->print("Table No.1");

  lcd->setCursor(0, 1);
  lcd->print(table1Order);

  lcd->setCursor(0, 2);
  lcd->print("Table No.2");

  lcd->setCursor(0, 3);
  lcd->print(table2Order);
}

// ===== BUILD ORDER (UPDATED FORMAT) =====
void buildOrder(char *dest, int coffee, int tea, int biscuit) {
  snprintf(dest, 32, "C:%d T:%d B:%d", coffee, tea, biscuit);
}

// ===== BUZZER =====
void setBuzzer(bool on) {
  int active = BUZZER_ACTIVE_HIGH ? HIGH : LOW;
  int inactive = BUZZER_ACTIVE_HIGH ? LOW : HIGH;
  digitalWrite(BUZZER_PIN, on ? active : inactive);
}

void triggerBuzzer() {
  setBuzzer(true);
  buzzerOffAt = millis() + BUZZER_ON_MS;
}

void serviceBuzzer() {
  if (buzzerOffAt == 0) return;

  long remaining = (long)(buzzerOffAt - millis());
  if (remaining <= 0) {
    setBuzzer(false);
    buzzerOffAt = 0;
  }
}

// ===== SETUP =====
void setup() {
  Serial.begin(UART_BAUD);
  espUart.begin(UART_BAUD);

  pinMode(BUZZER_PIN, OUTPUT);
  setBuzzer(false);

  pinMode(BTN_T1_CLEAR, INPUT_PULLUP);
  pinMode(BTN_T2_CLEAR, INPUT_PULLUP);

  Wire.begin();
  initLcdIfPresent();

  updateLcd();

  Serial.println("Aries receiver ready");
}

// ===== LOOP =====
void loop() {

  serviceBuzzer();

  // ===== BUTTONS =====
  if (digitalRead(BTN_T1_CLEAR) == LOW) {
    delay(50);
    if (digitalRead(BTN_T1_CLEAR) == LOW) {
      strcpy(table1Order, "Co:0 Te:0 Bi:0");
      updateLcd();
      while (digitalRead(BTN_T1_CLEAR) == LOW);
    }
  }

  if (digitalRead(BTN_T2_CLEAR) == LOW) {
    delay(50);
    if (digitalRead(BTN_T2_CLEAR) == LOW) {
      strcpy(table2Order, "Co:0 Te:0 Bi:0");
      updateLcd();
      while (digitalRead(BTN_T2_CLEAR) == LOW);
    }
  }

  // ===== UART RECEIVE =====
  while (espUart.available()) {
    char c = (char)espUart.read();

    if (c == '\r') continue;

    if (c == '\n') {
      rxLine[rxIndex] = '\0';

      char rawLine[64];
      strncpy(rawLine, rxLine, sizeof(rawLine) - 1);
      rawLine[sizeof(rawLine) - 1] = '\0';

      int v1 = 0, v2 = 0, v3 = 0, v4 = 0;

      if (rxIndex > 0 && sscanf(rxLine, "%d,%d,%d,%d", &v1, &v2, &v3, &v4) == 4) {

        bool isNewOrder = (v1 != lastV1) || (v2 != lastV2) || (v3 != lastV3) || (v4 != lastV4);

        lastV1 = v1;
        lastV2 = v2;
        lastV3 = v3;
        lastV4 = v4;

        Serial.print("Received: ");
        Serial.println(rawLine);

        if (v1 == 1) {
          buildOrder(table1Order, v2, v3, v4);
        }
        else if (v1 == 2) {
          buildOrder(table2Order, v2, v3, v4);
        }

        updateLcd();

        if (isNewOrder) {
          triggerBuzzer();
          Serial.println("Buzzer ON");
        }
      }

      rxIndex = 0;
      continue;
    }

    if (rxIndex < sizeof(rxLine) - 1) {
      rxLine[rxIndex++] = c;
    } else {
      rxIndex = 0;
    }
  }
}
