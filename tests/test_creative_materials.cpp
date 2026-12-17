#include "app/app_state.hpp"
#include "scene/primitive.hpp"

#include <cassert>
#include <cmath>

namespace {
bool near(float a, float b) { return std::fabs(a - b) < .0001f; }
}

int main() {
  Lighting light;
  const auto up = light.shade({0, 1, 0});
  const auto down = light.shade({0, -1, 0});
  assert(up[1] > down[1]);
  light.direction = {0, 0, 0};
  const auto fallback = light.normalized_direction();
  assert(fallback[1] == 1.f && fallback[0] == 0.f && fallback[2] == 0.f);
  light.intensity = 0.f;
  assert(light.shade({0, 1, 0})[0] == 0.f);

  Creative e;
  e.start({});
  e.cursor = {};
  const int id = e.add_primitive(PrimitiveKind::Cylinder);
  assert(id > 0 && e.selected());
  assert(e.objects[0].texture.empty());
  assert(e.cycle_selected_texture(1));
  assert(e.objects[0].texture == "G");
  assert(e.objects[0].edited);
  assert(e.set_selected_texture("V"));
  assert(e.objects[0].texture == "V");
  assert(!e.set_selected_texture("unknown"));
  assert(e.objects[0].texture == "V");
  assert(e.cycle_selected_texture(1));
  assert(e.objects[0].texture.empty());
  assert(e.adjust_selected_specular(.35f));
  assert(near(e.objects[0].specular, .35f));
  assert(e.adjust_selected_specular(2.f));
  assert(near(e.objects[0].specular, 1.f));
  assert(e.adjust_selected_specular(-3.f));
  assert(near(e.objects[0].specular, 0.f));
  e.undo();
  assert(near(e.objects[0].specular, 1.f));
  e.undo();
  assert(near(e.objects[0].specular, .35f));

  e.set_light_direction(1.f, 2.f, 3.f);
  assert((e.lighting.direction == std::array<float, 3>{1.f, 2.f, 3.f}));
  const auto normalized = e.lighting.normalized_direction();
  const float length = std::sqrt(normalized[0] * normalized[0] +
                                 normalized[1] * normalized[1] +
                                 normalized[2] * normalized[2]);
  assert(near(length, 1.f));
  e.adjust_light_intensity(5.f);
  assert(near(e.lighting.intensity, 2.f));
  e.adjust_light_intensity(-5.f);
  assert(near(e.lighting.intensity, 0.f));
  assert(e.lighting.color == light_color_presets[0]);
  e.cycle_light_color(1);
  assert(e.lighting.color == light_color_presets[1]);
  e.set_light_color({{.5f, .25f, .75f}});
  assert(near(e.lighting.color[1], .25f));
}
