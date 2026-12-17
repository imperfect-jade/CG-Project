#include "player_profile.hpp"
#include <algorithm>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

bool load_profile(const fs::path& path, PlayerProfile& profile, CountedTurns* turns) {
  std::ifstream input(path);
  if (!input) {
    std::error_code error;
    return !fs::exists(path,error) && !error;
  }
  PlayerProfile data;
  std::string header, id;
  int count;
  if (!(input >> header >> data.quests >> data.placements >> data.forests >> count)
      || header != "HEXHAVEN-1" || data.quests < 0 || data.placements < 0 || data.forests < 0
      || count < 0 || count > int(landmarks.size())) return false;
  for (int i=0; i<count; ++i) {
    if (!(input >> id)) return false;
    auto it = std::find_if(landmarks.begin(),landmarks.end(),
                           [&](const auto& entry){ return entry.id == id; });
    if (it == landmarks.end()) return false;
    data.unlocked.set(it-landmarks.begin());
  }
  if (int(data.unlocked.count()) != count) return false;
  CountedTurns records;
  while (input >> id) {
    int turn;
    if (id!="TURN" || !(input>>id>>turn) || turn<0) return false;
    records[id]=turn;
  }
  if (turns) *turns=std::move(records);
  profile = data;
  return true;
}

bool save_profile(const fs::path& path, const PlayerProfile& profile, CountedTurns* turns) {
  auto temp = path;
  temp += ".tmp";
  std::ofstream out(temp);
  out << "HEXHAVEN-1\n" << profile.quests << ' ' << profile.placements << ' '
      << profile.forests << ' ' << profile.unlocked.count() << '\n';
  for (std::size_t i=0; i<landmarks.size(); ++i)
    if (profile.unlocked[i]) out << landmarks[i].id << '\n';
  if (turns) for (const auto& [id,turn]:*turns) out << "TURN " << id << ' ' << turn << '\n';
  out.close();
  if (!out) return false;
  std::error_code error;
  fs::rename(temp,path,error);
  return !error;
}
