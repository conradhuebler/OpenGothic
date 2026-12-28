# Zu Fuß oder schwimmend ins Nachbarland

Status: 🤖 KI-geschrieben. Gebaut und ohne Spiel geprüft (`tests/crossing`). Der Schwimmweg bei L'Hiver ist von der KI
in geskripteten Läufen im Spiel in beiden Richtungen ausgelöst worden (Abschnitt „Schwimmweg“). Zu Fuß im Spiel noch
nicht angesehen. **Von keinem Menschen getestet.**

`[PATCHES] walkAcross` (**aus**; Menü *Mod-Optionen → Landschaft → Ferne Lande*, „Hinüberlaufen“): Wer vom eigenen Land in ein
Nachbarland der Fernsicht ([distant-lands.md](distant-lands.md)) hinüberläuft, bekommt einen Hinweis; bleibt er 5 s
dort oder läuft weiter, lädt die Engine die Welt und setzt ihn dort ab, wo er war (Lage mit der umgekehrten
Platzierung umgerechnet, Höhe auf dem Boden dort). Geht er 2 m in Richtung des eigenen Landes zurück, ist der Wechsel
abgesagt. Braucht `distantLands`. Ein Schwimmer wird ebenso hinübergenommen, siehe „Schwimmweg“.

## Wann eine Welt offen ist

**Nur wenn der Held in diesem Spielstand schon durch einen gewöhnlichen Weltwechsel dort war.** Die Engine öffnet
damit nichts, was die Skripte noch geschlossen halten; sie liest keine Flags einzelner Mods. `noLevelChange` gilt
weiter.

Ist ein Land nur deshalb zu, erscheint einmal der Hinweis „Kein Übergang ins Minental: Dort warst du noch nicht.“
(wieder, nachdem der Held auf 15 m an einem Weg seiner Welt war). Ob L'Hivers Skripte das Betreten des Minentals
vor dem ersten gewöhnlichen Wechsel vertragen, ist nicht geprüft; deshalb bleibt die Regel.

Grund, aus den Skripten und Welten gelesen:

- Ein Weltwechsel ist im Spiel ein `oCTriggerChangeLevel`; eine allgemeine Freigabe-Variable je Welt gibt es nicht.
- Odyssee regelt den Weg von Khorinis ins Minental **baulich**: Die Orks haben eine Mauer in den Pass gebaut, das Tor
  `ORKTOR_PASS` (ein Mover) wird an einem Rad geöffnet, dahinter liegt der Wechsel `NW_2_OW_ORETRAIL`. Die Variable
  `PASSMINENTALZU` merkt nur, dass der Held die Mauer gesehen hat (ein Dialog mit Lord Andre). Daneben führen Schiffe
  und eine Mine in andere Welten, ausgelöst von Dialogen.
- Im Grundspiel und bei L'Hiver stehen die Wechsel offen im Gelände (Jharkendar: Portal); was davor liegt, regelt die
  Handlung über Figuren und Bauten (vermutet: in diesen Skripten nicht im Einzelnen nachverfolgt).
- Eine solche Sperre lässt sich nicht allgemein aus den Skripten ablesen. "Schon dort gewesen" steht dagegen in jedem
  Spielstand.

Was ein Weltwechsel außer dem Laden tut, läuft gleich (derselbe Code): Die verlassene Welt wird gemerkt, der Held samt
Inventar übernommen, `init_global` und `init_<welt>` laufen (bei Odyssee und dem Grundspiel darin `B_ENTER_<WELT>`:
`CURRENTLEVEL`, je nach Kapitel neue Figuren), Tagesabläufe werden zurückgesetzt, die Trigger beim Weltstart ausgelöst.
`startup_<welt>` läuft nicht, weil die Welt schon bekannt ist. Kapitel wechseln in den Skripten durch Dialoge, nicht
durch das Laden.

## Wo die Grenze ist

Der Held muss unter freiem Himmel stehen, mehr als 15 m von den Wegpunkten seiner Welt, und näher an denen der
Nachbarwelt. Dort muss unter freiem Himmel begehbarer Boden liegen (höchstens 10 m höher oder tiefer, nicht steil,
höchstens 80 cm Wasser), von dem man in gerader Linie ohne Wand zu einem Wegpunkt laufen kann (höchstens 30 m). So
kommt niemand im Fels oder in der Luft an. Nach dem Laden wird dasselbe gegen die wirkliche Kollision samt Objekten
geprüft; trägt es nicht, steht der Held am nächsten dieser Wegpunkte.

## Schwimmweg

Wunsch des Spielers (28.12.2026, Spielstand „wie kommen wir aus khorinis hier her“ an der Küste, die L'Hiver dem
Minental im Nordwesten gegeben hat): von Khorinis dorthin schwimmen und zurück.

**So geht es (L'Hiver, beide Länder schon besucht, `walkAcross` an):**

- **Khorinis → Minental:** vom Hafen nach Süden schwimmen, am Turm auf der Landspitze vorbei auf die Küste des
  Minentals zu. Etwa 250 bis 350 m südlich der Kais endet das Meer von Khorinis an einer Wand, die man nicht sieht. Dort
  erscheint „Weiter ins Minental? Bleiben oder weiterschwimmen. Umkehren bricht ab.“; nach 5 s lädt das Minental, und
  der Held schwimmt in dessen Bucht, 70 bis 150 m weiter südlich, mit derselben Blickrichtung. Von dort sind es rund
  50 m bis zum Strand bei `OW_XN_PATH_LHADD_18` (die Stelle des Spielstands).
- **Minental → Khorinis:** von diesem Strand nach Norden oder Westen hinausschwimmen, bis es nicht weitergeht. Dort
  erscheint „Weiter nach Khorinis?“; der Held kommt im Meer von Khorinis an, rund 100 m südwestlich der Landspitze
  mit dem Turm. Bis zu einem Ufer mit Weg sind es von dort mehrere hundert Meter (Hafen im Norden, Strand unter dem
  Turm im Osten).
- Wer schwimmend angekommen ist, wird erst wieder hinübergenommen, nachdem er Boden unter den Füßen hatte. Zurück
  Richtung eigenes Ufer (6 m) sagt den Wechsel ab.

**Warum nicht an derselben Stelle.** Beide Welten schließen ihr Meer mit Kollision ohne sichtbare Fläche ein
(`FULLALPHA`): Khorinis mit einer Wand quer durch die See südlich des Hafens, L'Hivers Minental mit einem Deckel und
Wänden um seine Bucht. Zwischen beiden liegen bei der Platzierung der fernen Lande mindestens 40 m Wasser, in dem
keine der beiden Welten den Helden schwimmen lässt (am Weg um die Felsnase herum 70 m). Die Welten selbst bleiben
unverändert; die Engine nimmt den Schwimmer am Ende des einen Meeres auf und setzt ihn an die nächste Stelle des
anderen, die in beiden Welten See ist (höchstens 150 m). Der Sprung liegt im Ladebild.

**Die Regel für Schwimmer** (`CrossingMap`, für jede Welt mit Nachbarn):

1. Wie zu Fuß: Ist der Schwimmer näher an den Wegen des Nachbarn als an den eigenen und hat der Nachbar an der Stelle
   Wasser, in dem man schwimmen kann, kommt er genau dort an.
2. Sonst, am Ende des eigenen Meeres: Im Umkreis von 8 m liegt Wasser, das tief und offen wäre, in dem die Welt aber
   nicht schwimmen lässt (hinter einer unsichtbaren Wand, oder weiter als 1 km Schwimmweg von jedem Ufer mit Weg).
   Dann kommt er im Wasser des Nachbarn an: an derselben Stelle, oder an der nächsten im Umkreis von 150 m, die auch in
   der eigenen Welt See ist (also nicht unter Land der eigenen Welt).

„Wasser, in dem man schwimmen kann“ heißt: mindestens 1,5 m tief, freier Himmel, und durch Wasser verbunden mit einem
Ufer, von dem man zu einem Wegpunkt laufen kann (höchstens 1 km Schwimmweg). So kommt niemand in einem Meer hinter
den Randbergen oder außerhalb der Wände an. Die Meeresspiegel müssen auf 3 m übereinstimmen. Nach dem Laden wird gegen
die wirkliche Kollision geprüft (Wasser, Tiefe, nichts darüber); trägt das nicht, steht der Held am Wegpunkt des
Ufers.

**Zusammen mit dem nahen Nachbarland als Sperre** (`distantLandsBarrier`, [distant-lands.md](distant-lands.md)):
Die Wand der Sperre bekommt keine Lücke. Sie steht 6 m vor dem gezeigten Land; die Stellen des Schwimmwegs liegen
davor. `tests/crossing` baut die Wand mit und zählt, welche Stellen dahinter lägen: in Khorinis 131 von 168 (dort, wo
das Meer von Khorinis unter dem Land des Minentals weiterläuft; mit Sperre nicht erreichbar, ohne Sperre unsichtbar),
im Minental keine. Die 37 freien Stellen in Khorinis liegen am Weg vom Hafen.

**Im Spiel ausgelöst** (KI, geskriptet, `tests/lhiverfar/schwimmweg_minental.txt` und `schwimmweg_khorinis.txt`, mit
einer Kopie des Spielstands, Sperre an): Minental (-43151, 46350) → Khorinis (-14400, -40400), schwimmend angekommen;
danach Khorinis (-18339, -34774) → Minental (-34400, 50400), schwimmend angekommen, kein sofortiges Zurück. Der Held
wurde dabei an die Stellen gesetzt, nicht dorthin geschwommen. Nicht angesehen: Hinweistext auf dem Bild, Ladebild,
der Weg zum Ufer danach, das Bild ohne Sperre. `OG_CROSSING_LOG=1` schreibt bei jedem Blick den Zustand ins Log.

**Zweiter Spielstand** („hier muesste etwas das miniental mit der kueste sein“, Khorinis bei (-12850, -75596)): Die
Stelle liegt 250 m südlich des ersten Spielstands vor derselben Westküste des Minentals, 350 m außerhalb der Wand des
Meeres von Khorinis. Dort war offenes Meer zu sehen, weil der Kreis offener See vor dem Hafen (220 m um
(-14000, -56000)) die ganze Küste ausblendete. Der Kreis ist für L'Hiver entfallen; die Küste steht jetzt dort. Ein
Übergang liegt dort nicht: Im Spiel kommt man in Khorinis nicht hin, und das Minental hat an der Stelle kein Wasser
innerhalb seiner Bucht. In diesem Spielstand war der Held zudem noch nie im Minental, der Übergang wäre also zu.

## Wo man hinüber kann

`tests/crossing` flutet den von den Wegpunkten aus begehbaren Boden jeder Welt (ohne Objekte) und wendet die Regel an:

| Spiel | Von | Nach | Stellen (Raster 2 m) | Gegend (Koordinaten der Ausgangswelt, cm) |
|---|---|---|---|---|
| Odyssee | Khorinis | Jharkendar | 229 | Küste bei (131000 bis 162000, 36000 bis 54000) |
| Odyssee | Jharkendar | Khorinis | 254 | um die Sternwarte (78000 bis 83000, 21000 bis 40000), Küste (133000, 37000) |
| L'Hiver | Khorinis | Minental | 27 | um (39300, -66200) |
| L'Hiver | Khorinis | Minental | schwimmend 168 (Raster 4 m), davon 37 vor der Sperre | Rand des Meeres südlich des Hafens, von (-18400, -34800) bis (-14400, -40400) |
| L'Hiver | Minental | Khorinis | schwimmend 40 | Rand der Bucht im Nordwesten um (-39400, 48200) |
| Grundspiel | alle | alle | 0 | |

Sonst nirgends (Jharkendar bei L'Hiver: weder zu Fuß noch schwimmend). Mit `CROSSING_AT="x z ..."` schlägt der Test
fehl, wenn an einer dieser Stellen niemand hinübergenommen wird oder sie hinter der Wand der Sperre liegt.
**Im Grundspiel berühren sich die Länder dort, wo man laufen kann, nicht:** Die Fernsicht legt sie so
nah, wie es geht, aber die begehbaren Flächen liegen nicht aufeinander oder mehr als 30 m übereinander.

## Speicherstände

Am Format ändert sich nichts. Ein Stand nach einem Wechsel zu Fuß ist ein Stand wie nach jedem Weltwechsel und lädt
auch mit einer Engine ohne diese Funktion.

## Offen

- Zu Fuß im Spiel nicht angesehen: Hinweis, Ladebild, Ankunft, Blickrichtung.
- Die Prüfung, ob die Welt die des Spiels ist (Land an zwei bekannten Stellen), traf im Spiel nie zu (der Strahl
  begann 1 km über der Welt und reichte 200 m): Bis zum 28.12.2026 wurde deshalb gar kein Wechsel angeboten. Behoben.
- Schwimmweg: Der Sprung von 70 bis 150 m ist nicht deckungsgleich. Deckungsgleich ginge nur, wenn die Engine die
  unsichtbaren Wände der Welten wegließe.
- Odyssee und Grundspiel sind mit der Schwimmregel nicht neu durchgerechnet.
- Kein Anhalten an der Grenze: Die Grenze liegt dort, wo die Regel greift, nicht an einer sichtbaren Linie.
- Objekte (Felsen, Häuser) kennt die Prüfung vor dem Wechsel nicht.
