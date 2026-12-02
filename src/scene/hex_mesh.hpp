#pragma once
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
