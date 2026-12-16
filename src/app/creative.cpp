#include "creative.hpp"
#include <algorithm>
#include <fstream>

namespace {
bool available(int id, const std::bitset<landmarks.size()>& unlocked) {
  return id>=0 && id<Creative::type_count &&
         (id<base_template_count || unlocked[id-base_template_count]);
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
  if (panel==BuildPanel::Tools) {
    const int first=static_cast<int>(first_tool());
    const int count=static_cast<int>(BuildTool::Grid)+1-first;
    tool=static_cast<BuildTool>(first+(static_cast<int>(tool)-first+dx-dy+count)%count);
  } else if (panel==BuildPanel::Assign) {
    assign_slot=(assign_slot+dx-dy+7)%7;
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
  if (id!=brush.template_index) brush=Tile{tile_definition(id).edges,id};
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

const Tile* Creative::placed_at_cursor() const {
  const auto index=cursor_index();
  if (index==board.size() || (staging() && index==source_index)) return nullptr;
  return &board[index].tile;
}

std::vector<PlacedTile> Creative::preview_board() const {
  auto pieces=board;
  if (staging()) pieces.erase(pieces.begin()+source_index);
  if (!placed_at_cursor()) pieces.push_back({cursor,preview()});
  return pieces;
}

// Reinsert deleted tiles at their original index so earlier edits remain valid.
void Creative::apply_edit(const Edit& edit, bool forward) {
  const auto& from=forward?edit.before:edit.after;
  const auto& to=forward?edit.after:edit.before;
  if (!to) board.erase(board.begin()+edit.index);
  else if (!from) board.insert(board.begin()+edit.index,*to);
  else board[edit.index]=*to;
  cursor=to?to->coord:from->coord;
  ++revision;
}

void Creative::record(std::size_t index, std::optional<PlacedTile> after) {
  Edit edit{index,std::nullopt,after};
  if (index<board.size()) {
    const auto& old=board[index];
    if (after && old.coord==after->coord && old.tile.template_index==after->tile.template_index &&
        old.tile.rotation==after->tile.rotation && old.tile.edges==after->tile.edges) return;
    edit.before=old;
  }
  history.resize(applied);
  if (history.size()==20) history.pop_front();
  history.push_back(edit);
  applied=history.size();
  apply_edit(history.back(),true);
}

void Creative::undo() {
  if (panel==BuildPanel::Map && applied) apply_edit(history[--applied],false);
}

void Creative::redo() {
  if (panel==BuildPanel::Map && applied<history.size()) apply_edit(history[applied++],true);
}

void Creative::rotate(int step) {
  if (browsing()) change_category(-step);
  else if (staging()) pending.rotation=(pending.rotation+step+6)%6;
  else if (panel==BuildPanel::Map) {
    const auto index=cursor_index();
    if (index==board.size()) brush.rotation=(brush.rotation+step+6)%6;
    else {
      auto piece=board[index];
      piece.tile.rotation=(piece.tile.rotation+step+6)%6;
      record(index,piece);
    }
  }
}

bool Creative::place() {
  if (panel!=BuildPanel::Map || placed_at_cursor() || !available(brush.template_index,unlocked)) return false;
  record(board.size(),PlacedTile{cursor,brush});
  return true;
}

bool Creative::enabled(BuildTool action) const {
  if (action==BuildTool::Undo) return applied>0;
  if (action==BuildTool::Redo) return applied<history.size();
  if (action==BuildTool::Grid) return true;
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
    case BuildTool::Copy:
      select(placed_at_cursor()->template_index);
      brush=*placed_at_cursor();
      break;
    case BuildTool::Replace:
      source_index=cursor_index();
      open_library();
      panel=BuildPanel::ReplaceLibrary;
      break;
    case BuildTool::Delete: record(cursor_index(),std::nullopt); break;
    case BuildTool::Undo: undo(); break;
    case BuildTool::Redo: redo(); break;
    case BuildTool::Grid: show_grid=!show_grid; break;
  }
}

void Creative::confirm() {
  if (panel==BuildPanel::Tools) use_tool();
  else if (staging()) {
    if (placed_at_cursor()) return;
    record(source_index,PlacedTile{cursor,pending});
    panel=BuildPanel::Map;
    ++revision;
  } else if (panel==BuildPanel::Map) {
    source_index=cursor_index();
    if (source_index==board.size()) place();
    else {
      pending=board[source_index].tile;
      panel=BuildPanel::Move;
      ++revision;
    }
  } else if (panel==BuildPanel::ReplaceLibrary && !choices.empty()) {
    const int id=choices[focus];
    pending=Tile{tile_definition(id).edges,id,board[source_index].tile.rotation};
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
  else if (panel==BuildPanel::Map) panel=BuildPanel::Leave;
  else panel=BuildPanel::Map;
  return false;
}

void Creative::load_slots(const std::filesystem::path& path,const PlayerProfile& profile) {
  std::ifstream in(path);
  auto data=defaults;
  for (int& id:data)
    if (!(in>>id) || !available(id,profile.unlocked)) return;
  slots=data;
}

void Creative::save_slots(const std::filesystem::path& path) {
  auto temp=path;
  temp+=".tmp";
  std::ofstream out(temp);
  for (int id:slots) out<<id<<' ';
  out.close();
  std::error_code error;
  if (out) std::filesystem::rename(temp,path,error);
  save_error=!out || bool(error);
}
