#pragma once
#include "assets/art_pack.hpp"
#include "terrain_mesh.hpp"
#include <map>

struct DecorationPose {
  std::array<char,6> key;
  int rotation;
};

DecorationPose decoration_pose(const Tile& tile);

using DecorationMeshes = std::map<std::array<char,6>, std::vector<TerrainVertex>>;
DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults);
