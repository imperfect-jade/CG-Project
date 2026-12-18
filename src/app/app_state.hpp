#pragma once
#include "creative.hpp"
#include "normal_flow.hpp"

#include <filesystem>
#include <string>
#include <vector>

enum class Screen { Menu, Normal, Creative, Worlds, Editor, Settings, Music, Controls, Materials, Collection, Quit };
enum class Action { Left, Right, Confirm, Back };
enum class WorldPrompt { None, Manage, Delete, Unlock };

struct AppState {
  Screen screen = Screen::Menu;
  int selection = 0;
  bool developer_mode = false;
  int settings_selection = 0; // Music, materials, controls, developer mode
  int collection_selection = 0;
  int creative_selection = 0; // Continue (when available), New world, My worlds
  NormalFlow normal;
  bool read_only=false;
  Creative editor;
  std::filesystem::path creative_folder;
  std::vector<CreativeMapEntry> worlds;
  int worlds_selection = 0; // 0 = New world, then world cards
  int current_world = 0;
  std::filesystem::path current_world_path;
  std::uint64_t saved_edit_version = 0;
  Camera saved_world_camera;
  float autosave_time = 0;
  unsigned creative_saves = 0;
  std::u32string creative_message;
  WorldPrompt world_prompt = WorldPrompt::None;
  int world_manage_choice = 0;
  int world_delete_choice = 0;
  std::filesystem::path pending_thumbnail;
  CreativeMapData thumbnail_data;
  Screen creative_return = Screen::Creative;

  void open_creative_saves(const std::filesystem::path& folder);
  void refresh_worlds();
  bool can_continue_creative() const;
  int creative_entry_count() const;
  bool creative_dirty(const Camera& camera) const;
  void move_creative_selection(int steps);
  void move_world_selection(int steps);
  void move_world_prompt(int steps);
  void request_world_manage();
  bool new_world(Camera& camera, const PlayerProfile& profile);
  bool open_world(int index, Camera& camera, const PlayerProfile& profile);
  bool continue_creative(Camera& camera, const PlayerProfile& profile);
  bool save_world(const Camera& camera, bool automatic = false);
  bool duplicate_world(int index);
  bool delete_world(int index);
  void tick_creative(float seconds, const Camera& camera);
  void leave_editor(const PlayerProfile& profile);

  void move_creative_cursor(int direction);
  int music_row = 0; // Playback, loop mode, then tracks.
  void move_collection(int horizontal, int vertical);
  void apply(Action action, const PlayerProfile& profile = {}, Camera* camera = nullptr);
};
