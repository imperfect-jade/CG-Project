#pragma once
#include <array>
#include <vector>

struct Vertex {
  float position[3];
  float color[3];
};

struct Mesh {
  std::vector<Vertex> vertices;
  std::vector<unsigned short> indices;
};

Mesh make_hex_prism(float radius, float height);
Mesh make_terrain_hex(const std::array<char, 6>& edges, float radius, float height);
