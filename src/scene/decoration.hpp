#pragma once
#include "assets/art_pack.hpp"
#include "terrain_mesh.hpp"
#include <array>
#include <map>

// Local bounds valid for every rotation of a tile around its vertical axis.
struct DecorationBounds {
  float radius=0, bottom=0, top=0;
  bool intersects(const std::array<float,16>& mvp, float x, float z) const;
};
DecorationBounds decoration_bounds(const std::vector<TerrainVertex>& vertices);

// Project the diameter of a unit-radius tile at its centre depth.
int decoration_lod(float pixel_diameter, int previous = -1);

struct DecorationPose {
  std::string key;
  int rotation;
};

// Empty selects ordinary scenery. Landmark slots replace the entire layout.
DecorationPose decoration_pose(const Tile& tile, const std::string& landmark = {});

// Edge layouts face +X (edge 5) and are instantiated only on the lake side.
const char* shoreline_layout(const Tile& tile, const PlacementScore& contacts, int edge);

struct DecorationInstance {
  std::string model;
  float x = 0, lift = 0, z = 0;
  float scale = 1, yaw = 0;
};
using DecorationLayout = std::map<std::string, std::vector<DecorationInstance>>;

DecorationLayout read_decoration_layout(const std::filesystem::path& layout);

struct DecorationMeshes {
  std::map<std::string, std::vector<TerrainVertex>> tiles;
  std::vector<TerrainVertex> village, duck;
};
DecorationMeshes build_decorations(const std::filesystem::path& layout, const ArtPack& pack,
                                   const ArtPack& defaults, int lod = 0);
