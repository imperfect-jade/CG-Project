#include "app/creative.hpp"

#include <cassert>
#include <chrono>
#include <cmath>
#include <fstream>

namespace fs = std::filesystem;

namespace {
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

std::string read_text(const fs::path& path) {
  std::ifstream in(path);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

bool near(float a, float b) { return std::fabs(a - b) < .0005f; }

void test_tool_menu() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());
  e.open_tools();
  assert(e.panel == BuildPanel::Tools);
  const int first = static_cast<int>(e.first_tool());
  const int count = static_cast<int>(BuildTool::Screenshot) + 1 - first;
  assert(first == static_cast<int>(BuildTool::Copy) && count == 11);
  assert(e.enabled(BuildTool::Copy) && e.enabled(BuildTool::Replace) &&
         e.enabled(BuildTool::Delete));
  assert(!e.enabled(BuildTool::Redo));
  assert(e.enabled(BuildTool::Grid) && e.enabled(BuildTool::RiverSnap) &&
         e.enabled(BuildTool::Photo) && e.enabled(BuildTool::Save) &&
         e.enabled(BuildTool::ExportObj) && e.enabled(BuildTool::Screenshot));

  e.tool = BuildTool::Grid;
  e.confirm();
  assert(!e.show_grid);
  assert(!e.grid_visible());
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::Grid;
  e.confirm();
  assert(e.show_grid && e.grid_visible());
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::Photo;
  e.confirm();
  assert(e.photo_mode && !e.grid_visible() && !e.slots_visible());
  e.toggle_photo();
  assert(e.grid_visible() && e.slots_visible());
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::ExportObj;
  e.confirm();
  assert(e.export_requested && e.panel == BuildPanel::Map);
  e.export_requested = false;
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::Screenshot;
  e.confirm();
  assert(e.screenshot_requested && e.panel == BuildPanel::Map);
  e.screenshot_requested = false;
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::Save;
  e.confirm();
  assert(e.save_requested && e.panel == BuildPanel::Map);
}

void test_default_scenery_and_move() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());
  assert(e.board.size() == 1 && e.objects.size() == 2);
  assert(e.objects[0].resource == "tree.broadleaf" &&
         e.objects[1].resource == "ground.flowers");
  assert(e.objects[0].tile && *e.objects[0].tile == HexCoord{});
  assert(!e.objects[0].user_added && !e.objects[0].edited);
  assert(near(e.objects[0].position[0], .30f) && near(e.objects[0].position[2], -.20f));
  assert(near(e.objects[0].rotation, -.40f) && near(e.objects[0].scale, 1.20f));
  assert(!e.scenery_modified({}));

  // Bound scenery follows tile rotation without changing local data.
  e.cursor = {};
  e.rotate(1);
  assert(e.board[0].tile.rotation == 1);
  assert(near(e.objects[0].position[0], .30f));
  const auto rotated = object_transform(e.objects[0], e.board);
  assert(near(rotated.rotation, -.40f + 1.04719755f));
  assert(!e.scenery_modified({}));

  // Moving a tile carries its bound scenery and remains undoable.
  const HexCoord destination{2, -1};
  e.cursor = {};
  e.confirm();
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

  // A legacy edited scenery entry triggers the tile-replacement choice.
  e.cursor = {};
  e.objects[0].edited = true;
  assert(e.scenery_modified({}));
  e.open_tools();
  e.navigate(0, -1);
  assert(e.tool == BuildTool::Replace);
  e.confirm();
  assert(e.panel == BuildPanel::ReplaceLibrary);
  e.navigate(1, 0);
  e.confirm();
  assert(e.panel == BuildPanel::Replace);
  e.confirm();
  assert(e.panel == BuildPanel::ReplaceChoice);
  e.confirm(); // Preserve modified scenery.
  assert(e.board[0].tile.template_index == 1);
  assert(e.objects.size() == 2 && e.objects[0].edited);
  assert(e.objects[0].tile && *e.objects[0].tile == HexCoord{});
}

void test_slot_persistence() {
  const auto folder = fs::temp_directory_path() /
      ("hexhaven-slots-test-" + std::to_string(
          std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directory(folder);
  const auto layout = sample_layout();
  PlayerProfile profile;
  profile.unlocked.set();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start(profile);
  e.slots = {0, 1, 2, 3, 18, 19, 20};
  e.object_slots = {"primitive.cone", "tree.broadleaf", "ground.flowers",
                    "primitive.cube", "tree.conifer", "primitive.sphere",
                    "primitive.cylinder"};
  const auto path = folder / "creative.slots";
  e.save_slots(path);
  assert(!e.save_error);
  const auto saved = read_text(path);
  assert(saved.rfind("HEXSLOTS 2", 0) == 0);
  assert(saved.find("objects") != std::string::npos);

  // The tile quickbar round-trips; legacy object fields are preserved untouched.
  Creative loaded;
  loaded.set_decoration_layout(&layout);
  loaded.start(profile);
  loaded.load_slots(path, profile);
  assert(loaded.slots == e.slots);
  assert(loaded.object_slots == e.object_slots);

  // Legacy 7-integer files still load and leave the legacy object fields alone.
  const auto legacy = folder / "legacy.slots";
  {
    std::ofstream out(legacy);
    out << "0 1 2 3 18 19 20 ";
  }
  Creative old;
  old.set_decoration_layout(&layout);
  old.start(profile);
  old.object_slots = {"primitive.frustum", "primitive.sphere", "primitive.cylinder",
                      "primitive.cone", "primitive.hex_prism", "primitive.cube",
                      "tree.conifer"};
  old.load_slots(legacy, profile);
  assert(old.slots == e.slots);
  assert(old.object_slots[6] == "tree.conifer");

  // Unknown versions or invalid tile IDs keep the previous shortcuts.
  const auto bad = folder / "bad.slots";
  {
    std::ofstream out(bad);
    out << "HEXSLOTS 99\ntiles 1 1 1 1 1 1 1\n";
  }
  Creative untouched = loaded;
  untouched.load_slots(bad, profile);
  assert(untouched.slots == loaded.slots && untouched.object_slots == loaded.object_slots);
  const auto invalid = folder / "invalid.slots";
  {
    std::ofstream out(invalid);
    out << "HEXSLOTS 2\ntiles 0 1 2 3 18 19 999\nobjects a b c d e f g\n";
  }
  untouched.load_slots(invalid, profile);
  assert(untouched.slots == loaded.slots && untouched.object_slots == loaded.object_slots);

  // A failed temporary write reports an error and preserves the last file.
  fs::create_directory(path.string() + ".tmp");
  loaded.save_slots(path);
  assert(loaded.save_error);
  assert(read_text(path) == saved);
  std::error_code ec;
  fs::remove_all(folder, ec);
}
}

int main() {
  Creative empty;
  empty.start({});
  assert(empty.preview_extras(empty.preview_board()).empty());
  test_tool_menu();
  test_default_scenery_and_move();
  test_slot_persistence();
  return 0;
}
