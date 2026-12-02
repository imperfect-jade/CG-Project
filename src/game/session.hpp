#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

constexpr int normal_rules_version = 1;

struct HexCoord {
  int q = 0;
  int r = 0;
  bool operator==(const HexCoord& other) const { return q == other.q && r == other.r; }
};

struct Tile {
  std::array<char, 6> edges{};
  int template_index = 0;
  int rotation = 0;
};

struct PlacedTile {
  HexCoord coord;
  Tile tile;
};

class GameSession {
 public:
  void new_game(std::uint32_t seed);
  std::uint32_t seed() const { return seed_; }
  int draw_count() const { return draw_count_; }
  int stock() const { return stock_; }
  int remaining() const { return remaining_; }
  const std::vector<PlacedTile>& board() const { return board_; }
  const std::optional<Tile>& current() const { return current_; }
  const std::optional<Tile>& next() const { return next_; }
  HexCoord cursor() const { return cursor_; }

  void move_cursor(int direction);
  void rotate(int steps);
  bool can_place() const;
  bool place();

 private:
  std::uint64_t next_random();
  Tile draw_tile();
  bool can_place_at(HexCoord coord) const;

  std::uint32_t seed_ = 0;
  std::uint64_t rng_state_ = 0;
  int draw_count_ = 0;
  int stock_ = 0;
  int remaining_ = 0;
  std::vector<PlacedTile> board_;
  std::optional<Tile> current_;
  std::optional<Tile> next_;
  HexCoord cursor_{};
};
