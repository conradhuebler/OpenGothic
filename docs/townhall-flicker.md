# Flackerndes Licht im Rathaus (Velaya): Stand der Suche, noch nicht behoben

Nicht von einem Menschen getestet. Spielstand „flackerndes rathaus“ (`save_slot_8.sav`), stabile Version und
`mods` (33d0b3f5).

## Gesehen

- Beim Drehen und auch bei stehender Kamera sind manche Bilder deutlich heller (Bildmittel etwa 0,50 statt 0,41).
  In den hellen Bildern kommt Lampenlicht dazu, dem die Schatten ganz oder in Kacheln (64 Pixel) fehlen.
- Wie oft das passiert, schwankt von Lauf zu Lauf stark (0 von 24 bis 7 von 12 Bildern). Ein einzelner kurzer Lauf
  ohne helles Bild beweist deshalb nichts.

## Eingegrenzt

- Es ist der Durchgang der Punktlichter mit software-gerechneten Schatten (RTSM, `shader/rtsm/rtsm_omni_*`): ohne
  seinen Beitrag im Bild blieben 12 Bilder gleich; mit Schattenkarten (`-rtsm 0`) ebenfalls 12 (beides schwach, siehe oben).
- Flackert weiterhin ohne Bloom, Sonnenstrahlen, Hitzeflimmern, Nebel, GI, Sonnenschatten, Weichzeichner der
  Lampenschatten und mit 512 MB Schattenpuffer. Ein voller Puffer ist also nicht die Ursache.
- Die Liste der Lichter auf der CPU ändert sich nicht im Takt des Flackerns.

## Offen

- Vermutung: Verdecker- oder Kachellisten des Durchgangs sind in manchen Bildern unvollständig oder doppelt.
- Nebenbefund, nicht belegt als Ursache: `rtsm_omni_clear.comp` hält für die Meshlet-Liste nur `clusters.size()`
  Wörter frei, sie kann aber bis `maxMeshlets` wachsen. Ob das je überschritten wird, ist nicht gemessen.
- Ein Versuch mit vollen Speicherbarrieren vor jedem Compute-Durchgang war nicht auswertbar (Vergleichslauf ohne
  Flackern).
