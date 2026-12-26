# Wiesen mit Gras und Blumen 🤖

Die Engine setzt dichtes Gras mit Blumen auf grünen Boden. Die Grasbüschel der Welt bleiben. Alles ist aus, bis man es
einschaltet. Von der KI in skriptgesteuerten Spielläufen geprüft, **von keinem Menschen getestet**.

## Einstellungen (`[PATCHES]`, Menü *Mod-Optionen → Wiesen und Pflanzen*, beide Starter)

| Schlüssel | Vorgabe | Bedeutung |
|---|---|---|
| `grassDensity` | 0 | Gras und Brennnesseln in Prozent, 0 aus, bis 200 |
| `flowerDensity` | 0 | Blumen und Johanniskraut in Prozent, 0 aus, bis 200 |
| `grassDistance` | 40 | Sichtweite in Metern, 20 bis 100 |
| `grassThinning` | 100 | Ausdünnung in der Ferne, 0 bis 300: wie schnell die Pflanzen mit dem Abstand weniger werden. 100 wie abgestimmt, 0 gar nicht; über 100 stehen die übrigen Halme breiter und etwas höher |

## Wo etwas wächst

- Auf Dreiecken des Weltmeshs mit Materialgruppe `EARTH` (oder ohne Gruppe mit Gras/Waldboden im Texturnamen), nicht
  zu steil. Sand, Äcker, Seeböden, Brandflächen, Ödland, Vulkan und Wüste sind ausgenommen.
- Dort entscheidet die Farbe der Textur an der Stelle: Oliv und Grün wachsen, Braun, Grau und Sand nicht. Bei Wegen
  (`PATH`, `WEG` im Namen) strenger, damit der Fahrweg frei bleibt und nur die Ränder bewachsen sind. Schnee ist weiß
  und bleibt kahl, der braune Boden dunkler Wälder fast ganz.
- Nicht unter Fels, Dächern oder in Höhlen, nicht im Wasser, nicht, wo ein Objekt mit Kollision steht.
- Plattgetreten: im Umkreis von 3 m um Lagerfeuerstellen (brennend oder nicht), 2 m um Kochstellen und 1,2 m um
  Bänke des Levels wachsen keine Blumen, Brennnesseln, Löwenzahn und Johanniskraut, das Gras steht dort dünner und
  kürzer; der Rand ist unregelmäßig. Per Skript nachträglich eingesetzte Objekte zählen nicht.
- Objekte als Boden (Stege, Bretter ohne Kollision) und Häuser, die Objekte sind, werden nur über die Kollision
  erkannt.

## Brennnesseln, Löwenzahn, Johanniskraut

Brennnesseln sind keine Blumen und folgen dem Gras-Regler,
Löwenzahn und Johanniskraut dem Blumen-Regler.

- **Brennnesseln** (50-85 cm): ein Stängel mit fünf kreuzweise gegenständigen Paaren großer, herzförmiger, tief
  gezähnter Blätter bis fast zum Boden, blasse Blütenrispen in den Blattachseln. Dichte Bestände an Fels und Wänden des
  Weltmeshs und am Wasser (nur auf grünem Boden), auf dem dunklen Waldboden nahe am Grün, seltener an Weg- und
  Wiesenrändern. Ställe zählen nur, soweit ihre Wände Teil des Weltmeshs sind.
- **Löwenzahn** (häufig): große, leicht aufgestellte Rosette gezackter Blätter in dort kürzerem Gras, kahle Stiele mit je einem dichten Kopf, einige schon Pusteblumen.
  In Wiesen und an Wegrändern, mehr wo das Gras kurz ist.
- **Johanniskraut** (55-75 cm, selten, nur in kleinen Flecken): aufrechter Stängel mit vielen kleinen gegenständigen Blättern, oben verzweigt, eine
  flache Dolde aus kleinen fünfzähligen Sternen mit weit herausragenden Staubfäden. An trockenen Weg- und
  Wiesenrändern.
- Kein Schaden und kein eigenes Geräusch. Ein Rascheln beim Durchlaufen wäre möglich: Die Pflanzen liegen auch auf der
  CPU vor, abzufragen wie beim Schritt-Geräusch des Wetters (`weatherSteps`); offen ist, welcher Klang passt.

## Ferne Blüten als Farbtupfer

**Noch nicht im Spiel gesehen.** Ab einer Entfernung wird aus jedem Blütenkopf (Blumen, Löwenzahn, Johanniskraut) ein
kleiner, der Kamera zugewandter Fleck in seiner Farbe, mindestens 1,6 Pixel breit; dafür vergrößerte Flecken nehmen
mehr Bodenfarbe an. Jede Pflanze wechselt bei einer eigenen Entfernung mit weicher Überblendung: bei
`grassThinning` 100 zwischen 30 und 40 m, bei 200 zwischen 16 und 22 m, bei 0 gar nicht. Blüten werden zudem weniger
stark ausgedünnt als Gras, so bleibt die Farbe weiter sichtbar.

## Aussehen

- Büschel aus bis zu elf Halmen, in dichten und lichten Flecken, in der Farbe des Bodens, zur Spitze heller.
- Gänseblümchen, Mohn, Kornblumen, Butterblumen, Glockenblumen, Rot- und Weißklee, Schafgarbe und Wiesenschaumkraut
  in gemischten Flecken; bei Regen und nachts halb geschlossen.
  Form und Farbe sind berechnet, keine fremden Dateien.
- Wind wie bei den übrigen Pflanzen, Ausweichen vor Figuren (`grassBend`), nass und unter Graupel wie alles andere,
  Graupel drückt das Gras nieder. Nachthelligkeit wirkt wie überall.
- Das Gras **empfängt** Schatten, **wirft** aber keine.
- Zur Ferne werden es weniger und breitere Halme (`grassThinning`), am Ende der Sichtweite schrumpfen sie weg.

## Technik

- `graphics/meadowmap.*`: beim Laden die Bodendreiecke je 8-m-Kachel und ein Höhenraster der festen Flächen
  (Velaya: 34 000 Dreiecke, 7 MB, 33 ms in einem eigenen Ladefaden).
- `graphics/grass.*`: Kacheln um die Kamera werden einmal auf der CPU bepflanzt (nach Zeitbudget je Bild) und in einem
  Puffer gehalten; `shader/materials/grass.vert` erzeugt die Halme und Blüten und zeichnet in den G-Buffer.
- Jede Pflanze hat einen festen Rang; eine ferne Kachel pflanzt und speichert nur die Ränge, die dort gezeichnet
  werden (Klassen ab 0, 30 und 60 m). Wer näher kommt, bekommt die Kachel neu und vollständiger, die vorhandenen
  Pflanzen stehen an derselben Stelle.

## Nichts soll sichtbar aufploppen

- Kacheln werden 12 m über die Sichtweite hinaus gepflanzt und bekommen ihre vollere Fassung 12 m früher; was in
  Gehrichtung zuerst fehlen würde, kommt zuerst. Was trotzdem zu spät kommt, wächst über 1,2 s heran.
- Jede Pflanze wächst zur Sichtweite hin (60 bis 100 % davon) und beim Ausdünnen über eine eigene, lange Strecke.
- Die Zusatzhalme, -blüten und -stängel der nahen Pflanzen haben jeweils eine eigene Umschaltentfernung in einem
  breiten Band, damit keine Kante dichterer Wiese vor der Figur herläuft.
- Ausweichen (`grassBend`): 55 cm um die Füße, voll nur bis etwa 22 cm, die Spitze gibt höchstens 45 cm nach, im
  Laufen ein Viertel mehr. Vorher 120 cm, dadurch wichen Blumen am Wegrand aus. Gilt auch für die Pflanzen der Welt.
- **Diese Änderungen sind noch nicht im Spiel gesehen.** Die Kostentabelle unten ist von vorher; die weiter
  reichenden Detailstufen kosten mehr Eckpunkte.

## Kosten (RTX 5070 Ti, 3440x1384, 60 fps begrenzt, bei den Höfen)

Alle Pflanzen, 200 % / 200 % / 100 m:

| `grassThinning` | GPU-Abschnitt `Grass` | Puffer je Bild in Arbeit | Füllen nach einem Sprung (CPU, verteilt) | CPU je Bild im Stand |
|---|---|---|---|---|
| vor der Ausdünnung | 0,31-0,33 ms | 36 MB | etwa 340 ms | 0,06 ms |
| 100 | 0,31-0,36 ms | 19 MB | etwa 240 ms | 0,06 ms |
| 200 | 0,19-0,26 ms | 10,5 MB | etwa 180 ms | 0,06 ms |
| 300 | 0,18-0,22 ms | 8,5 MB | etwa 150 ms | 0,06 ms |

100 % / 40 m ohne Kräuter lag bei 0,03-0,05 ms. Die Abschnittswerte kommen von Zeitmarken innerhalb eines
Zeichendurchgangs und sind eher eine Größenordnung. Die Zeit zum Füllen ist die Summe der CPU-Zeit über die ersten
300 Bilder; je Bild sind es höchstens 1,5 ms, bei kahlem Boden 12 ms.

Farbtupfer (nur **geschätzt**, mit den Zahlen des Codes und angenommenen Pflanzen je Kachel, 200 % / 200 % / 100 m):
etwa ein Fünftel weniger Eckpunkte als mit ganzen Blüten (Ausdünnung 100: 5,0 auf 4,0 Millionen, 200: 2,4 auf 1,9
Millionen), dafür etwa 4-6 MB mehr Puffer, weil Blüten in der Ferne nun weniger ausgedünnt werden.

## Geprüft und nicht geprüft

- Offline an Velaya: Draufsicht der Bewuchsregel auf echtem Mesh und Texturen.
- Im Spiel (KI, Bilder in `~/Games/opengothic/grass-shots/`): Wiese und Wegränder bei den Höfen, Brennnesseln am Bach,
  Löwenzahn neben Johanniskraut, Ausdünnung 100/200/300 vom selben Ort; mit den früheren Formen auch Nacht, Regen,
  Sturm und Ausweichen vor der Figur.
- Belastung: 8 Läufe mit je zwei Neuladungen, Umstellen von Dichte, Sichtweite und Ausdünnung, kurzen Schritten und
  Sprüngen; keine neuen Xid-Meldungen, keine Abstürze.
- **Nicht geprüft:** von Menschen für die neuen Pflanzen und die Ausdünnung; bewegte Bildfolgen (Flimmern,
  Aufploppen beim Laufen); Graupel; TAA, FSR, DLSS; andere Welten und Mods; Innenräume und Höhleneingänge.
