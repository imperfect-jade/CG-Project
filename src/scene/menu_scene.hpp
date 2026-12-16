#pragma once
#include "camera.hpp"
#include "terrain_mesh.hpp"

// The cottage is at the origin with the front door facing +Z.
struct MenuShot {
  Camera camera;
  float elevation;
  std::array<float, 3> duck;
  float facing;
};

enum class MenuLayer { Main, Door, Seed, Replace, Roof, Music, Materials, Controls, Pause };

struct MenuPose {
  Camera camera;
  float elevation, facing;
  float anchor_x, height, lean;
};

class MenuScene {
 public:
  MenuScene();
  MenuShot advance(int selection, float seconds, MenuLayer layer=MenuLayer::Main, int item=0, bool valley=false);
  float reveal(int row=0) const;
  float focus(int row) const;
  float swing() const;
  const MenuPose& pose() const { return pose_; }
  float opening() const { return open_*open_*(3-2*open_); }
  float progress() const { return progress_; }
  float lift(int i) const { return lift_[i]; }
  float leaf_time() const { return changed_ ? time_ : 2.f; }
  int direction() const { return direction_; }
 private:
  MenuShot start_, current_;
  std::array<float,4> lift_{1,0,0,0}, previous_lift_{};
  int direction_ = 1;
  bool changed_ = false;
  int selection_ = 0;
  float progress_ = 1, time_ = 0;
  MenuLayer layer_ = MenuLayer::Main;
  int item_ = 0;
  float page_time_ = 1, item_time_ = 1, open_ = 0;
  MenuPose pose_{}, previous_pose_{};
  float pan_time_=1;
  float cursor_ = 0, from_cursor_ = 0;
};

// The window and the real board share one timeline. No game state is advanced.
struct BoardEntrance {
  static constexpr float duration = 2.65f;
  static constexpr float through_window = 1.12f;
  float time = duration;
  bool active() const { return time < duration; }
  void advance(float seconds);
  void approach(MenuShot& shot, bool valley) const;
  float pane_radius() const;
  float rise() const;
  Camera board_camera(const Camera& destination) const;
  float hud() const;
};

TerrainMesh menu_ground();
