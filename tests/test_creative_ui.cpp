#include "app/creative.hpp"
#include "scene/primitive.hpp"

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
  layout["landmark.town_hall"] = {
      {"landmark.town_hall", 0.f, 0.f, 0.f, 1.f, 0.f},
      {"tree.conifer", .1f, 0.f, .1f, 1.f, 0.f},
  };
  return layout;
}

int find_resource(const Creative& e, const std::string& resource) {
  for (int i = 0; i < static_cast<int>(e.object_choices.size()); ++i)
    if (e.object_catalog[e.object_choices[i]].resource == resource) return i;
  return -1;
}

std::string read_text(const fs::path& path) {
  std::ifstream in(path);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

void test_catalog_and_library() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  PlayerProfile profile;
  profile.unlocked.set();
  e.start(profile);
  assert(e.object_catalog.size() == 9);
  for (int i = 0; i < primitive_count; ++i) {
    assert(e.object_catalog[i].kind == ObjectKind::Primitive);
    assert(e.object_catalog[i].resource == primitive_resource(static_cast<PrimitiveKind>(i)));
  }
  bool broadleaf = false, flowers = false, conifer = false;
  for (const auto& entry : e.object_catalog) {
    assert(entry.resource.rfind("landmark.", 0) != 0);
    if (entry.resource == "tree.broadleaf") broadleaf = true;
    if (entry.resource == "ground.flowers") flowers = true;
    if (entry.resource == "tree.conifer") conifer = true;
  }
  assert(broadleaf && flowers && conifer);
  assert(object_display_name("tree.broadleaf") == U"阔叶树");
  assert(object_display_name("primitive.cube") == U"立方体");
  assert(object_display_name("mystery") == U"mystery");
  assert(e.object_resource_valid("primitive.cone"));
  assert(e.object_resource_valid("ground.flowers"));
  assert(!e.object_resource_valid("missing.model"));
  assert(!e.object_resource_valid("landmark.town_hall"));
  assert(!e.object_resource_valid(""));
  assert(!e.object_resource_valid("bad model"));

  // The library filters by category and confirming selects an object brush.
  assert(!e.object_browsing());
  e.open_object_library();
  assert(e.panel == BuildPanel::ObjectLibrary && e.object_category == 0);
  assert(e.object_choices.size() == primitive_count);
  e.change_object_category(1);
  assert(e.object_category == 1 && e.object_choices.size() == 3);
  const int flower_index = find_resource(e, "ground.flowers");
  assert(flower_index >= 0);
  e.object_focus = flower_index;
  e.confirm();
  assert(e.panel == BuildPanel::Map && e.edit_mode == EditMode::Object);
  assert(e.object_brush == "ground.flowers");

  // Opening the library from object mode remembers the model category, and a
  // second open enters shortcut assignment.
  e.open_object_library();
  assert(e.panel == BuildPanel::ObjectLibrary && e.object_category == 1);
  e.open_object_library();
  assert(e.panel == BuildPanel::ObjectAssign && e.object_assign_slot == e.object_slot);
  e.object_focus = find_resource(e, "ground.flowers");
  e.navigate(3, 0);
  assert(e.object_assign_slot == 3);
  e.confirm();
  assert(e.panel == BuildPanel::Map);
  assert(e.object_slots[3] == "ground.flowers");
  assert(e.object_slot == 3 && e.object_brush == "ground.flowers");
  e.select_object_slot(6);
  assert(e.object_slot == 6 && e.object_slots[6] == "tree.broadleaf");
  assert(e.object_brush == "tree.broadleaf");
  e.back();
  assert(e.panel == BuildPanel::Map);

  // Object mode placement binds on tiles and stays independent off-board.
  e.edit_mode = EditMode::Object;
  e.cursor = {};
  assert(e.place_object_brush());
  assert(e.objects.size() == 1 && e.objects[0].resource == "tree.broadleaf");
  assert(!e.objects[0].tile);
  e.select_object_resource("primitive.cube");
  assert(e.object_slot == 0 && e.object_brush == "primitive.cube");
  assert(e.place_object_brush());
  assert(e.objects.size() == 2 && e.objects.back().kind == ObjectKind::Primitive);
  e.edit_mode = EditMode::Tile;
  e.cursor = {};
  assert(e.place());
  const auto after_tile = e.objects.size();
  assert(after_tile >= 3);
  e.edit_mode = EditMode::Object;
  assert(e.place_object_brush());
  assert(e.objects.size() == after_tile + 1 && e.objects.back().kind == ObjectKind::Primitive);
  assert(e.objects.back().tile && *e.objects.back().tile == HexCoord{});
  e.toggle_mode();
  assert(e.edit_mode == EditMode::Tile);
  e.toggle_mode();
  assert(e.edit_mode == EditMode::Object);
  // Object brush placement ignores tile overlap while tile placement does not.
  e.edit_mode = EditMode::Tile;
  const auto tiles = e.board.size();
  assert(!e.place());
  assert(e.board.size() == tiles);
}

void test_object_tools_and_lighting() {
  const auto layout = sample_layout();
  Creative e;
  e.set_decoration_layout(&layout);
  e.start({});
  assert(e.place());
  e.cursor = {};
  e.selected_object = 0;
  e.open_object_tools();
  assert(e.panel == BuildPanel::ObjectTools && e.edit_mode == EditMode::Object);
  assert(e.selected() != nullptr);
  const auto selected_before = *e.selected();
  const auto edits_before = e.edits();
  assert(e.run_object_action(ObjectAction::MoveXPlus));
  assert(e.selected()->position[0] > selected_before.position[0]);
  assert(e.edits() > edits_before);
  e.undo();
  assert(std::fabs(e.selected()->position[0] - selected_before.position[0]) < 1e-5f);
  e.redo();
  assert(e.selected()->position[0] > selected_before.position[0]);

  const auto before_move = e.selected()->position;
  assert(e.run_object_action(ObjectAction::MoveXMinus));
  assert(e.selected()->position[0] < before_move[0]);
  assert(e.run_object_action(ObjectAction::MoveZPlus));
  assert(e.run_object_action(ObjectAction::MoveZMinus));
  const float yaw = e.selected()->rotation;
  assert(e.run_object_action(ObjectAction::RotateLeft));
  assert(e.selected()->rotation < yaw);
  assert(e.run_object_action(ObjectAction::RotateRight));
  const float scale = e.selected()->scale;
  assert(e.run_object_action(ObjectAction::ScaleUp));
  assert(e.selected()->scale > scale);
  assert(e.run_object_action(ObjectAction::ScaleDown));
  assert(e.run_object_action(ObjectAction::Color));
  assert(e.selected()->color == object_color_presets[1]);
  assert(e.run_object_action(ObjectAction::Texture));
  assert(e.selected()->texture == "G");
  assert(e.run_object_action(ObjectAction::SpecularUp));
  assert(e.selected()->specular > 0.f);
  assert(e.run_object_action(ObjectAction::SpecularDown));
  const bool was_bound = e.selected()->tile.has_value();
  assert(e.run_object_action(ObjectAction::Bind));
  assert(e.selected()->tile.has_value() != was_bound);
  assert(e.run_object_action(ObjectAction::Bind));
  assert(e.selected()->tile.has_value() == was_bound);
  const auto before_cycle = e.selected()->id;
  assert(e.run_object_action(ObjectAction::Select));
  assert(e.selected()->id != before_cycle);
  const auto count = e.objects.size();
  assert(e.run_object_action(ObjectAction::Delete));
  assert(e.objects.size() == count - 1 && e.selected() == nullptr);
  // Undo and redo remain available while the tool panel is open.
  assert(e.panel == BuildPanel::ObjectTools);
  e.undo();
  assert(e.objects.size() == count);
  e.redo();
  assert(e.objects.size() == count - 1);
  e.undo();
  assert(e.objects.size() == count);
  assert(e.run_object_action(ObjectAction::Back));
  assert(e.panel == BuildPanel::Map);
  assert(!e.selected());
  assert(!e.run_object_action(ObjectAction::MoveXPlus));

  // The Tools menu exposes the new object, lighting, export and screenshot tools.
  e.open_tools();
  assert(e.panel == BuildPanel::Tools);
  const int count_tools = static_cast<int>(BuildTool::Screenshot) - static_cast<int>(e.first_tool()) + 1;
  assert(count_tools == 17);
  for (int i = 0; i < count_tools; ++i) {
    e.tool = static_cast<BuildTool>(static_cast<int>(e.first_tool()) + i);
    assert(e.enabled(e.tool) == (e.tool != BuildTool::ClearScenery || e.tile_at(e.cursor)));
  }
  e.tool = BuildTool::ObjectMode;
  e.confirm();
  assert(e.panel == BuildPanel::Map && e.edit_mode == EditMode::Tile);
  e.tool = BuildTool::ClearScenery;
  assert(e.enabled(e.tool));
  e.panel = BuildPanel::Tools;
  e.confirm();
  assert(e.objects.empty());
  e.undo();
  assert(!e.objects.empty());
  // Clear scenery only deletes objects bound to the chosen tile.
  e.cursor = {2, 0};
  SceneObject loose;
  loose.kind = ObjectKind::Model;
  loose.resource = "tree.conifer";
  assert(e.add_scene_object(loose) > 0);
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::ClearScenery;
  assert(!e.enabled(e.tool));
  e.cursor = {};
  e.panel = BuildPanel::Tools;
  e.confirm();
  assert(e.objects.size() == 1 && e.objects[0].resource == "tree.conifer");
  e.undo();
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::ExportObj;
  e.confirm();
  assert(e.export_requested);
  e.export_requested = false;
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::Screenshot;
  e.confirm();
  assert(e.screenshot_requested);
  e.screenshot_requested = false;
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::Lighting;
  e.confirm();
  assert(e.panel == BuildPanel::Lighting);
  e.back();
  assert(e.panel == BuildPanel::Map);

  // Lighting controls adjust direction, color and intensity and reset together.
  e.open_lighting();
  assert(e.panel == BuildPanel::Lighting);
  const auto original = e.lighting;
  const auto before_light = e.edits();
  assert(e.run_light_action(LightAction::AzimuthPlus));
  assert(e.lighting.direction != original.direction);
  assert(e.edits() == before_light + 1);
  assert(e.run_light_action(LightAction::ElevationDown));
  const auto tilted = e.lighting.normalized_direction();
  const float length = std::sqrt(tilted[0] * tilted[0] + tilted[1] * tilted[1] +
                                 tilted[2] * tilted[2]);
  assert(std::fabs(length - 1.f) < 1e-4f);
  assert(e.run_light_action(LightAction::ColorNext));
  assert(e.lighting.color == light_color_presets[1]);
  assert(e.run_light_action(LightAction::ColorPrev));
  assert(e.lighting.color == light_color_presets[0]);
  assert(e.run_light_action(LightAction::IntensityUp));
  assert(e.lighting.intensity > original.intensity);
  assert(e.run_light_action(LightAction::IntensityDown));
  assert(e.run_light_action(LightAction::Reset));
  assert(e.lighting.direction == original.direction);
  assert(e.lighting.color == original.color);
  assert(e.lighting.intensity == original.intensity);
  assert(e.run_light_action(LightAction::Back));
  assert(e.panel == BuildPanel::Map);
  // Lighting rejects invalid elevation extremes without producing NaN.
  e.adjust_light_direction(0.f, 100.f);
  const auto high = e.lighting.normalized_direction();
  assert(std::isfinite(high[0]) && std::isfinite(high[1]) && std::isfinite(high[2]));
  e.adjust_light_direction(0.f, -100.f);
  const auto low = e.lighting.normalized_direction();
  assert(std::isfinite(low[0]) && std::isfinite(low[1]) && std::isfinite(low[2]));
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
  e.object_slot = 2;
  e.object_brush = "ground.flowers";
  const auto path = folder / "creative.slots";
  e.save_slots(path);
  assert(!e.save_error);
  const auto saved = read_text(path);
  assert(saved.rfind("HEXSLOTS 2", 0) == 0);
  assert(saved.find("objects") != std::string::npos);

  Creative loaded;
  loaded.set_decoration_layout(&layout);
  loaded.start(profile);
  loaded.load_slots(path, profile);
  assert(loaded.slots == e.slots);
  assert(loaded.object_slots == e.object_slots);
  assert(loaded.object_slot == 0 && loaded.object_brush == "primitive.cone");

  // Legacy 7-integer files stay loadable and keep default object shortcuts.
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
  assert(old.object_resource_valid(old.object_brush));

  // Invalid object resources are replaced individually instead of discarding tiles.
  const auto partial = folder / "partial.slots";
  {
    std::ofstream out(partial);
    out << "HEXSLOTS 2\ntiles 0 1 2 3 18 19 20\nobjects landmark.town_hall tree.broadleaf "
           "missing.model tree.conifer ground.flowers primitive.cube primitive.cone\n";
  }
  Creative repaired;
  repaired.set_decoration_layout(&layout);
  repaired.start(profile);
  repaired.load_slots(partial, profile);
  assert(repaired.slots == e.slots);
  assert(repaired.object_slots[1] == "tree.broadleaf");
  assert(repaired.object_slots[3] == "tree.conifer");
  assert(repaired.object_resource_valid(repaired.object_slots[0]));
  assert(repaired.object_resource_valid(repaired.object_slots[2]));
  assert(repaired.object_slots[0] != "landmark.town_hall" &&
         repaired.object_slots[2] != "missing.model");

  // Unknown versions or unreadable tokens keep the previous shortcuts.
  const auto bad = folder / "bad.slots";
  {
    std::ofstream out(bad);
    out << "HEXSLOTS 99\ntiles 1 1 1 1 1 1 1\n";
  }
  Creative untouched = loaded;
  untouched.load_slots(bad, profile);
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
  empty.toggle_mode();
  assert(empty.preview_board().empty());
  empty.open_object_tools();
  empty.navigate(0,-1);
  assert(empty.object_tool_focus==1);
  empty.navigate(1,0);
  assert(empty.object_tool_focus==9);
  empty.back();
  empty.open_lighting();
  empty.navigate(1,0);
  assert(empty.light_focus==5);
  empty.navigate(0,1);
  assert(empty.light_focus==9);
  empty.back();
  assert(empty.preview_extras(empty.preview_board()).empty());
  test_catalog_and_library();
  test_object_tools_and_lighting();
  test_slot_persistence();
  return 0;
}
