#include "app/app_state.hpp"
#include "scene/hex_mesh.hpp"
#include "scene/camera.hpp"
#include "app/hold_motion.hpp"

#include <cassert>
#include <cmath>

int main() {
  HoldMotion hold;
  hold.press();
  assert(hold.advance(false, 0.016f) == 1.0f);
  hold.press();
  assert(hold.advance(true, 0.016f) == 1.0f);
  assert(hold.advance(true, 0.10f) == 0.0f);
  assert(hold.advance(true, 0.20f) > 0.0f);
  assert(hold.advance(false, 0.016f) == 0.0f);
  assert(hold.advance(true, 0.016f) == 1.0f);

  Camera camera;
  const float start_z = camera.target[2];
  camera.pan(0.0f, 1.0f, 1.0f);
  assert(camera.target[2] < start_z);
  camera.orbit(1.0f);
  assert(camera.azimuth > 0.0f);
  camera.zoom(-100.0f);
  assert(camera.distance == 14.0f);
  camera.zoom(100.0f);
  assert(camera.distance == 3.0f);
  for (float value : camera.view_matrix()) assert(std::isfinite(value));

  const Mesh mesh = make_hex_prism(1.0f, 0.25f);
  assert(mesh.indices.size() == 72); // six top, six bottom, twelve side triangles
  assert(!mesh.vertices.empty());
  for (unsigned short index : mesh.indices) assert(index < mesh.vertices.size());
  for (const Vertex& vertex : mesh.vertices)
    for (float value : vertex.position) assert(std::isfinite(value));
  const Mesh terrain = make_terrain_hex({'G', 'G', 'G', 'F', 'F', 'F'}, 1.0f, 0.28f);
  assert(terrain.indices.size() == 72);
  for (unsigned short index : terrain.indices) assert(index < terrain.vertices.size());
  const auto green = terrain.vertices[terrain.indices[0]].color[1];
  const auto forest = terrain.vertices[terrain.indices[9]].color[1];
  assert(green != forest);

  AppState state;
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Normal);
  state.apply(Action::Back);
  assert(state.screen == Screen::Menu);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Creative);
  state.apply(Action::Back);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Settings);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Music);
  state.apply(Action::Back);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Materials);
  state.apply(Action::Back);
  assert(state.screen == Screen::Settings && state.settings_selection==1);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Controls);
  state.apply(Action::Back);
  assert(state.screen == Screen::Settings);
  state.apply(Action::Back);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Quit);
  state.apply(Action::Back);
  assert(state.screen == Screen::Quit);

  AppState wrap;
  wrap.apply(Action::Left);
  assert(wrap.selection == 3);
  wrap.apply(Action::Right);
  assert(wrap.selection == 0);
}
