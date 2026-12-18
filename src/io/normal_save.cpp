#include "normal_save.hpp"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>

namespace fs = std::filesystem;
namespace {
constexpr auto invalid = U"存档损坏";
void put(std::ostream& out, const Tile& tile) {
  out << tile.template_index << ' ' << tile.rotation << ' ';
  for (char c:tile.edges) out << c;
  out << ' ' << bool(tile.quest);
  if (tile.quest) {
    const auto& q=*tile.quest;
    out << ' ' << int(q.kind) << ' ' << q.terrain << ' ' << q.target << ' ' << int(q.status) << ' ' << q.flag;
  }
  out << '\n';
}

bool get(std::istream& in, Tile& tile) {
  bool quest;
  if (!(in >> tile.template_index >> tile.rotation) || tile.template_index<0 ||
      tile.template_index>=base_template_count+int(landmarks.size()) || tile.rotation<0 || tile.rotation>=6) return false;
  for (char& edge:tile.edges)
    if (!(in>>edge) || std::string_view("GFWV").find(edge)==std::string_view::npos) return false;
  if (!(in>>quest)) return false;
  if (quest) {
    int kind,status;
    auto& q=tile.quest.emplace();
    if (!(in >> kind >> q.terrain >> q.target >> status >> q.flag) || kind<0 || kind>1 ||
        status<0 || status>2 || q.target<=0 || std::string_view("FWV").find(q.terrain)==std::string_view::npos) return false;
    q.kind=QuestKind(kind);
    q.status=QuestStatus(status);
  }
  return true;
}

bool header(std::istream& in, SaveEntry& entry) {
  std::string tag;
  int version;
  if (!(in>>tag)) return false;
  if (tag=="HEX-MAP-1") {
    if (!(in>>entry.world) || entry.world<=0) return false;
  } else if (tag=="HEX-CHECKPOINT-1") entry.checkpoint=true;
  else if (tag!="HEX-NORMAL-1") return false;
  if (!(in>>version)) return false;
  if (version!=normal_rules_version) { entry.error=U"规则版本不匹配"; return false; }
  return bool(in>>entry.seed>>entry.score>>entry.turns>>entry.finished)
      && entry.seed<100000000 && entry.score>=0 && entry.turns>=0;
}
}

std::vector<SaveEntry> NormalSave::list(const fs::path& folder, std::error_code& ec) {
  std::vector<SaveEntry> entries;
  if (folder.empty() || !fs::exists(folder,ec)) return entries;
  for (fs::directory_iterator it(folder,ec),end; !ec && it!=end; it.increment(ec)) {
    if (it->path().extension()!=".hh" || !it->is_regular_file(ec)) continue;
    SaveEntry entry;
    entry.path=it->path();
    entry.time=it->last_write_time(ec);
    std::ifstream in(entry.path);
    if (!header(in,entry) && entry.error.empty()) entry.error=invalid;
    entries.push_back(entry);
  }
  std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){
    return a.time!=b.time ? a.time>b.time : a.path>b.path;
  });
  return entries;
}

bool NormalSave::write(const fs::path& path, const GameSession& g, const Camera& c, bool checkpoint) {
  std::error_code ec;
  fs::create_directories(path.parent_path(),ec);
  if (ec) return false;
  auto temp=path;
  temp+=".tmp";
  std::ofstream out(temp);
  if (g.world_) out<<"HEX-MAP-1 "<<g.world_<<' ';
  else out<<(checkpoint?"HEX-CHECKPOINT-1 ":"HEX-NORMAL-1 ");
  out << normal_rules_version << ' ' << g.seed_ << ' ' << g.score_ << ' '
      << g.board_.size()-1 << ' ' << !g.current_ << '\n'
      << std::setprecision(std::numeric_limits<float>::max_digits10)
      << c.target[0] << ' ' << c.target[1] << ' ' << c.target[2] << ' ' << c.azimuth << ' ' << c.distance << '\n'
      << g.cursor_.q << ' ' << g.cursor_.r << ' ' << g.highlight_tasks_ << '\n'
      << g.rng_state_ << ' ' << g.draw_count_ << ' ' << g.stock_ << ' ' << g.remaining_ << ' '
      << g.reserved_count_ << ' ' << g.next_quest_draw_ << ' ' << g.completed_quests_ << ' ' << g.completed_flags_;
  for (int n:g.historical_max_) out << ' ' << n;
  const auto& p=g.opening_;
  out << '\n' << p.quests << ' ' << p.placements << ' ' << p.forests << ' ' << p.unlocked
      << ' ' << g.achievements_.perfects << ' ' << g.discoveries().size();
  for (auto id:g.discoveries()) out << ' ' << int(id);
  out << '\n';
  for (const auto& placed:g.board_) {
    out << placed.coord.q << ' ' << placed.coord.r << ' ';
    put(out,placed.tile);
  }
  if (g.current_) put(out,*g.current_);
  out << bool(g.next_) << ' ' << g.rewards_.size() << '\n';
  if (g.next_) put(out,*g.next_);
  for (const auto& tile:g.rewards_) put(out,tile);
  if (g.world_) {
    for (int id:g.order_) out<<id<<' ';
    out<<'\n';
  }
  out.close();
  if (!out) return false;
  fs::rename(temp,path,ec);
  return !ec;
}

std::u32string_view NormalSave::read(const fs::path& path, GameSession& game, Camera& camera,
                                     const PlayerProfile& profile, int counted) {
  std::ifstream in(path);
  SaveEntry entry;
  if (!header(in,entry)) return entry.error.empty()?invalid:entry.error;
  GameSession g;
  g.seed_=entry.seed;
  g.score_=entry.score;
  Camera c;
  if (!(in >> c.target[0] >> c.target[1] >> c.target[2] >> c.azimuth >> c.distance)
      || c.distance<3 || c.distance>14) return invalid;
  in >> g.cursor_.q >> g.cursor_.r >> g.highlight_tasks_ >> g.rng_state_ >> g.draw_count_ >>
      g.stock_ >> g.remaining_ >> g.reserved_count_ >> g.next_quest_draw_ >> g.completed_quests_ >> g.completed_flags_;
  for (auto& n:g.historical_max_) in >> n;
  auto& p=g.opening_;
  size_t count;
  if (!(in>>p.quests>>p.placements>>p.forests>>p.unlocked>>g.achievements_.perfects>>count)
      || count>landmarks.size() || g.stock_<0 || g.remaining_<0) return invalid;
  g.achievements_.profile=profile;
  g.achievements_.counted_turns=std::max(counted,entry.turns);
  for (size_t i=0;i<count;++i) {
    int id;
    if (!(in>>id) || id<0 || id>=int(landmarks.size())) return invalid;
    g.achievements_.discoveries.push_back(Landmark(id));
  }
  for (int i=0;i<=entry.turns;++i) {
    auto& b=g.board_.emplace_back();
    if (!(in>>b.coord.q>>b.coord.r) || !get(in,b.tile)) return invalid;
  }
  if (!entry.finished && !get(in,g.current_.emplace())) return invalid;
  bool next;
  if (!(in>>next>>count) || count>landmarks.size() ||
      g.remaining_!=g.stock_+int(!entry.finished)+int(next)+int(count) ||
      entry.finished!=(g.remaining_==0)) return invalid;
  if (next && !get(in,g.next_.emplace())) return invalid;
  for (size_t i=0;i<count;++i) if (!get(in,g.rewards_.emplace_back())) return invalid;
  if (entry.world) {
    g.world_=entry.world;
    const auto total=g.board_.size()+g.remaining_;
    if (total<challenge_minimum || !g.rewards_.empty() ||
        g.draw_count_<0 || size_t(g.draw_count_)+g.stock_+1!=total ||
        g.draw_count_!=entry.turns+int(bool(g.current_))+int(bool(g.next_))) return invalid;
    for (size_t i=0;i<total;++i) {
      int id;
      if (!(in>>id) || id<0 || id>=base_template_count+int(landmarks.size())) return invalid;
      if (i<g.board_.size() && g.board_[i].tile.template_index!=id) return invalid;
      g.order_.push_back(id);
    }
    if ((g.current_ && g.current_->template_index!=g.order_[g.board_.size()]) ||
        (g.next_ && g.next_->template_index!=g.order_[g.draw_count_])) return invalid;
  }
  if (!(in>>std::ws).eof()) return invalid;
  camera=c;
  game=std::move(g);
  return {};
}
