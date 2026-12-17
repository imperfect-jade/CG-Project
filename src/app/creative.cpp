#include "creative.hpp"
#include "game/river.hpp"
#include "scene/primitive.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

namespace {
constexpr float kPi = 3.14159265358979323846f;
bool available(int id, const std::bitset<landmarks.size()>& unlocked) {
  return id>=0 && id<Creative::type_count &&
         (id<base_template_count || unlocked[id-base_template_count]);
}
bool same_tile(const PlacedTile& a, const PlacedTile& b) {
  return a.coord==b.coord && a.tile.template_index==b.tile.template_index &&
         a.tile.rotation==b.tile.rotation && a.tile.edges==b.tile.edges;
}
bool close(float a, float b) { return std::fabs(a-b) < .0001f; }
const char* primitive_slot_default(int index) {
  return primitive_resource(static_cast<PrimitiveKind>(std::clamp(index, 0, primitive_count - 1)));
}
}

std::u32string object_display_name(std::string_view resource) {
  struct Name { std::string_view id; std::u32string_view label; };
  static constexpr Name names[] = {
      {"primitive.cube", U"立方体"}, {"primitive.sphere", U"球体"},
      {"primitive.cylinder", U"圆柱"}, {"primitive.cone", U"圆锥"},
      {"primitive.hex_prism", U"六棱柱"}, {"primitive.frustum", U"棱台"},
      {"tree.broadleaf", U"阔叶树"}, {"tree.broadleaf_alt", U"金叶树"},
      {"tree.conifer", U"针叶树"}, {"building.cottage", U"小屋"},
      {"building.farmhouse", U"农舍"}, {"shore.stones", U"岸石"},
      {"shore.reeds", U"芦苇"}, {"shore.lilies", U"睡莲"},
      {"shore.sedge", U"莎草"}, {"shore.pebbles", U"卵石"},
      {"ground.flowers", U"花丛"}, {"ground.wildflowers", U"野花"},
      {"animal.duckling", U"小鸭"}, {"animal.fawn", U"小鹿"},
  };
  for (const auto& name : names)
    if (name.id == resource) return std::u32string(name.label);
  std::u32string fallback;
  for (char c : resource) fallback.push_back(static_cast<unsigned char>(c));
  return fallback;
}

void Creative::start(const PlayerProfile& profile) {
  const auto saved=slots;
  const auto saved_objects=object_slots;
  const auto* layout=decorations;
  *this=Creative{};
  decorations=layout;
  unlocked=profile.unlocked;
  rebuild_object_catalog();
  for (int i=0;i<int(slots.size());++i)
    if (available(saved[i],unlocked)) slots[i]=saved[i];
  for (int i=0;i<int(object_slots.size());++i)
    if (object_resource_valid(saved_objects[i])) object_slots[i]=saved_objects[i];
    else object_slots[i]=default_object_slot(i);
  select_slot(0);
  select_object_slot(0);
}

CreativeMapData Creative::snapshot(int number, const Camera& camera) const {
  CreativeMapData data;
  data.number = number;
  data.board = board;
  data.objects = objects;
  data.lighting = lighting;
  data.camera = camera;
  return data;
}

void Creative::restore(const CreativeMapData& data) {
  board = data.board;
  objects = data.objects;
  lighting = data.lighting;
  history.clear();
  applied = 0;
  panel = BuildPanel::Map;
  edit_mode = EditMode::Tile;
  cursor = {};
  selected_object = 0;
  object_tool_focus = 0;
  light_focus = 0;
  photo_mode = false;
  fit_requested = false;
  save_requested = false;
  export_requested = false;
  screenshot_requested = false;
  leave_choice = 0;
  source_index = 0;
  replace_choice = 0;
  snap_valid = false;
  next_object_id = 1;
  for (const auto& object : objects)
    if (object.id >= next_object_id) next_object_id = object.id + 1;
  edit_version = 0;
  for (int i=0;i<int(object_slots.size());++i)
    if (!object_resource_valid(object_slots[i])) object_slots[i]=default_object_slot(i);
  select_object_slot(std::clamp(object_slot, 0, 6));
  ++revision;
  sanitize_selection();
}

void Creative::set_decoration_layout(const DecorationLayout* layout) {
  decorations = layout;
  rebuild_object_catalog();
  for (int i=0;i<int(object_slots.size());++i)
    if (!object_resource_valid(object_slots[i])) object_slots[i]=default_object_slot(i);
  select_object_slot(std::clamp(object_slot, 0, 6));
  if (panel==BuildPanel::ObjectLibrary || panel==BuildPanel::ObjectAssign) filter_objects();
}

void Creative::rebuild_object_catalog() {
  object_catalog.clear();
  for (int i=0;i<primitive_count;++i) {
    const auto kind=static_cast<PrimitiveKind>(i);
    object_catalog.push_back({primitive_resource(kind),ObjectKind::Primitive,kind});
  }
  if (!decorations) return;
  std::set<std::string> models;
  for (const auto& entry : *decorations)
    for (const auto& instance : entry.second) {
      if (instance.model.empty() || instance.model.rfind("landmark.",0)==0) continue;
      models.insert(instance.model);
    }
  for (const auto& model : models)
    object_catalog.push_back({model,ObjectKind::Model,PrimitiveKind::Cube});
}

std::string Creative::default_object_slot(int index) const {
  if (index>=0 && index<primitive_count) return primitive_slot_default(index);
  for (const auto& entry : object_catalog)
    if (entry.resource=="tree.broadleaf") return entry.resource;
  for (const auto& entry : object_catalog)
    if (entry.kind!=ObjectKind::Primitive) return entry.resource;
  return primitive_slot_default(index % primitive_count);
}

bool Creative::object_resource_valid(std::string_view resource) const {
  if (resource.empty() || resource.size()>128 || resource.rfind("landmark.",0)==0) return false;
  for (unsigned char c : resource)
    if (c<=32 || c>=127) return false;
  PrimitiveKind kind=PrimitiveKind::Cube;
  if (primitive_from_resource(resource,kind)) return true;
  if (!decorations) return true;
  for (const auto& entry : object_catalog)
    if (entry.resource==resource && entry.kind!=ObjectKind::Primitive) return true;
  return false;
}

void Creative::toggle_mode() {
  if (panel!=BuildPanel::Map) return;
  edit_mode = edit_mode==EditMode::Tile ? EditMode::Object : EditMode::Tile;
  ++revision;
}

void Creative::filter_objects() {
  object_choices.clear();
  for (int i=0;i<int(object_catalog.size());++i) {
    const bool primitive = object_catalog[i].kind==ObjectKind::Primitive;
    if ((object_category==0 && primitive) || (object_category==1 && !primitive))
      object_choices.push_back(i);
  }
  object_focus=0;
}

void Creative::change_object_category(int step) {
  object_category=(object_category+step+2)%2;
  filter_objects();
}

void Creative::select_object_resource(const std::string& resource) {
  if (object_slots[object_slot]!=resource) {
    const auto found=std::find(object_slots.begin(),object_slots.end(),resource);
    if (found!=object_slots.end()) object_slot=int(found-object_slots.begin());
  }
  if (resource!=object_brush) {
    object_brush=resource;
    ++revision;
  }
}

void Creative::select_object_slot(int index) {
  object_slot=(index%7+7)%7;
  select_object_resource(object_slots[object_slot]);
}

void Creative::open_object_library() {
  if (panel==BuildPanel::ObjectLibrary && !object_choices.empty()) {
    object_assign_slot=object_slot;
    panel=BuildPanel::ObjectAssign;
    return;
  }
  if (panel!=BuildPanel::Map) return;
  PrimitiveKind kind=PrimitiveKind::Cube;
  object_category=primitive_from_resource(object_brush,kind) ? 0 : 1;
  filter_objects();
  object_focus=0;
  for (int i=0;i<int(object_choices.size());++i)
    if (object_catalog[object_choices[i]].resource==object_brush) object_focus=i;
  panel=BuildPanel::ObjectLibrary;
  ++revision;
}

void Creative::open_object_tools() {
  if (panel!=BuildPanel::Map) return;
  edit_mode=EditMode::Object;
  panel=BuildPanel::ObjectTools;
  object_tool_focus=0;
  if (!selected()) cycle_object(1);
  ++revision;
}

void Creative::open_lighting() {
  if (panel!=BuildPanel::Map) return;
  panel=BuildPanel::Lighting;
  light_focus=0;
  ++revision;
}

void Creative::filter() {
  choices.clear();
  for (int id=0; id<type_count; ++id) {
    if (!available(id,unlocked)) continue;
    const auto& edges=tile_definition(id).edges;
    if (category==0 || (category==5 && id>=base_template_count) ||
        (category>=1 && category<=4 &&
         std::find(edges.begin(),edges.end()," GFWV"[category])!=edges.end()))
      choices.push_back(id);
  }
  focus=0;
}

void Creative::open_library() {
  if (panel==BuildPanel::Library && !choices.empty()) {
    assign_slot=slot;
    panel=BuildPanel::Assign;
    return;
  }
  if (panel!=BuildPanel::Map) return;
  category=0;
  filter();
  focus=int(std::find(choices.begin(),choices.end(),brush.template_index)-choices.begin());
  panel=BuildPanel::Library;
}

void Creative::change_category(int step) {
  category=(category+step+6)%6;
  filter();
}

void Creative::navigate(int dx,int dy) {
  auto navigate_columns=[&](int index,int count) {
    const int rows=(count+1)/2;
    const int start=index<rows ? 0 : rows;
    const int length=start ? count-rows : rows;
    if (dx) return start ? index-rows : std::min(index+rows,count-1);
    return start+(index-start-dy%length+length)%length;
  };
  if (panel==BuildPanel::Tools) {
    const int first=static_cast<int>(first_tool());
    const int count=static_cast<int>(BuildTool::Screenshot)+1-first;
    tool=static_cast<BuildTool>(first+navigate_columns(static_cast<int>(tool)-first,count));
  } else if (panel==BuildPanel::ReplaceChoice) {
    replace_choice=(replace_choice+dx-dy+3)%3;
    ++revision;
  } else if (panel==BuildPanel::Assign) {
    assign_slot=(assign_slot+dx-dy+7)%7;
  } else if (panel==BuildPanel::ObjectAssign) {
    object_assign_slot=(object_assign_slot+dx-dy+7)%7;
  } else if (panel==BuildPanel::ObjectTools || panel==BuildPanel::Lighting) {
    const int count=panel==BuildPanel::ObjectTools
        ? static_cast<int>(ObjectAction::Back)+1
        : static_cast<int>(LightAction::Back)+1;
    int& focus=panel==BuildPanel::ObjectTools ? object_tool_focus : light_focus;
    focus=navigate_columns(focus,count);
  } else if (panel==BuildPanel::ObjectLibrary && !object_choices.empty()) {
    const int n=int(object_choices.size());
    if (dx) object_focus=(object_focus+dx+n)%n;
    else {
      const int rows=(n+columns-1)/columns;
      const int row=(object_focus/columns-dy+rows*2)%rows;
      object_focus=std::min(row*columns+object_focus%columns,n-1);
    }
  } else if (panel==BuildPanel::Leave) {
    leave_choice=(leave_choice+dx-dy+3)%3;
    ++revision;
  } else if (browsing() && !choices.empty()) {
    const int n=int(choices.size());
    if (dx) focus=(focus+dx+n)%n;
    else {
      const int rows=(n+columns-1)/columns;
      const int row=(focus/columns-dy+rows)%rows;
      focus=std::min(row*columns+focus%columns,n-1);
    }
  }
}

void Creative::select(int id) {
  if (slots[slot]!=id) {
    const auto found=std::find(slots.begin(),slots.end(),id);
    if (found!=slots.end()) slot=int(found-slots.begin());
  }
  if (id!=brush.template_index) {
    brush=Tile{tile_definition(id).edges,id};
    snap_valid=false;
  }
}

void Creative::select_slot(int index) {
  slot=index;
  select(slots[slot]);
}

std::size_t Creative::cursor_index() const {
  for (std::size_t i=0;i<board.size();++i)
    if (board[i].coord==cursor) return i;
  return board.size();
}

std::size_t Creative::tile_index(HexCoord coord) const {
  for (std::size_t i=0;i<board.size();++i)
    if (board[i].coord==coord) return i;
  return board.size();
}

const PlacedTile* Creative::tile_at(HexCoord coord) const {
  const auto index=tile_index(coord);
  return index<board.size() ? &board[index] : nullptr;
}

std::vector<PlacedTile> Creative::adjacency_board() const {
  auto pieces=board;
  if (staging() && source_index<pieces.size()) pieces.erase(pieces.begin()+source_index);
  return pieces;
}

void Creative::sync_candidate() const {
  if (!river_snap) return;
  const bool pending_candidate=staging();
  const Tile& candidate=pending_candidate?pending:brush;
  if (!candidate.is_river()) return;
  if (snap_valid && snap_for_pending==pending_candidate && snap_cursor==cursor &&
      snap_revision==revision && snap_template==candidate.template_index &&
      snap_rotation==candidate.rotation)
    return;
  snapped_preview=candidate;
  orient_river(snapped_preview,adjacency_board(),cursor,0);
  snap_cursor=cursor;
  snap_revision=revision;
  snap_template=candidate.template_index;
  snap_rotation=candidate.rotation;
  snap_for_pending=pending_candidate;
  snap_valid=true;
}

const Tile& Creative::preview() const {
  sync_candidate();
  if (river_snap && (staging()?pending:brush).is_river()) return snapped_preview;
  return staging()?pending:brush;
}

const Tile* Creative::placed_at_cursor() const {
  const auto index=cursor_index();
  if (index==board.size() || (staging() && index==source_index)) return nullptr;
  return &board[index].tile;
}

std::vector<PlacedTile> Creative::preview_board() const {
  if (photo_mode || (edit_mode==EditMode::Object && !staging())) return board;
  auto pieces=board;
  if (staging()) pieces.erase(pieces.begin()+source_index);
  if (!placed_at_cursor()) pieces.push_back({cursor,preview()});
  return pieces;
}

bool Creative::hidden_by_preview(const SceneObject& object) const {
  return staging() && object.tile && *object.tile==board[source_index].coord;
}

// Only temporary and inseparable parts go here. Keep the editable list and undo history intact.
std::vector<SceneObject> Creative::preview_extras(const std::vector<PlacedTile>& pieces) const {
  std::vector<SceneObject> result;
  if (!photo_mode && (edit_mode==EditMode::Tile || staging()) && !placed_at_cursor()) {
    if ((panel==BuildPanel::Move && keep_scenery(board[source_index],preview())) ||
        (panel==BuildPanel::ReplaceChoice && replace_choice==0)) {
      for (const auto& object : objects) if (hidden_by_preview(object)) {
        result.push_back(object);
        result.back().tile=cursor;
      }
    } else result=defaults_for(preview(),cursor);
  }
  if (decorations) for (const auto& piece : pieces) {
    if (piece.tile.template_index<base_template_count) continue;
    auto parts=default_scene_objects(piece.tile,piece.coord,*decorations,true);
    result.insert(result.end(),parts.begin(),parts.end());
  }
  return result;
}

std::size_t Creative::object_index(int id) const {
  for (std::size_t i=0;i<objects.size();++i)
    if (objects[i].id==id) return i;
  return objects.size();
}

const SceneObject* Creative::selected() const {
  if (!selected_object) return nullptr;
  const auto index=object_index(selected_object);
  return index<objects.size() ? &objects[index] : nullptr;
}

void Creative::sanitize_selection() {
  if (selected_object && object_index(selected_object)==objects.size()) selected_object=0;
}

void Creative::apply_tile_change(const TileChange& change, bool forward) {
  const auto& from=forward?change.before:change.after;
  const auto& to=forward?change.after:change.before;
  if (!to) board.erase(board.begin()+change.index);
  else if (!from) board.insert(board.begin()+change.index,*to);
  else board[change.index]=*to;
}

void Creative::apply_object_change(const ObjectChange& change, bool forward) {
  const auto& from=forward?change.before:change.after;
  const auto& to=forward?change.after:change.before;
  if (!to) objects.erase(objects.begin()+change.index);
  else if (!from) objects.insert(objects.begin()+change.index,*to);
  else objects[change.index]=*to;
}

void Creative::apply_edit(const Edit& edit, bool forward) {
  if (forward) {
    for (const auto& change : edit.tiles) apply_tile_change(change,true);
    for (const auto& change : edit.objects) apply_object_change(change,true);
  } else {
    for (auto it=edit.objects.rbegin(); it!=edit.objects.rend(); ++it)
      apply_object_change(*it,false);
    for (auto it=edit.tiles.rbegin(); it!=edit.tiles.rend(); ++it)
      apply_tile_change(*it,false);
  }
  if (!edit.tiles.empty()) {
    const auto& first = forward ? edit.tiles.back() : edit.tiles.front();
    const auto& target = forward ? first.after : first.before;
    const auto& fallback = forward ? first.before : first.after;
    if (target) cursor=target->coord;
    else if (fallback) cursor=fallback->coord;
  }
  ++revision;
  ++edit_version;
}

void Creative::commit(Edit edit) {
  if (edit.empty()) return;
  history.resize(applied);
  if (history.size()==20) history.pop_front();
  history.push_back(std::move(edit));
  applied=history.size();
  apply_edit(history.back(),true);
  sanitize_selection();
}

void Creative::undo() {
  if ((panel==BuildPanel::Map || panel==BuildPanel::ObjectTools) && applied) {
    apply_edit(history[--applied],false);
    sanitize_selection();
  }
}

void Creative::redo() {
  if ((panel==BuildPanel::Map || panel==BuildPanel::ObjectTools) && applied<history.size()) {
    apply_edit(history[applied++],true);
    sanitize_selection();
  }
}

void Creative::update_tile(std::size_t index, const PlacedTile& after) {
  if (index>=board.size() || same_tile(board[index],after)) return;
  replace_tile(index,after,keep_scenery(board[index],after.tile));
}

bool Creative::keep_scenery(const PlacedTile& before, const Tile& after) const {
  // A snapped bend can require a different bank layout. Never overwrite edited scenery.
  return before.tile.edges==after.edges || scenery_modified(before.coord);
}

std::vector<SceneObject> Creative::defaults_for(const Tile& tile, HexCoord coord) const {
  if (!decorations) return {};
  return default_scene_objects(tile,coord,*decorations);
}

void Creative::add_default_objects(Edit& edit, const Tile& tile, HexCoord coord,
                                   std::size_t first_index) {
  auto defaults=defaults_for(tile,coord);
  std::size_t inserted=0;
  for (auto& object : defaults) {
    object.id=next_object_id++;
    object.user_added=false;
    object.edited=false;
    edit.objects.push_back({first_index+inserted++,std::nullopt,object});
  }
}

std::vector<std::size_t> Creative::bound_object_indices(HexCoord coord) const {
  std::vector<std::size_t> result;
  for (std::size_t i=0;i<objects.size();++i)
    if (objects[i].tile && *objects[i].tile==coord) result.push_back(i);
  return result;
}

bool Creative::scenery_modified(HexCoord coord) const {
  const auto* placed=tile_at(coord);
  if (!placed) return false;
  const auto expected=defaults_for(placed->tile,coord);
  std::vector<const SceneObject*> current;
  for (const auto& object : objects)
    if (object.tile && *object.tile==coord) current.push_back(&object);
  if (current.size()!=expected.size()) return true;
  for (std::size_t i=0;i<expected.size();++i) {
    const auto& want=expected[i];
    const auto& got=*current[i];
    if (got.kind!=want.kind || got.resource!=want.resource || got.primitive!=want.primitive ||
        !close(got.position[0],want.position[0]) || !close(got.position[1],want.position[1]) ||
        !close(got.position[2],want.position[2]) || !close(got.rotation,want.rotation) ||
        !close(got.scale,want.scale) || got.color!=want.color ||
        !close(got.specular,want.specular) || got.texture!=want.texture ||
        !got.tile || !(*got.tile==coord) || got.user_added || got.edited)
      return true;
  }
  return false;
}

bool Creative::delete_needs_confirmation(std::size_t index) const {
  if (index>=board.size()) return false;
  for (const auto& object : objects)
    if (object.tile && *object.tile==board[index].coord && (object.user_added || object.edited))
      return true;
  return false;
}

void Creative::delete_tile(std::size_t index) {
  if (index>=board.size()) return;
  Edit edit;
  const auto coord=board[index].coord;
  edit.tiles.push_back({index,board[index],std::nullopt});
  const auto bound=bound_object_indices(coord);
  for (auto it=bound.rbegin(); it!=bound.rend(); ++it)
    edit.objects.push_back({*it,objects[*it],std::nullopt});
  commit(std::move(edit));
}

void Creative::replace_tile(std::size_t index, const PlacedTile& after, bool preserve) {
  const auto old=board[index];
  Edit edit;
  edit.tiles.push_back({index,old,after});
  const auto bound=bound_object_indices(old.coord);
  if (preserve) {
    if (!(after.coord==old.coord)) {
      for (std::size_t index : bound) {
        auto moved=objects[index];
        moved.tile=after.coord;
        edit.objects.push_back({index,objects[index],moved});
      }
    }
  } else {
    for (auto it=bound.rbegin(); it!=bound.rend(); ++it)
      edit.objects.push_back({*it,objects[*it],std::nullopt});
    const std::size_t base=objects.size()-bound.size();
    add_default_objects(edit,after.tile,after.coord,base);
  }
  commit(std::move(edit));
}

void Creative::rotate(int step) {
  if (browsing()) change_category(-step);
  else if (panel==BuildPanel::ObjectLibrary || panel==BuildPanel::ObjectAssign)
    change_object_category(-step);
  else if (panel==BuildPanel::Map && edit_mode==EditMode::Object) {
    if (selected()) rotate_selected_object(step);
  } else if (staging()) {
    if (river_snap && pending.is_river()) {
      sync_candidate();
      orient_river(snapped_preview,adjacency_board(),cursor,step);
      pending.rotation=snapped_preview.rotation;
      snap_rotation=pending.rotation;
      snap_cursor=cursor;
      snap_revision=revision;
      snap_template=pending.template_index;
      snap_for_pending=true;
      snap_valid=true;
    } else pending.rotation=(pending.rotation+step+6)%6;
  } else if (panel==BuildPanel::Map) {
    const auto index=cursor_index();
    if (index==board.size()) {
      if (river_snap && brush.is_river()) {
        sync_candidate();
        orient_river(snapped_preview,board,cursor,step);
        brush.rotation=snapped_preview.rotation;
        snap_rotation=brush.rotation;
        snap_cursor=cursor;
        snap_revision=revision;
        snap_template=brush.template_index;
        snap_for_pending=false;
        snap_valid=true;
      } else brush.rotation=(brush.rotation+step+6)%6;
    } else {
      auto piece=board[index];
      if (river_snap && piece.tile.is_river()) {
        auto pieces=board;
        pieces.erase(pieces.begin()+index);
        orient_river(piece.tile,pieces,piece.coord,step);
      } else piece.tile.rotation=(piece.tile.rotation+step+6)%6;
      update_tile(index,piece);
    }
  }
}

bool Creative::place() {
  if (panel!=BuildPanel::Map) return false;
  if (edit_mode==EditMode::Object) return place_object_brush();
  if (placed_at_cursor() || !available(brush.template_index,unlocked)) return false;
  Edit edit;
  const PlacedTile placed{cursor,preview()};
  edit.tiles.push_back({board.size(),std::nullopt,placed});
  add_default_objects(edit,placed.tile,placed.coord,objects.size());
  commit(std::move(edit));
  return true;
}

bool Creative::place_object_brush() {
  if (panel!=BuildPanel::Map || edit_mode!=EditMode::Object) return false;
  if (!object_resource_valid(object_brush)) return false;
  PrimitiveKind kind=PrimitiveKind::Cube;
  if (primitive_from_resource(object_brush,kind)) return add_primitive(kind)>0;
  SceneObject object;
  object.kind=ObjectKind::Model;
  object.resource=object_brush;
  object.color=object_color_presets[0];
  return add_scene_object(object)>0;
}

bool Creative::enabled(BuildTool action) const {
  if (action==BuildTool::Undo) return applied>0;
  if (action==BuildTool::Redo) return applied<history.size();
  if (action==BuildTool::Grid) return true;
  if (action==BuildTool::RiverSnap) return true;
  if (action==BuildTool::Fit || action==BuildTool::Photo || action==BuildTool::Save ||
      action==BuildTool::ObjectLibrary || action==BuildTool::ObjectTools ||
      action==BuildTool::Lighting || action==BuildTool::ObjectMode ||
      action==BuildTool::ExportObj || action==BuildTool::Screenshot) return true;
  if (action==BuildTool::ClearScenery) return tile_at(cursor)!=nullptr;
  return placed_at_cursor()!=nullptr;
}

void Creative::open_tools() {
  if (panel!=BuildPanel::Map) return;
  panel=BuildPanel::Tools;
  tool=first_tool();
  if (!enabled(tool)) tool=enabled(BuildTool::Redo)?BuildTool::Redo:BuildTool::Grid;
}

void Creative::use_tool() {
  if (!enabled(tool)) return;
  panel=BuildPanel::Map;
  switch (tool) {
    case BuildTool::ObjectLibrary: open_object_library(); break;
    case BuildTool::ObjectTools: open_object_tools(); break;
    case BuildTool::Lighting: open_lighting(); break;
    case BuildTool::ClearScenery: clear_scenery(cursor); break;
    case BuildTool::ObjectMode: toggle_mode(); break;
    case BuildTool::ExportObj: export_requested=true; break;
    case BuildTool::Screenshot: screenshot_requested=true; break;
    case BuildTool::Copy:
      select(placed_at_cursor()->template_index);
      brush=*placed_at_cursor();
      snap_valid=false;
      break;
    case BuildTool::Replace:
      source_index=cursor_index();
      open_library();
      panel=BuildPanel::ReplaceLibrary;
      break;
    case BuildTool::Delete: {
      const auto index=cursor_index();
      if (index<board.size()) {
        if (delete_needs_confirmation(index)) {
          source_index=index;
          panel=BuildPanel::ConfirmDelete;
        } else delete_tile(index);
      }
      break;
    }
    case BuildTool::Undo: undo(); break;
    case BuildTool::Redo: redo(); break;
    case BuildTool::Grid: show_grid=!show_grid; break;
    case BuildTool::RiverSnap: river_snap=!river_snap; snap_valid=false; ++revision; break;
    case BuildTool::Fit: fit_requested=true; break;
    case BuildTool::Photo: toggle_photo(); break;
    case BuildTool::Save: save_requested=true; break;
  }
}

void Creative::confirm() {
  if (panel==BuildPanel::Tools) use_tool();
  else if (panel==BuildPanel::ObjectTools) {
    const int count=static_cast<int>(ObjectAction::Back)+1;
    object_tool_focus=std::clamp(object_tool_focus,0,count-1);
    run_object_action(static_cast<ObjectAction>(object_tool_focus));
  } else if (panel==BuildPanel::Lighting) {
    const int count=static_cast<int>(LightAction::Back)+1;
    light_focus=std::clamp(light_focus,0,count-1);
    run_light_action(static_cast<LightAction>(light_focus));
  } else if ((panel==BuildPanel::ObjectLibrary || panel==BuildPanel::ObjectAssign) &&
             !object_choices.empty()) {
    const int choice=std::clamp(object_focus,0,int(object_choices.size())-1);
    const auto resource=object_catalog[object_choices[choice]].resource;
    if (panel==BuildPanel::ObjectAssign) {
      object_slots[object_assign_slot]=resource;
      object_slot=object_assign_slot;
      select_object_resource(resource);
    } else select_object_resource(resource);
    edit_mode=EditMode::Object;
    panel=BuildPanel::Map;
    ++revision;
  } else if (panel==BuildPanel::ConfirmDelete) {
    const auto index=source_index;
    panel=BuildPanel::Map;
    delete_tile(index);
  } else if (panel==BuildPanel::ReplaceChoice) {
    if (replace_choice!=2) replace_tile(source_index,{cursor,preview()},replace_choice==0);
    else if (source_index<board.size()) cursor=board[source_index].coord;
    panel=BuildPanel::Map;
    ++revision;
  } else if (staging()) {
    if (placed_at_cursor()) return;
    if (panel==BuildPanel::Replace && scenery_modified(board[source_index].coord)) {
      replace_choice=0;
      panel=BuildPanel::ReplaceChoice;
      ++revision;
      return;
    }
    const PlacedTile after{cursor,preview()};
    if (panel==BuildPanel::Replace) replace_tile(source_index,after,false);
    else update_tile(source_index,after);
    panel=BuildPanel::Map;
    ++revision;
  } else if (panel==BuildPanel::Map) {
    if (edit_mode==EditMode::Object) {
      place_object_brush();
      return;
    }
    source_index=cursor_index();
    if (source_index==board.size()) place();
    else {
      pending=board[source_index].tile;
      snap_valid=false;
      panel=BuildPanel::Move;
      ++revision;
    }
  } else if (panel==BuildPanel::ReplaceLibrary && !choices.empty()) {
    const int id=choices[focus];
    pending=Tile{tile_definition(id).edges,id,board[source_index].tile.rotation};
    snap_valid=false;
    panel=BuildPanel::Replace;
    ++revision;
  } else if (!choices.empty() && (panel==BuildPanel::Library || panel==BuildPanel::Assign)) {
    if (panel==BuildPanel::Assign) {
      slot=assign_slot;
      slots[slot]=choices[focus];
    }
    select(choices[focus]);
    panel=BuildPanel::Map;
  }
}

bool Creative::back() {
  if (panel==BuildPanel::Map && board.empty() && history.empty()) return true;
  if (panel==BuildPanel::ConfirmDelete) panel=BuildPanel::Map;
  else if (panel==BuildPanel::ReplaceChoice) {
    if (source_index<board.size()) cursor=board[source_index].coord;
    panel=BuildPanel::Map;
    ++revision;
  } else if (staging()) {
    cursor=board[source_index].coord;
    ++revision;
    panel=BuildPanel::Map;
  } else if (panel==BuildPanel::Assign) panel=BuildPanel::Library;
  else if (panel==BuildPanel::ObjectAssign) panel=BuildPanel::ObjectLibrary;
  else if (panel==BuildPanel::ObjectLibrary || panel==BuildPanel::ObjectTools ||
           panel==BuildPanel::Lighting) {
    panel=BuildPanel::Map;
    ++revision;
  } else if (panel==BuildPanel::Map) { panel=BuildPanel::Leave; leave_choice=0; ++revision; }
  else panel=BuildPanel::Map;
  return false;
}

void Creative::load_slots(const std::filesystem::path& path,const PlayerProfile& profile) {
  std::ifstream in(path);
  if (!in) return;
  std::string token;
  if (!(in>>token)) return;
  if (token=="HEXSLOTS") {
    int version=0;
    std::string label;
    std::array<int,7> tile_data{};
    std::array<std::string,7> object_data{};
    if (!(in>>version) || version!=2) return;
    if (!(in>>label) || label!="tiles") return;
    for (int& id : tile_data) if (!(in>>id)) return;
    if (!(in>>label) || label!="objects") return;
    for (auto& resource : object_data) if (!(in>>resource)) return;
    for (int id : tile_data)
      if (!available(id,profile.unlocked)) return;
    slots=tile_data;
    for (int i=0;i<int(object_data.size());++i)
      object_slots[i]=object_resource_valid(object_data[i]) ? object_data[i] : default_object_slot(i);
    select_slot(std::clamp(slot,0,6));
    select_object_slot(std::clamp(object_slot,0,6));
    return;
  }
  std::istringstream first_stream(token);
  int first=0;
  if (!(first_stream>>first)) return;
  std::array<int,7> data{};
  data[0]=first;
  for (int i=1;i<int(data.size());++i) if (!(in>>data[i])) return;
  for (int id : data)
    if (!available(id,profile.unlocked)) return;
  slots=data;
  select_slot(std::clamp(slot,0,6));
}

void Creative::save_slots(const std::filesystem::path& path) {
  auto temp=path;
  temp+=".tmp";
  std::ofstream out(temp);
  out<<"HEXSLOTS 2\n"<< "tiles ";
  for (int id:slots) out<<id<<' ';
  out<<"\nobjects ";
  for (const auto& resource:object_slots) out<<resource<<' ';
  out<<'\n';
  out.close();
  std::error_code error;
  if (out) std::filesystem::rename(temp,path,error);
  save_error=!out || bool(error);
}

bool Creative::cycle_object(int step) {
  std::vector<std::size_t> candidates;
  for (std::size_t i=0;i<objects.size();++i) {
    const auto& object=objects[i];
    if (object.tile) {
      if (*object.tile==cursor) candidates.push_back(i);
    } else {
      const auto world=object_transform(object,board);
      const auto center=tile_center(cursor);
      const float dx=world.position[0]-center[0], dz=world.position[2]-center[2];
      if (dx*dx+dz*dz <= .81f) candidates.push_back(i);
    }
  }
  if (candidates.empty()) {
    selected_object=0;
    return false;
  }
  int current=-1;
  for (std::size_t i=0;i<candidates.size();++i)
    if (objects[candidates[i]].id==selected_object) current=static_cast<int>(i);
  const int count=static_cast<int>(candidates.size());
  const int next=current<0 ? (step<0 ? count-1 : 0)
                           : (current+step+count*2)%count;
  selected_object=objects[candidates[next]].id;
  return true;
}

int Creative::add_scene_object(SceneObject object) {
  if (object.resource.rfind("landmark.",0)==0) return 0;
  if (object.position[1] == 0.f) object.position[1] = .14f;
  if (!object.tile) {
    if (tile_at(cursor)) object.tile=cursor;
    else {
      const auto center=tile_center(cursor);
      object.position[0]+=center[0];
      object.position[2]+=center[2];
    }
  }
  object.id=next_object_id++;
  object.user_added=true;
  object.edited=false;
  Edit edit;
  edit.objects.push_back({objects.size(),std::nullopt,object});
  commit(std::move(edit));
  selected_object=object.id;
  return object.id;
}

int Creative::add_primitive(PrimitiveKind kind) {
  SceneObject object;
  object.kind=ObjectKind::Primitive;
  object.primitive=kind;
  object.resource=primitive_resource(kind);
  object.color=object_color_presets[0];
  return add_scene_object(object);
}

bool Creative::set_selected_color(int preset) {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  const int count=static_cast<int>(object_color_presets.size());
  const int choice=(preset%count+count)%count;
  auto after=objects[index];
  after.color=object_color_presets[choice];
  after.edited=true;
  Edit edit;
  edit.objects.push_back({index,objects[index],after});
  commit(std::move(edit));
  return true;
}

bool Creative::cycle_selected_color(int step) {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  const int count=static_cast<int>(object_color_presets.size());
  int current=0;
  for (int i=0;i<count;++i) {
    const auto& preset=object_color_presets[i];
    if (close(objects[index].color[0],preset[0]) &&
        close(objects[index].color[1],preset[1]) &&
        close(objects[index].color[2],preset[2])) { current=i; break; }
  }
  return set_selected_color((current+step+count)%count);
}

bool Creative::set_selected_texture(std::string texture) {
  if (std::find(object_texture_slots.begin(),object_texture_slots.end(),texture)==
      object_texture_slots.end()) return false;
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  if (objects[index].texture==texture) return true;
  auto after=objects[index];
  after.texture=std::move(texture);
  after.edited=true;
  Edit edit;
  edit.objects.push_back({index,objects[index],after});
  commit(std::move(edit));
  return true;
}

bool Creative::cycle_selected_texture(int step) {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  const int count=static_cast<int>(object_texture_slots.size());
  int current=0;
  for (int i=0;i<count;++i)
    if (object_texture_slots[i]==objects[index].texture) { current=i; break; }
  const int next=(current+step+count*2)%count;
  return set_selected_texture(std::string(object_texture_slots[next]));
}

bool Creative::adjust_selected_specular(float delta) {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  auto after=objects[index];
  after.specular=std::clamp(after.specular+delta,0.f,1.f);
  if (close(after.specular,objects[index].specular)) return true;
  after.edited=true;
  Edit edit;
  edit.objects.push_back({index,objects[index],after});
  commit(std::move(edit));
  return true;
}

void Creative::set_light_direction(float x, float y, float z) {
  lighting.direction={x,y,z};
  ++edit_version;
}

void Creative::set_light_color(std::array<float, 3> color) {
  lighting.color=color;
  ++edit_version;
}

void Creative::adjust_light_intensity(float delta) {
  const float next=std::clamp(lighting.intensity+delta,0.f,2.f);
  if (close(next,lighting.intensity)) return;
  lighting.intensity=next;
  ++edit_version;
}

void Creative::adjust_light_direction(float azimuth_delta, float elevation_delta) {
  const auto unit=lighting.normalized_direction();
  float azimuth=std::atan2(unit[2],unit[0]);
  float elevation=std::asin(std::clamp(unit[1],-1.f,1.f));
  azimuth+=azimuth_delta;
  elevation=std::clamp(elevation+elevation_delta,-1.25f,1.45f);
  const float horizontal=std::cos(elevation);
  lighting.direction={horizontal*std::cos(azimuth),std::sin(elevation),
                      horizontal*std::sin(azimuth)};
  ++edit_version;
}

void Creative::reset_lighting() {
  lighting=Lighting{};
  ++edit_version;
}

void Creative::cycle_light_color(int step) {
  const auto& current=lighting.color;
  const int count=static_cast<int>(light_color_presets.size());
  int index=0;
  for (int i=0;i<count;++i) {
    const auto& preset=light_color_presets[i];
    if (close(current[0],preset[0]) && close(current[1],preset[1]) && close(current[2],preset[2])) {
      index=i;
      break;
    }
  }
  lighting.color=light_color_presets[(index+step+count*2)%count];
  ++edit_version;
}

bool Creative::move_selected_object(float dx, float dz) {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  const auto before=objects[index];
  auto after=before;
  if (after.tile) {
    if (const auto* placed=tile_at(*after.tile)) {
      const auto local=rotate_ground(dx,dz,-placed->tile.rotation*kPi/3.f);
      after.position[0]+=local[0];
      after.position[2]+=local[1];
    }
  } else {
    after.position[0]+=dx;
    after.position[2]+=dz;
  }
  after.edited=true;
  Edit edit;
  edit.objects.push_back({index,before,after});
  commit(std::move(edit));
  return true;
}

bool Creative::rotate_selected_object(int steps) {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  auto after=objects[index];
  after.rotation+=steps*object_yaw_step;
  after.edited=true;
  Edit edit;
  edit.objects.push_back({index,objects[index],after});
  commit(std::move(edit));
  return true;
}

bool Creative::scale_selected_object(float factor) {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  auto after=objects[index];
  after.scale=std::clamp(after.scale*factor,.25f,4.0f);
  after.edited=true;
  Edit edit;
  edit.objects.push_back({index,objects[index],after});
  commit(std::move(edit));
  return true;
}

bool Creative::toggle_selected_binding() {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  auto after=objects[index];
  if (after.tile) unbind_object(after,board);
  else {
    if (!tile_at(cursor)) return false;
    bind_object(after,cursor,board);
  }
  after.edited=true;
  Edit edit;
  edit.objects.push_back({index,objects[index],after});
  commit(std::move(edit));
  return true;
}

bool Creative::delete_selected_object() {
  const auto index=object_index(selected_object);
  if (index>=objects.size()) return false;
  Edit edit;
  edit.objects.push_back({index,objects[index],std::nullopt});
  commit(std::move(edit));
  selected_object=0;
  return true;
}

bool Creative::clear_scenery(HexCoord coord) {
  const auto bound=bound_object_indices(coord);
  if (bound.empty()) return false;
  Edit edit;
  for (auto it=bound.rbegin(); it!=bound.rend(); ++it)
    edit.objects.push_back({*it,objects[*it],std::nullopt});
  commit(std::move(edit));
  sanitize_selection();
  return true;
}


bool Creative::run_object_action(ObjectAction action) {
  switch (action) {
    case ObjectAction::Select: return cycle_object(1);
    case ObjectAction::MoveXMinus: return move_selected_object(-.25f,0.f);
    case ObjectAction::MoveXPlus: return move_selected_object(.25f,0.f);
    case ObjectAction::MoveZMinus: return move_selected_object(0.f,-.25f);
    case ObjectAction::MoveZPlus: return move_selected_object(0.f,.25f);
    case ObjectAction::RotateLeft: return rotate_selected_object(-1);
    case ObjectAction::RotateRight: return rotate_selected_object(1);
    case ObjectAction::ScaleDown: return scale_selected_object(.9f);
    case ObjectAction::ScaleUp: return scale_selected_object(1.1f);
    case ObjectAction::Color: return cycle_selected_color(1);
    case ObjectAction::Texture: return cycle_selected_texture(1);
    case ObjectAction::SpecularDown: return adjust_selected_specular(-.1f);
    case ObjectAction::SpecularUp: return adjust_selected_specular(.1f);
    case ObjectAction::Bind: return toggle_selected_binding();
    case ObjectAction::Delete: return delete_selected_object();
    case ObjectAction::Back:
      if (panel==BuildPanel::ObjectTools) {
        panel=BuildPanel::Map;
        ++revision;
      }
      return true;
  }
  return false;
}

bool Creative::run_light_action(LightAction action) {
  constexpr float step=.2617994f;
  switch (action) {
    case LightAction::AzimuthMinus: adjust_light_direction(-step,0.f); return true;
    case LightAction::AzimuthPlus: adjust_light_direction(step,0.f); return true;
    case LightAction::ElevationUp: adjust_light_direction(0.f,step); return true;
    case LightAction::ElevationDown: adjust_light_direction(0.f,-step); return true;
    case LightAction::ColorPrev: cycle_light_color(-1); return true;
    case LightAction::ColorNext: cycle_light_color(1); return true;
    case LightAction::IntensityDown: adjust_light_intensity(-.1f); return true;
    case LightAction::IntensityUp: adjust_light_intensity(.1f); return true;
    case LightAction::Reset: reset_lighting(); return true;
    case LightAction::Back:
      if (panel==BuildPanel::Lighting) {
        panel=BuildPanel::Map;
        ++revision;
      }
      return true;
  }
  return false;
}
