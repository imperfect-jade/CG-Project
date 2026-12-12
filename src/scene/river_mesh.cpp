#include "river_mesh.hpp"
#include "game/river.hpp"

#include <cmath>

namespace {
constexpr float step = 3.14159265f / 3;
constexpr float apothem = .8660254f;
constexpr float river_half_width = .135f;
constexpr float mouth_half_width = .245f;
constexpr float sand = .032f;
constexpr int grass = 0, water = 2, beach = 4;
using Index = unsigned short;

struct Point {
  float x, z;
  Point operator+(Point p) const { return {x + p.x, z + p.z}; }
  Point operator*(float k) const { return {x * k, z * k}; }
};

Point radial(float angle) { return {std::cos(angle), std::sin(angle)}; }
Point tangent(float angle) { return {-std::sin(angle), std::cos(angle)}; }

Point rim(float corner) {
  const float i = std::floor(corner);
  const float t = corner - i;
  return radial((i + .5f) * step) * (1 - t) + radial((i + 1.5f) * step) * t;
}

struct Surface {
  TerrainMesh& mesh;
  float radius, top;

  Index vertex(Point p, bool dry_bank = false) {
    p = p * radius;
    const auto index = static_cast<Index>(mesh.vertices.size());
    mesh.vertices.push_back({{p.x, top, p.z}, {p.x, p.z}, {0, 1, 0},
                             {1, dry_bank ? .81f : 1.f, dry_bank ? .55f : 1.f}});
    return index;
  }

  void triangle(int group, Index a, Index b, Index c) {
    mesh.indices[group].insert(mesh.indices[group].end(), {a, b, c});
  }
};

float flare(float t) {
  const float k = std::max(0.f, 1 - 3*t);
  return (mouth_half_width - river_half_width) * k*k * (3 - 2*k);
}
}

void append_river_surface(TerrainMesh& mesh, const Tile& tile, const PlacementScore& contacts,
                          float radius, float top) {
  Surface surface{mesh, radius, top};
  const RiverBend bend = river_bend(tile);
  const float angle = (bend.start + 1) * step;
  const Point start = radial(angle) * apothem;
  // The two edge lines meet at the centre of the circular bend. Both
  // banks cross the tile boundary perpendicular to it, even in a tight turn.
  const float turn_radius = bend.span == 1 ? .5f : 1.5f;
  const Point pivot = start + tangent(angle) * turn_radius;
  constexpr int segments = 12; // divisible by every bank's count of rim edges
  constexpr std::array<int, 5> materials{grass, beach, water, beach, grass};
  std::array<Index, 6> previous{};
  for (int i = 0; i <= segments; ++i) {
    const float t = float(i) / segments;
    const Point across = tangent(angle - (3 - bend.span) * step * t);
    const Point centre = bend.span == 3 ? start * (1 - 2*t) : pivot + across * -turn_radius;
    float width = river_half_width;
    if (contacts.lake_mouths[bend.start]) width += flare(t);
    if (contacts.lake_mouths[bend.end()]) width += flare(1 - t);
    const auto bank = [&](float offset, bool dry = false) {
      return surface.vertex(centre + across * offset, dry);
    };
    // Walk both grass boundaries in the same order as the channel.
    const std::array<Index, 6> row{{
      surface.vertex(rim(bend.start - (5 - bend.span) * t)),
      bank(-width - sand, true), bank(-width), bank(width), bank(width + sand, true),
      surface.vertex(rim(bend.start + 1 + (bend.span - 1) * t))
    }};
    if (i > 0) {
      for (std::size_t j = 0; j < materials.size(); ++j) {
        surface.triangle(materials[j], previous[j], row[j], previous[j+1]);
        // The short bank of a tight bend fans out from a single corner.
        if (j + 1 != materials.size() || bend.span != 1)
          surface.triangle(materials[j], previous[j+1], row[j], row[j+1]);
      }
    }
    previous = row;
  }
}

void append_lake_mouth(TerrainMesh& mesh, int edge, float radius, float top) {
  Surface surface{mesh, radius, top};
  const Point out = radial((edge + 1) * step);
  const Point along = tangent((edge + 1) * step);
  const Index centre = surface.vertex({0, 0});
  const Index left = surface.vertex(out * apothem + along * -mouth_half_width);
  const Index right = surface.vertex(out * apothem + along * mouth_half_width);
  surface.triangle(water, centre, right, left);
  // Two curved wedges taper the grass banks into the original lake sector.
  for (int side : {-1, 1}) {
    const auto point = [&](float offset, float inset, bool dry = false) {
      return surface.vertex(out * (apothem - inset) + along * (side * offset), dry);
    };
    const auto face = [&](int group, Index a, Index b, Index c) {
      if (side < 0) std::swap(b, c);
      surface.triangle(group, a, b, c);
    };
    Index wet = side < 0 ? left : right;
    Index dry = point(mouth_half_width + sand, 0, true);
    Index outer = dry;
    constexpr int segments = 6;
    for (int i = 1; i <= segments; ++i) {
      const float t = float(i) / segments;
      const float offset = mouth_half_width + (.5f - mouth_half_width) * t*t;
      const float bank = offset + sand * (1 - t*t);
      const Index next_wet = point(offset, .52f * t * (1 - t));
      const Index next_dry = point(bank, .42f * t * (1 - t), true);
      const Index next_outer = point(bank, 0);
      face(water, centre, next_wet, wet);
      face(beach, wet, next_wet, dry);
      if (i < segments) face(beach, dry, next_wet, next_dry);
      if (i > 1) face(grass, dry, next_dry, outer);
      if (i < segments) face(grass, outer, next_dry, next_outer);
      wet = next_wet;
      dry = next_dry;
      outer = next_outer;
    }
  }
}
