# Komfortfunktionen und Mod-Optionen

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

Alle Schalter stehen unter *Einstellungen → Mod-Optionen* und in beiden Modstartern (`[PATCHES]` in `Gothic.ini`).

## Was es gibt
- **Beute:** Quickloot auf `G` (Leiche, offene Truhe, lose Gegenstände in der Nähe; fremdes Eigentum bleibt liegen,
  abschaltbar), optional auch rechte Maustaste. Geleerte Leichen erscheinen nicht im Fokus.
- **Abrollen** (`smoothCollision`, aus): Der Held geht bis an ein Hindernis heran und gleitet mit dem Rest des Schritts
  daran entlang, statt sich wegzudrehen. Einzelheiten unten.
- **Sichtweite** (`drawDistance`, 300 %): Welt und Objekte werden weiter gezeichnet als im Spiel eingestellt. Nicht
  im Spiel geprüft, Bildrate nicht gemessen.
- **Finden:** `V` halten markiert lose Gegenstände, optional Truhen und Leichen mit Beute.
- **Oberflächengröße** (`interfaceSize`, 70 bis 250 %, Seite *Anzeige*): vergrößert Fenster und Text gemeinsam, also
  Menüs, Logbuch, Statusseite, Inventar, Dialoge, Briefe und Bücher, Kapitelbild, Meldungen und Anzeigen im Bild. Kein
  Fenster wächst über den Bildschirm hinaus; auf kleinen Bildschirmen endet das Wachstum daher früher.
- **Feinabstimmung:** Die Inventargröße und die drei Regler unter *Spiel* (Untertitel, Dialoge, Logbuch) wirken
  zusätzlich. Der Logbuch-Regler vergrößert jetzt auch das Fenster; vorher wuchs nur die Schrift und brach öfter um.
- **Nicht skaliert:** Ansichten, die Mods über Ikarus/LeGo selbst zeichnen. Sie richten sich nach dem Bildschirm.
- **Inventar:** Reiter, Suche, Größe und Spalten einstellbar, ausgewählter Gegenstand dreht sich groß im Vordergrund.
- **Weiteres:** Erfahrungsleiste, Werteanzeige, Kompass, Autosave, Rennen mit Begleitern, Zeitraffer, Schlossknack-Hilfe.
- **Konsole:** Tab ergänzt Befehle und listet mehrere Treffer.

## Abrollen (`smoothCollision`)
- **Prinzip:** Wie bei der lösungsmittelzugänglichen Oberfläche (Lee und Richards 1971,
  [doi:10.1016/0022-2836(71)90324-X](https://doi.org/10.1016/0022-2836(71)90324-X)) tastet eine Sonde ab, die 12 cm breiter ist als der
  Kollisionskörper. Sie bestimmt nur die Richtung. Was als Treffer zählt, bleibt der Körper (Radius 8 cm).
- **Grenzen:** Ein Schritt wird nie länger als ohne Schalter, soll nicht über eine Kante in die Tiefe führen und lässt freie
  Schritte unverändert. Frontal vor einer Wand und in einer Ecke bleibt der Held stehen und behält die Blickrichtung.
- **Kante knapp neben der Körpermitte:** Liegt der freie Weg nur auf einer Seite und höchstens 20 cm entfernt, rollt er
  mit 25 bis 60 % seines Tempos dorthin.
- **Ausgenommen:** NPCs, Kampfschläge, Sprung, Fall, Klettern, Schwimmen, Rutschen, Laufwege aus Skripten. Steht jemand
  im Weg oder näher als 1 m, gilt das bisherige Verhalten.
- **Gemessen** (Testfahrten in Khorinis, auf den Höfen und im Wald, je mit und ohne Schalter): keine durchquerte Wand,
  kein verlängerter Schritt. Vier von rund 58.000 Rollschritten endeten im Rutschen oder Fallen. Der Held wird viel weniger gedreht und weicht weniger zur Seite ab.
- **Nicht besser:** Vor breiten Möbeln bleibt er stehen, wo er sich ohne Schalter wegdreht und so vorbeikommt.
- **Offen:** Von Menschen noch nicht beurteilt. Nur in Gothic II gemessen, nicht in den Mods.

## Nicht geprüft oder offen
- Oberflächengröße: von der KI bei 3440x1384 mit Bildschirmfotos in Velaya und Gothic II geprüft (70, 100, 200, 250 %).
  Nicht geprüft: kleine Fenster, Android, Gothic 1, Mauswahl in vergrößerten Dialogen.
- Von Conrad im Spiel bestätigt (23.12.2026): das große Gegenstandsbild im Inventar funktioniert.
- Quickloot-Erweiterungen, Beutemarkierung und Inventargröße sind nicht im Spiel bestätigt.
- Was als fremdes Eigentum gilt (Besitzvermerk oder Raum einer anderen Gilde), ist eine eigene Regel und muss nicht
  mit den Diebstahlregeln der Skripte übereinstimmen.
- Die Funktionen sind eigene Nachbauten, nicht die Union-Plugins.
