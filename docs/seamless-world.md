# Große Welt ohne Ladebalken: Entwurf und erster Baustein 🤖

Status: 🤖 KI-geschrieben. Gebaut und mit Werkzeugen ohne Fenster gemessen und getestet. **Nichts davon ist im Spiel
gesehen**, von keinem Menschen getestet. Anlass ist die Mod Freiberg (6 x 4 km, später etwa 11 x 6 km, drei Zeiten,
Bergwerke in derselben Welt, Ladebalken nur beim Zeitsprung).

## Ergebnis

Die Welt muss nicht in Stücken nachgeladen werden. Das ganze Gelände einer Zeit passt in den Speicher und ist in
ein bis zwei Sekunden vorbereitet; auch die dreifache Größe. Eng wird es an anderen Stellen: beim Wegnetz, bei
vielen Objekten und Figuren, bei den Karten, die die Engine je Welt anlegt, und bei allem, was eine Welt zur
Laufzeit ändern soll. Dort setzt der Entwurf an.

Nachtrag: Trotzdem gibt es jetzt ein Nachladen nach Entfernung, für das, was mit der Größe der Welt wächst: Bewuchs
und Dekoration, die Raytracing-Liste und das Rechnen ferner Figuren. Siehe [Baustein 3](#baustein-3-nachladen-nach-entfernung-world-streaming).
Das Gelände selbst bleibt ganz im Speicher.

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
| 5 | Wald und Bewuchs als Streuung statt als Objekte, mit Stämmen als einfache Kollision und Fernform | offen, groß; Baustein 3 nimmt den Druck heraus, ersetzt ihn aber nicht |
| 6 | Figuren fern vom Spieler seltener rechnen (heute jede in jedem Bild) | in diesem Zweig (Baustein 3), nur in nachgeladenen Welten, im Spiel gelaufen, Verhalten der Figuren von niemandem beobachtet |
| 6a | Bewuchs und Dekoration nur um den Betrachter (Baustein 3) | in diesem Zweig, Regeln getestet ohne Spiel, im Spiel von der KI belastet |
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

## Baustein 3: Nachladen nach Entfernung (world streaming)

Status: 🤖 KI-geschrieben. ⚙️ Die Regeln (welche Objekte wann da sind) sind automatisch getestet. Im Spiel von der
KI mit gesteuerter Kamera belastet (Abschnitt „Im Spiel gemessen“); **von keinem Menschen gespielt oder gesehen**.

Code: `common/world/streamgrid.cpp` (Regeln, ohne Engine), `common/world/worldstream.cpp` (Anbindung),
`common/graphics/rtscene.cpp`, `WorldObjects::tick`. Test: `WorldStreamTests` (`tests/worldstream/main.cpp`).
Messung: `WorldStatTool --objects`.

### Was nachgeladen wird und was nicht

| Teil der Welt | nachgeladen? | Begründung |
|---|---|---|
| Bewuchs und Dekoration (Bäume, Büsche, Farn, Gras, Zierrat ohne Kollision) | **ja**, in Kacheln von 128 m | wächst mit der Fläche; in Freiberg 31 175 von 31 877 Objekten |
| deren Kollision | **ja**, zusammen mit dem Objekt | ein Körper kostet 2,5 µs hinein, 0,3 µs hinaus, 0,7 kB |
| Raytracing: Liste der Objekte | **ja**, höchstens alle 2 s neu, nach einem Sprung sofort | ein Neuaufbau kostet 5 ms bei 17 000 Einträgen |
| Raytracing: Struktur des Geländes | bleibt, **wird nicht mehr neu gebaut** | wurde bisher bei jeder Änderung eines festen Objekts für das ganze Gelände neu gebaut |
| Figuren | bleiben alle; **fern vom Spieler seltener gerechnet** | 1,5 ms je Bild bei 500 Figuren, eine Stadt hat mehr |
| Gelände: gezeichnetes Netz, Kollision | nein | 174 MiB und 59 MiB, 507 und 170 bei dreifacher Größe; fertig in 1 bis 2 s. Ein Nachladen bräuchte eine Fernform des Geländes und das Freigeben von Puffern der Grafikkarte im laufenden Spiel |
| Netze und Texturen der Objekte | nein, einmal beim Laden | hängt von der Zahl der Arten ab, nicht von der Größe der Welt (Freiberg: 15 Arten, 4 ms) |
| Wegnetz | nein | 6 613 Punkte, Aufbau 1,2 ms, Suche 0,2 µs |
| Feste Objekte, auf denen jemand stehen kann (Fässer, Kisten, Stege, Felsen, Zäune, Baumstämme) | nein | eine ferne Figur fiele hindurch |
| Benannte Objekte, Objekte mit Kindern, Truhen, Türen, Lichter, Feuer, Auslöser | nein | Skripte, Spielstand oder andere Teile der Engine verweisen darauf |

- Nachgeladen wird nur ein schlichtes Objekt (`zCVob`) mit Netz, ohne Namen und ohne Kinder, das oben in der Welt
  oder unter ihrem Sammelobjekt (`zCVobLevelCompo`) hängt. Solche Objekte stehen in keinem Spielstand.
- Hat es Kollision, muss sein Netz dem Namen nach eine Pflanze sein (`WorldStream::isPlant`: TREE, BAUM, TANNE,
  BUSH, FARN, GRASS und weitere; nicht STAMM, STONE, FENCE und weitere).
- Kein Hintergrund-Thread. Was im Hintergrund vorbereitet werden könnte (Netze, Texturen), ist beim Laden schon
  da; das Einhängen eines Objekts in Szene und Physik darf nur der Hauptthread.

### Regeln

- **Radius:** die Sichtweite (ferne Schnittebene, `Gothic::settingsLandscapeDistance`) plus eine Kachel. Dahinter
  wird nichts gezeichnet, also fehlt dort nichts. Bei Sichtweite 1250 m (Freiberg, `drawDistance=500`) sind es 1378 m.
- **Hysterese:** eine Kachel kommt innerhalb des Radius und geht erst jenseits von Radius plus 10 % (mindestens
  192 m). Hin- und Herlaufen an einer Grenze ändert nichts.
- **Reihenfolge:** das Nächste zuerst hinein, das Fernste zuerst hinaus.
- **Budget:** alle 250 ms eine Portion von höchstens 1,5 ms; fehlen mehr als 1500 Objekte, in jedem Bild 3 ms.
  Die Zeit wird nach je vier Objekten geprüft, eine Portion kann also etwas länger werden (gemessen bis 3,5 ms).
- **Um Kamera und Spieler (150 m)** fehlt nie etwas: das wird ohne Budget sofort gemacht.
- **Sprung** (Teleport, Schnitt der Kamera über mehr als 256 m) und **erstes Bild einer Welt:** alles auf einmal.
  Ein langes Bild statt eines Waldes, der hereinwächst.
- **Obergrenze** `streamMaxObjects` (150 000): wird sie überschritten, schrumpft der Radius; dann fehlen ferne
  Bäume sichtbar.
- **Mods:** `OG_VobsBreak` und Schiffe, die ein Objekt der Welt übernehmen, behalten die Objekte ihres Bereichs von
  da an dauerhaft (`World::adoptVobs`), auch wenn sie noch nicht geladen waren.

### Lebensdauer auf der Grafikkarte

- Im laufenden Spiel wird **nichts auf der Grafikkarte erzeugt oder freigegeben, was zu einem Netz gehört**: Netze,
  Texturen und Raytracing-Struktur jeder Art entstehen beim Laden und bleiben bis zum Ende der Welt. Dafür wird beim
  Laden von jeder Art ein Objekt angelegt und wieder entfernt.
- Kommen und Gehen ändert nur Einträge in den Listen der Szene. Diese Wege benutzt die Engine schon für Gegenstände
  und eingefügte Objekte; ersetzte Puffer gehen dort durch `Resources::recycle`.
- Die Raytracing-Liste darf deshalb bis zu 2 s alt sein: was sie nennt, existiert noch. Eine getauschte Textur
  (`replaceTexture`) erzwingt weiterhin sofort eine neue Liste.

### Einschalten

`Gothic.ini`, Abschnitt `[ENGINE]`; wirkt beim nächsten Laden einer Welt (Radius, Grenze und Figuren sofort):

| Schalter | Vorgabe | Bedeutung |
|---|---|---|
| `worldStreaming` | 1 | 0 aus; 1 für Welten, die es verlangen oder groß sind; 2 für jede Welt (zum Testen) |
| `streamRadius` | 0 | Meter um die Kamera; 0: so weit die Sicht reicht |
| `streamMaxObjects` | 150000 | nachgeladene Objekte zugleich; 0: keine Grenze |
| `streamNpcDistance` | 150 | Meter vom Spieler, ab denen Figuren seltener gerechnet werden; 0: jede in jedem Bild |

- **Groß** heißt: längere Seite des Weltnetzes ab 5 km oder ab 100 000 nachladbare Objekte. Khorinis (1,7 km,
  6 208), Minental (1,9 km, 2 161), Jharkendar (1,6 km, 2 988) und Archolos (3,4 km, 21 462) liegen darunter und
  laufen wie bisher. Freiberg (9,2 km mit Rand) liegt darüber.
- Eine Mod verlangt oder verbietet es in ihrer ini: `[OPENGOTHIC_STREAM]`, Zeile `<WELT>=1` oder `<WELT>=0`
  (Name der ZEN-Datei ohne Endung).
- In einer Welt, die nicht nachgeladen wird, ändert sich nichts: gleiche Objekte, Raytracing-Struktur wie bisher,
  jede Figur in jedem Bild.

### Figuren

- Nur in nachgeladenen Welten, nur jenseits von `streamNpcDistance` und nur in der fernsten Stufe (`AiFar2`).
- Eine solche Figur denkt, sobald 66 ms vergangen sind, höchstens jedes vierte Bild, und bekommt die ganze
  vergangene Zeit. Bei 60 Bildern je Sekunde ist das ein Viertel der Arbeit, unter 15 Bildern keine Änderung.
- Jede Figur hat ihr eigenes Bild im Takt; die Arbeit verteilt sich gleichmäßig.
- Die Animation ferner Figuren war schon vorher gedrosselt (`FarPoseMsPerCm`).

### Geprüft

Ohne Spiel, `WorldStreamTests`:

- Innerhalb des Radius ist jedes Objekt da, weit außerhalb keines; verglichen mit einem Durchgang über alle Objekte.
- Hin- und Herlaufen an einer Grenze macht und entfernt nichts.
- Dringendes zuerst, dann nach Entfernung; die Obergrenze hält, die nahen bleiben.
- Herausgenommene Objekte kommen nie wieder; kein Objekt wird doppelt gemacht oder doppelt entfernt (4000 Schritte
  mit Sprüngen).
- Gespielter Weg, je Portion 100 Objekte (das entspricht 15 µs je Objekt; im Spiel gemessen sind 1,5 bis 2,5 µs):

| Weg | Objekte zugleich | je Bild höchstens | nächste Lücke |
|---|---|---|---|
| Freiberg 1643, Ritt 15 m/s, Sicht 1250 m | 19 104 von 31 175 | 100 | 1360 m |
| 11 x 6 km mit 250 000 Bäumen, Gehen 6 m/s | 40 386 | 100 | 1370 m |
| dasselbe, Ritt 15 m/s | 40 019 | 200 | 1327 m |
| dasselbe, freie Kamera 60 m/s | 39 022 | 200 | 1278 m |
| dasselbe, Ritt, Sicht 3750 m | 177 411 | 200 | 3806 m |

  „Nächste Lücke“ ist der kleinste Abstand, in dem je etwas fehlte. Er bleibt über der Sichtweite: nichts erscheint
  im Bild. Die Planung kostet 8 µs je Bild.
- Alle Welten der Spiele und Archolos bleiben nach der Größenregel ganz (`WorldStatTool --objects`).

### Im Spiel gemessen (KI, 27.12.2026)

RTX 5070 Ti, 3440 x 1384, Bildtakt 60 Hz. Die Kamera wird von einer Szenendatei geführt (`OG_PHOTO`, neue Befehle
`glide`, `herofollows`, `saveat` in `common/ui/photoshoot.h`); sie fliegt geradeaus von Ort zu Ort, der Held springt
mit. Skripte, Protokolle und Bilder: `~/Games/opengothic/stream-shots/`.

| Lauf | Ergebnis |
|---|---|
| Khorinis, `worldStreaming=2`, Radius nach Sicht (deckt die Insel) | 6 233 Objekte in 9 ms angelegt; 8 Bilder gleichen denen ohne Nachladen (mittlere Abweichung um 1 von 255) |
| Khorinis, Radius 250 m, 63 Flüge mit 62 bis 143 m/s, Held springt jedes Mal mit | 97 144 Objekte gemacht, 93 299 entfernt; längste Portion 2,6 ms; Speicher des Prozesses gleichbleibend 1,8 GB; kein Fehler |
| dasselbe, längstes Bild je Flug | 23 bis 24 ms; ohne Nachladen 18 ms |
| Khorinis: alten Spielstand laden, in der nachgeladenen Welt speichern | Spielstand geschrieben, Spiel läuft weiter |
| diesen Spielstand laden, mit und ohne Nachladen | Bilder gleich (Abweichung unter 1 von 255) |
| Freiberg 1643, ohne Schalter | schaltet sich ein: 31 175 Objekte in 609 Kacheln; beim Start 31 138 Objekte in 77 ms; 5 Bilder gleich denen ohne Nachladen |
| Freiberg, Radius 400 m, 9 Flüge über 0,5 bis 3 km mit bis zu 150 m/s | 19 637 gemacht, 19 556 entfernt; längste Portion 3,5 ms; längstes Bild je Flug 18 bis 22 ms bei 60 Bildern je Sekunde |
| Kernel-Protokoll über alle Läufe | keine Xid-Meldung der Grafikkarte |

- Ein Objekt kostet beim Einhängen 1,5 µs (Khorinis, meist ohne Kollision) bis 2,5 µs (Freiberg, mit Kollision);
  angenommen waren 15 µs.
- **Ein kleiner Ruck bleibt:** Während der Fahrt ist alle 2 s ein Bild um etwa 5 ms länger (23 statt 18 ms), weil
  die Raytracing-Liste neu gebaut wird (`device.tlas`, 4,8 ms bei 17 000 Einträgen). Bei 60 Hz ist das ein
  ausgelassenes Bild alle 2 s. Ohne Raytracing entfällt er. Die Zeit wächst mit der Zahl der Objekte im Radius.
- Gefunden und behoben im Test: die Größenregel sah in der Engine 0 m (das Weltnetz ist beim Anlegen der Objekte
  schon geleert) und schaltete Freiberg nicht ein; die Suche nach Texturen beim Bau der Raytracing-Liste war linear.
- Bei der Sichtweite der Testeinstellung (Radius 3628 m) ist in Freiberg fast die ganze Welt im Radius; der Gewinn
  kommt erst mit der größeren Welt oder kürzerer Sicht.

**Nicht geprüft:**

- Von einem Menschen gespielt: Gehen, Reiten, Kämpfen im Wald, ob der Ruck von 5 ms auffällt.
- Ob seltener gerechnete Figuren sich anders verhalten (Tagesablauf, Verfolgung über weite Strecken). Die Läufe
  hatten Figuren, aber niemand hat ihnen zugesehen.
- Stunden am Stück, andere Grafikkarten, wenig Grafikspeicher.
- Eine Welt mit über 100 000 Objekten im Spiel (nur die Regeln sind damit getestet).
- `OG_VobsBreak` und Schiffe in einer nachgeladenen Welt.

### Test durch einen Menschen (steht aus)

1. Freiberg ohne Schalter: gehen und reiten vom Stadtwald zur Mulde und zurück; Schnellreise oder Teleport.
2. Khorinis mit `worldStreaming=2` und `streamRadius=250`: dort verschwinden ferne Bäume sichtbar, das ist in
   diesem Test gewollt; es darf nichts abstürzen und nahe nichts fehlen.
3. Im Protokoll: `world streaming:`-Zeilen (Zahl beim Start, Dauer, Portionen über 4 ms, Summe am Ende der Welt).

### Grenzen

- Ein Baum mit Kollision fehlt jenseits des Radius auch für Figuren: ein Tier, das dort frei läuft, kann durch
  einen Stamm gehen und beim Näherkommen des Spielers darin stehen.
- Raytracing sieht ferne Objekte bis zu 2 s verspätet.
- Der Wald als Objekte bleibt teuer im Bild; Streuung mit Fernform (Schritt 5) ist damit nicht ersetzt.
- Jenseits der Sichtweite gibt es keine Fernform: Wälder enden an der fernen Schnittebene wie bisher.
