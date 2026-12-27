# Ältere Rechner: Speicher und Bildzeit (Zweig `lowend`) 🤖

Status: 🤖 KI-geschrieben. Gemessen am 27.12.2026 auf einer RTX 5070 Ti (16 GB, Treiber 620.85.02), Ryzen 9 9950X3D,
62 GB RAM, in skriptgesteuerten Läufen. **Auf keiner älteren Grafikkarte gemessen, von keinem Menschen gespielt.**
Was eine schwächere Karte betrifft, ist nachgestellt oder geschätzt und so bezeichnet.

## Ergebnis

Der Speicher schließt ältere Rechner nicht aus. Mit allen Effekten belegt das Spiel bei 3440x1440 rund 1,9 GB
Grafikspeicher und 2,2 bis 3,2 GB Arbeitsspeicher, ohne Raytracing bei 1920x1080 rund 1,0 bis 1,3 GB Grafikspeicher.
Eine Karte mit 6 GB ist davon weit entfernt; eng wird es erst bei 2 GB oder mit Texturpaketen.

Was ältere Karten bremst, ist die Bildzeit. Dafür wählt das Spiel jetzt beim Start Vorgaben nach der Grafikkarte, ohne
eine Einstellung aus der `Gothic.ini` zu überschreiben. Daneben gibt es nach dem Laden 160 bis 480 MB Arbeitsspeicher
an das System zurück.

Nebenbefund für die große Karte: In der großen Welt der Odyssee kostet der nachgezeichnete Sonnenschatten 6 von 11 ms
je Bild. Siehe [Sonnenschatten in der großen Welt](#sonnenschatten-in-der-großen-welt).

## Begriffe

- **Grafikspeicher (VRAM):** Speicher auf der Grafikkarte. „Laut Treiber“ ist der Wert von `nvidia-smi` für den
  Spielprozess. „Eigene Blöcke“ ist, was die Engine selbst anfordert; der Treiber braucht 300 bis 500 MB dazu.
- **RSS:** der Teil des Arbeitsspeichers, den der Prozess gerade wirklich belegt.
- **RTSM:** Sonnenschatten, die ein Compute-Shader nachzeichnet (Vorgabe auf Karten mit Raytracing). Ohne Raytracing
  nimmt die Engine Schatten-Maps.
- **BLAS/TLAS:** die Strukturen, in denen die Grafikkarte Strahlen gegen die Welt prüft.
- **Stufe:** *Niedrig*, *Mittel*, *Hoch* aus [comfort.md](comfort.md#qualitätsstufen).
- **„ohne RT“:** nachgestellt mit `-rt 0 -rtsm 0 -ms 0`, also ein anderer Codepfad auf derselben Karte.

## Gemessen: Überblick

Stand `mods` (9ad34897), je ein Lauf, Kamera steht am Speicherpunkt, Werte nach 55 s (Odyssee 75 s). „Deine“ ist die
`Gothic.ini` des jeweiligen Spiels. Khorinis ist der Spielstand „wasser“, Odyssee der Spielstand „testodysse“ in der
großen Welt (`MODNEWWORLD.ZEN`). „3440“ ist ein Fenster von 3440x1384. GPU-Zeit ohne VSync.

| Lauf | VRAM laut Treiber | eigene Blöcke | RAM (RSS) | GPU je Bild |
|---|---|---|---|---|
| Khorinis, 3440, deine | 1867 MB | 1399 MB | 2198 MB | 7,4 ms |
| Khorinis, 1920, deine | 1684 MB | 1160 MB | 2152 MB | 4,6 ms |
| Khorinis, 1920, Hoch ohne RT | 1272 MB | 796 MB | 1971 MB | 3,3 ms |
| Khorinis, 1920, Mittel ohne RT | 1022 MB | 773 MB | 2148 MB | 2,7 ms |
| Khorinis, 1920, Niedrig ohne RT | 965 MB | 717 MB | 2098 MB | 2,2 ms |
| Odyssee, 3440, deine | 1848 MB | 1507 MB | 2980 MB | 11,8 ms |
| Odyssee, 1920, deine | 1568 MB | 1268 MB | 2987 MB | 10,6 ms |
| Odyssee, 1920, Hoch ohne RT | 1131 MB | 881 MB | 2784 MB | 2,7 ms |
| Odyssee, 1920, Mittel ohne RT | 1108 MB | 858 MB | 2893 MB | 2,2 ms |
| Odyssee, 1920, Niedrig ohne RT | 1052 MB | 802 MB | 3099 MB | 1,5 ms |

- Der Wert laut Treiber schwankt von Lauf zu Lauf um rund 130 MB: Die Engine fordert Speicher in Blöcken von 128 MB an.
- Der Arbeitsspeicher hängt kaum von Auflösung und Stufe ab. Er gehört der Welt, den Skripten und der Musik.
- Die Zeile „Niedrig“ der Odyssee lief mit der Messung des Arbeitsspeichers; die kostet selbst etwas Speicher.

## Grafikspeicher nach Verwendung (gemessen)

Belegter Speicher in den eigenen Blöcken, in MB. Zuordnung über die Aufrufstelle jeder Anforderung ab 128 KB;
kleinere Stücke sind nach ihrer Art zugeschlagen (Texturen, Netze).

| Verwendung | Khorinis 3440 deine | Khorinis 1920 deine | Khorinis 1920 Niedrig ohne RT | Odyssee 3440 deine | Odyssee 1920 deine | Odyssee 1920 Niedrig ohne RT |
|---|---|---|---|---|---|---|
| Weltgeometrie und Objekte | 136 | 136 | 153 | 220 | 220 | 238 |
| Texturen | 143 | 143 | 143 | 220 | 220 | 220 |
| Raytracing-Strukturen (BLAS/TLAS) | 115 | 115 | 0 | 183 | 183 | 0 |
| Schatten | 178 | 125 | 54 | 179 | 126 | 54 |
| Bildpuffer (G-Buffer, Tiefe, SMAA, SSAO) | 174 | 80 | 73 | 173 | 80 | 72 |
| Indirektes Licht (GI) | 156 | 150 | 0 | 156 | 150 | 0 |
| Himmel, Wolken, Nebel | 75 | 35 | 5 | 75 | 35 | 5 |
| Wiesen | 67 | 67 | 67 | 67 | 67 | 67 |
| Bloom | 64 | 30 | 0 | 64 | 30 | 0 |
| Ferne Lande | 48 | 37 | 37 | 58 | 48 | 48 |
| Karten der Welt (Dächer, Küste) | 11 | 11 | 11 | 19 | 19 | 19 |
| **Summe** | **1166** | **930** | **543** | **1413** | **1177** | **723** |

- Was mit der Welt wächst (Geometrie, Texturen, Raytracing-Strukturen), macht in der Odyssee 620 MB aus, in Khorinis
  390 MB. Alles andere hängt an Auflösung und Effekten.
- Im Schatten stecken 64 MB fester Arbeitspuffer für RTSM und bei 3440 weitere 93 MB für die Lampenschatten.
- Die Wiesen kosten bei deinen Reglern 67 MB, unabhängig von der Stufe. Ihre Vorgabe ist aus (`grassDensity=0`).
- Eine frische Installation (fast leere `Gothic.ini`) belegt in Khorinis bei 1920 mit RT 721 MB, laut Treiber 1061 MB.

## Arbeitsspeicher nach Verwendung (gemessen)

Belegter Heap in MB. Zuordnung über die Aufrufstelle jeder Anforderung ab 16 KB, mit einem vorgeladenen Zähler
(`tools/lowend-measure/memtrack.c`). Kleinere Stücke sind nicht zugeordnet.

| Verwendung | Khorinis, deine | Odyssee, deine |
|---|---|---|
| Kleine Blöcke unter 16 KB (nicht zugeordnet) | 327 | 496 |
| Frei, aber vom Programm gehalten | 281 | 408 |
| Musik (Instrumente als Samples) | 149 | 207 |
| Skripte (Daedalus-VM, Speicher der Mod) | 26 | 156 |
| Level: gepacktes Netz für die Grafikkarte | 85 | 145 |
| Level: Objekte und Karten (Dächer, Wiesen, Küste, Fenster, Karte) | 70 | 110 |
| Level: Kollision | 60 | 107 |
| Level: Rohnetz der Welt | 84 | 94 |
| Partikel | 93 | 1 |
| Animationen | 40 | 76 |
| Treiber und Bibliotheken | 65 | 66 |
| Zeichenlisten der Objekte | 40 | 58 |
| Shader und Pipelines | 43 | 43 |
| Wiesen | 33 | 33 |
| Ton, Sonstiges | 26 | 29 |
| **Summe Heap** | **1423** | **2032** |
| Prozess gesamt (RSS) | 2319 | 3182 |
| davon Dateien (Spielarchive, Programm) | 741 | 1049 |
| davon mit dem Grafiktreiber geteilt | 242 | 274 |

- „Frei, aber gehalten“ zählt nur den Hauptbereich von glibc. Die Bereiche der Ladethreads kommen dazu.
- Der Anteil „Dateien“ sind eingeblendete Spielarchive. Das System kann ihn bei Knappheit ohne Auslagern freigeben.
- Das Rohnetz bleibt nur, wenn `realWindows=1` mit `realWindowsMode=1` gesetzt ist, wie bei dir.
- Die 93 MB Partikel gehören zu der Wasserszene mit deinen Effekten; mit *Niedrig* sind es 0.

## Bildzeit nach Abschnitt (gemessen)

Teuerste GPU-Abschnitte in ms je Bild, deine Einstellungen, ohne VSync. Alle Schalter einzeln stehen in
[performance.md](performance.md); hier kommt nur die große Welt dazu.

| Abschnitt | Khorinis 3440 | Khorinis 1920 | Odyssee 3440 | Odyssee 1920 |
|---|---|---|---|---|
| Sonnenschatten (RTSM) | 0,55 | 0,46 | 5,98 | 6,32 |
| Lampenschatten (RTSM-omni mit Weichzeichner) | 0,32 | 0,38 | 1,67 | 1,78 |
| Spiegelungen | 1,60 | 0,74 | 0,41 | 0,15 |
| Wasser | 1,19 | 0,57 | 0,32 | 0,13 |
| 3D-Wolken | 0,58 | 0,37 | 0,78 | 0,42 |
| Tiefe Wolken und Bodennebel | 0,38 | 0,16 | 0,31 | 0,15 |
| G-Buffer | 0,15 | – | 0,35 | 0,25 |
| Ferne Lande | – | 0,13 | 0,25 | 0,19 |
| **Summe aller Abschnitte** | **7,4** | **4,6** | **11,8** | **10,6** |

„–“ heißt: nicht unter den zwölf teuersten.

### Sonnenschatten in der großen Welt

Drei Läufe in der Odyssee mit deinen Einstellungen, GPU-Zeit je Bild:

| Sonnenschatten | 1920 | 3440 |
|---|---|---|
| RTSM mit 2 km Reichweite (Stand `mods`) | 10,6 ms | 11,8 ms |
| RTSM mit 256 m Reichweite (Stand vor `99031506`, nur für diesen Versuch gebaut) | 6,9 ms | 9,7 ms |
| Schatten-Maps (`-rtsm 0`) | 2,8 ms | 4,8 ms |

- Gesichert: Die größere Reichweite kostet in dieser Szene 3,7 ms (1920) und 2,1 ms (3440). Schatten-Maps sparen 7 bis
  8 ms.
- Die Zeit hängt kaum an der Auflösung, also an der Menge der Geometrie, nicht an den Pixeln.
- Bei 60 Bildern je Sekunde stehen 16,7 ms zur Verfügung. 11,8 ms lassen auf der RTX 5070 Ti wenig Luft.
- Nicht geprüft: andere Tageszeiten, andere Orte der Welt, wie die Schatten-Maps dort aussehen.

## Was eine ältere Karte bekommt

### Nachgestellt

`OG_SIM_HARDWARE` lässt die Engine eine andere Karte annehmen, etwa `vram=6144,ram=16000,rt=0`. Sie rechnet weiter auf
der RTX 5070 Ti. Frische `Gothic.ini`, 1920x1080:

| Angenommen | Klasse | Khorinis: VRAM laut Treiber, RSS, GPU | Odyssee: VRAM laut Treiber, RSS, GPU |
|---|---|---|---|
| RTX 5070 Ti (echt) | hoch | 1061 MB, 1624 MB, 2,1 ms | – |
| 6 GB ohne RT-Hardware (wie GTX 1660) | mittel | 782 MB, 1573 MB, 1,4 ms | 985 MB, 2225 MB, 1,3 ms |
| 2 GB ohne RT-Hardware, 8 GB RAM | niedrig | 768 MB, 1565 MB, 1,0 ms | 971 MB, 2091 MB, 1,0 ms |

- Die Zeile mit 2 GB in Khorinis lief mit der Messung des Arbeitsspeichers.
- Die GPU-Zeiten gelten für die RTX 5070 Ti. Sie zeigen nur das Verhältnis der Pfade.

### Geschätzt

- Eine GTX 1660 rechnet grob ein Fünftel bis ein Siebtel so schnell wie die RTX 5070 Ti. Das ist eine Annahme ohne
  Quelle und ohne Messung.
- Daraus folgt für 1920x1080 ohne RT: *Niedrig* etwa 8 bis 15 ms, *Mittel* 11 bis 19 ms, *Hoch* 14 bis 23 ms je Bild.
  60 Bilder je Sekunde wären mit *Niedrig* oder *Mittel* und `renderScale` 75 % erreichbar.
- Der Speicher reicht auf 6 GB in jedem gemessenen Fall, mit mehr als 4 GB Abstand.

### Nicht nachstellbar

- Wie schnell eine ältere Karte wirklich ist, und ob ihr Treiber dieselben Pfade ohne Fehler nimmt.
- Was geschieht, wenn der Grafikspeicher wirklich ausgeht (Ausweichen in den Arbeitsspeicher, Absturz).
- Knapper Arbeitsspeicher mit Auslagern auf die Platte.
- Texturpakete mit 2048er oder 4096er Texturen und Normalmaps. Es war keines geladen.
- Ob GeForce-GTX-Karten mit aktuellem Treiber Raytracing anbieten. Nutzerberichte widersprechen sich (Quellen unten).

## Was gebaut wurde

### Vorgaben nach der Grafikkarte

Beim Start liest das Spiel die Größe des Grafikspeichers (Vulkan, `vkGetPhysicalDeviceMemoryProperties`) und des
Arbeitsspeichers und schreibt sie ins Log (`Hardware: ...`). Daraus folgen **nur Vorgaben**: Ein Wert, der in der
`Gothic.ini` steht, gilt weiter. Die Modstarter schreiben die Schlüssel der Stufen erst, wenn dort eine Stufe gewählt
wurde; bis dahin greifen die Vorgaben.

| Karte | Klasse | Vorgaben |
|---|---|---|
| integrierte Grafik, oder unter 3,5 GB | niedrig | Stufe *Niedrig* |
| ohne Raytracing-Hardware, oder unter 7 GB | mittel | wie bisher (die Vorgaben entsprechen etwa *Mittel*) |
| sonst | hoch | wie bisher |

- **Ohne Raytracing-Hardware** sind Strahlen aus, und der Sonnenschatten kommt aus Schatten-Maps. Als solche Hardware
  gilt eine eigenständige Karte, die Strahlen anbietet und keine GeForce GTX ist. `-rt 1` und `-rtsm 1` schalten beides
  wieder ein.
- **Geändert für integrierte Grafik mit Raytracing** (etwa neuere Radeon- und Arc-Chips): Dort waren Strahlen bisher
  an, jetzt sind sie aus. Nicht auf solcher Hardware geprüft.
- **Texturgrenze:** siehe unten.
- **Arbeitsspeicher unter 9 GB:** `[ENGINE] worldCacheMiB` ist 0. Die vorbereitete Welt bleibt dann nicht für ein
  erneutes Laden im Speicher.
- Android behält seine eigenen Vorgaben. Unter macOS und DirectX 12 ist die Größe des Grafikspeichers unbekannt; dann
  ändert sich nichts.
- ⚙️ `LowEndTests` prüft die Einteilung an neun Karten.

### `[ENGINE] textureMaxSize`

Texturen mit einer längeren Seite laden ohne ihre feinsten Stufen. Die Datei wird dafür nicht entpackt; es fehlen nur
die ersten Mip-Stufen. Vorgabe: 512 unter 2,5 GB Grafikspeicher, 1024 unter 3,5 GB, 2048 unter 7 GB, sonst 0 (keine
Grenze).

- Gilt für DDS in DXT1/3/5 und ATI1/2 mit Mip-Stufen, also für die Texturen des Spiels und für Normalmaps in BC5.
- Gilt nicht für Bilder ohne Mip-Stufen (Oberfläche, Schrift), für PNG und für DDS mit DX10-Kopf.
- Wirkt beim Laden. Eine Änderung braucht einen Neustart.
- Gemessen in der Odyssee (1920, deine Einstellungen): 1177 MB ohne Grenze, 1123 MB mit 512, 1029 MB mit 256.
- Die Spiele selbst haben fast nur Texturen bis 512. Der Schalter ist für Texturpakete gedacht; mit einem solchen
  ist er nicht gemessen.
- ⚙️ `LowEndTests` prüft das Kürzen an acht Fällen.

![Stadttor von Khorinis: links ohne Grenze, rechts mit textureMaxSize=256](screenshots/lowend-texture-limit.jpg)

Links ohne Grenze, rechts `textureMaxSize=256` (stärker als jede Vorgabe, damit man es sieht). Ausschnitt aus zwei
Läufen mit geführter Kamera.

### Speicher nach dem Laden zurückgeben

- Am Ende des Ladens und 20 s danach gibt das Spiel freien Heap an das System zurück (`malloc_trim`, nur glibc).
  Gemessen: 89 bis 144 MB beim ersten Mal, 112 bis 232 MB beim zweiten; das zweite Mal dauert 4 bis 8 ms.
- Das geschieht auch nach jedem Speichern. Ob die Millisekunden dort als Ruckler auffallen, ist nicht geprüft.
- Die fernen Lande halten die vorbereitete Welt nicht mehr fest, wenn sie gebaut sind. Erst damit wirkt
  `worldCacheMiB=0`: Der Heap sinkt in Khorinis um 208 MB (gepacktes Netz, Rohnetz, Objekte).
- Folge mit `worldCacheMiB=0`: Ein Spielstand derselben Welt bereitet die Welt neu vor (Sekunden). Ändert man danach
  die Detailstufe der fernen Lande, gilt sie erst nach dem nächsten Laden.

### Vorher und nachher (gemessen)

RSS nach 55 s (Odyssee 75 s), 1920x1080, je ein Lauf:

| Lauf | vorher | nachher | Unterschied |
|---|---|---|---|
| Khorinis, frische `Gothic.ini` | 1797 MB | 1624 MB | −173 MB |
| Khorinis, deine | 2152 MB | 1949 MB | −203 MB |
| Khorinis, deine, `worldCacheMiB=0` | 2163 MB | 1922 MB | −241 MB |
| Odyssee, deine | 2987 MB | 2754 MB | −233 MB |
| Odyssee, deine, 8 GB RAM angenommen | 2987 MB | 2504 MB | −483 MB |

Auf der RTX 5070 Ti bleibt sonst alles gleich: derselbe Renderpfad im Log, derselbe belegte Grafikspeicher (721 MB mit
frischer `Gothic.ini`, 930 MB mit deiner), dieselbe GPU-Zeit (2,06 gegen 2,05 ms; 4,58 gegen 4,56 ms). Bilder vorher
gegen nachher wurden nicht verglichen.

## Zur Idee mit dem Nachladen

Gemeint war: nur im Speicher halten, was gerade gebraucht wird, wie ein Sprachmodell, das Teile im RAM lässt.

- Für den Grafikspeicher lohnt das hier nicht. Nachladbar wären Texturen, Netze und Raytracing-Strukturen, zusammen
  390 bis 620 MB. Der Rest hängt an Auflösung und Effekten und sinkt über die Stufen.
- Für den Arbeitsspeicher gibt es Kandidaten: Musik (149 bis 207 MB), Animationen (40 bis 76 MB), die Reste der
  Ladezeit. Sie stehen unten.
- Was mit der Größe der Welt wächst, lädt die Engine schon nach Entfernung nach (Bewuchs, Raytracing-Liste, ferne
  Figuren), siehe [seamless-world.md](seamless-world.md).

## Was sich als Nächstes lohnt

| Arbeit | Gewinn | Aufwand | Risiko |
|---|---|---|---|
| Reichweite des RTSM-Sonnenschattens einstellbar machen oder an die Welt koppeln | 2 bis 4 ms in der großen Welt (gemessen) | klein: eine Konstante in Shader und Kamera | mittel: ferne Schatten fehlen wieder bei tiefer Sonne |
| Schattenverfahren im Menü wählbar machen | 7 bis 8 ms in der großen Welt (gemessen) | klein bis mittel | klein |
| Auf dem Rechner mit der GTX 1660 messen: Log (`Hardware:`, `Render path:`, `Status:`) nach fünf Minuten Spiel | ersetzt alle Schätzungen oben | 10 Minuten | keines |
| Musik: Instrumente unbenutzter Bänder freigeben | 100 bis 150 MB RAM (geschätzt aus 149 bis 207 MB) | mittel, in `lib/dmusic` | mittel: Knackser beim Wechsel der Musik |
| Speicherblöcke der Engine für Uploads verkleinern (128 MB je Block, nach dem Laden fast leer) | 130 bis 270 MB RAM (gemessen als mit dem Treiber geteilt) | mittel, in `lib/Tempest` | mittel: betrifft jede Zuweisung |
| Weniger glibc-Bereiche beim Laden (`M_ARENA_MAX`) | bis 280 bis 410 MB frei gehaltener Heap (obere Grenze) | klein | klein bis mittel: Laden kann langsamer werden |
| Animationen erst beim ersten Abspielen laden und unbenutzte freigeben | 40 bis 76 MB RAM | mittel | mittel: Ruckler beim ersten Abspielen |
| Bloom und Lampenschatten in kleineren Formaten | 30 bis 60 MB VRAM bei 3440 | klein | Bild ändert sich, braucht Bildvergleich |
| Texturen nach Entfernung nachladen (Mip-Stufen) | höchstens 143 bis 220 MB VRAM, mit Texturpaketen mehr | groß: Texturen sind in der Engine unveränderlich | hoch |
| Starter fragt die Engine nach der Klasse und schlägt die Stufe vor | Bedienung | mittel | klein |

## Wie gemessen wurde

- Messfassung: `tools/lowend-measure/tempest-measure.patch` in `lib/Tempest` (nicht eingecheckt, nicht für `mods`). Sie
  zählt jede Speicheranforderung der Engine nach Art und merkt sich ab 128 KB den Aufrufweg, schaltet VSync ab und
  öffnet das Fenster in der verlangten Größe.
- Arbeitsspeicher: `memtrack.c` wird vorgeladen und merkt sich jede Anforderung ab 16 KB mit Aufrufweg.
- `run.py` startet einen Lauf mit einer Kopie von `Gothic.ini` und Spielstand, wartet, solange ein anderes Spiel
  läuft, und liest `nvidia-smi` und `/proc/<pid>/status`. `ana.py`, `cats.py` und `hcats.py` bilden die Tabellen.
- GPU-Zeit: Median der Zehn-Sekunden-Mittel aus `log.txt` (`Frame timings`), ohne das erste.
- Ein Lauf je Feld. Unterschiede unter etwa 0,15 ms und unter etwa 130 MB Grafikspeicher laut Treiber sind Rauschen.
- Die Kamera steht. Was beim Reisen durch die Welt dazukommt, ist nicht gemessen; Texturen gibt die Engine bis zum
  Wechsel der Mod nicht wieder frei.
- Rohdaten (Logs, Speicherabzüge, Ini-Kopien, Bilder): `~/Games/opengothic/lowend-shots/`.

## Nicht geprüft

- Jede andere Grafikkarte, Windows, Android, macOS. Der Zweig ist nur unter Linux gebaut.
- Vulkan-Validierung: Auf diesem Rechner sind keine Validierungsschichten installiert.
- Die Stufe *Niedrig* als Vorgabe im Menü angesehen: nein. Nur das Log und der Speicher belegen, dass sie greift.
- Langes Spielen, Weltwechsel, Speichern unter Last.

## Quellen

- [vkGetPhysicalDeviceMemoryProperties](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceMemoryProperties.html):
  Größe der Speicherbereiche einer Karte. Die Seite wurde für diesen Bericht nicht erneut gelesen.
- `malloc_trim(3)`, Handbuch von glibc: gibt freien Heap an das System zurück. Nicht erneut gelesen.
- Zu Raytracing auf GTX-Karten, nur Suchzusammenfassung gelesen, die Berichte widersprechen sich:
  [NVIDIA-Forum, GTX 1660 Ti](https://forums.developer.nvidia.com/t/combining-vulkan-extensions-from-different-drivers-on-gtx-1660ti/316169),
  [NVIDIA-Forum, Karten ohne RT-Kerne](https://forums.developer.nvidia.com/t/support-of-vk-khr-ray-query-on-devices-without-rt-cores/161570).
