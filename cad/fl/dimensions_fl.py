"""Masse fuer das FL-Gehaeuse (Forumslader-Variante) am Diamant Nhoma.

Erster Entwurf. Herkunft jedes Werts steht dabei:
  [VORGABE]   vom Nutzer genannt
  [ALT-FL]    aus dem alten FreeCAD-Modell doc/FreeCAD/TRGB-Handlebar-FL.FCStd
              (Skizzen ausgelesen, das Modell selbst rechnet nicht mehr neu)
  [DATENBLATT] aus Herstellerangaben
  [GESCHAETZT] am Rad bzw. am Bauteil nachzumessen

Konzept: Das Gehaeuse sitzt oben auf Vorbau und Lenker. Ein Lenkeradapter
umgreift den Lenker links und rechts neben der Vorbau-Klemmung (je eine
Klemmschale, Schrauben von unten) und liegt hinten mit einem Fuss auf dem
Vorbau; das Gehaeuse wird auf seine Schwalbenschwanz-Schiene geschoben. Das Modul liegt oben, darunter ein Fach fuer den ESP32 (Bluetooth
Classic zum Forumslader), die Wago-Klemmen, Schalter und USB-C-Buchse.

Koordinaten (lokal, im Vorbau-System):
  Ursprung = Lenkerachse in der Mitte des Vorbaus
  +x = entlang der Vorbau-Achse nach vorne, +y = links, +z = senkrecht zur
  Vorbau-Achse nach oben
Fuer den STEP wird alles um den Vorbau-Winkel gedreht, dort ist +X vorne
waagerecht und +Z senkrecht nach oben.
"""

# --- Rad: Diamant Nhoma (Gen 3) ----------------------------------------------
# Laut Haendler-Datenblatt [DATENBLATT]: Vorbau "Bontrager Comp, 31.8 mm,
# Blendr-kompatibel, 7 Grad", Laenge je nach Rahmengroesse 60..100 mm;
# Lenker "Bontrager Elite Gravel", Klemmung 31,8; Gabelschaft 1 1/8".
BAR_D = 31.8
BAR_CLAMP_ZONE_HALF = 65.0      # rechts noch 45 mm neben der Frontplatte 31,8, dann Absatz; links mehr [FOTO 2026-11-12]
BAR_TOPS_D = 23.8               # nur fuer den Bezugskoerper

STEM_LENGTH = 90.0              # Lenkerachse -> Schaftachse [FOTO: 74 bis Vorderkante Schaftklemmung + R 19]
STEM_ANGLE_DEG = 7.0            # Vorbau-Winkel gegen die Senkrechte auf den Schaft
HEAD_ANGLE_DEG = 71.5           # Lenkwinkel [GESCHAETZT]
STEM_NEGATIVE = True            # Vorbau "nach unten" montiert (-7 Grad) [GESCHAETZT]

STEM_BODY_WIDTH = 30.0          # Vorbau-Koerper in Y hinter der Frontplatte [FOTO, ca. 28..30]
STEM_BODY_TOP = 17.0            # Oberkante Vorbau-Koerper ueber der Achse [GESCHAETZT]
STEM_BODY_BOTTOM = -17.0
BAR_CLAMP_OD = 38.0             # Frontplatte um den Lenker, Aussen-D [FOTO, ca. 37..38]
FACEPLATE_WIDTH = 40.0          # Frontplatte in Y [FOTO, ca. 39..40]
FACEPLATE_BOLT_Y = 14.5         # Schrauben der Frontplatte [FOTO, ca. 29 quer, 18 uebereinander]
FACEPLATE_BOLT_Z = 9.0
FACEPLATE_BOLT_HEAD_D = 8.5
FACEPLATE_BOLT_HEAD_PROUD = 5.5  # so weit stehen die Koepfe vor der Platte

STEERER_D = 28.6                # 1 1/8"
STEERER_CLAMP_OD = 38.0
STEERER_CLAMP_HEIGHT = 40.0
TOP_CAP_D = 34.0
TOP_CAP_HEIGHT = 6.0            # Kappe + Schraubenkopf, ohne Spacer ueber dem Vorbau [GESCHAETZT]

# --- Displaymodul T-RGB 2.1" "Half Circle" (das ovale) [ALT-FL] ----------------
# Umriss aus "Ausschnitt T-RGB" (Sketch001): Kreis R 30,5, nach hinten ein
# trapezfoermiges Kinn mit 35 mm breiter Abflachung, 32,5 mm hinter der
# Kreismitte. Das Glas deckt den ganzen Umriss. Auf dem Foto
# (doc/IMG20230406075242-cropped.jpg) zeigt das Kinn zum Fahrer.
# Der Akku sitzt im Modul zwischen Anzeige und Platine [VORGABE].
MODULE_R = 30.5
MODULE_FLAT_HALF = 17.5
MODULE_FLAT_BACK = 32.5          # Abflachung hinter der Kreismitte
MODULE_TANGENT = (27.07, -14.04)  # Uebergang Kreis -> Kinn (y quer, x laengs, ab Kreismitte)
MODULE_DEPTH = 19.8              # Glas bis Rueckseite ("DatumPlane - Height T-RGB") [ALT-FL]
MODULE_CLEARANCE = 0.4
WINDOW_D = 55.0                  # Fenster ("Fenster Display", R 27,5) [ALT-FL]
# USB-C des Moduls: rechte Seite (-Y), 19 mm hinter bis 3,5 mm vor der
# Kreismitte, 10..20 mm unter der Glasoberseite ("Pocket - USB-C") [ALT-FL].
MODULE_USB_X = (-19.5, 3.5)
MODULE_USB_DEPTH = (10.0, 20.0)
USB_PLUG_SPACE = 7.5             # Platz neben dem Modul fuer einen flachen Winkelstecker

# --- ESP32 (Bluetooth Classic) -----------------------------------------------
# "Wemos ESP32 38-pin" [VORGABE]. Haendlerangaben fuer 38-polige DevKits
# streuen zwischen 48 x 26 und 55 x 28 mm; gezeichnet ist das groesste.
# Ohne Stiftleisten [VORGABE], flach auf den Boden des Traegers geklebt
# (bisher auf eine Plexiglasplatte quer unter dem T-RGB [VORGABE]).
ESP_LENGTH = 55.0                # quer (Y)
ESP_WIDTH = 28.5                 # laengs (X)
ESP_PCB = 1.6
ESP_PINS_BELOW = 0.0             # ohne Stiftleisten [VORGABE]
ESP_PARTS_ABOVE = 3.5            # WROOM-Abschirmung, Micro-USB
ESP_CLEARANCE = 0.4

# --- Einbauteile -------------------------------------------------------------
# USB-C-Einbaubuchse, kleine Bauform [VORGABE: "12 mm Bohrung?"]: M12-Gewinde,
# Bohrung wie beim Schalter 0,3 mm groesser, weil gedruckte Loecher schrumpfen.
# Lage: USB-C mittig in der Rueckwand, Schalter rechts in der Seitenwand
# (spiegelbildlich zur SP13-Buchse links) -- drei Buchsen in einer Ecke
# kreuzten sich mit ihren Koerpern.
USBC_HOLE_D = 12.3
USBC_Y = 0.0
SWITCH_HOLE_D = 12.3             # wie im runden Gehaeuse (D 12) [VORGABE dort]
SWITCH_X = -27.0
PANEL_NUT_SPACE = 16.0           # Mutter muss sich drehen lassen (D 16)
PANEL_NUT_DEPTH = 7.0            # Tasche innen hinter der Seitenwand (Schalter)
PANEL_BODY_DEPTH = 14.0          # Platz hinter der Wand
PANEL_Z_ABOVE_FLOOR = 8.5        # Achse ueber dem Boden: halbe Mutter + Luft
# Kabel vom Forumslader: 3 x 1,5 mm^2 (5 V, 12 V Akku, GND) [VORGABE].
# H05VV-F 3G1,5 ist ca. 8,5 mm dick [GESCHAETZT]. Weil das Gehaeuse steckbar
# ist, wird auch das Kabel getrennt: Einbaubuchse SP13, 3-polig, IP68
# [VORGABE 2026-11-12], Kabel mit Gegenstecker. In der Rueckwand ist dafuer
# kein Platz (die Mutter reicht bis unter das Kinn des Moduls), sie sitzt
# hinten in der linken Seitenwand, wo der Ring oberhalb des Fachs massiv ist.
# Masse der SP13-Buchse [GESCHAETZT, am Teil nachmessen]: Gewinde M13,
# Flansch D 18, Mutter innen SW 16 (ueber Eck ca. 18), Koerper mit Loetfahnen
# ca. 20 mm hinter der Wand, Stecker aussen D 17 und ca. 40 mm lang.
CABLE_D = 8.5
SP13_HOLE_D = 13.5               # M13 + 0,5 (gedruckte Loecher schrumpfen)
SP13_NUT_SPACE = 19.5            # Mutter muss sich drehen lassen
SP13_NUT_DEPTH = 7.0             # Tasche innen hinter der Wand (Mutter ca. 4)
SP13_FLANGE_D = 18.0             # ebene Dichtflaeche aussen
SP13_BODY_D = 13.0               # hinter der Mutter (Loetfahnen)
SP13_BODY_DEPTH = 20.0           # Koerper samt Loetfahnen hinter der Wand
SP13_PLUG_D = 17.0
SP13_PLUG_LENGTH = 40.0
SP13_X = -27.0
# Wago 221 fuer die Verteilung [ALT-FL "Pocket Kabelfuehrung / Wago 221"]
WAGO_ZONE = (13.0, 22.0, 9.0)    # x, y, z

# --- Gehaeuse ----------------------------------------------------------------
HALF_WIDTH = 40.0
FRONT_X = 28.0                   # Vorderkante (lokal)
WALL = 3.2
FRONT_CORNER_R = 18.0
REAR_CORNER_R = 8.0
MODULE_CENTER_X = -10.5          # Kreismitte des Moduls
REAR_GAP_TO_TOPCAP = 3.0         # Luft zwischen Rueckwand und Ahead-Kappe

# Steckbar [VORGABE 2026-11-12]: Der Lenkeradapter (Klemmschalen, Fuss, dazwischen
# eine Platte mit Schwalbenschwanz-Nut) bleibt am Rad. Unter dem Gehaeuseboden
# haengt die Schiene; das Gehaeuse wird von vorne nach hinten aufgeschoben, bis
# es sich in der verjuengten Nut festkeilt, und mit einer M3-Raendelschraube
# von unten gesichert. (Ein verjuengter Schwalbenschwanz laesst sich nur vom
# breiten Ende her einschieben.) Die Nut liegt im Adapter und nicht im
# Boden, weil nur so beide Teile ohne Stuetzen kopfueber druckbar sind (die
# Schiene steht dann nach oben und wird breiter, die Nut-Decke ist eine Bruecke
# von 22 mm).
ADAPTER_BOTTOM_Z = 20.5          # Platte: 1,5 mm ueber der Frontplatte (R 19) [FOTO]
ADAPTER_SKIN = 2.5               # Platte unter der Nut
ADAPTER_REAR_X = -46.0           # 0,6 mm vor der Rueckwand des Gehaeuses
ADAPTER_REAR_HALF_Y = 32.0       # Platte hinter den Klemmschalen (ueber dem Vorbau, 3,5 mm Luft)
RAIL_ROOT_WIDTH = 18.0           # Schiene am Boden ...
RAIL_TIP_WIDTH = 22.0            # ... und unten (Flanke 26,6 Grad gegen senkrecht)
RAIL_HEIGHT = 4.0
RAIL_TAPER = 1.2                 # hinten so viel schmaler als vorne: von vorne eingeschoben keilt es sich fest
RAIL_FRONT_X = 23.5
RAIL_REAR_X = -41.0
RAIL_CLEARANCE = 0.2             # Nut je Seite und unten
RAIL_STOP_GAP = 0.3              # Nutende hinter der Schiene in gezeichneter Stellung
# Sicherung: Buchse in einem Klotz unter dem Boden, rechts neben der
# Adapterplatte; die Raendelschraube kommt von unten durch eine Lasche des
# Adapters (hinter der Klemmschale, neben dem Vorbau). Ein Block hinter dem
# Klotz ist zugleich der hintere Anschlag.
LOCK_SCREW = (-36.0, -36.0)
LOCK_BOSS = (8.0, 7.0, 2.7)      # Klotz unter dem Boden: x, y, Hoehe
LOCK_TAB_THICKNESS = 3.6         # Lasche des Adapters unter dem Klotz
LOCK_SCREW_LENGTH = 8.0          # 3,6 Lasche + 4,4 in der Buchse
LOCK_GAP = 0.2
ADAPTER_PLATE = ADAPTER_SKIN + RAIL_HEIGHT
CARRIER_THICKNESS = 4.0          # Gehaeuseboden
BAY_HEIGHT = 17.0                # Fach unter dem Modul: Mutter D 16 + Luft + Buchse der Sicherung
LEDGE_WIDTH = 2.5                # Auflage fuer das Modul
LEDGE_THICKNESS = 1.5
LIP = 1.6                        # Deckel ueber dem Glas
DECKEL_THICKNESS = 4.8           # M2x3-Buchse in 4 mm Bohrung + 0,8 Deckschicht [VORGABE CP0007]
TOP_CHAMFER = 2.0

# --- Klemmung am Lenker -------------------------------------------------------
CLAMP_Y_IN = 21.5                # neben der Frontplatte (40 breit) + 1,5 mm
CLAMP_Y_OUT = 32.5
CLAMP_HALF_X = 23.5
CLAMP_RUBBER = 0.5               # Gummiband im Sitz
CLAMP_SPLIT_GAP = 1.0            # Klemmspalt
CLAMP_BELOW = 21.0               # Unterschale reicht so tief unter die Lenkerachse
CLAMP_SCREW_X = 19.6
CLAMP_SCREW_LENGTH = 16.0

# Sattel zwischen den Schalen [VORGABE 2026-11-12: der Adapter soll als Ganzes
# aufsitzen]: umschliesst die Frontplatte oben wie die Schalen den Lenker, Luft
# fuer Gummi wie dort. Die Frontplatte ist als Zylinder D 38 genaehert -- die
# echte hat Schraubenbuckel, die Luft fuellt Moosgummi. Vorne enden die Flanken
# ueber den Schraubenkoepfen, hinten ueber dem Vorbau-Koerper.
SADDLE_BOTTOM_Z = 10.0           # so tief reichen die Flanken des Sattels
SADDLE_FRONT_X = 12.0            # davor bleibt es ueber den Schraubenkoepfen frei
SADDLE_REAR_X = -4.0             # dahinter ueber dem Vorbau-Koerper (dort beginnt die Rundung)
SADDLE_CLEARANCE = 1.0           # ueber Schraubenkoepfen und Vorbau-Koerper
# Zwischen den Schraubenbuckeln des Klemmkoerpers liegt der Lenker oben in einer
# U-foermigen Aussparung frei [FOTO 2026-11-12, Draufsicht]: ca. 16 mm breit,
# hinter der Trennfuge zur Frontplatte. Dort reicht eine Zunge des Sattels bis
# auf den Lenker (Sitz wie die Schalen) und sichert gegen Verdrehen.
# Laenge des U nach hinten im Foto verkuerzt -- nachmessen.
U_WIDTH = 16.0
U_FRONT_X = 0.0                  # Trennfuge Frontplatte/Klemmkoerper ueber der Lenkerachse [GESCHAETZT]
U_LENGTH = 11.0                  # nach hinten [FOTO, perspektivisch verkuerzt; eher mehr]
U_CLEARANCE = 1.0                # Zunge je Seite und hinten schmaler als das U

# Fuss hinten auf dem Vorbau
FOOT_X = (-41.0, -29.0)
FOOT_RUBBER = 1.0

# --- Verschraubung (wie CP0007) [VORGABE] ---------------------------------------
M2_CLEARANCE_D = 2.6
M2_HEAD_D = 4.4
M2_HEAD_HEIGHT = 2.0
M2_INSERT_HOLE_D = 3.2
M2_INSERT_DEPTH = 4.0
M2_ENGAGEMENT = 3.8
M2_WALL = 1.0
M3_CLEARANCE_D = 3.8
M3_HEAD_D = 6.2
M3_INSERT_HOLE_D = 4.2
M3_INSERT_DEPTH = 6.0
LID_SCREW_LENGTH = 20.0          # Ring -> Deckel, Kopf tief im Ring versenkt
BASE_SCREW_LENGTH = 6.0          # Traeger -> Ring

# Schraubenlagen (lokal x, y)
LID_SCREWS = ((24.0, 0.0), (-42.0, 33.0), (-42.0, -33.0))
BASE_SCREWS = ((24.0, 18.0), (24.0, -18.0), (-43.5, 13.0), (-43.5, -13.0))   # neben Schiene und USB-C

# --- Farben im STEP ---------------------------------------------------------------
COLOR_FRAME = (0.25, 0.25, 0.27)
COLOR_ELECTRONICS = (0.85, 0.10, 0.10)
PART_COLORS = {
    "fl_adapter": (0.55, 0.35, 0.80),     # violett
    "fl_traeger": (0.15, 0.45, 0.90),     # blau
    "fl_ring": (1.00, 0.80, 0.10),        # gelb
    "fl_deckel": (0.20, 0.75, 0.35),      # gruen
    "fl_klemme_links": (0.10, 0.80, 0.85),  # tuerkis
    "fl_klemme_rechts": (0.10, 0.80, 0.85),
}
