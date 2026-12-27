#pragma once

#include <zenkit/World.hh>
#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/coastmap.h"
#include "graphics/fallmap.h"
#include "graphics/meadowmap.h"
#include "graphics/roofmap.h"
#include "graphics/skyvisjob.h"
#include "graphics/windowdata.h"
#include "graphics/worldmap.h"
#include "physics/dynamicworld.h"

// Original level data only. Never retain a GameSession, renderer, NPC or script VM here.
struct WorldData {
  const zenkit::VfsNode* source = nullptr;
  zenkit::GameVersion version = zenkit::GameVersion::GOTHIC_2;
  bool softwareRayTracing = false;
  uint8_t rim = 0; // RimMesh::Flag that visual was built with
  zenkit::World world;
  std::unique_ptr<const PackedMesh> visual;
  std::shared_ptr<const DynamicWorld::Landscape> landscape;
  std::shared_ptr<const CoastMap> coast;
  std::shared_ptr<const RoofMap> roof;
  std::shared_ptr<const FallMap> falls;
  std::shared_ptr<const MeadowMap> meadow;
  std::shared_ptr<const WindowData> windows;
  std::shared_ptr<const WorldMap> map;
  std::shared_ptr<SkyVisJob> skyVis; // [PATCHES] skyLight; none while that is off
  size_t cacheBytes = 0;
  };
