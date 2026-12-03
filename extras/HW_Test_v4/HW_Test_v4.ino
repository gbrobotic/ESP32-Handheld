// ============================================================================
//  ESP32 Handheld v4 - perfboard HARDWARE TEST
//  Upload this BEFORE the main firmware. It checks every soldered part and
//  shows the result live on the screen (and in the Serial Monitor, 115200).
//
//  Board: XIAO_ESP32S3   USB CDC On Boot: Enabled
//  Library: Adafruit ST7735 and ST7789 (+ Adafruit GFX)
//
//  Pins (same as the perfboard plan, D0 not used):
//    LCD  CLK D8  DIN D9  CS D7  DC D6  RST/BL/VCC -> switched 3V3 rail
//    Buttons ladder D4   Battery divider D5   Switch sense D10
// ============================================================================
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>

#define TFT_SCK   D8
#define TFT_MOSI  D9
#define TFT_CS    D7
#define TFT_DC    D6
#define PIN_LADDER D4
#define PIN_BAT    D5
#define PIN_SENSE  D10

// Same thresholds as the v4 firmware (config.h)
#define LADDER_PREV_MV    500
#define LADDER_SELECT_MV  1600
#define LADDER_NEXT_MV    2700

Adafruit_ST7789 tft = Adafruit_ST7789(&SPI, TFT_CS, TFT_DC, -1);

bool seenPrev = false, seenSelect = false, seenNext = false;
int  lastKeyMv[3] = {-1, -1, -1};

int readMv(int pin, int n = 8)
{
  uint32_t s = 0;
  for (int i = 0; i < n; i++) s += analogReadMilliVolts(pin);
  return s / n;
}

void row(int y, const char* label, const String& value, uint16_t color)
{
  tft.fillRect(0, y, 240, 26, ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setCursor(6, y + 4);
  tft.setTextColor(ST77XX_WHITE);
  tft.print(label);
  tft.setCursor(110, y + 4);
  tft.setTextColor(color);
  tft.print(value);
}

void setup()
{
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== Handheld v4 hardware test ===");

  pinMode(PIN_LADDER, INPUT);
  analogSetPinAttenuation(PIN_LADDER, ADC_11db);
  pinMode(PIN_BAT, INPUT);
  analogSetPinAttenuation(PIN_BAT, ADC_11db);
  pinMode(PIN_SENSE, INPUT_PULLDOWN);

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  tft.init(240, 320);
  tft.setSPISpeed(20000000);
  tft.setRotation(0);

  // 1) Screen colour test
  uint16_t c[] = {ST77XX_RED, ST77XX_GREEN, ST77XX_BLUE, ST77XX_WHITE};
  for (int i = 0; i < 4; i++) { tft.fillScreen(c[i]); delay(600); }

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(6, 6);
  tft.print("HW TEST v4");
  tft.drawFastHLine(0, 28, 240, ST77XX_CYAN);
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_YELLOW);
  tft.setCursor(6, 300);
  tft.print("Press each button. All 3 = PASS");
}

void loop()
{
  // 2) Buttons (resistor ladder on D4)
  int mv = readMv(PIN_LADDER, 4);
  const char* key = "none";
  uint16_t kc = ST77XX_WHITE;
  if (mv < LADDER_PREV_MV)        { key = "PREV";   seenPrev = true;   lastKeyMv[0] = mv; kc = ST77XX_GREEN; }
  else if (mv < LADDER_SELECT_MV) { key = "SELECT"; seenSelect = true; lastKeyMv[1] = mv; kc = ST77XX_GREEN; }
  else if (mv < LADDER_NEXT_MV)   { key = "NEXT";   seenNext = true;   lastKeyMv[2] = mv; kc = ST77XX_GREEN; }

  // 3) Battery (100k/100k divider on D5)
  float vbat = readMv(PIN_BAT) * 2.0f / 1000.0f;
  uint16_t bc = (vbat > 3.3f && vbat < 4.35f) ? ST77XX_GREEN : ST77XX_RED;

  // 4) Power switch sense (D10)
  bool sense = digitalRead(PIN_SENSE);

  row(40,  "Ladder", String(mv) + " mV", ST77XX_WHITE);
  row(68,  "Key",    key, kc);
  row(110, "PREV",   seenPrev   ? "OK " + String(lastKeyMv[0]) : String("press"), seenPrev   ? ST77XX_GREEN : ST77XX_YELLOW);
  row(138, "SELECT", seenSelect ? "OK " + String(lastKeyMv[1]) : String("press"), seenSelect ? ST77XX_GREEN : ST77XX_YELLOW);
  row(166, "NEXT",   seenNext   ? "OK " + String(lastKeyMv[2]) : String("press"), seenNext   ? ST77XX_GREEN : ST77XX_YELLOW);
  row(208, "Battery", String(vbat, 2) + " V", bc);
  row(236, "Switch", sense ? "ON (OK)" : "OFF?", sense ? ST77XX_GREEN : ST77XX_RED);

  bool all = seenPrev && seenSelect && seenNext;
  row(270, "Buttons", all ? "PASS" : "...", all ? ST77XX_GREEN : ST77XX_YELLOW);

  static uint32_t lastLog = 0;
  if (millis() - lastLog > 500) {
    lastLog = millis();
    Serial.printf("ladder=%4d mV key=%-6s | battery=%.2f V | sense=%d | PREV:%d SELECT:%d NEXT:%d\n",
                  mv, key, vbat, sense, seenPrev, seenSelect, seenNext);
  }
  delay(60);
}
