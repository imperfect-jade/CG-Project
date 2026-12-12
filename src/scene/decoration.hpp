#pragma once
#include "assets/art_pack.hpp"
#include "terrain_mesh.hpp"
#include <map>

struct DecorationPose {
  std::string key;
  int rotation;
};

DecorationPose decoration_pose(const Tile& tile);

// Edge layouts face +X (edge 5) and are instantiated only on the lake side.
const char* shoreline_layout(const Tile& tile, const PlacementScore& contacts, int edge);

using DecorationMeshes = std::map<std::string, std::vector<TerrainVertex>>;
DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults);
