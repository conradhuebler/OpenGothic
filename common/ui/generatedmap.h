#pragma once

#include <Tempest/Rect>
#include <Tempest/Texture2d>

#include <memory>

#include "documentmenu.h"

// [PATCHES] generatedMap: in place of the painted map of a map item, one drawn from the level the hero is in, see
// WorldMap. Each is made when it is first opened and kept in memory and in the folder cache/ next to the saves.
namespace GeneratedMap {

  // nullptr if doc keeps its own picture; else the map, and doc.wbounds is set to the area it shows.
  // longSide: of the picture, in pixels
  std::shared_ptr<const Tempest::Texture2d> make(DocumentMenu::Show& doc, uint32_t longSide);
  }
