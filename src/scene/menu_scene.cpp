#include "menu_scene.hpp"
#include <algorithm>
#include <cmath>

namespace {
// Aim, azimuth, distance, elevation, duck position and heading.
constexpr MenuShot shots[] = {
    {{{.051f,.125f,.145f}, .26f,.355f}, .09f, {.088f,.098f,.170f}, -1.88f},
    {{{.125f,.048f,.352f},-.46f,1.03f}, .68f, {.205f,.002f,.500f}, -.96f},
    {{{-.027f,.380f,.014f},-1.18f,.495f},-.125f, {-.005f,.392f,.073f}, -2.07f},
    {{{.012f,.110f,.220f}, .68f,1.32f}, .42f, {.380f,.002f,.400f}, -1.72f},
    {{{.000f,-.154f,.030f}, .14f,3.94f}, .67f, {.140f,.002f,.704f}, -1.22f},
};
constexpr float pi = 3.14159265f;
float ease(float t) { return t*t*(3-2*t); }
float mix(float a, float b, float t) { return a + (b-a)*t; }
float ramp(float time, float start, float end) {
  return ease(std::clamp((time-start)/(end-start),0.f,1.f));
}

// Each selection pairs a lens position with space for the suspended tickets.
MenuPose composition(MenuLayer layer, int item) {
  constexpr MenuPose door[]={
    {{{.029f,.130f,.149f}, .28f,.325f}, .09f,-2.41f,-.46f,.50f,.025f},
    {{{.019f,.121f,.145f}, .06f,.370f}, .15f,-2.78f,-.44f,.47f,.040f},
    {{{.025f,.126f,.151f}, .21f,.345f}, .10f,-2.53f,-.46f,.49f,.020f}
  };
  constexpr MenuPose roof[]={
    {{{-.038f,.381f,.009f},-1.28f,.410f},-.13f,-3.56f,-.46f,.48f,.025f},
    {{{-.043f,.374f,.014f},-1.16f,.445f},-.08f,-3.35f,-.44f,.46f,.040f},
    {{{-.049f,.382f,.007f},-1.06f,.426f},-.11f,-3.16f,-.46f,.49f,.020f}
  };
  constexpr MenuPose lawn[]={
    {{{.045f,.083f,.42f},-.40f,.84f},.52f,-1.17f,-.46f,.50f,.025f},
    {{{.053f,.080f,.43f},-.31f,.87f},.54f,-1.05f,-.45f,.49f,.030f}
  };
  switch (layer) {
    case MenuLayer::Lawn: return lawn[item];
    case MenuLayer::Door: return door[item];
    case MenuLayer::Roof: return roof[item];
    case MenuLayer::Seed: return {{{.021f,.123f,.153f},.12f,.310f},.07f,-2.76f,-.45f,.48f,.030f};
    case MenuLayer::Replace: return {{{.018f,.122f,.148f},.17f,.350f},.12f,-2.56f,-.45f,.48f,.030f};
    case MenuLayer::Music: return {{{-.066f,.388f,-.047f},-1.21f,.386f},-.10f,-3.46f,-.46f,.48f,.025f};
    case MenuLayer::Materials: return {{{-.072f,.379f,-.051f},-1.09f,.416f},-.06f,-3.24f,-.44f,.46f,.040f};
    case MenuLayer::Controls: return {{{-.076f,.387f,-.046f},-1.01f,.400f},-.08f,-3.09f,-.46f,.49f,.020f};
    case MenuLayer::Pause: return {{},0,0,-.40f,.48f,.04f};
    case MenuLayer::Main: return {};
  }
  return {};
}
}

MenuScene::MenuScene() : start_(shots[0]), current_(shots[0]) {}

float MenuScene::reveal(int row) const {
  return ramp(page_time_,.045f*row,.32f+.045f*row);
}

float MenuScene::focus(int row) const {
  return std::max(0.f,1.f-std::abs(cursor_-row));
}

float MenuScene::swing() const {
  return std::sin(21*item_time_)*std::exp(-7*item_time_);
}

MenuShot MenuScene::advance(int selection, float seconds, MenuLayer layer, int item, bool valley) {
  const bool new_pose=layer!=layer_ ||
      (item!=item_ && (layer==MenuLayer::Door || layer==MenuLayer::Roof || layer==MenuLayer::Lawn));
  if (new_pose && layer!=MenuLayer::Main) {
    previous_pose_=layer_==MenuLayer::Main ? composition(layer,item) : pose_;
    pan_time_=0;
  }
  if (layer!=layer_) {
    layer_=layer;
    page_time_=0;
    cursor_=static_cast<float>(item);
  }
  if (item!=item_ || page_time_==0) {
    item_=item;
    from_cursor_=cursor_;
    item_time_=0;
  }
  page_time_=std::min(1.f,page_time_+seconds);
  item_time_=std::min(1.f,item_time_+seconds);
  cursor_=mix(from_cursor_,static_cast<float>(item_),ramp(item_time_,0,.16f));
  open_=std::clamp(open_+(layer==MenuLayer::Main ? -3.f : 2.45f)*seconds,0.f,1.f);
  if (layer!=MenuLayer::Main) {
    pan_time_=std::min(1.f,pan_time_+seconds);
    const float pan=ramp(pan_time_,0,.34f);
    const auto end=composition(layer,item);
    const auto& from=previous_pose_;
    for (int i=0;i<3;++i)
      pose_.camera.target[i]=mix(from.camera.target[i],end.camera.target[i],pan);
    pose_.camera.azimuth=mix(from.camera.azimuth,end.camera.azimuth,pan);
    pose_.camera.distance=mix(from.camera.distance,end.camera.distance,pan);
    pose_.elevation=mix(from.elevation,end.elevation,pan);
    pose_.facing=mix(from.facing,end.facing,pan);
    pose_.anchor_x=mix(from.anchor_x,end.anchor_x,pan);
    pose_.height=mix(from.height,end.height,pan);
    pose_.lean=mix(from.lean,end.lean,pan);
  }
  if (selection != selection_) {
    start_ = current_;
    direction_ = (selection_-selection+5)%5==1 ? -1 : 1;
    changed_ = true;
    previous_lift_ = lift_;
    selection_ = selection;
    progress_ = time_ = 0;
  }
  time_ += seconds;
  if (changed_) {
    const float press = ramp(time_,0,.22f);
    for (int i=0;i<5;++i) {
      lift_[i]=mix(previous_lift_[i],i==selection ? 1.f : 0.f,press);
      if (i==selection) lift_[i]+=.18f*std::sin(pi*ramp(time_,.10f,.34f));
    }
  }
  auto end = shots[selection];
  // Interpolate to the actual sill and ridge of the rose cottage.
  if (valley && selection==0) end.duck={.067f,.085f,.173f};
  if (valley && selection==2) end.duck[1]=.371f;
  // Give the farewell a close-up before pulling back to the full village.
  const float pause = selection == 4 ? .46f : 0;
  const float duration = start_.camera.distance > 2 || selection == 4 ? 1.15f : .84f;
  progress_ = std::clamp((time_-pause)/duration,0.f,1.f);
  const float t = ease(progress_);
  auto& cam = current_.camera;
  const auto& from = start_.camera;
  cam.azimuth = mix(from.azimuth,end.camera.azimuth,t);
  cam.distance = from.distance*std::pow(end.camera.distance/from.distance,t)
                 + .06f*std::sin(pi*t);
  current_.elevation = mix(start_.elevation,end.elevation,t);
  const bool roof = start_.duck[1] > .18f || selection == 2;
  const float u = ease(std::min(1.f,progress_/.92f));
  for (int i=0;i<3;++i) {
    cam.target[i] = mix(from.target[i],end.camera.target[i],t);
    current_.duck[i] = mix(start_.duck[i],end.duck[i],u);
  }
  // Cross the eaves above the ridge. On the lawn, land early and waddle.
  if (roof) {
    const float arc = std::sin(pi*u);
    current_.duck[1] += std::max(0.f,.49f-current_.duck[1])*arc;
    current_.duck[2] += .10f*arc;
    // Tilt with the jump so the duck stays in frame above the eaves.
    cam.target[1] = mix(cam.target[1],current_.duck[1],.69f*arc);
    cam.target[2] = mix(cam.target[2],current_.duck[2],.39f*arc);
  } else if (selection == 1 || selection == 4) {
    const float hop = std::min(1.f,u*2);
    current_.duck[1] = mix(start_.duck[1],end.duck[1],hop) +
        .045f*std::sin(pi*hop) + .014f*std::abs(std::sin(5*pi*u));
  } else {
    current_.duck[1] += .038f*std::sin(pi*u);
  }
  current_.facing = mix(start_.facing,end.facing,u);
  if (selection==4) {
    const float turn=ease(std::min(1.f,time_/.34f));
    const float look=from.azimuth-pi/2;
    current_.facing = mix(mix(start_.facing,look,turn),end.facing,u);
    current_.duck[1] += .018f*std::sin(pi*turn);
  }
  if (selection==0) {
    current_.duck[1] -= .023f*(1-ease(std::clamp((time_-.62f)/.4f,0.f,1.f)))*u;
    current_.facing += .27f*std::sin(time_*3)*u;
  }
  MenuShot framed=current_;
  if (open_>0 && (selection==0 || selection==1 || selection==2)) {
    const float weight=opening();
    const Camera& close=pose_.camera;
    auto& camera=framed.camera;
    for (int i=0;i<3;++i) camera.target[i]=mix(camera.target[i],close.target[i],weight);
    camera.distance=mix(camera.distance,close.distance,weight);
    camera.azimuth=mix(camera.azimuth,close.azimuth,weight);
    framed.elevation=mix(framed.elevation,pose_.elevation,weight);
    framed.facing=mix(framed.facing,pose_.facing,weight);
    framed.duck[1]+=.009f*weight*std::max(0.f,swing());
  }
  return framed;
}

void BoardEntrance::advance(float seconds) {
  time=std::min(duration,time+seconds);
}

void BoardEntrance::approach(MenuShot& shot, bool valley) const {
  // Lower right pane, authored by build_valley.py and generate_cozy_sample.py.
  const auto glass = valley ? std::array<float,3>{.079f,.105f,.151f}
                            : std::array<float,3>{.100f,.118f,.148f};
  const float align=ramp(time,0,.48f);
  const float zoom=ramp(time,0,through_window);
  auto& camera=shot.camera;
  for (int i=0;i<3;++i) camera.target[i]=mix(camera.target[i],glass[i],align);
  camera.azimuth*=1-align;
  shot.elevation*=1-align;
  camera.distance*=std::pow(.012f/camera.distance,zoom);
  const float hop=ramp(time,0,.43f);
  shot.duck[0]-=.15f*hop;
  shot.duck[1]+=.04f*std::sin(pi*hop)-.098f*hop;
  shot.duck[2]+=.12f*hop;
  shot.facing=mix(shot.facing,-3.14f,hop);
}

float BoardEntrance::pane_radius() const {
  return .0105f*ramp(time,.48f,.62f);
}

float BoardEntrance::rise() const { return ramp(time,1.02f,2.38f); }

Camera BoardEntrance::board_camera(const Camera& destination) const {
  const float t=rise();
  Camera camera=destination;
  const std::array<float,3> field{-.22f,.19f,mix(.22f,-.16f,ramp(time,.53f,1.69f))};
  for (int i=0;i<3;++i) camera.target[i]=mix(field[i],destination.target[i],t);
  camera.azimuth=mix(-.08f,destination.azimuth,t);
  camera.distance=.66f*std::pow(destination.distance/.66f,t);
  return camera;
}

float BoardEntrance::hud() const { return ramp(time,2.12f,duration); }

TerrainMesh menu_ground() {
  TerrainMesh ground;
  struct Cell { int q, r; char surface; };
  constexpr Cell cells[] = {{0,0,'V'}, {-1,0,'G'}, {1,0,'V'}, {0,-1,'F'},
                            {1,-1,'G'}, {-1,1,'G'}, {0,1,'G'}};
  // Use the same pitch and shared-edge visibility as the playing board.
  std::vector<PlacedTile> village;
  for (auto cell : cells) {
    Tile tile;
    tile.edges.fill(cell.surface);
    village.push_back({{cell.q,cell.r},tile});
  }
  for (const auto& piece : village) {
    const auto contacts = score_placement(village,piece.coord,piece.tile);
    const auto mesh = make_textured_tile(piece.tile,1.f,.24f,contacts);
    append_world_tile(ground,mesh,piece.coord.q,piece.coord.r,0);
  }
  for (auto& v : ground.vertices) {
    v.position[0] *= .525f;
    v.position[1] = (v.position[1]-.12f)*.525f;
    v.position[2] *= .525f;
  }
  return ground;
}
