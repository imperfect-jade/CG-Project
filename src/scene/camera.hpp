#pragma once
#include <array>

struct Camera {
  std::array<float, 3> target{0.85f, 0.0f, 0.0f};
  float azimuth = 0.0f;
  float distance = 7.5f;

  void pan(float right, float forward, float seconds);
  void orbit(float radians);
  void zoom(float steps);
  std::array<float, 16> view_matrix() const;
};
