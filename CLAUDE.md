# TRGB-BikeComputer -- Projektkontext für Claude Code

ESP32-S3-Fahrradcomputer auf LilyGO T-RGB (480×480 rundes RGB-Display,
LVGL 8.4). Sensoren: Herzfrequenz, CSC (Speed/Cadence), Forumslader
(nur FL-Variante, über das BT-Classic→BLE-Gateway
[ESP32_FLClassic2BLE](../ESP32_FLClassic2BLE/CLAUDE.md)), BME280, BMI160. Navigation und GPS-Position kommen von
der Android-Companion-App [TrailBridge](../TrailBridge/) (Paket
`com.euphi.trailbridge`).

**Stand und offene Arbeit:** [`doc/ROADMAP.md`](doc/ROADMAP.md) (Reifegrad je Feature,
bekannte Fehler, geplante Features), Bedienung unterwegs:
[`doc/USABILITY-TODO.md`](doc/USABILITY-TODO.md). Beide aktuell halten, wenn ein
Punkt erledigt ist -- erledigte Punkte dort löschen, Features im
[`README.MD`](README.MD) und in `doc/index.de.md` nachtragen.

**Doku ist zweisprachig** und wird als Seite veröffentlicht
(<https://euphi.github.io/TRGB-BikeComputer/>, MkDocs, `mkdocs.yml`,
`.github/workflows/docs.yml`): in `doc/` ist `X.md` Englisch und `X.de.md` Deutsch.
**Jede inhaltliche Änderung in beiden Dateien machen.** Die Startseite `doc/index.md`
bindet die Feature-Liste aus `README.MD` ein (zwischen den `features-start`/`-end`-
Kommentaren), `doc/index.de.md` ist deren Übersetzung. Das TrailBridge-Protokoll wird beim
Bauen aus dem TrailBridge-Repo kopiert (`doc/fetch_trailbridge.sh`; dort `PROTOCOL.md`
deutsch, `PROTOCOL.en.md` englisch). Links auf Quelldateien in `doc/` als GitHub-URL
schreiben, relative Links nur auf andere Seiten in `doc/`. Lokal prüfen:
`doc/fetch_trailbridge.sh && mkdocs build --strict`.

**Coredump analysieren:** ELF-ID von `/debug/coredump` → `Tools/fwarchive.sh <id>` liefert die
passende `firmware.elf` aus dem Build-Archiv (`doc/DEBUG.md`, `doc/PITFALLS.md` "Crashes without USB").

**Bekannte Fallstricke (PSRAM/Display-Flackern, NimBLE, USB, ...):
[`doc/PITFALLS.md`](doc/PITFALLS.md) -- vor Änderungen an Speicherlayout,
BLE-Adressen oder beim Debuggen von Anzeige-Artefakten lesen.**

## BLE-Anbindung an TrailBridge

**Vor jeder Änderung an Navigation oder GPS lesen:**
[`../TrailBridge/PROTOCOL.md`](../TrailBridge/PROTOCOL.md) -- verbindlicher
Wire-Format-Vertrag. Nicht auf eigene Faust vom Protokoll abweichen --
Änderungswünsche zuerst mit dem Nutzer und im TrailBridge-Repo klären, dort
ist das Protokoll die Quelle der Wahrheit.

- Rollen: **TrailBridge (Handy) = Peripheral/GATT-Server, dieser ESP32 =
  Central/GATT-Client** -- wie bei allen anderen Sensoren in
  `src/BLEDevices.cpp`. Nicht umdrehen ohne Rücksprache.
- Vier unabhängige Services auf demselben Peer, die ersten drei Indicate + Read mit je
  eigener Subscription, der vierte nur Read:
  - **Navigation** (`f7ac2b76-986b-45fd-8e44-f116a61f319d` /
    `7473da02-2de8-4f48-9e46-21b36380c176`) -- wird beworben, darüber wird
    der Peer gefunden. Parser: `BLEDevices::handleNavData()`, Konstanten in
    `src/BikeNavProtocol.h`, Manöver→Icon in `src/ui/img/nav_icons.h`.
  - **GPS-Position** (`66b5835c-9be6-43d1-b24a-f9337c0fcb7f` /
    `10c49e7b-4808-4d63-9b68-9ba6c385db0d`) -- wird **nicht** beworben,
    taucht erst bei der Service-Discovery nach dem Connect auf.
    `subscribeGpsPosition()`/`handleGpsData()`, Konstanten in
    `src/BikeGpsProtocol.h`. `FIX_AGE_MS` beachten, sonst wird ein
    veralteter Heartbeat-Fix als aktuell angezeigt.
  - **Höhenprofil** (`3c1f6a90-5b2e-4d7a-9c48-e0a1b7d25f63` /
    `a84e0d17-6f3b-4c52-8e9d-1b70c2f4a596`) -- nicht beworben, kein Heartbeat,
    nur bei abgespielter GPX-Route. `subscribeProfile()`, Konstanten in
    `src/BikeProfileProtocol.h`, Auswertung in `ClimbMonitor`. Position im
    Profil = `REMAINING_DISTANCE_M` des Nav-Frames.
  - **Streckenübersicht** (`7ee954a6-7a19-4b48-b052-f00d00e01e58` /
    `f031faa3-083d-4818-9eca-38420be835d0`) -- nicht beworben, **nur Read** (kein CCCD,
    kein Heartbeat). Das Signal „neu lesen" ist der Tag `OVERVIEW_REVISION` (0x0E) im
    Nav-Frame; der Long Read (bis 512 Byte) blockiert und läuft deshalb im eigenen Task
    `BLEDevices::overviewReaderTask()`, nie im Indicate-Callback. `xNavIoMutex` vor
    `xDevMutex` (`doc/PITFALLS.md`). Konstanten `src/BikeOverviewProtocol.h`, Parser und
    Entfernungs-/Zeitrechnung (Anker minus Nav-Frame) `src/RouteOverview.*`, Anbindung
    `src/RouteMonitor.*`, Screen `RimRidgeRoute`, Doku `doc/ROUTE.md`.
- Frames: Byte 0 Version, Byte 1 Message-Type, danach TLV (Tag 1 Byte |
  Länge 1 Byte | Wert). Unbekannte Tags über die Länge überspringen, nie
  als Fehler behandeln.
- Die TrailBridge-Adresse wird nicht gespeichert (Android rotiert sie), auch nicht im RAM.
  Eine tote Verbindung erkennt `BLEDevices::checkNavAlive()` am ausbleibenden Heartbeat
  (30 s) -- Android meldet beim Beenden der App keinen Disconnect (`doc/PITFALLS.md`).

## WLAN

[`doc/WIFI.md`](doc/WIFI.md). Keine Zugangsdaten in den Sourcen oder im Log -- Netze und
Hotspot-Daten liegen als ein Blob im NVS (`src/WifiConfig.*`, reiner Teil, Host-Test
`test/native_wificonfig/wificonfig_test.cpp`, Build-Befehl im Dateikopf). Zustandsautomat,
Suche, Hotspot, CLI `wifi`: `src/WifiWebserver.cpp`; Seite `/wifi`: `src/WifiRoutes.cpp`.
stärkstes Netz in Reichweite zuerst (Liste nur bei Gleichstand), 5 min ohne Verbindung (oder Hotspot ohne Client) = WLAN aus,
wieder an nur über den Settings-Screen. Geheimnisse nur per POST-Body und nie loggen
(`doc/PITFALLS.md`). Test am Gerät: Netz per `wifi add <ssid> <pw>` auf der seriellen
Konsole eintragen (Passwort wird nicht geloggt). Hotspot vom Handy aus testen (ADB): am Handy
`cmd wifi connect-network TRGB-BC wpa2 <pw>` (davor WLAN am Handy aus/an), HTTP dann mit
`adb exec-out curl --interface wlan0 http://192.168.4.1/...` (sonst nimmt Android den
Mobilfunk); danach das Netz mit `cmd wifi forget-network <id>` wieder vergessen.

## UI

- Aktiver Main-Screen ist **RimRidge** (EEZ Studio), dazu **RimRidgeNav**
  (Navigation), **RimRidgeRoute** (Streckenübersicht, Wischen nach links auf Nav,
  `src/ui/RimRidgeRouteCustFunc.*`), **RimRidgeRQ** (Wege-Labels), **RimRidgeSettings**
  (Einstellungen: Hub mit Version und Build-Tags (FL, BLE-Verbindungen, Simulator), Neustart/Tiefschlaf; Unterseiten
  **RimRidgeSettingsWifi** (auch Akkustand und Restlaufzeit; direkt vom Hauptschirm über das
  Akku-/WLAN-Symbol erreichbar, dann führt „Zurück" dorthin zurück statt in die Einstellungen)
  / **-Imu** / **-Alt** (Höhenkalibrierung, `doc/HEIGHT.md`) und die
  Zahleneingabe **RimRidgeSettingsNum**, BLE-Geräte **RimRidgeSettingsDev** (`RimRidgeDevCustFunc.*`), Logik in `src/ui/RimRidgeSettingsCustFunc.*` und
  `RimRidgeAltCustFunc.*`),
  **RimRidgeClimb** (Kletter-Anzeige mit Höhenprofil) sowie **RimRidgeWifi** (Netzliste,
  Suche) und **RimRidgeWifiPw** (Passwort mit Tastatur), beide von den Einstellungen aus
  (`src/ui/RimRidgeWifiCustFunc.*`). Projekt:
  `EEZStudio/TRGB-BikeComputer.eez-project`, Design-System:
  [`doc/design/rim-ridge-design-system.md`](doc/design/rim-ridge-design-system.md).
- `src/ui_eez/` ist **generiert** und wird bei jedem EEZ-Export komplett
  ersetzt -- nie von Hand editieren. Handgeschriebene Logik liegt in
  `src/ui/RimRidge*CustFunc.*`, angebunden über `src/UIFacade.cpp`.
- Auf dem Gerät prüfen ohne es anzufassen: `Tools/uishot.py` (Screenshot,
  Tap, Wischen; `doc/DEBUG.md`).
- EEZ-Projekt per Skript bearbeiten: Skill `.claude/skills/eezstudio/`
  (Projekt-Deltas in `PROJECT-NOTES.md` dort). Nach jeder JSON-Änderung
  exportiert der Agent selbst mit `Tools/eez_export_headless.sh` (EEZ Studios
  eigener Exporter) und testet auf dem Gerät; der Nutzer prüft im Canvas und
  exportiert nur noch aus eigenen Gründen manuell.
- Rest der alten SquareLine-UI: nur noch der FL-Screen `src/ui/ui_FL.c`/
  `uiFLmodel.cpp` (nur in der FL-Variante kompiliert, `#ifdef BC_FL_SUPPORT`;
  Quelle für die spätere EEZ-Umstellung, nicht löschen) und die MsgBox in
  `src/ui/ui_custFunc.c`. `src/ui/ui.c` hält nur noch den Zeiger
  `ui_MainScreen`. Einen Chart-Screen gibt es nicht mehr, er wird neu gestaltet.
  `src/ui/img/` enthält nur die von RimRidge genutzten Nav-/Spur-Icons
  (`nav_icons`, `lane_icon`, `roundabout-icon`).

## Binärlog und Wegequalität

- Offene Logdateien: ein SD-Schreibfehler legt eine offene Datei dauerhaft lahm (FatFS `fp->err`),
  deshalb fester DMA-Puffer und `BCLogger::checkOpenFiles()` (Größe prüfen, neu öffnen), siehe
  `doc/PITFALLS.md` „SD card: one failed write…“. Test: `sim sdfail`.
- Binärlog `L_*.bin`: Format v2, 64-Byte-Sätze mit Typ-Byte (Fahrdaten /
  Wegequalität / Stoß / manuelles Label). Layout in `src/LogRecords.h`, Reader
  `Tools/bikelog/record.py`. Beide nur gemeinsam ändern; `FORMAT_VERSION`
  erhöhen, wenn sich ein bestehendes Feld verschiebt oder seine Bedeutung
  ändert (ein neuer Satztyp oder bisher reservierte, nullgefüllte Bytes
  brauchen das nicht). `Tools/tests/test_logformat.py` kompiliert den
  Header auf dem Host und fängt Abweichungen.
- Sitzungen: jeder Boot schreibt nach `/BIKECOMP/CUR/` (laufende Nummer,
  `T_*.txt` = Zeit-Hinweise), der nächste Boot sortiert sie datiert ein,
  korrigiert 1970-Zeitstempel und legt die Kurzstatistik `I_*.txt` für die
  Logfile-Seite ab: `src/LogSessions.*`, reiner Teil `src/SessionStats.*`
  (Host-Test `test/native_sessionstats/`). Uhr: NTP oder GPS-Zeit von
  TrailBridge (Tag `UTC_TIME_MS`), `src/ClockSync.*`.
- Manuelles Wege-Label (Untergrund + Qualität 1–4, Ground Truth für die
  automatische Klasse): API `sensors.setRoadLabel*()`/`getRoadLabelState()`/
  `startRoadCapture()` in `src/I2CSensors.h` für den RQ-Ride-Screen; geloggt
  als Satztyp 3, dazu in Stoß-Sätzen und Rohdaten-Blöcken.
- BMI160 → `src/RoadQuality.*` (reiner Algorithmus: Rauheit, Stöße,
  Referenzfahrt, Steigung aus Beschleunigung). Host-Test:
  `test/native_roadquality/roadquality_test.cpp` (Build-Befehl im
  Dateikopf). Anbindung, CLI `rq` und Debug-Seite `/debug/imu` in
  `src/I2CSensors.cpp`.
- Rohdaten (`R_*.bin` auf Anforderung, `S_*.bin` Stoß-Ausschnitte): Format
  `src/RawCapture.h`, Reader `Tools/bikelog/raw.py`, Replay mit dem
  unveränderten Firmware-Algorithmus `Tools/rqreplay/rq_replay.cpp`
  (`bikelog raw replay`).
- Log-Dienst `Tools/BikeLogService/` (läuft auf ia216 aus `~/bikelog`, nicht
  aus dem Repo): holt Sitzungen per mDNS-Trigger vom BC ab (`/logfiles/` bzw.
  `/logfiles.json` + `/log/...`). Ändert sich das Namensschema auf der SD
  oder die HTML-Liste, `bikelogservice/sdlayout.py`/`puller.py` mitziehen.
- Push (Rad steht nicht in Reichweite des Pulls): Firmware lädt fertige Sitzungen per WebDAV
  hoch, `src/LogPush.*` (Seite `/push`, CLI `push`, Manifest `/bcpush.txt` auf der SD, TLS-Puffer
  während des Laufs im PSRAM), reiner Teil `src/LogPushCore.*` (Host-Test `test/native_logpush/`).
  Dienst holt aus dem Nextcloud-Eingang `BIKELOG_NEXTCLOUD_INBOX` ab (`bikelogservice/inbox.py`),
  gleiche Ablage wie Pull, Grabsteine gelten; was er überschreibt, liegt einmal unter `<data>/replaced/`,
  über `BIKELOG_INBOX_MAX_BYTES` holt er nicht. Doku `doc/LOGSERVICE.md` „Push“.
  **Der Upload-Link (`/s/<token>`) ist ein Geheimnis** (das Token ist der ganze Zugang): nie in
  Tests, Doku, Logs, Commits oder Chats -- nur erfundene Links (`https://cloud.example.com/s/AbC12`).
  Die Firmware zeigt ihn nur maskiert (`PushCore::maskUrl()`). Ist einer öffentlich geworden, zuerst
  die Freigabe in Nextcloud widerrufen, das Umschreiben der Historie ersetzt das nicht.
- Auswertung: `bikelog/report.py` (Kennzahlen einer Sitzung als JSON, `bikelog report`),
  `bikelog/training.py` (Trainingslast, Wochen, Zielrennen, wiederkehrende Anstiege; arbeitet
  nur auf dem Bericht-JSON, nie auf dem Binärformat). Im Dienst: Bericht-Cache und
  Hintergrundberechnung `analysis.py`, Seiten im Rim-&-Ridge-Design `webui.py` + `charts.py`
  (SVG auf dem Server). Ändert sich ein Feld des Bericht-JSON, `REPORT_VERSION` erhöhen --
  das berechnet alle gespeicherten Berichte neu.
- Wind im Bericht: `bikelog/weather.py` (einzige Stelle mit Netzzugriff: Open-Meteo, nur 0,1°-Zelle
  und Datum, Tagesdateien in `<data>/weather/`), `report.compute(..., weather=)` rechnet Gegenwind
  aus GPS-Kurs x `Athlete.wind_factor` in die Leistung; Entkopplung wird unterdrückt, wenn sie vom
  Faktor abhängt. Service: `analysis.compute_report()`, `wind.retry_after` im Bericht löst Neuberechnung
  aus. Leerlauf vorn/hinten schneidet `report.trim_idle()`, Höhensprünge im Stand
  `ridestats.corrected_heights()`. Tests `tests/test_wind.py` (Netz gesperrt in `conftest.py`).
- Fahrt in Worten (lokales LLM, Ollama, `BIKELOG_LLM_URL`): Prompt und Zahlen-Prüfung
  `bikelog/narrate.py` (beschriftete Fakten mit ausgeschriebenen Einheiten, Modell rechnet
  nichts), Hintergrund-Worker `bikelogservice/llm.py`, Tabelle `narratives`. Ändert sich der
  Prompt, `PROMPT_VERSION` erhöhen.
- Testfahrten: `bikelog/testride.py` (Sim-Flag `LOG_SIMULATED` oder GPS bewegt sich ohne
  Radsensor), im Index `sessions.test_kind` + `test_override` (Nutzer-Urteil), SQL `TEST_SQL`.
  Testfahrten sind in Liste und API ausgeblendet, zählen nicht im Training, gehen nach
  `Debug_Archive` (Status `test`), also nie nach Nextcloud/Komoot.
- Leerlauf-Sitzungen (`testride.idle()`, Spalte `sessions.idle`, auch Sitzungen ohne `L_`):
  nie gelistet, kein GPX, nach `BIKELOG_IDLE_ARCHIVE_DAYS` nach `<data>/archive/`
  (`archive.py`). Der Grabstein im Index bleibt, bis die Dateien nicht mehr in der Liste der
  SD-Karte stehen (`Storage.purge_gone()` beim Abruf). Löschen auf dem BC nur sofort über
  `/del/` der Firmware (`Puller.delete_files()`), nie vorgemerkt.
- Neustart unterwegs: Sitzungen mit Abstand <= `komoot_merge_gap_s` sind eine Fahrt
  (`tours.py`, auch für Komoot). Training rechnet pro Fahrt, Bericht über die verbundenen
  Sätze (`analysis.tour_report_for()`, Tabelle `tour_reports`), Seite `/tour/{id}`.
- Gerät = Abhol-Ziel des Dienstes; Netzwerkname: Standard je Build-Variante (`BC_HOSTNAME`:
  `TRGB-BC`, FL `TRGB-FL`, `src/WifiConfig.h`), änderbar auf `/wifi` (NVS `WifiSettings/host`,
  `WifiWebserver::setHostname()`, mDNS neu aus `checkLoop()`). Räder und Zuordnung Gerät → Rad ab Datum:
  `bikelog/bikes.py`, `<data>/bikes.json`, Seite `/bikes`; Sitzungs-Override `sessions.bike_id`.
  Der Bericht rechnet mit Fahrer + Rad (`bikes.effective_athlete()`, im Cache-Schlüssel).
- Strecken (`/routes`, geplant/regelmäßig): Prüfung wie TrailBridges `GpxParser` in
  `bikelog/routecheck.py` (rein, `tests/test_routecheck.py`; ändert sich der Parser der App,
  hier mitziehen und `routes.CHECK_VERSION` erhöhen), Ablage `bikelogservice/routes.py`
  (`<data>/routes.json` + `routes/`). Genau eine Strecke ist für TrailBridge markiert; die App
  pollt `/api/v1/trailbridge/route` (ETag = Revision, kein eigenes Passwort: Zugriff nur
  aus LAN/VPN), Vertrag in `doc/LOGSERVICE.md` „Strecken für TrailBridge".
- Karte (`/map`, Overlays für BRouter-Web in `~/brouter/web/config.js`): besuchte Kacheln z14/z17 und
  zwei Stufen feiner als angezeigt (`ZOOM_TILES_FINER`), Max Square/Cluster und Heatmap, reiner Teil `bikelog/explorer.py` (Kacheln als Paletten-PNG ohne
  Pillow), Speicher `bikelogservice/maptracks.py` (`<data>/map/`, Quellen Fahrt/Upload/Komoot,
  Doppelte über die Zeit, `MAP_VERSION`). Gezeichnet wird über `explorer.HeatIndex` und nur im Thread
  `bikelog-tiles`; Heatmap bis z14 liegt in `heat-cache.sqlite` (andere Pixel: `HEAT_VERSION` erhöhen). Handy-Aufzeichnungen: `bikelog/tripmode.py` trennt Rad
  von zu Fuß/Auto/Bahn. Zeitraum (`from`/`to`): `MapState.period()`, Regler für `/map` und BRouter-Web ein
  Skript in `bikelogservice/timefilter.py`; es schaltet auch die Kachelfarbe Cluster/Kilometer
  (`colour`, `MapState.metres_at()`, Stufen `explorer.km_steps()`, Paletten `explorer.DISTANCE_*`). Tests `tests/test_explorer.py`, `test_tripmode.py`, `test_map.py`.
- GPX-Import (`bikelog/gpximport.py`, `importer.py`): Sitzungen des Geräts `import`, nie
  exportiert; optional als frühere Teilnahme eines Ziels (`Event.participations`).

## Anstiege (Höhenprofil)

[`doc/CLIMB.md`](doc/CLIMB.md): Kategorien, Einstellungen, Demo.

- `src/ClimbProfile.*` ist der reine Algorithmus (Fenster zusammenfügen, Fuß
  und Gipfel finden, bewerten) samt aller Einstellwerte (`Climb::Config`,
  Tabelle `PARAMS`). Host-Test: `test/native_climb/climb_test.cpp`
  (Build-Befehl im Dateikopf) -- er füttert die Fahrten so, wie TrailBridge
  sie schickt. Ändert sich dort `RouteNavigator`/`ElevationProfile`, den
  Test mitziehen.
- `src/ClimbMonitor.*`: Anbindung (BLE-Task rein, UI-Task raus, eigener
  Mutex), NVS-Namespace `Climb`, CLI `climb`, `/debug/climb`. Ein neuer
  Einstellwert braucht nur ein Feld in `Climb::Config` und eine Zeile in
  `PARAMS`.
- Das Profil wird im Draw-Event von `rrclimb_profile` gezeichnet
  (`src/ui/RimRidgeClimbCustFunc.cpp`), ohne Canvas-Puffer.

## Streckenübersicht

[`doc/ROUTE.md`](doc/ROUTE.md): Ziel, Wegpunkte (`wpt`) und Anstiege der GPX-Route voraus.

- `src/RouteOverview.*` ist der reine Teil (Frame parsen, Revisions-Logik, Entfernung und
  Zeit aus den Ankern). Host-Test: `test/native_routeoverview/routeoverview_test.cpp`
  (Build-Befehl im Dateikopf), Testvektor ist das 78-Byte-Beispiel aus dem TrailBridge-
  PROTOCOL.md. Ändert sich das Protokoll, Test und `BikeOverviewProtocol.h` zusammen.
- `src/RouteMonitor.*`: Mutex, Radsensor-Weiterführung der Entfernung, CLI `route`
  (`route demo` zeigt den Screen ohne Handy), `/debug/route.json`.
- Zeilen der Liste entstehen zur Laufzeit (`RimRidgeRouteCustFunc.cpp`, wie die WLAN-Liste);
  Namen kürzt `fitText()` selbst (`LV_LABEL_LONG_DOT` bricht erst um, `doc/PITFALLS.md`).

## Geschwindigkeitsquelle (Rad oder GPS)

`src/SpeedSource.*` (reiner Teil, Host-Test `test/native_speedsource/`, Build-Befehl im Dateikopf):
Fällt der Radsensor aus (getrennt oder 5 s still) und meldet TrailBridge >= 8 km/h, kommen
Geschwindigkeit und Strecke aus `SPEED_CMS` (Zahl orange, Log-Flag `LOG_SPEED_GPS`); zurück nach
drei regelmäßigen Radmeldungen. Anbindung `Statistics::onGpsFix()`/`applySpeedUpdate()`, die Strecke
schiebt `Distance::addExternalDistance()` in die Basis, die nächste Radmeldung wird neue Basis
(keine Doppelzählung). Test am Gerät: Simulator-Build, `sim gps <km/h>` + `sim stop`.

## Akku-Ladezustand

`src/BatteryGauge.*` (reiner Teil): Der Prozentwert ist der **Anteil der verbleibenden
Laufzeit**, nicht die Zellenladung. Weil die Spannung im 3,5-V-Plateau nichts über die Zeit
sagt (zwei gleich lange Referenzläufe liegen dort 50 mV = 100 min auseinander), läuft eine
Uhr, die von der gemessenen Kennlinie korrigiert wird -- gewichtet nach der Steigung der
Kennlinie, also schnell an den steilen Enden und über Stunden im Plateau. Messreihen:
`Tools/TestData/battery-discharge-*.csv`, Host-Test `test/native_batterygauge/` (Build-Befehl
im Dateikopf) spielt beide Läufe durch und prüft den Fehler gegen die tatsächlich verbliebene
Zeit. Anbindung, RTC-Zustand über Resets hinweg und CLI `showbat`: `src/main.cpp`. Anzeige:
Das Symbol auf dem Hauptschirm wird nur eingefärbt (Zonen-Rampe, `batteryColor()` in
`RimRidgeCustFunc.cpp`), beim Laden liegt ein Blitz darüber; Prozent und Restzeit stehen auf
der WLAN-Seite, die ein Tipp auf das Akku- oder WLAN-Symbol öffnet. Die
Laufzeitkonstante `Config::fullRuntimeMin` stammt aus dem Labor (Display an, keine Sensoren,
Zimmertemperatur) und ist der Wert, den echte Fahrten nachjustieren müssen; die Minutenzeile
im Log schreibt dafür die geschätzte Restzeit mit.
Keine Temperaturkompensation -- das ist der nächste große Fehlerposten.

**Messpunkt** (LilyGO-Schaltplan): Der Teiler an GPIO4 hängt nicht an der Zelle, sondern an der
Systemschiene hinter der Stromumschaltung (USB über Diode, Akku über P-FET; Laderegler TP4065
direkt an USB). Am Akku liest er die Zelle minus FET-Abfall unter Last -- daher 3,91 statt 4,2 V
für „voll". Am Kabel liest er die USB-Spannung; der Ladestrom zeigt sich nur als Abfall in Kabel
und Stecker, der Wert hängt also am Kabel (dieselbe Ladung: 4355 mV an einem, 4757 mV an einem
anderen). **Beim Laden ist deshalb nichts über den Akku messbar**: Der Gauge hält seinen Wert,
ankert nach dem Abziehen (1,5 min Wartezeit fürs 60-s-Mittel) an der Spannung, und nach
Tiefschlaf oder Einschalten ebenso -- geladen wird normalerweise im Tiefschlaf. Nur Resets
mitten im Betrieb (Brownout, Absturz, Neustart) übernehmen den RTC-Zustand. Ein Versuch mit
Laderate aus dem Messwert und drei Blitzfarben wurde am 17.10.2026 wieder verworfen.

## Serielle Konsole

`src/SerialConsole.*`: Zeileneditor mit Verlauf und Tab-Completion vor SimpleCLI.
Neue Befehle mit `console.addCmd(name, callback, completer)` anlegen, Serial-Ausgaben
aus anderen Tasks in `SerialConsole::Output` einschließen, keine ANSI-Sequenzen
ausgeben (Details: `doc/PITFALLS.md`). Host-Test:
`test/native_console/console_test.cpp` (Build-Befehl im Dateikopf).

## Build

PlatformIO (`platformio.ini`, Board `esp32s3box`, pioarduino-Plattform,
Arduino-Framework). Environments:

* `trgb-esp32-s3` -- Default, "Gravel"-Variante (runder Touch-Controller).
* `trgb-esp32-s3-FL` -- Forumslader am Touren-/Pendlerrad. Zweite
  Priorität, nur auf explizite Anfrage bauen.
* `trgb-esp32-s3-ota`, `trgb-esp32-s3-FL-ota` -- dieselben Builds, Upload per
  WLAN über den eigenen `/update`-Endpunkt (curl, nicht espota). Flashen nur auf
  ausdrückliche Anfrage des Nutzers.
* `trgb-esp32-s3-sim`, `trgb-esp32-s3-sim-ota` -- Debug-Build mit
  Sensor-Simulator (`-DBC_SIM`, `src/SimSensors.*`): Fake-Speed/Cadence/Puls
  über `sim` (seriell), `/debug/sim` oder `bikelog sim <gpx>`, eigene
  NVS-Namespaces für die Statistik. Alles Simulator-Spezifische hinter
  `#ifdef BC_SIM`, die normalen Builds bleiben frei davon.
  [`doc/SIMULATOR.md`](doc/SIMULATOR.md).

Alle Environments bauen mit `custom_sdkconfig` (fünf BLE-Verbindungen und PSRAM-Boot-Init, Abschnitt `[env]`): Die
IDF-Bibliotheken werden einmal selbst kompiliert (~11 min) und liegen dann im
PlatformIO-Core-Verzeichnis. `sdkconfig.defaults` ist eingecheckt und darf nicht gelöscht oder von
Hand geändert werden, sonst wird neu kompiliert. Meldet ein Build
`*** Reinstall Arduino framework ***`, nicht parallel in einem zweiten Checkout bauen. Nach einem OTA
mit geänderter `custom_sdkconfig` auf dem Settings-Screen Version und Build-Tags prüfen: Eine
Firmware, die nicht bootet, wird kommentarlos zurückgerollt (`doc/PITFALLS.md`).

## Programmiersprachen-Präferenz

C++/PlatformIO für die Firmware. Python für Tools unter `Tools/` und
Skripte. Kein Java/Kotlin hier -- das ist die Android-Seite in
`../TrailBridge/`.
