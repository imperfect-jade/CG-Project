#include "app_state.hpp"
#include "game/landmarks.hpp"

#include <algorithm>
#include <chrono>

namespace fs = std::filesystem;
namespace {
bool same_camera(const Camera& a, const Camera& b) {
  return a.target == b.target && a.azimuth == b.azimuth && a.distance == b.distance;
}
}

void AppState::move_collection(int horizontal, int vertical) {
  const int count = static_cast<int>(landmarks.size());
  if (horizontal) collection_selection ^= 1;
  else collection_selection = (collection_selection - 2 * vertical + count) % count;
}

void AppState::move_creative_cursor(int direction) {
  if (!editor.can_move_cursor()) return;
  const auto step = hex_neighbors[direction];
  editor.cursor.q += step.q;
  editor.cursor.r += step.r;
}

void AppState::open_creative_saves(const fs::path& folder) {
  creative_folder = folder;
  worlds_selection = 0;
  creative_message.clear();
  refresh_worlds();
}

void AppState::refresh_worlds() {
  std::error_code ec;
  worlds = CreativeMapStore::list(creative_folder, ec);
  if (ec) {
    worlds.clear();
    creative_message = U"无法读取地图目录";
  }
  worlds_selection = std::clamp(worlds_selection, 0, static_cast<int>(worlds.size()));
}

bool AppState::can_continue_creative() const {
  return std::any_of(worlds.begin(), worlds.end(), [](const auto& entry) {
    return entry.error.empty();
  });
}

int AppState::creative_entry_count() const { return can_continue_creative() ? 3 : 2; }

bool AppState::creative_dirty(const Camera& camera) const {
  return editor.edits() != saved_edit_version || !same_camera(camera, saved_world_camera);
}

void AppState::move_creative_selection(int steps) {
  const int count = creative_entry_count();
  creative_selection = (creative_selection + steps + count * 4) % count;
}

void AppState::move_world_selection(int steps) {
  const int count = static_cast<int>(worlds.size()) + 1;
  worlds_selection = (worlds_selection + steps + count * 4) % count;
}

void AppState::move_world_prompt(int steps) {
  if (world_prompt == WorldPrompt::Manage)
    world_manage_choice = (world_manage_choice + steps + 3) % 3;
  else if (world_prompt == WorldPrompt::Delete || world_prompt==WorldPrompt::Unlock)
    world_delete_choice = (world_delete_choice + steps + 2) % 2;
}

void AppState::request_world_manage() {
  if (screen != Screen::Worlds || world_prompt != WorldPrompt::None) return;
  if (worlds_selection <= 0 || worlds_selection > static_cast<int>(worlds.size())) return;
  world_prompt = WorldPrompt::Manage;
  world_manage_choice = 0;
  creative_message.clear();
}

bool AppState::new_world(Camera& camera, const PlayerProfile& profile) {
  if (creative_folder.empty()) {
    creative_message = U"地图目录不可用";
    return false;
  }
  std::error_code ec;
  const int number = CreativeMapStore::next_number(creative_folder, ec);
  if (ec || number <= 0) {
    creative_message = U"无法创建世界";
    return false;
  }
  creative_return = screen == Screen::Worlds ? Screen::Worlds : Screen::Creative;
  editor.start(profile);
  current_world = number;
  current_world_path.clear();
  camera = {};
  camera.target = {0.f, 0.f, 0.f};
  camera.distance = 10.f;
  saved_edit_version = editor.edits();
  saved_world_camera = camera;
  autosave_time = 0.f;
  creative_message.clear();
  pending_thumbnail.clear();
  world_prompt = WorldPrompt::None;
  screen = Screen::Editor;
  return true;
}

bool AppState::open_world(int index, Camera& camera, const PlayerProfile& profile) {
  if (index < 0 || index >= static_cast<int>(worlds.size())) return false;
  const auto& entry = worlds[index];
  if (!entry.error.empty()) {
    creative_message = entry.error;
    return false;
  }
  CreativeMapData data;
  const auto error = CreativeMapStore::read(entry.path, data);
  if (!error.empty()) {
    creative_message = error;
    refresh_worlds();
    return false;
  }
  creative_return = screen == Screen::Worlds ? Screen::Worlds : Screen::Creative;
  editor.start(profile);
  editor.restore(data);
  current_world = data.number;
  read_only=normal.stats(current_world).locked();
  if (read_only) editor.toggle_photo();
  current_world_path = entry.path;
  camera = data.camera;
  saved_edit_version = editor.edits();
  saved_world_camera = camera;
  autosave_time = 0.f;
  creative_message.clear();
  pending_thumbnail.clear();
  world_prompt = WorldPrompt::None;
  screen = Screen::Editor;
  return true;
}

bool AppState::continue_creative(Camera& camera, const PlayerProfile& profile) {
  for (int i = 0; i < static_cast<int>(worlds.size()); ++i)
    if (worlds[i].error.empty()) return open_world(i, camera, profile);
  creative_message = U"没有可继续的世界";
  return false;
}

bool AppState::save_world(const Camera& camera, bool automatic) {
  if (read_only || normal.stats(current_world).locked()) return false;
  if (current_world <= 0) {
    creative_message = automatic ? U"自动保存失败" : U"保存失败";
    return false;
  }
  auto path = current_world_path;
  std::error_code ec;
  if (path.empty()) {
    if (creative_folder.empty()) {
      creative_message = automatic ? U"自动保存失败" : U"保存失败";
      return false;
    }
    path = creative_world_path(creative_folder, current_world);
    if (fs::exists(path, ec)) {
      const int number = CreativeMapStore::next_number(creative_folder, ec);
      if (ec || number <= 0) {
        creative_message = automatic ? U"自动保存失败" : U"保存失败";
        return false;
      }
      current_world = number;
      path = creative_world_path(creative_folder, current_world);
    }
  }
  const auto data = editor.snapshot(current_world, camera);
  if (!CreativeMapStore::write(path, data)) {
    creative_message = automatic ? U"自动保存失败" : U"保存失败";
    return false;
  }
  current_world_path = path;
  saved_edit_version = editor.edits();
  saved_world_camera = camera;
  thumbnail_data = data;
  pending_thumbnail = creative_thumbnail_path(path);
  ++creative_saves;
  creative_message = automatic ? U"已自动保存" : U"已保存";
  refresh_worlds();
  return true;
}

bool AppState::duplicate_world(int index) {
  if (index < 0 || index >= static_cast<int>(worlds.size())) return false;
  const auto source = worlds[index];
  CreativeMapData data;
  const auto error = CreativeMapStore::read(source.path, data);
  if (!error.empty()) {
    creative_message = error;
    return false;
  }
  std::error_code ec;
  const int number = CreativeMapStore::next_number(creative_folder, ec);
  if (ec || number <= 0) {
    creative_message = U"复制失败";
    return false;
  }
  data.number = number;
  const auto path = creative_world_path(creative_folder, number);
  if (!CreativeMapStore::write(path, data)) {
    creative_message = U"复制失败";
    return false;
  }
  const auto source_thumb = creative_thumbnail_path(source.path);
  const auto target_thumb = creative_thumbnail_path(path);
  if (fs::exists(source_thumb, ec) && !ec)
    fs::copy_file(source_thumb, target_thumb, fs::copy_options::overwrite_existing, ec);
  refresh_worlds();
  for (int i = 0; i < static_cast<int>(worlds.size()); ++i)
    if (worlds[i].path == path) worlds_selection = i + 1;
  creative_message = U"已复制";
  return true;
}

bool AppState::delete_world(int index) {
  if (index < 0 || index >= static_cast<int>(worlds.size())) return false;
  if (normal.stats(worlds[index].number).locked()) return false;
  const auto path = worlds[index].path;
  std::error_code ec;
  if (!fs::remove(path, ec) || ec) {
    creative_message = U"删除失败";
    return false;
  }
  std::error_code ignore;
  fs::remove(creative_thumbnail_path(path), ignore);
  if (current_world_path == path) {
    current_world_path.clear();
    current_world = 0;
  }
  refresh_worlds();
  return true;
}

void AppState::tick_creative(float seconds, const Camera& camera) {
  if (screen != Screen::Editor || read_only || current_world_path.empty() || editor.book.open()) return;
  autosave_time += seconds;
  if (autosave_time < 180.f) return;
  autosave_time = 0.f;
  if (creative_dirty(camera)) save_world(camera, true);
}

void AppState::leave_editor(const PlayerProfile& profile) {
  read_only=false;
  screen = creative_return;
  creative_message.clear();
  editor.start(profile);
  current_world = 0;
  current_world_path.clear();
  saved_edit_version = 0;
  saved_world_camera = {};
  autosave_time = 0.f;
  world_prompt = WorldPrompt::None;
  refresh_worlds();
}

void AppState::apply(Action action, const PlayerProfile& profile, Camera* camera) {
  if (screen == Screen::Quit) return;
  if (screen == Screen::Editor) {
    if (read_only) {
      if (action==Action::Back) leave_editor(profile);
      return;
    }
    if (action == Action::Back) {
      if (editor.panel == BuildPanel::Leave) {
        editor.back();
        return;
      }
      if (editor.panel == BuildPanel::Map && camera) {
        if (!creative_dirty(*camera)) {
          leave_editor(profile);
          return;
        }
        editor.back();
        if (editor.panel != BuildPanel::Leave) {
          editor.panel = BuildPanel::Leave;
          editor.leave_choice = 0;
          ++editor.revision;
        }
        return;
      }
      if (editor.back()) leave_editor(profile);
      return;
    }
    if (action == Action::Confirm) {
      if (editor.panel == BuildPanel::Leave) {
        if (editor.leave_choice == 0) {
          if (camera && save_world(*camera, false)) leave_editor(profile);
          else creative_message = U"保存失败";
        } else if (editor.leave_choice == 1) {
          leave_editor(profile);
        } else {
          editor.panel = BuildPanel::Map;
          ++editor.revision;
        }
        return;
      }
      editor.confirm();
      if (editor.save_requested) {
        editor.save_requested = false;
        if (camera) save_world(*camera, false);
        else creative_message = U"保存失败";
      }
      return;
    }
    return;
  }
  if (screen == Screen::Creative) {
    if (action == Action::Back) {
      screen = Screen::Menu;
      creative_message.clear();
    } else if (action == Action::Left) {
      move_creative_selection(-1);
    } else if (action == Action::Right) {
      move_creative_selection(1);
    } else if (action == Action::Confirm) {
      const bool cont = can_continue_creative();
      const int count = creative_entry_count();
      creative_selection = std::clamp(creative_selection, 0, count - 1);
      const int index = creative_selection;
      if (cont && index == 0) {
        if (camera) continue_creative(*camera, profile);
      } else if (index == (cont ? 1 : 0)) {
        if (camera) new_world(*camera, profile);
      } else {
        refresh_worlds();
        worlds_selection = 0;
        creative_message.clear();
        screen = Screen::Worlds;
      }
    }
    return;
  }
  if (screen == Screen::Worlds) {
    if (world_prompt != WorldPrompt::None) {
      if (action == Action::Back) {
        world_prompt = WorldPrompt::None;
      } else if (action == Action::Left) {
        move_world_prompt(-1);
      } else if (action == Action::Right) {
        move_world_prompt(1);
      } else if (action == Action::Confirm) {
        if (world_prompt == WorldPrompt::Manage) {
          if (world_manage_choice == 0) {
            world_prompt = WorldPrompt::None;
            duplicate_world(worlds_selection - 1);
          } else if (world_manage_choice == 1) {
            world_prompt = normal.stats(worlds[worlds_selection-1].number).locked()
                ? WorldPrompt::Unlock : WorldPrompt::Delete;
            world_delete_choice = 1;
          } else {
            world_prompt = WorldPrompt::None;
          }
        } else {
          const bool unlock=world_prompt==WorldPrompt::Unlock;
          const bool remove = world_delete_choice == 0;
          world_prompt = WorldPrompt::None;
          if (remove && unlock) {
            creative_message=normal.unlock(worlds[worlds_selection-1].number)?U"已解除锁定":U"清除失败，请检查存档";
          } else if (remove) delete_world(worlds_selection - 1);
        }
      }
      return;
    }
    if (action == Action::Back) {
      screen = Screen::Creative;
      creative_selection = can_continue_creative() ? 2 : 1;
      world_prompt = WorldPrompt::None;
    } else if (action == Action::Left) {
      move_world_selection(-1);
    } else if (action == Action::Right) {
      move_world_selection(1);
    } else if (action == Action::Confirm) {
      if (worlds_selection <= 0) {
        if (camera) new_world(*camera, profile);
      } else {
        if (camera) open_world(worlds_selection - 1, *camera, profile);
      }
    }
    return;
  }
  if (screen == Screen::Settings) {
    if (action == Action::Left) settings_selection = (settings_selection + 3) % 4;
    if (action == Action::Right) settings_selection = (settings_selection + 1) % 4;
    if (action == Action::Back) screen = Screen::Menu;
    if (action == Action::Confirm && settings_selection == 3) developer_mode = !developer_mode;
    else if (action == Action::Confirm)
      screen = settings_selection == 0 ? Screen::Music : settings_selection == 1 ? Screen::Materials : Screen::Controls;
    return;
  }
  if (screen == Screen::Music || screen == Screen::Controls || screen == Screen::Materials) {
    if (action == Action::Back) screen = Screen::Settings;
    return;
  }
  if (screen != Screen::Menu) {
    if (action == Action::Back) screen = Screen::Menu;
    return;
  }
  if (action == Action::Left) selection = (selection + 4) % 5;
  if (action == Action::Right) selection = (selection + 1) % 5;
  if (action == Action::Back) screen = Screen::Quit;
  if (action == Action::Confirm) {
    creative_selection = 0;
    if (selection == 1) {
      refresh_worlds();
      creative_message.clear();
    }
    screen = selection == 0 ? Screen::Normal
           : selection == 1 ? Screen::Creative : selection == 2 ? Screen::Settings
           : selection == 3 ? Screen::Collection : Screen::Quit;
  }
}
