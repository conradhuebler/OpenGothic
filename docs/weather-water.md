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
- **3D-Wolken** (`clouds3d`): flache, breite Haufenwolken, Decke, Gewitterturm und Amboss als Volumen, aus
  3D-Rauschen geschnitten (`shader/sky/clouds_march.frag`). Hoch aufgetürmt sind nur der Wolkenturm und die
  Gewitterwolke. An heiteren Tagen ziehen Felder von Schäfchenwolken (Altocumulus) durch, auch bei sonst klarem
  Himmel; wo und wann, folgt aus dem Wolkenzug, nicht aus dem Tageswetter. **Verzweigte Blitze** mit Donnerverzögerung nach Entfernung.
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
  Hauptspiel), von Menschen noch nicht. Geprüft an Standbildern: Bedeckung 30 bis 100 %, Mittag, tiefe Sonne,
  Nacht, Regen, Blitz, Gewitterturm in allen Stufen, mit `cloudsFromSky=1`. Geprüft an Bildfolgen: ziehende Wolken
  bei stehender Kamera, langsamer und schneller Schwenk.
- 3D-Wolken werden über die Bilder hinweg gesammelt (`shader/sky/clouds_resolve.frag`). Nach einem schnellen
  Schwenk ist neu ins Bild gekommener Himmel etwa eine Sekunde lang weicher. Nachts sind die Wolken schwarz.
- Gemessen bei 3440x1384 auf einer RTX 5070 Ti: 1,1 ms je Bild für die Wolken, 1,6 ms mit Gewitterwolke.
- Blitze: nicht im Spiel geprüft.
- Keine nassen Oberflächen. Wellen ändern nur die Darstellung, nicht die Kollision. Seen und Teiche haben keine
  Küstenwellen.
