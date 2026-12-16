#pragma once
#include "game/session.hpp"

#include <array>
#include <vector>

constexpr int deck_snapshot_version = 1;
constexpr int deck_template_count = base_template_count + landmarks.size();

// Fixed deck for a Normal custom-map challenge. Only tile template identities
// (including landmark instances) survive; layout, rotation and scene objects do not.
struct DeckSnapshot {
  std::array<int, deck_template_count> counts{};

  int total() const {
    int sum = 0;
    for (int count : counts) sum += count;
    return sum;
  }
  bool empty() const { return total() == 0; }
  bool playable() const { return !empty(); }
  bool operator==(const DeckSnapshot& other) const { return counts == other.counts; }
  bool operator!=(const DeckSnapshot& other) const { return !(*this == other); }
};

DeckSnapshot build_deck_snapshot(const std::vector<PlacedTile>& board);
