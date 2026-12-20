// S-Bahn-Abfahrtsanzeige Olching -> Muenchen
// ESP32 + 1,8" TFT (ST7735, 128x160)
//
// Ablauf:
//  1. Ist noch kein WLAN gespeichert (oder schlaegt die Verbindung fehlt),
//     startet der ESP32 einen eigenen WLAN-Zugangspunkt "SBahn-Setup".
//     Die Zugangsdaten stehen auf dem Display. Mit dem Handy verbinden,
//     die Einrichtungsseite oeffnet sich automatisch (sonst http://192.168.4.1).
//  2. WLAN-Name und Passwort eingeben -> werden dauerhaft gespeichert.
//  3. Danach verbindet sich das Geraet mit dem Heim-WLAN und zeigt die
//     naechsten 3 S-Bahnen (Daten: MVG).
//
// WLAN zuruecksetzen: Beim Einschalten die BOOT-Taste (GPIO 0) gedrueckt halten.

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>        // Version 7
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <time.h>
#include <vector>
#include <algorithm>

// ======================= Einstellungen =======================
const char* AP_SSID = "SBahn-Setup";     // Name des Einrichtungs-WLANs
const char* AP_PASS = "sbahn1234";       // Passwort dafuer (mind. 8 Zeichen)

const char* TITLE      = "Olching -> Muenchen";
const char* GLOBAL_ID  = "de:09179:6110";   // MVG-Kennung der Station Olching
// Ziele stadtauswaerts (S3 Richtung Mammendorf) werden ausgeblendet:
const char* OUTBOUND[] = { "esting", "gernlinden", "maisach", "malching", "mammendorf" };

const uint32_t REFRESH_MS = 30000;       // alle 30 s neu laden
const int ROWS = 3;                      // Anzahl angezeigter Abfahrten

// Display-Pins (SDA -> GPIO 23, SCK -> GPIO 18 sind die festen SPI-Pins)
#define TFT_CS   15
#define TFT_DC    2     // Display-Beschriftung "A0"
#define TFT_RST   4
#define RESET_BTN 0     // BOOT-Taste
// =============================================================

const char* MVG = "https://www.mvg.de/api/bgw-pt/v3";
const size_t OUTBOUND_N = sizeof(OUTBOUND) / sizeof(OUTBOUND[0]);

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);
Preferences prefs;
WebServer server(80);
DNSServer dns;

// ---- Layout 160x128 ----
const int W = 160, H = 128;
const int HEADER_H = 16, TITLE_Y = 4;
const int ROW_Y0 = 19, ROW_H = 34;
const int BADGE_W = 24, BADGE_H = 14;
const int DEST_X = 30, DEST_CHARS = 14, INFO_DY = 20;
const int FOOTER_Y = 120;

// Farben (RGB565)
const uint16_t C_BG     = 0x0000;
const uint16_t C_TEXT   = 0xFFFF;
const uint16_t C_SBAHN  = 0x4406;
const uint16_t C_MUTED  = 0x9CF3;
const uint16_t C_LINE   = 0x2945;
const uint16_t C_LATE   = 0xFC60;
const uint16_t C_OK     = 0x07E8;
const uint16_t C_CANCEL = 0xF8A2;

struct Departure {
  String line, dest, platform;
  long long planned = 0, actual = 0;   // Millisekunden seit 1970
  int delay = 0;
  bool realtime = false, cancelled = false;
};

uint32_t lastFetch = 0;
uint32_t interval = REFRESH_MS;       // nach Fehlern kuerzer (RETRY_MS)
const uint32_t RETRY_MS = 10000;
uint32_t offlineSince = 0;

// ------------------------- Hilfsfunktionen -------------------------
// Umlaute in ASCII umschreiben (die Standardschrift kennt keine UTF-8-Zeichen)
String ascii(const String& s) {
  String o;
  o.reserve(s.length() + 4);
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (c == 0xC3 && i + 1 < s.length()) {
      switch ((uint8_t)s[++i]) {
        case 0xA4: o += "ae"; break;  case 0xB6: o += "oe"; break;
        case 0xBC: o += "ue"; break;  case 0x84: o += "Ae"; break;
        case 0x96: o += "Oe"; break;  case 0x9C: o += "Ue"; break;
        case 0x9F: o += "ss"; break;  default:   o += '?';  break;
      }
    } else if (c < 0x80) {
      o += (char)c;
    }
  }
  return o;
}

String htmlEscape(const String& s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else if (c == '\'') o += "&#39;";
    else o += c;
  }
  return o;
}

bool isOutbound(const String& dest) {
  String d = ascii(dest);
  d.toLowerCase();
  for (size_t i = 0; i < OUTBOUND_N; i++)
    if (d.indexOf(OUTBOUND[i]) >= 0) return true;
  return false;
}

String hhmm(long long ms) {
  time_t t = (time_t)(ms / 1000);
  struct tm tmv;
  localtime_r(&t, &tmv);
  char buf[6];
  strftime(buf, sizeof(buf), "%H:%M", &tmv);
  return String(buf);
}

int textW(const String& s, int size) { return s.length() * 6 * size; }

// ----------------------------- Anzeige -----------------------------
void drawHeader(const char* text) {
  tft.fillRect(0, 0, W, HEADER_H, C_SBAHN);
  tft.setTextColor(C_TEXT);
  tft.setTextSize(1);
  tft.setCursor(4, TITLE_Y);
  tft.print(text);
}

void drawFooter(const String& msg, uint16_t color) {
  tft.fillRect(0, FOOTER_Y - 2, W, H - FOOTER_Y + 2, C_BG);
  tft.setTextColor(color);
  tft.setTextSize(1);
  tft.setCursor(4, FOOTER_Y);
  tft.print(msg);
}

void drawRow(int i, const Departure* d) {
  int y = ROW_Y0 + i * ROW_H;
  tft.fillRect(0, y, W, ROW_H - 2, C_BG);
  if (i > 0) tft.drawFastHLine(4, y - 2, W - 8, C_LINE);
  if (!d) return;

  long long nowMs = (long long)time(nullptr) * 1000;
  int mins = (int)((d->actual - nowMs) / 60000);
  if (mins < 0) mins = 0;

  // Linie (gruenes Abzeichen)
  tft.fillRoundRect(4, y + 2, BADGE_W, BADGE_H, BADGE_H / 2, C_SBAHN);
  tft.setTextColor(C_TEXT);
  tft.setTextSize(1);
  tft.setCursor(4 + (BADGE_W - textW(d->line, 1)) / 2, y + 2 + (BADGE_H - 7) / 2);
  tft.print(d->line);

  // Ziel (gekuerzt)
  String dest = ascii(d->dest);
  if ((int)dest.length() > DEST_CHARS) dest = dest.substring(0, DEST_CHARS - 1) + ".";
  tft.setTextColor(d->cancelled ? C_CANCEL : C_TEXT);
  tft.setCursor(DEST_X, y + 2 + (BADGE_H - 7) / 2);
  tft.print(dest);

  // Zeile darunter: Abfahrt, Gleis, Status
  tft.setTextColor(C_MUTED);
  tft.setCursor(DEST_X, y + INFO_DY);
  tft.print(hhmm(d->planned));
  if (d->platform.length()) tft.print(" Gl." + d->platform);
  tft.print(" ");
  if (d->cancelled)       { tft.setTextColor(C_CANCEL); tft.print("faellt aus"); }
  else if (!d->realtime)  { /* keine Echtzeitdaten */ }
  else if (d->delay > 0)  { tft.setTextColor(C_LATE);   tft.printf("+%d", d->delay); }
  else                    { tft.setTextColor(C_OK);     tft.print("puenktl."); }

  // Minuten rechts, auf Hoehe des Ziels
  String m = d->cancelled ? "--" : (mins == 0 ? "jetzt" : String(mins) + "'");
  int size = (mins == 0 && !d->cancelled) ? 1 : 2;
  tft.setTextSize(size);
  tft.setTextColor(d->cancelled ? C_CANCEL : C_TEXT);
  tft.setCursor(W - 4 - textW(m, size), y + 2 + max(0, (BADGE_H - 7 * size) / 2));
  tft.print(m);
}

// ------------------------- WLAN-Einrichtung -------------------------
String netOptions;

void scanNetworks() {
  int n = WiFi.scanNetworks();
  netOptions = "";
  for (int i = 0; i < n && i < 25; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    netOptions += "<option value=\"" + htmlEscape(s) + "\">";
  }
  WiFi.scanDelete();
}

const char PAGE_HEAD[] PROGMEM =
  "<!doctype html><html lang=de><head><meta charset=utf-8>"
  "<meta name=viewport content='width=device-width,initial-scale=1'>"
  "<title>S-Bahn Anzeige</title><style>"
  "body{font:16px system-ui,sans-serif;margin:0;background:#f4f5f7;color:#1b1d21}"
  "main{max-width:420px;margin:0 auto;padding:20px}"
  "h1{font-size:1.3rem;margin:0 0 4px}p{color:#555}"
  "label{display:block;margin:16px 0 4px;font-weight:600}"
  "input,button{width:100%;box-sizing:border-box;font:inherit;padding:11px;"
  "border:1px solid #bbb;border-radius:8px}"
  "button{background:#408335;color:#fff;border:0;margin-top:20px;font-weight:600}"
  "a{color:#408335}.msg{background:#fff3cd;padding:10px;border-radius:8px}"
  "</style></head><body><main>";

String portalReason;

void handleRoot() {
  String h = FPSTR(PAGE_HEAD);
  h += "<h1>S-Bahn Anzeige einrichten</h1><p>Mit welchem WLAN soll sich das Ger&auml;t verbinden?</p>";
  if (portalReason.length()) h += "<p class=msg>" + htmlEscape(portalReason) + "</p>";
  h += "<form method=post action=/save>"
       "<label for=s>WLAN-Name</label>"
       "<input id=s name=s list=nets autocomplete=off autocapitalize=off required>"
       "<datalist id=nets>" + netOptions + "</datalist>"
       "<p style='margin:4px 0 0;font-size:.85rem'>Aus der Liste w&auml;hlen oder selbst eintippen.</p>"
       "<label for=p>Passwort</label>"
       "<input id=p name=p type=password autocomplete=off maxlength=63>"
       "<button type=submit>Speichern und verbinden</button></form>"
       "</main></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
}

void handleSave() {
  String ssid = server.arg("s");
  String pass = server.arg("p");
  ssid.trim();
  if (ssid.length() == 0 || ssid.length() > 32 || pass.length() > 63) {
    server.sendHeader("Location", "/", true);
    server.send(302, "text/plain", "");
    return;
  }
  prefs.begin("sbahn", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();

  String h = FPSTR(PAGE_HEAD);
  h += "<h1>Gespeichert</h1><p>Das Ger&auml;t startet neu und verbindet sich mit <b>" +
       htmlEscape(ssid) + "</b>. Dieses Fenster kannst du schlie&szlig;en.</p></main></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
  delay(1500);
  ESP.restart();
}

void handleNotFound() {
  // Captive Portal: alles auf die Einrichtungsseite umleiten
  server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

// Startet den Zugangspunkt und bleibt hier, bis ein WLAN gespeichert ist (dann Neustart).
void runPortal(const String& reason, bool hasSavedWifi) {
  portalReason = reason;
  Serial.println("Einrichtungsmodus: " + reason);

  tft.fillScreen(C_BG);
  drawHeader("WLAN einrichten");
  tft.setTextSize(1);
  tft.setTextColor(C_TEXT);
  tft.setCursor(4, 22);  tft.print("1. Mit Handy verbinden:");
  tft.setTextColor(C_OK);
  tft.setCursor(10, 33); tft.print(AP_SSID);
  tft.setTextColor(C_MUTED);
  tft.setCursor(10, 43); tft.print(String("Passwort: ") + AP_PASS);
  tft.setTextColor(C_TEXT);
  tft.setCursor(4, 58);  tft.print("2. Seite oeffnen:");
  tft.setTextColor(C_OK);
  tft.setCursor(10, 69); tft.print("192.168.4.1");
  if (reason.length()) {
    tft.setTextColor(C_LATE);
    tft.setCursor(4, 90);
    tft.print(ascii(reason).substring(0, 26));
  }

  // Netze suchen, solange noch kein Zugangspunkt laeuft (eine Suche waehrend des
  // Zugangspunkts wuerde das Handy kurz aus dem WLAN werfen).
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  delay(100);
  scanNetworks();

  WiFi.mode(WIFI_AP);
  delay(100);
  bool apOk = WiFi.softAP(AP_SSID, AP_PASS);
  delay(200);
  Serial.printf("Zugangspunkt '%s' %s, IP %s\n", AP_SSID, apOk ? "gestartet" : "FEHLER",
                WiFi.softAPIP().toString().c_str());

  dns.start(53, "*", WiFi.softAPIP());
  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleNotFound);
  server.begin();

  uint32_t start = millis();
  for (;;) {
    dns.processNextRequest();
    server.handleClient();
    // Gespeichertes WLAN war nur kurz weg (z. B. Router startet noch)? Nach 5 Minuten neu versuchen.
    if (hasSavedWifi && WiFi.softAPgetStationNum() == 0 && millis() - start > 300000UL) ESP.restart();
    delay(2);
  }
}

// ------------------------------ MVG ------------------------------
String lastError;   // letzte Fehlerursache (wird auf dem Display angezeigt)

// HTTPS-GET, Antwort komplett lesen, JSON mit Filter auswerten.
// Bis zu 3 Versuche, weil einzelne TLS-/Netzfehler vorkommen.
bool fetchJson(const String& url, JsonDocument& doc, JsonDocument& filter) {
  for (int attempt = 1; attempt <= 3; attempt++) {
    if (attempt > 1) { delay(1500); doc.clear(); }

    WiFiClientSecure client;
    client.setInsecure();               // Zertifikat nicht pruefen (einfach, aber unsicher)
    HTTPClient http;
    http.useHTTP10(true);               // kein "chunked" -> getStream() liefert reines JSON
    http.setTimeout(15000);
    if (!http.begin(client, url)) { lastError = "begin"; continue; }
    http.setUserAgent("esp32-sbahn-anzeige");
    http.addHeader("Accept", "application/json");

    int code = http.GET();
    if (code != 200) {
      lastError = code > 0 ? "HTTP " + String(code) : "Netz " + HTTPClient::errorToString(code);
      Serial.printf("Versuch %d: %s (Heap frei %u, groesster Block %u)\n", attempt,
                    lastError.c_str(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
      http.end();
      continue;
    }
    // Antwort erst vollstaendig abwarten (blockierend, mit Zeitlimit) und dann auswerten.
    // Direkt aus dem Datenstrom zu lesen brach bei kurzen Pausen der verschluesselten
    // Verbindung gelegentlich mit "IncompleteInput" ab.
    String body = http.getString();
    http.end();
    if (body.length() == 0) {
      lastError = "leere Antwort";
      Serial.printf("Versuch %d: %s (Heap frei %u)\n", attempt, lastError.c_str(), (unsigned)ESP.getFreeHeap());
      continue;
    }
    DeserializationError err =
        deserializeJson(doc, body, DeserializationOption::Filter(filter));
    if (err) {
      lastError = String("JSON ") + err.c_str();
      Serial.printf("Versuch %d: %s (Antwort %u Bytes, Heap frei %u, groesster Block %u)\n", attempt,
                    lastError.c_str(), (unsigned)body.length(),
                    (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
      continue;
    }
    return true;
  }
  return false;
}

bool loadDepartures(std::vector<Departure>& out) {
  JsonDocument filter;
  JsonObject f = filter[0].to<JsonObject>();
  for (const char* k : { "label", "destination", "platform", "plannedDepartureTime",
                         "realtimeDepartureTime", "delayInMinutes", "realtime", "cancelled" })
    f[k] = true;

  JsonDocument doc;
  String url = String(MVG) + "/departures?globalId=" + GLOBAL_ID + "&limit=16&transportTypes=SBAHN";
  if (!fetchJson(url, doc, filter)) return false;

  long long nowMs = (long long)time(nullptr) * 1000;
  for (JsonObject d : doc.as<JsonArray>()) {
    Departure x;
    x.dest = d["destination"] | "";
    if (isOutbound(x.dest)) continue;
    x.line      = d["label"] | "S";
    x.platform  = d["platform"].isNull() ? "" : d["platform"].as<String>();
    x.planned   = d["plannedDepartureTime"] | 0LL;
    x.actual    = d["realtimeDepartureTime"] | x.planned;
    x.realtime  = d["realtime"] | false;
    x.delay     = d["delayInMinutes"] | 0;
    x.cancelled = d["cancelled"] | false;
    if (x.actual < nowMs - 60000) continue;   // schon weg
    out.push_back(x);
  }
  std::sort(out.begin(), out.end(),
            [](const Departure& a, const Departure& b) { return a.actual < b.actual; });
  return true;
}

bool refresh() {
  if (WiFi.status() != WL_CONNECTED) {
    drawFooter("Kein WLAN ...", C_CANCEL);
    if (offlineSince == 0) offlineSince = millis();
    if (millis() - offlineSince > 300000UL) ESP.restart();   // nach 5 min Neustart
    return false;
  }
  offlineSince = 0;
  if (time(nullptr) < 1700000000) { drawFooter("Warte auf Uhrzeit ...", C_MUTED); return false; }

  std::vector<Departure> deps;
  if (!loadDepartures(deps)) {
    drawFooter("Fehler: " + ascii(lastError).substring(0, 19), C_CANCEL);
    return false;
  }

  for (int i = 0; i < ROWS; i++) drawRow(i, i < (int)deps.size() ? &deps[i] : nullptr);
  if (deps.empty()) {
    tft.setTextSize(1); tft.setTextColor(C_MUTED);
    tft.setCursor(4, ROW_Y0 + 4); tft.print("Keine Abfahrten");
  }
  drawFooter("Stand " + hhmm((long long)time(nullptr) * 1000) + " - MVG", C_MUTED);
  return true;
}

// ------------------------------ setup / loop ------------------------------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("=== S-Bahn-Anzeige startet ===");
  Serial.printf("Reset-Grund: %d (1=Strom an, 3=Software, 4=Absturz, 15=Unterspannung)\n", (int)esp_reset_reason());
  pinMode(RESET_BTN, INPUT_PULLUP);

  // Rote 1,8"-Platine: Farbe der Lasche an der Schutzfolie bestimmt die Variante.
  // Falsche Farben oder ein Streifen am Rand? INITR_BLACKTAB oder INITR_REDTAB probieren.
  tft.initR(INITR_GREENTAB);
  tft.setRotation(1);                 // Querformat 160x128
  tft.fillScreen(C_BG);
  drawHeader(TITLE);
  Serial.println("Display initialisiert");

  // BOOT-Taste beim Einschalten gedrueckt halten = WLAN-Daten loeschen
  drawFooter("BOOT halten = WLAN neu", C_MUTED);
  uint32_t t0 = millis();
  while (millis() - t0 < 2500) {
    if (digitalRead(RESET_BTN) == LOW) {
      prefs.begin("sbahn", false);
      prefs.clear();
      prefs.end();
      runPortal("WLAN-Daten geloescht", false);
    }
    delay(20);
  }

  prefs.begin("sbahn", true);
  String ssid = prefs.getString("ssid", "");
  String pass = prefs.getString("pass", "");
  prefs.end();

  Serial.println(ssid.isEmpty() ? "Kein WLAN gespeichert" : "Gespeichertes WLAN: " + ssid);
  if (ssid.isEmpty()) runPortal("Noch kein WLAN gespeichert", false);

  drawFooter("Verbinde: " + ascii(ssid).substring(0, 16), C_MUTED);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);               // stabilere Verbindung (etwas mehr Strom)
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t1 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t1 < 20000) delay(250);
  if (WiFi.status() != WL_CONNECTED)
    runPortal("Verbindung zu " + ssid + " fehlgeschlagen", true);
  Serial.println("WLAN verbunden: " + WiFi.localIP().toString());

  // Uhrzeit per NTP, deutsche Zeitzone inkl. Sommerzeit
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov");
  drawFooter("Hole Uhrzeit ...", C_MUTED);
  uint32_t t2 = millis();
  while (time(nullptr) < 1700000000 && millis() - t2 < 15000) delay(250);

  interval = refresh() ? REFRESH_MS : RETRY_MS;
  lastFetch = millis();
}

void loop() {
  if (millis() - lastFetch >= interval) {
    lastFetch = millis();
    interval = refresh() ? REFRESH_MS : RETRY_MS;
  }
  delay(100);
}
