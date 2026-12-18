#include "session.hpp"
#include "rules.hpp"

#include "river.hpp"
#include "deck_snapshot.hpp"

#include <algorithm>
#include <string>

std::uint64_t GameSession::next_random() {
  std::uint64_t z = (rng_state_ += 0x9e3779b97f4a7c15ULL);
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

int GameSession::roll(int bound) {
  const std::uint64_t range = static_cast<std::uint64_t>(bound);
  const std::uint64_t threshold = (0ULL - range) % range;
  std::uint64_t random;
  do { random = next_random(); } while (random < threshold);
  return static_cast<int>(random % range);
}

int GameSession::weighted_template(std::string_view required) {
  std::array<int, tile_templates.size()+landmarks.size()> cumulative{};
  int total = 0;
  for (std::size_t i = 0; i < cumulative.size(); ++i) {
    if (i >= tile_templates.size() && !opening_.unlocked[i-tile_templates.size()]) {
      cumulative[i] = total;
      continue;
    }
    const TileTemplate& tile = tile_definition(i);
    const std::string_view edges(tile.edges.data(), tile.edges.size());
    if (required.find_first_not_of(edges) == std::string_view::npos)
      total += tile.weight;
    cumulative[i] = total;
  }
  const int choice = roll(total);
  return static_cast<int>(std::upper_bound(cumulative.begin(), cumulative.end(), choice)
                          - cumulative.begin());
}

int GameSession::active_quest_count() const {
  int count = 0;
  for (const PlacedTile& placed : board_)
    if (placed.tile.quest && placed.tile.quest->status == QuestStatus::Active) ++count;
  if (current_ && current_->quest && current_->quest->status == QuestStatus::Active) ++count;
  if (next_ && next_->quest && next_->quest->status == QuestStatus::Active) ++count;
  return count;
}

int GameSession::shared_reserve_template() {
  std::string targets;
  auto include = [&](const Quest& quest) {
    if (quest.status == QuestStatus::Active) targets.push_back(quest.terrain);
  };
  for (const PlacedTile& placed : board_)
    if (placed.tile.quest) include(*placed.tile.quest);
  if (current_ && current_->quest) include(*current_->quest);
  if (next_ && next_->quest) include(*next_->quest);
  return weighted_template(targets);
}

bool GameSession::challenge(int world,const DeckSnapshot& deck,std::uint32_t seed) {
  if (world<=0 || deck.total()<challenge_minimum) return false;
  *this=GameSession{};
  world_=world;
  seed_=seed;
  rng_state_=seed;
  for (int i=0;i<deck_template_count;++i) order_.insert(order_.end(),deck.counts[i],i);
  stock_=remaining_=int(order_.size())-1;
  for (int i=stock_;i>0;--i) std::swap(order_[i],order_[roll(i+1)]);
  const int center=order_[0];
  board_.push_back({{0,0},{tile_definition(center).edges,center}});
  cursor_={1,0};
  next_quest_draw_=4+roll(3);
  current_=draw_tile();
  next_=draw_tile();
  if (current_->is_river()) orient_river(*current_,board_,cursor_,0);
  return true;
}

DeckSnapshot GameSession::deck(bool unopened) const {
  DeckSnapshot deck;
  for (size_t i=unopened?draw_count_+1:0;i<order_.size();++i) ++deck.counts[order_[i]];
  return deck;
}

Tile GameSession::draw_fixed() {
  const int id=order_[draw_count_];
  Tile tile{tile_definition(id).edges,id};
  if (draw_count_<next_quest_draw_ || active_quest_count()>=max_active_quests) return tile;
  if (std::all_of(tile.edges.begin(),tile.edges.end(),[](char c){ return c=='G'; })) return tile;
  const auto regions=analyze_regions(board_);
  std::string targets;
  int limits[3]{};
  for (char terrain:std::string_view("FWV")) {
    if (std::find(tile.edges.begin(),tile.edges.end(),terrain)==tile.edges.end()) continue;
    int limit=1;
    for (const auto& region:regions.regions)
      if (region.terrain==terrain && region.open_edges) limit+=region.size;
    for (size_t i=draw_count_+1;i<order_.size();++i) {
      const auto& edges=tile_definition(order_[i]).edges;
      if (std::find(edges.begin(),edges.end(),terrain)!=edges.end()) ++limit;
    }
    if (limit>=4) {
      limits[targets.size()]=limit;
      targets+=terrain;
    }
  }
  if (targets.empty()) {
    next_quest_draw_=draw_count_+4+roll(3);
    return tile;
  }
  const int pick=roll(int(targets.size()));
  const char terrain=targets[pick];
  const auto kind=roll(10)<7?QuestKind::Minimum:QuestKind::Exact;
  const int goal=kind==QuestKind::Exact?4+roll(3):std::max(4,regions.max_size(terrain)+2+roll(3));
  tile.quest=Quest{kind,terrain,std::min(goal,limits[pick])};
  next_quest_draw_=draw_count_+4+roll(3);
  return tile;
}

Tile GameSession::draw_tile() {
  --stock_;
  ++draw_count_;
  if (world_) return draw_fixed();
  if (draw_count_ >= next_quest_draw_ && active_quest_count() < max_active_quests) {
    const QuestKind kind = roll(10) < 7 ? QuestKind::Minimum : QuestKind::Exact;
    const char target = "FWV"[roll(3)];
    const int target_size = kind == QuestKind::Exact ? 4 + roll(3)
        : std::max(4, analyze_regions(board_).max_size(target) + 2 + roll(3));
    if (stock_ >= target_size - 1) {
      next_quest_draw_ = draw_count_ + 4 + roll(3);
      reserved_count_ = std::max(reserved_count_, target_size - 1);
      const int index = weighted_template(std::string_view(&target, 1));
      return {tile_definition(index).edges, index, 0, Quest{kind, target, target_size}};
    }
  }
  int index;
  if (reserved_count_ > 0) {
    index = shared_reserve_template();
    --reserved_count_;
  } else index = weighted_template();
  return {tile_definition(index).edges, index, 0};
}

void GameSession::new_game(std::uint32_t seed, PlayerProfile profile) {
  *this = GameSession{};
  opening_ = achievements_.profile = profile;
  seed_ = seed;
  rng_state_ = seed;
  stock_ = remaining_ = initial_tile_stock;
  next_quest_draw_ = 4 + roll(3);
  board_ = {{{0, 0}, {tile_templates[0].edges, 0, 0}}};
  cursor_ = {1, 0};
  current_ = draw_tile();
  next_ = draw_tile();
}

void GameSession::move_cursor(int direction) {
  const HexCoord step = hex_neighbors[direction];
  const HexCoord next{cursor_.q + step.q, cursor_.r + step.r};
  for (const auto& placed : board_) {
    if (within_board_margin(next.q-placed.coord.q, next.r-placed.coord.r)) {
      cursor_ = next;
      if (current_ && current_->is_river()) orient_river(*current_, board_, cursor_, 0);
      return;
    }
  }
}

void GameSession::rotate(int steps) {
  if (!current_) return;
  if (current_->is_river()) orient_river(*current_, board_, cursor_, steps);
  else current_->rotation = (current_->rotation + steps + 6) % 6;
}

bool GameSession::can_place_at(HexCoord coord) const {
  for (const PlacedTile& placed : board_)
    if (placed.coord == coord) return false;
  for (const PlacedTile& placed : board_)
    for (HexCoord neighbor : hex_neighbors)
      if (HexCoord{placed.coord.q + neighbor.q, placed.coord.r + neighbor.r} == coord)
        return true;
  return false;
}

bool GameSession::can_place() const { return current_ && can_place_at(cursor_); }

TurnForecast GameSession::forecast() const {
  if (!can_place()) return {};
  auto result=evaluate_turn(board_, cursor_, *current_, historical_max_, completed_total());
  result.milestone=result.milestone_tiles>0;
  if (world_) {
    result.converted_points=30*(result.milestone_tiles+result.task_tiles);
    result.milestone_tiles=result.task_tiles=0;
    for (auto& q:result.quests) {
      q.points+=30*q.tiles;
      q.tiles=0;
    }
  }
  return result;
}

bool GameSession::place() {
  if (!can_place()) return false;
  const TurnForecast predicted = forecast();
  const HexCoord placed_at = cursor_;
  board_.push_back({placed_at, *current_});
  for (const QuestOutcome& outcome : predicted.quests) {
    Quest& quest = *board_[outcome.tile_index].tile.quest;
    quest.status = outcome.status;
    if (outcome.close_flag || outcome.merged_flag) quest.flag = false;
  }
  const RegionMap after = analyze_regions(board_);
  --remaining_;
  last_award_ = {predicted.placement.edge_points, predicted.placement.compact_points,
                 predicted.task_points, predicted.task_tiles,
                 predicted.growth_points, predicted.milestone_tiles,predicted.converted_points,predicted.milestone};
  for (char terrain : {'F', 'W', 'V'}) {
    const int slot = terrain == 'F' ? 0 : terrain == 'W' ? 1 : 2;
    historical_max_[slot] = std::max(historical_max_[slot], after.max_size(terrain));
  }
  completed_quests_ += predicted.completed_quests;
  completed_flags_ += predicted.completed_flags;
  for (const QuestOutcome& outcome : predicted.quests) {
    if (!outcome.new_completion ||
        board_[outcome.tile_index].tile.quest->flag ||
        outcome.tile_index >= board_.size()) continue;
    const Quest& quest = *board_[outcome.tile_index].tile.quest;
    const int id = after.region_for(outcome.tile_index, quest.terrain);
    if (id < 0 || after.regions[id].open_edges == 0) continue;
    bool flagged = false;
    for (std::size_t i = 0; i < board_.size(); ++i)
      if (board_[i].tile.quest && board_[i].tile.quest->flag &&
          board_[i].tile.quest->terrain == quest.terrain &&
          after.region_for(i, quest.terrain) == id) flagged = true;
    if (!flagged && roll(2) == 0) board_[outcome.tile_index].tile.quest->flag = true;
  }
  score_ += last_award_.total_points();
  stock_ += last_award_.bonus_tiles + last_award_.milestone_tiles;
  remaining_ += last_award_.bonus_tiles + last_award_.milestone_tiles;
  const auto first = discoveries().size();
  if (world_) achievements_.perfects+=last_award_.compact_points>0;
  else achievements_.record(after, predicted.completed_quests, last_award_.compact_points > 0);
  for (auto i=first; i<discoveries().size(); ++i) {
    const Landmark id = discoveries()[i];
    rewards_.push_back({definition(id).tile.edges, base_template_count + static_cast<int>(id)});
    ++remaining_;
  }

  if (!rewards_.empty()) {
    current_ = rewards_.front();
    rewards_.pop_front();
  } else {
    current_ = next_;
    next_.reset();
  }
  if (active_quest_count() == 0) reserved_count_ = 0;
  if (!current_ && stock_ > 0) current_ = draw_tile();
  if (!next_ && stock_ > 0) next_ = draw_tile();
  if (current_) {
    for (int direction : {5, 0, 1, 2, 3, 4}) {
      const HexCoord candidate{placed_at.q + hex_neighbors[direction].q,
                               placed_at.r + hex_neighbors[direction].r};
      if (can_place_at(candidate)) { cursor_ = candidate; break; }
    }
    if (current_->is_river()) orient_river(*current_, board_, cursor_, 0);
  }
  return true;
}
