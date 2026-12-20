// Display-Test fuer ESP32 + 1,8" ST7735 (128x160)
// Zeigt nacheinander Rot, Gruen, Blau, Schwarz und einen Text.
// Gibt im Serial Monitor (115200) Lebenszeichen aus.

#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

#define TFT_CS  15
#define TFT_DC   2   // Display-Beschriftung "A0"
#define TFT_RST  4

// Falls Farben/Rand nicht stimmen, nacheinander ausprobieren:
// INITR_GREENTAB, INITR_BLACKTAB, INITR_REDTAB
#define TAB INITR_GREENTAB

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("=== Display-Test startet ===");

  tft.initR(TAB);
  tft.setRotation(1);
  Serial.println("Display initialisiert");

  const uint16_t farben[] = { ST77XX_RED, ST77XX_GREEN, ST77XX_BLUE, ST77XX_BLACK };
  const char* namen[] = { "ROT", "GRUEN", "BLAU", "SCHWARZ" };
  for (int i = 0; i < 4; i++) {
    tft.fillScreen(farben[i]);
    Serial.println(namen[i]);
    delay(1200);
  }
  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(2);
  tft.setCursor(8, 20);  tft.print("Display OK");
  tft.setTextSize(1);
  tft.setCursor(8, 50);  tft.print("160 x 128 Pixel");
  Serial.println("Text gezeichnet - Test fertig");
}

void loop() {
  static uint32_t t = 0;
  if (millis() - t > 2000) { t = millis(); Serial.println("laeuft ..."); }
}
