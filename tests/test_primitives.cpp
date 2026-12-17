#include "scene/primitive.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace {
bool finite(const std::array<float, 3>& v) {
  return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
}

int main() {
  for (int i = 0; i < primitive_count; ++i) {
    const auto kind = static_cast<PrimitiveKind>(i);
    PrimitiveKind parsed{};
    assert(primitive_from_resource(primitive_resource(kind), parsed) && parsed == kind);
    const std::array<float, 3> color{{.2f, .4f, .6f}};
    const auto mesh = make_primitive_mesh(kind, color);
    assert(!mesh.empty() && mesh.size() % 3 == 0);
    float min_y = 1e9f, max_y = -1e9f;
    for (const auto& vertex : mesh) {
      assert(finite(vertex.position) && finite(vertex.normal) && finite(vertex.color));
      assert(vertex.color == color);
      const float length = std::sqrt(vertex.normal[0] * vertex.normal[0] +
                                    vertex.normal[1] * vertex.normal[1] +
                                    vertex.normal[2] * vertex.normal[2]);
      assert(std::fabs(length - 1.f) < .001f);
      assert(std::fabs(vertex.position[0]) <= .55f);
      assert(std::fabs(vertex.position[2]) <= .55f);
      min_y = std::min(min_y, vertex.position[1]);
      max_y = std::max(max_y, vertex.position[1]);
    }
    assert(min_y >= -.0001f);
    assert(max_y > .2f && max_y <= .7f);
  }
  PrimitiveKind unknown{};
  assert(!primitive_from_resource("missing", unknown));

}
