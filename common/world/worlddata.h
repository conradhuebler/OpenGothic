#pragma once

#include <unordered_map>
#include <cstdint>

#include <zenkit/World.hh>
#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/coastmap.h"
#include "graphics/hullmap.h"
#include "graphics/fallmap.h"
#include "graphics/meadowmap.h"
#include "graphics/roofmap.h"
#include "graphics/skyvisjob.h"
#include "graphics/windowdata.h"
#include "graphics/worldmap.h"
#include "physics/dynamicworld.h"
#include "graphics/farlands.h"

// Original level data only. Never retain a GameSession, renderer, NPC or script VM here.
struct WorldData {
  // Writing the binary copy of a level numbers its objects anew. Savegames name objects by number: the world keeps
  // the numbers of the source, this is what each of them is called in the copy (for saves written before that).
  std::unordered_map<uint32_t,uint32_t> vobIdCached;

  const zenkit::VfsNode* source = nullptr;
  zenkit::GameVersion version = zenkit::GameVersion::GOTHIC_2;
  bool softwareRayTracing = false;
  bool retained = false; // kept for the next load of this level ([ENGINE] worldCacheMiB)
  uint8_t rim = 0; // RimMesh::Flag that visual was built with
  bool    unsmear = false; // [PATCHES] fixSmearedTextures it was built with
  zenkit::World world;
  std::unique_ptr<const PackedMesh> visual;
  std::shared_ptr<const DynamicWorld::Landscape> landscape;
  std::shared_ptr<const CoastMap> coast;
  std::shared_ptr<const HullMap>  hull;
  std::shared_ptr<const RoofMap> roof;
  std::shared_ptr<const FallMap> falls;
  std::shared_ptr<const MeadowMap> meadow;
  std::shared_ptr<const WindowData> windows;
  std::shared_ptr<const WorldMap> map;
  FarLands::Match farLands; // the entry of the level in the files of the far lands, found while its mesh was whole
  std::shared_ptr<const LandEdit> landEdit; // land removed by hand, taken out of world.world_mesh already; or null
  std::shared_ptr<SkyVisJob> skyVis; // [PATCHES] skyLight; none while that is off
  size_t cacheBytes = 0;
  };
