# Ladezeiten

Stand 30.12.2026, Zweig `loadfast` (löst `loadtime` vom 26.12. ab). 🤖 AI-written. Gemessen in Testfenstern mit
geskripteter Kamera, von keinem Menschen gespielt oder geprüft.

## Zeiten im Log

Jeder Ladeabschnitt schreibt `load: <Abschnitt> <ms> ms`. `request-to-ready` ist die Zeit vom Laden-Befehl bis zum
fertigen Spiel. `first-frame` und `first-4-frames` zählen danach bis zum ersten und vierten Bild und nennen in Klammern
die Anteile (Spiellogik, Zeichnen, Abschicken). Abschnitte mit `-parallel` laufen nebeneinander, ihre Zeiten addieren
sich nicht. Die Speicher-Zeiten (`[SaveLoad] ...`) erscheinen weiter nur, wenn im Arbeitsordner eine Datei
`profile-save-load` liegt.

Szenendateien (`OG_PHOTO`, `common/ui/photoshoot.h`) kennen dafür zwei neue Befehle: `load <Spielstand>` lädt nach dem
letzten Bild einen weiteren Spielstand und nimmt die Bilder erneut auf, `setting <Abschnitt> <Name> <Zahl>` stellt eine
Einstellung um wie das Menü.

## Geändert

- **Ferne Länder früher und nur einmal je Welt.** Ihr Bau beginnt vor allem anderen der Welt statt nach der
  Landschaft. Was gebaut wurde, bleibt für den nächsten Spielstand derselben Welt im Speicher, solange die
  vorbereitete Welt selbst bleibt (`[ENGINE] worldCacheMiB`); das sind 30 bis 60 MB, die in dessen Grenze nicht
  mitzählen. Vorher wartete jedes Laden 0,5 bis 2 s darauf, auch das Neuladen nach einem Tod.
- **Strahlenbaum der Landschaft nur bei Bedarf.** Ihn liest allein `[ENGINE] giMethod=4` („Microrendering“); das
  Software-Raytracing, das ihn auch läse, ist im Programm fest abgeschaltet (`doSoftwareRT`). Die verfolgten Schatten
  (RTSM), die übrigen GI-Verfahren, das Himmelslicht und die Fenster lesen ihn nicht. Ist beim Laden `giMethod=4` oder
  `-gi 4` gesetzt, entsteht er wie bisher beim Laden, jetzt neben dem Packen. Sonst behält die Landschaft nur Ecken
  und Indizes, und der Baum entsteht neben dem Spiel, sobald auf Microrendering umgeschaltet wird (Velaya: 0,7 s); bis
  er fertig ist, fehlt dessen indirektes Licht. Dasselbe gilt für eine Landschaft, die der Editor neu baut.
- **Die vorbereitete Welt ist kleiner.** Ohne den Baum fehlen Velaya 34 MB und Archolos 134 MB. Archolos passt damit
  in die 512 MiB von `worldCacheMiB` und wird beim zweiten Spielstand nicht mehr neu gepackt. Der Abstand zur Grenze
  ist klein (534 von 537 MB).
- **Dreiecksgruppen der Landschaft auf mehreren Kernen** (bis zu 8), je Material unabhängig, in gleicher Reihenfolge
  zusammengesetzt.
- **Rand des Gebirges und Geometrie des Himmelslichts neben dem Packen** statt danach.
- **Raytracing-Strukturen der Landschaft einmal statt zweimal.**

## Gemessen

Ryzen 9 9950X3D, RTX 5070 Ti, 3440 x 1384 im Fenster, `RelWithDebInfo`, Einstellungen und Spielstände des Spielers als
Kopie. Zeit vom Laden-Befehl bis zum fertigen Spiel (`request-to-ready`), jeweils der zweite von zwei Programmläufen;
die Spielstände einer Zeilengruppe wurden in einem Lauf nacheinander geladen. Der Shader-Speicher des Treibers war
gefüllt (siehe unten). „Vorher“ ist `mods` (614b489f) mit denselben Zeitmessern.

| Szene | vorher | nachher |
|---|---|---|
| Velaya, erster Spielstand nach dem Start | 3,0 s | 1,5 s |
| Velaya, zweiter Spielstand derselben Welt | 1,2 s | 0,45 s |
| Gothic II Khorinis, erster Spielstand | 2,4 s | 1,4 s |
| Khorinis, zweiter Spielstand | 1,1 s | 0,45 s |
| Khorinis nach Minental (Spielstand der anderen Welt) | 1,1 s | 0,9 s |
| Minental zurück nach Khorinis | 2,3 s | 1,3 s |
| Archolos, erster Spielstand | 5,9 s | 2,9 s |
| Archolos, zweiter Spielstand | 6,4 s | 1,9 s |
| L'Hiver Khorinis, erster Spielstand | 4,4 s | 3,2 s |
| L'Hiver, zweiter Spielstand | 3,1 s | 1,1 s |
| L'Hiver nach Minental | 3,0 s | 2,8 s |
| L'Hiver zurück nach Khorinis | 4,1 s | 3,1 s |

Der Weltwechsel ist als Laden eines Spielstands der anderen Welt gemessen, nicht als Gang durch das Tor; beide bauen
die Welt auf demselben Weg. Velaya und Archolos haben nur Spielstände einer Welt.

Wohin die Zeit vorher ging (Velaya, erster Spielstand, 3,0 s): Landschaft packen 1,15 s, darin der Gebirgsrand mit
0,35 s und der Strahlenbaum; Warten auf die fernen Länder 0,65 s; Texturen und Raytracing-Strukturen der Landschaft
0,3 s; Objekte der Welt 0,3 s; Zustand aus dem Spielstand 0,3 s. Beim zweiten Spielstand derselben Welt waren die
fernen Länder 0,76 von 1,24 s. Archolos packte die Landschaft bei jedem Laden neu (3,4 s), weil die vorbereitete Welt
mit 668 MB über der Grenze lag.

Was bleibt (nachher, erster Spielstand): in L'Hiver die fernen Länder mit 1,9 von 3,2 s, in Khorinis mit 0,5 von
1,4 s; in Archolos die Objekte (0,7 s) und ihr Zustand (0,8 s).

## Geprüft

- Bilder aus derselben Kamera vor und nach der Änderung, drei Ansichten je Spielstand in allen zwölf Szenen: mittlere
  Abweichung 0,02 bis 1,4 von 255. Zwei Ladevorgänge desselben Programms weichen um 0,6 bis 0,9 ab (Wolken, Wasser,
  Figuren). Drei Bilder in L'Hiver wichen stärker ab: zwei um 4 (der Held schwimmt im Meer, die Wellen stehen
  anders), eines um 4,6 (gleiche Felswand, anders beschattet; Ursache nicht geklärt, vermutlich Wolkenschatten).
- Ohne verfolgte Schatten (`-rtsm 0`), Velaya: 0,1 bis 0,8.
- Microrendering, Velaya: Baum beim Laden gebaut gegen vorher 0,1 bis 0,5; während des Spiels eingeschaltet gegen
  beim Laden gebaut 0,1 bis 0,4. Zum Vergleich: Microrendering gegen das Sondengitter 6.
- Speichern und denselben Stand laden: Velaya und Archolos, ohne Fehler im Log.
- Der Editor (`Spacer`) wurde nur übersetzt, nicht gestartet. Das Entfernen von Land im Editor ist nicht geprüft.
- Die Daten der Landschaft waren auf dem Zweig `loadtime` mit demselben Code byte-gleich zu vorher (Prüfsumme über
  Ecken, Indizes, Gruppen, Baum und Teilnetze); hier nur über die Bilder geprüft.

## Der Shader-Speicher des Treibers

Der größte Posten eines Spielstarts liegt außerhalb des Ladens. Das erste Bild nach dem ersten Laden übersetzt die
Zeichenprogramme (Pipelines) aller Materialien, und der NVIDIA-Treiber hebt das Ergebnis auf. Velaya, erster
Spielstand:

| Speicher des Treibers | Laden | erstes Bild |
|---|---|---|
| gefüllt | 1,5 s (vorher 3,0 s) | 0,25 s |
| leer oder ohne Wirkung | 5 bis 7,5 s | 7 bis 14 s |

Auf dem Messrechner hatte der Speicher am üblichen Ort (`~/.nv/GLCache`) keine Wirkung: fünf Läufe desselben
Programms blieben gleich langsam, ebenso ein Lauf des eingefrorenen Baus des Spielers (erstes Bild 7 s). Mit einem eigenen Ordner
(`__GL_SHADER_DISK_CACHE_PATH=<Ordner>`) und auch mit einer Kopie von `~/.nv/GLCache` dort war der zweite Lauf
schnell. Die Ursache ist nicht geklärt. Eine größere Grenze (`__GL_SHADER_DISK_CACHE_SIZE`) half am üblichen Ort
nicht. Jeder neue Bau des Programms füllt den Speicher neu.

## Nicht gemacht

- **Ferne Länder auf der Platte aufheben.** Spart beim ersten Laden und beim Weltwechsel bis 1,9 s (L'Hiver) und
  0,5 s (Khorinis); braucht einen Schlüssel über die Dateien aller Nachbarwelten und 30 bis 60 MB je Welt.
- **Suche nach den Wünschen der Aufträge** (`[PATCHES] questReady`): der erste Schritt nach jedem Laden durchsucht die
  Skripte, in Archolos 1,1 s, in denen das Bild steht (`first-frame` 1,3 s statt 0,2 s). Ließe sich in das Laden
  ziehen.
- **Abbau der alten Welt** läuft vor dem Laden im Hauptfaden: Archolos 0,7 s, L'Hiver 0,35 s, sonst 0,1 s.
- **Texturen der Landschaft** nacheinander statt nebeneinander: 0,25 s beim ersten Laden von Velaya.
- **Eigener Pipeline-Speicher** des Spiels (in Tempest), der einen neuen Bau des Programms übersteht: 7 bis 14 s beim
  ersten Start nach jedem Bau.
- Vom Zweig `loadtime` nicht übernommen: der Baum erst beim nächsten Laden nach dem Umschalten (er entsteht jetzt
  sofort neben dem Spiel) und das Merkmal `rayTree` der vorbereiteten Welt (nicht mehr nötig).

## Eigener Shader-Zwischenspeicher (Starter)

Beide Mod-Starter geben dem Spiel und dem Editor einen Ordner `shadercache` im Arbeitsordner
(`__GL_SHADER_DISK_CACHE_PATH`), weil der Speicher des NVIDIA-Treibers unter `~/.nv/GLCache` für das Spiel nicht
wirkte (Ursache unbekannt). Eine selbst gesetzte Variable bleibt. Der erste Start füllt den Ordner und ist noch
langsam, ab dem zweiten entfällt das lange erste Bild. Von Conrad so gewählt (30.12.). **Nicht im Spiel getestet.**
Ein direkter Start des Programms ohne Starter hat den Ordner nicht.
