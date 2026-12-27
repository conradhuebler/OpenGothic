# Große Welt ohne Ladebalken: Entwurf und erster Baustein 🤖

Status: 🤖 KI-geschrieben. Gebaut und mit Werkzeugen ohne Fenster gemessen und getestet. **Nichts davon ist im Spiel
gesehen**, von keinem Menschen getestet. Anlass ist die Mod Freiberg (6 x 4 km, später etwa 11 x 6 km, drei Zeiten,
Bergwerke in derselben Welt, Ladebalken nur beim Zeitsprung).

## Ergebnis

Die Welt muss nicht in Stücken nachgeladen werden. Das ganze Gelände einer Zeit passt in den Speicher und ist in
ein bis zwei Sekunden vorbereitet; auch die dreifache Größe. Eng wird es an anderen Stellen: beim Wegnetz, bei
vielen Objekten und Figuren, bei den Karten, die die Engine je Welt anlegt, und bei allem, was eine Welt zur
Laufzeit ändern soll. Dort setzt der Entwurf an.

## Gemessen

Werkzeug `WorldStatTool` (`tools/worldstat/main.cpp`), ein Kern eines Ryzen 9 9950X3D, ohne Grafikkarte. Im Spiel
laufen diese Schritte nebeneinander. „Freiberg x3“ ist dieselbe Welt dreimal nebeneinander, als Ersatz für den
Ausschnitt mit Striegistal.

| | Khorinis | Freiberg 1643 | Freiberg x3 |
|---|---|---|---|
| Dreiecke des Weltnetzes | 0,44 Mio. | 1,15 Mio. | 3,34 Mio. |
| Welt lesen | 95 ms | 154 ms | (wie 1643) |
| Gezeichnetes Netz packen (Meshlets) | 130 ms | 503 ms | 1443 ms |
| davon für die Grafikkarte | 35 MiB | 174 MiB | 507 MiB |
| Kollision bauen | 136 ms | 687 ms | 1961 ms |
| Kollision im Speicher | 47 MiB | 59 MiB | 170 MiB |
| Karte der Wiesen | 30 ms | 239 ms, 100 MiB | 476 ms, 300 MiB |
| Karte der Dächer | 98 ms | 131 ms | 124 ms |
| ein Strahl auf den Boden | 2,1 µs | 1,6 µs | 2,1 µs |

- Ein Meshlet ist ein Päckchen von höchstens 64 Dreiecken, das die Grafikkarte einzeln verwirft, wenn es nicht zu
  sehen ist. Das Gelände ist dadurch schon fein unterteilt; die Engine zeichnet nicht „die ganze Welt“.
- In Kacheln von 500 m geschnitten kostet die größte Kachel 63 ms (Netz) und 87 ms (Kollision). Nachladen im
  Hintergrund wäre also möglich, ist bei diesen Größen aber nicht nötig.
- Nicht gemessen, weil dafür das Spiel laufen muss: Bildrate, Laden der 24 000 Objekte, Raytracing-Strukturen der
  Grafikkarte, Speichern und Laden.

## Grenzen im Code

- **Koordinaten:** `float`. Bei 7 km vom Nullpunkt ist der kleinste Schritt 0,06 cm; das reicht. Der Nullpunkt
  gehört in die Mitte des Ausschnitts.
- **Kollision:** ein Bullet-Baum über alle Dreiecke. Die Fassung im Fork erlaubt 16 Teile mit je 134 Mio. Dreiecken
  in der sparsamen Form, sonst wechselt sie von selbst zur größeren (`PhysicVbo::useQuantization`).
- **Strahlen nach unten und oben** reichen 200 m (`DynamicWorld::worldHeight`). Ein Schacht, der tiefer als 200 m
  unter einer Wasserfläche oder über dem Boden liegt, braucht eine Änderung dort.
- **Karten je Welt** (Dächer, Wiesen) haben höchstens 4000 Zellen je Seite. Bis 4 km Kantenlänge ist eine Zelle 1 m
  groß, bei 9,2 km (Freiberg mit Rand) 2,3 m, bei 14 km 3,6 m. Regen unter Dächern und Wiesenränder werden gröber.
- **Himmelslicht in Stollen** (`skyLight`) rechnet mit Abständen bis 2 km vom Ursprung seiner Stufen
  (`skyvis.cpp`); bei 11 km ungeprüft.
- **Figuren:** jede Figur der Welt wird in jedem Bild gerechnet, ab 30 m und 60 m Abstand vereinfacht
  (`WorldObjects::tick`). Khorinis hat rund 500 Figuren bei 1,5 ms CPU-Zeit je Bild.
- **Objekte:** jedes ist ein eigenes Objekt mit eigenem Kollisionskörper. 24 000 Bäume sind so viel wie Khorinis
  an Objekten hat. Ein Wald mit 200 000 Bäumen braucht eine andere Form (siehe Reihenfolge, Schritt 5).
- **Wegnetz:** war die erste harte Grenze, siehe unten.
- **Zeitwechsel:** die Engine hält die vorbereiteten Daten genau einer Welt (`Resources::loadWorld`). Jeder Sprung
  bereitet die Zielwelt neu vor: die Zeiten der Tabelle plus Objekte und Figuren.

## Entwurf

1. **Gelände einer Zeit ganz im Speicher.** Kein Nachladen, keine Kacheln. Bergwerke liegen in derselben Welt
   unter dem Gelände.
2. **Zeitwechsel als Weltwechsel mit Ladebalken**, eine Welt je Zeit auf gemeinsamer Basis (so baut es die
   Geodaten-Pipeline schon). Ein Wechsel zur Laufzeit ohne Laden lohnt nicht: er ist erlaubt langsam, und drei Zeiten
   gleichzeitig im Speicher kosten das Dreifache.
3. **Alles, was sich im Spiel ändert, ist Objekt, nicht Weltnetz:** Gebäude des Städtebaus, Brücken, Gerüste. Die
   Engine kann Objekte mit Kollision zur Laufzeit setzen und nehmen; am Weltnetz kann sie nichts ändern.
4. **Der Rand gehört nicht ins Weltnetz**, sondern in die Fernkulisse (`[OPENGOTHIC_BACKDROP]`,
   [distant-lands.md](distant-lands.md)): ohne Kollision, und die Karten der Welt bleiben fein.
5. **Strömung als Feld auf der CPU**, abgeleitet aus der laufenden Textur des Wassers. Kein neues Dateiformat.

## Reihenfolge

| Schritt | Was | Stand |
|---|---|---|
| 1 | Wegnetz: Suche nach Ort, Punkte und Wege zur Laufzeit, gespeichert | in diesem Zweig, getestet ohne Spiel |
| 2 | Strömung trägt Schwimmer | in diesem Zweig, Richtung ohne Spiel geprüft, Schalter aus |
| 3 | Im Spiel messen: Laden, Bildrate, Speicher mit Freiberg 1643 | offen, braucht ein Fenster |
| 4 | Weltwechsel an dieselbe Stelle mit derselben Blickrichtung, Überblendung | offen, klein |
| 5 | Wald und Bewuchs als Streuung statt als Objekte, mit Stämmen als einfache Kollision und Fernform | offen, groß |
| 6 | Figuren fern vom Spieler seltener rechnen (heute jede in jedem Bild) | offen, erst wenn Schritt 3 es verlangt |
| 7 | Städtebau: Gebäudemodelle, Bauzustände, benutzbare Dinge (Betten, Ambosse) zur Laufzeit | offen |
| 8 | Treibende Gegenstände (Auftrieb) | offen, es schwimmt heute nichts |
| 9 | Karten je Welt feiner als 4000 Zellen, Strahlen tiefer als 200 m | offen, erst bei 11 x 6 km oder tiefen Schächten |

## Risiken

- **Im Spiel ist nichts davon gelaufen.** Schritt 3 kann die Reihenfolge ändern.
- **Raytracing-Strukturen** für 1,1 Mio. Dreiecke plus 24 000 Objekte sind ungemessen.
- **Speicher der Grafikkarte:** Freiberg legt für jede Dreiecksecke eigene Daten ab (3,4 Mio. Einträge für 1,15 Mio.
  Dreiecke, Khorinis 0,66 Mio. für 0,44 Mio.). Geteilte Ecken würden die 174 MiB etwa halbieren (geschätzt). Das
  ist eine Änderung im Schreiber der Pipeline, nicht in der Engine.
- **Viele Figuren:** eine Stadt mit über 1000 Figuren ist mit dem heutigen Takt nicht erprobt.
- **Entfernte Punkte des Wegnetzes** bleiben im Speicher, solange die Welt geladen ist.

## Baustein 1: Wegnetz

Code: `common/world/waymatrix.cpp`. Test: `WayNetTests` (`tests/waynet/main.cpp`).

- **Suche nach Ort.** Der nächste Wegpunkt und der nächste Punkt im Umkreis von 8 m wurden über alle Punkte der
  Welt gesucht. Jetzt liegen die Punkte in einem Raster. Das Ergebnis ist dasselbe wie vorher, auch bei gleich
  weit entfernten Punkten; der Test vergleicht beide Wege an 10 000 Stellen.
- **Aufbau.** Jede Kante suchte ihre zwei Punkte in der ganzen Liste. Jetzt über eine Tabelle.
- **Zur Laufzeit ändern.** Wegpunkte und Standpunkte hinzufügen und entfernen, Wege verbinden und trennen. Ein
  entfernter Punkt verliert Namen und Wege, bleibt aber im Speicher, weil Figuren ihn noch halten können.
- **Speichern.** Die Änderungen stehen im Spielstand (`worlds/<Welt>/wayNet`) und werden vor den Figuren gelesen,
  weil diese ihre Punkte beim Namen nennen. Eine unveränderte Welt schreibt nichts.

| Wegnetz | nächster Wegpunkt, vorher | jetzt | nächster Punkt, vorher | jetzt |
|---|---|---|---|---|
| Freiberg 1643, 6 613 Punkte | 3,9 µs | 0,22 µs | 4,4 µs | 0,06 µs |
| Zufallsnetz, 50 000 Punkte | 32 µs | 0,15 µs | 34 µs | 0,11 µs |

„Vorher“ ist im Test nachgebaut, nicht die alte Fassung selbst. Die Stellen liegen zu neun Zehnteln nahe an
Punkten, wie Figuren stehen. Der Aufbau des Netzes dauert 1,2 ms (Freiberg) und 6,2 ms (50 000 Punkte).

Skriptfunktionen dazu stehen in [mod-api.md](mod-api.md): `OG_WayAdd`, `OG_SpotAdd`, `OG_WayRemove`, `OG_WayLink`,
`OG_WayUnlink`, `OG_ObjectAddAt`.

Nicht enthalten: die Suche eines Punkts nach Namensteil (`AI_GotoWP` mit ungenauem Namen) geht weiter über alle
Punkte; der kürzeste Weg sucht wie bisher vom Ziel aus (Dijkstra, Quelle im Code).

## Baustein 2: Strömung

Code: `common/world/waterflow.cpp`, Schalter `[ENGINE] waterCurrent` (aus). Wirkt beim nächsten Laden einer Welt.
Der Schalter steht noch in keinem Menü und in keinem Starter.

- Wasser mit laufender Textur fließt, wohin sein Bild läuft. Die Geschwindigkeit je Dreieck ist dieselbe, mit der
  der Renderer die Wellen treiben lässt (`textureFlow` in `shader/water/flow.glsl`).
- Wer schwimmt oder taucht, wird in jedem Bild um Geschwindigkeit mal Zeit versetzt, soweit nichts im Weg ist.
- Wasserfälle (steile Flächen) und Geschwindigkeiten über 4 m/s zählen nicht.
- Geprüft ohne Spiel an Freiberg 1643: 6 896 fließende Dreiecke, im Mittel 80 cm/s; auf 77 % der Fläche läuft das
  Wasser sein eigenes Gefälle hinab, auf 4 % hinauf, 19 % sind eben. Die 4 % sind Stellen für die Pipeline.
- Im Grundspiel hat Khorinis 1 m² solches Wasser (8 Dreiecke), das Minental keines; dort ändert der Schalter
  praktisch nichts.
- Nicht enthalten: Gegenstände treiben nicht, wer watet, wird nicht versetzt, Figuren kennen die Strömung bei der
  Wegsuche nicht, kein Strudel und keine Stromschnelle.
