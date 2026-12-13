#pragma once
#include "assets/art_pack.hpp"
#include "terrain_mesh.hpp"
#include <map>

struct DecorationMeshes {
  std::map<std::array<char,6>, std::vector<TerrainVertex>> tiles;
  std::vector<TerrainVertex> village, duck;
};
DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults);
