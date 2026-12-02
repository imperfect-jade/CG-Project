#include "session.hpp"
#include "rules.hpp"

#include <array>

namespace {
constexpr std::array<HexCoord, 6> neighbors{{{0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}, {1, 0}}};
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
    if (placed.tile.quest && !placed.tile.quest->completed) ++count;
  if (current_ && current_->quest) ++count;
  if (next_ && next_->quest) ++count;
  return count;
}

int GameSession::shared_reserve_template() const {
  bool forest = false, water = false, village = false, ring = false;
  auto include = [&](const Quest& quest) {
    if (quest.completed) return;
    forest |= quest.terrain == 'F';
    water |= quest.terrain == 'W';
    village |= quest.terrain == 'V';
    ring |= quest.kind == QuestKind::Ring;
  };
  for (const PlacedTile& placed : board_)
    if (placed.tile.quest) include(*placed.tile.quest);
  if (current_ && current_->quest) include(*current_->quest);
  if (next_ && next_->quest) include(*next_->quest);
  if (forest && water) return 7;
  if (forest && village) return 8;
  if (water && village) return 9;
  if (forest) return ring ? 4 : 1;
  if (water) return ring ? 5 : 2;
  return ring ? 6 : 3;
}

Tile GameSession::draw_tile() {
  --stock_;
  ++draw_count_;
  if (draw_count_ % quest_draw_interval == 0 && stock_ >= regular_quest_reserve &&
      active_quest_count() < max_active_quests) {
    const bool ring_available = stock_ >= ring_quest_reserve;
    const int kind_roll = roll(ring_available ? 5 : 4);
    const QuestKind kind = kind_roll < 2 ? QuestKind::Connection
                           : kind_roll < 4 ? QuestKind::Layout : QuestKind::Ring;
    const char target = "FWV"[roll(3)];
    const LayoutShape shape = kind == QuestKind::Layout && roll(2) == 1
        ? LayoutShape::Triangle : LayoutShape::Line;
    const int mono_index = target == 'F' ? 1 : target == 'W' ? 2 : 3;
    const int index = kind == QuestKind::Ring ? mono_index : weighted_template(target);
    const int reserve = kind == QuestKind::Ring ? ring_quest_reserve : regular_quest_reserve;
    if (reserve > reserved_count_) reserved_count_ = reserve;
    return {templates[index], index, 0, Quest{kind, target, shape, false}};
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
  board_ = {{{0, 0}, {templates[0], 0, 0}}};
  cursor_ = {1, 0};
  current_ = draw_tile();
  next_ = draw_tile();
}

void GameSession::move_cursor(int direction) {
  cursor_.q += neighbors[direction].q;
  cursor_.r += neighbors[direction].r;
}

void GameSession::rotate(int steps) {
  if (current_) current_->rotation = (current_->rotation + steps + 6) % 6;
}

bool GameSession::can_place_at(HexCoord coord) const {
  for (const PlacedTile& placed : board_)
    if (placed.coord == coord) return false;
  for (const PlacedTile& placed : board_)
    for (HexCoord neighbor : neighbors)
      if (HexCoord{placed.coord.q + neighbor.q, placed.coord.r + neighbor.r} == coord)
        return true;
  return false;
}

bool GameSession::can_place() const { return current_ && can_place_at(cursor_); }

bool GameSession::place() {
  if (!can_place()) return false;
  const HexCoord placed_at = cursor_;
  const PlacementScore placement = score_placement(board_, placed_at, *current_);
  board_.push_back({placed_at, *current_});
  --remaining_;
  const QuestReward quest_reward = resolve_quests(board_);
  last_award_ = {placement.edge_points, placement.compact_points,
                 quest_reward.points, quest_reward.tiles};
  score_ += last_award_.total_points();
  stock_ += quest_reward.tiles;
  remaining_ += quest_reward.tiles;
  current_ = next_;
  next_.reset();
  if (active_quest_count() == 0) reserved_count_ = 0;
  if (!current_ && stock_ > 0) current_ = draw_tile();
  next_ = stock_ > 0 ? std::optional<Tile>(draw_tile()) : std::nullopt;
  if (current_) {
    for (int direction : {5, 0, 1, 2, 3, 4}) {
      const HexCoord candidate{placed_at.q + neighbors[direction].q,
                               placed_at.r + neighbors[direction].r};
      if (can_place_at(candidate)) { cursor_ = candidate; break; }
    }
  }
  return true;
}
