# Welteditor (Spacer)

Status: 🤖 KI-geschrieben. Gebaut, mit geskripteten Läufen im Editorfenster und ohne Fenster geprüft (Abschnitt
„Was geprüft ist“). **Von keinem Menschen getestet**, insbesondere nicht mit Maus und Tastatur bedient.

Der Editor öffnet eine Welt (`.ZEN`) des Spiels oder einer Mod, zeigt sie mit dem Renderer des Spiels und lässt Objekte
(„Vobs“: alles, was in einer Welt steht und nicht zum Gelände gehört) und Wegpunkte bearbeiten. Er baut auf dem
Editor-Gerüst `spacer/` von OpenGothic auf (Oberfläche, Objektbaum, Eigenschaften, Verschieben und Drehen stammen von
dort). Dieser Zweig ergänzt: Start unter Linux, Speichern, Kopieren, Wegnetz, Marken für unsichtbare Objekte, die
fernen Lande in der Ansicht, Gelände entfernen, eine Karte von oben und der Start aus dem Modstarter.

## Starten

```sh
export CPATH=<Pfad zu den Vulkan-Headern>          # wie beim Spiel
cmake --build build --target Spacer -j 8
python3 scripts/welteditor.py list                  # Spiele und Mods des Modstarters mit ihrem Schlüssel
python3 scripts/welteditor.py edit velaya           # die Startwelt der Mod
python3 scripts/welteditor.py edit einewelt EINEWELT.ZEN
python3 scripts/welteditor.py play velaya           # die Mod mit den bearbeiteten Welten spielen
```

- Die Mod wird eingehängt wie im Spiel: dieselben `-g`, `-overlay` und `-game:` wie beim Modstarter
  (`welteditor.py args <Schlüssel>` zeigt sie). Eigene Mods unter `<Arbeitsordner>/mods/` stehen in derselben Liste.
- Direkt geht es auch: `Spacer -g <Gothic> [-overlay <Mod>]… [-game:<Mod>.ini] [-w WELT.ZEN] -out <Ausgabeordner>`.
- Das Skript startet nicht, solange ein Spiel oder ein Editor läuft: zwei Fenster der Engine überlasten die Grafikkarte.
- Eine große Welt braucht einige Sekunden zum Laden; so lange ist die Ansicht leer.
- Einen Dateidialog gibt es unter Linux nicht (der des Gerüsts ist nur für Windows und macOS geschrieben), daher der
  Start über die Kommandozeile.

### Aus dem Modstarter

Status: 🤖 KI-geschrieben, die Knöpfe hat kein Mensch gedrückt (geprüft sind die Befehlszeile, die der Knopf startet,
und die Tests des Starters).

- **„Welt bearbeiten …“** auf der Seite der Mod (Bereich „Nur für diese Mod“): fragt nach der Welt (Startwelt der Mod,
  schon bearbeitete Welten, dann alle Welten aus den Archiven der Mod und des Spiels; ein Name lässt sich auch
  eintippen) und startet den Editor mit denselben Überlagerungen wie das Spiel.
- **„Mit den Bearbeitungen spielen“** daneben: an, sobald etwas gespeichert ist. Das gewöhnliche „Starten“ hängt dann
  den Ausgabeordner des Editors als letzte Überlagerung an. Aus: Das Spiel startet, wie die Mod es mitbringt; die
  Bearbeitungen bleiben liegen. Der Schalter steht in der gemeinsamen Konfiguration (`"edits"`), gilt also für beide
  Starter.
- Der Editor startet nicht, solange ein Spiel aus dem Starter läuft, und umgekehrt.
- **Welches Programm:** `Spacer` neben der Engine, die der Starter benutzt (`stable/Spacer` nach dem Einfrieren, sonst
  `build/opengothic/Spacer`), sonst das aus dem Quellbaum, in den der Starter verlinkt ist; `OPENGOTHIC_SPACER` geht
  vor. **Das Einfrieren kopiert jetzt auch `Spacer` und `scripts/farlands`** nach `stable/`. Die bisherige eingefrorene
  Kopie hat noch keinen Editor: einmal neu einfrieren oder den Editor im Quellbaum bauen.
- Der Editor bekommt eine Kopie der `Gothic.ini`, mit der die Mod gespielt wird, und zeigt die Welt mit deren
  Einstellungen (ferne Lande, Sperre, Fernsicht). Die `Gothic.ini` des Spiels wird nicht angefasst.
- Im Python-Starter (`scripts/modstarter.py`): derselbe Knopf und derselbe Schalter, die Liste nennt nur die schon
  bearbeiteten Welten. `welteditor.py play-original <Schlüssel>` startet ohne die Bearbeitungen.
- Die neuen Texte des Qt-Starters sind noch nicht ins Englische übersetzt.

## Wohin gespeichert wird

**Nie in das Spiel und nie in die Mod.** Strg+S schreibt in den Ausgabeordner, bei `welteditor.py` ist das
`<Arbeitsordner>/welteditor/<Schlüssel>/overlay/`:

- `_work/Data/Worlds/<WELT>.ZEN`: die Welt als lose Datei, zum Weiterverarbeiten mit eigenen Werkzeugen. Sie wird nur
  geschrieben, wenn Objekte oder Wegpunkte geändert wurden. Wer nur Gelände entfernt oder ferne Lande ändert, spielt
  weiter mit der Welt der Mod.
- `_work/Data/Worlds/<WELT>.FARLANDS`: entferntes Gelände und die fernen Lande dieser Welt (Abschnitt „Gelände
  entfernen“). Reiner Text, lässt sich von Hand ändern.
- `Data/welteditor.vdf`: dieselben Welten als Archiv mit Datum 2037. Nötig, weil eine Welt gleichen Namens in einem
  Archiv des Spiels oder der Mod sonst vor der losen Datei gewinnt.
- `welteditor.txt`: Kennzeichen. Der Editor schreibt nur in einen leeren Ordner oder einen mit diesem Kennzeichen, und
  nie in einen Ordner innerhalb des Spiels.

Das Spiel nimmt den Ordner mit `-overlay <Ausgabeordner>` als letzte Überlagerung (`welteditor.py play` macht das).
Der Editor selbst hängt ihn ebenfalls ein, eine gespeicherte Welt öffnet sich also in ihrem bearbeiteten Zustand.
Rückgängig für alles: den Ausgabeordner löschen.

Spielstände: Ein Spielstand merkt sich die Objekte der Welten, in denen der Held schon war. Änderungen an Objekten
sind dort deshalb vermutlich erst in einem neuen Spiel zu sehen (nicht geprüft; geprüft ist nur ein neues Spiel).

## Bedienung

| Eingabe | Wirkung |
|---|---|
| rechte Maustaste halten, Maus | umsehen |
| rechte Maustaste halten, W A S D | fliegen |
| linke Maustaste | Objekt, Licht oder Marke auswählen |
| 1 / 2 | Werkzeug Verschieben / Drehen; an den Pfeilen, Flächen oder Ringen ziehen |
| Entf | ausgewähltes Objekt löschen |
| Strg+D | ausgewähltes Objekt kopieren (mit Unterobjekten), die Kopie steht 1 m daneben |
| F | neuer Freepoint (`zCVobSpot`) an der Stelle unter dem Mauszeiger |
| P | neuer Wegpunkt unter dem Mauszeiger; ist ein Wegpunkt ausgewählt, wird der neue mit ihm verbunden |
| C | Weg zwischen dem ausgewählten und dem davor ausgewählten Wegpunkt setzen oder entfernen |
| M | Marken ein/aus |
| T / K | Geländemodus / Karte (Abschnitte „Ferne Lande und Gelände entfernen“, „Karte“) |
| G / X | Liste der Welten und Ebenen / 3D-Ansicht der Länder (Abschnitt „Welt wechseln, Ebenen, 3D-Ansicht“) |
| Strg+Z / Strg+Y | rückgängig / wiederholen |
| Strg+S | speichern |
| Strg+L | Suche im Objektbaum; Doppelklick dort fliegt zum Objekt |

- **Eigenschaften** (rechts unten): Name, Darstellung (`visual`), Kollision und die Felder der jeweiligen Klasse
  (Truhe, Tür, Auslöser, Licht, Klang …) lassen sich ändern.
- **Neue Objekte** zieht man aus dem unteren Bereich „Project“ in die Welt: Meshes (`.3DS`, `.MRM`, `.MDL`, `.ASC`),
  Gegenstände (Reiter „Items“, aus den Skripten der Mod), Lichtvorlagen, Texturen als Decal.
- **Marken:** Was keine eigene Gestalt hat, bekommt ein Quadrat: Wegpunkte blau mit ihren Wegen als Linien,
  Freepoints grün, Startpunkte gelb, alles andere (Klänge, Auslöser, Zonen) grau. Sichtbar bis 60 m, Namen bis 20 m.
  Die Marken werden nicht von Wänden verdeckt.
- **Wegpunkte** stehen im Objektbaum in der Gruppe `WAYNET` und lassen sich wie Objekte auswählen, verschieben,
  drehen, umbenennen, kopieren und löschen. Wege eines gelöschten Punkts entfallen beim Speichern.
- **NPCs und Monster** stehen nicht in der Welt, die Skripte setzen sie auf Wegpunkte und Freepoints
  (`Wld_InsertNpc`). Ein „Spawnpunkt“ ist also ein Wegpunkt oder Freepoint, dessen Name im Skript steht.
- Die Zeile unten zeigt Name und Lage des ausgewählten Objekts (in cm) oder das Ergebnis des Speicherns.

## Ferne Lande und Gelände entfernen

Status: 🤖 KI-geschrieben. Im Editorfenster und im Spiel mit geskripteten Läufen in L'Hiver geprüft (Tabelle unten).
**Von keinem Menschen getestet**, die Maus hat niemand in der Hand gehabt.

**Was man sieht.** Der Editor zeigt eine Außenwelt wie das Spiel: das offene Meer, die Nachbarwelten als Kulisse, das
nahe Nachbarland als Sperre (wenn `distantLandsBarrier` an ist) und das eigene Land jenseits der Sichtweite. Es gelten
die Einstellungen der `Gothic.ini` im Arbeitsordner des Editors (der Modstarter legt dort eine Kopie der gespielten
ab). Die unsichtbare Wand vor dem Sperrland wird nicht gezeigt; der Editor fliegt hindurch.

**Der Geländemodus** (Taste `T`, die Zeile unten zeigt den Stand):

| Eingabe | Wirkung |
|---|---|
| `T` | Geländemodus an/aus; im Modus wählt die linke Maustaste Gelände statt Objekte |
| `K` | Karte: dieselben Werkzeuge von oben, dazu Lasso und Nachbarn mit der Maus setzen (Abschnitt „Karte“) |
| `1` | Klick: ein Dreieck der Welt oder eine Zelle der fernen Lande; ein zweiter Klick wählt es wieder ab |
| `2` | Pinsel: alles im Umkreis um die getroffene Stelle, auch beim Ziehen; `Bild auf`/`Bild ab` ändert den Radius (1 bis 200 m) |
| `3` | Kasten: drücken an einer Ecke, loslassen an der anderen; alles dazwischen, von oben gesehen, in jeder Höhe |
| `4` | Stück: alles, was mit der getroffenen Stelle zusammenhängt (Welt: über gemeinsame Ecken und mit demselben Material; ferne Lande: zusammenhängende Zellen) |
| `Entf` | das Gewählte entfernen |
| `H` | entferntes Gelände zeigen (rote Umrisse); dann wählen die Werkzeuge nur Entferntes |
| `U`, dann `I` / `J` | fernes Land wählen, das auf Land der offenen Welt liegt; `I` nimmt einen Rand dazu (2,5 m je Druck, mit `Umschalt` 10 m), `J` nimmt ihn zurück (Abschnitt „Doppeltes Land wegschneiden“) |
| `R` | das Gewählte zurückholen (vorher `H`) |
| `L` | worauf die Werkzeuge wirken: Welt und ferne Lande, nur Welt, nur ferne Lande |
| `Esc` | Auswahl leeren |
| Strg+Z / Strg+Y | Entfernen und Zurückholen rückgängig / wiederholen |
| Strg+S | speichern |

- Gewähltes hat gelbe Umrisse. Pinsel, Kasten und Stück wirken auf die Art Land, die zuerst getroffen wurde.
- **Ferne Lande werden zellenweise entfernt**, nicht dreieckweise: Eine Zelle ist 2,5 m mal 2,5 m groß und reicht durch
  alle Höhen. Ein Dreieck der Kulisse oder des Sperrlands verschwindet, wenn seine Mitte in einer entfernten Zelle
  liegt, mit dem Körper darunter und den Bäumen darauf. So gilt dieselbe Angabe für beide Detailstufen und mit und
  ohne Sperre. Bäume, die über eine Zellgrenze reichen, können halb stehen bleiben.
- **„Stück“ ist nicht begrenzt:** Bei einem durchgehenden Material oder einem ganzen Nachbarland wählt es sehr viel.
  Vor `Entf` zeigt die Zeile unten, wie viel gewählt ist; Strg+Z nimmt es zurück.

**Was das Spiel daraus macht.** Die Welt der Mod bleibt unverändert; das Spiel lässt die Stücke beim Laden weg.

| Was | Folge |
|---|---|
| Entferntes Gelände der Welt | wird nicht gezeichnet, hat keine Kollision, wirft keinen Schatten. Es fehlt auch in allem, was aus dem Gelände berechnet wird: Gras und Blumen, Küstenlinie und Brandung, Dächer (Regen), Wasserfälle, Karte, Himmelslicht, Ersatzland jenseits der Sichtweite |
| Wegpunkte, Freepoints, Objekte darauf | **bleiben, wo sie sind.** NPCs, die dorthin laufen, fallen. Der Editor meldet beim Entfernen, wie viele Wegpunkte über entferntem Gelände stehen; verschieben oder löschen muss man sie selbst |
| Ferne Lande, wo eigenes Land entfernt wurde | rücken nach: Die Kulisse endet am eigenen Land. Wo es fehlt, steht dort das Nachbarland, wenn es dort welches hat (im Editor nach etwa einer Sekunde). Auch das lässt sich entfernen |
| Entfernte Zellen der fernen Lande | Kulisse, Sperrland und dessen Bäume werden dort nicht gezeichnet; dahinter sieht man Meer oder Himmel |
| Unsichtbare Wand vor dem Sperrland | **bleibt stehen**, auch wo das Land dahinter entfernt ist: Sie folgt den Wegen der Welt, nicht dem Bild |
| Räume und Portale (BSP-Baum) | unverändert. Ein entfernter Boden eines Innenraums lässt den Raum bestehen |
| Zwischenspeicher | Das Himmelslicht (`[PATCHES] skyLight`) wird nach einer Änderung am eigenen Gelände einmal neu berechnet (Khorinis: gut 30 s beim ersten Laden). Die Kopie einer Text-Welt in `cache/` bleibt gültig. Eine schon gezeichnete Karte in `cache/map-*.png` kann den alten Stand zeigen: löschen |
| Spielstände | merken sich nichts vom Gelände; die Änderung gilt auch in alten Spielständen |
| Originalspiel | liest die Datei nicht |

- **Die Dreiecke der Welt sind nach ihrer Nummer vermerkt**, zusammen mit der Zahl der Dreiecke und Punkte der Welt.
  Passt die Zahl nicht (andere Fassung der Mod), bleibt das eigene Gelände ganz und das Log nennt den Grund; die
  fernen Lande sind nach Ort vermerkt und gelten weiter.
- **Im Editor** verschwindet entferntes Gelände sofort aus dem Bild. Die Kollision des Editors (Objekte absetzen,
  Mauszeiger auf dem Boden) kennt es bis zum nächsten Öffnen der Welt weiter.

### Nachbarn setzen und verschieben

Im Geländemodus: `N` wählt reihum einen Nachbarn (die Zeile unten nennt ihn mit Lage und Winkel), die Pfeiltasten
verschieben ihn um 10 m, `Bild auf`/`Bild ab` um 1 m in der Höhe, `Pos1`/`Ende` drehen um 1 Grad, `Einfg` setzt die
nächste noch nicht verwendete Welt der Mod als Nachbarn an den Nullpunkt, die Rücktaste nimmt den gewählten weg. Nach
jeder Änderung werden die fernen Lande neu gebaut (ein bis drei Sekunden).

- Damit bekommt **eine Mod ohne eingebauten Eintrag** ferne Lande: Nachbarn einfügen, hinschieben, speichern.
- Sobald man die Nachbarn einer Welt ändert, gilt für diese Welt die eigene Liste statt der mitgelieferten. Der Blick
  aus der Nachbarwelt zurück ändert sich nicht mit; dort stellt man ihn eigens ein.
- Schritte von 10 m und 1 Grad sind grob. Feiner geht es in der Datei (`neighbour`-Zeilen).
- Entfernte Zellen liegen fest im Raum. Wer einen Nachbarn danach verschiebt, entfernt an derselben Stelle anderes Land.

### Die Datei der fernen Lande

Welche Welten um eine Welt liegen und wo, stand bisher als Tabelle im Quelltext. Jetzt steht es in Textdateien, eine
je Spiel oder Mod: `scripts/farlands/gothic2.farlands`, `odyssee.farlands`, `lhiver.farlands`. Sie enthalten nur
Koordinaten und Dateinamen, nichts vom Spiel. Die Engine hat sie eingebaut (beim Bauen aus dem Ordner gelesen); ein
Ordner `farlands` neben dem Programm oder der in `OPENGOTHIC_FARLANDS` genannte ersetzt die eingebauten. Dateien des
Spielers (`*.FARLANDS` in einer Überlagerung, also die des Editors) gehen vor.

```text
OpenGothic far lands 1
family L'Hiver Edition          # eine Datei, eine Gruppe von Welten, die einander sehen
keeps 1                         # wo zwei Nachbarn denselben Boden haben, behält ihn der zuerst genannte

level NEWWORLD                  # Dateiname der Welt ohne .ZEN
  place 0 0 0 0                 # Lage x y z und Winkel im gemeinsamen Rahmen der Gruppe
  ground 29059 116 -57681       # Boden an dieser Stelle auf dieser Höhe (3 m genau): Erkennungszeichen
  land 29059 -57681             # Land über dem Meer an dieser Stelle (bis zu zwei)
  sea 20000 -64000 24000        # Kreis offener See: x z Radius (bis zu drei)
  keepoff 25000                 # Abstand der Kulisse zu den Wegen
  open 0                        # wie viele Kreise mit Sperre offen bleiben
  neighbour OLDWORLD.ZEN 42650 3361 -74610 29 keeps   # Nachbar von hier aus gesehen, statt der Gruppe
  peak 11405 11177 -60558       # Gipfel: eine Welt anderen Namens mit drei Vierteln davon steht auf diesem Land
  mesh 498906 287181            # entferntes Gelände: Dreiecke und Punkte der Welt, in der gezählt wurde
  own 466633-466634 466636      # Nummern der entfernten Dreiecke
  far -316 196..198             # entfernte Zellen der fernen Lande: Zeile z, dann x von..bis (Zellen von 250 cm)
```

- **Welche Welt gemeint ist,** entscheidet der Dateiname der Welt und, wenn `ground`-Zeilen da sind, der Boden an
  diesen Stellen. So werden Mods unterschieden, die Namen des Spiels behalten (L'Hiver). Einträge mit `ground` werden
  zuerst geprüft. Der Editor schreibt für jede Welt drei eigene Stellen dazu.
- **Schichten:** Entfernte Stücke kommen aus der Datei des Spielers, sonst aus der mitgelieferten. Nachbarn und Lagen
  kommen aus der Datei des Spielers nur, wenn sie dort stehen, sonst aus der mitgelieferten. Eine mitgelieferte Datei
  darf also selbst `own`- und `far`-Zeilen haben („bei L'Hiver fehlen diese Inseln“); der Editor übernimmt sie beim
  ersten Bearbeiten in die Datei des Spielers.
- **Eine neue Mod unterstützen:** die Welt im Editor öffnen, Nachbarn setzen, Störendes entfernen, speichern. Die
  Datei `<WELT>.FARLANDS` aus dem Ausgabeordner ist der Eintrag; nach `scripts/farlands/<mod>.farlands` kopiert (Name
  der Gruppe anpassen) wird er beim nächsten Bauen mitgeliefert. Mehrere Welten einer Mod kommen als mehrere
  `level`-Abschnitte in eine Datei.
- `[BACKDROP]` in der `Gothic.ini` und `[OPENGOTHIC_BACKDROP]` in der `.ini` einer Mod gehen weiter vor (docs/distant-lands.md).
- **Geprüft:** `FarLandsTests` vergleicht die mitgelieferten Dateien mit der früheren Tabelle: gleiche Nachbarn, Lagen
  (Bit für Bit), Kreise, Erkennungsstellen und Gipfel für alle neun Einträge. `tests/barrier` gibt für Khorinis von
  L'Hiver dieselben Abstände wie vorher (39 m zum nächsten Weg, 25 m zum nächsten Land).

## Karte

Status: 🤖 KI-geschrieben. Im Editorfenster mit geskripteten Läufen in L'Hiver geprüft und ohne Fenster mit
`LandMapTests` (Tabelle „Prüfläufe der Karte“). **Von keinem Menschen getestet**, die Maus hat niemand in der Hand
gehabt.

Taste `K` wechselt zwischen der Ansicht und der Karte: alles von oben, Norden ist oben. Die Karte zeigt, was in der
Ansicht nur aus großer Höhe zu überblicken ist, und in ihr lassen sich Nachbarwelten mit der Maus verschieben und
drehen und Land auswählen und entfernen. Gespeichert wird wie sonst mit Strg+S in dieselbe Datei `<WELT>.FARLANDS`.

**Was die Farben bedeuten** (die Legende steht oben links in der Karte):

| Farbe | Bedeutung |
|---|---|
| grün, mit Relief | das Land der offenen Welt, eingefärbt nach seinen Texturen (Wald dunkel, Wege und Häuser heller) |
| hellblau / dunkelblau | Wasser der Welt (Meer, Seen, Flüsse) / offenes Meer außerhalb |
| orange | Sperrland: das nahe Land eines Nachbarn, das mit `distantLandsBarrier` als echtes Gelände dasteht |
| rote Linie | die unsichtbare Wand vor dem Sperrland |
| violett | ferne Lande, wie sie als Kulisse gezeichnet werden |
| grau | die Nachbarwelt selbst, wo sie wirklich liegt, aber nichts von ihr gezeichnet wird (Taste `O` blendet das aus) |
| rot gestreift | zwei Länder auf demselben Fleck: Land der Welt und Land eines Nachbarn. Magenta gestreift: zwei Nachbarn übereinander |
| rot gepunktet | entferntes Land (der Welt oder der fernen Lande) |
| gelb | ausgewählt |
| helle Linien, Punkte | Wege und, nah herangezoomt, Wegpunkte (Taste `W`) |
| weißer Pfeil | die Kamera der Ansicht und ihre Blickrichtung |

Unten links stehen der Maßstab und die Fläche, auf der Land der Welt und Land eines Nachbarn übereinander liegen (in
Hektar). Die Zeile unten nennt, was unter dem Mauszeiger liegt, mit Koordinaten in cm.

**Bedienung der Karte:**

| Eingabe | Wirkung |
|---|---|
| `K` | Karte an/aus |
| Mausrad | zoomen, die Stelle unter dem Zeiger bleibt stehen |
| rechte Maustaste ziehen, Pfeiltasten | Ausschnitt verschieben (Pfeiltasten nur, solange kein Nachbar gewählt ist) |
| `F` | alles zeigen |
| mittlere Maustaste ziehen | die Karte kippt in die 3D-Ansicht und dreht sich (Abschnitt „Welt wechseln, Ebenen, 3D-Ansicht“). Ein Klick ohne Ziehen tut nichts mehr; früher sprang die Kamera damit in die Welt |
| `Leertaste` | die Kamera der Ansicht fliegt über die Stelle unter dem Zeiger, die Karte schließt sich |
| `1` bis `4` | Klick, Pinsel, Kasten, Stück wie im Geländemodus; sie wirken von oben gesehen und in jeder Höhe |
| `5` | Lasso: mit gedrückter linker Taste eine Fläche umfahren |
| `6` | Nachbarn setzen: Klick auf das Land eines Nachbarn wählt ihn, Ziehen verschiebt ihn. Am gelben Griff nördlich seiner Mitte ziehen dreht ihn um die Mitte seines Landes |
| `N`, Pfeiltasten, `Bild auf`/`Bild ab`, `Pos1`/`Ende`, `Einfg`, Rücktaste | Nachbarn wie im Geländemodus (10 m, 1 m Höhe, 1 Grad). Mit `Umschalt` ein Zehntel davon: 1 m, 10 cm, 0,1 Grad |
| `Entf`, `R`, `H`, `L`, `U`/`I`/`J`, `Esc`, Strg+Z / Strg+Y, Strg+S | wie im Geländemodus |
| `O` | die Nachbarwelten selbst (grau) und die Streifen ein/aus |
| `W` | Wege ein/aus |
| `E` | die ganze Karte als Bild `karte-<WELT>.png` in den Arbeitsordner des Editors schreiben (längste Seite höchstens 4096 Bildpunkte) |

- **Worauf die Werkzeuge wirken,** bestimmt `L`: Welt und ferne Lande zugleich, nur Welt oder nur ferne Lande. Kasten,
  Lasso und Pinsel nehmen auf der Karte alles der gewählten Art, dessen Mitte in der Fläche liegt. Wer nur ferne Lande
  entfernen will, stellt vorher mit `L` auf „far lands“, sonst geht Land der Welt mit.
- **Einen Nachbarn ziehen:** Solange die Taste gedrückt ist, folgt die graue Nachbarwelt dem Zeiger und die Streifen
  zeigen sofort, wo sie mit der Welt zusammenstößt. Erst beim Loslassen werden die fernen Lande neu gebaut (ein bis
  drei Sekunden); so lange fehlen Kulisse und Sperrland in der Karte. Jedes Ziehen ist ein Schritt für Strg+Z.
- **Drehen mit den Tasten** dreht um die Mitte des Landes, sobald die Karte den Nachbarn eingelesen hat (einmal je
  Sitzung, einige Sekunden); vorher um den Ursprung der Nachbarwelt.
- **Entfernte Zellen liegen fest im Raum,** auch auf der Karte: Wer einen Nachbarn danach verschiebt, entfernt an
  derselben Stelle anderes Land.
- Die Karte rechnet auf einem Raster (die Welt mit 1 m, bei sehr großen Welten gröber; ferne Lande mit 2,5 m). Stark
  vergrößert wird sie körnig. Für einzelne Dreiecke ist die Ansicht genauer.
- Nicht gezeigt werden Objekte (Bäume außerhalb des Geländes, Häuser als Objekte, Truhen). Höhlen und Innenräume
  liegen unter dem, was von oben zu sehen ist.

## Welt wechseln, Ebenen, 3D-Ansicht

Status: 🤖 KI-geschrieben. Im Editorfenster mit einem geskripteten Lauf in L'Hiver geprüft (Tabelle unten). **Von keinem
Menschen getestet**, Maus und Tastatur hat niemand in der Hand gehabt.

Oben rechts in der Ansicht und in der Karte steht der Knopf **„Worlds and layers (G)“**; Taste `G` öffnet dieselbe Liste.

**Welt wechseln:**

- Die Liste nennt alle Welten des Spiels und der eingehängten Mods (alle `.ZEN` in einem Ordner `WORLDS` der Archive),
  mit „open“, „neighbour“ und „edited“ (im Ausgabeordner liegt eine Welt oder eine Datei der fernen Lande dazu). Ein
  Klick oder Pfeiltasten und `Enter` öffnet eine Welt.
- In der Karte öffnet ein **Doppelklick auf das Land eines Nachbarn** diese Welt, wieder in der Karte, mit der
  angeklickten Stelle in der Mitte und demselben Maßstab; die Kamera der Ansicht steht über derselben Stelle. Wo
  Land der offenen Welt liegt, gilt der Doppelklick ihr und öffnet nichts.
- **Ungespeicherte Änderungen** werden nie stillschweigend verworfen: Der Editor fragt „Save changes to … before … is
  opened?“ mit Yes (speichern), No (verwerfen) und Cancel (die Welt bleibt offen, die Änderungen bleiben ungespeichert).
  Schlägt das Speichern fehl, bleibt die Welt ebenfalls offen.
- **Wie gewechselt wird:** Der Editor schließt das Fenster, räumt alles ab wie beim Beenden und startet sich im selben
  Prozess mit der anderen Welt neu (`-w`), mit denselben Optionen. Gewählt, weil es der sichere Weg ist: Die neue Welt
  wird mit den Ordnern gelesen, wie sie dann eingehängt sind, also mit dem gerade Gespeicherten im Ausgabeordner, und
  von der alten Welt bleibt nichts in Zwischenspeichern. Der Wechsel dauert so lange wie ein Start (nicht
  gemessen). Das Fenster entsteht neu; es ist maximiert, wohin es kommt, entscheidet der Fenstermanager. Prozess,
  `console.log` und `log.txt` laufen weiter, der Modstarter sieht also weiter einen laufenden Editor.
- Karte an/aus, Liste offen, die Ebenen (ohne die einzelnen Nachbarn) und der Abstand der Länder in der 3D-Ansicht gelten
  nach dem Wechsel weiter. Rückgängig-Schritte gelten nicht weiter.
- Das Fenster über das Kreuz zu schließen fragt weiterhin **nicht** nach ungespeicherten Änderungen (wie bisher).

**Ebenen ein- und ausblenden** (dieselbe Liste, ein Klick auf die Zeile; „only“ zeigt von den Ländern nur dieses, „show
all“ alles):

| Ebene | Karte | Ansicht |
|---|---|---|
| die offene Welt | ja | nein |
| jeder Nachbar einzeln: seine graue Fläche und was von ihm als Kulisse und Sperrland gezeichnet ist | ja | nein |
| Sperrland | ja | ja |
| Wand der Sperre | ja | wird dort nie gezeigt |
| ferne Lande (Kulisse) | ja | ja |
| Meer und Wasser | ja | nein |
| Wege und Wegpunkte | ja (auch `W`) | ja |
| Streifen, wo zwei Länder liegen | ja | – |

- **Nur für das Auge:** Ausblenden ändert weder die Welt noch die Datei der fernen Lande noch das, was das Spiel zeigt,
  und zählt nicht als Änderung.
- **Die Werkzeuge nehmen nichts Ausgeblendetes:** Klick, Pinsel, Kasten, Stück und Lasso wählen ausgeblendetes Land
  nicht, was schon gewählt war, fällt beim Ausblenden aus der Auswahl, und `Entf` findet dann nichts. Ausgeblendetes
  steht dem Zeiger auch nicht im Weg. Rückgängig und Wiederholen wirken wie immer.
- Welches ferne Land zu welchem Nachbarn gehört, weiß der Editor von der Karte (sie liest die Nachbarn ein). Solange
  das nach dem Ausblenden noch läuft, wählen die Werkzeuge von den fernen Landen nichts.
- Das mit `E` geschriebene Bild zeigt die Karte, wie sie gerade eingestellt ist.
- Sperrland wieder einzublenden baut es neu (ein bis drei Sekunden).

**3D-Ansicht** (Taste `X`, auch aus der Ansicht; oder in der Karte die **mittlere Maustaste ziehen**; `X` führt zurück
in die flache Karte). Sie ersetzt die frühere gestapelte Ansicht, die nur ein schräges Bild mit festem Blickwinkel war.

Die Länder stehen als Gelände mit Relief im Raum und lassen sich frei drehen: unten die offene Welt mit ihrem Wasser,
darüber das Sperrland, darüber jeder Nachbar, jedes um denselben Abstand höher als das vorige. So sieht man, wo zwei
im Grundriss auf demselben Fleck liegen.

| Eingabe | Wirkung |
|---|---|
| mittlere **oder** linke Maustaste ziehen | drehen: waagerecht rundherum (volle 360 Grad), senkrecht kippen von senkrecht von oben (90 Grad) bis fast waagerecht (4 Grad) |
| rechte Maustaste ziehen, oder `Umschalt` + mittlere Taste | verschieben; die gegriffene Stelle bleibt unter dem Zeiger |
| Mausrad | zoomen auf die Stelle unter dem Zeiger |
| Pfeiltasten | drehen (15 Grad) und kippen (7,5 Grad); mit `Umschalt` verschieben. `Bild auf`/`Bild ab` zoomen |
| `7` / `8` / `9` | von oben (Norden oben) / von Süden / von Osten |
| `0` / `F` | zurücksetzen (von Süden, 38 Grad, alles im Bild) / alles zeigen, ohne den Blickwinkel zu ändern |
| `V` / `B` | Abstand der Länder größer / kleiner; ganz unten (Abstand 0) liegen alle auf ihrer wirklichen Höhe |
| Doppelklick auf das Land eines Nachbarn | öffnet diese Welt (wie in der Karte) |
| `Leertaste` | die Kamera der Ansicht fliegt über die Stelle unter dem Zeiger, die Karte schließt sich |
| `G` | Liste der Welten und Ebenen: ein- und ausblenden wirkt sofort |
| `X` / `K` | zurück in die flache Karte (sie zeigt dann, worauf die Kamera sah) / zurück in die Ansicht |

- **Rot gestreift** ist auf jedem Land, wo ein anderes Land auf demselben Grund liegt (magenta: zwei Nachbarn; das
  Sperrland zählt nur gegen die offene Welt, es ist selbst Land eines Nachbarn).
- **Rahmen und Lote:** Um jedes angehobene Land steht ein Rahmen: sein Umriss in seiner Höhe, derselbe Umriss auf
  dem Grund der offenen Welt und vier Lote dazwischen. Senkrecht darunter liegt dunkel sein Schatten.
- Die Farben sind die der Karte, das Relief ist von Nordwesten beleuchtet. Unten links zeigt ein Kreuz, wo Norden ist.
  Die Namen stehen an den Ländern, ein weißer Stab steht an der Kamera der Ansicht.
- **Nur ansehen.** Wählen, Entfernen und Nachbarn verschieben geht in der flachen Karte (`X`); die Tasten der Werkzeuge
  tun in der 3D-Ansicht nichts. Die Höhen, in denen die Nachbarn wirklich liegen, bleiben unberührt.
- Gezeichnet wird aus den Höhenrastern der Karte (je Land höchstens etwa 500 000 Punkte), nicht aus den Netzen der
  Welten: Überhänge, Höhlen, Objekte und die Kulisse der fernen Lande fehlen, Wege und die Wand der Sperre auch.
- Wer in der Karte die mittlere Taste zieht, sieht zuerst denselben Ausschnitt von oben und kippt ihn dann; dabei
  rücken die Länder auf den eingestellten Abstand auseinander.

![3D-Ansicht in L'Hiver, von Südwesten: unten Khorinis mit seinem Meer, darüber das Sperrland (orange), das Minental und Jharkendar; rot gestreift, wo zwei Länder auf demselben Fleck liegen](screenshots/welteditor-3d.jpg)

![Links alle Länder auf ihrer wirklichen Höhe (Abstand 0), rechts von Osten gesehen](screenshots/welteditor-3d-ansichten.jpg)

**Geprüft am 29.12.2026** (`tests/worldedit/map3d.txt`, ein Lauf in L'Hiver, Khorinis, eigener Ausgabeordner; alle
Eingaben aus dem Skript über die Behandlung von Maus und Tastatur, Bilder aus mehreren Blickwinkeln angesehen).
Status: 🤖 KI-geschrieben, **von keinem Menschen getestet**.

| Was | Ergebnis | Beleg |
|---|---|---|
| mittlere Taste in der Karte, ohne Ziehen | Karte bleibt offen, Kamera der Ansicht bleibt stehen | Log |
| mittlere Taste ziehen | 3D-Ansicht an, 55 Grad gekippt; vier Länder (259 000, 56 000, 108 000 und 52 000 Punkte) | Log, Bild |
| drehen | 90 Grad, dann 225 Grad; mit der linken Taste bis 4 Grad über dem Boden | Log, Bilder |
| `7`, `8`, `9`, `0` | von oben, von Süden, von Osten, zurückgesetzt | Log, Bilder |
| Mausrad, rechte Taste, `Umschalt` + mittlere Taste | die Stelle unter dem Zeiger ist nach dem Zoomen und nach dem Verschieben dieselbe; hin und zurück verschoben steht die Kamera wieder wie vorher | Log (`map3dpick`, `map3dinfo`) |
| `V`, `B` | Abstand 850 m, 1328 m, 0 m, wieder 373 m | Log, Bilder |
| Minental ausblenden, „only“ Jharkendar, „show all“ | drei statt vier Länder gezeichnet, dann wieder vier | Log, Bilder |
| Pfeiltasten, `Umschalt` + Pfeil | 30 Grad gedreht, 7,5 Grad gekippt, verschoben | Log |
| `X` hin und zurück | die flache Karte zeigt die Stelle, auf die die Kamera sah | Log, Bild |
| `Leertaste` | Karte zu, Kamera der Ansicht über der Stelle | Log, Bild |
| Doppelklick auf Land der offenen Welt / auf das Minental | nichts / das Minental öffnet sich, wieder in der 3D-Ansicht | Log, Bild |

Nicht geprüft: die echte Maus und Tastatur von Hand (auch nicht, ob sich das Drehen flüssig anfühlt und ob die
Drehrichtung angenehm ist); andere Mods; Welten mit sehr vielen Nachbarn; Geräte ohne 32-Bit-Tiefenpuffer.

Die folgende Tabelle stammt vom Lauf der früheren gestapelten Ansicht; die Zeile dazu gilt für das alte Bild.

**Geprüft am 29.12.2026** (`tests/worldedit/switch.txt`, ein Lauf mit sechs Wechseln Khorinis ↔ Minental in L'Hiver,
eigener Ausgabeordner, Ereignisse aus dem Skript über die Behandlung von Maus und Tastatur):

| Was | Ergebnis | Beleg |
|---|---|---|
| Liste über den Knopf, in Ansicht und Karte | 9 Einträge, darunter 5 Presets für Feuer und Fackeln, die im Ordner der Welten liegen | Log, Bild |
| Minental ausgeblendet | an seiner Stelle meldet die Karte Wasser statt Sperrland; der Kasten wählt dort 0 Zellen, eingeblendet 490; beim Ausblenden fällt die Auswahl weg, `Entf` entfernt nichts, „ungespeichert“ bleibt aus | Log |
| Welt ausgeblendet | Pinsel 30 m wählt 0 Dreiecke, eingeblendet 412 | Log |
| Sperrland und Kulisse aus, in der Ansicht | beide fehlen im Bild; Pinsel 40 m wählt dort 0 Zellen, nach „show all“ 734 | Log, Bilder |
| gestapelte Ansicht | drei Platten und das Sperrland, Abstand 850 m, mit `V` 1328 m; Linksklick wählt nichts | Log, Bild unten |
| Doppelklick auf das Minental, nichts geändert | Minental offen, Karte an, Mitte auf der angeklickten Stelle, gleicher Maßstab | Log |
| ungespeichert (1039 Dreiecke entfernt), Abbrechen | zweimal, einmal über die Frage selbst: Minental bleibt offen, „ungespeichert“ bleibt an | Log, Bild der Frage |
| Liste, Frage mit No | Khorinis öffnet sich; im Ausgabeordner liegt nichts vom Minental; später im Minental 0 entfernt | Log |
| Khorinis: Wegpunkt verschoben, 734 Zellen entfernt, Frage mit Yes | `NEWWORLD.ZEN` und `NEWWORLD.FARLANDS` geschrieben, dann Minental offen; Khorinis steht als „edited“ in der Liste | Log, Dateien |
| Minental: 1039 Dreiecke entfernt, Wechsel mit Speichern | `OLDWORLD.FARLANDS` geschrieben; in Khorinis sind die 734 Zellen wieder entfernt | Log |
| noch einmal hin (Doppelklick) und zurück (Liste) ohne Änderung | Minental mit 1039, Khorinis mit 734 entfernten Stücken, „ungespeichert“ aus | Log |

Nicht geprüft: die Bedienung von Hand (Doppelklick der echten Maus, Mausrad in der Liste, Tasten); ob der verschobene
Wegpunkt nach dem Wechsel an der neuen Stelle steht (geprüft ist nur, dass die Welt geschrieben wurde); „only“ über
die Karte hinaus (das Log zeigt die Ebenen, kein Vergleich der Bilder); andere Mods und Welten; eine Mod mit sehr
vielen Welten (die Liste rollt mit dem Mausrad); Windows und macOS (der Neustart ist dort geschrieben, nie gelaufen).

Dabei gefunden und behoben: Der Editor stürzte ab, wenn das Sperrland ein zweites Mal gebaut wurde (nach dem Entfernen
ferner Zellen), weil der Renderer noch auf das gelöschte Netz zeigte. Die alten Netze bleiben jetzt bis zum Schließen
der Welt im Speicher; bei sehr vielen Änderungen an den fernen Landen wächst der Speicherbedarf.

![Liste der Welten und Ebenen, das Minental ausgeblendet](screenshots/welteditor-welten.jpg)

## Doppeltes Land wegschneiden

Status: 🤖 KI-geschrieben. Im Editorfenster und im Spiel mit geskripteten Läufen in L'Hiver geprüft (unten). **Von
keinem Menschen getestet.**

Taste `U` im Geländemodus (`T`) oder in der Karte wählt alles **ferne Land** (Kulisse und Sperrland), das dort liegt, wo
die offene Welt selbst Land hat. `I` nimmt einen Rand um das Land der Welt dazu (2,5 m je Druck, mit `Umschalt` 10 m,
höchstens 500 m), `J` nimmt ihn zurück.

- **Erst Vorschau, dann Schnitt:** `U` entfernt nichts. Das Gewählte ist gelb (Karte) oder umrandet (Ansicht), die
  Statuszeile nennt Zellen, Fläche und Rand. `Entf` schneidet, `Esc` lässt los, Strg+Z macht den Schnitt rückgängig.
- **Nur was gezeichnet wird:** Entfernt werden Zellen der fernen Lande wie beim Entfernen von Hand; sie stehen nach
  Strg+S als `far`-Zeilen in `<WELT>.FARLANDS`. Das Gelände der offenen Welt wird von dieser Taste nie gewählt, die
  Nachbarwelt selbst bleibt, wie sie ist.
- Ein Dreieck gehört zu der Zelle (2,5 m), in der seine Mitte liegt. Große Dreiecke, die nur mit einer Ecke auf das Land
  der Welt reichen, bleiben deshalb bei Rand 0 stehen; mit `I` kommen sie dazu.

**Was das Spiel schon vorher ausgeblendet hat** (L'Hiver, Khorinis; siehe [distant-lands.md](distant-lands.md),
„Wer gewinnt, wo zwei Länder denselben Boden haben“):

- Die offene Welt gewinnt immer. Die Kulisse der Nachbarn endet an ihrem Land und hält in L'Hiver 100 m Abstand zu
  ihrem Land und 250 m zu ihren Wegen; das Sperrland endet an der Wand.
- Wo zwei Nachbarn denselben Boden haben, steht in der Kulisse nur einer (ein gemeinsames Feld).
- Die **roten Streifen** in Karte und 3D-Ansicht zeigen, wo die *Welten* übereinander liegen (in Khorinis 15,5 ha), nicht,
  was doppelt *gezeichnet* wird. Doppelt gezeichnet waren in Khorinis vor dem Schnitt 0,5 ha (800 Zellen, davon 797
  Sperrland): der Saum, mit dem das Sperrland an das Land der Welt anschließt.

**Was der Schnitt in L'Hiver bringt: wenig, und er öffnet eine Fuge.** Mit 5 m Rand entfernt (1143 Zellen), zeigt das
Spiel an der Nahtstelle einen gezackten Spalt, durch den das Meer zu sehen ist (Bild unten, rechts). Das Sperrland
schloss dort vorher an den Fels der Welt an. Für L'Hiver ist der Schnitt also keine Verbesserung; gedacht ist er für
Nachbarn, die von Hand so gesetzt wurden, dass ihr Land sichtbar durch das der Welt stößt.

**Nicht gebaut:** bei zwei Nachbarn, die einander überdecken, zu wählen, welcher bleibt. Die Zellen gelten für alles
ferne Land an einer Stelle; welcher Nachbar dort gezeichnet wird, entscheidet weiter der Bau der Kulisse.

**Geprüft am 29.12.2026** (`tests/worldedit/cut.txt` im Editor, `tests/worldedit/cut-spiel.txt` im Spiel, je einmal
ohne und mit dem Ausgabeordner als Überlagerung):

| Was | Ergebnis | Beleg |
|---|---|---|
| `U` | 800 Zellen gewählt (0,50 ha), nichts entfernt | Log, Bild |
| `I` viermal, `J` zweimal | 948, 1143, 1458, 1759 Zellen bei 2,5 bis 10 m; zurück auf 1143 bei 5 m | Log |
| entfernen, Strg+Z, Strg+Y | 1143 Zellen entfernt (3000 Dreiecke), 0, wieder 1143; kein Dreieck der Welt | Log (`landinfo`) |
| `U` danach | findet nichts mehr | Log |
| speichern | nur `NEWWORLD.FARLANDS` geschrieben | Log, Datei |
| im Spiel | „0 triangles of the level removed, 1143 cells of the far lands“; an der Stelle (49900, -66300) fehlt der Saum des Sperrlands, dahinter Meer | Log, vier Bildpaare |

Nicht geprüft: ein größerer Rand im Spiel; andere Welten und Mods; ob der Spalt vom Boden aus zu sehen ist (die Bilder
sind von oben aufgenommen); von Hand.

![Im Spiel, links vor und rechts nach dem Schnitt mit 5 m Rand: der Saum des Sperrlands fehlt, das Meer scheint durch](screenshots/welteditor-schnitt.jpg)

## Was nicht geht

- **Skalieren:** Ein Objekt hat im Format der Welt nur Lage und Drehung, keinen Maßstab. Der Knopf „3“ des Gerüsts
  hat deshalb keine Wirkung.
- **Gelände verändern, Portale, Lichtkarten:** Gelände lässt sich nur entfernen und zurückholen, nicht verschieben,
  ergänzen oder umfärben. Eine neue Welt lässt sich nicht anlegen.
- **Ferne Lande ergänzen oder verformen:** nur entfernen, und Nachbarn als Ganzes verschieben und drehen.
- **Lichtkarten und statisches Licht** werden nach dem Verschieben eines Objekts nicht neu berechnet. OpenGothic
  rechnet sein Licht zur Laufzeit; das Originalspiel würde das alte zeigen.
- **Mehrfachauswahl**, Ausrichten am Boden, Raster.
- **Im Editor spielen** und alles, was erst im Spiel entsteht: NPCs, Tagesabläufe, Auslöser in Aktion.
- **Gothic 1:** Die Welt wird immer im Format von Gothic II gelesen und geschrieben.
- Die Ansicht nutzt den Renderer des Spiels mit der `Gothic.ini` im Arbeitsordner des Editors. Beim Start aus dem
  Modstarter oder mit `welteditor.py` ist das eine Kopie der gespielten; beim direkten Start gelten die Voreinstellungen.

## Was ZenKit beim Speichern kann

ZenKit ist die Bibliothek, mit der die Engine die Dateien des Spiels liest; sie schreibt auch die Welt.

- Gelände, BSP-Baum (die räumliche Gliederung der Welt), Portale und Räume, Lichtkarten, Materialien, alle Objekte mit
  allen Eigenschaften und das Wegnetz werden geschrieben und kommen beim erneuten Lesen gleich zurück (geprüft, siehe
  unten).
- Die Datei ist im Format „BINARY“ statt im „BIN_SAFE“ des Originals und dadurch kleiner oder größer als das
  Original; für OpenGothic ist das gleichwertig.
- Beim Lesen der eigenen Datei meldet ZenKit „bytes overflowed in section b020“ (Materialabschnitt des Geländes). Die
  Materialien kommen trotzdem vollständig zurück. Dieselbe Meldung geben die mit ZenKit geschriebenen Welten der
  eigenen Mods.
- Objektklassen, die ZenKit nicht kennt, gehen beim Speichern verloren. Gefunden bisher eine: `oCAIArrow` (die
  Flugsteuerung eines Pfeils) an zwei liegengebliebenen Pfeilen in `VELAYA.ZEN`; die Pfeile selbst bleiben. ZenKit
  meldet solche Fälle beim Lesen („Unknown object type“), der Editor schreibt sie in `log.txt`.
- Werte, die keine Zahlen sind (200 Normalen im Gelände von `VELAYA.ZEN`), bleiben Bit für Bit erhalten.
- Nicht prüfbar ohne das Originalspiel: ob das Original die Datei lädt, und ob es Angaben gibt, die ZenKit schon beim
  Lesen übergeht. ZenKit meldet beim Lesen der Originalwelten nichts Übergangenes.

## Was geprüft ist

Alles von der KI, nichts von einem Menschen.

- **Hin und zurück ohne Fenster** (`WorldEditTests`): Welt lesen, schreiben, lesen, schreiben, lesen. Verglichen werden
  Eckpunkte, Flächen mit Material und Portal-/Raumangaben, Materialien, Lichtkarten samt Bildpunkten, BSP-Knoten,
  Räume, jede geschriebene Eigenschaft jedes Objekts und das Wegnetz. Bestanden für `NEWWORLD.ZEN`, `OLDWORLD.ZEN`,
  `ADDONWORLD.ZEN`, `DRAGONISLAND.ZEN` von Gothic II.

  ```sh
  cmake --build build --target WorldEditTests
  build/opengothic/WorldEditTests "<Gothic>/Data/Worlds.vdf,<Gothic>/Data/Worlds_Addon.vdf" NEWWORLD.ZEN
  build/opengothic/WorldEditTests --diff "<Gothic>/Data/Worlds_Addon.vdf" NEWWORLD.ZEN <Ausgabe>/_work/Data/Worlds/NEWWORLD.ZEN
  ```

  `--diff` listet, was eine bearbeitete Welt vom Original unterscheidet, und prüft, dass Gelände und BSP-Baum gleich
  geblieben sind.
- **Im Editorfenster, geskriptet** (`OG_SPACER_SCRIPT`, siehe unten): Siehe Tabelle im Abschnitt „Prüfläufe“.
- **Nicht geprüft:** die Bedienung mit Maus und Tastatur (Ziehen an den Pfeilen, Tasten, Ziehen aus dem
  Projektbereich, Eigenschaftenfelder). Diese Wege rufen dieselben Befehle auf wie das Skript, die Eingabe selbst hat
  aber niemand ausprobiert.

### Prüfläufe

Am 29.12.2026, je ein Editorfenster auf einer anderen Arbeitsfläche, Befehle aus einem Skript.

| Lauf | Was geschah | Beleg |
|---|---|---|
| Khorinis (Gothic II, `NEWWORLD.ZEN`) bearbeiten | Busch am Stadttor angehoben, gedreht, kopiert; viermal rückgängig (Zahl der Objekte wieder 23288, „ungespeichert“ aus) und wiederholt; neuer Wegpunkt `WP_EDITOR_TEST` mit Weg zu `NW_CITY_ENTRANCE_01`; Freepoint gelöscht und einer neu; Gegenstand angehoben; gespeichert | `--diff` gegen das Original listet genau diese Änderungen, Gelände und BSP-Baum gleich |
| dieselbe Welt im Spiel | neues Spiel mit `-overlay <Ausgabeordner>`, Held auf den neuen Wegpunkt gesetzt | der Wegpunkt wird gefunden, die angehobenen Büsche hängen auf zwei Bildern am Stadttor in der Luft |
| Velaya (Spine 26, `VELAYA.ZEN`) | eingehängt wie vom Modstarter, 25767 Objekte, 3244 Wegpunkte; Freepoint gesetzt, gespeichert | `--diff`: ein Objekt mehr, sonst gleich; Bild unten |
| „Das letzte Schiff“ (eigene Mod) | öffnet `NEWWORLD.ZEN` des Spiels (die Mod bringt keine eigene Welt mit), Freepoint gesetzt, gespeichert | Log des Editors |
| Eingaben | Klick auf Marke wählt den Wegpunkt; Ziehen am Pfeil verschiebt ihn; Taste C setzt und entfernt einen Weg; F und P legen Punkte unter den Mauszeiger; Klick ins Gelände hebt die Auswahl auf; M blendet Marken aus | Log des Editors; die Ereignisse kamen aus dem Skript, nicht von Maus und Tastatur |
| Hin und zurück ohne Fenster | die vier Welten von Gothic II (beide Fassungen von `NEWWORLD.ZEN`), `VELAYA.ZEN`, `EINEWELT.ZEN`, `FB1643.ZEN`, `FB1643_RIM.ZEN` | `WorldEditTests`: ok |

| L'Hiver, Khorinis: ferne Lande im Editor (29.12.2026) | wie vom Modstarter eingehängt, `Gothic.ini` der Mod kopiert: Kulisse (635 599 Dreiecke), Sperrland (83 755 + 169 000), offenes Meer | Log und Bild unten |
| L'Hiver: Gelände entfernen im Editor | Pinsel 40 m auf das Sperrland (734 Zellen, 2934 Dreiecke weg), rückgängig (0), wiederholt; Pinsel 15 m auf die Welt (6 Dreiecke); Klick auf eine ferne Zelle, mit `H` wieder gewählt und zurückgeholt; Kasten (9 Zellen); Ziehen mit dem Pinsel und Tasten `2`, `Esc` über die Behandlung von Maus und Tastatur; gespeichert | Log: Zahlen nach jedem Schritt; geschrieben wurde nur `NEWWORLD.FARLANDS`, keine `.ZEN` |
| dieselbe Welt im Spiel | neues Spiel mit dem Ausgabeordner als Überlagerung, Fotomodus | Log: „6 triangles of the level removed, 743 cells of the far lands“, L'Hiver weiter erkannt; Bilder mit und ohne die Überlagerung unten |
| Dateien der fernen Lande ohne Fenster | `FarLandsTests`, auch mit den drei Welten von L'Hiver und `NEWWORLD.ZEN` des Spiels: Erkennung über drei eigene Stellen, jedes siebte Dreieck entfernt, der Rest unverändert | ok |

Die Befehle der beiden Läufe liegen in `tests/worldedit/land.txt` und `land2.txt`. `land2.txt` lief am 29.12.2026
nach den Läufen der Karte im selben Ausgabeordner, ohne Fehler: Die Welt öffnete sich mit den gespeicherten Stücken
(71 Dreiecke, 1133 Zellen) und drei Nachbarn; „entferntes Gelände zeigen“; „Stück“ auf die fernen Lande wählte 118 753
Zellen (ein ganzes Nachbarland); ein Nachbar um 20 m und 1 Grad versetzt, die fernen Lande neu gebaut, Strg+Z stellte
Lage und „ungespeichert“ zurück; ein weiterer Nachbar hinzugefügt, gespeichert. Beleg ist das Log des Editors.

Offen aus dem gelaufenen Lauf: Nach dem Entfernen eigenen Geländes war das Bild im Editor insgesamt dunkler als
vorher. Ob das am neu gebauten Gelände liegt (Schatten) oder am Wetter der Ansicht, ist nicht geklärt.

Nicht gelaufen: Odyssee, Ahssûn, Archolos; das Entfernen in
Minental und Jharkendar; durch entferntes Gelände gefallen ist niemand (die Kollision entsteht aus demselben Netz wie
das Bild); der Knopf im Modstarter; Ziehen aus dem Projektbereich; Eigenschaftenfelder; Drehen mit
dem Ring; im Spiel geprüft wurde nur Khorinis.

![L'Hiver im Editor: Khorinis mit offenem Meer und dem Sperrland des Minentals (links)](screenshots/welteditor-fernelande.jpg)

![Im Spiel, links ohne und rechts mit den Bearbeitungen: oben ein Loch im Sperrland, unten sechs entfernte Dreiecke der Welt. Die Kamera steht dicht am Fels, die Bilder belegen nur, dass die Stücke fehlen](screenshots/welteditor-gelaende.jpg)

![Velaya im Editor: Khorinis mit Wegpunkten (blau) und Freepoints (grün)](screenshots/welteditor-velaya.jpg)

### Prüfläufe der Karte

Am 29.12.2026 in L'Hiver, Khorinis (`NEWWORLD.ZEN`), eingehängt wie vom Modstarter, eigener Ausgabeordner. Die
Ereignisse kamen aus dem Skript über die Behandlung von Maus und Tastatur, nicht von Maus und Tastatur.

| Lauf | Was geschah | Beleg |
|---|---|---|
| `tests/worldedit/map.txt`: Karte öffnen | Welt 1745 × 2042 Punkte, ferne Lande, Sperrland, 4322 Stücke Wand, 4163 Wege, beide Nachbarn gelesen; 15,5 ha Land doppelt belegt | Log (`mapinfo`), Bild unten |
| Ausschnitt | Mausrad zweimal, Ziehen mit der rechten Taste, Pfeiltaste, „alles zeigen“ | Log: Maßstab und Mitte ändern sich |
| Kasten auf ferne Lande | 607 Zellen gewählt, entfernt (3193 Dreiecke), Strg+Z (0), Strg+Y (607) | Log (`landinfo` nach jedem Schritt) |
| Lasso | Dreieck aus drei Punkten: 526 Zellen gewählt und entfernt | Log |
| Pinsel 30 m auf die Welt | 412 Dreiecke entfernt, Meldung „6 way points stand on removed land“; mit `H` 341 davon wieder gewählt und zurückgeholt | Log, Bild unten. Die zweite Auswahl ist kleiner, weil der Klick bei anderem Maßstab um bis zu einen Bildpunkt daneben lag |
| Klick | ein Dreieck gewählt, zweiter Klick lässt es los | Log |
| Bild schreiben, Ebenen aus/an, speichern | `karte.png` mit 2102 × 3195 Bildpunkten, 1 m je Bildpunkt; geschrieben wurde nur `NEWWORLD.FARLANDS` | Log, Datei |
| Hinfliegen | mittlere Taste: Kamera über der Stelle, Karte zu | Log, Bild der Ansicht |
| `map2.txt`: wieder öffnen | 71 Dreiecke und 1133 Zellen sind wieder entfernt | Log |
| Nachbar ziehen | Minental um 59 m nach Osten und 38 m nach Norden (gefordert 60 und 40, der Rest ist die Rundung auf Bildpunkte bei 3,5 m je Bildpunkt); ferne Lande danach neu gebaut | Log: Lage vorher und nachher |
| Nachbar am Griff drehen | 11,9 Grad (gefordert 12), um die Mitte seines Landes | Log |
| Strg+Z zweimal, Strg+Y | Lage und Winkel wie am Anfang, „ungespeichert“ aus; dann wieder die gezogene Lage | Log |
| Tasten | Pfeil rechts 10 m, mit Umschalt 1 m, `Pos1` mit Umschalt 0,1 Grad und ohne 1 Grad: Winkel 30,1 Grad | Log |
| Klick auf einen anderen Nachbarn, Nachbar hinzufügen, speichern | Jharkendar gewählt; `DRAGONISLAND.ZEN` als dritter Nachbar gelesen und gezeichnet | Log, Bild unten |
| `map3.txt`: wieder öffnen | drei Nachbarn mit den gespeicherten Lagen, dieselben entfernten Stücke | Log |
| ohne Fenster (`LandMapTests`) | Raster, Wasser, senkrechte Flächen, Hin- und Rückrechnung der Lage; für die drei Welten von L'Hiver und Khorinis des Spiels: Wegpunkte liegen auf Land (Khorinis 3656 von 3658, Jharkendar 1513 von 1555), ein weit weggeschobener Nachbar teilt kein Land mehr, entferntes Land fehlt im Raster | ok |

```sh
cmake --build build --target LandMapTests
build/opengothic/LandMapTests NEWWORLD.ZEN karte.ppm "<Gothic>/Data" "<Ordner der Mod>"
```

Nicht gelaufen: die Bedienung von Hand; „Stück“ und `Leertaste` auf der Karte; Zurückholen ferner Zellen auf der
Karte; die Karte in anderen Mods und Welten als Khorinis von L'Hiver (ohne Fenster: auch Minental, Jharkendar und
Khorinis des Spiels); das Spiel mit den auf der Karte verschobenen Nachbarn.

Bekannt: Der Meeresboden außerhalb der Wasserfläche einer Welt wird teils als Land gezeigt (kleine Reste vor
Jharkendar). Tiefer Boden gilt als Land, sobald dort Wegpunkte liegen: Das Tal von Jharkendar liegt bis zu 32 m unter
dem Meeresspiegel der Welt.

![Karte von L'Hiver: Khorinis grün, Sperrland orange mit Wand, Kulisse violett, doppelt belegtes Land gestreift](screenshots/welteditor-karte.jpg)

![Nah: entferntes Land der Welt in der Mitte, Wege, Wand des Sperrlands](screenshots/welteditor-karte-nah.jpg)

![Ein dritter Nachbar mit dem Griff zum Drehen](screenshots/welteditor-karte-nachbar.jpg)

### Skript für Prüfläufe

`OG_SPACER_SCRIPT=<Datei>` lässt den Editor nach dem Laden Zeile für Zeile Befehle ausführen. Mit `OG_TEST_WINDOW=1`
heißt das Fenster „OpenGothic-Test Spacer“.

| Befehl | Wirkung |
|---|---|
| `wait <ms>` | warten |
| `look <Name> [Abstand] [Winkel]` / `cam x y z nick dreh` | Kamera setzen |
| `select <Name>` / `selectat x y z` | Objekt nach Name oder das nächste an einem Ort auswählen |
| `move dx dy dz` / `turn <Grad>` | Auswahl verschieben / um die Hochachse drehen |
| `copy`, `delete`, `connect`, `undo`, `redo`, `save` | wie die Tasten |
| `freepoint <Name> x y z` / `waypoint <Name> x y z` | neuer Punkt an einem Ort |
| `click x y` / `clickon <Name>` | Linksklick an einer Stelle der Ansicht oder auf ein Objekt; ruft die Behandlung der echten Maus auf, ohne den Mauszeiger des Desktops zu bewegen |
| `gizmodrag <Achse 0–2> <Pixel>` | am Pfeil des Verschiebe-Werkzeugs ziehen |
| `mouse x y`, `key F\|P\|C\|M\|1\|2` | Mauszeiger setzen, Taste drücken |
| `info` | Zahl der Objekte, Wegpunkte, Wege und Auswahl ins Log |
| `land on\|off`, `landtool click\|brush\|box\|patch`, `landlayer both\|own\|far`, `landradius <cm>`, `landshow 0\|1` | Geländemodus und seine Schalter |
| `landat x y z [x y z]` | das Werkzeug an einem Ort der Welt, von oben; mit zweitem Ort der Kasten dazwischen |
| `landclick x y`, `landdrag x0 y0 x1 y1`, `landkey <Taste>` | Klick, Ziehen und Tasten des Geländemodus über die Behandlung von Maus und Tastatur |
| `landremove`, `landrestore`, `landclear` | wie `Entf`, `R`, `Esc` |
| `landpick x y` / `landpick x y z`, `landinfo` | was unter einer Stelle liegt; Zahlen der Auswahl, des Entfernten und die Nachbarn ins Log |
| `faradd <WELT.ZEN> x y z Winkel`, `farplace <Nr> dx dy dz dWinkel`, `fardel <Nr>`, `farwait` | Nachbarn setzen, verschieben, wegnehmen; warten, bis die fernen Lande gebaut sind |
| `map on\|off`, `mapview x z <cm je Bildpunkt>`, `mapfit`, `mapwait` | Karte öffnen, Ausschnitt setzen, alles zeigen; warten, bis Nachbarn gelesen und ferne Lande gebaut sind |
| `mapclick x y [right\|mid]`, `mapdrag x0 y0 x1 y1 [right]`, `mapwheel x y <±120>`, `mapmouse x y` | Maus auf der Karte in Bildpunkten, über die Behandlung der echten Maus |
| `mapclickat x z [mid]`, `mapdragat x0 z0 x1 z1`, `maplasso x z x z x z …` | dasselbe an Orten der Welt (cm) |
| `mapgrip <Grad>` | am Griff des gewählten Nachbarn ziehen, gegen den Uhrzeigersinn |
| `mapkey K\|5\|6\|F\|O\|W\|E\|Space\|Left\|Right\|Up\|Down\|7\|8\|9\|0\|PgUp\|PgDn`, `mapkey Shift down\|up` | Tasten der Karte; `Shift down` hält Umschalt für die folgenden Tasten |
| `landtool lasso\|place` | die beiden Werkzeuge, die es nur auf der Karte gibt |
| `mapexport [Datei.png]`, `mapwhat x z`, `mapinfo` | Bild der ganzen Karte schreiben; was an einem Ort liegt und der Stand der Karte ins Log |
| `switch <WELT.ZEN> [save\|discard\|cancel]`, `answer yes\|no\|cancel` | Welt wechseln; ohne das letzte Wort fragt der Editor bei ungespeicherten Änderungen, `answer` beantwortet die offene Frage. Das Skript läuft nach dem Wechsel weiter |
| `worldsbutton`, `worldskey G\|X\|V\|B\|Up\|Down\|Enter\|Esc`, `worldsrow <Anfang der Zeile>`, `worldsonly <Anfang der Zeile>` | Knopf, Tasten und Zeilen der Liste über die Behandlung von Maus und Tastatur |
| `mapdblclickat x z`, `worldsinfo` | Doppelklick an einem Ort der Karte; offene Welt, Liste, Ebenen und „ungespeichert“ ins Log |
| `map3dinfo`, `map3dpick x y`, `map3dwhere <Land> x z`, `map3ddblclick <Land> x z` | 3D-Ansicht: Kamera und Länder ins Log; was unter einem Bildpunkt liegt; wo ein Ort eines Landes gezeichnet ist; Doppelklick dorthin (Land 0 die Welt, 1 das Sperrland, ab 2 die Nachbarn). `mapdrag … mid` dreht |
| `landkey U\|I\|J` | doppeltes fernes Land wählen, Rand größer und kleiner |
| `shot <Datei.png>` | Bild des ganzen Fensters |
| `quit` | beenden |

## Zweite Stufe

Aufwand grob, für eine KI-Sitzung mit Prüfläufen:

| Was | Inhalt | Aufwand |
|---|---|---|
| Bedienung | Mehrfachauswahl, am Boden ausrichten, Raster, Dateidialog, Auswahl hervorheben, Marken hinter Wänden ausblenden | klein, je ein halber Tag |
| Skriptbezug | Wegpunkte und Freepoints zeigen, welche NPCs die Skripte dorthin setzen; fehlende Namen melden; neue Punkte als `Wld_InsertNpc`-Zeile ausgeben | mittel, 1–2 Tage |
| Spielen im Editor | die Welt mit Skripten starten, ohne den Editor zu verlassen | mittel bis groß: der Editor zeichnet heute eine Welt ohne laufendes Spiel |
| Ferne Lande feiner | Wand der Sperre mit entfernen oder zeigen, Schritte beim Verschieben einstellbar, Kreise offener See im Fenster setzen, „Stück“ begrenzen | klein bis mittel |
| Gelände bearbeiten | Flächen verschieben, Material ändern, Meshes einfügen. Danach müssen BSP-Baum, Räume und Portale neu gebaut werden; ZenKit baut keinen BSP-Baum | groß, 1–2 Wochen; der Weg der eigenen Mods (ein Blatt für alles, `eine-welt/werkzeug/merge.cpp`) ginge schneller, verliert aber Innenräume |
| Neue Welt | aus einem Mesh (`.3DS`/glTF) eine Welt mit Material, BSP und leerem Wegnetz erzeugen | mittel, 2–4 Tage, auf demselben Weg wie die eigenen Mods |
| Licht | Lichtkarten und statisches Licht neu rechnen, damit die Welt auch im Original stimmt | groß, nur nötig für das Originalspiel |
| Gothic 1 | Welten von Gothic 1 lesen und schreiben | klein für das Format, ungeprüft |
