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
      assert(a.position[1]==.14f && b.position[1]==.14f && c.position[1]==.14f);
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
  if (width==0) return 0;
  assert(std::abs(high + low) < .0001f && std::abs(width - (high-low)) < .0001f);
  return width;
}

// Compare actual triangle segments in world space. Equal edge lengths alone
// miss both T-junctions and independently rounded endpoints.
using Point = std::array<float,2>;
using Segment = std::array<Point,2>;
std::vector<Segment> segments_on(const TerrainMesh& mesh, int edge, float x, float z) {
  const float angle = (edge+1)*1.04719755f;
  auto on_edge = [&](const TerrainVertex& v) {
    return std::abs((v.position[0]-x)*std::cos(angle) +
                    (v.position[2]-z)*std::sin(angle) - .8660254f) < .00001f;
  };
  std::vector<Segment> result;
  for (const auto& group : mesh.indices) {
    for (std::size_t i=0; i<group.size(); i+=3) {
      for (int j=0; j<3; ++j) {
        const auto& a = mesh.vertices[group[i+j]];
        const auto& b = mesh.vertices[group[i+(j+1)%3]];
        if (a.normal[1]<.99f || !on_edge(a) || !on_edge(b)) continue;
        assert(a.uv[0]==a.position[0] && a.uv[1]==a.position[2]);
        Segment pair{{{a.position[0],a.position[2]},{b.position[0],b.position[2]}}};
        if (pair[0]>pair[1]) std::swap(pair[0],pair[1]);
        result.push_back(pair);
      }
    }
  }
  std::sort(result.begin(),result.end());
  return result;
}

void check_seams() {
  constexpr int q = -3, r = 5;
  for (int id=0; id<int(tile_templates.size()); ++id) {
    for (int turn=0; turn<6; ++turn) {
      const Tile tile{tile_templates[id].edges,id,turn};
      for (int d=0; d<6; ++d) {
        const int opposite = (d+3)%6;
        const auto offset = hex_neighbors[d];
        // Face each half-edge with grass, lake, then a straight river outlet.
        for (int other : {0,2,18}) {
          const Tile neighbour{tile_templates[other].edges,other,(5-opposite+6)%6};
          const bool matches = tile.edge(d)==neighbour.edge(opposite);
          const bool mouth = matches && tile.edge(d)=='W' && tile.is_river()!=neighbour.is_river();
          PlacementScore a,b;
          a.edges[d] = b.edges[opposite] = matches ? 1 : -1;
          a.lake_mouths[d] = b.lake_mouths[opposite] = mouth;
          TerrainMesh left,right;
          const auto local = make_textured_tile(tile,1,.28f,a);
          check_surface(local);
          append_world_tile(left,local,q,r,0);
          append_world_tile(right,make_textured_tile(neighbour,1,.28f,b),q+offset.q,r+offset.r,0);
          const float x = 1.7320508f*(q+.5f*r), z = 1.5f*r;
          const auto first = segments_on(left,d,x,z);
          assert(!first.empty() && first==segments_on(right,d,x,z));
        }
      }
    }
  }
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
  check_surface(tile);
  for (int group=0; group<4; ++group) assert(!tile.indices[group].empty());
  assert(!tile.indices[bank_group].empty());
  assert(tile.indices[4].size() == 54);
  for (const auto& group : tile.indices)
    for (unsigned short index : group) assert(index < tile.vertices.size());
  for (const TerrainVertex& vertex : tile.vertices) {
    for (float value : vertex.position) assert(std::isfinite(value));
    for (float value : vertex.uv) assert(std::isfinite(value));
    for (float value : vertex.normal) assert(std::isfinite(value));
  }
  check_rivers();
  check_seams();
  // A lake can have open shores, mixed edges and several simultaneous mouths.
  for (int i=0; i<int(tile_templates.size()); ++i) {
    if (tile_templates[i].river) continue;
    for (int turn=0; turn<6; ++turn) {
      const Tile land{tile_templates[i].edges,i,turn};
      PlacementScore contacts;
      for (int edge=0; edge<6; ++edge) {
        if (land.edge(edge)!='W') continue;
        contacts.edges[edge] = -1;
        check_surface(make_textured_tile(land,1,.28f,contacts));
        contacts.edges[edge] = 1;
        auto open = make_textured_tile(land,1,.28f,contacts);
        check_surface(open);
        assert(std::abs(water_width(open,edge)-1.f)<.0001f);
        contacts.lake_mouths[edge] = true;
        auto connected = make_textured_tile(land,1,.28f,contacts);
        check_surface(connected);
        assert(std::abs(water_width(connected,edge)-.49f)<.0001f);
      }
    }
  }
  for (int edge=0; edge<6; ++edge) {
    PlacementScore contacts;
    contacts.edges[edge] = 1;
    auto joined = make_textured_tile(mixed,1,.28f,contacts);
    assert(joined.indices[4].size()+6 == tile.indices[4].size());
    contacts.edges[edge] = -1;
    auto shore = make_textured_tile(mixed,1,.28f,contacts);
    check_surface(shore);
    if (mixed.edge(edge)=='W') {
      assert(shore.indices[bank_group].size()>tile.indices[bank_group].size());
      assert(water_width(shore,edge)==0);
      continue;
    }
    assert(shore.indices[4].size() == joined.indices[4].size());
  }
  TerrainMesh board;
  append_world_tile(board, tile, 1, 0, 0);
  assert(board.vertices.size() == tile.vertices.size());
  assert(std::fabs(board.vertices[0].position[0] - (tile.vertices[0].position[0] + 1.7320508f)) < 0.001f);
  append_world_tile(board, tile, 2, 0, 1);
  assert(board.indices[0].size() == 2*tile.indices[0].size());
  assert(board.indices[bank_group].size() == 2*tile.indices[bank_group].size());
}
