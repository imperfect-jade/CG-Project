#include "scene/terrain_mesh.hpp"

#include <cassert>
#include <cmath>

int main() {
  const TerrainMesh tile = make_textured_tile({'G','F','W','V','G','F'}, 1.0f, 0.28f);
  assert(tile.indices[0].size() == 6);
  assert(tile.indices[1].size() == 6);
  assert(tile.indices[2].size() == 3);
  assert(tile.indices[3].size() == 3);
  assert(tile.indices[4].size() == 54);
  for (const auto& group : tile.indices)
    for (unsigned short index : group) assert(index < tile.vertices.size());
  for (const TerrainVertex& vertex : tile.vertices) {
    for (float value : vertex.position) assert(std::isfinite(value));
    for (float value : vertex.uv) assert(std::isfinite(value));
    for (float value : vertex.normal) assert(std::isfinite(value));
  }
  TerrainMesh board;
  append_world_tile(board, tile, 1, 0, 0);
  assert(board.vertices.size() == tile.vertices.size());
  assert(std::fabs(board.vertices[0].position[0] - (tile.vertices[0].position[0] + 1.7320508f)) < 0.001f);
  append_world_tile(board, tile, 2, 0, 1);
  assert(board.indices[0].size() == 12);
}
