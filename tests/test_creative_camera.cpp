#include "app/app_state.hpp"
#include "scene/camera.hpp"

#include <cassert>
#include <cmath>

namespace {
bool near(float a, float b, float tolerance = .001f) {
  return std::fabs(a - b) < tolerance;
}
}

int main() {
  Camera camera;
  camera.fit({});
  assert(near(camera.target[0], 0.85f) && near(camera.target[2], 0.f));
  assert(near(camera.distance, 7.5f));

  // Two distant islands: target is centered and fit distance grows to include both.
  std::vector<PlacedTile> board{
      {{0, 0}, {tile_templates[0].edges, 0}},
      {{8, 0}, {tile_templates[1].edges, 1}},
  };
  camera.orbit(.4f);
  camera.fit(board);
  assert(near(camera.azimuth, .4f));
  assert(near(camera.target[0], 1.7320508f * 4.f));
  assert(near(camera.target[2], 0.f));
  assert(camera.distance > 4.f && camera.distance <= 60.f);
  const auto fitted = camera.distance;
  assert(fitted > 14.f);
  camera.zoom(0.f);
  assert(near(camera.distance, fitted));
  camera.zoom(1.f);
  assert(near(camera.distance, fitted - .5f));
  const float half_span = 1.7320508f * 4.f + 1.f;
  // Ground-plane radius must fit inside the vertical half-field of view.
  assert(camera.distance * .577f > half_span);

  // A compact board sits closer than a spread-out one.
  std::vector<PlacedTile> compact_board{
      {{0, 0}, {tile_templates[0].edges, 0}},
  };
  std::vector<PlacedTile> spread_board{
      {{0, 0}, {tile_templates[0].edges, 0}},
      {{8, 0}, {tile_templates[1].edges, 1}},
  };
  Camera compact;
  compact.fit(compact_board);
  Camera spread;
  spread.fit(spread_board);
  assert(compact.distance < spread.distance);

  // Photo mode hides grid and shortcut slots without changing show_grid preference.
  Creative e;
  e.start({});
  assert(e.show_grid && e.grid_visible() && e.slots_visible());
  e.show_grid = false;
  assert(!e.grid_visible() && e.slots_visible());
  e.show_grid = true;
  assert(e.preview_board().size()==1);
  e.open_tools();
  e.tool=BuildTool::Photo;
  e.confirm();
  assert(e.photo_mode && e.preview_board().empty());
  assert(!e.grid_visible() && !e.slots_visible());
  e.toggle_photo();
  assert(e.grid_visible() && e.slots_visible());
  return 0;
}
