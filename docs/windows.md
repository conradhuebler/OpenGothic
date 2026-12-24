# Windows 🤖

Two settings, both under `[PATCHES]`, in the menu *Mod-Optionen* and in the starter:

| Setting | Default | What it changes |
|---|---|---|
| `stainedGlass` | 100 (percent, 0..200) | translucent window glass of the level: glow, coloured light; 0 leaves it as the level has it |
| `realWindows` | 0 (off) | windows painted on walls and window frames of the game behave as windows |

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

## Real glass (`stainedGlass`)

- **Nothing behind it, under a roof** (real geometry, faked light): the pane glows in its own colours, the same by day
  and night, and coloured light falls onto floor and walls in the pattern of the window.
- **A room behind it:** the glass stays translucent, a faint mirror image is added, and sun or moon that reach the pane
  add its colour to the floor. No installed game or mod has such a window: **this path was never seen**.
- **Nothing behind it under the open sky:** left as the level has it.
- The light shafts are those of the mod; none are added.

## Painted windows (`realWindows`)

No holes are cut into the world: behind every one of these windows there is a solid wall.

Matched textures, chosen by eye: `NW_CITY_RICH_WINDOW_01`, `NW_CITY_FACHWERKBASEMENT_WINDOW_01`,
`OW_OLDCAMP_WINDOW_01..03`, `OW_OLDCAMP_WINDOWINSIDE_01`, `NW_MONASTERY_WINDOW_01`, `_10`, `_11`,
`NW_SHIP_WALLWINDOWS_01` (walls only), and `OBJ_CITY_WINDOWSTONE_01` on the window frames. Only the glass part of a
texture changes, painted frames and lead stay. Left alone on purpose: shutters and boards (`NW_CITY_WINDOW_01..03`,
`_SMALL_02`, `_STONEWALL_WINDOW_01`), the stone disc and column (`NW_MONASTERY_WINDOW_06`, `_09`), the cloth of the
frames (`OBJ_CITY_WINDOWOODIN_01`), pictures (`BILD_KIRCHE`) and furniture that uses a wall texture.

What is faked:

- **Seen from the street:** a room computed in the shader behind the pane (floor, beams, walls, shelf, table, candle).
  Its size and furniture follow from the place of the window, it is not the room of the house. By day it is dim. At
  night it is lit only while somebody who keeps a fire (see `fireRadius`) is within 8 m behind the window, and warm light
  falls onto the street.
- **Mirror:** sky and ground colour from the sky model and a glint of the sun; houses and people are not mirrored.
- **Seen from a room:** the sky or a dim ground, not the actual street.
- **Sunlight into a room:** where the sun reaches the outer side of the wall, a patch in the shape of the pane falls onto
  the floor. It is not shadowed by furniture.
- **Painted stained glass** (monastery) keeps its picture and gets daylight on top; at night it glows if someone is
  behind it.

## How

- `common/graphics/windowdata.cpp`: at level load, the panes are cut out of the world mesh and the frame meshes.
- `common/graphics/windowglass.cpp`, `shader/window/`: at most 192 panes near the camera (painted 70 m, glass 140 m).
  Inside or outside, what lies behind, the floor below and the sun on the pane are found by rays against the level, a few
  panes per frame. One pass adds the light from the lit picture, a second draws the panes before flames, smoke and rays.
- The coloured light is not shadowed; it works with every shadow method, since it does not use the shadow maps.

## Checked (by the AI in scripted runs, RTX 5070 Ti, 3440x1384, software ray traced shadows)

- Crypt halls of Odyssee, off and on: glow, coloured patches on the floor, the rest of the hall unchanged.
- Khorinis (save game), off and on, day and night: facades of the upper quarter and the merchants' quarter, lit windows
  at night, sun through an inside window, monastery church.
- Cost: the light pass takes about 0.9 ms of GPU time in the crypt and 0.8 ms in a street of Khorinis at night; reading
  the windows of a level takes under 10 ms and 0.3 MB; the choice of panes takes under 0.3 ms of CPU time per frame.
- Starter tests (`ctest --test-dir build-modstarter`).

## Not checked or open

- Nothing was tested by a person.
- Not seen: glass with a room behind, moonlight through a window, ship windows, Old Camp windows, Velaya, Odyssee's
  painted windows, path tracing, Android (not built).
- Seams between the pieces of a curved or pointed window may show.
- The coloured light has no shadows and can shine through a floor or a thin wall near the window.
- A window that faces into a hall without a room of its own is told from a facade by rays, which can be wrong; for the
  city facades the side is fixed.
