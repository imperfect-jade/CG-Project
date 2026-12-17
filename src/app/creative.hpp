#pragma once
#include "game/session.hpp"
#include "game/deck_snapshot.hpp"
#include "io/creative_map.hpp"
#include "scene/lighting.hpp"
#include "scene/scene_object.hpp"
#include <cstdint>
#include <filesystem>
#include <deque>
#include <string>
#include <string_view>
#include <optional>
#include <vector>

enum class BuildPanel { Map, Library, Assign, Tools, Move, ReplaceLibrary, Replace, ReplaceChoice, ConfirmDelete, Leave,
                       ObjectLibrary, ObjectAssign, ObjectTools, Lighting };

enum class BuildTool { Copy, Replace, Delete, Undo, Redo, Grid, RiverSnap, Fit, Photo, Save,
                       ObjectLibrary, ObjectTools, Lighting, ClearScenery, ObjectMode, ExportObj, Screenshot };

enum class EditMode { Tile, Object };

enum class ObjectAction {
  Select, MoveXMinus, MoveXPlus, MoveZMinus, MoveZPlus,
  RotateLeft, RotateRight, ScaleDown, ScaleUp, Color, Texture,
  SpecularDown, SpecularUp, Bind, Delete, Back
};

enum class LightAction {
  AzimuthMinus, AzimuthPlus, ElevationUp, ElevationDown,
  ColorPrev, ColorNext, IntensityDown, IntensityUp, Reset, Back
};

struct ObjectCatalogEntry {
  std::string resource;
  ObjectKind kind = ObjectKind::Model;
  PrimitiveKind primitive = PrimitiveKind::Cube;
};

std::u32string object_display_name(std::string_view resource);

struct Creative {
  static constexpr int columns = 4, page_size = 8;
  static constexpr int type_count = base_template_count + landmarks.size();
  static constexpr std::array<int,7> defaults{0,1,2,18,19,20,3};
  std::array<int,7> slots = defaults;
  std::array<std::string,7> object_slots{
      "primitive.cube", "primitive.sphere", "primitive.cylinder", "primitive.cone",
      "primitive.hex_prism", "primitive.frustum", "tree.broadleaf"};
  std::string object_brush = "primitive.cube";
  EditMode edit_mode = EditMode::Tile;
  int object_slot = 0, object_category = 0, object_focus = 0, object_assign_slot = 0;
  int object_tool_focus = 0, light_focus = 0;
  std::vector<ObjectCatalogEntry> object_catalog;
  std::vector<int> object_choices;
  bool export_requested = false;
  bool screenshot_requested = false;
  BuildPanel panel = BuildPanel::Map;
  HexCoord cursor{};
  bool show_grid = true;
  bool photo_mode = false;
  bool river_snap = false;
  bool fit_requested = false;
  Lighting lighting;
  Tile brush{tile_templates[0].edges,0};
  std::vector<PlacedTile> board;
  std::vector<SceneObject> objects;
  int selected_object = 0;
  std::vector<int> choices;
  int category = 0, focus = 0, slot = 0, assign_slot = 0;
  int replace_choice = 0;
  unsigned revision = 0;
  bool save_error = false;
  bool save_requested = false;
  int leave_choice = 0;

  void start(const PlayerProfile& profile);
  CreativeMapData snapshot(int number, const Camera& camera) const;
  void restore(const CreativeMapData& data);
  std::uint64_t edits() const { return edit_version; }
  void set_decoration_layout(const DecorationLayout* layout);
  void toggle_mode();
  bool object_browsing() const { return panel==BuildPanel::ObjectLibrary || panel==BuildPanel::ObjectAssign; }
  bool object_resource_valid(std::string_view resource) const;
  void open_object_library();
  void open_object_tools();
  void open_lighting();
  void change_object_category(int step);
  void select_object_slot(int index);
  void select_object_resource(const std::string& resource);
  bool place_object_brush();
  bool run_object_action(ObjectAction action);
  bool run_light_action(LightAction action);
  void open_library();
  void open_tools();
  void toggle_photo() { photo_mode=!photo_mode; ++revision; }
  bool grid_visible() const { return show_grid && !photo_mode; }
  bool slots_visible() const { return !photo_mode; }
  bool browsing() const { return panel==BuildPanel::Library || panel==BuildPanel::ReplaceLibrary; }
  bool staging() const { return panel==BuildPanel::Move || panel==BuildPanel::Replace || panel==BuildPanel::ReplaceChoice; }
  bool can_move_cursor() const { return panel==BuildPanel::Map || panel==BuildPanel::Move; }
  const Tile& preview() const;
  std::vector<PlacedTile> preview_board() const;
  bool hidden_by_preview(const SceneObject& object) const;
  std::vector<SceneObject> preview_extras(const std::vector<PlacedTile>& pieces) const;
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

  const SceneObject* selected() const;
  bool cycle_object(int step);
  int add_scene_object(SceneObject object);
  int add_primitive(PrimitiveKind kind);
  bool set_selected_color(int preset);
  bool cycle_selected_color(int step);
  bool set_selected_texture(std::string texture);
  bool cycle_selected_texture(int step);
  bool adjust_selected_specular(float delta);
  void set_light_direction(float x, float y, float z);
  void set_light_color(std::array<float, 3> color);
  void adjust_light_intensity(float delta);
  void adjust_light_direction(float azimuth_delta, float elevation_delta);
  void reset_lighting();
  void cycle_light_color(int step);
  bool move_selected_object(float dx, float dz);
  bool rotate_selected_object(int steps);
  bool scale_selected_object(float factor);
  bool toggle_selected_binding();
  bool delete_selected_object();
  bool clear_scenery(HexCoord coord);
  bool scenery_modified(HexCoord coord) const;
  std::size_t tile_index(HexCoord coord) const;
  const PlacedTile* tile_at(HexCoord coord) const;
  std::vector<SceneObject> defaults_for(const Tile& tile, HexCoord coord) const;

 private:
  std::uint64_t edit_version = 0;
  struct TileChange {
    std::size_t index;
    std::optional<PlacedTile> before, after;
  };
  struct ObjectChange {
    std::size_t index;
    std::optional<SceneObject> before, after;
  };
  struct Edit {
    std::vector<TileChange> tiles;
    std::vector<ObjectChange> objects;
    bool empty() const { return tiles.empty() && objects.empty(); }
  };
  std::deque<Edit> history;
  std::size_t applied = 0;
  std::size_t source_index = 0;
  Tile pending;
  const DecorationLayout* decorations = nullptr;
  int next_object_id = 1;
  std::size_t cursor_index() const;
  std::size_t object_index(int id) const;
  void apply_tile_change(const TileChange& change, bool forward);
  void apply_object_change(const ObjectChange& change, bool forward);
  void apply_edit(const Edit& edit, bool forward);
  void commit(Edit edit);
  void update_tile(std::size_t index, const PlacedTile& after);
  void delete_tile(std::size_t index);
  bool delete_needs_confirmation(std::size_t index) const;
  bool keep_scenery(const PlacedTile& before, const Tile& after) const;
  void replace_tile(std::size_t index, const PlacedTile& after, bool preserve);
  void add_default_objects(Edit& edit, const Tile& tile, HexCoord coord, std::size_t first_index);
  std::vector<PlacedTile> adjacency_board() const;
  void sync_candidate() const;
  mutable Tile snapped_preview;
  mutable HexCoord snap_cursor{};
  mutable unsigned snap_revision = 0;
  mutable int snap_template = -1;
  mutable int snap_rotation = 0;
  mutable bool snap_valid = false;
  mutable bool snap_for_pending = false;
  std::vector<std::size_t> bound_object_indices(HexCoord coord) const;
  void use_tool();
  void sanitize_selection();
  std::bitset<landmarks.size()> unlocked;
  void rebuild_object_catalog();
  void filter_objects();
  void filter();
  void select(int id);
  std::string default_object_slot(int index) const;
};
