#pragma once
#include "game/session.hpp"
#include <filesystem>
#include <deque>
#include <optional>

enum class BuildPanel { Map, Library, Assign, Tools, Move, ReplaceLibrary, Replace, Leave };

enum class BuildTool { Copy, Replace, Delete, Undo, Redo, Grid };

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
  void open_tools();
  bool browsing() const { return panel==BuildPanel::Library || panel==BuildPanel::ReplaceLibrary; }
  bool staging() const { return panel==BuildPanel::Move || panel==BuildPanel::Replace; }
  bool can_move_cursor() const { return panel==BuildPanel::Map || panel==BuildPanel::Move; }
  const Tile& preview() const { return staging()?pending:brush; }
  std::vector<PlacedTile> preview_board() const;
  BuildTool tool = BuildTool::Copy;
  BuildTool first_tool() const { return placed_at_cursor()?BuildTool::Copy:BuildTool::Undo; }
  bool enabled(BuildTool action) const;
  void undo();
  void redo();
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
  struct Edit {
    std::size_t index;
    std::optional<PlacedTile> before, after;
  };
  std::deque<Edit> history;
  std::size_t applied = 0;
  std::size_t source_index = 0;
  Tile pending;
  std::size_t cursor_index() const;
  void apply_edit(const Edit& edit, bool forward);
  void record(std::size_t index, std::optional<PlacedTile> after);
  void use_tool();
  std::bitset<landmarks.size()> unlocked;
  void filter();
  void select(int id);
};
