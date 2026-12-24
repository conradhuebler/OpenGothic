# Wetter und Wasser

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

## Was es gibt
- **Tageswetter** (`weather=1`): aus der Tagesnummer gezogen (klar, bedeckt, Regen, Gewitter, Sturm, Nebel), Anteile
  einstellbar. Je Tag ein Zeitfenster von 2 bis 7 Spielstunden (Gewitter: 45 bis 75 Minuten); außerhalb davon
  und an klaren Tagen ziehen lockere Wolken, ganz wolkenlos ist nur etwa jeder zehnte Tag. Spielstände brauchen dafür nichts.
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
  Gewitterwolke. **Verzweigte Blitze** mit Donnerverzögerung nach Entfernung.
- **Schäfchenwolken** (Altocumulus): an zwei von fünf Tagen ziehen bei heiterem Wetter für einige Stunden Felder kleiner
  Wolkenballen in 4200 m Höhe durch, mal wenige, mal ein Himmel voll. Ob und wann, steht im Tageswetter
  (`Weather::fleece`). Gezeichnet als dünne Schicht in voller Auflösung (`cloudFleece` in
  `shader/sky/cloud_deck.glsl`), nicht als Volumen, und unabhängig von `clouds3d`. Sie werfen keinen Schatten und
  erscheinen nicht in Spiegelungen.
- **Mondphasen und Mondbahn** (`moonPhases`, an): Monat von 29,5 Tagen; der Mond geht wie die Sonne auf und unter,
  um seine Phase später (Vollmond bei Sonnenuntergang), und steht im Monatslauf höher und tiefer. Das Nachtlicht folgt
  Phase und Höhe. Nicht im
  Spiel geprüft.
- **Nebel:** Schwaden wechselnder Dichte (`fogStrength`), örtliche Nebelzonen der Welten, Regler für den blauen Dunst
  (`hazeStrength`).
- **Nasses Land** (`wetness=1`, Stärke `wetnessStrength`): Regen macht alles unter freiem Himmel dunkler und
  glänzend, binnen etwa 40 Sekunden. Nach dem Regen trocknet es in rund 10 Minuten, bei Sonne und Wind in einem
  Drittel der Zeit, fleckig statt gleichmäßig.
- **Pfützen** erscheinen erst nach etwa drei Minuten starken Regens, füllen sich dann über vier weitere und halten
  rund eine halbe Stunde. Sie liegen auf flachem
  Boden, wo ein an die Welt gebundenes Rauschen und, soweit bekannt, die Mulden des Geländes sie hinlegen, und stehen
  zuerst in den dunklen Fugen der Textur. Sie spiegeln Himmel und Sonne, mit eingeschalteter Bildschirmspiegelung
  (Wasserspiegelung des Spiels) auch die Umgebung. Tropfenringe im Regen, auch auf Seen und Meer.
- **Trocken unter Dächern und in Höhlen:** eine Karte der höchsten Fläche der Welt über jedem Ort (1 m je Zelle, beim
  Laden aus dem Weltmesh gebaut, `common/graphics/roofmap.h`). Was deutlich darunter liegt, bleibt trocken.
- **Nässe ohne Spielstand:** beim Laden und nach dem Schlafen wird sie aus dem Tageswetter der letzten 24 Stunden
  nachgerechnet. Von Hand gestartetes Wetter geht dabei nicht ein.
- Zwei Vollbilddurchläufe (`shader/lighting/wet_surface.frag`, `wet_reflection.frag`); bei trockenem Land läuft
  keiner.
- **Meer** (`waterCoast=1`): Wellen laufen auf die Küste zu und brechen, Schaum mit Löchern, Höhe nach Wetter
  (`seaStrength`). Schwimmende werden auf Wellenhöhe gezeichnet, optional schneller mit den Wellen (`waveSwim`).
Below 100 % the setting works with its cube (50 % is an eighth of the full haze), above it linearly; not tested.

## Geprüft
- Von Conrad im Spiel bestätigt (23.12.2026): Gewitter sieht gut und richtig dunkel aus; Mitschwimmen auf den
  Wellen funktioniert; der Sturm ist gut, die
  Baumbewegung mit Biegen vom Fuß aus ist besser als das frühere Kippen.
- Nasses Land, von der KI im Spielfenster geprüft (Hauptspiel, Khorinis, 3440x1384, RTX 5070 Ti, Mesh-Shader,
  bindless, Software-Strahlenschatten): Stadt und Wiese nass gegen trocken; Pfützen mit Spiegelbild; Tropfenringe auf
  Pfützen. Mit eingefärbter Nässe: nichts nass in Rathaus, Hafenkneipe, Taverne, Xardas' Turm und fünf Höhlen; durch
  Tür und Höhleneingang ist das nasse Land draußen zu sehen. Gemessen: 0,5 bis 0,6 ms je Bild im Regen, 0 trocken.
  Mit von Hand gestartetem Regen mitgeschrieben: nass nach unter einer Minute, Pfützen halb voll nach gut zwei (vor der
  Verzögerung um drei Minuten, diese ist nicht im Spiel geprüft).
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
- Nasses Land, nicht geprüft: Tropfenringe auf Seen und Meer aus der Nähe; das Trocknen über die Zeit im Spiel;
  das Nachrechnen nach Laden und Schlafen; andere Schattenverfahren als die Software-Strahlenschatten; Mods.
- Nasses Land, Grenzen: Das Bild kennt kein Material, also dunkelt alles gleich (Stein wie Haut und Metall).
  Gebäude, die Objekte statt Teil des Weltmeshs sind (Zelte, manche Hütten in Mods), gelten nicht als Dach. Bäume
  halten keinen Regen ab. Unter einem Schrägdach kann ein Balken dicht unter der Dachhaut als nass gelten (in einem
  von vier geprüften Häusern ein Streifen, 0,4 % des Bildes). Pfützen spiegeln nicht, was außerhalb des Bildes liegt.
- Wellen ändern nur die Darstellung, nicht die Kollision. Seen und Teiche haben keine
  Küstenwellen.

## Gras weicht aus 🤖

`[PATCHES] grassBend` (an; Menü *Mod-Optionen*, Starter): Gras, Farne, kleine Pflanzen und Büsche biegen sich vor dem
Helden und vor bis zu elf nahen Figuren zur Seite, und hinter Gehenden schwingen sie zurück.

- Welche Pflanzen nachgeben, entscheidet der Meshname (`GRASS`, `BUSH`, `FARN`, `PLANT`, `WEED`, `REED` u. a.) und eine
  Höhe bis 4,5 m. Bäume, Steine, Wurzeln, Stümpfe und hängende Pflanzen bleiben unbewegt.
- Die Weizenfelder im Hauptspiel geben nicht nach: Sie gehören nach bisherigem Stand zum Weltmesh, nicht zu Objekten.
  Die Ursache ist vermutet, nicht geprüft.
- Vorbild ist die Funktion des D3D11-Renderers für Gothic; von dessen Code wurde nichts übernommen.
- Geprüft von der KI im Spielfenster (Hauptspiel, Wiese bei Khorinis): Bilder mit und ohne Wirkung im selben
  Spieltakt, Biegen folgt dem gehenden Helden und klingt hinter ihm ab. Velaya: nur die Meshnamen.
- Kosten: auf einer RTX 5070 Ti bei 3440x1384 nicht messbar (unter 0,01 ms je Bild).
- **Nicht geprüft:** von Menschen; bewegte Bildfolgen mit TAA/FSR; Strahlenschatten-Verfahren außer den
  Software-Strahlenschatten; andere Mods.

## Tiefe Wolken und Bodennebel 🤖

`[PATCHES] lowClouds` und `groundFog` (Prozent, 0 bis 200, Standard 100, 0 aus; Menü *Mod-Optionen*, Starter). Beides
hängt nicht am Schalter für das Zufallswetter.

- **Bodennebel** liegt flach über dem Land und dicker in weiten Senken, auch über dem Wasser. Er kommt morgens (um den
  Sonnenaufgang, nicht an jedem Tag gleich), nach Regen (mit der Nässe) und bei Nebelwetter; mittags an trockenen Tagen
  keiner.
- **Tiefe Wolken** sind Bänke aus Rauschen, 25 bis 105 m über der weiträumigen Höhe des Geländes. Sie ziehen mit dem
  Wind über Täler und sammeln sich zum Horizont hin. Wie viele, hängt von Tag und Wetter ab.
- Keine in Wüstenwelten, unter Wasser, in Räumen und tief unter der Oberfläche (Höhlen).
- Die Höhen kommen aus dem Weltmesh (samt Wasser), beim Laden grob gerastert (`RoofMap::level`). Gebäude und Felsen,
  die Objekte sind, zählen nicht.
- Ein Vollbilddurchlauf in halber Auflösung (`shader/sky/low_fog.frag`), danach nach Tiefe hochgerechnet.
- **Grenzen:** Durchsichtige Flächen und Partikel werden nach der Tiefe dahinter benebelt, wie beim Dunst: Eine Flamme
  vor fernem Hintergrund bekommt etwas zu viel Nebel. Keine Schatten, keine Spiegelung im Wasser, kein Licht von Fackeln.
  Nicht im Pathtracing-Modus.
- Vorbild ist der D3D11-Renderer für Gothic; von dessen Code wurde nichts übernommen.

## Horizont und Dämmerung 🤖

- **Unter dem Horizont** setzen sich Himmel und Wolken fort wie knapp darüber (`cloudEyeView`). Die flache Spielwelt
  endet, oft unter Augenhöhe; vorher lag dort zwischen Land und Wolken der Boden des Himmelsmodells. Die 3D-Wolken
  werden 30 km weit verfolgt, darunter (etwa 3 Grad über dem Horizont) gehen sie in ein gleichmäßiges Band über.
- **Himmel bei tiefer Sonne** (`duskShade`): zur Sonne hin heller und am Horizont rötlich, gegenüber dunkler und
  kühl, tief unten der Erdschatten. Der Dunst folgt. Tagsüber unverändert. Die Faktoren sind nach Augenmaß gesetzt.
- **Wolken bei tiefer Sonne** (`cloudAtDusk`): gegen den hellen Horizont dunkel mit rötlichen dünnen Rändern, auf der
  dunklen Seite heller als der Himmel und von unten angestrahlt. Sie sehen die Sonne etwas länger als der Boden
  (rund eine halbe Spielstunde nach Sonnenuntergang), danach stumpf blaugrau, nachts halb durchsichtig. Farbige Ränder sind begrenzt.
- Geprüft von der KI im Spielfenster (Hauptspiel, 3D-Wolken an, Standbilder von 19:00 bis 20:55, zur Sonne und von
  ihr weg, Mittag und bedeckt aus großer Höhe). **Nicht geprüft:** von Menschen, die Morgendämmerung, flache
  Wolkendecke (3D-Wolken aus), Gewitterwolke bei tiefer Sonne, Bildfolgen in Bewegung, Velaya.

## Desert worlds

In a desert the sun shines: no clouds of the weather, no rain, storm, gale or fog, no wetness, a light breeze. Weather
started from the menu or the console does nothing there. A world is a desert when its file name contains `DESERT`,
`VARANT` or `WUESTE` (of the installed worlds: `DESERTOFVARANT.ZEN` and `WESTVARANT.ZEN` of Odyssee), or a part of
`[PATCHES] dryWorlds` in `Gothic.ini`. The thin clouds of the game's own sky textures stay.

State: builds; **not tested** in the game.

## Day length

`[PATCHES] dayLength` (menu *Mod-Optionen*, starter) sets the hours of sunshine, 8 to 16, the same before and after
13:00; default 14 (6:00 to 20:00). Before, the sun rose at 4:45 and set at 21:33. Routines of the characters and the
change between day and night music keep their own hours. State: seen by the user in play with the default of 14 hours (better than before); other lengths **not tested**.

## Dusk and the moon by day

The direct sun fades over the last hour before sunset (before: within about 17 seconds at the horizon). With moon
phases on, a risen moon is seen pale by day. State: the soft sunrise seen by the user in play; sunset and the moon by day **not tested**.

## Moonlight 🤖

With moon phases on, the moon is a light of its own at night, with shadows (`[PATCHES] moonLight`, menu
*Mod-Optionen*, starter; percent, 0 to 200, default 100).

- It comes in after the sun has set and its direct light is gone, and fades in while the sun sinks further; the
  direction of the shadows changes while both give no light. Pale and a little blue, scaled by the lit share of the
  disc, none with the moon below the horizon, taken away by the clouds of the weather like the sun.
- Only the direct light and its shadows follow the moon (software and ray-query shadows, shadow maps, virtual shadow
  maps, water glitter, wet ground, probe bounce). Sky, stars, clouds and the haze stay with the sun.
- Without moonlight (new moon, moon down, 0 percent, moon phases off) nothing is traced or drawn, as before. With it,
  the shadows cost at night what they cost by day.
- Indoors and in caves the shadows keep it out.

State: builds, starter tests pass; Moon shadows at night seen by the user in play; the rest **not tested**. Brightness and colour are estimated, not tuned by eye;
frame time not measured.


## Sun rays 🤖

Rays of light in the air: through tree crowns, doorways, cave mouths and rock gaps, strongest with a low sun and
looking towards it, by night faintly from the moon (`[PATCHES] sunRays`, menu *Mod-Optionen*, starter; percent, 0 to
300, default 100, 0 for none). Needs `Radial Fog` in the game's settings, which is on by default.

- **What was there, and why it showed nothing:** the screen-space sun rays and the fog that takes shadows both ran
  only with a shadow map. On the desktop no shadow map resolution is set, and with the software ray traced shadows
  none is needed, so the fog fell back to its plain form and neither ran. Where they did run they were weak: the fog
  samples the way to the far plane in 32 steps, so a tree in front of the sky falls between the steps, and it scales
  with `hazeStrength` (at 40 % about a sixteenth is left).
- **The far shadow layer for the haze:** with the software ray traced shadows and `sunRays` above 0 the far layer
  (about 100 m around the camera, 2048 pixels) is drawn again, for the fog and the rays only. The fog takes shadows
  again, which the code provides for these shadows; in the barn that was checked, fog weather no longer fills the room.
- **Rays in the near air** (`shader/sky/sun_rays.comp`, `sun_rays_blur.comp`, `sun_rays.frag`): at half resolution,
  24 steps along each view ray through that shadow layer, up to 120 m, dense near the camera; a dithered start, taken
  out again by a blur that keeps to the depth; put into the picture at full resolution. Lit air adds light, shadowed
  air takes some from what is behind it, so the open sky keeps its colour and open land gets no veil.
- **Weather:** the clouds of the weather shadow the rays where they shadow the land, so none under a closed deck or in
  rain. Fog weather makes them much stronger, `hazeStrength` a little (half is left at 0 %).
- **Sources:** marching a shadow map with interleaved sampling after Tóth and Umenhoffer, "Real-time Volumetric
  Lighting in Participating Media", Eurographics 2009 Short Papers, doi:10.2312/egs.20091048. Shape of the scattering
  after Henyey and Greenstein, "Diffuse radiation in the Galaxy", The Astrophysical Journal 93, 70 (1941),
  doi:10.1086/144246. Upsampling after Kopf, Cohen, Lischinski and Uyttendaele, "Joint bilateral upsampling", ACM
  Transactions on Graphics 26(3), 2007, doi:10.1145/1276377.1276497. No code was taken from other renderers.
- **Checked by the AI in the game window** (3440x1384, RTX 5070 Ti, software ray traced shadows, haze at 40 %), each
  against the setting at 0: main game, low sun behind a tree; a barn door with the evening sun in it; open land at
  noon towards and away from the sun (no visible difference); overcast and rain (no rays); fog weather; night with
  the moon up (a faint glow); Velaya in the evening towards the sun and away from it. Two frames a second apart with
  a still camera differ by 0.55 % with rays and 0.49 % without.
- **Measured** there, GPU time per frame: rays 0.11 ms, far shadow layer 0.11 ms, screen-space rays 0.12 ms (only
  with the sun near the picture), fog with shadows 0.23 ms more than the plain fog: about 0.6 ms together.
- **Not tested:** by a person in play; while walking and turning (stills only); classic shadow maps; other screen
  sizes and graphics cards; windows (those of the main game are closed pictures, nothing shines through); the
  strengths above 100 % beyond a few stills.
- **Limits:** no rays with virtual shadow maps (no far layer to march) or path tracing; none on Android. Rays between
  the clouds across the land are not made: the march ends at 120 m, and the screen-space rays take the clouds for
  bright sky. The rays do not reach under water. A moon low over the horizon gives none.

## Lakes and the wind

Waves and ripples of lakes and ponds follow the wind of the weather: half of what the level sets on a calm day, twice
as much in a gale. The sea keeps its own rule. In- and outflow are not considered: the levels do not say where water
comes from. State: builds; **not tested** in the game.

## The moon in the water

The disc of the risen moon is mirrored in water at night, drawn out into a path by the waves; weaker under clouds and
for a thin moon. Spider webs that a level adds to the picture are blended instead, and water mirrors the night sky as
`nightBrightness` says. The webs no longer glow (seen by the user in play); the mirrored moon is **not tested**.
as much in a gale. The sea keeps its own rule. Flowing water and waterfalls: next section. State: builds;
**not tested** in the game.

## Flowing water and waterfalls 🤖

Part of `waterRipples` and `waterFoam`, no setting of its own.

- **Flowing water** (material of the group water with a moving texture): the ripples drift the way the texture moves
  and no longer follow the wind. The direction is taken per pixel from how position and texture coordinate change
  across the screen, so it also works for water made of objects. Speed of the drift: the same everywhere. Where the
  water falls almost straight down there are no drifting ripples.
- **Waterfalls into still water:** rings spread from the foot of the fall, with choppy water and foam right under
  it, fading with distance. The feet are found at load time from the world mesh (`common/graphics/fallmap.cpp`,
  `shader/water/flow.glsl`): steep polygons with a moving texture, of the group water or with `WFALL`/`WATERFALL` in
  the name, that meet the level of still water. The shader gets the six nearest within 150 m.
- **Which worlds have what** (read from the world files): water of the group water that flows only in the Valley of
  Mines (river) and in the desert of Odyssee; Khorinis, Jharkendar, Velaya and Archolos have none, their streams
  are either still water or not water to the engine. Waterfalls ending in a pond: Khorinis (12 feet), Velaya (same),
  Jharkendar (3), Valley of Mines (30), Archolos (58); none found in the desert of Odyssee.
- **Not implemented:** waterfalls made of objects (vobs) instead of the world mesh; none were found by name in
  Khorinis, Jharkendar and Velaya. Rivers drawn without the water group keep their look. Waves of the mesh are
  unchanged.
- **Cost:** a load-time pass of 1 to 10 ms in its own thread; per water pixel a loop over six entries, more only near
  a fall and on flowing water. Measured (3440x1384, RTX 5070 Ti) at the Khorinis pond: water pass 0.50 ms instead
  of 0.36 ms. Cost on flowing water not measured.
- **Checked by the AI in the game window** (temporary camera hook, not committed): Khorinis pond with and without the
  inflow (foam and choppy water at the foot; the rings are faint in stills); desert river of Odyssee, three places,
  two frames 60 ms apart from above: the ripple pattern moves downstream at about 1 m/s, 0 to 14 degrees off the
  direction of the texture. The direction computed from the world files points downhill on nearly all moving water.
- **Limits:** in the Valley of Mines the river has a second, moving texture drawn over the water, which hides most of
  the ripples. In the clear, shallow desert river the drift is hard to see from a distance.

State: builds; **not tested** by a person, neither in play nor while walking or turning.
