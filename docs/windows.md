# Windows 🤖

Settings, all under `[PATCHES]`, in the menu *Mod-Optionen → Landschaft → Fenster* and in the starter:

| Setting | Default | What it changes |
|---|---|---|
| `stainedGlass` | 100 (percent, 0..200) | translucent window glass of the level: glow, coloured light; 0 leaves it as the level has it |
| `realWindows` | 0 (off) | windows painted on walls and window frames of the game behave as windows |
| `realRooms` | 1 (on), `Gothic.ini` only | with `realWindows` and ray query: where the level has a room behind the window, it shows that room |
| `realWindowsMode` | 0 | with `realWindows`: 0 computes what a window shows, 1 cuts an opening and lays glass over it; applies when a save is loaded |
| `innerWindows` | 0 (off) | with `realRooms`: windows on the inner face of a wall where only the facade has one |
| `windowRange` | 120 (m, 50..300) | with `realWindows`: how far painted windows have their rooms; farther off lit ones only glow |

## What the game data has

- **Base Gothic II, Velaya and the other installed mods have no translucent glass.** All their window textures are
  opaque (alpha 255). Their windows are pictures on walls, or a pane with a wooden or stone frame hung on a wall
  (`NW_CITY_WINDOW_{WOOD_IN,WOOD_OUT,STONE_OUT}`, texture `OBJ_CITY_WINDOWSTONE_01`). Velaya uses the textures of the
  base game.
- **Odyssee has one glass material:** `KB_WINDOW_04`, the stained church windows, drawn as *multiply*. They are used in
  the catacomb halls by the paladins' crypt on Khorinis (world `MODNEWWORLD`), and in `MODADDONWORLD` and `TAMORA`.
- Behind the panes of the crypt there is **no geometry**. The game multiplies whatever is there, the sky, so the windows
  of a hall underground are bright or dark with the time of day.
- The mod paints its own light shafts: additive quads `KB_LIGHTDECAL_04` from the windows down into the halls.
- Odyssee also ships `GLAS`, `KB_WINDOW_GLASS_01`, `CATHEDRALWINDOWDIBELLA01` and `GOTHICFENSTER`; no world places them.

## Weite und Leuchten in der Ferne (`windowRange`) 🤖

Nicht von einem Menschen getestet.

- **Bis `windowRange`** (Meter ab der Kamera) zeigen aufgemalte Fenster Zimmer, Straße und Spiegelung. Im letzten
  Viertel davor geht das Bild in das ferne über. Vorher lag die Grenze fest bei 70 m. Echtes Glas endet weiter bei
  140 m.
- **Dahinter, nur nachts:** ein beleuchtetes Fenster (dieselbe Regel wie nah: eine brennende Lampe im echten Raum,
  sonst jemand, der hinter dem Fenster wohnt) zeigt nur einen warmen Schein in der Form seines Glases, ohne Zimmer,
  Strahlen und geworfenes Licht. Dunkle Fenster und der Tag bleiben, wie das Level sie malt. Der Schein verliert sich
  zwischen 375 und 500 m (bei mehr als 333 m Weite entsprechend später), Dunst und Nebel liegen darauf.
- **Ein nahes Fenster ändert sich nicht von selbst:** Ein gerechnetes Zimmer, das man bei Dunkelheit aus weniger als
  40 m sieht, bleibt beleuchtet oder dunkel, wie man es zuerst sah, auch wenn die Leute dahinter kommen oder gehen.
  Neu entschieden wird von weiter weg, bei Tageslicht oder nach dem Laden. Ein echter Raum folgt seinen Lampen; eine
  vorbeigetragene Fackel macht ihn nicht zum bewohnten Zimmer.
- **Grenzen der Menge:** höchstens 1024 Scheiben und 65536 Ecken in einem Bild; was nicht passt, fällt fern weg.
  Vorher waren es 192 Scheiben und 16384 Ecken, und beim Überlauf der Ecken fielen Fenster nach ihrer Textur weg,
  auch nahe.

Geprüft von der KI in Läufen mit Szenenskript (Velaya, Stadt Khorinis, RTX 5070 Ti, 3440 x 1384, Raytracing):

- Im alten Stand lagen an einer Stelle 458 aufgemalte Scheiben innerhalb von 70 m, gezeichnet wurden nur die nächsten
  192. Die Grenze lag dort bei 43 m, und was dahinter fiel, verschwand ohne Übergang.
- In einem Lauf von 150 s am Abend hätte die alte Regel bei 30 Scheiben innerhalb von 40 m Licht an- oder
  ausgeschaltet, weil Leute gingen; mit der neuen änderte sich keine.
- Kosten bei 70, 120, 200 und 300 m: die Fensterdurchgänge brauchen zusammen etwa 0,2 ms GPU-Zeit, die Bildzeit auf
  der GPU bleibt gleich (9,6 bis 9,8 ms in der Übersicht, 6,6 bis 6,8 ms in einer Gasse). Auf der CPU wächst die
  Auswahl der Fenster von höchstens etwa 0,7 ms (70 m) auf höchstens 1,2 ms (300 m) je Bild (mit Messausgaben gemessen).
- Übergang: dieselbe Ansicht mit 50, 100 und 300 m. Der ferne Schein ist etwas glatter als das Zimmer, ähnlich hell.
  Ein Springen beim Gehen hat kein Mensch beurteilt.

## Real glass (`stainedGlass`)

- **Nothing behind it, under a roof** (real geometry, faked light): the pane glows in its own colours, the same by day
  and night, and coloured light falls onto floor and walls in the pattern of the window.
- **A room behind it:** the glass stays translucent, a faint mirror image is added, and sun or moon that reach the pane
  add its colour to the floor. No installed game or mod has such a window: **this path was never seen**.
- **Nothing behind it under the open sky:** left as the level has it.
- The light shafts are those of the mod; none are added.

## Painted windows (`realWindows`)

No holes are cut into the world: behind every one of these windows there is a solid wall.

Matched textures, chosen by eye: `NW_CITY_RICH_WINDOW_01`,
`OW_OLDCAMP_WINDOW_01..03`, `OW_OLDCAMP_WINDOWINSIDE_01`, `NW_MONASTERY_WINDOW_01`, `_10`, `_11`,
`NW_SHIP_WALLWINDOWS_01` (walls only), and `OBJ_CITY_WINDOWSTONE_01` on the window frames. Only the glass part of a
texture changes, painted frames and lead stay. Left alone on purpose: boards and shutters (`NW_CITY_WINDOW_01..03`,
`_SMALL_02`, `_STONEWALL_WINDOW_01`; for the shutters see below), the bare hole in the stone base of the city houses
(`NW_CITY_FACHWERKBASEMENT_WINDOW_01`, about 30 cm, no glass; it was matched at first and looked like a lamp in the
wall), the stone disc and column (`NW_MONASTERY_WINDOW_06`, `_09`), the cloth of the
frames (`OBJ_CITY_WINDOWOODIN_01`), pictures (`BILD_KIRCHE`) and furniture that uses a wall texture.

### Bare holes without a room

`OW_OLDCAMP_WINDOW_*` paints a black slit without glass. Such a hole is a window only where the level has something real
behind its wall (a room seen from the street, the open seen from a room). Where it has not, or without ray query or with
`realRooms=0`, the hole stays as the level paints it. Before, it got a computed room with a lamp: in Legend of Ahssûn a
lit opening in the chimney wall of a smithy. The log says how many stay black (`bare holes`).

### Leaving textures out (`realWindowsSkip`)

`[PATCHES] realWindowsSkip` in `Gothic.ini`, or in the ini of a mod, names textures that are no windows: comma
separated, without ending, a `*` at the end stands for any rest, e.g. `realWindowsSkip=OW_OLDCAMP_WINDOW_*`. Both
lists count. Read when a level is loaded from disk. Not in the menu.

## The room and the street behind a window (`realRooms`)

Behind these windows the wall is solid, but many houses have their room on the other side of it. With ray query and
bindless textures, the pane traces the view on from behind that wall.

- **Which windows:** decided for the whole level when it is first looked at. A painted pane, not the stained ones, shows
  the real room if rays find the far face of a wall up to 1.2 m behind it, a sector (`World::roomAt`) there, a floor and a
  ceiling that hold the window and a depth of 1 m or more. The other half of the same window follows. The sectors of a
  level do not end exactly at the walls: Coragon's tavern has a sector that reaches out under the eaves and misses the
  back of the room. So where a window frame of the game has its counterpart on the other side of the wall (`_IN_` and
  `_OUT_`), the sectors are not asked. In the world of Khorinis, 140 of 433 panes seen from outside have a real room,
  and 203 of 329 panes seen from a room show the real outside (a window is often two panes; log line `windows:`).
- **Seen from the street:** the walls, floor, beams and furniture of that room, lit by up to four of its lamps with ray
  traced shadows, and the flames of its candles, torches and fires (see below). By day it is dim, as the room is when
  one stands in it. At night a room with a burning lamp gets a warm fill, which is faked: the engine has no bounced light.
- **Seen from the room:** the street, the houses opposite and the sky, lit by sun or moon with a shadow ray, and the
  flames out there: a torch that was dropped, a camp fire.
- **Flames behind a pane** 🤖: flames are particles and not part of the traced scene, so a window showed only their
  light (from the room nothing, from the street a dot of 6 cm). Now the pane walks its ray through the flames between
  the wall and what the ray hits, as `realFire` does (`flamesBehind` in `shader/window/window_pane.frag`, the flame
  itself is `shader/fire/flame.glsl`): shape and size by kind (candle, torch, fire of logs), moving and flickering,
  hidden by the lead and the frame, by the level and by figures in front. This does not depend on `realFire`: also
  with the original sprites the windows show computed flames, since sprites cannot be traced. Up to 48 flames within
  45 m of the camera, at most 32 steps each; beyond that distance a lamp of the room keeps the small dot. The flow of
  `realFire=2` is not shown through a window. Not checked: the cost in a town with many candles behind many panes,
  flames of spells (they are not shown), mods with other candle pictures.
- **Nothing outside the room is shown:** the ray ends where it leaves the measured box of the room. A gap in the box is
  filled with plaster.
- **People and movable things** are not part of the traced scene (it holds the level and the static objects only); they
  are drawn a second time for the windows, see below.
- **Not shown:** particles (fire, smoke), rain, ghosts and other see-through materials.
- **Fallback:** without ray query, with `realRooms=0`, or where there is no room, the computed room below is shown.
- **Every window seen from a room** shows the traced level behind its wall, also where the probe above could not tell
  outdoors from a room (the sectors of some houses reach out under the eaves). Else windows side by side showed the
  street and a flat made up sky and ground.
- **Traced scene:** if nothing else needed it, it is now built for the windows.

## Which face is inside

The names of the frames say it (`_IN_`, `_OUT_`), but some rooms have outer frames on both faces of their wall, the
house of Lehmar among them: of such a pair, the face that sees no open sky while the other does is the inside. A picture
of a window painted on a wall is no window if no sky at all is seen from before it (a wall between two rooms).

## Shutters where the room has a window

Some houses, the hotel of Khorinis among them, have inner window frames where the outer wall shows painted, closed
shutters. With `realWindows` and ray query such a shutter is a window too: lattice and post over the whole field, the
room behind it, lit at night like the others. A shutter counts if an inner frame without a window opposite is on the same
stretch of wall (up to 2.5 m along, 0.8 m up or down). The level did not put the two at the same place, and neither is
moved, so the view through them does not line up. All other shutters and boarded windows stay as they are.

## Openings (`realWindowsMode=1`)

A second kind, without computing a view: while the level loads, the wall is cut out of the mesh the level is **drawn**
from, through both faces, and the four sides of the opening are added. Depth, shadows and ray tracing use that mesh, so
they see the openings; collision, sound, rain shelter (roof map) and the script world keep the whole wall. The glass of a
window frame hung before an opening is left out. Over the opening only lead, frame and a faint mirror image are drawn;
room, street, people, fire and weather behind it are ordinary rendering. Ray query is not needed.

An opening is made only where all of this holds, else the window is computed as in mode 0:

- a window of a facade or an outer window frame with a real room behind, the outer side out of doors;
- where the level hangs a frame on the inner face, it is at most 30 cm beside, above or below the outer one. Each face
  gets its own opening, and the sides between them run slantwise. Many houses have the two much farther apart;
- the wall is at most 80 cm thick, and at the opening it is two whole faces with nothing between (checked against the
  triangles of the level; planks and old walls may be some cm uneven);
- no object of the level (tested triangle by triangle; plants do not count) stands or hangs within 25 cm before the
  inner face.

In the world of Khorinis 30 of 108 facade windows become openings: 47 have their inner frame elsewhere, 26 have a
bed, cupboard, fireplace or the like before them, 4 are too thick or of odd size, 1 has a beam in the wall (log line
`windows:`). The inner face has the opening too, so these windows need no `innerWindows`; where the level has no inner
frame, a wooden frame is drawn there. Not there: the warm light the computed windows throw on the street at night, and
their coloured patches indoors, so at night an opening is darker from the street than a computed window.

## Windows on the inside (`innerWindows`)

The level paints many windows on a facade only; the room behind that wall has none. Where the rules below all hold, a
window is drawn on the inner face: wooden frame, lead in diamonds, and the real view out of doors as through the other
windows of a room. The frame and lead darken the wall beneath, so they keep its light and shadows; they are not geometry
and have no depth. Sun and moon fall through like through any window of a room, without furniture shadows.

Rules, checked once per level (better none than a wrong one):

- the facade window has a real room behind it, and no window of the level on the other face;
- its outer side is out of doors, not another room, and the wall is at most 80 cm thick;
- the wall is flat over the whole frame, and nothing solid stands within 45 cm of it;
- no object of the level (picture, shelf, door, lamp; triangle by triangle, plants aside) reaches into those 45 cm;
- the sill is 40 cm or more above the floor, the middle at most 2.5 m, the frame below the ceiling.

Not detected: beams or other things painted into the wall texture itself.

## People and movable things behind a window

With `realRooms`, whoever is in a real room behind a pane, or in the street in front of the window of a room, is seen in
that window: people, animals, what they wear and hold, doors, chests and other movable or animated objects.

- **How:** these objects are rasterised once more into an off-screen layer (colour, normal, distance, own depth), with
  the vertex shader of the game (`shader/materials/main.vert`, `-DWINDOW_FIGURE`) and the same instance data, so the
  pose is the drawn one, with `smoothAnims`, `footIk` and the rest. The pane shader takes a pixel of the layer only if
  it lies behind the pane and nearer than what the traced room has along that view ray. So furniture and walls of the
  room hide people, the wall behind the pane does not, and frames, lead lines and things in front of the window stay in
  front. They are lit like the room: its lamps with ray traced shadows, outside also sun or moon.
- **When:** only for panes with a real room (or real outside) that face the eye and are at most 30 m away, and only for
  objects that lie in that room, or in the cone behind such a pane. Without such an object nothing is drawn. Whether a
  wall hides the window itself is not tested.
- **Unchanged:** game play, the main view's depth and shadows, and all other passes. There is no setting of its own.

What is missing:

- They cast no shadow in the window, neither on the room nor on each other.
- Rooms are dim by day, so somebody in them is faint then. At night in a lit room they are easy to see.
- No motion vectors of their own: with TAA, DLSS or FSR a moving figure in a window may smear. Not looked at.
- Only full detail meshes; texture scrolling is not applied to them.

What is faked:

- **Seen from the street, without a real room:** a room computed in the shader behind the pane (floor, beams, walls, shelf, table, candle).
  Its size and furniture follow from the place of the window, it is not the room of the house. By day it is dim. At
  night it is lit only while somebody who keeps a fire (see `fireRadius`) is within 8 m behind the window, and warm light
  falls onto the street.
- **Mirror:** sky and ground colour from the sky model and a glint of the sun; houses and people are not mirrored.
- **Seen from a room, without ray query or an open outside:** the sky or a dim ground, not the actual street.
- **Sunlight into a room:** where the sun reaches the outer side of the wall, a patch in the shape of the pane falls onto
  the floor. It is not shadowed by furniture.
- **Painted stained glass** (monastery) keeps its picture and gets daylight on top; at night it glows if someone is
  behind it.

## How

- `common/graphics/windowdata.cpp`: at level load, the panes are cut out of the world mesh and the frame meshes.
- `common/graphics/windowglass.cpp`, `shader/window/`: the panes around the camera (painted `windowRange`, glass 140 m, at most 1024, the nearest first).
  Inside or outside, what lies behind, the floor below and the sun on the pane are found by rays against the level, a few
  panes per frame. One pass adds the light from the lit picture, a second draws the panes before flames, smoke and rays.
- With ray query the light of a window casts shadows, whatever the shadow method: one ray from each lit surface to its
  place on the pane, against the level, the objects placed in it and the capsules of characters (their rough shape, as
  for lamps). What lies within 50 cm of the plane of
  the pane is left out, where frame, sill, curtains and leaning walls are. Cut-out things such as grass, bushes and
  fences placed in the level do not shade it: as solid cards they put out whole windows. Without ray query the light
  is not shadowed.

## Checked (by the AI in scripted runs, RTX 5070 Ti, 3440x1384, software ray traced shadows)

- Crypt halls of Odyssee, off and on: glow, coloured patches on the floor, the rest of the hall unchanged.
- Khorinis (save game), off and on, day and night: facades of the upper quarter and the merchants' quarter, lit windows
  at night, sun through an inside window, monastery church.
- Cost: the light pass takes about 0.9 ms of GPU time in the crypt and 0.8 ms in a street of Khorinis at night; reading
  the windows of a level takes under 10 ms and 0.3 MB; the choice of panes takes under 0.3 ms of CPU time per frame.
- Starter tests (`ctest --test-dir build-modstarter`).

## Checked for `realRooms` (by the AI in scripted runs, RTX 5070 Ti, 3440x1384, Khorinis)

- Off and on, at 12:00 and 23:00: houses of the harbour pub, the judge, Matteo, Gritta and the city pub; from inside, the
  street through the windows of three upper rooms.
- Steep views along the pub facade: no sky, ground or other house inside the panes.
- With `-rt 0` the computed rooms are shown.
- Cost: the pane pass takes 0.05 to 0.07 ms of GPU time instead of 0.01 to 0.02 ms, frame time unchanged within noise;
  probing all windows of the level takes 8 ms once. These runs already built the traced scene for global illumination; its
  cost where only the windows ask for it was not measured.

## Checked for people behind windows (by the AI in scripted runs, RTX 5070 Ti, 3440x1384, Khorinis)

- Off and on from the same moment, 12:00 and 23:00: harbour pub (guests), Bosper's house, a harbour hut (somebody
  asleep), and from an upper room a passer-by in the street.
- A diagnostic build painted what comes from the layer: cut off at frame and lead lines, lower parts hidden by the room;
  skinned bodies, morphed heads, weapons and movable objects of harbour huts all arrive.
- The run with `-rt 0` starts and shows the windows as before.
- Cost at the harbour pub at night (about 60 to 75 objects drawn): 0.02 to 0.03 ms of GPU time for the layer, the pane
  pass grows by at most 0.02 ms, frame time unchanged within noise (vsync limited, about 60 fps). The search for the
  objects takes about 0.25 ms of CPU time per frame. The layer takes 16 bytes per rendered pixel (76 MB at 3440x1384),
  allocated when first needed and kept.

## Checked for the hole in the wall and the frame pairs (by the AI in scripted runs, RTX 5070 Ti, 3440x1384, Velaya, Khorinis)

- Coragon's tavern from the street and from the room, 12:00 and 23:00. The bare hole stays dark. Before the frame pairs
  were used, the inside windows of the front and right wall showed a flat sky and ground, and the side and back windows
  showed a made up room from the street; both now show the level.
- Panes: 817 to 790 (the 27 holes). The frame pairs add 94 panes with a real room or the real outside and take none
  away; a sample of them was looked at.

## Checked for openings and windows on the inside (by the AI in scripted runs, RTX 5070 Ti, 3440x1384, Velaya, Khorinis)

- Default, `innerWindows=1` and `realWindowsMode=1` from the same views: Coragon's tavern, Lehmar's house, Onar's upper
  floor, the six inner windows the level gets and ten openings, from the street, from the room and at a slant; the
  tavern and Lehmar also at night. In the openings the room or street shows with its people and fires.
- Loading with each setting and with both, `realWindows=0`, loading a save again within one session with the kind
  switched in between, with and without the world cache: no crash, no kernel error.
- Not looked at: rain, snow or sun patches inside behind an opening, walking past, other worlds, Vulkan validation,
  upscalers, Android.

## Checked for the hotel, the shutters and the shadows (by the AI in scripted runs, RTX 5070 Ti, 3440x1384, Khorinis)

- Hotel save, `realWindows=1`, `innerWindows=1`: the three windows of the upper room show one outside, day and night.
- Shutters: five became windows in the city (two more had no room that fits), lit at night.
- Window light with and without shadows, with the software shadows of the sun and with shadow maps and ray traced
  shadows (`-rtsm 0 -rtshadows 1`): people and a barrel throw shadows into the lit patches. Cost: the light pass grows
  from 0.21 to 0.30..0.34 ms at Coragon's tavern and from 0.31 to 0.52..0.54 ms at the harbour.

## Not checked or open

- `realRooms`: not walked past by a person; flicker or popping while moving was not looked at. Not seen: Old Camp, ship,
  monastery and Velaya houses, other worlds, Vulkan validation (no layers installed), Android (not built).
- `realRooms`: rooms are dim by day, as they are inside. A window of a real room is dark at night while its lamps are out.
- `realRooms`: a small alcove counts as a room too, and then fills the window from close by.

- People behind windows: not watched in motion by a person (walking, popping at the 30 m limit, smearing with TAA).
  A door, a chest or a bed was not singled out in a screenshot: movable objects arrive, but which one is which was not
  checked. Animals, other worlds, upscalers and Vulkan validation were not looked at. Android not built.
- Nothing was tested by a person.
- Not seen: glass with a room behind, moonlight through a window, ship windows, Old Camp windows, Velaya, Odyssee's
  painted windows, path tracing, Android (not built).
- Seams between the pieces of a curved or pointed window may show.
- Without ray query the light of the windows has no shadows and can shine through a floor or a thin wall.
- A window that faces into a hall without a room of its own is told from a facade by rays, which can be wrong; for the
  city facades the side is fixed.
