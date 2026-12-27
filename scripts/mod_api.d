// Functions of the OpenGothic branch "mods" for mods, see docs/mod-api.md. Put this file into the scripts of the mod.
// The bodies are empty on purpose: the engine replaces them by name. On the original engine they do nothing, and
// OG_Version () stays 0.

const int OG_SOLID    = 1;	// collides
const int OG_ONGROUND = 2;	// dropped to the ground below the place asked for
const int OG_BLOCKWAY = 4;	// characters looking for a way go around it, if there is another one

const int OG_WEATHER_DEFAULT  = -1;
const int OG_WEATHER_CLEAR    = 0;
const int OG_WEATHER_OVERCAST = 1;
const int OG_WEATHER_RAIN     = 2;
const int OG_WEATHER_STORM    = 3;
const int OG_WEATHER_FOG      = 4;
const int OG_WEATHER_GALE     = 5;

func int OG_Version () { return 0; };

// Objects, fires, lights. A place is a way point plus cm to the right, up and forward as the way point faces
func int  OG_ObjectAdd    (var string id, var string visual, var string wp, var int right, var int up, var int forward, var int yaw, var int flags) { return 0; };
func int  OG_ObjectAddAt  (var string id, var string visual, var int x, var int y, var int z, var int yaw, var int flags) { return 0; };
func void OG_ObjectRemove (var string id) {};
func int  OG_ObjectExists (var string id) { return 0; };
func int  OG_FireStart    (var string id, var string wp, var int right, var int up, var int forward, var int size) { return 0; };
func int  OG_LightAdd     (var string id, var string wp, var int right, var int up, var int forward, var int range, var int rgb) { return 0; };

// The way net while the game runs: points characters walk between, spots they stand at, ways between two points.
// Places are cm of the level, yaw is where the point faces (degrees, 0 looks along +z). Saved with the world
func int  OG_WayAdd       (var string name, var int x, var int y, var int z, var int yaw) { return 0; };
func int  OG_SpotAdd      (var string name, var int x, var int y, var int z, var int yaw) { return 0; };
func int  OG_WayRemove    (var string name) { return 0; };
func int  OG_WayLink      (var string a, var string b) { return 0; };
func int  OG_WayUnlink    (var string a, var string b) { return 0; };

// The level, the sky, torches
func int  OG_VobShow (var string vobName, var int show, var int solid) { return 0; };
func void OG_Weather (var int kind) {};
func void OG_Torch   (var C_NPC n, var int use) {};

// Groups of characters
func void OG_GroupAdd    (var string group, var C_NPC n) {};
func int  OG_GroupSpawn  (var string group, var int npcInstance, var string wp, var string goalWp) { return 0; };
func void OG_GroupMarch  (var string group, var string goalWp) {};
func int  OG_GroupAlive  (var string group) { return 0; };
func int  OG_GroupSize   (var string group) { return 0; };
func int  OG_GroupAt     (var string group, var string wp, var int radius) { return 0; };
func void OG_GroupRemove (var string group) {};
func void OG_GroupForget (var string group) {};

// Ships: meshes that move together, can be walked on and sail. On board: cm forward, up and right of the middle
func int  OG_ShipNew        (var string id, var string wp, var int right, var int up, var int forward, var int yaw) { return 0; };
func int  OG_ShipFromVob    (var string id, var string visual, var string wp, var int radius) { return 0; };
func int  OG_ShipMove       (var string id, var string wp, var int right, var int up, var int forward, var int yaw) { return 0; };
func void OG_ShipRemove     (var string id) {};
func int  OG_ShipPart       (var string id, var string part, var string visual, var int forward, var int up, var int right, var int yaw) { return 0; };
func void OG_ShipPartRemove (var string id, var string part) {};
func int  OG_ShipPut        (var string id, var C_NPC n, var int forward, var int up, var int right, var int yaw) { return 0; };
func void OG_ShipRelease    (var C_NPC n) {};
func int  OG_ShipAboard     (var string id, var C_NPC n) { return 0; };
func void OG_ShipSail       (var string id, var int x, var int y, var int z, var int speed) {};
func int  OG_ShipSlip       (var string id, var int lipX, var int lipY, var int lipZ, var int footX, var int footY, var int footZ) { return 0; };
func int  OG_ShipLaunch     (var string id, var int speed) { return 0; };
func int  OG_VobsBreak      (var int x1, var int y1, var int z1, var int x2, var int y2, var int z2) { return 0; };
func void OG_ShipStop       (var string id) {};
func int  OG_ShipSailing    (var string id) { return 0; };
func int  OG_ShipTraveled   (var string id) { return 0; };

// Timers: call the function of this name, without parameters, with self = hero
func void OG_TimerStart   (var string funcName, var int delayMs, var int periodMs) {};
func void OG_TimerStop    (var string funcName) {};
func int  OG_TimerRunning (var string funcName) { return 0; };
