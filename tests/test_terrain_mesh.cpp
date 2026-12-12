#include "scene/terrain_mesh.hpp"
#include "game/rules.hpp"

#include <cassert>
#include <cmath>
#include <algorithm>

namespace {
// Check the whole top, including the narrow sand strips. A folded strip gives
// a reversed triangle; a hole or overlap changes the total area.
void check_surface(const TerrainMesh& mesh) {
  double area = 0;
  for (const auto& group : mesh.indices) {
    for (std::size_t i = 0; i < group.size(); i += 3) {
      const auto& a = mesh.vertices.at(group[i]);
      const auto& b = mesh.vertices.at(group[i+1]);
      const auto& c = mesh.vertices.at(group[i+2]);
      if (a.normal[1] < .99f) continue;
      const float twice = (b.position[2]-a.position[2])*(c.position[0]-a.position[0])
                        - (b.position[0]-a.position[0])*(c.position[2]-a.position[2]);
      assert(twice > 0);
      area += twice * .5;
    }
  }
  assert(std::abs(area - 1.5 * std::sqrt(3.)) < .0001);
}

float water_width(const TerrainMesh& mesh, int edge) {
  const float angle = (edge + 1) * 1.04719755f;
  const float x = std::cos(angle), z = std::sin(angle);
  // Adjacent lake sectors can touch a corner without sharing any edge length.
  float low = 1, high = -1, width = 0;
  const auto& water = mesh.indices[2];
  for (std::size_t i = 0; i < water.size(); i += 3) {
    for (int side = 0; side < 3; ++side) {
      const auto& p = mesh.vertices[water[i+side]].position;
      const auto& q = mesh.vertices[water[i+(side+1)%3]].position;
      if (std::abs(p[0]*x + p[2]*z - .8660254f) > .0001f ||
          std::abs(q[0]*x + q[2]*z - .8660254f) > .0001f) continue;
      const float a = p[2]*x - p[0]*z, b = q[2]*x - q[0]*z;
      low = std::min({low, a, b});
      high = std::max({high, a, b});
      width += std::abs(a - b);
    }
  }
  assert(std::abs(high + low) < .0001f && std::abs(width - (high-low)) < .0001f);
  return width;
}

void check_rivers() {
  for (int a = 0; a < 6; ++a) {
    for (int b = a + 1; b < 6; ++b) {
      Tile river{tile_templates[0].edges, 18};
      river.edges[a] = river.edges[b] = 'W';
      for (int mask = 0; mask < 4; ++mask) {
        PlacementScore contact;
        contact.edges[a] = contact.edges[b] = 1;
        contact.lake_mouths[a] = (mask & 1) != 0;
        contact.lake_mouths[b] = (mask & 2) != 0;
        const auto channel = make_textured_tile(river, 1, .28f, contact);
        check_surface(channel);
        for (int edge : {a,b}) {
          const float width = water_width(channel, edge);
          if (!contact.lake_mouths[edge]) {
            assert(std::abs(width - .27f) < .0001f);
            continue;
          }
          PlacementScore shore;
          const int opposite = (edge + 3) % 6;
          shore.edges[opposite] = 1;
          shore.lake_mouths[opposite] = true;
          const auto lake = make_textured_tile({tile_templates[2].edges, 2}, 1, .28f, shore);
          check_surface(lake);
          assert(width > .4f && width < .6f);
          assert(std::abs(width - water_width(lake, opposite)) < .0001f);
        }
      }
    }
  }
}
}

int main() {
  const Tile mixed{{'G','F','W','V','G','F'}};
  const TerrainMesh tile = make_textured_tile(mixed, 1.0f, 0.28f);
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
  check_rivers();
  for (int edge=0; edge<6; ++edge) {
    PlacementScore contacts;
    contacts.edges[edge] = 1;
    auto joined = make_textured_tile(mixed,1,.28f,contacts);
    assert(joined.indices[4].size()+6 == tile.indices[4].size());
    contacts.edges[edge] = -1;
    auto shore = make_textured_tile(mixed,1,.28f,contacts);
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
