# Welteditor (Spacer)

Status: 🤖 KI-geschrieben. Gebaut, mit geskripteten Läufen im Editorfenster und ohne Fenster geprüft (Abschnitt
„Was geprüft ist“). **Von keinem Menschen getestet**, insbesondere nicht mit Maus und Tastatur bedient.

Der Editor öffnet eine Welt (`.ZEN`) des Spiels oder einer Mod, zeigt sie mit dem Renderer des Spiels und lässt Objekte
(„Vobs“: alles, was in einer Welt steht und nicht zum Gelände gehört) und Wegpunkte bearbeiten. Er baut auf dem
Editor-Gerüst `spacer/` von OpenGothic auf (Oberfläche, Objektbaum, Eigenschaften, Verschieben und Drehen stammen von
dort). Dieser Zweig ergänzt: Start unter Linux, Speichern, Kopieren, Wegnetz, Marken für unsichtbare Objekte.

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

## Wohin gespeichert wird

**Nie in das Spiel und nie in die Mod.** Strg+S schreibt in den Ausgabeordner, bei `welteditor.py` ist das
`<Arbeitsordner>/welteditor/<Schlüssel>/overlay/`:

- `_work/Data/Worlds/<WELT>.ZEN`: die Welt als lose Datei, zum Weiterverarbeiten mit eigenen Werkzeugen.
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

## Was nicht geht

- **Skalieren:** Ein Objekt hat im Format der Welt nur Lage und Drehung, keinen Maßstab. Der Knopf „3“ des Gerüsts
  hat deshalb keine Wirkung.
- **Gelände, Portale, Lichtkarten:** werden gezeigt und unverändert mitgespeichert, aber nicht bearbeitet. Eine neue
  Welt lässt sich nicht anlegen.
- **Lichtkarten und statisches Licht** werden nach dem Verschieben eines Objekts nicht neu berechnet. OpenGothic
  rechnet sein Licht zur Laufzeit; das Originalspiel würde das alte zeigen.
- **Mehrfachauswahl**, Ausrichten am Boden, Raster.
- **Im Editor spielen** und alles, was erst im Spiel entsteht: NPCs, Tagesabläufe, Auslöser in Aktion.
- **Gothic 1:** Die Welt wird immer im Format von Gothic II gelesen und geschrieben.
- Die Ansicht nutzt den Renderer des Spiels mit dessen Voreinstellungen, nicht mit den Einstellungen aus der
  `Gothic.ini` einer Mod.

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

Nicht gelaufen: Odyssee, L'Hiver, Ahssûn, Archolos; Ziehen aus dem Projektbereich; Eigenschaftenfelder; Drehen mit
dem Ring; im Spiel geprüft wurde nur Khorinis.

![Velaya im Editor: Khorinis mit Wegpunkten (blau) und Freepoints (grün)](screenshots/welteditor-velaya.jpg)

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
| `shot <Datei.png>` | Bild des ganzen Fensters |
| `quit` | beenden |

## Zweite Stufe

Aufwand grob, für eine KI-Sitzung mit Prüfläufen:

| Was | Inhalt | Aufwand |
|---|---|---|
| Bedienung | Mehrfachauswahl, am Boden ausrichten, Raster, Dateidialog, Auswahl hervorheben, Marken hinter Wänden ausblenden | klein, je ein halber Tag |
| Skriptbezug | Wegpunkte und Freepoints zeigen, welche NPCs die Skripte dorthin setzen; fehlende Namen melden; neue Punkte als `Wld_InsertNpc`-Zeile ausgeben | mittel, 1–2 Tage |
| Spielen im Editor | die Welt mit Skripten starten, ohne den Editor zu verlassen | mittel bis groß: der Editor zeichnet heute eine Welt ohne laufendes Spiel |
| Gelände bearbeiten | Flächen verschieben, Material ändern, Meshes einfügen. Danach müssen BSP-Baum, Räume und Portale neu gebaut werden; ZenKit baut keinen BSP-Baum | groß, 1–2 Wochen; der Weg der eigenen Mods (ein Blatt für alles, `eine-welt/werkzeug/merge.cpp`) ginge schneller, verliert aber Innenräume |
| Neue Welt | aus einem Mesh (`.3DS`/glTF) eine Welt mit Material, BSP und leerem Wegnetz erzeugen | mittel, 2–4 Tage, auf demselben Weg wie die eigenen Mods |
| Licht | Lichtkarten und statisches Licht neu rechnen, damit die Welt auch im Original stimmt | groß, nur nötig für das Originalspiel |
| Gothic 1 | Welten von Gothic 1 lesen und schreiben | klein für das Format, ungeprüft |
