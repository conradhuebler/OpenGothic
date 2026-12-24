# Leistung je Effekt (Zweig `mods`, 6bb189e8)

Gemessen am 24.12.2026 auf RTX 5070 Ti, Treiber 620.85.02, Ryzen 9 9950X3D. Alles zu älteren Grafikkarten ist
**nachgestellt oder geschätzt**, nicht auf solcher Hardware gemessen.

## Ergebnis

Mit deinen Einstellungen braucht die Grafikkarte 2,5 bis 5,4 ms je Bild bei 3440x1440. Für 60 Bilder je Sekunde
stehen 16,7 ms zur Verfügung. Auf dieser Karte ist keine Optimierung nötig.

Für ältere Karten sind die größten Hebel: Auflösung, 3D-Wolken, indirektes Licht (GI) und die Schatten der Lampen
bei Nacht. Außerdem gibt es zwei Fehler, die vor allem andere Karten treffen (siehe „Fehler“).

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
bis 0,2 ms weniger, 2 stürzt ab.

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

## Vorschläge für Qualitätsstufen

| Schlüssel | Hoch (heute) | Mittel | Niedrig |
|---|---|---|---|
| `clouds3d` | 1 | 0 | 0 |
| `drawDistance` | 500 | 300 | 100 |
| `sunRays` / `sunRayStep` | 200 / 1 | 100 / 2 | 0 |
| `giMethod` | 4 | 0 | 0 |
| `shadowMapResolution` | (RTSM) | 1024 | 1024 |
| `zCloudShadowScale` (SSAO) | 1 | 1 | 0 |
| `lowClouds` / `groundFog` | 100 / 100 | 100 / 100 | 0 / 0 |
| `bloom`, `sharpen`, `heatHaze` | an | an | aus |
| `normalMaps`, `bumpMapping` | an | an | aus |
| `realWindows` | 0 | 0 | 0 |
| `stainedGlass` | 100 | 100 | 0 |
| Schattenverfahren (nur Kommandozeile) | Vorgabe | Vorgabe | `-rtsm 0 -rtshadows 0` |

Gemessene GPU-Zeit in ms:

| Stufe | 3440, RT-Karte | 1920, RT-Karte | 1920, ohne RT (nachgestellt) |
|---|---|---|---|
| Hoch | 2,5 – 5,4 | 1,4 – 3,3 | 1,2 – 2,1 |
| Mittel | 2,7 – 3,7 (4 Szenen) | 1,1 – 2,2 | 1,1 – 1,6 |
| Niedrig | 1,4 – 2,2 (4 Szenen) | 0,6 – 1,2 | 0,7 – 1,1 |

In den Läufen ohne RT war GI auch in „Hoch“ aus und die Schatten-Map in „Hoch“ 2048 groß.

**Umrechnung auf alte Karten (Rechenbeispiel, geschätzt):** Wäre eine Karte fünfmal langsamer als die 5070 Ti, käme
„Hoch ohne RT“ bei 1920 auf 6 bis 10 ms und „Niedrig“ auf 4 bis 6 ms. Beides reicht für 60 Bilder. Der wirkliche
Faktor hängt von der Karte ab und wurde nicht gemessen. Reicht es nicht, bringt `-scale 75` noch etwa ein Viertel.

VRAM ohne RT: 0,75 bis 1,5 GB.

Wer GI behalten will, zahlt auf der 5070 Ti mit RT bei 3440 etwa 0,4 bis 0,8 ms mehr.

## Fehler, die bei der Messung auffielen

1. **Ohne Raytracing keine Sonnenschatten.** Für den Desktop gibt es keine Vorgabe für
   `[ENGINE] shadowMapResolution`; die 1024 in `common/gothic.cpp` gelten nur für Android. Ein fehlender Schlüssel
   wird als 0 gelesen. Log: `Shadow map resolution = 0`, im Bild fehlen die Schatten. Mit 2048 sind sie da, die
   GPU-Zeit bleibt im Rauschen. Betrifft Karten, die Schatten-Maps nutzen, mit einer `Gothic.ini` ohne diesen Schlüssel. In
   den Mod-Optionen gibt es keinen Menüpunkt dafür.
2. **`giMethod=2` beendet das Spiel**, in allen drei geprüften Szenen: `Dispatch compute is not allowed in render
   pass` in `Renderer::prepareSurfels` (`common/graphics/renderer.cpp`, um Zeile 3360). Die Stelle hat die
   Messfassung nicht verändert.

## Empfohlene Arbeiten

| Arbeit | erwarteter Gewinn | Grundlage |
|---|---|---|
| Fehler 1 beheben (Vorgabe 2048 oder 1024) | Schatten auf alten Karten | gemessen |
| Fehler 2 beheben oder GI 2 aus dem Menü nehmen | kein Absturz | gemessen |
| Menüpunkt „Qualität“ mit den drei Stufen | Mittel −30 bis −40 %, Niedrig −55 bis −70 % (3440) | gemessen |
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
