# Roadmap

Was offen ist, grob nach Priorität. Was schon funktioniert, steht im
[Überblick](index.md); diese Seite sagt, wie gut es getestet ist und was als Nächstes
kommt. Hilfe ist willkommen, besonders an den markierten Stellen.

## Wo wir stehen

| Bereich | Stand |
|---|---|
| Sensoren, Hauptscreen, Aufzeichnung, Web-Oberfläche | im Alltag genutzt |
| Navigation aus OsmAnd | gefahren |
| Navigation mit GPX-Route und Anstiegs-Screen | einmal gefahren (2026-10-04). Danach wurde das Höhenprofil auf ein rollendes Fenster umgestellt und der Anstiegs-Screen überarbeitet; dieser Stand ist nur mit dem Host-Test geprüft, nicht am Gerät |
| Fahrzustände und Statistik | einmal gefahren (2026-10-04, [Cheatsheet](RIDE-TEST-CHEATSHEET.md)). Seitdem behoben: Ohne Trittfrequenz-Sensor zählte die ganze Fahrt als Rollen |
| Log-Sitzungen, Uhr per GPS | einmal gefahren. Seitdem behoben: Eine falsche GPS-Zeit verstellte die Uhr um Stunden; eine Sitzung endet jetzt auch, wenn die Fahrt beendet wird. Beide Korrekturen sind am Gerät ungetestet |
| [Wegequalität](ROADQUALITY.md) und manuelle Wege-Labels | zwei Fahrten; die Schwellen sind noch die ersten Schätzwerte |
| WLAN-Einrichtung am Gerät, Hotspot ([Doku](WIFI.md)) | am Gerät getestet; die Wahl des Netzes nach Empfangsstärke ist neu und ungetestet |
| Einstellungs-Seiten, BLE-Geräteseite, Log-Dienst | funktioniert |
| Log-Upload vom Fahrradcomputer (Push zur Nextcloud, [Doku](LOGSERVICE.md#hochladen-vom-fahrradcomputer-push)) | neu: lädt vom Gerät zu einer echten Nextcloud hoch (ca. 15 s je Datei), und der Dienst holt dort ab (2026-12-01, 109 Dateien). [Push und Pull zusammen](LOGSERVICE.md#push-und-pull-zusammen) (keine Datei zweimal übertragen): seit 2026-12-01 im Dienst, die Meldung am Gerät geprüft; noch nicht gesehen: dass das Gerät eine ihm neue Datei markiert und dass ein Push auf einen Pull mit neuen Dateien wartet |
| Geplante und regelmäßige Strecken im Log-Dienst, für TrailBridge bereitgestellt ([Doku](LOGSERVICE.md#geplante-und-regelmaige-strecken)) | neu: Dienst-Seite mit Tests, gegen die BRouter-Testdateien geprüft; die App-Seite (TrailBridge: Einstellung für die Adresse, Abfrage alle 15 min, Laden) ist gebaut und auf der JVM getestet, am Handy noch nicht |
| Karte mit besuchten Kacheln und Heatmap im Log-Dienst, Overlays in BRouter-Web ([Doku](LOGSERVICE.md#karte-besuchte-kacheln-und-heatmap)) | in Benutzung seit 2026-11-22: Komoot-Import einmal gegen das echte Konto gelaufen (nur per Knopf), Handy-Fahrten von Hand korrigiert (siehe bekannte Fehler); schnellere Heatmap und Zoom-Kacheln seit 2026-11-22 im Dienst, in BRouter-Web im Headless-Browser gesehen, am Handy noch nicht probiert; Zeitfilter seit 2026-11-22 im Dienst, im Headless-Browser getestet (auch in Handygröße), nicht am echten Handy; umschaltbare Kachelfarbe (Cluster oder Kilometer je Kachel) seit 2026-11-22 im Dienst, ebenso getestet; nächste Quadrate (fehlende Kacheln für die drei Größen über dem Max Square, Ebenen „Quadrat +N“) am 2026-12-06 geschrieben, an einer Kopie der echten Daten und im Headless-Browser getestet, noch nicht im laufenden Dienst |
| [Streckenübersicht](ROUTE.md) (Ziel, Wegpunkte, Anstiege der GPX-Route) | neu, am Gerät nicht gelaufen: Host-Test, Simulator-Build und ein Rendering des Screens auf dem Rechner gibt es; der Long Read des 512-Byte-Frames über eine echte BLE-Verbindung ist unerprobt |
| Höhenkalibrierung ([Doku](HEIGHT.md)) | Presets, manuelle Eingabe und Webseite am Gerät getestet; die GPS-Taste zeigt die GPS-Höhe des Handys an; das Kalibrieren damit wurde noch nicht ausprobiert |
| Fortschrittsanzeige beim Firmware-Update (Füllstand von unten) | am Gerät zu sehen; das Bild verschiebt sich und fällt aus, solange der Flash geschrieben wird -- eine Eigenschaft der Hardware ([Fallstricke](PITFALLS.md)) |
| Forumslader-Variante | baut, selten getestet; ihr Screen ist der letzte aus der alten SquareLine-Oberfläche |
| SD-Log nach einem Schreibfehler (fester DMA-Puffer, Wiederöffnen, rotes Symbol, [Fallstricke](PITFALLS.md)) | neu (06.12.2026) nach einer Fahrt ohne Datenlog: DMA-Puffer und Wiederöffnen (`sim sdfail`) am Gerät getestet; das rote Symbol bei dauerhaftem Fehler nur gebaut, nicht provoziert; noch nicht gefahren |
| GPS-Geschwindigkeit bei ausgefallenem Radsensor (Zahl orange) | neu (06.12.2026): Host-Test, am Gerät mit dem Simulator-Build (`sim gps`: Umschalten, Strecke mit GPS-Geschwindigkeit, zurück zum Rad ohne Doppelzählung, GPS weg); noch nicht mit echtem GPS gefahren |

## Bekannte Fehler

Offen, zu beheben.

- **Absturz beim Losfahren mit Heim-WLAN** (24.10.2026): WLAN noch verbunden und vier
  BLE-Gegenstellen gleichzeitig im Aufbau -- danach kam nichts mehr auf die SD-Karte (letzte
  `MEM`-Zeile: intern 12,5 KB frei, DMA 4,9 KB), etwa 12 Minuten später ein Panic. Der
  SD-Teil ist seit 06.12.2026 erklärt und behoben (auf dieser Fahrt passierte dasselbe:
  SD-Schreibfehler mangels DMA-Speicher, die FatFS je Datei festhält, siehe
  [Fallstricke](PITFALLS.md)). Offen bleibt der Panic (Speicher aus?). Vorschlag: die Zähler der
  Schreibfehler über einen Reset retten (RTC-RAM oder NVS).
- **Die Kategorie eines Anstiegs kann im rollenden Profil wieder fallen**: Sie wird aus dem
  steilen Kern im aktuellen Fenster berechnet; ist der Fahrer am Kern vorbei, kann sie
  sinken. Sie sollte je Anstieg (ID) festgehalten werden.
- **Der Handy-Filter der Karte urteilt falsch** (`Tools/bikelog/tripmode.py`): Beim ersten Import
  verwarf er 16 Radfahrten oder Radteile (Abfahrten mit einer Minute über 55 km/h, Anstiege unter
  10 km/h, Wechsel von Zug oder zu Fuß aufs Rad innerhalb einer Aufzeichnung) und übernahm
  5 Fahrten im Camper; von Hand korrigiert. Er braucht die Steigung, ein Urteil je Abschnitt und
  zeitgewichtete Perzentile. Erneutes Hochladen derselben Aufzeichnung holt gelöschte Fahrten
  zurück (nur Komoot-Touren bleiben gelöscht).

## Als Nächstes: unterwegs bedienbar

Sitzt das Gerät im Gehäuse, gibt es kein USB und meist kein WLAN. Alles, was man auf
einer Fahrt braucht, muss am Display gehen. Details: [Bedienung unterwegs](USABILITY-TODO.md).

- Wege-Labels, die sich auf schlechtem Weg treffen lassen, und eine Regel für Fehltipps.
- „Rad senkrecht" (Fahrstuhl) und „Rad auf dem Auto" erkennen und aus der Fahrt herauslassen.
- Durchschnittsgeschwindigkeit und die übrige Statistik auf dem Display. Sie wird
  berechnet und in der Web-Oberfläche gezeigt; der Hauptscreen hat kein Widget dafür.
- Restdistanz und Restzeit bis zum Ziel auf dem Navigations-Screen selbst (auf dem
  [Streckenscreen](ROUTE.md) stehen sie jetzt, einmal nach links wischen).
- Konfiguration am Gerät (Radumfang, Sensoren koppeln) -- heute nur in der Web-Oberfläche.
- Batteriestand der BLE-Sensoren auf dem Display (wird schon gelesen).

## Geplante Funktionen

Noch nicht entworfen.

- **Mehrere Räder je Fahrradcomputer** (der Log-Dienst kennt Räder und welcher
  Fahrradcomputer an welchem Rad fährt schon, siehe [Log-Dienst](LOGSERVICE.md#rader)): ein
  Fahrradcomputer wird umgebaut, das Rad an seinen Sensoren erkannt (Adresse des
  Trittfrequenz-/Speed-Sensors), mit Statistik, Kilometerstand und Einstellungen (Radumfang,
  Kalibrierung des Beschleunigungssensors) je Rad auf dem Gerät.
- **Service-Intervalle**: eine Seite, die sich merkt, wann Kettenöl, Kette, Ritzel,
  Umwerfer und Reifen zuletzt gewartet wurden, und die seither gefahrene Strecke zeigt.
  Baut auf dem Kilometerstand je Rad auf.
- **Streckenübersicht, der Rest** ([bisher fertig](ROUTE.md)): die noch zu steigenden
  Höhenmeter in einem begonnenen Anstieg (braucht eine Protokollerweiterung, siehe
  TrailBridge-Roadmap); ein Weg zum Screen vom Hauptscreen aus (heute nur Wischen nach
  links auf dem Navigations-Screen); und ein Pop-up kurz vor einem Wegpunkt, wie ihn der
  Navigations-Screen vor einer Abbiegung hat.
- **Richtung zurück zur Route**: Abseits der Route sendet TrailBridge nur die Entfernung
  zu ihr. Gewünscht: auch die Peilung, als Pfeil angezeigt. Braucht eine
  Protokollerweiterung.
- **Kopplung mit dem Handy**: Die BLE-Services von TrailBridge lassen sich ohne Kopplung
  und Verschlüsselung lesen; jedes BLE-Gerät in Reichweite kann sich verbinden und die
  Position mitlesen. Mit Bonding wäre die Verbindung verschlüsselt, und der
  Fahrradcomputer könnte sein Handy trotz der wechselnden Adresse wiedererkennen (siehe
  die bekannten Grenzen unten). Braucht Änderungen in der App und in der Firmware.
- **Sichern und Wiederherstellen** von Kilometerstand, Statistik und Einstellungen über
  die Web-Oberfläche. Sie liegen nur im Flash des Geräts und gehen verloren, wenn er
  gelöscht wird.
- **Touch-Sperre** gegen Geistertipps durch Regentropfen.
- **Karte, der Rest** ([bisher fertig](LOGSERVICE.md#karte-besuchte-kacheln-und-heatmap)): eine
  Heatmap-Ebene, die zur dunklen CARTO-Grundkarte passt; der Max-Cluster ist die größte
  zusammenhängende Gruppe von Cluster-Kacheln, keine Nachbarzählung, daher sind auf den
  Zoom-Kachel-Rastern 7-9 Ein-Kachel-Gruppen gleich groß und welche dunkel markiert wird, ist
  zufällig (Möglichkeiten am 22.11.2026 vorgeschlagen, nicht entschieden); „In BRouter
  bearbeiten" auf der Seite einer Strecke nimmt auch über den SSH-Tunnel die gespeicherte
  LAN-`planner_url` („In BRouter planen" auf `/map` wechselt schon zu `brouter.localhost`).
- **FIT-Export** im Log-Dienst, neben GPX.
- **Logs weiter auswerten** im Log-Dienst (baut auf Sitzungsbericht und Trainingsseiten
  und die Fahrt in Worten vom lokalen LLM auf): Trainingsvorschläge für die Zielrennen und
  ein Wochenrückblick vom lokalen LLM, das nur das JSON von Bericht und Training bekommt;
  Wegequalität auf
  OSM-Wege abgebildet (Map-Matching) und eine JOSM-Datei mit `smoothness`/`surface`-Vorschlägen
  zum Prüfen von Hand.

## TrailBridge-App

Die Android-App hat ihre eigene Roadmap:
[TrailBridge ROADMAP.md](https://github.com/euphi/TrailBridge/blob/main/ROADMAP.md).
Dort stehen die App-Seite der Funktionen auf dieser Seite und alles, was nur die App betrifft
(englische Übersetzung, Zeitraffer für die simulierte Fahrt, Meldungen an OsmAnd).

## Später

- Leistung auf dem Hauptscreen: Das Widget gibt es, eine Datenquelle nicht (BLE Cycling
  Power Service oder eine Schätzung). Das Binärlog hat dafür auch kein freies Feld.
- Distanzring auf dem Hauptscreen (der Mechanismus des Geschwindigkeitsrings lässt sich
  wiederverwenden).
- Diagramme auf dem Gerät; den alten Chart-Screen gibt es nicht mehr, er wird neu gestaltet.
- Ein Screen für die Wegequalität mit mehr als der farbigen Linie, und das Abstimmen der
  Schwellen an aufgezeichneten Fahrten.
- Forumslader-Screen im Rim-&-Ridge-Design; Forumslader-Strecke in der Statistik.
- Streckenlinie auf dem Display: der Verlauf einer GPX-Route um die aktuelle Position,
  um Abbiegungen kommen zu sehen und zurückzufinden. Braucht einen neuen BLE-Service
  für die Geometrie.
- Rückkanal vom Fahrradcomputer zu TrailBridge (heute gibt es keine schreibbare
  Characteristic): Tasten am Gerät für die App, Fahrtdaten aufs Handy,
  WLAN-Einstellungen vom Handy.
- Binärlog auf dem Gerät abspielen (heute geht das nur mit dem Forumslader-Textlog).
- Neues Gehäuse für das Canyon CP0007 Gravel-Cockpit -- parametrisches Modell in
  [`cad/`](https://github.com/euphi/TRGB-BikeComputer/tree/main/cad), die Maße aus Fotos
  sind noch mit dem Messschieber zu prüfen.
- Gehäuse für den Forumslader-Aufbau am Diamant Nhoma (ovales Display, ESP32-Gateway, sitzt
  auf Vorbau und Rennlenker): erster Entwurf in
  [`cad/fl/`](https://github.com/euphi/TRGB-BikeComputer/tree/main/cad/fl), noch nichts
  gedruckt, offene Maße stehen in `FL_GEHAEUSE.md` dort.

Niedrige Priorität:

- Erinnerung ans Essen und Trinken, nach Zeit oder Strecke.
- Radar (Garmin Varia über BLE).
- Akku-Restlaufzeit **verlässlicher** machen. Angezeigt wird sie: ein Tipp auf das Akku- oder
  WLAN-Symbol des Hauptschirms öffnet die WLAN-Seite, dort stehen Prozent und geschätzte
  Restzeit. Das Symbol selbst färbt sich nur (grün ab 80 %, orange, rot unter 20 %, beim Laden
  ein Blitz) -- 14x8 px Füllfläche sind für eine Balkenanzeige zu wenig. Die Schätzung kommt aus
  `src/BatteryGauge.*`: zählt die Laufzeit mit und lässt die gemessene Entladekurve sie
  korrigieren (Messreihen
  [`battery-discharge-20261013.csv`](https://github.com/euphi/TRGB-BikeComputer/blob/main/Tools/TestData/battery-discharge-20261013.csv)
  und
  [`battery-discharge-20261016.csv`](https://github.com/euphi/TRGB-BikeComputer/blob/main/Tools/TestData/battery-discharge-20261016.csv),
  Host-Test `test/native_batterygauge/`). Zwei Dinge fehlen, bevor die Zeit wirklich belastbar
  ist: die Laufzeitkonstante stammt aus zwei Laborläufen (Display an, keine Sensoren,
  Zimmertemperatur), und es gibt keine Temperaturkompensation -- Kälte verkürzt die Laufzeit
  und drückt gleichzeitig die Spannung. Der BME280 liegt dafür schon auf der Platine, misst
  aber vor allem die Wärme des Displays: Im geschlossenen Gehäuse beim Laden einige Kelvin
  über der Umgebung, auf der Fahrt im Fahrtwind nahe an ihr. Der Versatz muss je Lage
  bestimmt werden (die Geschwindigkeit taugt als Maß für den Fahrtwind).
  Nachjustieren an echten Fahrten: `Config::fullRuntimeMin` gegen die mitgeschriebene Restzeit.
- Echte Sensorwerte, die TrailBridge weiterreicht (z. B. ein Pulsgurt am Handy). Die
  Protokoll-Tags sind reserviert; der Fahrradcomputer koppelt seine Sensoren selbst,
  der Nutzen ist deshalb klein.

Auf der langen Bank:

- Mehrere Personen: Fahrerdaten, Ziele und Training je Person im Log-Dienst, Fahrten über
  Fahrradcomputer oder Rad zugeordnet.
- Höhenprofil und Streckenlinie auch bei OsmAnd-Navigation (heute nur mit einer
  GPX-Route). Die AIDL-Schnittstelle von OsmAnd liefert weder die Routengeometrie noch
  Höhen; das braucht eine Erweiterung in OsmAnd selbst.
- TrailBridge beim Start des Handys automatisch starten. Im Moment kein Bedarf.

## Hilfe gesucht

- Bessere und weitere Halter für den 3D-Druck, auch für andere Lenker.
- Animationen auf dem Display (Fahrzustand, Puls).
- Mehr aus der aufgezeichneten Wegequalität machen, z. B. Karten des Untergrunds oder
  Heatmaps aus vielen Fahrten.

## Bekannte Grenzen

- Der Fahrradcomputer verbindet sich mit der ersten TrailBridge-Instanz, die er findet.
  Android wechselt seine BLE-Adresse, das Handy lässt sich deshalb nicht wie die Sensoren
  fest zuordnen. Eine Kopplung würde das lösen, siehe die geplanten Funktionen.
- Eine Log-Sitzung endet mit einem Neustart oder wenn die Fahrt am Gerät beendet wird.
  Eine Pause mit ausgeschaltetem Gerät teilt eine Fahrt deshalb in zwei Sitzungen.
- Anstiege über 5 km kommen in gröberem Raster, siehe [Anstiege](CLIMB.md).
