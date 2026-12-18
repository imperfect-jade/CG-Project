#include "app/creative.hpp"

#include <cassert>
#include <chrono>
#include <fstream>

namespace fs = std::filesystem;

namespace {
std::string read_text(const fs::path& path) {
  std::ifstream in(path);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

void test_tool_menu() {
  Creative e;
  e.start({});
  assert(e.place());
  e.open_tools();
  assert(e.panel == BuildPanel::Tools);
  const int first = static_cast<int>(e.first_tool());
  const int count = static_cast<int>(BuildTool::Screenshot) + 1 - first;
  assert(first == static_cast<int>(BuildTool::Copy) && count == 12);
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
  e.tool = BuildTool::Guide;
  e.confirm();
  assert(e.book.open() && e.panel==BuildPanel::Tools && e.tool==BuildTool::Guide);
  e.book.page=-1;
  e.tool = BuildTool::Screenshot;
  e.confirm();
  assert(e.screenshot_requested && e.panel == BuildPanel::Map);
  e.screenshot_requested = false;
  e.panel = BuildPanel::Tools;
  e.tool = BuildTool::Save;
  e.confirm();
  assert(e.save_requested && e.panel == BuildPanel::Map);
}

void test_slot_persistence() {
  const auto folder = fs::temp_directory_path() /
      ("hexhaven-slots-test-" + std::to_string(
          std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directory(folder);
  PlayerProfile profile;
  profile.unlocked.set();
  Creative e;
  e.start(profile);
  e.slots = {0, 1, 2, 3, 18, 19, 20};
  const auto path = folder / "creative.slots";
  e.save_slots(path);
  assert(!e.save_error);
  const auto saved = read_text(path);
  assert(saved.rfind("HEXSLOTS 3", 0) == 0);
  assert(saved.find("objects") == std::string::npos);

  Creative loaded;
  loaded.start(profile);
  loaded.load_slots(path, profile);
  assert(loaded.slots == e.slots);

  // Unknown versions or invalid tile IDs keep the previous shortcuts.
  const auto bad = folder / "bad.slots";
  {
    std::ofstream out(bad);
    out << "HEXSLOTS 99\ntiles 1 1 1 1 1 1 1\n";
  }
  Creative untouched = loaded;
  untouched.load_slots(bad, profile);
  assert(untouched.slots == loaded.slots);
  const auto invalid = folder / "invalid.slots";
  {
    std::ofstream out(invalid);
    out << "HEXSLOTS 3\n0 1 2 3 18 19 999\n";
  }
  untouched.load_slots(invalid, profile);
  assert(untouched.slots == loaded.slots);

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
  test_tool_menu();
  test_slot_persistence();
  return 0;
}
