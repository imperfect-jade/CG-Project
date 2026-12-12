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
  const std::array<char,6> edges{'G','F','W','V','G','F'};
  for (int edge=0; edge<6; ++edge) {
    std::array<int,6> contacts{};
    contacts[edge] = 1;
    auto joined = make_textured_tile(edges,1,.28f,contacts);
    assert(joined.indices[4].size()+6 == tile.indices[4].size());
    contacts[edge] = -1;
    auto shore = make_textured_tile(edges,1,.28f,contacts);
    assert(shore.indices[4].size() == tile.indices[4].size());
    bool boundary = false;
    for (const auto& vertex : shore.vertices) boundary |= vertex.position[1] > .14f;
    assert(boundary);
  }
  TerrainMesh board;
  append_world_tile(board, tile, 1, 0, 0);
  assert(board.vertices.size() == tile.vertices.size());
  assert(std::fabs(board.vertices[0].position[0] - (tile.vertices[0].position[0] + 1.7320508f)) < 0.001f);
  append_world_tile(board, tile, 2, 0, 1);
  assert(board.indices[0].size() == 12);
}
