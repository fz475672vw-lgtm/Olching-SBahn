// Minimaler WLAN-Test: startet nur einen Zugangspunkt "ESP32-Test" (ohne Passwort).
// Im Serial Monitor (115200) erscheint alle 3 Sekunden ein Lebenszeichen.

#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println();
  Serial.println("=== AP-Test startet ===");
  Serial.printf("Reset-Grund: %d (1=Strom an, 3=Software, 4=Absturz, 15=Unterspannung)\n",
                (int)esp_reset_reason());

  WiFi.mode(WIFI_AP);
  bool ok = WiFi.softAP("ESP32-Test");        // offenes WLAN, ohne Passwort
  Serial.printf("softAP: %s, IP %s\n", ok ? "gestartet" : "FEHLER",
                WiFi.softAPIP().toString().c_str());
}

void loop() {
  Serial.printf("laeuft ... Geraete verbunden: %d\n", WiFi.softAPgetStationNum());
  delay(3000);
}
