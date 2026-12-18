#pragma once
#include "guide.hpp"
#include "game/session.hpp"
#include "game/deck_snapshot.hpp"
#include "io/creative_map.hpp"
#include <cstdint>
#include <filesystem>
#include <deque>
#include <string>
#include <optional>
#include <vector>

enum class BuildPanel { Map, Library, Assign, Tools, Move, ReplaceLibrary, Replace, Leave };

enum class BuildTool { Copy, Replace, Delete, Undo, Redo, Grid, RiverSnap, Photo, Save, Guide, ExportObj, Screenshot };

struct Creative {
  Guidebook book;
  static constexpr int columns = 4, page_size = 8;
  static constexpr int type_count = base_template_count + landmarks.size();
  static constexpr std::array<int,7> defaults{0,1,2,18,19,20,3};
  std::array<int,7> slots = defaults;
  bool export_requested = false;
  bool screenshot_requested = false;
  BuildPanel panel = BuildPanel::Map;
  HexCoord cursor{};
  bool show_grid = true;
  bool photo_mode = false;
  bool river_snap = false;
  Tile brush{tile_templates[0].edges,0};
  std::vector<PlacedTile> board;
  std::vector<int> choices;
  int category = 0, focus = 0, slot = 0, assign_slot = 0;
  unsigned revision = 0;
  bool save_error = false;
  bool save_requested = false;
  int leave_choice = 0;

  void start(const PlayerProfile& profile);
  CreativeMapData snapshot(int number, const Camera& camera) const;
  void restore(const CreativeMapData& data);
  std::uint64_t edits() const { return edit_version; }
  void open_library();
  void open_tools();
  void toggle_photo() { photo_mode=!photo_mode; ++revision; }
  bool grid_visible() const { return show_grid && !photo_mode; }
  bool slots_visible() const { return !photo_mode; }
  bool browsing() const { return panel==BuildPanel::Library || panel==BuildPanel::ReplaceLibrary; }
  bool staging() const { return panel==BuildPanel::Move || panel==BuildPanel::Replace; }
  bool can_move_cursor() const { return panel==BuildPanel::Map || panel==BuildPanel::Move; }
  const Tile& preview() const;
  std::vector<PlacedTile> preview_board() const;
  DeckSnapshot deck_snapshot() const { return build_deck_snapshot(board); }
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
  std::uint64_t edit_version = 0;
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
  void commit(Edit edit);
  void update_tile(std::size_t index, const PlacedTile& after);
  std::vector<PlacedTile> adjacency_board() const;
  void sync_candidate() const;
  mutable Tile snapped_preview;
  mutable HexCoord snap_cursor{};
  mutable unsigned snap_revision = 0;
  mutable int snap_template = -1;
  mutable int snap_rotation = 0;
  mutable bool snap_valid = false;
  mutable bool snap_for_pending = false;
  void use_tool();
  std::bitset<landmarks.size()> unlocked;
  void filter();
  void select(int id);
};
