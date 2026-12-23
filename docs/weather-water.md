# Wetter und Wasser

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

## Was es gibt
- **Tageswetter** (`weather=1`): aus der Tagesnummer gezogen (klar, bedeckt, Regen, Gewitter, Sturm, Nebel), Anteile
  einstellbar. Je Tag ein Zeitfenster von 2 bis 7 Spielstunden. Spielstände brauchen dafür nichts.
- **Jetzt starten:** je Wetterart im Menü, Nebel zusätzlich zu jeder anderen. Konsole: `zstartrain` (nur Regen).
- **Wolken:** flache, ziehende Decke (`shader/sky/cloud_deck.glsl`) mit Wolkenschatten. Mit `cloudsFromSky=1`
  (Standard) geben Himmelsbilder des Spiels der Decke Ränder und Struktur (`SKYRAINCLOUDS`, sonst die Tageswolken;
  zur Laufzeit aus den Spieldaten, nichts wird mitgeliefert), mit `0` sind es die berechneten Wolken.
- **Gewitterwolke:** meist eine, selten zwei oder drei. Sie wächst über gut eine Minute von der Haufenwolke über den
  Wolkenturm (Cumulus congestus) zum Cumulonimbus, dessen Amboss sich über den Himmel schiebt; dann schließt die Decke.
  An einem von drei klaren Tagen ziehen mittags Haufenwolken auf, eine davon türmt sich auf, ohne Gewitter.
- **Sturm:** starker, böiger Wind ohne Blitz (`windStrength`); Bäume, Regen, Wolken und Meer folgen ihm.
- **Alle Bäume im Sturm** (`windAllTrees`, aus): auch die in der Welt unbewegten Bäume und Büsche, nach Meshnamen
  ausgewählt. Nicht im Spiel geprüft.
- **3D-Wolken** (`clouds3d`): Haufenwolken, Decke, Gewitterturm und Amboss als Volumen, aus 3D-Rauschen geschnitten
  (`shader/sky/clouds_march.frag`). **Verzweigte Blitze** mit Donnerverzögerung nach Entfernung.
- **Nebel:** Schwaden wechselnder Dichte (`fogStrength`), örtliche Nebelzonen der Welten, Regler für den blauen Dunst
  (`hazeStrength`).
- **Meer** (`waterCoast=1`): Wellen laufen auf die Küste zu und brechen, Schaum mit Löchern, Höhe nach Wetter
  (`seaStrength`). Schwimmende werden auf Wellenhöhe gezeichnet, optional schneller mit den Wellen (`waveSwim`).

## Geprüft
- Von Conrad im Spiel bestätigt (23.12.2026): Gewitter sieht gut und richtig dunkel aus; Mitschwimmen auf den
  Wellen funktioniert; der Sturm ist gut, die
  Baumbewegung mit Biegen vom Fuß aus ist besser als das frühere Kippen.
- Automatisch: nur die Mischung der Nebelzonen (`tests/zonefog`). Alles andere: baut, teils Vorschaubilder außerhalb
  des Spiels, teils Rückmeldungen beim Spielen.

## Nicht geprüft oder offen
- Schatten unter der Wolkendecke, Regengeräusch: nicht im Spiel bestätigt. Bildrate mit Wetter nicht gemessen.
- Ohne Schalter flache Wolken. 3D-Wolken (Schalter, Standard aus): von der KI im Spielfenster geprüft (Velaya und
  Hauptspiel, Standbilder bei Bedeckung 30 bis 100 %, Mittag und tiefe Sonne, Gewitterturm in allen Stufen), von
  Menschen noch nicht. Nicht geprüft: Bewegung über längere Zeit, Nacht, Regen und Nebel davor. Gemessen bei
  3440x1384 auf einer RTX 5070 Ti: 1,0 ms je Bild für die Wolken, 1,5 ms mit Gewitterwolke.
- Blitze: nicht im Spiel geprüft.
- Keine nassen Oberflächen. Wellen ändern nur die Darstellung, nicht die Kollision. Seen und Teiche haben keine
  Küstenwellen.
