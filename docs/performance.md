# Leistung je Effekt (Zweig `mods`, 6bb189e8)

Gemessen am 24.12.2026 auf RTX 5070 Ti, Treiber 620.85.02, Ryzen 9 9950X3D. Alles zu älteren Grafikkarten ist
**nachgestellt oder geschätzt**, nicht auf solcher Hardware gemessen.

## Ergebnis

Mit deinen Einstellungen braucht die Grafikkarte 2,5 bis 5,4 ms je Bild bei 3440x1440. Für 60 Bilder je Sekunde
stehen 16,7 ms zur Verfügung. Auf dieser Karte ist keine Optimierung nötig.

Für ältere Karten sind die größten Hebel: Auflösung, 3D-Wolken, indirektes Licht (GI) und die Schatten der Lampen
bei Nacht. Dafür gibt es jetzt die [Qualitätsstufen](#qualitätsstufen-).

Was Grafik- und Arbeitsspeicher belegt und welche Vorgaben das Spiel nach der Grafikkarte wählt, steht in
[performance-lowend.md](performance-lowend.md).

## Grundlast (ms je Bild, Mittel aus drei Läufen)

„Deine“ = `Gothic.ini` von Velaya. „Standard“ = Vorgaben der Engine (fast leere `Gothic.ini`).

| Szene | 3440, deine | 1920, deine | 3440, Standard | CPU Hauptthread (3440) | VRAM (3440) |
|---|---|---|---|---|---|
| Khorinis, oberes Viertel, Mittag | 3,9 | 2,5 | 2,7 | 1,5 | 1,4 GB |
| dieselbe Stelle, Regennacht | 5,4 | 3,3 | 3,9 | 1,9 | 1,4 GB |
| Hafen | 3,5 | 1,9 | – | 1,3 | 1,4 GB |
| Wald (Trollgebiet) | 2,5 | 1,4 | 2,1 | 0,9 | 1,4 GB |
| Meer und Himmel (Odyssee, Strand) | 3,8 | 2,0 | 2,2 | 1,8 | 1,8 GB |
| Velaya, Dorf | 4,8 | 2,7 | 2,7 | 1,5 | 2,1 GB |
| Odyssee, Vorraum der Krypta | 2,8 | 1,6 | – | 1,8 | 1,8 GB |

- Das Fenster ließ sich nur 3440x1384 groß öffnen. „3440“ meint diese Größe.
- Die CPU-Zeit ist die Summe aus Simulation, Animation, Kamera, Oberfläche, Aufzeichnen und Abschicken. Die
  Odyssee braucht allein für die Simulation etwa 0,8 ms.
- Streuung der drei Läufe: höchstens 0,2 ms bei der GPU. Ausnahme ist die Regennacht bei 1920 (3,0 bis 3,5 ms).

## Teuerste GPU-Abschnitte (3440, deine Einstellungen)

| Abschnitt | ms | wo am teuersten |
|---|---|---|
| 3D-Wolken (Marsch und Auflösen) | 0,1 – 1,25 | Velaya, Meer |
| Sonnenschatten (RTSM, Raytracing in Compute-Shadern) | 0,2 – 0,9 | Regennacht |
| Lampenschatten (RTSM-omni mit Weichzeichner) | 0,1 – 1,15 | Regennacht |
| GI (indirektes Licht) | 0,2 – 0,8 | Velaya |
| SSAO mit Hochskalieren | 0,15 – 0,3 | überall ähnlich |
| Regen, Nässe, Nasseffekte-Spiegelung | 0,36 | Regennacht |
| Tiefe Wolken und Bodennebel | 0 – 0,4 | Regennacht |
| Tonemapping mit SMAA | 0,13 – 0,2 | überall |
| Bloom | 0,13 | überall |
| Sonnenstrahlen | 0,1 – 0,15 | Meer |

## Ein Schalter nach dem anderen (3440, Änderung der GPU-Zeit gegen deine Einstellungen)

Je ein Lauf pro Szene. Unterschiede unter etwa 0,15 ms sind Rauschen, in der Regennacht unter etwa 0,4 ms.

| Änderung | ms | Anteil | sichtbarer Verlust (Einschätzung) |
|---|---|---|---|
| Renderauflösung 75 % (`-scale 75`) | −0,8 bis −1,0 | −26 bis −33 % | etwas unschärfer |
| Renderauflösung 50 % | −1,4 bis −1,8 | −46 bis −56 % | deutlich |
| FSR bei 67 % (`-taa 1 -scale 67`) | −0,5 bis −0,8 | −20 % | gering, nicht angesehen |
| 3D-Wolken aus | −0,5 bis −1,15 (Wald −0,1) | bis −24 % | deutlich, Himmel wird flach |
| Lampen- und Fackellicht 0 %, Regennacht | −1,0 | −19 % | groß, so nicht empfohlen |
| GI aus | −0,4 bis −0,8 | −10 bis −19 % | mittel |
| Schatten-Maps 2048 statt RTSM (`-rtsm 0 -rtshadows 0`) | −0,1 bis −1,1 | −5 bis −20 % | am Tag kaum, in verkleinerten Bildern verglichen |
| Schatten-Maps 1024 | −0,2 bis −0,8 | −8 bis −15 % | etwas gröbere Schatten |
| Schatten-Maps mit Hardware-Sonnenschatten (`-rtsm 0`) | −0,8 bis +0,4 | szenenabhängig | – |
| SSAO aus | −0,2 bis −0,3 | −5 bis −9 % | mittel |
| SSAO in voller Auflösung | +0,5 bis +0,7 | +13 bis +28 % | nicht empfohlen |
| Sonnenstrahlen aus | −0,2 bis −0,3 | −5 bis −9 % | gering bis mittel |
| Sonnenstrahlen Schrittweite 2 statt 1 | 0 | 0 | kein Gewinn |
| Tiefe Wolken und Bodennebel aus | 0 (Tag, Stadt) bis −0,35 | bis −7 % | mittel |
| Tiefenunschärfe an | +0,15 bis +0,33 | +6 bis +8 % | – |
| Bloom aus | −0,1 | bis −5 % | gering |
| SMAA aus (`-aa 0`) | −0,1 | bis −5 % | Treppenkanten |
| Wasser (Wellen, Schaum, Küste) aus | höchstens −0,1 | – | groß für kleinen Gewinn |
| Spiegelungen aus | höchstens −0,15 | – | groß für kleinen Gewinn |
| Normalmaps und Relief aus | 0 bis −0,2 | bis −7 % | mittel |
| Hitzeflimmern aus | 0,03 | – | – |
| Echte Fenster und Räume an (`realWindows=1`) | 0 bis +0,26 | bis +7 % | Gewinn an Bild |
| Sichtweite 300 oder 100 statt 500 | GPU 0, CPU −0,1 bis −0,4 | – | in den Vergleichsbildern keiner |
| Bewegungs-Extras aus (`smoothAnims`, `footIk` usw.) | GPU 0, CPU −0,15 bis −0,3 | – | mittel |

Bei 1920x1080 nachgemessen (Stadt, Regennacht, Velaya): 3D-Wolken aus −0,2 bis −0,7 ms, GI aus −0,2 bis −0,4 ms,
SSAO aus −0,1 bis −0,4 ms, Sonnenstrahlen aus −0,1 bis −0,4 ms, Schatten-Maps −0,4 bis −0,9 ms (−14 bis −28 %).

GI-Verfahren im Vergleich zu deinem (`giMethod=4`): 1 (Probes) kostet 0,4 bis 0,5 ms mehr, 3 (DDGI) gleich viel oder
bis 0,2 ms weniger, 2 stürzte damals ab.

Nicht einzeln gemessen: Wolkenschatten (kein eigener Schalter), Mesh-Shader allein, die Fensterhallen der
Odyssee-Krypta (kein Wegpunkt führte hinein; `docs/windows.md` nennt dort 0,9 ms).

## Was eine Karte ohne Hardware-Raytracing bekommt

Nachgestellt mit `-rt 0 -rtsm 0 -ms 0`. Die Pfade folgen aus Code und Log:

- Sonnenschatten aus Schatten-Maps statt aus RTSM.
- GI 1 bis 3 sind aus. Nur GI 4 läuft, es kostet 0,2 bis 0,4 ms bei 1920 auf der 5070 Ti.
- Wasserspiegelung aus dem Bildschirminhalt statt per Raytracing.
- Lampenlicht ohne Raytracing-Schatten.
- Keine echten Räume hinter Fenstern (`realRooms` braucht Raytracing).
- Keine Mesh-Shader.

Eine ältere Karte **mit** Raytracing (etwa RTX 20xx) nimmt dieselben Pfade wie deine.

## Qualitätsstufen 🤖

*Niedrig*, *Mittel* und *Hoch* stehen in den Mod-Optionen und in beiden Modstartern; die Schlüssel stehen in
[comfort.md](comfort.md#qualitätsstufen). Neu gemessen am 25.12.2026 mit den Kernel-Optimierungen (Code `865dcc80` plus
Messfassung), RTX 5070 Ti, je ein Lauf pro Feld, sechs Szenen (Stadt, Regennacht, Hafen, Wald, Odyssee-Strand,
Velaya). Grundlage war Velayas `Gothic.ini` mit den Schlüsseln der Stufe; „ohne RT“ ist mit `-rt 0 -rtsm 0 -ms 0`
nachgestellt.

GPU-Zeit je Bild in ms, Mittel über die sechs Szenen (in Klammern kleinste und größte Szene):

| Stufe | 3440, RT | 1920, RT | 3440, ohne RT | 1920, ohne RT |
|---|---|---|---|---|
| Hoch | 3,71 (2,49–5,14) | 2,18 (1,37–3,30) | 3,27 (2,41–4,08) | 1,86 (1,35–2,31) |
| Mittel | 2,69 (2,03–3,64) | 1,54 (1,10–2,13) | 2,37 (1,91–2,89) | 1,37 (1,11–1,63) |
| Niedrig | 1,84 (1,20–2,38) | 1,10 (0,71–1,55) | 1,60 (1,21–1,86) | 1,00 (0,80–1,13) |

- Gegenüber *Hoch* spart *Mittel* 26 bis 29 % und *Niedrig* 46 bis 51 % GPU-Zeit.
- CPU-Zeit des Hauptthreads bei 3440 mit RT: 1,4 ms, 1,1 ms, 0,75 ms.
- VRAM bei 3440 mit RT: 1,4 bis 2,2 GB (Hoch), 1,2 bis 1,9 GB (Mittel), 1,1 bis 1,7 GB (Niedrig).
- „3440“ ist wie oben ein Fenster von 3440x1384.
- Sonnenschatten: Die Stufen wählen kein Schattenverfahren. Mit RT bleibt RTSM, ohne RT sind es Schatten-Maps mit 2048.
- Ein Lauf je Feld: Unterschiede unter etwa 0,15 ms (Regennacht 0,4 ms) sind Rauschen.
- Auf älteren Grafikkarten nicht gemessen. Wie die Stufen aussehen, hat noch kein Mensch beurteilt.
- `cloudsSkipHidden` ist in keiner Stufe: *Mittel* und *Niedrig* haben keine 3D-Wolken, *Hoch* lässt es unberührt.

## Fehler, die bei der Messung auffielen

Beide sind behoben.

1. **Ohne Raytracing keine Sonnenschatten**, wenn `[ENGINE] shadowMapResolution` fehlte. Die Engine nimmt dann jetzt
   2048; die Läufe ohne RT oben belegen das im Log.
2. **`giMethod=2` beendete das Spiel** (`Dispatch compute is not allowed in render pass`). Bei Verfahren 2 schloss vor
   `prepareSurfels` niemand den Render-Pass des vorigen Schritts; mit 3D-Wolken blieb der der Wolken offen. 🤖 Danach
   liefen Stadt, Wald und die Krypta mit `giMethod=2`.
   - Offen: In der Krypta ist das Bild mit Verfahren 2 fast schwarz, die Figur fehlt. Mit 0 und 4 ist der Raum
     sichtbar. Das ist nur in dieser einen Szene verglichen.

## Empfohlene Arbeiten

| Arbeit | erwarteter Gewinn | Grundlage |
|---|---|---|
| Schattenverfahren im Menü wählbar machen | 5 bis 20 % (3440), 14 bis 28 % (1920) auf RT-Karten | gemessen |
| Schattenwerfende Lampen nach Abstand oder Zahl begrenzen | nachts bis etwa 0,5 ms | geschätzt; der Abschnitt kostet 1,15 ms |
| Weniger Schritte im Wolkenmarsch als Zwischenstufe | 0,2 bis 0,5 ms bei freiem Himmel | geschätzt; der Marsch kostet bis 1,2 ms |
| GI nur jedes zweite Bild aktualisieren | 0,1 bis 0,3 ms | geschätzt, Bildwirkung offen |
| Auf die GPU blockierend warten statt in einer Schleife | ein CPU-Kern weniger belegt, wenn die GPU bremst | gemessen: Threadzeit = Bildzeit bei 0,5 bis 1,9 ms Arbeit |

## Wie gemessen wurde

- Messfassung auf dem Zweig `perf` (`~/src/OpenGothic-clouds`): VSync aus, feste Fenstergröße, Sprung zum
  Wegpunkt, 15 s Vorlauf (Regen 30 s), dann 600 Bilder mit GPU-Zeit je Abschnitt und CPU-Zeiten. Die GPU lief dabei
  bei rund 2,8 GHz und 99 % Last. Die Spiellogik ist unverändert.
- GPU-Zeit: Median der Summe aller Abschnitte je Bild. Einzelne Abschnitte: Mittelwert.
- VRAM: Wert von `nvidia-smi` für den Spielprozess.
- Mit VSync, also im normalen Spiel, taktet die Karte herunter. Die Millisekunden in `log.txt` sind dann höher als
  hier.
- Skripte, Messfassung und die Zahlen aller Läufe: `tools/perf/` auf dem Zweig `perf`.

## Kernel-Optimierungen (Zweig `kernels`) 🤖

Gemessen am 24.12.2026 auf derselben RTX 5070 Ti, alt und neu abwechselnd, je drei Läufe, sechs Szenen (Stadt,
Regennacht, Hafen, Wald, Velaya, Odyssee-Strand). Auf älteren Grafikkarten ist nichts davon gemessen.

GPU-Zeit je Bild in ms, Mittel über die sechs Szenen:

| | 1920, RT | 3440, RT | 1920, ohne RT | 3440, ohne RT |
|---|---|---|---|---|
| Summe vorher | 2,47 | 4,28 | 2,17 | 3,82 |
| Summe nachher | 2,32 | 4,01 | 2,00 | 3,45 |
| Summe nachher mit `cloudsSkipHidden=1` | 2,23 | 3,77 | – | – |
| 3D-Wolken vorher / nachher | 0,41 / 0,36 | 0,73 / 0,62 | 0,41 / 0,35 | 0,73 / 0,60 |
| 3D-Wolken mit `cloudsSkipHidden=1` | 0,27 | 0,42 | – | – |
| `GI-Alloc` vorher / nachher | 0,21 / 0,09 | 0,36 / 0,16 | 0,21 / 0,09 | 0,37 / 0,16 |

- **GI:** Die Anfrage der Probes schreibt ein Bit nur noch, wenn es fehlt, und liest die Normale erst, wenn sie
  gebraucht wird. Vorher führte jedes Pixel ein `atomicOr` auf wenigen Wörtern aus.
- **3D-Wolken:** Oberhalb der höchsten möglichen Wolke eines Orts wird das Wolkenfeld nicht mehr berechnet. Das
  Rauschen für Blitze läuft nur noch bei Blitzen.
- **CPU:** Wartet die CPU auf die Grafikkarte, schläft sie im Treiber (`vkWaitForFences` mit 1 ms Zeitlimit) statt in
  einer Schleife zu fragen. Hauptthread bei 3440 mit RT: vorher 4,3 ms, nachher 2,8 ms CPU-Zeit je Bild.

### `[PATCHES] cloudsSkipHidden` (aus)

Mit `1` wird hinter Land und Häusern nur jede 16. Kachel je Bild berechnet. Ohne den Schlüssel ist es aus, weil sich
das Bild ändert:

- Bei stehender Kamera weicht der Himmel auf bis zu 27 % der Pixel ab, fast immer um 1 bis 2 von 255 Stufen.
- Himmel, den die Bewegung aufdeckt, beginnt mit einem älteren Bild und pendelt sich über einige Bilder ein.
- Geprüft nur an Standbildern und an Bildern aus einer gestellten Drehung. Niemand hat es in Bewegung angesehen.

### Verworfen

- **Lampenschatten:** Abbruch, sobald alle Strahlen einer Kachel verdeckt sind. Kein messbarer Gewinn.

### Nicht geprüft

- Sturmwolken mit Amboss, Aprilschauer mit Blitz, Kämpfe und Zauber, Höhlen und Innenräume bei Nacht.
- Android, Windows, andere Grafikkarten. Nichts davon hat ein Mensch gespielt.

### Quellen

- [vkWaitForFences](https://docs.vulkan.org/refpages/latest/refpages/source/vkWaitForFences.html): Warten mit Zeitlimit.
- [AMD RDNA Performance Guide](https://gpuopen.com/learn/rdna-performance-guide/): Gruppengrößen, Barrieren.
- [NVIDIA Vulkan Dos and Don'ts](https://developer.nvidia.com/blog/vulkan-dos-donts/): Barrieren.
- [ROCm, Atomic operations: histogram](https://rocm.docs.amd.com/projects/HIP/en/latest/tutorial/programming-patterns/atomic_operations_histogram.html):
  viele Atomics auf wenigen Adressen werden nacheinander ausgeführt (nur die Suchzusammenfassung gelesen).

## Zweite Runde (Zweig `kernels2`) 🤖

Gemessen am 25.12.2026 auf derselben RTX 5070 Ti (Treiber 620.85.02, Ryzen 9 9950X3D), alt und neu abwechselnd, je drei
Läufe, 1920x1080 und 3440x1440 (Fenster 3440x1384). Auf älteren Grafikkarten ist nichts davon gemessen.

### Ergebnis

Die zweite Runde bringt wenig: ohne neue Einstellung bleibt die GPU-Zeit gleich, nur die CPU spart rund 0,2 ms je Bild.
Mit dem neuen Schalter `cloudsCoarse` (grobe Wolkenschritte) sinkt die GPU-Zeit um 0,1 ms (1920) bis 0,16 ms (3440).

| Änderung | Gewinn | Bild |
|---|---|---|
| Lampenschatten entfallen, wenn keine Lichtkugel den Sichtkegel berührt | 0,15 ms GPU (3440) und 0,11 ms (1920) im Wald, sonst 0 | gleich |
| Sichtweite der Partikel einmal je Schritt statt je Quelle aus der Ini lesen | CPU: Aufzeichnen 0,19 bis 0,21 ms weniger | gleich |
| Bilder abgeschalteter Effekte freigeben | rund 130 MB Grafikspeicher nach dem Abschalten im Spiel | gleich |
| `[PATCHES] cloudsCoarse=1` (Vorgabe 0) | Wolkenmarsch 0,32 → 0,23 ms (1920), 0,55 → 0,40 ms (3440) | **ändert sich** |
| Hitzeflimmern auf Android abschaltbar | nicht gemessen (kein Gerät) | Vorgabe unverändert |

Summe je Bild in ms, Mittel über die Szenen (mit RT sieben, ohne RT vier):

| | 1920, RT | 3440, RT | 1920, ohne RT | 3440, ohne RT |
|---|---|---|---|---|
| GPU vorher | 2,33 | 4,00 | 2,00 | 3,50 |
| GPU nachher, `cloudsCoarse=0` | 2,34 | 4,03 | 2,00 | 3,54 |
| GPU nachher, `cloudsCoarse=1` | 2,25 | 3,87 | 1,92 | 3,38 |
| CPU Hauptthread vorher | 2,48 | 3,39 | 2,07 | 2,99 |
| CPU Hauptthread nachher | 2,41 | 3,23 | 2,04 | 2,82 |

- Die „nachher“-Läufe enthielten noch die zwei unten verworfenen Schattenänderungen. Beide messen null.
- Die Unterschiede von +0,01 bis +0,04 ms bei `cloudsCoarse=0` liegen in der Streuung (siehe unten).
- Die Szenen: Stadt bei Nacht, Regennacht, Stadt am Mittag, Hafen, Odyssee-Strand, Wald, Velaya. Ohne RT: Stadt,
  Regennacht, Wald, Velaya.

### Wie gemessen wurde

Anders als in der ersten Runde, nach der Durchsicht vom 25.12.:

- Eine eingefrorene Kopie der `Gothic.ini` für alle Läufe, bei den Ergebnissen abgelegt.
- Fester Zeitschritt von 16 ms. Die Spiellogik läuft damit in **jedem** Bild; CPU-Zeiten gelten je Logikschritt.
- 1200 Bilder Vorlauf (Regen 2000), dann 3000 Bilder, also 48 s Spielzeit statt 1,5 bis 3 s.
- Rohdaten, Ini, Logs, Skripte, Bilder und Differenzbilder: `~/Games/opengothic/kernels2-shots/`.
- Ein Analyseskript lief einmal während der Messung. Die betroffenen Läufe wurden gelöscht und wiederholt.

Streuung: Die Regennacht und die Stadt bei Nacht haben zwei Zustände, in jeder Programmfassung: Der Sonnenschatten
(RTSM) braucht 0,56 oder 0,95 ms (3440, Regen). Ihre Summen streuen dadurch um bis zu 0,8 ms.

### Die Änderungen

- **Lampenschatten:** Die CPU macht denselben Sichtkegeltest wie `rtsm_cull_lights.comp`, mit 1 % Sicherheit. Fällt er
  für alle Lichter aus, entfällt der ganze Durchgang und die Beleuchtung nimmt das schwarze Ersatzbild. In Städten ist
  immer eine Lampe im Sichtkegel; dort ändert sich nichts.
- **Halbe Auflösung für Lampenschatten** wurde nicht gebaut: Der Raster-Durchgang rechnet auch die Beleuchtung je Pixel
  (Normalmap, Abfall mit der Entfernung). In halber Auflösung wäre das sichtbar.
- **Partikel:** `PfxObjects::range()` suchte `drawDistance` je Quelle und Bild als Text in den Ini-Dateien.
- **Bildspeicher:** Figuren hinter Fenstern (4 Bilder), Hitzeflimmern, Bodennebel und Sonnenstrahlen geben ihre Bilder
  zurück, wenn der Schalter aus ist. Was nur gerade nicht im Bild ist, bleibt, damit nicht ständig neu angelegt wird.
  AMD rät, Zuweisungen möglichst statisch zu halten; hier passiert es nur beim Umschalten. Gemessen mit
  `realWindows=realRooms=1`, Effekte im laufenden Spiel abgeschaltet, zwei Wiederholungen: 1465–1483 MB gegen
  1334–1352 MB Prozessspeicher.

### `[PATCHES] cloudsCoarse` (aus)

Nach zwei leeren Proben geht der Marsch in doppelten Schritten weiter. Trifft er eine Wolke, holt er die ausgelassene
Probe nach. Das Verfahren stammt aus Schneider und Vos (Folien 77 bis 80). Anders als dort bleiben die Proben auf den
Plätzen des feinen Marschs, es werden nur welche ausgelassen.

- Gewinn je Szene bei 3440: 0,09 ms (Regennacht) bis 0,29 ms (Velaya); im Wald ohne freien Himmel 0.
- Bild: Schleier, die dünner als zwei Schritte sind, werden schwächer. In Velaya und am Odyssee-Strand weichen 2,3 bis
  3,6 % der Pixel ab (höchstens 45 von 255 bei 1920 in Velaya). Ohne Schalter liegt alles in der Streuung von Lauf zu
  Lauf.
- Geprüft an Standbildern und an Bildern aus einer gestellten Drehung. Niemand hat es in Bewegung angesehen.

### Bildvergleich

Jede Szene, beide Größen, mit und ohne RT, Bild 1400 (Regen 2200) bei festem Zeitschritt, vorher gegen nachher; dazu vier
Szenen mit drehender Kamera. Dasselbe Programm zweimal ergibt selbst Abweichungen (Wolken in Velaya und am Strand, bis
2 % der Pixel). Wo nachher stärker abwich, wurden je drei Läufe alt und neu gegeneinander gehalten: Alt gegen neu
streut wie alt gegen alt.

### Verworfen

- **Lampenschatten, Dreiecke früher aussortieren** (hinter dem fernsten Pixel oder neben allen Strahlen einer Gruppe):
  Mittel über drei Szenen ohne Lampensprung 0,209 gegen 0,210 ms.
- **Sonnenschatten, Kantentest je Dreieck** in Binning und Raster (ein Teil des Trennachsentests, Akenine-Möller 2001,
  doi:10.1080/10867651.2001.10487535): 0,522 gegen 0,523 ms (3440), 0,338 gegen 0,331 ms (1920).
- Beide Patches liegen unter `kernels2-shots/dropped/`.

### Offen

Nicht angefasst, mit den Anteilen aus einem ersten Profil bei 3440 (anderes Messverfahren, nur zur Rangfolge):
Sonnenschatten-Raster und -Binning (bis 0,54 und 0,24 ms), Lampenschatten-Raster und Weichzeichner (0,34 und 0,18 ms),
Bodennebel in der Regennacht (0,35 ms), SSAO (0,2 bis 0,27 ms), Nässe-Spiegelung (0,2 ms), Fensterlicht (0,19 ms),
Sonnenstrahlen und Dunst (je rund 0,1 ms), Spiegelungen am Strand (0,23 ms). Ebenso Gruppengrößen, Subgroup-Befehle,
16 Bit, die übrige CPU-Arbeit und der Speicher der Normalmaps.

### Nicht geprüft

- Vulkan-Validierung: auf diesem Rechner sind keine Validierungsschichten installiert.
- Android, Windows, andere Grafikkarten. „Ohne RT“ ist nur ein anderer Codepfad auf derselben Karte.
- Niemand hat die Änderungen gespielt.

### Quellen

- A. Schneider, N. Vos, [The Real-time Volumetric Cloudscapes of Horizon: Zero Dawn](https://www.advances.realtimerendering.com/s2015/The%20Real-time%20Volumetric%20Cloudscapes%20of%20Horizon%20-%20Zero%20Dawn%20-%20ARTR.pdf),
  SIGGRAPH 2015.
- T. Akenine-Möller, „Fast 3D Triangle-Box Overlap Testing“, Journal of Graphics Tools 6(1), 29–33, 2001,
  doi:10.1080/10867651.2001.10487535 (bibliografische Angaben bei Crossref geprüft).
- [AMD RDNA Performance Guide](https://gpuopen.com/learn/rdna-performance-guide/): statische Zuweisungen.

## Schatten in der Ferne (`lampShadowRange`, `sunShadowRange`) 🤖

Gemessen am 30.12.2026 auf der RTX 5070 Ti, Fenster 3440x1384, Treiber 620.340.128. Nur mit Software-Raytracing-Schatten
(RTSM, `-rtsm`), dem Weg, den Archolos und Velaya hier nehmen. Kein Mensch hat es gespielt.

### Ergebnis

Bei weiter Sicht auf viele Lampen kostete ein Bild 42 ms (Nacht) und 83 ms (Abend), jetzt 9 und 15 ms. Die Lichter
selbst reichen so weit wie vorher; gespart wird an den Schatten ferner Lampen und an den Sonnenschatten ferner kleiner
Dinge. In der Nähe ändert sich nichts, auch nicht an der Rechenzeit.

### Was sich ändert

- **`[PATCHES] lampShadowRange`** (Meter ab der Kamera, Vorgabe 60, 0 schaltet ab): Lampen, Fackeln und Feuer, die näher
  sind, werfen Schatten wie bisher. Fernere leuchten nur noch. Zwischen 60 und 75 m (ein Viertel der Weite) geht das
  eine stufenlos in das andere über.
- Ein fernes Licht ohne Schatten scheint durch Wände. Zwei Regeln halten das klein:
  - Ein Licht, um das sich das Level schließt (Zimmer, Höhle), gibt nur Orten unter einem Dach etwas. Die Straße vor
    dem Haus bleibt dunkel; die Fenster leuchten weiter von selbst (`realWindows`).
  - Flächen, die vom Licht weg zeigen, bekommen nichts, auch nicht den Anteil ohne Schatten (`FillLight`).
- Ob ein Licht „innen“ ist, prüfen neun Strahlen gegen das Level-Mesh: einer nach oben, acht schräg aufwärts ringsum.
  Höchstens einer darf ins Freie gehen. Das läuft einmal je Licht, 48 Lichter je Bild, und erneut, wenn ein Licht sich
  mehr als 2 m bewegt hat. Die Sektoren des Levels (`World::roomAt`) taugen dafür nicht: in Velaya standen Laternen auf
  dem Marktplatz in einem Sektor.
- **`[PATCHES] sunShadowRange`** (Meter, Vorgabe 300, 0 schaltet ab): Gegenstände, die weiter weg sind, werfen keinen
  Sonnen- oder Mondschatten mehr. Das Level-Mesh (Land, Berge, eingebaute Häuser und Bäume) wirft seinen immer. Ein
  Gegenstand mit Radius *r* über 2 m bleibt bis zur Weite mal *r*/2 m, ein Baum von 7 m Radius also bis 1050 m. Was
  wegfällt, ist damit im Bild höchstens etwa 16 Pixel groß (bei 3440x1440).
- Der Weichzeichner der Lampenschatten war schon auf Kacheln mit Schattenkante beschränkt. Ferne Lichter haben keine
  Kante mehr, also arbeitet er dort nicht. Eigener Code war dafür nicht nötig.
- Ein dritter Bereich „nur noch Leuchtpunkt“ wurde nicht gebaut: Licht ohne Schatten kostet so wenig, dass es bis zur
  Sichtweite bleiben kann.
- Beide Schlüssel stehen in den Mod-Optionen unter *Bild und Leistung → Schatten in der Ferne* und in beiden
  Modstartern. Qualitätsstufen: *Niedrig* 30 und 100 m, *Mittel* und *Hoch* 60 und 300 m.

### Messung

GPU-Zeit je Bild in ms, Mittel über 540 Bilder, Kamera und Tageszeit des Spielstands, deine `Gothic.ini` von Archolos
(`drawDistance=600`, `lampReach=200`, `windowRange=300`). „Vorher“ ist das Programm vom Stand `62b4f22f`.

| Szene | Summe vorher | Summe nachher | Lampenschatten vorher → nachher | Sonnen-/Mondschatten vorher → nachher |
|---|---|---|---|---|
| Archolos, Nacht, Blick vom Berg über die Insel (dein Schnellspeicherstand) | 42,4 | 9,3 | 30,3 → 1,6 | 6,3 → 2,1 |
| derselbe, nur `lampShadowRange` (Sonne ohne Grenze) | 42,4 | 13,2 | 30,3 → 1,6 | 6,3 → 6,1 |
| derselbe, beide Schlüssel auf 0 | 42,4 | 40,7 | 30,3 → 29,1 | 6,3 → 6,2 |
| Archolos, Abend, Spielstand „ausblick“ | 83,2 | 14,6 | 23,0 → 1,4 | 55,0 → 8,0 |
| Archolos, Wirtshaus innen (Lampen nah) | 19,5 | 20,1 | 14,9 → 15,4 | 0,5 → 0,5 |
| Velaya, Marktplatz bei Nacht, Kamera des Spielstands | 6,0 | 6,0 | 1,2 → 1,2 | 0,6 → 0,7 |
| Velaya, Stadt bei Nacht aus 126 m (gestellte Kamera, 150 Bilder) | 10,2 | 7,7 | 5,2 → 2,7 | – |

- „Lampenschatten“ ist die Summe der Abschnitte `RTSM-rendering-omni` und `RTSM-omni-blur`, „Sonne“ ist `RTSM-rendering`.
- Bildrate der Nachtszene im Protokoll: vorher 13 bis 24 Bilder je Sekunde, nachher 60 (Grenze durch VSync).
- Je ein Lauf pro Zeile. Die Zeile mit beiden Schlüsseln auf 0 zeigt die Streuung: 40,7 gegen 42,4 ms mit demselben Rechenweg.
- Der Zwischenspeicher der Schatten (Vorgabe 64 MB) wuchs vorher auf 352 MB in der Nachtszene und auf 384 MB am
  Abend. Nachher bleibt er nachts bei 64 MB und wächst am Abend auf 96 MB.
- Das Wirtshaus bleibt teuer: 15 ms für Lampenschatten bei `lampReach=200`. Nahe Lampen rechnet diese Änderung wie bisher.

### Was anders aussieht

Verglichen an Standbildern mit fester Kamera und Uhrzeit, dasselbe Programm mit beiden Schlüsseln auf 0 und mit den
Vorgaben. NPCs, Fackelträger und Wolken stehen von Lauf zu Lauf nicht gleich; kleine Unterschiede kommen auch davon.

- **Nah (Velaya, Marktplatz, 4 und 30 m):** kein Unterschied über die Streuung zweier Läufe hinaus.
- **Im Übergang (68 m):** Die Schatten der Laternenpfähle auf dem Pflaster sind blasser, sonst gleich.
- **Fern (126 und 255 m über der Stadt):** Der Platz ist gleich hell. Den Laternenpfählen fehlt der Schatten. Ein
  Dach am Bildrand ist heller als vorher: dort scheint eine Laterne durch ein Haus. Eine Fachwerkfassade ist dunkler:
  ihr Licht kam von einer Lampe, die als „innen“ gilt.
- **Archolos, Nacht vom Berg:** Die fernen Orte leuchten wie vorher, einzelne Flecken sind etwas heller oder dunkler.
- **Archolos, 10 Uhr und Abend, weite Sicht:** Baumschatten auf fernen Wiesen sind da, weil die Wälder dort im
  Level-Mesh stecken. Ferne Hänge sind stellenweise etwas heller, wo Schatten kleiner Gegenstände fehlen.
- Abweichung der Bilder (RMSE, Anteil des Wertebereichs): 0,1 % nah, 0,3 % im Übergang, 0,3 bis 0,7 % fern, 0,2 bis
  0,4 % am Tag.

### Nicht geprüft

- In Bewegung hat es niemand gesehen: ob der Übergang bei 60 bis 75 m und das Wegfallen kleiner Schatten bei 300 m
  auffallen, zeigen Standbilder nicht.
- Höhlen und große Hallen bei weiter Sicht, Khorinis, Welten mit Bäumen als Gegenstände statt im Level-Mesh.
- Raytracing-Schatten der Hardware und Schatten-Maps: dort wirken beide Schlüssel nicht.
- Andere Grafikkarten, Windows, Android.
- Die Strahlen für „innen“ kosten nach dem Laden einige Bilder lang CPU-Zeit; gemessen ist das nicht.

Rohdaten, Ini, Szenen, Skripte und Bilder: `~/Games/opengothic/lightlod-shots/`.

Vom Nutzer im Spiel gesehen (30.12.): „wahnsinnig viel flüssiger“. Zu sichtbaren Übergängen noch nichts gesagt.

## Reach of the traced sun shadows 🤖

With software ray traced shadows the sun was only traced within 256 m of the player along the light. With a low sun
that is along the ground: the far land stood in full sun at dusk and got its shadows only when the player came near
(seen by the user in Velaya). The reach is now 2 km (`Camera::mkViewShadowVsm`, `RTSM_SUN_DEPTH`); virtual shadow
maps are unchanged. More land marked means more geometry in the shadow pass, whose buffer has a fixed size; its use
has not been measured. State: builds; **not tested**.

## Black rectangles with software ray traced shadows 🤖

Tile-shaped black squares on walls and furniture near a torch. Cause: since `a9d98176` a point light also gives a part
without a shadow (`FillLight`) to surfaces that face away from it, but `rtsm_omni_bboxes` still kept a light in a
64x64 tile only if some pixel there had to trace a shadow ray. A tile whose pixels all face away lost the light, fill
included; its neighbours kept it. The pass buffer `rtsm.posList` was not the cause: in the saved game that shows the
squares it was at most 3 % full. A light now stays in a tile with any pixel within its range
(`LIGHT_IN_RANGE`); a tile with no face to trace gets it without occluders.

Hardened in the same change, for a full buffer (not observed in play): the task list is built before the geometry and
holds room for a light without occluders, so a tile-light pair whose triangle list finds no memory is lit without a
shadow instead of staying black; more tasks than one dispatch row holds go into further rows instead of being cut off.
No new allocation, the buffer stays at 64 MB; the task entries grow from 8 to 48 bytes inside it (about 57 KB for the
1178 pairs of that scene). If even the light lists and the task list do not fit, the lamp light is still missing.

Compared on an RTX 5070 Ti at 3440x1440 with the saved game, before and after; with the buffer forced to 900 KB and the
dispatch row to 100 tasks, no black tiles. Frame time not measured. State: **not tested** by a person.

## Lamp light through walls 🤖

Torches farther than `npcTorchShadowRadius` cast no shadows and shone through walls. Now the static level mesh
(ground, walls, the houses built into the world) stops them: with software ray traced shadows the omni pass keeps the
meshlets of the level for such a light and drops people and objects; with ray queries the ray is traced against the
opaque level geometry only (`CM_Level`). Doors and other objects placed in the world do not stop them.

The part of every lamp that arrives without a shadow (`FillLight`, software ray tracing only) is stopped by the opaque
level geometry too; people and objects still let it pass. For that, surfaces facing away from a lamp now trace a ray
as well.

Measured on an RTX 5070 Ti, window 3440x1384, one saved game in a Velaya square at night (one torch without shadows),
fixed camera and time step, 7 or 8 runs each, other test runs on the same card at times: lamp shadow pass 3.7 ms
before, 3.2 ms after (medians), whole frame 6.5 and 6.5 ms; the difference is within the scatter. Pass buffer at most
44 of 64 MB before, 43 after. Not measured: scenes with many torches without shadows, indoor scenes, older cards, the
ray query path. No picture yet shows a wall that stops the light in this build. State: builds; **not tested**.

Fernes Licht endet an Wänden: Eine Stelle an einer Hauswand, die vorher unerklärlich hell war, ist jetzt angemessen
dunkel (vom Nutzer im Spiel gesehen, 25.12.2026). Andere Stellen und die Kosten sind damit nicht geprüft.

## Dark discs on floor and walls at night 🤖

Large soft-edged dark circles around lamps (seen by the user in the barracks of Velaya). Cause, with software ray traced
shadows only: the part of a light without a shadow (`FillLight`) traced its ray against the level only where it was
brighter than half a step of 8 bits (`minOpacity`). Below that it was added without a ray, through walls, and the night
exposure made it visible: black inside the radius where the wall was tested, faint light outside of it. It now traces a
ray wherever there is any of it. Places lit only by that leaked light are now black, as with ray traced point lights
(`-rtsm 0`).

Compared on an RTX 5070 Ti at 3440x1384 at two places of one saved game, before and after. `RTSM-rendering-omni` in the
frame timings: 1.6 to 1.8 ms before, 1.4 to 1.9 ms after, two runs each; no difference beyond the scatter. State:
**not tested** by a person.
