#include "session.hpp"
#include "rules.hpp"

#include <array>
#include <algorithm>

namespace {
constexpr std::array<std::array<char, 6>, 12> templates{{
    {{'G','G','G','G','G','G'}}, {{'F','F','F','F','F','F'}},
    {{'W','W','W','W','W','W'}}, {{'V','V','V','V','V','V'}},
    {{'G','G','G','F','F','F'}}, {{'G','G','G','W','W','W'}},
    {{'G','G','G','V','V','V'}}, {{'F','F','F','W','W','W'}},
    {{'F','F','F','V','V','V'}}, {{'W','W','W','V','V','V'}},
    {{'G','G','F','F','V','V'}}, {{'G','G','W','W','V','V'}}
}};
constexpr std::array<int, 12> weights{{10, 6, 6, 6, 12, 12, 12, 8, 8, 8, 6, 6}};
}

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

int GameSession::weighted_template(char required) {
  int total = 0;
  for (int i = 0; i < static_cast<int>(templates.size()); ++i) {
    bool contains = required == '\0';
    for (char edge : templates[i])
      if (edge == required) contains = true;
    if (contains) total += weights[i];
  }
  const int choice = roll(total);
  int cumulative = 0;
  for (int i = 0; i < static_cast<int>(templates.size()) - 1; ++i) {
    bool contains = required == '\0';
    for (char edge : templates[i])
      if (edge == required) contains = true;
    if (contains) cumulative += weights[i];
    if (choice < cumulative) return i;
  }
  return static_cast<int>(templates.size()) - 1;
}

int GameSession::active_quest_count() const {
  int count = 0;
  for (const PlacedTile& placed : board_)
    if (placed.tile.quest && placed.tile.quest->status == QuestStatus::Active) ++count;
  if (current_ && current_->quest && current_->quest->status == QuestStatus::Active) ++count;
  if (next_ && next_->quest && next_->quest->status == QuestStatus::Active) ++count;
  return count;
}

int GameSession::shared_reserve_template() const {
  bool forest = false, water = false, village = false;
  auto include = [&](const Quest& quest) {
    if (quest.status != QuestStatus::Active) return;
    forest |= quest.terrain == 'F';
    water |= quest.terrain == 'W';
    village |= quest.terrain == 'V';
  };
  for (const PlacedTile& placed : board_)
    if (placed.tile.quest) include(*placed.tile.quest);
  if (current_ && current_->quest) include(*current_->quest);
  if (next_ && next_->quest) include(*next_->quest);
  if (forest && water) return 7;
  if (forest && village) return 8;
  if (water && village) return 9;
  if (forest) return 1;
  if (water) return 2;
  return 3;
}

Tile GameSession::draw_tile() {
  --stock_;
  ++draw_count_;
  if (draw_count_ >= next_quest_draw_ && active_quest_count() < max_active_quests) {
    const QuestKind kind = roll(10) < 7 ? QuestKind::Minimum : QuestKind::Exact;
    const char target = "FWV"[roll(3)];
    const int target_size = kind == QuestKind::Exact ? 4 + roll(3)
        : std::max(4, analyze_regions(board_).max_size(target) + 2 + roll(3));
    if (stock_ >= target_size - 1) {
      next_quest_draw_ = draw_count_ + 4 + roll(3);
      reserved_count_ = std::max(reserved_count_, target_size - 1);
      const int index = weighted_template(target);
      return {templates[index], index, 0, Quest{kind, target, target_size}};
    }
  }
  int index;
  if (reserved_count_ > 0) {
    index = shared_reserve_template();
    --reserved_count_;
  } else index = weighted_template();
  return {templates[index], index, 0};
}

void GameSession::new_game(std::uint32_t seed) {
  seed_ = seed;
  rng_state_ = seed;
  draw_count_ = 0;
  stock_ = initial_tile_stock;
  remaining_ = initial_tile_stock;
  score_ = 0;
  last_award_ = {};
  highlight_tasks_ = false;
  reserved_count_ = 0;
  completed_quests_ = completed_flags_ = 0;
  historical_max_ = {};
  next_quest_draw_ = 4 + roll(3);
  board_ = {{{0, 0}, {templates[0], 0, 0}}};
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
      return;
    }
  }
}

void GameSession::rotate(int steps) {
  if (current_) current_->rotation = (current_->rotation + steps + 6) % 6;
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
  return can_place() ? evaluate_turn(board_, cursor_, *current_, historical_max_, completed_total())
                     : TurnForecast{};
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
                 predicted.growth_points, predicted.milestone_tiles};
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
  current_ = next_;
  next_.reset();
  if (active_quest_count() == 0) reserved_count_ = 0;
  if (!current_ && stock_ > 0) current_ = draw_tile();
  next_ = stock_ > 0 ? std::optional<Tile>(draw_tile()) : std::nullopt;
  if (current_) {
    for (int direction : {5, 0, 1, 2, 3, 4}) {
      const HexCoord candidate{placed_at.q + hex_neighbors[direction].q,
                               placed_at.r + hex_neighbors[direction].r};
      if (can_place_at(candidate)) { cursor_ = candidate; break; }
    }
  }
  return true;
}
