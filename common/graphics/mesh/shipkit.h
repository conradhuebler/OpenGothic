#pragma once

#include <string_view>

#include <zenkit/MultiResolutionMesh.hh>

// The parts of a small ship, built by the engine under the mesh names OG_SHIP_*.3DS, so that a mod needs no mesh of
// its own and nothing is taken out of the game: only its textures are used, by their names. The hull fits the frame
// of the boat in the shipyard of Khorinis (NW_CITY_SHIP_01): length along x, up y, the middle at the origin, cm.
// "right" of the OG_Ship functions is -z (docs/mod-api.md).
namespace ShipKit {
  inline constexpr float DeckY = 10.f;

  bool isPart(std::string_view name);
  // empty for a name that is no part
  auto build (std::string_view name) -> zenkit::MultiResolutionMesh;
  }
