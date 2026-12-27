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

- **Saved:** objects, fires, lights, hidden parts, weather, torches, groups with their orders, and timers with the time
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

⚙️ Automated (`tests/controller/moddata.cpp`): the patch format (also with cut off and wrong patches) and the timers.

Checked by the AI outside the game: every `OG_` function called from a compiled script through the script machine
arrives with its parameters in order (with a stand-in for the world); a patch of a real mod DAT against the German
Gothic II gives the file back byte by byte (148 KB for 7.7 MB).

**Not tested in the game at all:** placing, collision, fires and their look, lights, marching, way blocking, torches
(of orcs too), weather, saving and loading, the patch and the added dialogue file while the engine loads. Android.

## Not there

- The paladin ship in the harbor of Khorinis cannot be hidden: its hull is part of the level mesh.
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
