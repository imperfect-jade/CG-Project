#include "creative.hpp"
#include "game/river.hpp"
#include <algorithm>
#include <fstream>

namespace {
bool available(int id, const std::bitset<landmarks.size()>& unlocked) {
  return id>=0 && id<Creative::type_count &&
         (id<base_template_count || unlocked[id-base_template_count]);
}
bool same_tile(const PlacedTile& a, const PlacedTile& b) {
  return a.coord==b.coord && a.tile.template_index==b.tile.template_index &&
         a.tile.rotation==b.tile.rotation && a.tile.edges==b.tile.edges;
}
}

void Creative::start(const PlayerProfile& profile) {
  const auto saved=slots;
  *this=Creative{};
  unlocked=profile.unlocked;
  for (int i=0;i<int(slots.size());++i)
    if (available(saved[i],unlocked)) slots[i]=saved[i];
  select_slot(0);
}

CreativeMapData Creative::snapshot(int number, const Camera& camera) const {
  CreativeMapData data;
  data.number = number;
  data.board = board;
  data.camera = camera;
  return data;
}

void Creative::restore(const CreativeMapData& data) {
  board = data.board;
  history.clear();
  applied = 0;
  panel = BuildPanel::Map;
  cursor = {};
  photo_mode = false;
  save_requested = false;
  export_requested = false;
  screenshot_requested = false;
  leave_choice = 0;
  source_index = 0;
  snap_valid = false;
  edit_version = 0;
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
  } else if (panel==BuildPanel::Assign) {
    assign_slot=(assign_slot+dx-dy+7)%7;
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
  if (photo_mode) return board;
  auto pieces=board;
  if (staging()) pieces.erase(pieces.begin()+source_index);
  if (!placed_at_cursor()) pieces.push_back({cursor,preview()});
  return pieces;
}

void Creative::apply_edit(const Edit& change, bool forward) {
  const auto& from=forward?change.before:change.after;
  const auto& to=forward?change.after:change.before;
  if (!to) board.erase(board.begin()+change.index);
  else if (!from) board.insert(board.begin()+change.index,*to);
  else board[change.index]=*to;
  cursor=(to ? to : from)->coord;
  ++revision;
  ++edit_version;
}

void Creative::commit(Edit edit) {
  history.resize(applied);
  if (history.size()==20) history.pop_front();
  history.push_back(std::move(edit));
  applied=history.size();
  apply_edit(history.back(),true);
}

void Creative::undo() {
  if (panel==BuildPanel::Map && applied) {
    apply_edit(history[--applied],false);
  }
}

void Creative::redo() {
  if (panel==BuildPanel::Map && applied<history.size()) {
    apply_edit(history[applied++],true);
  }
}

void Creative::update_tile(std::size_t index, const PlacedTile& after) {
  if (index>=board.size() || same_tile(board[index],after)) return;
  commit({index,board[index],after});
}

void Creative::rotate(int step) {
  if (browsing()) change_category(-step);
  else if (staging()) {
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
  if (placed_at_cursor() || !available(brush.template_index,unlocked)) return false;
  commit({board.size(),std::nullopt,PlacedTile{cursor,preview()}});
  return true;
}

bool Creative::enabled(BuildTool action) const {
  if (action==BuildTool::Undo) return applied>0;
  if (action==BuildTool::Redo) return applied<history.size();
  if (action==BuildTool::Grid) return true;
  if (action==BuildTool::RiverSnap) return true;
  if (action==BuildTool::Photo || action==BuildTool::Save || action==BuildTool::Guide ||
      action==BuildTool::ExportObj || action==BuildTool::Screenshot) return true;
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
    case BuildTool::Guide: panel=BuildPanel::Tools; book.page=0; break;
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
      if (index<board.size()) commit({index,board[index],std::nullopt});
      break;
    }
    case BuildTool::Undo: undo(); break;
    case BuildTool::Redo: redo(); break;
    case BuildTool::Grid: show_grid=!show_grid; break;
    case BuildTool::RiverSnap: river_snap=!river_snap; snap_valid=false; ++revision; break;
    case BuildTool::Photo: toggle_photo(); break;
    case BuildTool::Save: save_requested=true; break;
  }
}

void Creative::confirm() {
  if (panel==BuildPanel::Tools) use_tool();
  else if (staging()) {
    if (placed_at_cursor()) return;
    const PlacedTile after{cursor,preview()};
    update_tile(source_index,after);
    panel=BuildPanel::Map;
    ++revision;
  } else if (panel==BuildPanel::Map) {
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
  if (staging()) {
    cursor=board[source_index].coord;
    ++revision;
    panel=BuildPanel::Map;
  } else if (panel==BuildPanel::Assign) panel=BuildPanel::Library;
  else if (panel==BuildPanel::Map) { panel=BuildPanel::Leave; leave_choice=0; ++revision; }
  else panel=BuildPanel::Map;
  return false;
}

void Creative::load_slots(const std::filesystem::path& path,const PlayerProfile& profile) {
  std::ifstream in(path);
  std::string tag;
  int version=0;
  if (!(in>>tag>>version) || tag!="HEXSLOTS" || version!=3) return;
  std::array<int,7> data{};
  for (auto& id:data) if (!(in>>id) || !available(id,profile.unlocked)) return;
  if (!(in>>std::ws).eof()) return;
  slots=data;
  select_slot(0);
}

void Creative::save_slots(const std::filesystem::path& path) {
  auto temp=path;
  temp+=".tmp";
  std::ofstream out(temp);
  out<<"HEXSLOTS 3\n";
  for (int id:slots) out<<id<<' ';
  out<<'\n';
  out.close();
  std::error_code error;
  if (out) std::filesystem::rename(temp,path,error);
  save_error=!out || bool(error);
}
