#pragma once
#include "assets/art_pack.hpp"
#include "terrain_mesh.hpp"
#include <map>

struct DecorationPose {
  std::string key;
  int rotation;
};

// Empty selects ordinary scenery. Landmark slots replace the entire layout.
DecorationPose decoration_pose(const Tile& tile, const std::string& landmark = {});

// Edge layouts face +X (edge 5) and are instantiated only on the lake side.
const char* shoreline_layout(const Tile& tile, const PlacementScore& contacts, int edge);

struct DecorationMeshes {
  std::map<std::string, std::vector<TerrainVertex>> tiles;
  std::vector<TerrainVertex> village, duck;
};
DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults);
