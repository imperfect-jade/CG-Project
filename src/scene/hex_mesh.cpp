#include "hex_mesh.hpp"

#include <cmath>

Mesh make_terrain_hex(const std::array<char, 6>& edges, float radius, float height) {
  constexpr float pi = 3.14159265358979323846f;
  Mesh mesh;
  const float half = height * 0.5f;
  auto add = [&](float x, float y, float z, float r, float g, float b) {
    mesh.vertices.push_back({{x, y, z}, {r, g, b}});
    return static_cast<unsigned short>(mesh.vertices.size() - 1);
  };
  auto triangle = [&](unsigned short a, unsigned short b, unsigned short c) {
    mesh.indices.insert(mesh.indices.end(), {a, b, c});
  };
  float x[6], z[6];
  for (int i = 0; i < 6; ++i) {
    const float angle = (i + 0.5f) * pi / 3.0f;
    x[i] = radius * std::cos(angle);
    z[i] = radius * std::sin(angle);
  }
  const unsigned short bottom = add(0, -half, 0, 0.72f, 0.61f, 0.46f);
  unsigned short bottom_ring[6];
  for (int i = 0; i < 6; ++i) {
    bottom_ring[i] = add(x[i], -half, z[i], 0.72f, 0.61f, 0.46f);
  }
  for (int i = 0; i < 6; ++i) {
    const int next = (i + 1) % 6;
    const bool forest = edges[i] == 'F';
    const float r = forest ? 0.20f : 0.52f;
    const float g = forest ? 0.44f : 0.72f;
    const float b = forest ? 0.28f : 0.51f;
    const unsigned short top = add(0, half, 0, r, g, b);
    const unsigned short start = add(x[i], half, z[i], r, g, b);
    const unsigned short end = add(x[next], half, z[next], r, g, b);
    triangle(top, end, start);
  }
  for (int i = 0; i < 6; ++i) {
    const int next = (i + 1) % 6;
    triangle(bottom, bottom_ring[i], bottom_ring[next]);
    const unsigned short a = add(x[i], half, z[i], 0.84f, 0.75f, 0.59f);
    const unsigned short b = add(x[next], half, z[next], 0.84f, 0.75f, 0.59f);
    const unsigned short c = add(x[i], -half, z[i], 0.65f, 0.53f, 0.40f);
    const unsigned short d = add(x[next], -half, z[next], 0.65f, 0.53f, 0.40f);
    triangle(a, b, c);
    triangle(b, d, c);
  }
  return mesh;
}

Mesh make_hex_prism(float radius, float height) {
  return make_terrain_hex({'G', 'G', 'G', 'G', 'G', 'G'}, radius, height);
}
