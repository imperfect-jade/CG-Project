#include "app/app_state.hpp"
#include "scene/hex_mesh.hpp"
#include "scene/camera.hpp"
#include "game/normal_demo.hpp"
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

  NormalDemo demo;
  assert(!demo.placed && !demo.highlight && demo.rotation == 0);
  for (int i = 0; i < 6; ++i) demo.rotate(1);
  assert(demo.rotation == 0);
  demo.rotate(1);
  assert(demo.angle_radians() < 0.0f); // R1 turns clockwise from the default view.
  demo.rotate(-1);
  demo.rotate(-1);
  assert(demo.rotation == 5);
  demo.toggle_highlight();
  assert(demo.highlight);
  demo.toggle_highlight();
  assert(!demo.highlight);
  demo.place();
  assert(demo.placed);
  demo.rotate(1);
  demo.place();
  assert(demo.rotation == 5 && demo.placed);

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
  assert(state.screen == Screen::Quit);
  state.apply(Action::Back);
  assert(state.screen == Screen::Quit);

  AppState wrap;
  wrap.apply(Action::Left);
  assert(wrap.selection == 2);
  wrap.apply(Action::Right);
  assert(wrap.selection == 0);
}
