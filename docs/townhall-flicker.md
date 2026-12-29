# Flackerndes Licht im Rathaus (Velaya): Ursache und Behebung

Nicht von einem Menschen getestet. Spielstand „flackerndes rathaus“ (`save_slot_8.sav`), RTX 5070 Ti,
NVIDIA-Treiber 620.85.02, Linux.

## Gesehen

- Beim Drehen und auch bei stehender Kamera sind manche Bilder deutlich heller. In den hellen Bildern kommt
  Lampenlicht dazu, dem die Schatten ganz oder in Kacheln (64 Pixel) fehlen: Lampen scheinen durch Wände und Böden.
- Wie oft das passiert, schwankt von Lauf zu Lauf. Es häuft sich in der ersten halben Minute nach dem Laden und
  hält dann oft viele Bilder hintereinander an.
- Es tritt mit und ohne das Grafikpaket aus L'Hiver auf. Das Paket ist nicht die Ursache.

## Ursache

Die Schatten der Punktlichter werden in einer Kette von Rechenschritten auf der Grafikkarte bestimmt (RTSM,
`shader/rtsm/rtsm_omni_*`): Lichter je Kachel sammeln, Liste verdichten (`rtsm_omni_compact`), sichtbare Lichter
zählen (`rtsm_compact_lights`), Aufgaben je Kachel und Licht anlegen (`rtsm_omni_task`), Geometrie in Reichweite
der Lichter suchen (`rtsm_omni_culling`) und so weiter. Jeder Schritt liest, was ein früherer geschrieben hat.

In den hellen Bildern las der Schritt `rtsm_omni_task` die Lichtlisten der Kacheln in dem Stand **vor** dem
Verdichten, obwohl das Verdichten zwei Schritte vorher stand. Die Folge in solchen Bildern: mehr Aufgaben als
Lichter (etwa 25 500 statt 16 500), und meist fand der Schritt danach keine Geometrie mehr (0 statt etwa 1950
Meshlets). Ohne Geometrie hat kein Licht einen Verdecker, und jedes Licht leuchtet ohne Schatten.

Der Grund liegt in der Synchronisation zwischen den Schritten, in der Grafikbibliothek Tempest
(`lib/Tempest/Engine/gapi/resourcestate.cpp`). Tempest setzt zwischen zwei Schritte eine Vulkan-Barriere und wählt
ihre Zugriffsarten nach dem Konflikt. Vor `rtsm_omni_task` war der einzige offene Konflikt „schreibt, was der
Schritt davor gelesen hat“. Dafür setzte Tempest eine Barriere nur mit Lesezugriff auf der Quellseite und nur mit
Schreibzugriff auf der Zielseite. Der NVIDIA-Treiber liefert dem Schritt hinter einer solchen Barriere zeitweise
alte Daten, obwohl die Barriere davor sie schon freigegeben hatte.

Die Listen selbst laufen nicht über: 3472 Lichter, 46 296 Cluster, höchstens 1976 Meshlets in Reichweite, der
Puffer ist mit etwa 14 von 64 MB belegt. Die früher vermutete zu kleine Meshlet-Liste (`rtsm_omni_clear.comp`)
wird hier nicht annähernd erreicht.

## Behebung

Tempest nennt bei dieser Art Barriere jetzt auf beiden Seiten Lese- und Schreibzugriff, wie bei den beiden anderen
Arten schon. Die Barriere war schon da, nur ihre Zugriffsmaske ist breiter. Die Änderung steht im Untermodul
`lib/Tempest` (lokaler Commit, Zweig `rtsmflicker`).

## Geprüft

Gemessen wurde nicht am Bild, sondern an den Listen: ein Hilfsschritt las je Bild die Zahl der Aufgaben, der
Meshlets und der Lichter ohne Verdecker zurück (nur für die Suche, nicht im Code geblieben).

- Vorher, sieben Läufe von 40 bis 60 Sekunden mit Grafikpaket: in jedem Lauf fehlerhafte Bilder, das erste zwischen
  Bild 36 und 73, je Lauf 63 bis 328 von 361 bis 1645 Bildern. Ohne Grafikpaket: 820 von 1262.
- Versuch mit einer vollen Barriere vor jedem Rechenschritt: 0 von 1563. Nur vor `rtsm_omni_task`: 0 von 773.
  Nur vor dem ersten oder dem dritten Schritt der Kette: weiter fehlerhaft (77 von 664, 117 von 756).
- Mit der Behebung: 0 von 2667 und 0 von 2592 (je 90 Sekunden, mit Grafikpaket), 0 von 969 (ohne).

## Offen

- Ob der Treiber hier von der Vulkan-Beschreibung abweicht oder Tempest sie zu knapp auslegt, ist nicht geklärt.
  Die Validierungsschicht von Vulkan ist auf dem Rechner nicht installiert.
- Dieselbe Art Barriere stand auch vor anderen Rechenschritten (etwa vor `rtsm_omni_clear`). Sie alle sind jetzt
  breiter; ob dort je etwas sichtbar falsch war, ist nicht bekannt.
