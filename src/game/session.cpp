#include "session.hpp"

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

Tile GameSession::draw_tile() {
  constexpr std::uint64_t bound = 100;
  constexpr std::uint64_t threshold = (0ULL - bound) % bound;
  std::uint64_t random;
  do { random = next_random(); } while (random < threshold);
  const int roll = static_cast<int>(random % bound);
  int cumulative = 0;
  for (int i = 0; i < static_cast<int>(templates.size()) - 1; ++i) {
    cumulative += weights[i];
    if (roll < cumulative) {
      --stock_;
      ++draw_count_;
      return {templates[i], i, 0};
    }
  }
  --stock_;
  ++draw_count_;
  return {templates.back(), static_cast<int>(templates.size()) - 1, 0};
}

void GameSession::new_game(std::uint32_t seed) {
  seed_ = seed;
  rng_state_ = seed;
  draw_count_ = 0;
  stock_ = 20;
  remaining_ = 20;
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
  board_.push_back({placed_at, *current_});
  --remaining_;
  current_ = next_;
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
