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

  std::array<float, 3> shade(const std::array<float, 3>& normal) const {
    const auto direction_unit = normalized_direction();
    const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] +
                                   normal[2] * normal[2]);
    const float n[3] = {length > 1e-6f ? normal[0] / length : 0.f,
                        length > 1e-6f ? normal[1] / length : 1.f,
                        length > 1e-6f ? normal[2] / length : 0.f};
    const float facing = std::max(0.f, n[0] * direction_unit[0] +
                                       n[1] * direction_unit[1] +
                                       n[2] * direction_unit[2]);
    const float amount = (0.5f + 0.5f * facing) * intensity;
    return {color[0] * amount, color[1] * amount, color[2] * amount};
  }
};

inline constexpr std::array<std::array<float, 3>, 4> light_color_presets{{
    {{1.f, 1.f, 1.f}},
    {{1.f, .90f, .74f}},
    {{.78f, .88f, 1.f}},
    {{.86f, 1.f, .82f}},
}};
