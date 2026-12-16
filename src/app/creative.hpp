#pragma once
#include "game/session.hpp"
#include <filesystem>

enum class BuildPanel { Map, Library, Assign, Leave };

struct Creative {
  static constexpr int columns = 4, page_size = 8;
  static constexpr int type_count = base_template_count + landmarks.size();
  static constexpr std::array<int,7> defaults{0,1,2,18,19,20,3};
  std::array<int,7> slots = defaults;
  BuildPanel panel = BuildPanel::Map;
  HexCoord cursor{};
  bool show_grid = true;
  Tile brush{tile_templates[0].edges,0};
  std::vector<PlacedTile> board;
  std::vector<int> choices;
  int category = 0, focus = 0, slot = 0, assign_slot = 0;
  unsigned revision = 0;
  bool save_error = false;

  void start(const PlayerProfile& profile);
  void open_library();
  void change_category(int step);
  void navigate(int dx, int dy);
  void select_slot(int index);
  void rotate(int step);
  const Tile* placed_at_cursor() const;
  bool place();
  void confirm();
  bool back();
  void load_slots(const std::filesystem::path& path, const PlayerProfile& profile);
  void save_slots(const std::filesystem::path& path);

 private:
  std::bitset<landmarks.size()> unlocked;
  void filter();
  void select(int id);
};
