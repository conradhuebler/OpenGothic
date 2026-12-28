# Bewegungen der Figuren

Status: 🤖 KI-geschrieben. Von der KI in skriptgesteuerten Läufen geprüft, von keinem Menschen getestet.

Vier Zusätze, jeder mit eigenem Schalter unter `[PATCHES]` (alle an), in den Mod-Optionen (*Held und Leute → Bewegung*) und in beiden Modstartern.
Sie ändern nur, wie Figuren gezeichnet werden.

## Was es gibt

- **Weiche Bewegungen** (`smoothAnims`): Wechselt die Animation, klingt der Unterschied zwischen dem Bild davor und dem
  neuen Ziel weich aus, während die neue Animation sofort mit vollem Tempo läuft. Dauer wie in den Spieldaten,
  mindestens 150 ms (bei Schlägen, Paraden und Treffern 90 ms), höchstens 300 ms.
- **Füße auf dem Boden** (`footIk`): Ein Strahl je Fuß misst den Boden. Die Hüfte sinkt zum tieferen Fuß, die Beine
  beugen sich, die Füße neigen sich mit dem Boden. Aus beim Springen, Fallen, Schwimmen, Tauchen, Klettern, Rutschen,
  Sitzen, Liegen und an Gegenständen (Bank, Amboss).
- **Körpergewicht** (`moveLean`): Die Figur neigt sich zur Beschleunigung hin, höchstens 8 Grad: in Kurven, beim
  Anlaufen und Bremsen. Wo das Spiel den rennenden Helden schon selbst neigt, entfällt das seitliche Neigen.
- **Blicke** (`lookAtPeople`): Menschen ohne gezogene Waffe wenden Kopf und Oberkörper jemandem zu, der in der Nähe
  (6 m) spricht, sonst dem Helden (3,5 m). Der Held sieht nur Sprechende an. Nicht nach hinten, höchstens 66 Grad zur
  Seite und 23 Grad nach oben oder unten. Dreht das Spiel den Kopf selbst, folgen nur die Schultern.

## Was unberührt bleibt

- Die Pose, aus der das Spiel liest (Treffer, Geschosse, fallen gelassene Gegenstände, Kamera, Klänge, Partikel,
  Spielstände), ist dieselbe wie ohne die Schalter. Gezeichnet wird eine zweite Pose (`graphics/mesh/posedisplay.cpp`).
- Belegt durch zwei skriptgesteuerte Läufe mit festem Zeitschritt, alle vier Schalter an und aus: Laufen, Drehen,
  Springen und ein Kampf gegen einen Banditen. Positionen, Trefferpunkte, Knochen und die 12 Treffer-Ereignisse waren
  identisch.
- Am Helden in der Ich-Ansicht wird nichts verändert.

## Grenzen und Aufwand

- **Treppen:** Viele Treppen stoßen als glatte Rampe an. Die Füße stehen dann auf der Rampe, nicht auf den gezeichneten
  Stufen.
- **Entfernung zur Kamera:** Füße und Blicke bis 20 m, Übergänge und Neigen bis 30 m.
- **Rechenzeit:** gemessen etwa 2 µs je Figur in Reichweite und Bild (ein Kern), mit 18 Figuren etwa 0,04 ms.
- **Nicht geprüft:** Ich-Ansicht, Gespräche mit echter Sprachausgabe (nur ein gesetzter Sprechzustand), Schwimmen,
  Klettern, Fernkampf, Monster, Orks, Gothic 1, Mods, Zeitlupe, lange Spielzeit, Bildrate in großen Menschenmengen.
  Ob es sich im Spiel gut anfühlt, ist offen.

## Verfahren und Quellen

- Beine: analytische Lösung für zwei Knochen (Kosinussatz), nach dem Ansatz für Fußkontakte von L. Kovar, J. Schreiner,
  M. Gleicher, „Footskate cleanup for motion capture editing“, SCA 2002,
  [doi:10.1145/545261.545277](https://doi.org/10.1145/545261.545277); ohne das dort beschriebene Strecken der Knochen.
- Übergänge: Idee der „Inertialization“, D. Bollo, „Inertialization: High-Performance Animation Transitions in
  ‚Gears of War‘“, [GDC 2018](https://gdcvault.com/play/1025165/Inertialization-High-Performance-Animation-Transitions);
  hier ohne den Geschwindigkeitsterm des Vortrags.

## Blickkontakt nur im Gespräch
Seit dem 25.12. drehen sich Figuren nur noch zu ihrem Gesprächspartner, nicht mehr dem Helden hinterher. **Nicht getestet.**

## Keine Glättung an Möbeln 🤖

Hinlegen und Aufstehen am Bett ruckelten (vom Nutzer gesehen). Während eine Figur ein Möbelstück benutzt oder liegt,
läuft die Animation jetzt ungeglättet wie im Original. **Nicht getestet**, die Ursache ist vermutet.

## Geräusche und Funken beim Erzhacken (`aniComb`) 🤖

Status: KI-geschrieben, ohne Spielfenster geprüft, **von keinem Menschen getestet**.

Ein `aniComb` fasst mehrere Animationen (`c_…_1` bis `c_…_n`) zu einer zusammen und kann eigene Ereignisse haben.
Diese gingen verloren: ZenKit hängte sie in den übersetzten Skripten (`.MSB`) an die letzte `c_`-Animation und
übersprang sie in den Textskripten (`.MDS`), die Engine spielt aber die mittlere. Jetzt behält die kombinierte Animation
ihre Ereignisse (ZenKit, Zweig `combsfx`), und die `c_`-Animationen bekommen keine davon.

In Gothic II Gold betrifft das zwei Stellen:

- `s_Ore_S1` (Erz hacken): Geräusch `pickore` und Funken `CPFX_IAI_METAL`, wieder einmal je Schleife.
- `t_FistAttackC` (Lurker): `DEF_OPT_FRAME` und `DEF_HIT_LIMB`; die Animation gilt damit wieder als Angriff.

Bildnummern solcher Ereignisse zählen wie die der ersten `c_`-Animation; die Engine verschiebt sie auf die gespielte.
Das ist aus den Zahlen der beiden Stellen geschlossen, nicht mit dem Original verglichen. Andere Mods wurden nicht
durchsucht.
