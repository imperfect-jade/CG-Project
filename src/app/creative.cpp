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
  if (panel==BuildPanel::Assign) {
    assign_slot=(assign_slot+dx-dy+7)%7;
  } else if (panel==BuildPanel::Library && !choices.empty()) {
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

void Creative::rotate(int step) {
  if (panel==BuildPanel::Library) change_category(-step);
  else if (panel==BuildPanel::Map) {
    for (auto& piece:board) {
      if (piece.coord==cursor) {
        piece.tile.rotation=(piece.tile.rotation+step+6)%6;
        ++revision;
        return;
      }
    }
    brush.rotation=(brush.rotation+step+6)%6;
  }
}

const Tile* Creative::placed_at_cursor() const {
  for (const auto& piece:board)
    if (piece.coord==cursor) return &piece.tile;
  return nullptr;
}

bool Creative::place() {
  if (placed_at_cursor() || !available(brush.template_index,unlocked)) return false;
  board.push_back({cursor,brush});
  ++revision;
  return true;
}

void Creative::confirm() {
  if (panel==BuildPanel::Map) place();
  else if (!choices.empty() && (panel==BuildPanel::Library || panel==BuildPanel::Assign)) {
    if (panel==BuildPanel::Assign) {
      slot=assign_slot;
      slots[slot]=choices[focus];
    }
    select(choices[focus]);
    panel=BuildPanel::Map;
  }
}

bool Creative::back() {
  if (panel==BuildPanel::Map && board.empty()) return true;
  if (panel==BuildPanel::Assign) panel=BuildPanel::Library;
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
