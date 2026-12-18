#include "app/app_state.hpp"

#include <cassert>
#include <chrono>
#include <cmath>
#include <fstream>

namespace fs = std::filesystem;

int main() {
  const auto folder = fs::temp_directory_path() / ("hexhaven-flow-test-" + std::to_string(
      std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directory(folder);
  PlayerProfile profile;
  AppState state;
  state.open_creative_saves(folder);
  Camera camera;

  // No saved worlds: the entry only offers New world and My worlds.
  assert(!state.can_continue_creative());
  assert(state.creative_entry_count() == 2);
  assert(state.new_world(camera, profile));
  assert(state.screen == Screen::Editor);
  assert(state.current_world == 1);
  assert(!state.creative_dirty(camera));
  assert(!fs::exists(creative_world_path(folder, 1)));

  // Edits make the map dirty until it is saved.
  assert(state.editor.place());
  assert(state.creative_dirty(camera));
  state.tick_creative(200.f,camera);
  assert(state.creative_saves==0 && !fs::exists(creative_world_path(folder,1)));
  state.tick_creative(150.f,camera);
  assert(state.save_world(camera));
  assert(!state.creative_dirty(camera));
  assert(state.creative_saves == 1);
  assert(fs::exists(creative_world_path(folder, 1)));
  assert(state.worlds.size() == 1 && state.worlds[0].tiles == 1);

  // Saving keeps undo history in memory.
  const auto tiles = state.editor.board.size();
  state.editor.undo();
  assert(state.editor.board.empty());
  state.editor.redo();
  assert(state.editor.board.size() == tiles);

  // Autosave runs only after three minutes and only when dirty.
  state.tick_creative(179.f, camera);
  assert(state.creative_saves == 1);
  state.editor.cursor = {1, 0};
  assert(state.editor.place());
  state.tick_creative(1.f, camera);
  assert(state.creative_saves == 2);
  assert(state.worlds[0].tiles == 2);
  state.tick_creative(180.f, camera);
  assert(state.creative_saves == 2);

  // Camera changes also count as unsaved modifications.
  camera.azimuth += .5f;
  assert(state.creative_dirty(camera));
  assert(state.save_world(camera));
  assert(!state.creative_dirty(camera));

  // Leaving with unsaved edits offers cancel, discard, or save-and-exit.
  state.editor.cursor = {2, 0};
  assert(state.editor.place());
  state.apply(Action::Back, {}, &camera);
  assert(state.screen == Screen::Editor && state.editor.panel == BuildPanel::Leave);
  state.editor.navigate(0, -1);
  state.editor.navigate(0, -1); // Continue editing
  assert(state.editor.leave_choice == 2);
  state.apply(Action::Confirm, {}, &camera);
  assert(state.screen == Screen::Editor && state.editor.panel == BuildPanel::Map);
  assert(state.editor.board.size() == 3);
  state.apply(Action::Back, {}, &camera);
  state.editor.navigate(0, -1); // Discard
  assert(state.editor.leave_choice == 1);
  state.apply(Action::Confirm, {}, &camera);
  assert(state.screen == Screen::Creative);
  assert(state.editor.board.empty());
  CreativeMapData saved;
  assert(CreativeMapStore::read(creative_world_path(folder, 1), saved).empty());
  assert(saved.board.size() == 2);

  // Reopening restores the map and its saved camera.
  state.refresh_worlds();
  assert(state.can_continue_creative());
  assert(state.open_world(0, camera, profile));
  assert(state.editor.board.size() == 2);
  assert(state.creative_dirty(camera) == false);
  assert(std::fabs(camera.azimuth - state.saved_world_camera.azimuth) < .0001f);
  // Loaded maps start with no serialized undo history.
  state.editor.undo();
  assert(state.editor.board.size() == 2);

  // Save-and-exit writes the pending edit before leaving.
  state.editor.cursor = {2, 0};
  assert(state.editor.place());
  state.apply(Action::Back, {}, &camera);
  assert(state.editor.panel == BuildPanel::Leave);
  state.apply(Action::Confirm, {}, &camera);
  assert(state.screen == Screen::Creative);
  assert(CreativeMapStore::read(creative_world_path(folder, 1), saved).empty());
  assert(saved.board.size() == 3);

  // Duplicating allocates the next free number and copies thumbnail when present.
  const auto thumb = creative_thumbnail_path(creative_world_path(folder, 1));
  const unsigned char pixels[] = {1, 2, 3, 255};
  assert(CreativeMapStore::write_thumbnail(thumb, 1, 1, pixels));
  assert(state.duplicate_world(0));
  assert(fs::exists(creative_world_path(folder, 2)));
  assert(fs::exists(creative_thumbnail_path(creative_world_path(folder, 2))));
  assert(state.worlds.size() == 2);

  // A corrupt map is listed as damaged without hiding the valid map.
  std::ofstream(folder / "world-09.hcw") << "broken\n";
  state.refresh_worlds();
  assert(state.worlds.size() == 3);
  int valid = 0, damaged = 0;
  for (const auto& entry : state.worlds) {
    if (entry.error.empty()) ++valid;
    else ++damaged;
  }
  assert(valid == 2 && damaged == 1);

  // Deleting removes the map and its thumbnail.
  int target = -1;
  for (int i = 0; i < static_cast<int>(state.worlds.size()); ++i)
    if (state.worlds[i].number == 2) target = i;
  assert(target >= 0);
  assert(state.delete_world(target));
  assert(!fs::exists(creative_world_path(folder, 2)));
  assert(!fs::exists(creative_thumbnail_path(creative_world_path(folder, 2))));

  fs::remove_all(folder);
}
