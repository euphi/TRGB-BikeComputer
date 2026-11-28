# Gehäuse (Build123d)

Gehäuse als Code statt FreeCAD-GUI: Ergebnis ist ein STEP mit benannten Teilen (kein STL),
geprüft wird es in FreeCAD.

| Gehäuse | Modell | Stand, Vorgaben, offene Maße |
|---|---|---|
| Canyon CP0007 (Gravel, rundes T-RGB) | `dimensions.py` (Eingaben), `model.py` (Teile, Selbsttest, STEP), `render.py` (PNG) | [`COCKPIT_ANALYSIS.md`](COCKPIT_ANALYSIS.md), ältere Entwürfe in `archiv/` |
| Diamant Nhoma (FL, ovales T-RGB + ESP32-Gateway) | `fl/dimensions_fl.py`, `fl/model_fl.py`, `fl/render_fl.py` | [`fl/FL_GEHAEUSE.md`](fl/FL_GEHAEUSE.md) |

```
python3 -m venv cad/.venv && cad/.venv/bin/pip install -r cad/requirements.txt
cd cad && .venv/bin/python model.py   # Bericht, Selbsttest, export/TRGB_Gehaeuse.step (Pfad relativ)
cad/.venv/bin/python cad/render.py     # export/ansicht_*.png
```

## Arbeitsweise

- **Rückmeldung kommt als geänderte Geometrie**, nicht als Beschreibung: in
  `FreeCAD_SimpleModel.FCStd` oder im exportierten STEP. Headless lesen
  (`/usr/bin/FreeCADCmd skript.py`) und gegen `git show HEAD:...` vergleichen. Das Modell liegt in
  FreeCAD auf dem Rücken (180° um Y gegenüber den Rad-Koordinaten).
- Positionen aus dem Modell des Nutzers stammen vom echten Rad und gehen vor; eigene Schätzungen
  (Bezugskörper `ref_*`, Freihaltungen) sind als **[GESCHÄTZT]** markiert. Konflikte melden,
  Teile des Nutzers nicht verschieben.
- Maße des Displaymoduls aus dem Modell des Nutzers, nicht aus `references/` (Deckglas
  Ø 74,8 mm, das Hersteller-STEP ist falsch).
- **Vor dem Bericht rendern und die Bilder ansehen**, jedes Druckteil auch einzeln -- Stichproben
  per Punkt haben echte Fehler übersehen. Druckbarkeit prüfen (flache Unterseiten, keine fehlenden
  gespiegelten Features): Teile werden direkt nach einer Runde gedruckt.
- Ein gedrucktes Teil (z. B. der Träger) behält Volumen und Umriss, solange der Nutzer keine
  Änderung daran verlangt.
- Farben im STEP sind fest (`PART_COLORS`), über alle Versionen gleich.
- Das alte FL-Modell `../doc/FreeCAD/TRGB-Handlebar-FL.FCStd` rechnet in FreeCAD 1.1 nicht mehr
  neu, seine gespeicherten Formen und Skizzen sind mit FreeCADCmd lesbar (Quelle des ovalen
  Modulumrisses).
