#include "terrain_mesh.hpp"
#include "river_mesh.hpp"

#include <algorithm>
#include <cmath>

namespace {
constexpr float pi = 3.14159265358979323846f;
}

int terrain_group(char terrain) {
  switch (terrain) {
    case 'F': return 1;
    case 'W': return 2;
    case 'V': return 3;
    default: return 0;
  }
}

TerrainMesh make_textured_tile(const Tile& tile, float radius, float height,
                               const PlacementScore& contacts) {
  TerrainMesh mesh;
  const float half = height * 0.5f;
  auto add = [&](float x, float y, float z, float nx, float ny, float nz,
                 float red, float green, float blue) {
    mesh.vertices.push_back({{x, y, z}, {x, z}, {nx, ny, nz}, {red, green, blue}});
    return static_cast<unsigned short>(mesh.vertices.size() - 1);
  };
  auto triangle = [&](int group, unsigned short a, unsigned short b, unsigned short c) {
    mesh.indices[group].insert(mesh.indices[group].end(), {a, b, c});
  };
  float x[6], z[6];
  for (int i = 0; i < 6; ++i) {
    const float angle = (i + 0.5f) * pi / 3.0f;
    x[i] = radius * std::cos(angle);
    z[i] = radius * std::sin(angle);
  }
  const auto bottom = add(0, -half, 0, 0, -1, 0, 0.72f, 0.61f, 0.46f);
  unsigned short bottom_ring[6];
  for (int i = 0; i < 6; ++i)
    bottom_ring[i] = add(x[i], -half, z[i], 0, -1, 0, 0.72f, 0.61f, 0.46f);
  const bool lake = !tile.is_river() &&
                    std::find(tile.edges.begin(),tile.edges.end(),'W') != tile.edges.end();
  if (tile.is_river())
    append_river_surface(mesh, tile, contacts, radius, half);
  else if (lake)
    append_lake_surface(mesh, tile, contacts, radius, half);
  for (int i = 0; i < 6; ++i) {
    const int next = (i + 1) % 6;
    if (!tile.is_river() && !lake) {
      const auto center = add(0, half, 0, 0, 1, 0, 1, 1, 1);
      const auto first = add(x[i], half, z[i], 0, 1, 0, 1, 1, 1);
      const auto second = add(x[next], half, z[next], 0, 1, 0, 1, 1, 1);
      triangle(terrain_group(tile.edge(i)), center, second, first);
    }
    triangle(4, bottom, bottom_ring[i], bottom_ring[next]);
    if (contacts.edges[i] != 0) {
      // Lake shores are already cut into the surface. Other boundaries keep a thin lip.
      if (contacts.edges[i] < 0 && !(lake && tile.edge(i)=='W')) {
        constexpr float inner = .976f;
        constexpr float lift = .002f;
        const auto a = add(x[i],half+lift,z[i],0,1,0,.68f,.57f,.40f);
        const auto b = add(x[next],half+lift,z[next],0,1,0,.68f,.57f,.40f);
        const auto c = add(x[i]*inner,half+lift,z[i]*inner,0,1,0,.83f,.73f,.53f);
        const auto d = add(x[next]*inner,half+lift,z[next]*inner,0,1,0,.83f,.73f,.53f);
        triangle(4,a,c,b);
        triangle(4,b,c,d);
      }
      continue;
    }
    const float mid = (i + 1.0f) * pi / 3.0f;
    const float nx = std::cos(mid), nz = std::sin(mid);
    const auto a = add(x[i], half, z[i], nx, 0, nz, 0.84f, 0.75f, 0.59f);
    const auto b = add(x[next], half, z[next], nx, 0, nz, 0.84f, 0.75f, 0.59f);
    const auto c = add(x[i], -half, z[i], nx, 0, nz, 0.65f, 0.53f, 0.40f);
    const auto d = add(x[next], -half, z[next], nx, 0, nz, 0.65f, 0.53f, 0.40f);
    triangle(4, a, b, c);
    triangle(4, b, d, c);
  }
  return mesh;
}

void append_world_tile(TerrainMesh& board, const TerrainMesh& tile, int q, int r, int rotation) {
  const auto base = static_cast<unsigned short>(board.vertices.size());
  const float angle = -rotation * pi / 3.0f;
  const float c = std::cos(angle), s = std::sin(angle);
  const float offset_x = 1.7320508f * (q + 0.5f * r);
  const float offset_z = 1.5f * r;
  for (TerrainVertex vertex : tile.vertices) {
    const float x = vertex.position[0], z = vertex.position[2];
    vertex.position[0] = c * x + s * z + offset_x;
    vertex.position[2] = -s * x + c * z + offset_z;
    vertex.uv[0] = vertex.position[0];
    vertex.uv[1] = vertex.position[2];
    const float nx = vertex.normal[0], nz = vertex.normal[2];
    vertex.normal[0] = c * nx + s * nz;
    vertex.normal[2] = -s * nx + c * nz;
    board.vertices.push_back(vertex);
  }
  for (int group = 0; group < terrain_groups; ++group)
    for (unsigned short index : tile.indices[group])
      board.indices[group].push_back(static_cast<unsigned short>(base + index));
}
