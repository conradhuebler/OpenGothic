# OpenGothic, adapted while playing Velaya

![Velaya: a day at the sea](docs/screenshots/58-velaya-day-at-the-sea.jpg)

| | |
|---|---|
| ![Velaya: far view over the sea at sunset](docs/screenshots/56-velaya-far-view.jpg) | ![Velaya: low sun over a meadow](docs/screenshots/57-velaya-evening-sun.jpg) |

## ⬇️ [Download the test build](https://github.com/conradhuebler/OpenGothic/releases/tag/pre-2026-12-31)

[**Linux** (AppImage)](https://github.com/conradhuebler/OpenGothic/releases/download/pre-2026-12-31/OpenGothic-huebler-fork-8c1dcbdd-x86_64.AppImage)
· [**Windows** (zip)](https://github.com/conradhuebler/OpenGothic/releases/download/pre-2026-12-31/OpenGothic-fork-8c1dcbdd-windows-x64.zip)

A pre-release of this fork, not an official OpenGothic release. You need your own copy of Gothic II: Night of the Raven.
The Windows build has not been tested on Windows itself. There is no macOS build yet.

🤖 **AI disclaimer:** what this fork adds on its branch `mods`, code and documentation, is written by AI (mostly Claude,
small parts by other models). A person plays it and reports what goes wrong; much of it has not been confirmed in play.

**Status:** the mod [Velaya](docs/mods/velaya.md) is what OpenGothic is being adapted to here: it is played, and what
breaks or is missing is fixed along the way. Other mods are not tested. They should at least start: see
[How to install](#how-to-install) and [Mods and the PC mod starter](#mods-and-the-pc-mod-starter-mods-branch).

**Added so far,** among many other things:

- [A mod starter](docs/mods.md) that finds and starts mods installed with Spine, and stand-alone ones such as
  The Chronicles of Myrtana: Archolos.
- [Light and darkness](docs/mods.md): darker nights and caves, [sky light by place](docs/sky-visibility.md), torches, lamps
  and fires that light their surroundings.
- [One screen for journal, inventory and character](docs/comfort.md#sammelbildschirm-allview-aus-), with more in each than before.
- [Waves and currents](docs/weather-water.md) on the sea and on flowing water.
- [Weather of many kinds](docs/weather-water.md): April showers and sunshine, storm, fog and graupel, wet land that
  steams as it dries.
- [The view across world borders](docs/distant-lands.md) on the island of Khorinis: the neighbouring lands are seen in
  the distance.

Below follows the README of Gothic Launcher, the base of this fork, with the additions of this branch.

---

# Gothic Launcher

Gothic Launcher is a fork of [OpenGothic](https://github.com/Try/OpenGothic), the open source re-implementation of the Gothic engine.
It plays Gothic, Gothic II: Night of the Raven and The Chronicles of Myrtana: Archolos with modern graphics on PC,
and brings all three to Android phones as one app that downloads, updates and runs them.

You need your own copy of the games: Gothic Launcher contains no game assets or scripts.

[![Latest release](https://img.shields.io/github/v/release/Solessfir/GothicLauncher?style=for-the-badge&label=Gothic%20Launcher)](https://github.com/Solessfir/GothicLauncher/releases/latest)

## Screenshots

| | |
|---|---|
| ![Launcher](docs/screenshots/launcher.jpg) | ![Touch controls](docs/screenshots/controls-touch.jpg) |
| ![Gamepad controls](docs/screenshots/controls-gamepad.jpg) | ![Khorinis](docs/screenshots/khorinis.jpg) |
| ![Combat with target lock](docs/screenshots/combat.jpg) | ![HUD editor](docs/screenshots/hud-editor.jpg) |

## Videos

[![Gothic on Android - Gothic Launcher Trailer](https://img.youtube.com/vi/l3LG_LJXi9k/hqdefault.jpg)](https://youtu.be/l3LG_LJXi9k)
[![Gothic II Running Natively on Android](https://img.youtube.com/vi/-U6La__NiqI/hqdefault.jpg)](https://youtu.be/-U6La__NiqI)

## PC features

On top of upstream OpenGothic:

- **Global illumination:** a world-space probe grid for bounced light (`GI` in the video settings, or `-gi 3`). Needs a GPU with ray tracing.
- **Anti-aliasing and upscaling:** one setting for SMAA, TAA, FSR 2 and DLSS. DLSS is available in Windows builds made with the NVIDIA DLSS SDK.
- **Ray traced sun shadows** (`RT shadows` in the video settings), screen-space sun rays and optional HDR output.
- **Distant detail:** progressive-mesh LODs for far objects and their shadows.
- **Archolos:** Ikarus/LeGo compatibility for The Chronicles of Myrtana, including its crafting, map, music and cutscenes.
- **Controls:** mouse in menus, dialogues, inventories and the journal; gamepad support with rebinding; auto run; target lock and auto lock; damage numbers; rotating quicksaves.

## Mods and the PC mod starter (`mods` branch)

On top of the features above, for playing on Linux. Details and limits in [docs/mods.md](docs/mods.md) (German).
Much of it is checked in test runs only, not in long play.
What in the code and shipped data is specific to one mod or game: [docs/mod-specific.md](docs/mod-specific.md) (German,
🤖 AI-written).

- Loading: every stage is timed in the log, the distant lands are built once per level and started first, and the level's ray tree is built only when the GI method "microrendering" reads it. Measured from the load command to the running game: Velaya 3.0 s to 1.5 s for the first save and 1.2 s to 0.45 s for the next one, Archolos 5.9 s to 2.9 s and 6.4 s to 1.9 s: [docs/loading.md](docs/loading.md) (🤖 measured and compared by pictures in scripted test windows, not played by a human).
- Large levels: the way net is searched by place and can be changed while the game runs (`OG_WayAdd` and others), flowing water can carry swimmers (`[ENGINE] waterCurrent`, off), and a tool measures what a level costs to prepare: [docs/seamless-world.md](docs/seamless-world.md) (🤖, tested without the game only).
- World streaming for levels of 5 km and more (`[ENGINE] worldStreaming`, or `[OPENGOTHIC_STREAM]` in the ini of a mod): plants and decoration exist only as far as the view goes, the ray tracing structure of the level is kept while objects come and go, and far characters think every few frames. Levels of the games and of Archolos run as before: [docs/seamless-world.md](docs/seamless-world.md#baustein-3-nachladen-nach-entfernung-world-streaming) (🤖 ⚙️ rules tested without the game; stressed in the game by the AI with a scripted camera, not played by a human).
- Fire storm: the hero winds up and throws, and the explosion reaches as far as its flames: [docs/firestorm.md](docs/firestorm.md) (AI-written, built, not tested in the game).
- For mod authors: script functions for placed objects, fires, waves of attackers, timers and more, and a ship that can be boarded and sails, and mods that ship without original files: [docs/mod-api.md](docs/mod-api.md) (🤖, not tested in the game).
- Older machines: the game reads the video and system memory at start and picks defaults from them (low quality preset on
  integrated graphics and cards below 4 GB, shadow maps and no ray queries without ray tracing hardware), `[ENGINE]
  textureMaxSize` loads large textures without their finest levels, and memory that loading frees goes back to the
  system. What uses how much video memory and RAM: [docs/performance-lowend.md](docs/performance-lowend.md) (AI-written,
  measured on an RTX 5070 Ti in scripted runs, weaker hardware only simulated, not tested by a person).
- **Shadows far off:** with software ray traced shadows, lamps farther than `lampShadowRange` (60 m) give light without
  shadows, and things farther than `sunShadowRange` (300 m) cast no sun shadow unless they are large; the land always
  does. A night view over Archolos with long light ranges went from 42 to 9 ms per frame (AI-written, measured in
  scripted runs on an RTX 5070 Ti, not tested by a person; [docs/performance.md](docs/performance.md#schatten-in-der-ferne-lampshadowrange-sunshadowrange-)).
- Less work for GPU and CPU: indirect light probes, clouds, waiting for the GPU; optional `cloudsSkipHidden` and `cloudsCoarse`, lamp shadows skipped with no lamp in view (AI-written,
  measured in scripted runs only, [docs/performance.md](docs/performance.md#kernel-optimierungen-zweig-kernels-)).
- **Switches held by a mod:** `[OPENGOTHIC_FORCE]` in the ini of a mod, or `OG_Force` from its scripts, sets
  `[PATCHES]` keys while it runs, without touching the player's settings (AI-written, offline test only, not tested by a
  person, [docs/mod-force.md](docs/mod-force.md)).
- **Hiding in the dark:** enemies and witnesses see less far into the dark, by sun, moon, clouds, roofs, caves, lamps,
  fires and torches; sneaking adds to it (`darkSight`, off; AI-written, offline test only, never seen in the game, not
  tested by a person, [docs/comfort.md](docs/comfort.md#verstecken-im-dunkeln-darksight-aus)).
- **Fire burns:** walking or fighting in the flames of a fire hurts, less with armor against fire (`fireDamage`, off;
  AI-written, offline test only, never seen in the game, not tested by a person,
  [docs/comfort.md](docs/comfort.md#feuer-brennt-firedamage-aus)).
- **Sounds stay in their room:** what comes from a closed room or from under the ground is only faint outside of it,
  and the other way round (`soundRooms`; AI-written, offline test only, not tested by a person,
  [docs/comfort.md](docs/comfort.md#geräusche-aus-räumen-und-unter-der-erde)).
- **Trees of mods you can walk under:** leaves and needles of replacement tree and bush models that lack the
  no-collision flag no longer act as walls; trunks and rocks stay solid (L'Hiver pines;
  [docs/mods.md](docs/mods.md#blätter-und-nadeln-sind-durchlässig); AI-written, offline physics probe only, not tested
  by a person).
- **PC mod starter:** a Qt application that finds your Gothic II installations, the mods installed with Spine and
  both Archolos releases, keeps saves and settings apart per mod and backs up saves before every start.
  Models and textures of one installed mod (for example its trees) can be used in another one by ticking a box
  ("Grafik aus anderen Mods", [docs/mods.md](docs/mods.md#grafik-aus-anderen-mods); AI-written, not tested by a human).
  Its "Gothic" page holds the game's own settings, and menu rows the engine ignores are gone from the menus:
  [docs/gothic-settings.md](docs/gothic-settings.md) (German; 🤖 ⚙️ starter only, the menus not looked at).
  A Python version with the same files is in `scripts/modstarter.py`. Both also list mods of your own that lie in
  `<work folder>/mods/<name>/` (`System/*.ini` and `_work/Data`; AI-written, covered by the starter tests, not tested
  by a person).

  ```sh
  cmake -S tools/modstarter -B build-modstarter -DCMAKE_BUILD_TYPE=Release
  cmake --build build-modstarter --parallel
  build-modstarter/opengothic-modstarter
  ```

  Build the game first (see [Build Instructions](#build-instructions)).
- **Linux AppImage** of this fork with the game and the mod starter in one file, built by
  `packaging/appimage/in-container.sh` (AI-written, not yet tested by a human, see
  [docs/appimage.md](docs/appimage.md), German).
- **Spine mods:** `-overlay <folder>` puts a mod folder on top of the game; more of what mods ask of Ikarus and LeGo.
- **Archolos 2.0** (the release as a game of its own) loads from its untouched folder.
- **Gaps of Archolos 2.0 and Legend of Ahssûn** found in their scripts: quest states, the gambling games, effects and
  knock-outs, item values, video subtitles, putting things down (AI-written, loaded once by the AI, not played by a
  human; what is still missing: [docs/mods/archolos2.md](docs/mods/archolos2.md), [docs/mods/ahssun.md](docs/mods/ahssun.md), German).
- **In-game options** (*Mod-Optionen*, grouped by topic, the same topics in both mod starters): experience bar, sprint, quick loot, inventory tabs and size, large item pictures,
  autosave, compass, item locator and more, built into the engine rather than taken from Union plugins.
- **Backing off parries** and followers walk straight after the hero (AI-written, not seen in the game,
  [docs/comfort.md](docs/comfort.md#rückwärtsgehen-pariert-backparry-an-)).
- **Walk there** instead of "too far away": the hero walks to the chest, bed or lever and uses it, steps into place instead of
  jumping there, sneaking stays sneaking, quick loot walks to the body (`walkToUse`, off; AI-written, not tested in the game,
  [docs/comfort.md](docs/comfort.md#hinlaufen-statt-zu-weit-weg-walktouse-aus-)).
- **Barter trading** as in Gothic 1: both sides build an offer and nothing changes hands before the hero confirms
  (`barterTrade`, off; AI-written, not tested in the game,
  [docs/comfort.md](docs/comfort.md#tauschhandel-wie-in-gothic-1-bartertrade-aus-)).
- **Trader's purse** in the barter: a trader pays out only what he has, renewed each chapter (`traderPurse`, off; AI-written, not tested in the game, [docs/comfort.md](docs/comfort.md#händlerkasse-traderpurse-aus-)).
- **Weapons in a talk:** while lines are spoken the hero can draw and put away weapons and spells, not while the
  answers are shown (`drawInTalk`, on; AI-written, not seen in the game,
  [docs/comfort.md](docs/comfort.md#waffe-und-zauber-im-gespräch-drawintalk-an-)).
- **Dialogue choices blink shut** after each pick, so a pick without a spoken answer is seen, and the lockpicking
  help stands on a dark box (AI-written, not seen in the game, [docs/comfort.md](docs/comfort.md#sichtbare-wahl-im-gespräch)).
- **Light settings in one place:** the page *Licht, Feuer und Nacht → Licht und Dunkelheit* holds night, moon, indirect light and the length of
  day and dusk; the log names settings of `Gothic.ini` that are no longer read (AI-written, not seen in the game,
  [docs/comfort.md](docs/comfort.md)).
- **Computed sky light** (`[PATCHES] skyLight`, off by default): how far daylight reaches into caves and houses is
  computed once per level by tracing rays against its geometry, and takes the place of the rule of "dark caves" and
  of the even light in closed places (AI-written, the numbers checked against a reference of many rays, not seen in
  the game, [docs/sky-visibility.md](docs/sky-visibility.md)).
- **Quality presets** *Niedrig*, *Mittel*, *Hoch* in the mod options and both starters set everything that costs speed
  at once (AI-written, scripted runs only, [docs/comfort.md](docs/comfort.md#qualitätsstufen)).
- **Graphics:** bloom, depth of field, sharpening, swell running from the open sea to the land, whitecaps in wind,
  foam (AI-written, checked by the AI in the game window only, see [docs/weather-water.md](docs/weather-water.md)). Past the edge of an island
  world the sea goes on to the horizon (AI-written, see [docs/weather-water.md](docs/weather-water.md#offenes-meer-)).
- **Distant lands:** Khorinis, the Valley of Mines and Jharkendar see each other on the horizon, as textured height
  fields, finer with trees or coarser and bare (`distantLands`, on; how far: `farView`; `distantLandsDetail`; no camps or buildings
  shown; open water instead of the one range that stood right off the quays of Khorinis). Land cut off by the view distance no longer shows open sea in its place
  L'Hiver Edition (Spine 201) is told by its ground and gets places of its own: its lands lie against each other without a
  strait, and where two hold the same ground one of them is hidden there (not yet seen in the game). With
  `distantLandsBarrier` (off) a neighbour that lies close stands there itself, its own land and trees behind a rock
  cliff in the sea, and an unseen wall in the water keeps one out (wall checked offline against all ways and by
  rays in the game; looked at by the AI in scripted runs only, the cliff still looks made).
  (AI-written, checked offline, not tested by a person, [docs/distant-lands.md](docs/distant-lands.md)).
- **Walk across:** walking off your own land into a neighbour land you have been to before loads that world where you stand
  (`walkAcross`, off). Few places qualify. A swimmer is taken over where the sea of his land ends and that of the neighbour
  goes on: in L'Hiver Edition between Khorinis harbour and the Valley's northwest coast, both ways (AI-written, checked
  offline, triggered by the AI in scripted runs, not tested by a person, [docs/crossing.md](docs/crossing.md)).
- **Level editor:** the `Spacer` target opens a level of the game or a mod under Linux, mounted the way the game mounts
  it; objects and way points can be moved, turned, copied, deleted and added, and the level is saved into a folder of
  its own that the game takes as an overlay (`scripts/welteditor.py`; AI-written, checked by the AI in scripted runs of
  the editor and by a round trip test, not tested by a person, [docs/welteditor.md](docs/welteditor.md), German).
- **Far lands and removing terrain in the level editor:** the editor shows the far lands as the game does; pieces of
  them and of the level's own terrain can be removed and put back (click, brush, box, connected patch, undo), and
  neighbours placed. All of it goes into a text file per level that the game applies on load, the mod's files stay
  untouched. Which levels lie around which now comes from such files (`scripts/farlands`) instead of a table in the
  code. The mod starter has "Welt bearbeiten" and a switch to play with or without the edits (AI-written, checked by
  the AI in scripted runs in L'Hiver and by `FarLandsTests`, not tested by a person,
  [docs/welteditor.md](docs/welteditor.md), German).
  Key `X`, or pulling the middle mouse button on the map, shows the lands in 3D, one above the other with adjustable
  spacing, turned freely with the mouse (view only). Key `U` chooses the far land that lies on land of the level
  itself, as a preview before it is cut from what is drawn (both AI-written, checked by the AI in scripted runs in
  L'Hiver, not tested by a person).
  Key `K` shows a map from above: level, far lands, barrier land and the neighbouring levels in different colours,
  overlaps striped; neighbours are pulled and turned with the mouse, land is removed with box, brush and lasso
  (AI-written, scripted runs only).
  Key `G` or the button "Worlds and layers" lists the levels of the game and mod and opens another one (so does a
  double click on a neighbour's land in the map; unsaved changes are asked about), shows and hides the lands and
  layers one by one for the eye only, and `X` shows the lands stacked one above the other to see where they overlap
  (AI-written, one scripted run in L'Hiver, not tested by a person).
- **Low clouds and ground fog:** banks of cloud drift over the valleys and gather at the horizon, fog lies in the
  hollows in the morning, after rain and in fog weather (`lowClouds`, `groundFog`, percent; partly checked by the AI in
  scripted runs, not by a person).
- **Weather underfoot:** steps crunch on lying graupel and snow and splash in puddles and mud, with the game's own
  sounds (AI-written, not tested by a person, [there](docs/weather-water.md#schritte-bei-wetter-)).
- **Steaming land:** wet ground, puddles and roofs steam in warm sunshine early in the afternoon, thin wisps that rise
  and drift with the wind; the land dries a little sooner then (`steam`, percent; AI-written, checked in scripted runs
  only, [docs/weather-water.md](docs/weather-water.md)).
- **Dusk and horizon:** the afterglow stands where the sun went down, the other side is darker and cool, clouds are
  lit to match, and sky and clouds reach down to the end of the land (checked by the AI on still pictures, not by a
  person).
- **Meadows with grass and flowers:** the engine grows dense grass with daisies, poppies, cornflowers, buttercups,
  bellflowers, clover, yarrow, lady's smock, dandelions and a little St John's wort, and stands of stinging nettles, on green ground, with its own view distance and thinning far
  away (`grassDensity`, `flowerDensity`, `grassDistance`, `grassThinning`; off until switched on; AI-written, checked by the AI in scripted runs, not tested by a person;
  [docs/meadows.md](docs/meadows.md)).
- **Grass gives way:** grass, ferns and bushes bend away from characters walking through them (`grassBend`, on;
  seen in scripted runs by the AI, not played by a person).
- **Sun rays:** light shafts in the air through tree crowns, doorways and rock gaps, also with the software ray traced
  shadows (`sunRays`, percent; checked by the AI in test runs, not tested by a person;
  [docs/weather-water.md](docs/weather-water.md#sun-rays-)).
- **Fog stays in place:** the fog of swamps and the like lies over its place: seen from outside, and looking out of it
  the land beyond is dimmed only by the fog in between (`localFog`, off until switched on; AI-written, checked by the AI
  in scripted runs, not tested by a person; [docs/weather-water.md](docs/weather-water.md#nebel-bleibt-am-ort-)).
- **Light of spells in the hand:** a drawn spell that glows lights the surroundings in its color, less than a torch
  (`spellGlow`, on; AI-written, not tested in the game). Fire and magic arrows shed light too, with their flame, while
  the bow or crossbow is drawn and in flight (same switch; AI-written, not tested by a person).
- **Light of mages and paladins:** at night they hold the Light spell instead of a torch and cast it, gesture and all,
  before a melee in the dark, to be seen only (`mageLight`, on; AI-written, not tested in the game).
- **Heat haze and wind on flames:** hot air wavers over camp fires, torches, candles, lava and the flames of spells;
  outdoors flames, smoke and sparks lean with the wind of the weather (`heatHaze`, percent; checked by the AI in
  scripted runs on frame pairs, not tested by a person;
  [docs/weather-water.md](docs/weather-water.md#heat-haze-and-wind-on-flames-)).
- **Shimmer over hot ground:** in desert worlds the far, sun-heated ground wavers around noon under a clear sky
  (`heatHaze`; checked by the AI in scripted stills, not tested by a person;
  [docs/weather-water.md](docs/weather-water.md#shimmer-over-hot-ground-)).
- **Real fire:** flames of torches, camp fires, hearths and candles as ray-marched volumes with tongues that tear
  off, coloured by Planck's law and brighter than white in the core; on request a simulated flow bends and trails the
  hero's torch and stirs the nearest camp fires. Windows with a real room show the flames behind them (`realFire`, off
  by default; checked by the AI in scripted runs, not tested by a person; [docs/comfort.md](docs/comfort.md#echtes-feuer-realfire-aus-)).
- **Flames in lanterns:** street and wall lanterns stay see-through at night, with a small flickering flame inside
  (computed with `realFire`); the closed glass of oil lamps glows, far off a small warm point stands for each lit lamp
  (`lanternGlow`, on; AI-written, checked by the AI in scripted stills, not tested by a person;
  [docs/comfort.md](docs/comfort.md#flammen-in-laternen-lanternglow-an-)).
- **Gaps in distant mountains:** two options, both off and taking effect when a save is loaded. `rimBackFaces` draws the
  natural rock from behind as well, `rimSlopes` hangs slopes from open mountain edges far from any way (AI-written, not
  tested by a person, never seen in the game yet, see [docs/mountain-rim.md](docs/mountain-rim.md)).
- **Texture streaks:** rock faces the levels smear a texture over, as in the original game, get it laid on anew
  (`fixSmearedTextures`, on; AI-written, not tested by a person, not yet seen in the game,
  [docs/smeared-textures.md](docs/smeared-textures.md)).
- **Windows:** the stained church windows of Odyssee glow and throw their colours onto the floor (`stainedGlass`);
  optionally, windows painted on houses get a room behind the pane and light at night where someone lives
  (`realWindows`, off). With ray query, where the house has a room behind that wall, the window shows it, and from that
  room the street (`realRooms`). People, doors and furniture that moves are seen there too, drawn a second time for the
  window. Rooms are shown up to `windowRange` (120 m); farther off lit windows glow at night (AI-written, not tested
  by a person). Checked by the AI in scripted runs, not tested by a person; see
  [docs/windows.md](docs/windows.md).
- **Smooth textures close up:** walls and ground right before the camera no longer break into hard edged blocks
  under *Texture relief*, and magnified textures are filtered smoothly with a fine computed grain (`smoothTextures`,
  on; AI-written, not tested by a person, [docs/close-up-textures.md](docs/close-up-textures.md)).
- **Normal maps** of texture packs, named as for the D3D11 renderer (`normalMaps`; none ship with the games; tested
  with generated maps in scripted runs, not by a person, [docs/normal-maps.md](docs/normal-maps.md)).
- **Weather:** overcast days, rain, building thunderstorms with branched lightning, gales, fog and April weather (passing showers, sun, gusts and a rainbow), drawn from the day
  or started from the menu. Clouds with shadows drifting over the land, flat (shaped by the game's own sky pictures) or
  as volumes (*3D-Wolken*, off by default). Wet ground, plants and puddles, dry under roofs and in caves; graupel of April showers lies as a thin layer and melts; swimmers ride the
  waves ([docs/weather-water.md](docs/weather-water.md)). No sea inside the hulls of ships and boats, and small boats
  rock a little (AI-written, not tested by a person). Ripples of flowing water drift with it, and waterfalls show where they
  enter a pond (AI-written, see [there](docs/weather-water.md#flowing-water-and-waterfalls-)). Water is clear to look
  into and mirrors at a flat angle, the sun and the moon show in it and in puddles (AI-written, checked on stills only,
  [there](docs/weather-water.md#clear-water-sun-and-moon-in-water-and-puddles-)). Desert worlds (by their name) always have sunshine (not tested). The length of the day is a
  setting, 8 to 16 hours. The moon lights the night and casts shadows (with moon phases; not tested in the game).
- **Teacher preview** (`learnPreview`, on): each lesson shows the new value, the cost and the learning points left, read from
  the mod's own scripts (AI-written, checked offline against the vanilla and Velaya scripts, not tested by a human).
- **Quest items in the journal:** what a running quest still wants you to bring, read from the dialog scripts, for any
  mod (`questNeeds`, off, or only what was mentioned, or all; AI-written, checked offline against scripts, not tested by a
  person, [docs/comfort.md](docs/comfort.md#quest-gegenst%C3%A4nde-im-logbuch-questneeds-aus-)).
- **One screen for inventory, journal, character and crafting** (`allView`, off): the keys for inventory, character and journal open it, in the textures
  and fonts of the game; crafting is read from the scripts and only shown; food, potions and things to open (pouches, packets, shells) are
  used with the screen open, the character view does it (opening not run in the game yet), and health and mana bars show what they would restore (AI-written, checked with scripted runs, not
  by a person, [docs/comfort.md](docs/comfort.md#sammelbildschirm-allview-aus-)).
- **Number keys, quest marks, gathered notice:** items on 1 to 0 (`numberSlots`, off; a filled slot takes over its
  key), quests marked in the combined screen point out their items, and a message once all items of a quest are there
  (`questReady`, off). AI-written, partly checked with scripted runs; the gathered notice not run yet ([docs/comfort.md](docs/comfort.md#schnellpl%C3%A4tze-numberslots-aus-)).
- **Free aim** with bow and crossbow in every Gothic II game (`freeAimAll`, off), and for mods with Gothic Free Aim:
  checked by scripted runs, not played by a person ([docs/comfort.md](docs/comfort.md#freies-zielen-freeaimall-aus)).
- **Bow and crossbow pose** (Gothic II): the archer's weapon follows the aim up and down and to the sides, and without a
  GFA mod the scatter is normally distributed and narrows with the talent. AI-written, not tested by a person
  ([docs/comfort.md](docs/comfort.md#haltung-beim-zielen-mit-bogen-und-armbrust)).
- **Attack input:** short taps and attacks pressed while a movement key is held are no longer lost, a held key counts
  as one press. A strike pressed shortly before the combo window, or while staggered, parrying, drawing or stopping,
  follows as soon as possible (`attackBuffer`, on; AI-written, not tested by a person,
  [docs/comfort.md](docs/comfort.md#schl%C3%A4ge-merken-attackbuffer-an)).
- **Melee reach:** the hero's blows reach 30 cm further than the distance rule alone, so that a flinching target is
  less often just out of reach for the next blow (`meleeReach`; [docs/comfort.md](docs/comfort.md#hiebweite-meleereach-30-cm)).
- **Character movement:** eased transitions, feet on slopes and stairs, leaning into turns and starts, heads turning to
  speakers and the hero, drawn only, gameplay unchanged (`smoothAnims`, `footIk`, `moveLean`, `lookAtPeople`, on; checked
  by scripted runs, not tested by a person, [docs/animation.md](docs/animation.md)).
- **No walking up trees and boulders:** the slope limit now holds on high placed objects too; walking backwards the hero
  went up tree trunks (checked by a harness, not tested by a person,
  [docs/comfort.md](docs/comfort.md#keine-b%C3%A4ume-und-felsen-mehr-hochlaufen-)).
- **Climbing under an overhang:** where a cornice blocked the way straight up, the hero now takes off from a short step
  back (checked by a harness, not tested by a person,
  [docs/comfort.md](docs/comfort.md#klettern-unter-einem-vorsprung-)).
- **Climbing a wall that leans back:** from the ship of Velaya the hero reaches the rock ledge again, although the face
  below it cannot be stood on (scripted runs, not tested by a person,
  [docs/comfort.md](docs/comfort.md#klettern-an-eine-zur%C3%BCckgeneigte-wand-)).
- **Not under the world:** a body stuck in a wall no longer walks through it, and a hero who falls out of the world is
  put back where he last stood (checked by a harness in part, not tested by a person,
  [docs/comfort.md](docs/comfort.md#nicht-unter-die-welt-fallen-)).
- **Head first into deep water:** a jump or drop that ends in deep water dives, without the acrobatics talent
  (`headerDive`, on; not tested in the game, [docs/comfort.md](docs/comfort.md#hechtsprung-ins-wasser-headerdive-an-)).
- **Drawn maps:** the map of the world and of the town can be drawn from the level itself as ink on parchment
  (`generatedMap`, off), with zoom and pan (not tested by a person,
  [docs/comfort.md](docs/comfort.md#gezeichnete-karten-generatedmap-aus-)).
  The hero is shown again on the maps of Velaya.
- **Events of combined animations:** mining ore is heard and sparks again (checked without the game window, not tested
  by a person, [docs/animation.md](docs/animation.md#ger%C3%A4usche-und-funken-beim-erzhacken-anicomb-)).
- **Ways of characters:** the way net now gives the shortest way. Optional: cut corners where the straight walk is free
  (`pathShortcuts`, off) and move characters ahead on long ways that nobody sees (`skipUnseenWalk`, off); scripted runs
  only, not tested by a person ([docs/comfort.md](docs/comfort.md#ecken-abk%C3%BCrzen-pathshortcuts-aus-)).
  Whoever follows you walks straight, or in your steps, where that is free (`followDirect`, on; not tested in the game,
  [docs/comfort.md](docs/comfort.md#folgen-ohne-umwege-followdirect-an-)).
  A character sent to another one takes the way net where the straight walk cannot work, and stuck ones are moved on
  (not tested). As in Gothic, a character far from the hero is found at the destination of its daily routine
  (always on, not tested).
- **Fires only near people:** camp fires, hearths, torches, lamps and candles burn only while a person, orc or goblin
  is close (`fireRadius`, off; checked by scripted runs, not by a person,
  [docs/comfort.md](docs/comfort.md#feuer-nur-bei-leuten-fireradius-aus)).
- **Lights at home:** in a house of the hero's own (so far Velaya's) lamps burn at night and hearths from the evening
  on, with nobody there (`homeLights`, on; not tested in the game,
  [docs/comfort.md](docs/comfort.md#licht-im-eigenen-haus-homelights-an-)).
- **Dodging:** a backstep only escapes a blow by getting out of reach (`dodgeByDistance`; not tested in the game,
  [docs/comfort.md](docs/comfort.md#ausweichen-nur-durch-abstand-dodgebydistance-an)).
- **Loot and inventory:** quick loot including dropped weapons that never takes somebody's property, adjustable item
  markers (size, style, colors by owner, range), scalable inventory with a large turning item picture (AI-written, not
  tested by a person; [docs/comfort.md](docs/comfort.md)).
- **Interface size:** one setting scales menus, journal, inventory, dialogs and displays, windows and text together
  ([docs/comfort.md](docs/comfort.md)).
- **World data:** many properties of mod worlds the engine ignored before (sounds, hidden objects, triggers).

All of this is AI-written; much of it has not been confirmed in play.

## Gallery: mods and graphics on PC (`mods` branch)

Taken on Linux with Gothic II: Night of the Raven and the mods named below; some come from scripted test runs by the AI.
Not all of the features shown are tested in play, and several are options that are off by default (see the lists above).
Game and mod content belongs to its owners.

| | |
|---|---|
| ![Archolos: sunset over the mountains, haze in the valleys](docs/screenshots/47-archolos-sunset.jpg)<br>Archolos: sunset over the mountains, haze in the valleys | ![Archolos: the town above the sea](docs/screenshots/44-archolos-town-sea.jpg)<br>Archolos: the town above the sea |
| ![L'Hiver: the coast under a storm sky](docs/screenshots/49-lhiver-storm-coast.jpg)<br>L'Hiver: the coast under a storm sky | ![Velaya: waves at the quay, land on the horizon](docs/screenshots/50-velaya-harbour-waves.jpg)<br>Velaya: waves at the quay, land on the horizon |
| ![Velaya: view from the lighthouse](docs/screenshots/20-velaya-lighthouse-view.jpg)<br>Velaya: view from the lighthouse | ![Velaya: Khorinis from the lighthouse at night](docs/screenshots/55-velaya-lighthouse-night.jpg)<br>Velaya: Khorinis from the lighthouse at night |
| ![Gothic II: lit windows with rooms behind them at night](docs/screenshots/27-gothic2-lit-windows.jpg)<br>Gothic II: lit windows with rooms behind them at night | ![Odyssee: stained church windows throwing colour onto the floor](docs/screenshots/25-odyssee-stained-glass.jpg)<br>Odyssee: stained church windows throwing colour onto the floor |
| ![Odyssee: the desert down to the village and the far cliffs](docs/screenshots/59-odyssee-desert-far-view.jpg)<br>Odyssee: the desert down to the village and the far cliffs | ![Odyssee: the same view at night, lights at the other end](docs/screenshots/60-odyssee-desert-night.jpg)<br>Odyssee: the same view at night, lights at the other end |
| ![Legend of Ahssûn: town and mountains from a ledge in April weather, graupel on the land](docs/screenshots/40-ahssun-ledge-april-1.jpg)<br>Legend of Ahssûn: town and mountains from a ledge in April weather, graupel on the land | ![Legend of Ahssûn: the town from a ledge at night, its lights](docs/screenshots/42-ahssun-ledge-night.jpg)<br>Legend of Ahssûn: the town from a ledge at night, its lights |
| ![Velaya: by day the camp fire rests, only embers and smoke](docs/screenshots/54-velaya-campfire-day.jpg)<br>Velaya: by day the camp fire rests, only embers and smoke | ![Velaya: the same camp fire at night](docs/screenshots/51-velaya-night-campfire.jpg)<br>Velaya: the same camp fire at night |
| ![Gothic II: April weather on the shore](docs/screenshots/52-gothic2-april-shore.jpg)<br>Gothic II: April weather on the shore | ![Gothic II: head first into the water](docs/screenshots/53-gothic2-dive.jpg)<br>Gothic II: head first into the water |
| ![Velaya: inventory, journal, character and crafting on one screen](docs/screenshots/28-velaya-combined-screen.jpg)<br>Velaya: inventory, journal, character and crafting on one screen | |

## Android features

- **One app for three games:** Gothic, Gothic II: Gold Edition and Archolos side by side, each with its own saves and settings.
- **Steam and GOG downloads:** sign in with Steam or GOG and download the games you own. Archolos is free on Steam and is added to your library there.
- **Import your own copy:** a game folder, a ZIP or GOG's offline installer.
- **Touch controls:** an invisible movement stick, gestures for potions, sneaking, first person, quicksave and quickload, target lock by dragging Attack, and a HUD editor.
- **Gamepads:** full controller support with rebinding and equipment, character and system wheels.
- **Launcher:** self-updates, save backup and restore, bug reports from the app, and English, German, Polish, Russian and Spanish.

Requires an ARM64 phone with Vulkan 1.1.

## How to install

### Android

1. Install `GothicLauncher-arm64.apk` from the [latest release](https://github.com/Solessfir/GothicLauncher/releases/latest).
2. Sign in with Steam or GOG and download a game, or import your own copy under **Import game files**.

See the [Android guide](android/README.md) for importing game files, [touch controls](android/TOUCH.md), [gamepad controls](android/CONTROLLER.md), [settings](android/CONFIGURATION.md) and save transfer.
Use clean game files without Union or Windows DLL plugins, which are unsupported and can break the game.
Never redistribute APKs containing the game's copyrighted files.

### PC

Releases carry only the Android app. On PC, [build Gothic Launcher from source](#build-instructions) and start it with the path to your game:

- **Windows:** `Gothic2Notr.exe -g "C:\Program Files (x86)\Steam\steamapps\common\Gothic II"`. Common install paths are detected automatically.
- **Linux:** `Gothic2Notr -g "~/.local/share/Steam/steamapps/common/Gothic II"`
- **MacOS:** `Gothic2Notr.sh -g "<path to Gothic II>"`, or put the game in `~/Library/Application Support/OpenGothic`.

If nothing happens, look for `invalid gothic path` in `log.txt` and check the `-g` path.
Add `-g1` for Gothic 1 and `-game:<modfile.ini>` for mods (see [Modifications](#modifications)).

Supported systems are Windows (DX12, Vulkan), Linux (Vulkan) and MacOS (Metal).
OpenGothic is built for modern graphics hardware; don't expect it to run well on low-end or outdated GPUs.

## Modifications
Mods can be installed as usual. Provide the `modfile.ini` to OpenGothic via the `-game:` parameter to play. Example:

`Gothic2Notr.exe -game:Karibik.ini`

### What's working?
Content mods (retexture/reworld/animations) that only rely on regular scripting.
Ikarus/LeGo is supported as far as The Chronicles of Myrtana: Archolos needs it; other mods that use it may still break.

### What's not?
- Union (32 bit and Windows only, [not possible](https://github.com/Try/OpenGothic/issues/195))
- DX11 Renderer - same as Union, but don't worry - OpenGothic has nice graphics out of the box
- AST sdk
- Ninja

## Build Instructions
### Windows
Install the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home#windows) and [MSYS2](https://www.msys2.org/), then in the **MSYS2 MINGW64** shell:
```bash
pacman -S git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-glslang
git clone --recurse-submodules https://github.com/Solessfir/GothicLauncher.git
cd OpenGothic
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --target Gothic2Notr
cp "$MINGW_PREFIX/bin/libgcc_s_seh-1.dll" "$MINGW_PREFIX/bin/libstdc++-6.dll" "$MINGW_PREFIX/bin/libwinpthread-1.dll" build/opengothic/
```
Executables can be located at `OpenGothic/build/opengothic`. This is the setup the CI uses.

Visual Studio 2022 with the C++ workload can open the folder directly (`CMakeSettings.json`); the Vulkan SDK provides `glslangValidator`.
For DLSS, build with Visual Studio and pass `-DOPENGOTHIC_DLSS_SDK=<path to the NVIDIA DLSS SDK>`.

### Linux
Install dependencies:
* Ubuntu 20.04/22.04 and their derived distros
```bash
source <(cat /etc/os-release | grep UBUNTU_CODENAME)
# latest Vulkan SDK provided externally as Ubuntu packages are usually older
wget -qO - http://packages.lunarg.com/lunarg-signing-key-pub.asc | sudo apt-key add -
sudo wget -qO /etc/apt/sources.list.d/lunarg-vulkan-${UBUNTU_CODENAME}.list http://packages.lunarg.com/vulkan/lunarg-vulkan-${UBUNTU_CODENAME}.list
sudo apt update
sudo apt install vulkan-sdk

# distro-provided packages
sudo apt install git cmake g++ glslang-tools libvulkan-dev libasound2-dev libx11-dev libxcursor-dev
```

* Arch
```bash
sudo pacman -S git cmake gcc glslang vulkan-devel alsa-lib libx11 libxcursor vulkan-icd-loader libglvnd
```

* Fedora
```bash
sudo dnf install git cmake gcc-c++ glslang vulkan-loader-devel alsa-lib-devel libX11-devel libXcursor-devel vulkan-validation-layers-devel libglvnd-devel
```

* NixOS
```bash
# use the dev flake
cd linux/flake   
nix develop
```

#### Compilation
```bash
# 1st time build:
git clone --recurse-submodules https://github.com/Solessfir/GothicLauncher.git
cd OpenGothic
cmake -B build -DBUILD_SHARED_LIBS=ON -DCMAKE_BUILD_TYPE:STRING=RelWithDebInfo
make -C build -j $(nproc)

# following builds:
git pull --recurse-submodules
make -C build -j $(nproc)
```
Executables can be located at `OpenGothic/build/opengothic`.

### MacOS
```bash
brew install glslang
git clone --recurse-submodules https://github.com/Solessfir/GothicLauncher.git
cd OpenGothic
cmake -H. -Bbuild -DCMAKE_BUILD_TYPE:STRING=RelWithDebInfo
cmake --build ./build --target Gothic2Notr
```
Executables can be located at `OpenGothic/build/opengothic`.

### Android
Install dependencies: JDK 17, Gradle 8.9, CMake 3.22.1 or newer, Ninja and the Android SDK with SDK 35, build-tools 35.0.0, NDK 27.0.12077973 and SDK CMake 3.22.1.
Set `JAVA_HOME`, `ANDROID_HOME` and `VULKAN_SDK`. Put Gradle, Ninja and the host Vulkan SDK's `glslangValidator` on `PATH`. 
Vulkan headers come from the host SDK; Android links the NDK's Vulkan loader.
```bash
cmake -S . -B build/android -G Ninja -DCMAKE_TOOLCHAIN_FILE=/path/to/ndk/build/cmake/android.toolchain.cmake -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 -DCMAKE_BUILD_TYPE=Release
cmake --build build/android --target OpenGothic-apk
```
Details on APK build and ADB game-file setup are documented in [android/README.md](android/README.md).


## Available Graphic options

The game menu in Gothic 2 is done by scripting. While the original graphics settings do not apply to current-gen graphics, the engine redefines meaning for some tweakables:

* `Settings` -> `Extended configuration`
  *  `Cloud Shadows` mapped to SSAO
  *  `Radial Fog` mapped to volumetric fog and sun rays
  *  `Reflections` reused, for screen space reflections
* `Settings` -> `Video settings`
  *  Internal rendering resolution for 3D: 100%, 75% or 50%. UI and text are always rendered at full resolution.
  *  `Show FPS`: the frame rate in the top left corner
  *  `Anti-aliasing`: Off, SMAA Medium, SMAA Ultra, TAA, FSR or DLSS. FSR and DLSS also upscale; TAA, FSR and DLSS need a restart.
  *  `GI` and `RT shadows`: bounced light and traced sun shadows, on GPUs with ray tracing
* Application command line:
  *  Ray tracing: setting affects only capable hardware, off by default for igpu's, add `-rt 1` to enable
  *  Shadows: software ray-traced shadows are the default on discrete GPUs with mesh shaders and ray tracing; `-rtsm 0` turns them off

Rendering distance is not customizable. Android settings are listed in [android/CONFIGURATION.md](android/CONFIGURATION.md).

## Command line arguments
| Argument(s)                    | Description                                                                        |
| ------------------------------ | -------                                                                            |
| `-g <path>`                    | path containing the Gothic game data                                               |
| `-game:<modfile.ini>`          | game modification manifest (GothicStarter compatibility)                           |
| `-nomenu`                      | skip the main menu                                                                 |
| `-devmode`                     | enable marvin mode at the start of the game                                        |
| `-w <worldname.zen>`           | startup world; newworld.zen is the default                                         |
| `-save <number>`               | load save_slot_<number>.sav on start                                               |
| `-save q`                      | load the quicksave (save_slot_0.sav) on start                                      |
| `-save q<number>`              | load the rotating quicksave save_quick_<number>.sav on start                       |
| `-lastSave`                    | load the newest save on start, or show the main menu if there is none              |
| `-window`                      | windowed mode                                                                      |
| `-camera <pitch> <yaw> <zoom>` | camera after loading: degrees, yaw relative to the player, zoom 0..1               |
| `-time <hh:mm>`                | time of day after the first load                                                   |
| `-benchmark`                   | run the benchmark                                                                  |
| `-v`, `-validation`            | enable validation layers for the graphics API                                      |
| `-dx12`                        | use DirectX 12 instead of Vulkan (Windows only)                                    |
| `-g1`, `-g2c`, `-g2`           | assume a Gothic 1, Gothic 2 classic or Gothic 2 Night of the Raven installation    |
| `-rt <boolean>`                | enable or disable ray queries                                                      |
| `-gi <number>`                 | ray-traced global illumination method, 0 is off, 3 is the world-space probe grid   |
| `-ms <boolean>`                | enable or disable meshlets                                                         |
| `-vsm <boolean>`, `-rtsm <boolean>` | enable or disable virtual shadow maps or software ray-traced shadows          |
| `-aa <number>`                 | anti-aliasing: 0 off, 1 medium, 2 ultra; overrides the game setting                |
| `-taa <0\|1>`                  | temporal anti-aliasing instead of SMAA (experimental)                              |
| `-dlss <0\|1>`                 | upscale with DLSS when available, FSR2 otherwise (with `-taa 1` and a reduced resolution) |
| `-rtshadows <0\|1>`            | ray traced sun shadows, characters from the shadow maps (ray query)                |
| `-scale <50..100>`             | render resolution in percent, overrides the game setting                           |
| `-help`, `-h`, `-?`            | show this help                                                                     |

## License

Licensed under the [MIT License](LICENSE).
