# Wiesen mit Gras und Blumen 🤖

Die Engine setzt dichtes Gras mit Blumen auf grünen Boden. Die Grasbüschel der Welt bleiben. Alles ist aus, bis man es
einschaltet. **Noch nie im Spiel gelaufen:** gebaut und offline geprüft, siehe unten.

## Einstellungen (`[PATCHES]`, Menü *Mod-Optionen → Wiesen und Pflanzen*, beide Starter)

| Schlüssel | Vorgabe | Bedeutung |
|---|---|---|
| `grassDensity` | 0 | Gras in Prozent, 0 aus, bis 200 |
| `flowerDensity` | 0 | Blumen in Prozent, 0 aus, bis 200 |
| `grassDistance` | 40 | Sichtweite in Metern, 20 bis 100 |

## Wo etwas wächst

- Auf Dreiecken des Weltmeshs mit Materialgruppe `EARTH` (oder ohne Gruppe mit Gras/Waldboden im Texturnamen), nicht
  zu steil. Sand, Äcker, Seeböden, Brandflächen, Ödland, Vulkan und Wüste sind ausgenommen.
- Dort entscheidet die Farbe der Textur an der Stelle: Oliv und Grün wachsen, Braun, Grau und Sand nicht. Bei Wegen
  (`PATH`, `WEG` im Namen) strenger, damit der Fahrweg frei bleibt und nur die Ränder bewachsen sind. Schnee ist weiß
  und bleibt kahl, der braune Boden dunkler Wälder fast ganz.
- Nicht unter Fels, Dächern oder in Höhlen, nicht im Wasser, nicht, wo ein Objekt mit Kollision steht.
- Objekte als Boden (Stege, Bretter ohne Kollision) und Häuser, die Objekte sind, werden nur über die Kollision
  erkannt.

## Aussehen

- Büschel aus bis zu elf Halmen, in dichten und lichten Flecken, in der Farbe des Bodens, zur Spitze heller.
- Gänseblümchen, Mohn, Kornblumen, Butterblumen, Glockenblumen in Gruppen; bei Regen und nachts halb geschlossen.
  Form und Farbe sind berechnet, keine fremden Dateien.
- Wind wie bei den übrigen Pflanzen, Ausweichen vor Figuren (`grassBend`), nass und unter Graupel wie alles andere,
  Graupel drückt das Gras nieder. Nachthelligkeit wirkt wie überall.
- Das Gras **empfängt** Schatten, **wirft** aber keine.
- Zur Ferne werden es weniger und breitere Halme, am Ende der Sichtweite schrumpfen sie weg.

## Technik

- `graphics/meadowmap.*`: beim Laden die Bodendreiecke je 8-m-Kachel und ein Höhenraster der festen Flächen
  (Velaya: 34 000 Dreiecke, 7 MB, 33 ms in einem eigenen Ladefaden).
- `graphics/grass.*`: Kacheln um die Kamera werden einmal auf der CPU bepflanzt (nach Zeitbudget je Bild) und in einem
  Puffer gehalten; `shader/materials/grass.vert` erzeugt die Halme und Blüten und zeichnet in den G-Buffer.
- Puffer je Bild in Arbeit, bei 100 %: etwa 3 MB bei 40 m, 14 MB bei 100 m; bei 200 % und 100 m etwa 28 MB.

## Geprüft und nicht geprüft

- Offline an Velaya: Draufsicht der Bewuchsregel auf echtem Mesh und Texturen; Aussehen mit einem Nachbau des
  Vertex-Shaders in Python (nicht der Shader selbst). Shader übersetzt und mit `spirv-val` geprüft, Starter-Tests
  bestanden.
- **Nicht geprüft:** im Spiel überhaupt; GPU- und CPU-Kosten; TAA/FSR/DLSS; Stabilität; andere Welten; von Menschen.
