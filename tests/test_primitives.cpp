#include "app/app_state.hpp"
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

  Creative e;
  e.start({});
  e.cursor = {};
  const int first = e.add_primitive(PrimitiveKind::Cube);
  assert(first > 0 && e.objects.size() == 1);
  assert(e.selected() && e.selected()->kind == ObjectKind::Primitive);
  assert(e.selected()->resource == "primitive.cube");
  assert(e.selected()->user_added && !e.selected()->tile);
  assert(e.cycle_selected_color(1));
  assert(e.objects[0].color == object_color_presets[1]);
  assert(e.set_selected_color(static_cast<int>(object_color_presets.size())));
  assert(e.objects[0].color == object_color_presets[0]);
  const float scale = e.objects[0].scale;
  assert(e.scale_selected_object(1.5f));
  assert(std::fabs(e.objects[0].scale - scale * 1.5f) < .0001f);
  assert(e.rotate_selected_object(1));
  assert(std::fabs(e.objects[0].rotation - object_yaw_step) < .0001f);
  assert(e.move_selected_object(.5f, -.25f));
  assert(!e.objects[0].tile);
  const std::size_t before = e.objects.size();
  assert(e.delete_selected_object());
  assert(e.objects.size() == before - 1);
  e.undo();
  assert(e.objects.size() == before);

  // A primitive on a tile binds to that tile by default.
  e.cursor = {};
  assert(e.place());
  const int bound = e.add_primitive(PrimitiveKind::Frustum);
  assert(bound > 0);
  assert(e.selected() && e.selected()->tile && *e.selected()->tile == HexCoord{});
  e.cursor = {2, 0};
  const int independent = e.add_primitive(PrimitiveKind::Cone);
  assert(independent > bound);
  assert(e.selected() && !e.selected()->tile);
  const auto center = tile_center({2, 0});
  assert(std::fabs(e.selected()->position[0] - center[0]) < .0001f);
  assert(std::fabs(e.selected()->position[2] - center[2]) < .0001f);
}
