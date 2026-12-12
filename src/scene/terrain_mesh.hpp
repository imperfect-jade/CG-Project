#pragma once

#include <array>
#include <vector>

struct TerrainVertex {
  float position[3];
  float uv[2];
  float normal[3];
  float color[3];
};

// Groups 0-3 are G/F/W/V top surfaces; group 4 is the cream base.
struct TerrainMesh {
  std::vector<TerrainVertex> vertices;
  std::array<std::vector<unsigned short>, 5> indices;
};

TerrainMesh make_textured_tile(const std::array<char, 6>& edges, float radius, float height,
                               const std::array<int,6>& contacts = {});
void append_world_tile(TerrainMesh& board, const TerrainMesh& tile, int q, int r, int rotation);
