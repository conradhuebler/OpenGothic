#pragma once

#include <string_view>

class PackedMesh;
class VdfsIndex;

// A material of a plant without noCollDet makes its leaves a wall. The meshes of the game set the flag on all of
// them, replacements of mods often not (L'Hiver: a pine solid from knee height up, four metres around). Cut-out
// materials of trees and bushes are passed through like flagged ones; bark and stone are opaque and stay solid.
// Sets disable_collision of such materials, to be called before the collision of the mesh is built.
void passThroughFoliage(std::string_view visual, PackedMesh& mesh, const VdfsIndex& files);
