#include "camera.hpp"

#include <algorithm>
#include <cmath>

namespace {
constexpr float elevation = 0.60f;
}

void Camera::pan(float right, float forward, float seconds) {
  constexpr float speed = 3.0f;
  const float s = std::sin(azimuth);
  const float c = std::cos(azimuth);
  target[0] += (right * c - forward * s) * speed * seconds;
  target[2] += (-right * s - forward * c) * speed * seconds;
}

void Camera::orbit(float radians) { azimuth += radians; }

void Camera::zoom(float steps) { distance = std::clamp(distance - steps * 0.5f, 3.0f, 14.0f); }

std::array<float, 16> Camera::view_matrix() const {
  const float s = std::sin(azimuth);
  const float c = std::cos(azimuth);
  const float se = std::sin(elevation);
  const float ce = std::cos(elevation);
  // Camera axes are columns of the inverse world transform.
  const float rx = c, rz = -s;
  const float ux = -s * se, uy = ce, uz = -c * se;
  const float fx = s * ce, fy = se, fz = c * ce;
  return {rx, ux, fx, 0,
          0, uy, fy, 0,
          rz, uz, fz, 0,
          -(rx * target[0] + rz * target[2]),
          -(ux * target[0] + uy * target[1] + uz * target[2]),
          -(fx * target[0] + fy * target[1] + fz * target[2]) - distance, 1};
}
