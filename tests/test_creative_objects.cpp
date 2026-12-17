#include "app/app_state.hpp"

#include <cassert>
#include <cmath>

namespace {
bool near(float a, float b) { return std::fabs(a - b) < .0005f; }

DecorationLayout sample_layout() {
  DecorationLayout layout;
  layout["GGGGGG"] = {
      {"tree.broadleaf", .30f, .10f, -.20f, 1.20f, .40f},
      {"ground.flowers", -.40f, 0.f, .50f, .90f, -.30f},
  };
  layout["FFFFFF"] = {
      {"tree.conifer", 0.f, .05f, .25f, 1.10f, .15f},
  };
  return layout;
}

void test_defaults_and_transforms() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());
  assert(e.board.size() == 1 && e.objects.size() == 2);
  assert(e.objects[0].resource == "tree.broadleaf" && e.objects[1].resource == "ground.flowers");
  assert(e.objects[0].tile && *e.objects[0].tile == HexCoord{});
  assert(!e.objects[0].user_added && !e.objects[0].edited);
  assert(near(e.objects[0].position[0], .30f) && near(e.objects[0].position[2], -.20f));
  assert(near(e.objects[0].rotation, -.40f) && near(e.objects[0].scale, 1.20f));
  assert(!e.scenery_modified({}));

  // Bound objects follow tile rotation without changing their local transform.
  e.cursor = {};
  e.rotate(1);
  assert(e.board[0].tile.rotation == 1);
  assert(near(e.objects[0].position[0], .30f));
  const auto rotated = object_transform(e.objects[0], e.board);
  assert(near(rotated.rotation, -.40f + 1.04719755f));
  assert(!e.scenery_modified({}));

  // Moving a bound object uses world axes while storing a local offset.
  assert(e.cycle_object(1));
  assert(e.selected() == &e.objects[0]);
  const auto before = object_transform(*e.selected(), e.board);
  assert(e.move_selected_object(1.f, 0.f));
  const auto after = object_transform(*e.selected(), e.board);
  assert(near(after.position[0] - before.position[0], 1.f));
  assert(near(after.position[2] - before.position[2], 0.f));
  assert(e.objects[0].edited && e.scenery_modified({}));

  e.undo();
  assert(!e.objects[0].edited && !e.scenery_modified({}));
  e.redo();
  assert(e.objects[0].edited);

  // Rotation and clamped uniform scale.
  const float yaw = e.objects[0].rotation;
  assert(e.rotate_selected_object(1));
  assert(near(e.objects[0].rotation, yaw + 1.04719755f));
  assert(e.scale_selected_object(10.f));
  assert(near(e.objects[0].scale, 4.f));
  assert(e.scale_selected_object(.001f));
  assert(near(e.objects[0].scale, .25f));

  // Unbinding and rebinding preserve the world transform.
  const auto world = object_transform(*e.selected(), e.board);
  assert(e.toggle_selected_binding());
  assert(!e.objects[0].tile);
  const auto independent = object_transform(*e.selected(), e.board);
  assert(near(independent.position[0], world.position[0]));
  assert(near(independent.position[2], world.position[2]));
  assert(near(independent.rotation, world.rotation));
  assert(e.toggle_selected_binding());
  assert(e.objects[0].tile && *e.objects[0].tile == HexCoord{});
  const auto rebound = object_transform(*e.selected(), e.board);
  assert(near(rebound.position[0], world.position[0]));
  assert(near(rebound.position[2], world.position[2]));
  assert(near(rebound.rotation, world.rotation));
}

void test_clear_and_independent_objects() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());
  e.cursor = {1, 0}; // Empty cell: a new object becomes independent.
  SceneObject loose;
  loose.kind = ObjectKind::Model;
  loose.resource = "animal.fawn";
  loose.position = {.1f, 0.f, .2f};
  const int loose_id = e.add_scene_object(loose);
  assert(loose_id > 0);
  const auto* added = e.selected();
  assert(added && !added->tile && added->user_added);
  const auto center = tile_center({1, 0});
  assert(near(added->position[0], center[0] + .1f));
  assert(near(added->position[2], center[2] + .2f));

  assert(e.clear_scenery({}));
  assert(e.objects.size() == 1 && e.objects[0].id == loose_id);
  e.undo();
  assert(e.objects.size() == 3);
  e.redo();
  assert(e.objects.size() == 1);
}

void test_replace_branches() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());
  assert(e.cycle_object(1));
  assert(e.move_selected_object(.2f, 0.f));
  assert(e.scenery_modified({}));

  auto start_replace = [&] {
    e.cursor = {};
    e.open_tools();               // Copy
    e.navigate(0, -1);            // Replace
    assert(e.tool == BuildTool::Replace);
    e.confirm();
    assert(e.panel == BuildPanel::ReplaceLibrary);
    e.navigate(1, 0);             // switch from GGGGGG to FFFFFF
    e.confirm();
    assert(e.panel == BuildPanel::Replace);
    e.confirm();
    assert(e.panel == BuildPanel::ReplaceChoice);
  };

  // Cancel keeps the map untouched.
  start_replace();
  e.navigate(0, -2); // index 2: cancel
  assert(e.replace_choice == 2);
  e.confirm();
  assert(e.panel == BuildPanel::Map);
  assert(e.board[0].tile.template_index == 0);
  assert(e.objects.size() == 2 && e.objects[0].edited);

  // Preserve keeps the modified scenery and transfers it to the new tile.
  start_replace();
  assert(e.replace_choice == 0);
  e.confirm();
  assert(e.board[0].tile.template_index == 1);
  assert(e.objects.size() == 2 && e.objects[0].edited);
  assert(e.objects[0].tile && *e.objects[0].tile == HexCoord{});

  e.undo();
  assert(e.board[0].tile.template_index == 0 && e.objects.size() == 2 && e.objects[0].edited);
  e.redo();
  assert(e.board[0].tile.template_index == 1 && e.objects.size() == 2);

  // Using the new default replaces the bound scenery with the new layout.
  start_replace(); // brush still GGGGGG; choose FFFFFF
  e.navigate(0, -1); // index 1: default
  assert(e.replace_choice == 1);
  e.confirm();
  assert(e.board[0].tile.template_index == 1);
  assert(e.objects.size() == 1 && e.objects[0].resource == "tree.conifer");
  assert(!e.objects[0].edited && !e.objects[0].user_added);
  assert(!e.scenery_modified({}));
  e.undo();
  assert(e.objects.size() == 2 && e.objects[0].resource == "tree.broadleaf");
}

void test_delete_confirmation() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());

  // Unmodified defaults delete without a prompt.
  e.cursor = {};
  e.open_tools();
  e.navigate(0, -2); // Copy -> Replace -> Delete
  assert(e.tool == BuildTool::Delete);
  e.confirm();
  assert(e.board.empty() && e.objects.empty());
  e.undo();
  assert(e.board.size() == 1 && e.objects.size() == 2);

  // Player-added or edited objects require confirmation.
  e.cursor = {};
  assert(e.cycle_object(1));
  assert(e.move_selected_object(.1f, 0.f));
  e.open_tools();
  e.navigate(0, -2);
  e.confirm();
  assert(e.panel == BuildPanel::ConfirmDelete);
  e.back();
  assert(e.panel == BuildPanel::Map && e.board.size() == 1);
  e.open_tools();
  e.navigate(0, -2);
  e.confirm();
  e.confirm();
  assert(e.board.empty() && e.objects.empty());
  e.undo();
  assert(e.board.size() == 1 && e.objects.size() == 2 && e.objects[0].edited);
}

void test_move_carries_bound_objects() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());
  const HexCoord destination{2, -1};
  e.cursor = {};
  e.confirm(); // Pick up the tile.
  assert(e.panel == BuildPanel::Move);
  e.cursor = destination;
  const auto before_world = object_transform(e.objects[0], e.board);
  e.confirm();
  assert(e.panel == BuildPanel::Map && e.board[0].coord == destination);
  assert(e.objects[0].tile && *e.objects[0].tile == destination);
  const auto old_center = tile_center({});
  const auto new_center = tile_center(destination);
  const auto moved = object_transform(e.objects[0], e.board);
  assert(near(moved.position[0] - before_world.position[0], new_center[0] - old_center[0]));
  assert(near(moved.position[2] - before_world.position[2], new_center[2] - old_center[2]));
  e.undo();
  assert(e.board[0].coord == HexCoord{} && e.objects[0].tile && *e.objects[0].tile == HexCoord{});
}
}

int main() {
  {
    auto layout = sample_layout();
    layout["landmark.town_hall"] = {{"landmark.town_hall"}, {"tree.conifer"}};
    Creative e;
    e.set_decoration_layout(&layout);
    PlayerProfile profile;
    profile.unlocked.set();
    e.start(profile);
    assert(e.preview_extras(e.preview_board()).size()==2 && e.objects.empty());
    e.brush=Tile{tile_definition(base_template_count).edges,base_template_count};
    assert(e.place());
    assert(e.objects.size()==1 && e.objects.front().resource=="tree.conifer");
    e.confirm();
    e.cursor={2,1};
    auto moving=e.preview_extras(e.preview_board());
    assert(moving.size()==2 && e.hidden_by_preview(e.objects.front()));
    for (const auto& object : moving) assert(object.tile==e.cursor);
    e.confirm();
    assert(e.clear_scenery(e.cursor) && e.objects.empty());
    auto fixed=e.preview_extras(e.preview_board());
    assert(fixed.size()==1 && fixed.front().resource=="landmark.town_hall");
    assert(!e.add_scene_object(fixed.front()) && e.objects.empty());
    e.undo();
    assert(e.objects.size()==1);
  }
  test_defaults_and_transforms();
  test_clear_and_independent_objects();
  test_replace_branches();
  test_delete_confirmation();
  test_move_carries_bound_objects();
}
