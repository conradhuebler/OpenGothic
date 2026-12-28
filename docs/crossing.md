# Zu Fuß ins Nachbarland

Status: 🤖 KI-geschrieben. Gebaut und ohne Spiel geprüft (`tests/crossing`). **Im Spiel noch nicht angesehen, von keinem
Menschen getestet.**

`[PATCHES] walkAcross` (**aus**; Menü *Mod-Optionen → Landschaft → Ferne Lande*, „Hinüberlaufen“): Wer vom eigenen Land in ein
Nachbarland der Fernsicht ([distant-lands.md](distant-lands.md)) hinüberläuft, bekommt einen Hinweis; bleibt er 5 s
dort oder läuft weiter, lädt die Engine die Welt und setzt ihn dort ab, wo er war (Lage mit der umgekehrten
Platzierung umgerechnet, Höhe auf dem Boden dort). Geht er 2 m in Richtung des eigenen Landes zurück, ist der Wechsel
abgesagt. Braucht `distantLands`.

## Wann eine Welt offen ist

**Nur wenn der Held in diesem Spielstand schon durch einen gewöhnlichen Weltwechsel dort war.** Die Engine öffnet
damit nichts, was die Skripte noch geschlossen halten; sie liest keine Flags einzelner Mods. `noLevelChange` gilt
weiter.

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

## Wo man hinüber kann

`tests/crossing` flutet den von den Wegpunkten aus begehbaren Boden jeder Welt (ohne Objekte) und wendet die Regel an:

| Spiel | Von | Nach | Stellen (Raster 2 m) | Gegend (Koordinaten der Ausgangswelt, cm) |
|---|---|---|---|---|
| Odyssee | Khorinis | Jharkendar | 229 | Küste bei (131000 bis 162000, 36000 bis 54000) |
| Odyssee | Jharkendar | Khorinis | 254 | um die Sternwarte (78000 bis 83000, 21000 bis 40000), Küste (133000, 37000) |
| L'Hiver | Khorinis | Minental | 27 | um (39300, -66200) |
| Grundspiel | alle | alle | 0 | |

Sonst nirgends. **Im Grundspiel berühren sich die Länder dort, wo man laufen kann, nicht:** Die Fernsicht legt sie so
nah, wie es geht, aber die begehbaren Flächen liegen nicht aufeinander oder mehr als 30 m übereinander.

## Speicherstände

Am Format ändert sich nichts. Ein Stand nach einem Wechsel zu Fuß ist ein Stand wie nach jedem Weltwechsel und lädt
auch mit einer Engine ohne diese Funktion.

## Offen

- Im Spiel nicht angesehen: Hinweis, Ladebild, Ankunft, Blickrichtung.
- Kein Anhalten an der Grenze: Die Grenze liegt dort, wo die Regel greift, nicht an einer sichtbaren Linie.
- Objekte (Felsen, Häuser) kennt die Prüfung vor dem Wechsel nicht.
