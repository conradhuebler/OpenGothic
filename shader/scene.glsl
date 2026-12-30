#ifndef SCENE_GLSL
#define SCENE_GLSL

// std140, because uniform buffer
struct SceneDesc {
  mat4  viewProject;
  mat4  viewProjectInv;
  mat4  viewShadow[2];
  mat4  viewProjectLwcInv;
  mat4  viewShadowLwc[2];
  mat4  viewVirtualShadow;
  mat4  viewVirtualShadowLwc;
  mat4  viewProject2VirtualShadow;
  vec4  vsmDdx, vsmDdy;
  mat4  view;
  mat4  project;
  mat4  projectInv;
  vec3  sunDir;
  float waveAnim;
  vec3  ambient;
  float exposure;
  vec3  sunColor;
  float GSunIntensity;
  vec4  frustrum[6];
  vec3  clipInfo;
  uint  tickCount32;
  vec3  camPos;
  float isNight;
  vec2  screenResInv;
  vec2  closeupShadowSlice;
  vec3  pfxLeft;
  uint  underWater;
  vec3  pfxTop;
  float luminanceMed; // for debugging
  vec3  pfxDepth;
  float plPosY;
  ivec2 hiZTileSize;
  ivec2 screenRes;
  vec4  cloudsDir;
  float probeGridBias;
  float cameraFadeNear2;
  float cameraFadeFar2;
  float waterLevel; // around the camera, for caustics
  vec4  cameraFadeTarget;
  vec4  wind; // direction, phase, previous phase
  float waterWaves; // wave_max_amplitude of the water at waterLevel
  float mipBias;  // texture LOD bias while an upscaler reconstructs a higher resolution
  float shadowDebug; // tints the sun shadow cascades, "toggle shadowdebug"
  float waterRipples; // strength of the wind ripples and the sun glitter on water, 0 for none
  mat4  viewProjectPrev; // previous frame, without jitter
  vec2  jitter;          // sub-pixel offset of this frame, in NDC
  float waterFoam;       // strength of the foam on shores and wave crests, 0 for none
  float bumpMapping;     // depth of the relief taken from the brightness of textures, 0 for none
  vec4  weather;         // rain, cloud cover, fog, lightning
  vec4  swimmer;         // position of the hero, w: radius without foam around it, 0 for none
  vec4  coastCamera;     // travel time, depth and direction of the shore at the camera, see water/coast.glsl
  vec2  coastOrigin;
  ivec2 coastSize;       // cells of the coast map, 0 without a sea
  float coastScale;      // cells per cm
  float coastLevel;      // height of the sea
  float coastCameraOpen;
  float coastCameraSea;
  float seaState;        // height of the waves of the sea, 1 on a calm day up to 2
  float hazeStrength;    // of the bluish haze over distance, 1 as the sky model has it
  float windStorm;       // wind of the weather: 0 on a calm day, 1 in a gale
  float windGust;        // phase of the gusts that travel with the wind
  vec4  cloudDeck;       // drift of the clouds in cells of their noise (xy), how thick and dark the deck is, storm towers
  float windAll;         // trees the world does not mark sway in a gale too, 0 or 1
  float wetness;         // how wet the land under the open sky is, 0..1
  float puddles;         // how full the puddles are, 0..1
  float wetStrength;     // of the wet look, 0 for none
  vec4  cloudOpt;        // x: 1 while the clouds of the weather are drawn as volumes (clouds_march.frag), 2 while their
                         // shadows come from the map of those volumes as well (cloud_shadow.comp), else 0;
                         // y: 1 while the flat deck is shaped by a cloud picture of the game; z: number drawn for the storm cloud;
                         // w: 1 while the cover grows, -1 while it goes (the front, see cloudCoverAt)
  vec4  cloudStorm;      // xy: where the storm cloud stands, meters from the camera (x, z); z: how much of it is left to see, 1..0;
                         // w: fleecy clouds high above the deck, 0 for none up to 1 (cloudFleece)
  vec4  roofMap;         // the highest surface of the level over each place: origin (xz), cells per cm, 1 if there is such a map
  vec4  roofHeight;      // height of code 0 of that map, the height its codes span, 1/size of the map in cells
  float minBrightness;   // light that every surface gets, whatever the exposure: keeps nights and cellars playable, 0 for none
  float sunRays;         // [PATCHES] sunRays: strength of the rays of light in the haze, 1 as tuned, 0 for none
  float normalMapStrength; // of the normal maps of texture packs, 0 for none
  float ambientScale;    // [PATCHES] nightBrightness, 1 by day
  vec3  lightDir;        // of the direct light and its shadows: the sun, by night the moon. sunDir stays with the sky
  float hail;            // graupel lying on the open land, 0..1 (lighting/hail.glsl)
  vec3  lightColor;      // of that light; written by sky_exposure.comp like sunColor
  float steam;           // wet land steaming in warm sunshine, 0..2 (sky/steam.vert)
  // where characters push plants aside (xyz: feet, w: strength), this frame and the one before; see GrassBend
  vec4  grassBend[32];
  vec4  grassBendPrev[32];
  ivec4 grassBendCount;  // x: of this frame, y: of the one before
  vec4  levelOrigin;     // map of RoofMap::level: origin (xz), cells per cm, 1 if there is one
  vec4  levelRange;      // height of code 0, span of the codes, 1/size in cells
  vec4  lowFog;          // ground fog and low clouds of the weather, 0..1 of the thickest; zw: how far they drifted (cm)
  vec4  moonMirror;      // xyz: direction to the moon, w: light of its disc in a mirror, 0 for none
  vec4  waterFalls[6];   // feet of the nearest waterfalls, w: reach of the inflow, 0 for none (FallMap)
  vec4  shower;          // the shower cloud of April weather: xy: meters from the camera (x, z), z: radius, w: how much of it there is
  vec4  showerFall;      // x: rain falling from it, y: graupel in that rain, z: rain still falling afar after it stopped here
  vec4  openSea;         // x: 1 where the sea goes on beyond the level (water/open_sea.glsl), y: its height, z: wave amplitude, w: lowest trough
  vec4  seaSwell;        // xy: where the swell of the open sea runs, z: when a wave from there gets to the camera, w: turn of the ripples to go with it
  float caveDark;        // [PATCHES] darkCaves while the eye is underground, 0..1
  float darkRooms;       // [PATCHES] darkCaves as set, 0..1
  float smoothTextures;  // [PATCHES] smoothTextures: 1 to smooth magnified textures of walls and ground, else 0
  float dust;            // of the haze over the level, 0 the blue of clean air, 1 the sand of a desert
  vec4  openSeaSide;     // where the sea beyond the level is only on one side (CoastMap::openSide), else 0
  float seaRich;         // share of the extra waves of a heavy sea, 0 to 1, see windSea
  float lampShadowRange; // [PATCHES] lampShadowRange in cm: lamps farther from the camera only give light, 0 for no limit
  float sunShadowRange;  // [PATCHES] sunShadowRange in cm: farther off only the land itself casts sun shadows, 0 for no limit
  float coastCameraCalm; // share of the waves left at the camera next to a ship (water/hull.glsl)
  };

// A cell of CoastMap (common/graphics/coastmap.h), unpacked in water/coast.glsl
struct CoastTexel {
  uint  timeDepth;
  uint  dirOpenSea;
  float arrival;
  };

struct LightSource {
  vec3  pos;
  float range;
  vec3  color;
  float nearCap; // see lightFalloff; negative: the light casts no shadows
  };

struct MorphDesc {
  uint  indexOffset;
  uint  sample0;
  uint  sample1;
  uint  alpha16_intensity16;
  };

struct Instance {
  mat4x3 mat;
  float  fatness;
  uint   animPtr;
  float  wind;
  float  windBase;  // local height of the foot of a swaying plant
  };

struct IndirectCmd {
  uint  vertexCount;
  uint  instanceCount;
  uint  firstVertex;
  uint  firstInstance;
  uint  writeOffset;
  uint  filterBits;
  };

struct IndexedIndirectCmd {
  uint  indexCount;
  uint  instanceCount;
  uint  firstIndex;
  int   vertexOffset;
  uint  firstInstance;
  uint  maxIndexCount;
  };

struct Cluster {
  vec4  sphere;
  uint  bucketId_commandId;
  uint  firstMeshlet;
  int   meshletCount;
  uint  instanceId;
  uvec4 lod;
  };

const uint BK_SOLID = 0x1;
const uint BK_SKIN  = 0x2;
const uint BK_MORPH = 0x4;
const uint BK_WATER = 0x8;
const uint BK_CAMERA_FADE = 0x10;
const uint BK_FADE_MULTIPLY = 0x20;
const uint BK_NORMAL_MAP = 0x40;
const uint BK_NORMAL_GL = 0x80;
const uint BK_SNOW = 0x100;
const uint BK_BODY = 0x200;

struct Bucket {
  vec4  bbox[2];
  ivec2 texAniMapDirPeriod;
  float bboxRadius;
  float waveMaxAmplitude;
  float alphaWeight;
  float envMapping;
  uint  flags;
  uint  meshletBase;
  };

#endif
