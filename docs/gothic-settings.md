# Die Einstellungen des Spiels im Mod-Starter und in den Menüs

Status: 🤖 von der KI geschrieben, ⚙️ Starter durch Tests abgedeckt. Von Menschen nicht geprüft.

## Reiter „Gothic“ im Starter

- Beide Starter (Qt und `scripts/modstarter.py`) zeigen die Einstellungen der `Gothic.ini`, die OpenGothic liest, in den
  Gruppen *Spiel*, *Grafik*, *Video* und *Audio*.
- Angezeigt wird, was für die gewählte Mod gilt: die `Gothic.ini` ihres Arbeitsordners, sonst die `system/Gothic.ini`
  des Spiels, sonst der Vorgabewert der Engine. Bei Maus, Gothic-1-Steuerung, Schnellspeicher-Tasten, Auflösung und
  Soundprovider schreibt die Engine ihren Vorgabewert selbst in den Arbeitsordner, die Datei des Spiels zählt nicht.
- Geschrieben wird nur, was **festgelegt** ist (Haken; einen Wert zu ändern setzt ihn). Festgelegtes gilt für alle Mods
  und wird vor jedem Start geschrieben, auch wenn es im Spiel geändert wurde. Alles andere schreibt der Starter nicht.
- Wer den Haken entfernt, behält in der `Gothic.ini` den zuletzt geschriebenen Wert.
- Die festgelegten Werte stehen in `modstarter.json` unter `gothic`.

## Weggelassen und in den Menüs ausgeblendet

Die Zeilen verschwinden auch aus den Menüs im Spiel (erkannt an der Einstellung, die sie setzen, also auch in eigenen
Menüskripten von Mods). Die übrigen Zeilen rücken nach.

| Menüeintrag | Schlüssel | Grund |
|---|---|---|
| Sichtweite, Sichtweite Obj | `sightValue`, `zVobFarClipZScale` | ersetzt durch `drawDistance` (Seite *Bild und Leistung*) |
| Performance/Qualität | `perfQualityIndex` | wird nicht gelesen |
| Textur Details, Modell Details | `texDetailIndex`, `modelDetail` | wird nicht gelesen |
| Himmeleffekte | `skyEffects` | wird nicht gelesen |
| Blut (Gothic 1) | `bloodDetail` | wird nicht gelesen |
| Interakt. Fokus | `highlightInteractFocus` | wird nicht gelesen |
| Grafikkarte | `zVidDevice` | wird nicht gelesen |
| Lautsprecher, Sample-Rate | `soundSpeakerIndex`, `soundSampleRateIndex` | wird nicht gelesen |
| Hall-Effekt, Sprache-Hall | `soundUseReverb`, `useSpeechReverbLevel` | wird nicht gelesen |
| Wasserwellen, Wasserfading, DetailPfx | `zWaterAniEnabled`, `zFarClipAlphaFade`, `zAmbientPFXEnabled` | wird nicht gelesen |

- **Sichtweite:** Die Engine rechnet außerhalb von Android für alle mit dem früheren Höchstwert (300 % für Welt und
  Objekte), unabhängig davon, was in der `Gothic.ini` steht. `drawDistance` wirkt darauf. Bei eingeschaltetem Nachladen
  (`worldStreaming`) wird damit auch der Umkreis größer, außer `streamRadius` legt ihn fest.
- **Android** behält seine eigenen Regler für die Sichtweite.
- **Auflösung** (Menü *Video*) war auf dem Desktop leer und setzte beim Anklicken 100 %. Sie bietet jetzt 100, 75 und
  50 % an.
- Nicht im Starter, aber weiter im Spiel: **Wolkenschatten** (`zCloudShadowScale`, hier die Umgebungsverdeckung; setzt
  die Qualitätsstufe) und die **Tastenbelegung**.
- Kampf-Fokus: `aufhellen` hat keine Wirkung, der Starter bietet nur `kein` und `Quadrat` an.

## Geprüft und nicht geprüft

- ⚙️ Starter-Tests: beide Starter hinterlassen dieselben Dateien, auch mit festgelegten Werten; ein Wert wird erst nach
  dem Festlegen geschrieben.
- Die Seite wurde als Bild ohne Desktop angesehen (nur der obere Teil).
- Die Engine wurde gebaut. Die Menüs im Spiel wurden **nicht** angesehen, weder Gothic I noch II noch eine Mod.
- Android wurde nicht gebaut.
