# Odyssee (Spine 9, Version 2.7.2)

Stand 23.12.2026. „Gesehen“ heißt: im Spiel von einem Menschen bestätigt. Alles andere ist gebaut, aber nicht bestätigt.

## Behoben

- Absturz beim Laden der Wüste (Physikteil ohne Kollisionsform; kaputte Textur `MOL_BODY_V3`). Die Wüste wurde
  geladen und angesehen.
- Absturz in der Musikbibliothek beim Start.
- Ruckelnde Videos (Mono-Ton lief halb so schnell). **Gesehen:** ruckelt „gefühlt“ nicht mehr.
- Bücher blättern, Gegenstände in der Hand, fehlende Skriptfunktionen, wartende Durchgänge.

## Besonderheiten

- In den Wüstenwelten (`DESERTOFVARANT`, `WESTVARANT`) scheint immer die Sonne (nicht getestet).
- Auf der Insel Tamora liegen 20 Palmen etwa 100 m über der Landschaft; sie werden nicht mehr gezeichnet.

## Offen

- Im Wüstenkessel erschien beim Fliegen eine flache graue Fläche. Ursache nicht geklärt; vermutet: Wolkenschatten.
- Die Musik wechselte beim Fliegen nicht. Vermutet: Die Kamera war über den Musikzonen. Das Log nennt jetzt jeden
  Zonenwechsel.
- Freies Zielen (Gothic Free Aim): erste zwei Stufen, ungetestet.

## Feuer, Rauch und Hitze 🤖

- Durchsicht der Moddaten (Partikel- und Zaubereffekte, Texturnamen) am 24.12.2026 für Hitzeflimmern und Wind an Flammen
  ([../weather-water.md](../weather-water.md#heat-haze-and-wind-on-flames-)); in dieser Mod nicht im Spiel angesehen.
- Eigene Effekte der Mod: `TORCH_NPC`, `WHITE_SMOKE` (neigen sich mit dem Wind). Lava-Texturen `LAVA_FLUESSIG`, `LAVA_U`, `NEWLAVAZ_*` bekommen Flimmern, `LAVA_FEST` (erstarrt) nicht. Skriptsymbole `HITZESCHUTZ*` und `ZUVIELHITZEWUESTE` sind dem Namen nach Spiellogik der Wüste, nicht geprüft. Ikarus und LeGo sind vorhanden; Wetter- oder Hitzeeffekte darüber wurden nicht gefunden (nur nach Symbolnamen gesucht).

## Kirchenfenster 🤖

- Die Fenster der Katakombenhallen an der Gruft der Paladine (Khorinis) sind echtes, multiplikativ gezeichnetes Glas
  (`KB_WINDOW_04`) ohne Geometrie dahinter; sie zeigten deshalb den Himmel und wurden mit der Tageszeit hell oder dunkel.
  Die Lichtstrahlen davor malt die Mod selbst (`KB_LIGHTDECAL_04`).
- Gebaut (`stainedGlass`, [../windows.md](../windows.md)): Die Scheiben leuchten gleichmäßig von hinten und werfen ihre
  Farben auf Boden und Wände. In Skriptläufen angesehen, nicht von einem Menschen bestätigt.
- `MODADDONWORLD` und `TAMORA` nutzen dieselbe Textur; dort nicht angesehen.
