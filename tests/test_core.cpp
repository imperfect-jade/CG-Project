#include "app/app_state.hpp"
#include "scene/hex_mesh.hpp"

#include <cassert>
#include <cmath>

int main() {
  const Mesh mesh = make_hex_prism(1.0f, 0.25f);
  assert(mesh.indices.size() == 72); // six top, six bottom, twelve side triangles
  assert(!mesh.vertices.empty());
  for (unsigned short index : mesh.indices) assert(index < mesh.vertices.size());
  for (const Vertex& vertex : mesh.vertices)
    for (float value : vertex.position) assert(std::isfinite(value));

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
