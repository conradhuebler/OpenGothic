# Wiesen mit Gras und Blumen 🤖

Die Engine setzt dichtes Gras mit Blumen auf grünen Boden. Die Grasbüschel der Welt bleiben. Alles ist aus, bis man es
einschaltet. Von der KI in skriptgesteuerten Spielläufen geprüft, **von keinem Menschen getestet**.

## Einstellungen (`[PATCHES]`, Menü *Mod-Optionen → Wiesen und Pflanzen*, beide Starter)

| Schlüssel | Vorgabe | Bedeutung |
|---|---|---|
| `grassDensity` | 0 | Gras und Brennnesseln in Prozent, 0 aus, bis 200 |
| `flowerDensity` | 0 | Blumen und Johanniskraut in Prozent, 0 aus, bis 200 |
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

## Brennnesseln, Löwenzahn, Johanniskraut

**Die heutige Form ist noch nicht im Spiel gesehen.** Brennnesseln sind keine Blumen und folgen dem Gras-Regler,
Löwenzahn und Johanniskraut dem Blumen-Regler.

- **Brennnesseln** (50-85 cm): ein Stängel mit fünf kreuzweise gegenständigen Paaren großer, herzförmiger, tief
  gezähnter Blätter bis fast zum Boden, blasse Blütenrispen in den Blattachseln. Dichte Bestände an Fels und Wänden des
  Weltmeshs und am Wasser (nur auf grünem Boden), auf dem dunklen Waldboden nahe am Grün, seltener an Weg- und
  Wiesenrändern. Ställe zählen nur, soweit ihre Wände Teil des Weltmeshs sind.
- **Löwenzahn:** flache Rosette gezackter Blätter, kahle Stiele mit je einem dichten Kopf, einige schon Pusteblumen.
  In Wiesen und an Wegrändern, mehr wo das Gras kurz ist.
- **Johanniskraut** (55-75 cm): aufrechter Stängel mit vielen kleinen gegenständigen Blättern, oben verzweigt, eine
  flache Dolde aus kleinen fünfzähligen Sternen mit weit herausragenden Staubfäden. An trockenen Weg- und
  Wiesenrändern.
- Kein Schaden und kein eigenes Geräusch. Ein Rascheln beim Durchlaufen wäre möglich: Die Pflanzen liegen auch auf der
  CPU vor, abzufragen wie beim Schritt-Geräusch des Wetters (`weatherSteps`); offen ist, welcher Klang passt.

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

## Kosten (RTX 5070 Ti, 3440x1384, 60 fps begrenzt, eine Ansicht am Weg beim ersten Hof)

| Einstellung | GPU-Abschnitt `Grass` | CPU je Bild | Halmbüschel und Blumen im Bild |
|---|---|---|---|
| aus | entfällt | unter 0,001 ms | 0 |
| 100 %, 40 m | 0,03-0,05 ms | 0,012 ms | 7 800 |
| 100 %, 100 m | 0,04-0,05 ms | 0,05 ms | 8 500-12 900 |
| 200 %, 100 m | 0,07-0,09 ms | 0,05 ms | 16 700 |

Die gesamte GPU-Zeit je Bild (3,6-4,5 ms) änderte sich nicht messbar, weil sie stärker schwankt als das Gras kostet.
Der Abschnittswert kommt von Zeitmarken innerhalb eines Zeichendurchgangs und ist eher eine Größenordnung. Nach dem
Laden oder Umstellen dauert ein Bild einmalig 12-26 ms länger.

## Geprüft und nicht geprüft

- Offline an Velaya: Draufsicht der Bewuchsregel auf echtem Mesh und Texturen.
- Im Spiel (KI, Bilder in `~/Games/opengothic/grass-shots/`): Wiese und Wegränder bei den Höfen, Nacht, Regen,
  Sturm, Ausweichen vor der Figur (Differenz zweier Bilder mit und ohne `grassBend`).
- Belastung: 8 Läufe mit je zwei Neuladungen im Spiel, Umstellen von Dichte (0, 100, 200) und Sichtweite (20 bis
  100 m) und Ortssprüngen; keine neuen Xid-Meldungen, keine Abstürze.
- **Nicht geprüft:** von Menschen; bewegte Bildfolgen (Flimmern, Aufploppen beim Laufen); die Bewegung im Sturm;
  Graupel; TAA, FSR, DLSS; andere Welten und Mods; Innenräume und Höhleneingänge.

Gras am 26.12. vom Nutzer im Spiel gesehen: „dafür sieht das Gras gut aus“.
