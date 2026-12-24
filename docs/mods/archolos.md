# The Chronicles of Myrtana: Archolos

Stand 23.12.2026. „Gesehen“ heißt: im Spiel von einem Menschen bestätigt. Alles andere ist gebaut, aber nicht bestätigt.

Zwei Installationen: die ältere Ausgabe und die eigenständige Ausgabe 2.0 („Mod of the Decade“). Spielstände passen
nicht zwischen beiden.

## Behoben

- Abstürze und Hänger in Dialogen, Karte, Musik, Herstellen, Sounds.
- 2.0 lädt überhaupt (Korrektur im ZenKit-Submodul); Gespräche enden, Figuren lassen sich wieder ansprechen.

## Offen

- 2.0: Mod-Skripte melden Fehler beim Lesen fremder Inventare.

## Feuer, Rauch und Hitze 🤖

- Durchsicht der Moddaten (Partikel- und Zaubereffekte, Texturnamen) am 24.12.2026 für Hitzeflimmern und Wind an Flammen
  ([../weather-water.md](../weather-water.md#heat-haze-and-wind-on-flames-)); in dieser Mod nicht im Spiel angesehen.
- Eigene Feuer-Effekte: `FIRE_CITY_01/02/03`, `NPCTORCH_FIRE`, `FIRE_FIRETOWER`, `COALGLOW_BIGGER`, `MFX_FIREWAVE_*`, `MFX_EMBER_*`, `MFX_HOLYFLAME_*`, `MFX_MAGICFIRE_HUMAN*_LOOP` (als Feuer erkannt), Rauch `ALC_SMOKE`, `LIGHTSMOKE_SIT`, `FIRE_SMOKE_*`. `MFX_OVERHEAL_*` (Heilung mit Feuertextur) und `FIRE_SWORDWHITE` bleiben ohne Flimmern. Lava-Texturen `KM_LAVA_*`. `FIRE_HOT_SMOKE.PFX` steht in den Welten, ist in den Skripten aber nicht definiert. Kein eigenes Hitzeflimmern.
