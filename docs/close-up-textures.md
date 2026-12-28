# Texturen aus der Nähe

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

## Was das Problem war
Fels direkt vor der Kamera zerfiel unter *Relief auf Texturen* (`[ENGINE] bumpMapping`) in hart begrenzte Klötze, je etwa
so groß wie ein Bildpunkt der Textur. Das Relief nahm die Neigung aus den Helligkeiten zweier benachbarter
Bildschirmpunkte. Ist die Textur stark vergrößert, ist diese Neigung von einem Texturpunkt zum nächsten gleich und springt
dann. Ohne Relief ist dieselbe Stelle nur unscharf.

## Einstellung
**Texturen glätten** (`[PATCHES] smoothTextures`, an), in den Mod-Optionen unter *Bild und Leistung*. Sie wirkt nur, wo eine Textur
vergrößert wird (ein Texturpunkt ist größer als ein Bildschirmpunkt):

- **Relief:** die Neigung kommt aus den beiden Nachbar-Texturpunkten und ändert sich ohne Sprung. Ganz aus der Nähe ist
  das Relief auf 60 % zurückgenommen.
- **Filter:** kubischer B-Spline aus vier bilinearen Zugriffen statt bilinear (C. Sigg, M. Hadwiger, *Fast Third-Order
  Texture Filtering*, GPU Gems 2, Kapitel 20, 2005).
- **Korn:** eine feine, berechnete Helligkeitsstreuung, die mit der Textur wiederholt. Es sind keine fremden Texturen
  dabei.
- Filter und Korn gelten für Welt und Gegenstände, nicht für Figuren und Tiere, nicht für Flächen mit ausgestanzten
  Löchern (Laub, Gitter).

## Was geprüft ist und was nicht
- Geprüft: Standbilder eines Spielstands auf einem Fels in Khorinis, 3440x1384, RTX 5070 Ti, mit und ohne Einstellung.
  Die Grafikkartenzeit je Bild (etwa 5 ms) unterscheidet sich nicht über die Messstreuung von etwa 0,2 ms; der
  Zeichendurchgang `GBuffer` braucht etwa 0,05 ms mehr.
- Nicht geprüft: Flimmern in Bewegung, Innenräume und Mauern, Höhlen, TAA, FSR und DLSS, schwächere Grafikkarten,
  Android.
- Nicht geändert: Flächen mit Normalmap aus einem Texturpaket behalten deren Relief. Die Kanten zwischen Dreiecken mit
  verschieden gelegter Textur bleiben sichtbar.

## Gedehnter Fels ohne Relief 🤖
Auf den Bergen von Archolos ist eine Textur über viele Meter Fels gezogen (ein Texturpunkt mehr als 16 cm). Das Relief
aus der Helligkeit machte daraus unter tiefer Sonne helle Wellen mit einem Muster aus Punkten. Das Relief läuft jetzt
zwischen 6 und 18 cm je Texturpunkt aus. Verglichen an einem Spielstand (Fels unter dem Helden und Gipfel daneben),
nicht in Bewegung und nicht an anderen Orten.

