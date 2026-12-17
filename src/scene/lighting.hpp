#pragma once
#include <algorithm>
#include <array>
#include <cmath>

struct Lighting {
  std::array<float, 3> direction{0.4f, 0.9f, 0.3f};
  std::array<float, 3> color{1.f, 1.f, 1.f};
  float intensity = 1.f;

  std::array<float, 3> normalized_direction() const {
    const float length = std::sqrt(direction[0] * direction[0] +
                                   direction[1] * direction[1] +
                                   direction[2] * direction[2]);
    if (length <= 1e-6f) return {0.f, 1.f, 0.f};
    return {direction[0] / length, direction[1] / length, direction[2] / length};
  }

};
