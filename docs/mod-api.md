# Making mods: functions for scripts, and mods without original files

🤖 AI-written. For mod authors. All of it does nothing unless a mod uses it.

## Script functions (`OG_`)

Put [scripts/mod_api.d](../scripts/mod_api.d) into the scripts of the mod. The functions there are empty; the engine
replaces them by name. So any Daedalus compiler builds the mod, and on the original engine nothing happens
(`OG_Version ()` is 0 there, 1 here).

A **place** is a way point plus cm to the right, up and forward, as the way point faces. An **id**, a **group** and a
timer name are chosen by the mod; upper and lower case are the same.

| Function | What it does |
|---|---|
| `OG_ObjectAdd (id, visual, wp, right, up, forward, yaw, flags)` | places a mesh (`.3DS`), model (`.MDS`, `.ASC`) or particle effect (`.PFX`). Several objects may share an id. Flags: `OG_SOLID` collides, `OG_ONGROUND` drops it to the ground, `OG_BLOCKWAY` makes characters take another way if there is one |
| `OG_ObjectRemove (id)`, `OG_ObjectExists (id)` | takes away everything of that id, fires and lights too |
| `OG_FireStart (id, wp, right, up, forward, size)` | a fire with smoke and flickering light, size 1 (small) to 3 (large). It burns until removed, whether somebody is near or not. Put out with `OG_ObjectRemove`. With the switch `fireDamage` on (a mod can hold it, [mod-force.md](mod-force.md)) its flames hurt |
| `OG_LightAdd (id, wp, right, up, forward, range, rgb)` | a light without a flame, range in cm, color as `0xRRGGBB` written as a number |
| `OG_VobShow (vobName, show, solid)` | shows or hides a named object of the level with all that hangs at it |
| `OG_Weather (kind)` | `OG_WEATHER_CLEAR`, `OVERCAST`, `RAIN`, `STORM`, `FOG`, `GALE`; `DEFAULT` gives the sky back to the day |
| `OG_Torch (npc, use)` | somebody holds a torch until told otherwise, day or night |
| `OG_GroupSpawn (group, instance, wp, goalWp)` | inserts a character into a group and sends it to `goalWp` (may be `""`) |
| `OG_GroupAdd (group, npc)` | adds a character that is already there |
| `OG_GroupMarch (group, goalWp)` | all of the group run there, `""` releases them |
| `OG_GroupAlive`, `OG_GroupSize`, `OG_GroupAt (group, wp, radius)` | living members, members ever added, living members within `radius` cm |
| `OG_GroupRemove (group)`, `OG_GroupForget (group)` | removes the living from the world and the group; forgets the group only |
| `OG_TimerStart (funcName, delayMs, periodMs)` | calls a function without parameters after `delayMs`, then every `periodMs` (0: once). `self` is the hero. The same name replaces |
| `OG_TimerStop (funcName)`, `OG_TimerRunning (funcName)` | |

Time of day is the game's own `Wld_SetTime`.

- **Saved:** ships with their parts, way and passengers, objects, fires, lights, hidden parts, weather, torches, groups with their orders, and timers with the time
  left are saved with the world. Script variables are saved by the game. A savegame made in the middle of a battle
  goes on from there.
- **Marching:** a fight or a talk comes first, the order is taken up again afterwards. Who has arrived is sent back when
  more than 8 m away. The order overrides the daily routine while it stands.
- **Timers** run with the game time of their world: not in menus, and not while another world is loaded.
- **Solid objects** do not push anybody out of the way. Do not place one where somebody stands.

A wave of an attack, for example:

```daedalus
func void DIRECTOR ()
{
	if (WAVE == 0)
	{
		WAVE = 1;
		OG_GroupSpawn ("wave1", ORC_SCOUT, "NW_BIGFARM_ALLEE_05", "NW_BIGFARM_ALLEE_02");
	}
	else if (OG_GroupAlive ("wave1") == 0)
	{
		OG_FireStart ("barn", "NW_BIGFARM_STABLE_01", 0, 0, 0, 2);
		OG_TimerStop ("DIRECTOR");
	};
};
// ... OG_TimerStart ("DIRECTOR", 10000, 1000);
```

## Ships

A ship is a set of meshes that move together. Their parts collide, so one can walk on it over a gangway; who stands on
the deck is carried along when it moves, rocks or sails, and stays somebody one can talk to. On board, a place is cm
**forward, up and right** of the middle of the ship.

| Function | What it does |
|---|---|
| `OG_ShipFromVob (id, visual, wp, radius)` | takes over an object of the level: hides the one with this mesh within `radius` cm of the way point and starts a ship where it stood, with that mesh as its part `FRAME` |
| `OG_ShipNew (id, wp, right, up, forward, yaw)` | an empty ship at a place. Where there is water, `up` counts from the water surface |
| `OG_ShipMove (id, wp, right, up, forward, yaw)` | puts the whole ship, and who is on it, somewhere else |
| `OG_ShipRemove (id)` | takes it away; a taken over object is there again |
| `OG_ShipPart (id, part, visual, forward, up, right, yaw)` | adds a mesh under a name, or replaces it: building in stages |
| `OG_ShipPartRemove (id, part)` | |
| `OG_ShipPut (id, npc, forward, up, right, yaw)` | puts a character (or the hero) on board. A character so placed does not walk off, whatever its day says, until `OG_ShipRelease (npc)` |
| `OG_ShipAboard (id, npc)` | |
| `OG_ShipSail (id, x, y, z, speed)` | one more leg of the way: a point of the world in cm where the middle of the ship goes, speed in cm/s. Legs are sailed in order, turning gently |
| `OG_ShipStop (id)`, `OG_ShipSailing (id)`, `OG_ShipTraveled (id)` | stop; still under way; cm sailed |

Parts the engine builds itself, so that a mod needs no mesh and nothing of the game is copied (textures of the game are
used by name). They fit the frame of the boat in the shipyard of Khorinis (`NW_CITY_SHIP_01.3DS`, 13.6 x 3.5 m):

| Mesh | |
|---|---|
| `OG_SHIP_PLANKS_LOW.3DS`, `OG_SHIP_PLANKS_HIGH.3DS` | planking below and above; the upper one is open to the left in the middle (`..._HIGH_RIGHT`: to the right) |
| `OG_SHIP_DECK.3DS` | deck, 10 cm above the middle |
| `OG_SHIP_MAST.3DS`, `OG_SHIP_SAIL.3DS` | mast with yard, sail (no collision) |
| `OG_SHIP_GANGWAY_<reach>_<rise>.3DS` | a plank from its origin `reach` cm to the right (below zero: left), going up by `rise` (below zero: down) |

Any mesh of the game or of the mod can be a part as well.

The boat of the shipyard built up, boarded and sailed off (points measured on the level data, **not tried in the
game**):

```daedalus
// stage by stage
OG_ShipFromVob ("kahn", "NW_CITY_SHIP_01.3DS", "NW_CITY_HABOUR_WERFT_IN_01", 500);
OG_ShipPart ("kahn", "low",  "OG_SHIP_PLANKS_LOW.3DS",  0, 0, 0, 0);
OG_ShipPart ("kahn", "high", "OG_SHIP_PLANKS_HIGH.3DS", 0, 0, 0, 0);
OG_ShipPart ("kahn", "deck", "OG_SHIP_DECK.3DS",        0, 0, 0, 0);
OG_ShipPart ("kahn", "mast", "OG_SHIP_MAST.3DS",        0, 0, 0, 0);
OG_ShipPart ("kahn", "sail", "OG_SHIP_SAIL.3DS",        0, 0, 0, 0);
// from the floor of the shipyard up to the deck: the plank starts at the left edge and goes down to the left
OG_ShipPart ("kahn", "gang", "OG_SHIP_GANGWAY_-300_-124.3DS", 0, 10, -190, 0);

// cast off: passengers are put on the deck, the gangway goes, the moored boats in the way too
OG_ShipPut ("kahn", hero, 350, 10, 0, 0);
OG_ShipPartRemove ("kahn", "gang");
OG_VobShow ("NW_HARBOUR_BOAT_01", FALSE, FALSE);	// also _02, _03, _04
OG_ShipSail ("kahn", 400, -300, 1374, 150);		// down the slip
OG_ShipSail ("kahn", -900, -640, 1500, 200);		// on the water (surface at -702)
OG_ShipSail ("kahn", -4000, -640, 2500, 300);
OG_ShipSail ("kahn", -12000, -640, 3000, 500);
OG_ShipSail ("kahn", -30000, -640, 3000, 600);
```

What will look rough:

- **The launch goes through things.** Between the shipyard and the water stand a roof and walls and the quay is 5 m
  above the sea; the ship passes through what is in its way. Hiding the start behind a black screen and using
  `OG_ShipMove` to put it on the water avoids that.
- The hull is smooth and even, one texture, no thickness, no rudder or rigging. A few ends of the old ribs stick out
  by up to 10 cm. The sail does not move.
- The sea does not part before the bow and leaves no wake; the water may be seen inside the hull when it rocks hard.
  The rocking follows the long waves of the open sea only roughly.
- Characters on board stand where they were put. They have no way points on the deck.
- Far out at sea the level ends like it does for somebody who swims out.

## A mod without original files

A compiled `GOTHIC.DAT` that a mod has added to contains all of the original scripts, and may not be given away.

- `python3 scripts/datpatch.py make <original GOTHIC.DAT> <the mod's DAT> Mymod.datpatch` writes only what differs.
- In the mod ini, under `[FILES]`: `GAMEPATCH=Mymod.datpatch`, and no `GAME=`. The engine applies the patch to the
  player's own file in memory. Put the patch anywhere below the mod's `_work`.
- The patch holds sizes and hashes of both files. With another edition or language of the game it is refused with a
  message instead of being read as scripts. Such a player needs a patch made from their file.
- `[FILES] OUTPUTUNITSADD=OU_MYMOD`: a dialogue file (`OU_MYMOD.BIN`) with the mod's own lines only, added to the
  lines of the game.
- Meshes, textures and anything else made out of original files are not covered by this.

## Tested and not tested

⚙️ Automated: the patch format (also with cut off and wrong patches) and the timers (`tests/controller/moddata.cpp`), the
built-in ship parts (`tests/shipkit`, target `ShipKitTests`).

Checked by the AI outside the game: every `OG_` function called from a compiled script through the script machine
arrives with its parameters in order (with a stand-in for the world); a patch of a real mod DAT against the German
Gothic II gives the file back byte by byte (148 KB for 7.7 MB).

**Not tested in the game at all:** placing, collision, fires and their look, lights, marching, way blocking, torches
(of orcs too), weather, saving and loading, the patch and the added dialogue file while the engine loads. Android.

## Not there

- The paladin ship in the harbor of Khorinis cannot be hidden or moved: its hull is part of the level mesh.
- Window light per house; a very tall column of smoke; somebody carrying a load while following.

## Keeping a mod on one level, and where it starts

- `[OPENGOTHIC_FORCE] noLevelChange=1` in the mod ini: level change triggers (portals, passes, ships) do nothing.
- `[SETTINGS] STARTPOINT=<way point>`: a new game puts the hero there instead of at the start of the world.

🤖 AI-written, only compiled file by file, not linked, not run, not tested by a person.

## Own loading pictures

- A script variable `var string OG_LOADSCREEN;` names the picture (`"NAME.TGA"`) shown while a savegame is loaded or
  the world changes during play. It is saved with the game, so every chapter can have its own.
- The picture of a new game and of loading from the main menu is `LOADING.TGA`. A mod replaces it with an archive
  (`Data/*.vdf`) holding `_WORK/DATA/TEXTURES/_COMPILED/LOADING-C.TEX` that is newer than the game's.

🤖 AI-written, only compiled file by file, not linked, not run, not tested by a person.

## Pictures of a scene

`OG_PHOTO=<scene file> OG_PHOTO_OUT=<folder>` takes pictures of a scene and ends the game, see
`common/ui/photoshoot.h` for the commands. For loading pictures a mod makes on the player's own machine.

🤖 AI-written, only compiled file by file, not linked, not run, not tested by a person.
