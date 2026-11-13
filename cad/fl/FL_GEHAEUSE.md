# FL-Gehäuse (Forumslader-Variante) am Diamant Nhoma

Zweiter Entwurf, Stand 2026-11-12 (steckbar, Lenkerklemmung nach Fotos). Modell: `model_fl.py` (Teile, Selbsttest, STEP),
Maße mit Herkunft: `dimensions_fl.py`, Bilder: `render_fl.py`.

```
cad/.venv/bin/python cad/fl/model_fl.py    # Bericht, Selbsttest, export/TRGB_Gehaeuse_FL.step
cad/.venv/bin/python cad/fl/render_fl.py   # export/fl_*.png (am Rad), export/teil_*.png (einzeln)
```

Markierung wie in `../COCKPIT_ANALYSIS.md`: **[VORGABE]** vom Nutzer,
**[ALT-FL]** aus dem alten Modell, **[DATENBLATT]** Herstellerangabe,
**[GESCHÄTZT]** nachzumessen.

## 1. Ausgangslage

- **Rad:** Diamant Nhoma, Dropbar. Laut Händler-Datenblatt **[DATENBLATT]**:
  Vorbau Bontrager Comp, 31,8 mm, 7°, 4-Schrauben-Frontplatte, 1 1/8"-Schaft,
  Länge je nach Rahmengröße 60–100 mm; Lenker Bontrager Elite Gravel, Klemmung 31,8.
- **Display:** das ovale T-RGB 2.1" („Half Circle“). Umriss aus dem alten Modell
  `doc/FreeCAD/TRGB-Handlebar-FL.FCStd` **[ALT-FL]**: Kreis R 30,5, nach hinten ein
  trapezförmiges Kinn mit 35 mm breiter Abflachung (32,5 mm hinter der Kreismitte),
  19,8 mm tief, Fenster Ø 55. Das Kinn zeigt zum Fahrer (Foto
  `doc/IMG20230406075242-cropped.jpg`). Der kleine Akku sitzt im Modul **[VORGABE]**.
- **ESP32 (Bluetooth Classic zum Forumslader):** Wemos ESP32 38-pin, **ohne
  Stiftleisten** **[VORGABE]**. Gezeichnet 55 × 28,5 mm, 1,6 mm Platine + 3,5 mm
  Bauteile oben **[GESCHÄTZT]**: Händler nennen 48 × 26 bis 55 × 28. Bisher war er auf
  eine Plexiglasplatte quer unter dem T-RGB geklebt **[VORGABE]**.
- **Versorgung:** Kabel 3 × 1,5 mm² vom Forumslader (5 V, 12 V Akku, GND) **[VORGABE]**,
  gezeichnet Ø 8,5 **[GESCHÄTZT]**. Weil das Gehäuse steckbar ist, wird auch das Kabel
  getrennt: **Einbaubuchse SP13, 3-polig, IP68** **[VORGABE]**, Kabel mit Gegenstecker.
- **Steckbar** **[VORGABE]**: Der Lenkeradapter bleibt am Rad, das Gehäuse wird
  aufgeschoben und mit einer Rändelschraube gesichert.
- **USB-C-Einbaubuchse**, kleine Bauform **[VORGABE]**; gezeichnet als M12-Gewinde,
  Bohrung Ø 12,3 (wie beim Schalter 0,3 mm Zugabe, weil gedruckte Löcher schrumpfen).
- **Schalter** für die Versorgung vom Forumslader, Bohrung Ø 12,3 (wie im runden Gehäuse).

Das alte Modell rechnet in FreeCAD 1.1 nicht mehr neu, die gespeicherten Formen und
Skizzen lassen sich aber auslesen. Übernommen sind nur Displayumriss, Fenster, Lage
des USB-C am Modul und die Idee der Wago-Klemmen; die Klickfix-Anbindung entfällt.

## 2. Konzept

Das Gehäuse sitzt **oben auf Vorbau und Lenker**. Gebaut ist im Vorbau-System (Ursprung
Lenkerachse, x entlang des Vorbaus); mit −7°-Vorbau und 71,5° Lenkwinkel steigt der
Vorbau um 11,5°, um diesen Winkel ist das Display zum Fahrer geneigt.

### Lenkeradapter (bleibt am Rad)

- **Vorne:** umgreift den Lenker links und rechts neben der Frontplatte (je eine Schale
  Y ±21,5 … ±32,5, 47 mm lang), darunter je eine Klemmschale mit 2× M3 von unten. Sitz
  Ø 32,8 für 0,5 mm Gummiband, 1 mm Klemmspalt. Die Schalen enden 12,5 mm neben der
  Frontplatte; rechts ist der Lenker noch 45 mm lang 31,8 dick.
- **Sattel** zwischen den Schalen **[VORGABE: der Adapter soll als Ganzes aufsitzen]**:
  umschließt die Frontplatte des Vorbaus oben wie die Schalen den Lenker (R 19 + 0,5 mm
  Gummi), Flanken bis 10 mm über die Lenkerachse. Vorne endet er 1 mm über den
  Schraubenköpfen der Frontplatte (ab X +12 nur noch Z ≥ 14,5), hinten 1 mm über dem
  Vorbau-Körper (ab X −4 nur noch Z ≥ 18). Die Frontplatte ist dabei als Zylinder Ø 38
  genähert — die echte hat Schraubenbuckel, den Rest füllt Moosgummi.
- **Zunge** in der Mitte des Sattels: Zwischen den Schraubenbuckeln des Klemmkörpers
  liegt der Lenker oben in einer U-förmigen Aussparung frei (Draufsicht-Foto, ~16 mm
  breit). Dort reicht die Zunge (14 mm breit, 10 mm lang ab der Trennfuge nach hinten)
  bis auf den Lenker und sitzt wie die Schalen mit 0,5 mm Gummi auf; sie sichert zugleich
  gegen Verdrehen um die Lenkerachse. **Länge des U nachmessen** (im Foto verkürzt).
- **Platte** 6,5 mm (Z 20,5 … 27) zwischen den Schalen und nach hinten über den Vorbau
  (3,5 mm Luft zur Vorbau-Oberkante), hinten ein **Fuß** (12 × 28 mm) mit 1 mm Gummi auf
  dem Vorbau. Er nimmt das Gewicht und verhindert das Abkippen nach hinten unten.
- **Schwalbenschwanz-Nut** in der Platte, 4,2 mm tief, Wurzel 18 / Grund 22 mm breit
  (Flanke 26,6°), über die Länge um 1,2 mm verjüngt (hinten schmaler). **Vorne offen,
  hinten Ende.**
- **Lasche** rechts hinten (X −36, Y −36), 3,6 mm dick, mit Ø 3,8 für die
  Rändelschraube; dahinter ein Block bis zur Plattenoberkante als hinterer Anschlag.
- **Nichts hinter X −46:** Die Rückwand des Gehäuses bleibt ~29 mm vor der Ahead-Kappe
  (90er Vorbau laut Foto; der Selbsttest prüft den Abstand).

### Gehäuse aufschieben

Unter dem Boden hängt die **Schiene** (X −41 … +23,5, gleiche Verjüngung, 0,2 mm Luft).
Das Gehäuse wird **von vorne nach hinten** auf den Adapter geschoben, bis es sich in der
verjüngten Nut festkeilt (ein verjüngter Schwalbenschwanz lässt sich nur vom breiten Ende
her einschieben). Seitlich und nach oben hält der Keil, nach vorne (Bremsen) die
**Rändelschraube M3×8** von unten durch die Lasche des Adapters in eine Buchse im Klotz
unter dem Boden (Klotz 8 × 7 × 2,7 mm, außen neben der Adapterplatte). Die Schraube sitzt
hinter der rechten Klemmschale neben dem Vorbau und ist von unten erreichbar. Der
Selbsttest schiebt das Gehäuse 2, 10, 30 und 60 mm nach vorne und prüft, dass es nirgends
anstößt.

Von oben nach unten (Höhen senkrecht zum Vorbau, über der Lenkerachse):

| Teil | Höhe | Inhalt |
|---|---|---|
| `fl_deckel` | 64,6 … 69,4 | Platte 4,8 mm, Fenster Ø 55 mit 45°-Fase, Glasstufe 3,2 mm |
| `fl_ring` | 31,0 … 64,6 | oben Tasche für das Modul, unten Fach 17 mm hoch |
| `fl_traeger` | 27,0 … 31,0 | Boden 4 mm, darunter die Schiene (bis 23,0) und der Klotz der Sicherung |
| `fl_adapter` | 0,5 … 27,0 | Platte mit Nut, obere Lenkerschalen, Sattel über der Frontplatte, Fuß, Lasche |
| `fl_klemme_*` | −21,0 … −0,5 | untere Lenkerschalen |

Grundriss 74,6 × 80 mm (vorne Ecken R 18, hinten R 8). Glas 67,8 mm über der
Lenkerachse, Oberkante 69,4. Die Steckbarkeit kostet 7 mm Höhe (Nut 4,2 + Platte 2,5
darunter), weil die Nut nicht über die Frontplatte des Vorbaus hinunter darf.

### Fach unter dem Modul

- **ESP32** vorne, quer, flach auf den Boden des Trägers geklebt (wie bisher auf die
  Plexiglasplatte, nur ohne eigene Platte). Oben bei 36,1, darüber 11,9 mm frei bis zum
  Modul. Eine Mulde zum Ausrichten gibt es nicht: Der Träger wird kopfüber gedruckt, ihr
  Boden wäre eine Brücke über die ganze Platine.
- **Wago 221** dahinter in der Mitte (Platz 13 × 22 × 9).
- **USB-C** mittig in der **Rückwand** (zum Fahrer), Achse 8,5 mm über dem Boden;
  dahinter 14 mm Tiefe und Ø 16 für die Mutter. Die Modulauflage hinten ist dafür geteilt
  (Y ±7 … ±17).
- **Schalter** rechts in der **Seitenwand** (X −27), gleiche Höhe, Mutter in einer Tasche
  Ø 16 × 7 im Ring, nach unten ins Fach offen.
- **SP13-Buchse** links in der **Seitenwand** (X −27, Achse 41 über der Lenkerachse),
  Bohrung Ø 13,5, Flansch Ø 18 über der Fuge zum Träger; die Mutter dreht sich in einer
  Tasche Ø 19,5 × 7 im Ring, nach unten ins Fach offen. Innen bleiben 20 mm für Körper und
  Lötfahnen; außen stehen Stecker und Kabel nach links ab (gezeichnet 40 mm).
  Drei Buchsen in einer Ecke (Schalter, USB-C, SP13) kreuzten sich mit ihren Körpern,
  daher die Verteilung auf drei Wände.
- **Winkelstecker am USB-C des Moduls:** Kammer rechts neben dem Modul, 7,5 mm breit,
  nach unten ins Fach offen. Reicht nur für einen flachen 90°-Stecker.
- **Ablauf:** zwei Löcher Ø 3 im Boden bei X −20, Y ±34, außerhalb der Adapterplatte.

### Modul

Liegt vorne auf einem Block (Y ±12) und hinten auf einer Leiste an der Rückwand, je
2,5 mm breit; der Deckel drückt es am Glasrand nieder (Schaumstoff auf den Auflagen).
Das Glas deckt den ganzen Umriss, eine Stufe unter dem Glas gibt es nicht.

## 3. Verschraubung

Alles von unten, von oben ist keine Schraube zu sehen; Gewinde nur in Heatset-Buchsen.

| Schrauben | Weg | Kopf |
|---|---|---|
| 3× M2×20 | Ring → Deckel (vorne Mitte, hinten in beiden Ecken) | 17,4 mm tief im Ring versenkt (Bohrung Ø 4,4 von unten) |
| 4× M2×6 | Träger → Ring (vorne Y ±18, hinten X −43,5 Y ±13, neben Schiene und USB-C) | im Träger versenkt, vom Adapter verdeckt |
| 4× M3×16 | Klemmschale → Lenkerschale im Adapter | 5,5 mm in der Buchse |
| 1× M3×8 Rändel | Lasche des Adapters → Klotz unter dem Boden | 4,4 mm in der Buchse, von unten |

Buchsen: 3 + 4 × M2×3 (Bohrung Ø 3,2 × 4), 5 × M3 (Ø 4,2 × 6).

**Reihenfolge:** Modul in den Ring, Deckel drauf, von unten verschrauben. ESP32,
Wago, Schalter, USB-C und SP13-Buchse einbauen (ESP32 auf den Träger kleben), Träger von
unten anschrauben. Adapter aufs Rad, Klemmschalen von unten anziehen. Gehäuse von vorne
aufschieben, bis es klemmt, Rändelschraube von unten, Kabel einstecken.

## 4. Druck

| Teil | Lage | Hinweise |
|---|---|---|
| `fl_deckel` | Oberseite aufs Bett | Fensterfase und Außenfase 45° |
| `fl_ring` | **kopfüber** (Fuge zum Deckel aufs Bett) | aufrecht wären die Decken über dem Fach freie Überhänge; kopfüber hängen nur die 2,5 mm breiten Modulauflagen |
| `fl_traeger` | **kopfüber** (ebene Oberseite aufs Bett) | Schiene und Klotz stehen nach oben, die Schiene wird nach oben breiter (26,6°) |
| `fl_adapter` | **kopfüber** (Plattenoberseite aufs Bett) | Lenkerschalen, Sattel und Fuß nach oben offen; **die Decke der Nut ist eine Brücke von 22,6 mm**; die Lasche hängt 2,9 mm über dem Bett, hinten vom Anschlagblock und innen von der Platte gestützt |
| `fl_klemme_*` | wie eingebaut | Sitz nach oben offen |

Die Nut liegt im Adapter und nicht im Boden, weil nur so beide Teile ohne Stützen
druckbar sind (eine Schiene auf der Adapterplatte ließe die Platte kopfüber in der Luft
hängen). Der Selbsttest prüft das: keine nach unten zeigende Fläche über 100 mm²
außerhalb des Betts (bekannte Brücken werden gemeldet), dazu paarweise Durchdringung
aller Teile und Bezugskörper, Gewindelängen, Abstand zur Ahead-Kappe und das Aufschieben.

## 5. Offen — bitte am Rad bzw. am Teil messen

Vorerst gelten die Annahmen unten **[VORGABE 2026-10-21]**; nachmessen, bevor gedruckt
wird, was am Rad anliegt (Vorbau, Lenker).

| Maß | Annahme | Wirkt auf |
|---|---|---|
| ~~Vorbau-Länge~~ | aus Foto 2026-11-12: 74 bis Vorderkante Schaftklemmung → 90er | Abstand Rückwand ↔ Ahead-Kappe (~26 mm) |
| Vorbau-Winkel montiert (±7°), Lenkwinkel | −7°, 71,5° → steigt 11,5° | Neigung des Displays |
| ~~Frontplatte: Ø, Breite, Schrauben~~ | aus Fotos 2026-11-12: Ø 38, 40 breit, Schrauben ±14,5 / ±9 (±2 mm) | Unterkante Träger (20,5), Lenkerschalen ab ±21,5 |
| ~~Lenker 31,8 mm bis~~ | aus Fotos: rechts ±65, links mehr | Lenkerschalen ±21,5 … ±32,5 |
| Vorbau-Oberkante, Breite | 17 über der Achse (offen), Breite aus Foto ~30 | Fuß |
| U zwischen den Schraubenbuckeln: Breite, Länge ab Trennfuge, Lage der Trennfuge | 16, 11 (verkürzt), Fuge über der Lenkerachse | Zunge des Sattels |
| Spacer über dem Vorbau, Ahead-Kappe | keine, Kappe 6 mm | Freigang hinten |
| ESP32: Maße | 55 × 28,5 × 5,1 | Lage im Fach |
| SP13-Buchse: Gewinde, Flansch, Mutter, Tiefe innen, Stecker | M13, Ø 18, über Eck 18, 20 tief, Ø 17 × 40 | linke Seitenwand (Tasche Ø 19,5) |
| USB-C-Einbaubuchse: Gewinde, Mutter, Tiefe | M12, Ø 16, 14 tief | Rückwand Mitte |
| Schalter: Bohrung, Mutter, Tiefe | Ø 12, Ø 16, 14 tief | rechte Seitenwand |
| Rändelschraube M3×8: Kopf-Ø | ca. 10 | Lasche (Y −36, zwischen Klemmschale und Vorbau) |
| Winkelstecker am Modul-USB-C | 7,5 mm neben dem Modul | Kammer rechts |
| Lage des Modul-USB-C (rechts?) | rechts, aus dem alten Modell gelesen | Kammer |

Fragen zum Konzept:

- **Flacher bauen:** Die Fachhöhe von 17 mm bestimmen die Muttern von Schalter, USB-C
  und SP13 (Ø 16 … 19,5). Säßen sie höher neben dem Kinn des Moduls, reichten etwa
  10 mm für ESP32 und Wago — das Gehäuse würde rund 7 mm niedriger. Dafür müssten die
  hinteren Deckelschrauben umziehen.
- Die Rändelschraube sitzt unter dem Gehäuse neben dem Vorbau; falls sie dort schlecht
  erreichbar ist, kann die Lasche weiter nach außen (Y −40) oder nach hinten.
- Sonnenschutz wie beim CP0007-Deckel?
- Form: Der Grundriss ist ein abgerundetes Rechteck, weil die Deckelschrauben in den
  Ecken außerhalb des Moduls sitzen müssen. Rundere Form nur mit anderen Schraubenlagen.
