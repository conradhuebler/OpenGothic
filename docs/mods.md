# Mods spielen: was dieser Zweig ergänzt

Der Zweig `mods` baut auf [Solessfir/OpenGothic](https://github.com/Solessfir/OpenGothic) auf. Ziel ist, mit Spine
installierte Mods für Gothic II und *The Chronicles of Myrtana: Archolos* unter Linux zu spielen. Du brauchst eigene
Kopien der Spiele und Mods; das Repository enthält keine Spieldaten.

Stand 23.12.2026. Vieles ist nur auf Testbildern oder durch direkten Aufruf der Mod-Funktionen geprüft, nicht durch
längeres Spielen.

## Starten

- `-overlay <Ordner>` legt einen Mod-Ordner (`Data`, `System`, `_work`) über das Spiel, mehrfach möglich.
- `python3 scripts/modstarter.py` (PySide6) oder die Qt-Anwendung in `tools/modstarter`:

  ```sh
  cmake -S tools/modstarter -B build-modstarter -DCMAKE_BUILD_TYPE=Release
  cmake --build build-modstarter --parallel
  build-modstarter/opengothic-modstarter
  ```

  Beide nutzen dieselbe Konfiguration (`~/.config/opengothic/modstarter.json`). Jede Mod bekommt einen eigenen
  Arbeitsordner für Spielstände und `Gothic.ini`; vor jedem Start werden die Spielstände gesichert. `freeze` kopiert
  den aktuellen Build beiseite, damit während des Spielens weitergebaut werden kann.
- Ein AppImage baut `tools/modstarter/packaging/build-appimage.sh`. Es läuft bisher nur auf Systemen, die etwa so
  neu sind wie der Baurechner, und enthält noch nicht die Lizenztexte für Qt.

## Mod-Unterstützung

- Skripte der Mods: viele Ikarus-/LeGo-Zugriffe nachgebaut (Schadensregeln, Charakterbildschirm, Namensfarben,
  Handelswert, Balken, Talentübersicht, Bücher blättern, Gegenstände in der Hand, fehlende Externs).
- Freies Zielen für Mods mit Gothic Free Aim: erste zwei Stufen, ungetestet.
- Archolos 2.0 (eigenständige Ausgabe): lädt aus dem unveränderten Installationsordner. Benötigt die Korrektur im
  ZenKit-Submodul.
- Welten der Mods: viele bisher übergangene Angaben wirken jetzt (Geräusche, versteckte Objekte, Auslöser,
  Nebelzonen).
- Fehlliste: Was Mods anfordern und nicht bekommen, steht je Mod in `gaps.tsv`.
- Funktionen, die nur in Windows-Plugins (DLL, Union) stecken, werden nicht geladen.

## Optionen im Spiel

Einstellungen → *Mod-Optionen* (bei New Adventure *OpenGothic*): Komfortfunktionen (Erfahrungsleiste, Rennen,
Schnellplündern auf `G`, Inventar-Reiter, Autosave, Kompass, Gegenstandsmarkierung auf `V` und andere), Grafik und
Wasser. Die Komfortfunktionen sind eigene Nachbauten in der Engine, nicht die Union-Plugins.

Einzelheiten: [comfort.md](comfort.md).

## Grafik

Bloom, Tiefenschärfe, Nachschärfen, Oberflächenrelief, Wasser mit Kräuselwellen, Küstenwellen und Schaum,
wetterabhängiger Seegang, begrenzte Helligkeit nahe Lichtquellen.

Wetter: bedeckte Tage, Regen, Gewitter, Sturm und Nebel, zufällig je Tag oder im Menü gestartet. Die Wolken kommen
ohne Texturen aus, ihre Schatten ziehen über das Land, unter geschlossener Decke gibt es keinen Sonnenschatten. Ein
Gewitter baut erst Wolkentürme am Horizont auf und hat sichtbare Blitze, der Donner folgt nach der Entfernung. Im Sturm biegen sich Bäume und Gras in Böen, der Regen fällt schräg.
Der Schalter „3D-Wolken“ (aus) zeichnet die Wolken als Volumen statt als flache Decke.
Regen macht das Land nass, nach einigen Minuten stehen Pfützen; unter Dächern und in Höhlen bleibt es trocken.

Wetter und Wasser im Einzelnen: [weather-water.md](weather-water.md).

## Bekannte Grenzen

- Spielstände des Originalspiels lassen sich nicht laden.
- New Adventure: Bei doppelter Spine-Installation ergänzt der Starter fehlende Archive aus der älteren Kopie
  (falsche Umlaute, fehlende Stimmen; im Spiel noch nicht bestätigt).
- Archolos 2.0: Mod-Skripte melden Fehler beim Lesen fremder Inventare.
- Android wurde mit diesen Änderungen nicht gebaut oder getestet.
