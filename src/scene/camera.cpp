#include "camera.hpp"
#include "game/session.hpp"
#include <limits>

#include <algorithm>
#include <cmath>

void Camera::pan(float right, float forward, float seconds, const std::vector<PlacedTile>& board) {
  if (right == 0 && forward == 0) return;
  constexpr float speed = 3.0f;
  const float s = std::sin(azimuth);
  const float c = std::cos(azimuth);
  const float x = target[0] + (right*c - forward*s)*speed*seconds;
  const float z = target[2] + (-right*s - forward*c)*speed*seconds;
  // An empty creative map has no placed-tile boundary.
  if (board.empty()) {
    target[0]=x;
    target[2]=z;
    return;
  }
  constexpr float spacing = 1.7320508f;
  const float r = z/1.5f, q = x/spacing - .5f*r;
  for (const auto& placed : board) {
    if (within_board_margin(q-placed.coord.q,r-placed.coord.r)) {
      target[0]=x;
      target[2]=z;
      return;
    }
  }

  // Outside the union: project onto its nearest edge in world space to slide along it.
  float nearest = std::numeric_limits<float>::max();
  for (const auto& placed : board) {
    const float cx=spacing*(placed.coord.q+.5f*placed.coord.r), cz=1.5f*placed.coord.r;
    for (int i=0;i<6;++i) {
      const auto a=hex_neighbors[i], b=hex_neighbors[(i+1)%6];
      const float ax=cx+spacing*board_margin*(a.q+.5f*a.r), az=cz+1.5f*board_margin*a.r;
      const float dx=spacing*board_margin*((b.q-a.q)+.5f*(b.r-a.r));
      const float dz=1.5f*board_margin*(b.r-a.r);
      const float t=std::clamp(((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz),0.f,1.f);
      const float px=ax+t*dx, pz=az+t*dz;
      const float squared=(x-px)*(x-px)+(z-pz)*(z-pz);
      if (squared < nearest) {
        nearest=squared;
        target[0]=px;
        target[2]=pz;
      }
    }
  }
}

void Camera::orbit(float radians) { azimuth += radians; }

void Camera::zoom(float steps) { distance = std::clamp(distance - steps * 0.5f, 3.0f, std::max(14.0f, distance)); }

void Camera::fit(const std::vector<PlacedTile>& board) {
  if (board.empty()) { *this = Camera{}; return; }
  constexpr float spacing = 1.7320508f;
  float min_x = std::numeric_limits<float>::max();
  float max_x = std::numeric_limits<float>::lowest();
  float min_z = std::numeric_limits<float>::max();
  float max_z = std::numeric_limits<float>::lowest();
  for (const auto& placed : board) {
    const float x = spacing * (placed.coord.q + .5f * placed.coord.r);
    const float z = 1.5f * placed.coord.r;
    min_x = std::min(min_x, x);
    max_x = std::max(max_x, x);
    min_z = std::min(min_z, z);
    max_z = std::max(max_z, z);
  }
  target = {(min_x + max_x) * .5f, 0.f, (min_z + max_z) * .5f};
  float radius = 1.0f;
  for (const auto& placed : board) {
    const float x = spacing * (placed.coord.q + .5f * placed.coord.r);
    const float z = 1.5f * placed.coord.r;
    radius = std::max(radius, std::hypot(x - target[0], z - target[2]) + 1.0f);
  }
  distance = std::clamp(radius * 2.2f + 1.5f, 4.0f, 60.0f);
}

std::array<float, 16> Camera::view_matrix(float elevation) const {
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
