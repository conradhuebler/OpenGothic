# Zu Streifen gezogene Texturen 🤖

An manchen Felswänden steht statt der Textur ein Muster aus senkrechten oder schrägen Streifen, auch im
Originalspiel. Ursache sind Dreiecke des Levels, deren Texturkoordinaten auf einer Linie liegen: die Textur ändert
sich in einer Richtung nicht. `[PATCHES] fixSmearedTextures` (an; Menü *Mod-Optionen → Landschaft → Fenster und Fels*,
Starter) legt diesen Flächen beim Laden dieselbe Textur neu auf, entlang der Weltachse, die ihrer Normalen am nächsten
ist. Die Größe richtet sich nach der feineren Richtung der Fläche und nach den übrigen Flächen desselben Materials.
Geometrie und Kollision bleiben unverändert. Code: `common/graphics/uvfix.cpp`.

**Stand: baut; von der KI nur in nachgerechneten Bildern ohne Spiel angesehen, im Spiel noch nicht, von keinem Menschen getestet.**

## Welche Flächen

- mindestens 0,25 m², deckend, kein Wasser, keine bewegte Textur;
- Naturfels und -boden (Erkennung wie in [mountain-rim.md](mountain-rim.md)): Textur mehr als achtmal so stark in eine
  Richtung gezogen wie in die andere;
- alles andere nur, wenn der Faktor über 64 liegt, die Abbildung also praktisch zusammengefallen ist. Mäßig gestreckte
  Balken, Banner und Segel bleiben, wie sie sind.

| Welt | neu belegte Dreiecke | Fläche |
|---|---|---|
| Velaya | 831 von 480 000 | 18 000 m² |
| Khorinis (`NEWWORLD`) | 801 von 436 000 | 18 000 m² |

Gezählt mit `UvStatTool` (`tools/uvstat`), ohne Spiel.

## Grenzen

- Am Rand einer neu belegten Fläche passt das Muster nicht mehr an die Nachbarfläche an.
- Nur das Levelnetz; Objekte (Felsen als Vobs) sind nicht erfasst.
- Ein Mod, dessen Fels anders heißt, bekommt nur die praktisch zusammengefallenen Flächen repariert.

## Ergänzte Hänge

Die Hänge von `rimSlopes` führten die Textur immer entlang ihrer zweiten Koordinate nach unten und waren dadurch an
manchen Kanten selbst gestreift. Sie führen sie jetzt im rechten Winkel zur Kante fort.
