# S-Bahn-Abfahrtsanzeige Olching → München

Eine kleine Abfahrtsanzeige für den S-Bahnhof **Olching** (S3, Richtung München). Das Projekt hat drei Teile, die alle dieselbe Datenquelle nutzen:

| Teil | Zweck | Ordner |
|---|---|---|
| **Browser-App** | Abfahrten am Handy/PC ansehen | `web/` |
| **ESP32-Anzeige** | Eigenständiges Gerät mit 1,8"-Display zeigt die nächsten 3 Abfahrten | `esp32/` |
| **Home Assistant** | Sensoren und Dashboard-Karte | `homeassistant/` |
| Gehäuse (Entwurf) | 3D-Druck-Gehäuse für die ESP32-Anzeige | `gehaeuse/` |

---

## Inhalt

1. [Teststatus](#1-teststatus)
2. [Datenquelle (MVG-API)](#2-datenquelle-mvg-api)
3. [Browser-App](#3-browser-app)
4. [ESP32-Anzeige](#4-esp32-anzeige)
5. [Home Assistant](#5-home-assistant)
6. [Gehäuse zum 3D-Druck](#6-gehäuse-zum-3d-druck)
7. [Alternative: E-Ink-Display](#7-alternative-e-ink-display)
8. [Eine andere Station einstellen](#8-eine-andere-station-einstellen)
9. [Sicherheit, Datenschutz, Grenzen](#9-sicherheit-datenschutz-grenzen)
10. [Gelernte Lektionen](#10-gelernte-lektionen)
11. [Dateiübersicht](#11-dateiübersicht)

---

## 1. Teststatus

Ehrlich vorab: Was wurde wirklich geprüft?

| Teil | Status |
|---|---|
| MVG-Abfrage (Station, Abfahrten, Richtungsfilter) | Mit echten Daten geprüft (Station `de:09179:6110`, 25 Abfahrten) |
| Browser-App | Läuft beim Anwender über GitHub Pages. Quelle steht in der Statuszeile. |
| ESP32-Programm | Kompiliert fehlerfrei (ESP32-Core 4.0.0, 91 % Programmspeicher). Der **WLAN-Einrichtungsmodus** wurde vom Anwender auf echter Hardware bestätigt. Die Anzeige der echten Abfahrten auf dem Display wurde von mir nicht beobachtet. |
| Home Assistant | Sensoren sind beim Anwender vorhanden. Die Dashboard-Karte wurde nach der Korrektur im Raw-Konfigurationseditor (Kapitel 5.2) **nicht mehr bestätigt**. Die Auswahl-Logik wurde außerhalb von Home Assistant mit echten MVG-Daten getestet. |
| Gehäuse | Rendert zu gültigen STL-Dateien. **Nie gedruckt**, alle Maße sind Schätzwerte (siehe Kapitel 6). |

---

## 2. Datenquelle (MVG-API)

Alle Teile nutzen die **inoffizielle** API der Münchner Verkehrsgesellschaft:

```
https://www.mvg.de/api/bgw-pt/v3
```

| Aufruf | Zweck |
|---|---|
| `GET /locations?query=Olching` | Station suchen, liefert u. a. `globalId` |
| `GET /departures?globalId=<ID>&limit=30&transportTypes=SBAHN` | Nächste Abfahrten |

**Station Olching (S-Bahnhof):** `globalId = de:09179:6110`

Wichtige Felder einer Abfahrt:

| Feld | Bedeutung |
|---|---|
| `label` | Linie, z. B. `S3` |
| `destination` | Ziel, z. B. `Holzkirchen`, `Deisenhofen`, `Maisach`, `Mammendorf` |
| `plannedDepartureTime` / `realtimeDepartureTime` | Abfahrt als Unix-Zeit in **Millisekunden** |
| `delayInMinutes` | Verspätung. **Kann fehlen** (dann pünktlich/unbekannt). |
| `realtime` | Gibt es Echtzeitdaten? |
| `cancelled` | Fährt nicht |
| `platform` | Gleis, **kann `null` sein** |

### Richtungsfilter

Die API liefert beide Richtungen. Olching liegt an der S3. Abfahrten mit den Zielen **Esting, Gernlinden, Maisach, Malching, Mammendorf** fahren stadtauswärts und werden ausgeblendet. Alles andere gilt als „Richtung München“. Taucht ein neues Ziel stadtauswärts auf, muss die Liste ergänzt werden (in der Browser-App `OUTBOUND`, im ESP32-Programm `OUTBOUND[]`, in Home Assistant die Liste in `sbahn_olching.yaml`).

---

## 3. Browser-App

Datei: `web/index.html` (eine einzelne Datei, keine Abhängigkeiten).

**Funktionen:** Die nächsten 12 Abfahrten Richtung München mit Linie, Ziel, geplanter Zeit, Gleis, Verspätung und Minuten bis zur Abfahrt. Aktualisierung alle 30 s oder per Knopf. Hell/Dunkel automatisch. Logo oben links (siehe unten).

**Quellen (in dieser Reihenfolge, die zuletzt funktionierende zuerst):**
1. MVG direkt
2. MVG über CORS-Proxys `corsproxy.io`, `allorigins`, `codetabs`
3. Deutsche Bahn über `v6.db.transport.rest`

Jede Abfrage bricht nach 8 s ab. Die genutzte Quelle steht unten in der Statuszeile. Die Proxys sind kostenlose Dienste Dritter; sie sehen die Anfrage (nur „Abfahrten Olching“), können aber ausfallen.

### Wichtig: Nicht als lokale Datei öffnen

Öffnet man die HTML-Datei direkt vom Gerät (Dateien-App, Vorschau), blockieren iOS/Safari und davon abgeleitete Browser (auch Edge auf dem iPhone) alle Netzabfragen. Fehlermeldung: **„Load failed“** bei allen Quellen. Lösung: Die Seite über eine echte Webadresse aufrufen, z. B. mit **GitHub Pages** (kostenlos):

1. Auf github.com ein **öffentliches** Repository anlegen, z. B. `olching-sbahn`.
2. `web/index.html` hochladen (der Dateiname muss `index.html` sein).
3. Repository → **Settings → Pages** → Branch `main`, Ordner `/ (root)` → Save.
4. Nach etwa einer Minute erreichbar unter `https://<github-name>.github.io/olching-sbahn/`.
5. In Safari: Teilen → **Zum Home-Bildschirm**.

### Logo

Das Stadtlogo ist **nicht** enthalten (Urheber-/Markenrecht, und es war nicht offline verfügbar). Die App sucht in dieser Reihenfolge: `olching-logo.svg` → `olching-logo.png` (jeweils neben `index.html`) → Wappen von Wikimedia Commons → sonst kein Logo. Am einfachsten legst du die offizielle Logo-Datei als `olching-logo.png` ins Repository.

---

## 4. ESP32-Anzeige

Ordner `esp32/`. Das Gerät fragt die MVG **selbst** ab (kein Browser nötig, daher keine CORS-Probleme) und zeigt die nächsten 3 S-Bahnen.

### 4.1 Hardware

| Bauteil | Details |
|---|---|
| Mikrocontroller | ESP32-DevKit mit **ESP32-WROOM-32**, 30 Pin, Micro-USB, Tasten EN und BOOT, USB-Chip **CP2102** |
| Display | **1,8" TFT SPI, 128×160, Controller ST7735**, rote Platine „V1.2“ mit SD-Slot (SD-Pins bleiben unbenutzt) |
| Verbindung | 8 Dupont-Kabel, USB-Kabel (Daten), 5-V-Netzteil |

### 4.2 Verdrahtung

Das Display wird im Querformat betrieben (160×128).

| Display-Pin | ESP32-Pin | Anmerkung |
|---|---|---|
| VCC | **VIN** (5 V) | Die Platine hat einen Spannungsregler. Bleibt das Display dunkel, testweise 3V3 nehmen. |
| GND | **GND** | |
| CS | **D15** (GPIO 15) | |
| RESET | **D4** (GPIO 4) | |
| A0 | **D2** (GPIO 2) | heißt bei anderen Platinen „DC“ |
| SDA | **D23** (GPIO 23) | SPI-Daten (MOSI) |
| SCK | **D18** (GPIO 18) | SPI-Takt |
| LED | **3V3** | Hintergrundbeleuchtung |

Auf dem ESP32-Board liegen alle Pins außer VIN in der unteren Pinreihe (USB links): `3V3, GND, D15, D2, D4, … D18, … D23`.

Hinweise: Beim Hochladen kann ein angeschlossenes Kabel an **D2** stören (Strapping-Pin). Dann kurz abziehen. Die On-Board-Taste **BOOT** (GPIO 0) wird für das Zurücksetzen des WLANs genutzt.

### 4.3 Entwicklungsumgebung (Windows 11)

1. **Arduino IDE 2.x** von `arduino.cc/en/software` installieren.
2. **ESP32-Unterstützung:** Datei → Einstellungen → „Zusätzliche Boardverwalter-URLs“:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   Dann im Boardverwalter **„esp32 by Espressif Systems“** installieren (über 1 GB). Getestet mit Version **4.0.0**.
3. **Bibliotheken** (Bibliotheksverwalter), getestete Versionen:

   | Bibliothek | Version |
   |---|---|
   | ArduinoJson (Benoit Blanchon) | 7.4.3 (es muss **7.x** sein) |
   | Adafruit GFX Library | 2.0.1 |
   | Adafruit ST7735 and ST7789 Library | 1.12.0 |
   | Adafruit BusIO | 1.17.4 (wird automatisch mitinstalliert) |

   `WiFi`, `WebServer`, `DNSServer`, `Preferences`, `HTTPClient` gehören zum ESP32-Paket.
4. **USB-Treiber CP210x** (Silicon Labs, „CP210x Universal Windows Driver“): Zip entpacken, Rechtsklick auf `silabser.inf` → Installieren. Danach erscheint im Geräte-Manager unter „Anschlüsse (COM & LPT)“ ein COM-Port. Vorher steht der Chip unter „Andere Geräte“ mit Warndreieck.
5. **Einstellungen unter Tools:**

   | Einstellung | Wert |
   |---|---|
   | Board | ESP32 Dev Module |
   | Port | der neue COM-Port |
   | **Upload Speed** | **115200** (siehe Kapitel 10) |
   | Erase All Flash Before Sketch Upload | Enabled für einen sauberen ersten Upload, danach wieder Disabled |

6. Sketch öffnen: `esp32/sbahn_display/sbahn_display.ino` (Ordner und Datei **müssen gleich heißen**) → Hochladen. Hängt der Upload bei „Connecting…“, die **BOOT-Taste** gedrückt halten, bis „Writing…“ erscheint.
7. **Serial Monitor:** Tools → Serieller Monitor, **115200 Baud**.

### 4.4 Ablauf im Betrieb

```
Einschalten
  ├─ BOOT-Taste gedrückt (2,5 s lang geprüft)? → gespeichertes WLAN löschen, Einrichtungsmodus
  ├─ Kein WLAN gespeichert?                    → Einrichtungsmodus
  ├─ WLAN gespeichert → verbinden (max. 20 s)
  │     └─ fehlgeschlagen                      → Einrichtungsmodus (nach 5 min neuer Versuch)
  └─ Uhrzeit per NTP holen → alle 30 s Abfahrten laden und anzeigen
```

**Einrichtungsmodus (Access Point + Webseite):**
1. Das Gerät sucht WLANs und startet dann sein eigenes WLAN **`SBahn-Setup`** (Passwort **`sbahn1234`**). Beides steht auf dem Display.
2. Mit dem Handy verbinden. Die Einrichtungsseite öffnet sich meist von selbst (Captive Portal), sonst im Browser `http://192.168.4.1` aufrufen (`http`, nicht `https`).
3. WLAN aus der Liste wählen oder eintippen, Passwort eingeben, **Speichern und verbinden**.
4. Das Gerät speichert die Daten dauerhaft (NVS-Flash, Namespace `sbahn`) und startet neu.

Nur **2,4-GHz-WLAN** wird unterstützt.

**Zurücksetzen:** Beim Einstecken die **BOOT-Taste** gedrückt halten, bis das Display „WLAN einrichten“ zeigt.

### 4.5 Benutzeroberfläche

Das Gerät hat **zwei Oberflächen**: das Display (zeigt Abfahrten und Meldungen) und eine **Einrichtungsseite im Browser** (nur zur WLAN-Eingabe). Es gibt keinen Touchscreen und keine dauerhafte Bedienung; nach der Einrichtung läuft alles von selbst.

> Die Skizzen unten sind schematisch aus dem Programmcode abgeleitet, keine Fotos vom fertigen Gerät. Texte erscheinen auf dem Display ohne Umlaute (z. B. „Muenchen“, „puenktl.“), weil die eingebaute Schrift keine Umlaute kennt.

#### 4.5.1 Bedienelemente

| Element | Wirkung |
|---|---|
| **EN-Taste** (am ESP32) | Neustart des Geräts (wie Aus- und Einschalten). |
| **BOOT-Taste** beim Einschalten gedrückt halten | Löscht das gespeicherte WLAN und öffnet die Einrichtung. Die Taste wird in den ersten 2,5 s nach dem Start abgefragt, solange unten „BOOT halten = WLAN neu“ steht. Im laufenden Betrieb hat sie keine Funktion. |
| USB-Anschluss | Strom und Programmieren. Für den Dauerbetrieb reicht ein 5-V-Netzteil. |
| Helligkeit | Fest (Display-Beleuchtung hängt an 3V3), nicht einstellbar. |

#### 4.5.2 Die Display-Zustände nacheinander

| Phase | Was zu sehen ist |
|---|---|
| 1. Start (ca. 3 s) | Grüner Titelbalken „Olching -> Muenchen“, unten „BOOT halten = WLAN neu“ |
| 2. Verbinden (bis 20 s) | Unten „Verbinde: <WLAN-Name>“ |
| 3. Uhrzeit | Unten „Hole Uhrzeit …“ (per Internet, bis 15 s) |
| 4. Betrieb | Drei Abfahrten (siehe 4.5.3), alle 30 s aktualisiert |
| Alternativ: Einrichtung | Ansicht „WLAN einrichten“ (siehe 4.5.4), wenn kein WLAN gespeichert ist oder die Verbindung scheitert |

#### 4.5.3 Hauptansicht (Betrieb)

Querformat, 160 × 128 Pixel. Schematisch:

```
┌──────────────────────────────────────┐
│ Olching -> Muenchen                  │  grüner Titelbalken
├──────────────────────────────────────┤
│ [S3] Deisenhofen                 3'  │  Zeile 1
│      21:39 Gl.1 +1                   │
│ ──────────────────────────────────── │
│ [S3] Holzkirchen                22'  │  Zeile 2
│      21:58 Gl.1 puenktl.             │
│ ──────────────────────────────────── │
│ [S3] Deisenhofen                41'  │  Zeile 3
│      22:18 Gl.1 puenktl.             │
│ Stand 21:37 - MVG                    │  Fußzeile
└──────────────────────────────────────┘
```

Jede der drei Zeilen besteht aus:

| Element | Bedeutung |
|---|---|
| **Grünes Abzeichen** („S3“) | Linie |
| **Ziel** (weiß) | Endhaltestelle, nach 14 Zeichen gekürzt (mit Punkt) |
| **Große Zahl rechts** („3'“) | **Minuten bis zur tatsächlichen Abfahrt** (inkl. Verspätung). „jetzt“ bei weniger als einer Minute. „--“ in Rot, wenn die Bahn ausfällt. |
| **Uhrzeit** (grau) | **Planmäßige** Abfahrt, nicht die verspätete |
| **Gl.N** (grau) | Gleis, falls bekannt |
| **Status** | siehe nächste Tabelle |

Statusanzeige hinter dem Gleis:

| Anzeige | Farbe | Bedeutung |
|---|---|---|
| `puenktl.` | grün | Echtzeitdaten vorhanden, keine Verspätung |
| `+3` | orange | **3 Minuten Verspätung** |
| `faellt aus` | rot | Zug fällt aus (Ziel und Minutenzahl werden rot) |
| (nichts) | – | Keine Echtzeitdaten, es gilt der Fahrplan |

Die Minutenzahlen ändern sich nur bei jeder Aktualisierung (alle 30 s), nicht sekundengenau. Die Fußzeile „Stand HH:MM“ zeigt die Uhrzeit des letzten erfolgreichen Abrufs. Gibt es gerade keine Abfahrt Richtung München, steht „Keine Abfahrten“.

#### 4.5.4 Einrichtungsansicht am Display

```
┌──────────────────────────────────────┐
│ WLAN einrichten                      │  grüner Titelbalken
├──────────────────────────────────────┤
│ 1. Mit Handy verbinden:              │
│    SBahn-Setup                       │  grün
│    Passwort: sbahn1234               │  grau
│ 2. Seite oeffnen:                    │
│    192.168.4.1                       │  grün
│                                      │
│ Verbindung zu <Name> fehlgesch…      │  orange, Grund
└──────────────────────────────────────┘
```

Die orange Zeile nennt den Grund, warum die Einrichtung erscheint:

| Meldung | Grund |
|---|---|
| „Noch kein WLAN gespeichert“ | Erster Start |
| „WLAN-Daten geloescht“ | BOOT-Taste beim Einschalten gehalten |
| „Verbindung zu <Name> fehlgeschlagen“ | Falsches Passwort oder Router nicht erreichbar. Nach 5 Minuten ohne Handy-Verbindung versucht das Gerät es von selbst erneut. |

#### 4.5.5 Einrichtungsseite im Browser

Erreichbar, wenn das Handy mit dem WLAN **`SBahn-Setup`** verbunden ist: Sie öffnet sich meist automatisch (iPhone: Fenster „Anmelden“; Android: Hinweis „Im Netzwerk anmelden“), sonst `http://192.168.4.1` im Browser eingeben (`http`, nicht `https`). Die Seite ist für Handys ausgelegt und hat diese Elemente:

| Element | Funktion |
|---|---|
| Überschrift „S-Bahn Anzeige einrichten“ | – |
| Gelber Hinweiskasten (nur manchmal) | Nennt den Grund, z. B. „Verbindung zu … fehlgeschlagen“ |
| Feld **WLAN-Name** | Zeigt beim Antippen die beim Start **gefundenen 2,4-GHz-Netze** als Auswahl (bis 25). Man kann den Namen auch **selbst eintippen**, z. B. für versteckte Netze. Maximal 32 Zeichen. |
| Feld **Passwort** | Wird verdeckt eingegeben, maximal 63 Zeichen. Bei einem offenen WLAN leer lassen. |
| Knopf **Speichern und verbinden** | Speichert beides dauerhaft und startet das Gerät neu. |

Nach dem Speichern erscheint „Gespeichert – das Gerät startet neu und verbindet sich mit <Name>. Dieses Fenster kannst du schließen.“ Das Handy wird dabei aus dem Einrichtungs-WLAN getrennt, das ist normal.

Grenzen der Seite:
- **Keine Neu-Suche:** Die Netzliste entsteht nur beim Start der Einrichtung (eine Suche während des Betriebs würde das Handy aus dem WLAN werfen). Fehlt dein Netz, tippe den Namen von Hand ein oder starte das Gerät neu.
- **Keine Passwortprüfung:** Ob die Eingabe stimmt, merkt man erst nach dem Neustart. Bei einem Fehler erscheint die Einrichtung wieder (siehe 4.5.4).
- **Nur WLAN:** Station, Linie oder Intervall lassen sich nicht über die Seite ändern, sondern nur im Programmcode (siehe 4.6).
- **Kein Passwortschutz der Seite:** Der Schutz besteht allein im WLAN-Passwort des Einrichtungs-Netzes.

#### 4.5.6 Meldungen in der Fußzeile (Betrieb)

| Meldung | Farbe | Bedeutung |
|---|---|---|
| „Stand HH:MM - MVG“ | grau | Alles in Ordnung |
| „Kein WLAN …“ | rot | Verbindung zum Router verloren. Nach 5 Minuten startet das Gerät neu. |
| „Warte auf Uhrzeit …“ | grau | Noch keine Uhrzeit aus dem Internet |
| „Fehler: <Ursache>“ | rot | Abruf bei der MVG gescheitert (z. B. `HTTP 429`). Neuer Versuch nach 10 s, siehe 4.8. |

### 4.6 Aufbau des Programms (`sbahn_display.ino`)

| Bereich | Aufgabe |
|---|---|
| Einstellungen oben | AP-Name/-Passwort, Titel, Stations-ID, Liste der Gegenrichtungs-Ziele, Intervall, Pins |
| `ascii`, `isOutbound`, `hhmm` | Hilfsfunktionen |
| `drawHeader/Footer/Row` | Zeichnen auf dem Display |
| `scanNetworks`, `handleRoot/Save/NotFound`, `runPortal` | WLAN-Einrichtung (Access Point, DNS-Umleitung, Webseite) |
| `fetchJson`, `loadDepartures` | HTTPS-Abruf, JSON wird gefiltert direkt aus dem Datenstrom gelesen (spart Speicher) |
| `refresh`, `setup`, `loop` | Hauptablauf |

Angepasst werden kann alles im Kopf der Datei: `AP_SSID`, `AP_PASS`, `GLOBAL_ID`, `OUTBOUND[]`, `REFRESH_MS`.

Der Programmspeicher ist zu **91 %** belegt (WLAN + TLS sind groß). Für größere Erweiterungen unter Tools → Partition Scheme „Huge APP“ wählen.

### 4.7 Hilfsprogramme (Fehlersuche)

| Sketch | Zweck |
|---|---|
| `esp32/display_test/` | Zeigt Rot, Grün, Blau, Schwarz und Text. Prüft Verkabelung und Display-Variante. |
| `esp32/ap_test/` | Startet nur das offene WLAN „ESP32-Test“. Prüft, ob der ESP32 WLAN kann. |

### 4.8 Fehlersuche

| Symptom | Ursache / Lösung |
|---|---|
| Im Geräte-Manager „CP2102 USB to UART Bridge Controller“ mit Warndreieck | Treiber fehlt → CP210x-Treiber installieren |
| Upload bleibt bei „Connecting…“ | BOOT-Taste gedrückt halten, anderes Kabel, D2-Kabel abziehen |
| Display komplett weiß | Display bekommt keine Befehle: Verkabelung prüfen (häufig A0/RESET oder SDA/SCK vertauscht), `display_test` laden. Oder das Programm läuft nicht. |
| Falsche Farben / Streifen am Rand | In `setup()` `INITR_GREENTAB` gegen `INITR_BLACKTAB` oder `INITR_REDTAB` tauschen |
| Access Point „SBahn-Setup“ erscheint nicht | Upload-Geschwindigkeit auf **115200** senken, neu hochladen; Serial Monitor prüfen; `ap_test` laden |
| Serial Monitor zeigt nur Boot-Text, dann nichts | Programm hängt oder fehlerhaft geflasht → Upload Speed 115200, Erase Flash, neu hochladen |
| Reset-Grund 15 oder „Brownout“ im Monitor | Stromversorgung zu schwach → kurzes Kabel, anderer USB-Anschluss |
| Unten rot „Fehler: …“ | Das Gerät versucht es 3× pro Abruf und danach alle 10 s neu. Die Ursache steht in der Fußzeile und im Serial Monitor (inkl. freiem Speicher): `HTTP 429/5xx` = MVG überlastet oder sperrt zu häufige Abfragen; `Netz connection refused/…` = Verbindung/TLS gescheitert (WLAN-Empfang, wenig freier Speicher); `JSON IncompleteInput` = Antwort kam unvollständig (Timeout; seit der Version mit „Antwort komplett lesen“ selten, der nächste Versuch klappt meist) |
| „Warte auf Uhrzeit …“ | NTP nicht erreichbar (Router blockiert Port 123?) |
| Handy wird beim Einrichten aus dem WLAN geworfen | Normal beim Neustart nach „Speichern“ |

---

## 5. Home Assistant

Ordner `homeassistant/`. Voraussetzung: Home Assistant ab **2024.4** (gemeinsame Vorlagen-Datei).

### 5.1 Einrichtung

1. Ordner `custom_templates` im Konfigurationsordner (neben `configuration.yaml`) anlegen und `custom_templates/sbahn.jinja` hineinkopieren.
2. Ordner `packages` anlegen und `sbahn_olching.yaml` hineinlegen.
3. In `configuration.yaml` (nur einmal vorhanden sein darf der Block `homeassistant:`):
   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```
4. Einstellungen → System → Entwicklerwerkzeuge → YAML → **Konfiguration prüfen**.
5. **Vollständig neu starten** (nur „YAML neu laden“ lädt neue Packages nicht).

Ergebnis: Sensoren `sensor.s_bahn_olching_1_zeit`, `…_1_info`, bis `…_3_…`. „Zeit“ ist ein Zeitstempel (Home Assistant zeigt „in 4 Minuten“), „Info“ ein Text wie `S3 Holzkirchen · Gl. 1 · +2 min`. Abfrage alle 60 s.

### 5.2 Dashboard-Karte

Am besten in einem **eigenen Dashboard** (Einstellungen → Dashboards → Dashboard hinzufügen → „Neues Dashboard von Grund auf“, Titel `S-Bahn`). Die automatisch erzeugte „Übersicht“ lässt keine eigenen Karten zu, solange man nicht die Kontrolle übernimmt.

Dann im neuen Dashboard: Stift → drei Punkte → **Raw-Konfigurationseditor** → den **gesamten** Inhalt durch `dashboard_karte.yaml` ersetzen → Speichern. Die Karte muss **unter `cards:` einer Ansicht** stehen. Fügt man sie stattdessen direkt als `- type: markdown` unter `views:` ein, entsteht eine kaputte Ansicht.

Alternative ohne Vorlagen: normale Karte „Entitäten“ und die sechs Sensoren hineinziehen.

---

## 6. Gehäuse zum 3D-Druck

### 6.1 Fertige Designs suchen

Ich kann keine konkreten Online-Designs verlinken, ohne sie geprüft zu haben. Suche auf **Printables**, **MakerWorld** oder **Thingiverse** nach:

- `ESP32 ST7735 1.8 case`
- `1.8 inch TFT ST7735 enclosure`
- `ESP32 DevKit 30 pin case with display`

Wichtig beim Vergleich: Maße der Display-Platine (rote Platine mit SD-Slot, ca. 58 × 34 mm) und des ESP32-Boards (30 Pin, ca. 52 × 28 mm) mit deinen Modulen abgleichen.

### 6.2 Mitgelieferter Entwurf

Ordner `gehaeuse/`:

| Datei | Inhalt |
|---|---|
| `gehaeuse.scad` | Parametrischer Entwurf (kostenlos in **OpenSCAD**) |
| `front.stl`, `back.stl` | Daraus erzeugte Druckdateien |

**Aufbau:** Zweiteilig. Das Frontteil hat ein Sichtfenster und eine Aufnahme für die Display-Platine. Das Rückteil hat Auflageschienen für das ESP32-Board, eine USB-Öffnung an der linken Schmalseite und Lüftungsschlitze. Außenmaß ca. **73 × 49 mm**, Gesamttiefe ca. **34 mm**. Verschraubt wird mit **4 Blechschrauben 2,2 × ca. 25 mm** von hinten durch die Dome.

**Wichtig – bitte beachten:**
- Dieser Entwurf wurde **nicht gedruckt** und nicht gegen echte Teile geprüft. Alle Maße sind Schätzwerte.
- **Gemessen vom Anwender:** sichtbares Glas ca. 45 × 35 mm. Das Sichtfenster hat dieses Maß (45 × 35 mm, `win_w`/`win_h`). Passt das Glas beim Probedruck nicht ohne Spiel hinein, 0,3–0,5 mm zugeben. Das Bild im Glas sitzt nicht ganz mittig (der schwarze Rand ist auf der Seite des Flachbandkabels breiter); falls es angeschnitten wird, das Fenster mit `win_dx` verschieben.
- **Gemessen vom Anwender:** Display-Platine 58 × 34 mm, ESP32-Board 52 × 28 mm. Noch geschätzt sind die USB-Öffnung (`usb_w`, `usb_h`, 12 × 6,5 mm), die Höhe des Boards samt Buchse und die Dicke des Displays mit Glas (`pocket_d`, 4,5 mm).
- **Vor dem Druck nachmessen** (Schieblehre): Display-Platine (`pcb_w`, `pcb_h`), sichtbares Glas (`win_w`, `win_h`, Lage über `win_dx/win_dy`), ESP32-Board (`esp_w`, `esp_h`), USB-Buchse (`usb_w`, `usb_h`, Höhe über der Platine).
- Prüfe zuerst mit einem Probedruck der Frontplatte, ob Fenster und Platinenaufnahme passen.
- Die Tiefe von 16 mm im Frontteil ist knapp, wenn Dupont-Stecker mit Kabelbogen eingebaut werden. Besser: kurze Kabel oder Stiftleiste einlöten und Kabel direkt anlöten, oder `front_depth` erhöhen.

**STL selbst erzeugen:**
```
openscad -o front.stl -D 'part="front"' gehaeuse.scad
openscad -o back.stl  -D 'part="back"'  gehaeuse.scad
```
oder in OpenSCAD öffnen → F6 → Exportieren.

**Druckeinstellungen (Empfehlung):** PLA oder PETG, 0,2 mm Schichthöhe, 3 Wände, 15–20 % Füllung. Beide Teile mit der Frontplatte bzw. Rückplatte **nach unten** drucken. Stützen sollten nicht nötig sein.

---

## 7. Alternative: E-Ink-Display

Ein E-Ink-Display (E-Paper) wirkt wie bedrucktes Papier, ist ohne Hintergrundlicht gut lesbar und braucht nur beim Bildwechsel Strom. Für eine Abfahrtsanzeige ist das attraktiv.

### Vor- und Nachteile

| | E-Ink | TFT (aktuell) |
|---|---|---|
| Ablesbarkeit bei Tageslicht | sehr gut, blickwinkelunabhängig | gut, leuchtet |
| Dunkelheit | braucht Beleuchtung von außen | leuchtet selbst |
| Stromverbrauch | sehr niedrig, auch Akkubetrieb möglich | dauerhaft Hintergrundlicht |
| Aktualisierung | langsam (siehe unten) | sofort |
| Farben | meist Schwarz/Weiß | farbig (Verspätung orange/rot) |

### Wichtige Eigenschaften

- **Schwarz/Weiß-Panels:** Voller Bildwechsel dauert etwa **2–4 s** mit sichtbarem Flackern. Ein **partielles** Update (nur geänderte Teile) geht in etwa **0,3–1 s**. Das passt gut zu einer Anzeige, die sich im Minutentakt ändert.
- **Dreifarbige Panels (Schwarz/Weiß/Rot oder Gelb):** Ein Bildwechsel dauert etwa **10–20 s**, partielle Updates sind meist nicht möglich. Für „in 3 min“ im Minutentakt **ungeeignet**.
- **Aktualisierungsintervall:** Hersteller empfehlen, vollständige Updates nicht öfter als etwa alle **3 Minuten** auszuführen und das Bild mindestens einmal täglich neu aufzufrischen. Praktisch: Abfrage alle 60 s, Anzeige alle 60 s partiell, etwa alle 10–20 Updates einmal voll auffrischen (gegen „Geisterbilder“).
- **Verspätungen** ohne Farbe darstellen: fett, invertiert (weiß auf schwarz) oder mit Symbol (`+3`).

### Empfehlung

Ein **2,9"-Panel, Schwarz/Weiß, 296 × 128 Pixel** im Querformat. Es hat dieselbe Höhe wie dein jetziges Display (128 px), die drei Zeilen passen mit größerer Schrift, und es ist günstig (grob 15–25 €). Auch **2,13"** (250 × 122) und **4,2"** (400 × 300) sind möglich, 4,2" erlaubt mehr Zeilen.

Zwei Bauformen:
1. **Panel mit SPI-Anschluss** (z. B. von Waveshare oder Good Display) an deinen vorhandenen ESP32. Pins: VCC, GND, DIN (MOSI), CLK, CS, DC, RST, BUSY.
2. **Fertiges Board mit ESP32 und E-Paper** (z. B. LilyGO T5-Serie). Kein Verdrahten, oft mit Akku-Anschluss.

Mögliche Pinbelegung am vorhandenen ESP32 (Vorschlag, nicht getestet): `DIN→D23, CLK→D18, CS→D15, DC→D2, RST→D4, BUSY→D21, VCC→3V3, GND→GND`.

### Software

Die Bibliothek **GxEPD2** (Jean-Marc Zingg) baut auf Adafruit GFX auf, genau wie mein jetziger Code. Die Zeichenfunktionen (`drawRow`, `drawHeader`) lassen sich also mit kleinen Änderungen übernehmen: Farben werden Schwarz/Weiß, und für ein partielles Update wird das Fenster der Zeile neu gezeichnet. Die richtige Treiberklasse hängt vom genauen Panel ab (Beispiele in der Bibliothek). Für Batteriebetrieb lässt sich der ESP32 zwischen den Updates in den **Deep Sleep** schicken.

Ich kann den Sketch auf E-Ink umbauen. Dafür brauche ich die genaue Panel-Bezeichnung (steht auf der Platine oder in der Bestellung).

---

## 8. Eine andere Station einstellen

1. Im Browser aufrufen: `https://www.mvg.de/api/bgw-pt/v3/locations?query=<Name>`
2. Den Eintrag mit `"type":"STATION"` und passendem `name` suchen, dessen `transportTypes` `SBAHN` enthält. Den Wert von `globalId` kopieren (`de:…`).
3. Ersetzen in: ESP32 `GLOBAL_ID`, Home Assistant `globalId=` in der URL. Die Browser-App sucht die Station selbst anhand des Namens.
4. Die Liste der Gegenrichtungs-Ziele für die neue Linie anpassen (siehe Kapitel 2).

---

## 9. Sicherheit, Datenschutz, Grenzen

- **Inoffizielle API:** Die MVG-Schnittstelle ist nicht öffentlich dokumentiert und kann sich jederzeit ändern oder gesperrt werden. Nur für den privaten Gebrauch geeignet; fair nutzen (30–60 s Abstand).
- **TLS-Zertifikat wird nicht geprüft** (`setInsecure()`): Die ESP32-Verbindung ist verschlüsselt, das Gerät prüft aber nicht, ob es wirklich mit der MVG spricht. Bei einer reinen Abfahrtsanzeige vertretbar, für sensible Daten nicht.
- **WLAN-Zugang** wird unverschlüsselt im Flash des ESP32 gespeichert. Das Gerät nicht an Dritte weitergeben, ohne es zurückzusetzen.
- **Einrichtungs-WLAN:** Das Passwort `sbahn1234` steht im Quelltext und auf dem Display. Änderbar über `AP_PASS`.
- **CORS-Proxys** der Browser-App sehen die Anfrage. Für eine eigene, zuverlässige Lösung eignet sich z. B. ein eigener Cloudflare Worker als Vermittler.
- Die Browser-Seite auf GitHub Pages ist **öffentlich**. Sie enthält keine persönlichen Daten.
- **Programmspeicher** des ESP32 ist zu 91 % belegt.

---

## 10. Gelernte Lektionen

1. **„Load failed“ in der Browser-App:** Eine lokal geöffnete HTML-Datei darf auf iOS (auch in Edge) nichts nachladen. Über GitHub Pages ausliefern.
2. **Weiße Anzeige und kein WLAN am ESP32:** Nach dem Senken der **Upload-Geschwindigkeit auf 115200** lief alles. Gleichzeitig wurde der Start des Zugangspunkts umgebaut (Netze zuerst suchen, dann erst den Zugangspunkt starten; kein `WiFi.disconnect(true)` vor der Initialisierung). Welche der beiden Änderungen den Ausschlag gab, ist nicht sicher geklärt. Beides beibehalten.
3. **CP2102-Treiber** muss unter Windows separat installiert werden.
4. **Home-Assistant-Dashboard:** Die Karte gehört unter `cards:` in einer Ansicht, nicht als eigene Ansicht. In einem „gefalteten“ YAML-Text (`>`) verschmelzen Leerzeilen; für Markdown-Listen `|` verwenden.
5. **Netzwerkfreigaben in der Entwicklungsumgebung:** Zum Testen wurden die Hosts `www.mvg.de`, `espressif.github.io`, `downloads.arduino.cc` und `dl.espressif.com` freigeschaltet. Für den laufenden Betrieb des Geräts sind diese Freigaben nicht nötig.

---

## 11. Dateiübersicht

```
sbahn-projekt/
├── README.md                      diese Dokumentation
├── web/
│   └── index.html                 Browser-App
├── esp32/
│   ├── sbahn_display/sbahn_display.ino   Hauptprogramm (ESP32 + ST7735, WLAN-Einrichtung)
│   ├── display_test/display_test.ino     Display-Test
│   ├── ap_test/ap_test.ino               WLAN-Test
│   └── libraries.txt                     benötigte Bibliotheken
├── homeassistant/
│   ├── custom_templates/sbahn.jinja      gemeinsame Auswahl-Logik
│   ├── sbahn_olching.yaml                Sensoren (als Package ablegen)
│   └── dashboard_karte.yaml              Dashboard (Raw-Konfigurationseditor)
└── gehaeuse/
    ├── gehaeuse.scad                     Gehäuse-Entwurf (OpenSCAD)
    ├── front.stl                         Frontteil
    └── back.stl                          Rückteil
```
