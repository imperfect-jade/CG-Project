#include "app/app_state.hpp"
#include "scene/hex_mesh.hpp"
#include "scene/camera.hpp"
#include "scene/menu_scene.hpp"
#include "game/session.hpp"
#include "app/hold_motion.hpp"

#include <cassert>
#include <chrono>
#include <cmath>

static void test_creative() {
  AppState app;
  const auto creative_saves=std::filesystem::temp_directory_path()/
      ("hexhaven-core-creative-"+std::to_string(
          std::chrono::steady_clock::now().time_since_epoch().count()));
  app.open_creative_saves(creative_saves);
  Camera camera;
  app.apply(Action::Right,{},&camera);
  app.apply(Action::Confirm,{},&camera);
  app.apply(Action::Confirm,{},&camera);
  Creative& e=app.editor;
  assert(app.screen==Screen::Editor && e.board.empty());
  e.open_library();
  assert(e.choices.size()==base_template_count);
  e.navigate(-1,0);
  assert(e.choices[e.focus]==20);
  e.navigate(0,-1);
  assert(e.focus==0);
  e.rotate(1);
  assert(e.category==5 && e.choices.empty());
  app.apply(Action::Confirm,{},&camera);
  assert(e.panel==BuildPanel::Library && e.board.empty());
  e.change_category(-2);
  for (int id:e.choices) {
    auto edges=tile_definition(id).edges;
    assert(std::find(edges.begin(),edges.end(),'W')!=edges.end());
  }
  e.navigate(-1,0);
  e.open_library();
  e.navigate(1,0);
  assert(e.panel==BuildPanel::Assign);
  app.apply(Action::Confirm,{},&camera);
  assert(e.slots[1]==20 && e.brush.template_index==20);
  e.rotate(-1);
  assert(e.brush.rotation==5);
  app.apply(Action::Confirm,{},&camera);
  assert(e.board.size()==1 && e.board.front().tile.rotation==5 && !e.board.front().tile.quest);
  app.apply(Action::Confirm,{},&camera);
  assert(e.board.size()==1 && e.panel==BuildPanel::Move);
  app.apply(Action::Back,{},&camera);
  for (int i=0;i<6;++i) app.move_creative_cursor(5);
  assert(e.place() && e.board.back().coord.q==6 && e.board.back().tile.rotation==5);
  e.rotate(1);
  assert(e.brush.rotation==5 && e.board.back().tile.rotation==0);
  assert(e.board.front().tile.rotation==5);
  e.open_library();
  e.open_library();
  e.navigate(1,0);
  e.back();
  e.back();
  assert(e.slot==1 && e.slots[1]==20);
  app.apply(Action::Back,{},&camera);
  assert(e.panel==BuildPanel::Leave);
  app.apply(Action::Back,{},&camera);
  assert(e.panel==BuildPanel::Map && e.board.size()==2);
  app.apply(Action::Back,{},&camera);
  app.apply(Action::Confirm,{},&camera);
  assert(app.screen==Screen::Creative && e.board.empty());
  PlayerProfile profile;
  profile.unlocked.set(static_cast<int>(Landmark::Watermill));
  app.apply(Action::Right,{},&camera);
  app.apply(Action::Confirm,profile,&camera);
  e.open_library();
  assert(e.choices.size()==base_template_count+1);
  e.change_category(-1);
  assert(e.choices.size()==1);
  e.confirm();
  assert(e.brush.template_index==base_template_count+static_cast<int>(Landmark::Watermill));
  assert(e.place());
  app.move_creative_cursor(0);
  assert(e.place() && e.board.back().tile.is_river());
  const auto path=std::filesystem::path("test-creative.slots");
  e.save_slots(path);
  assert(!e.save_error);
  Creative loaded;
  loaded.load_slots(path,profile);
  assert(loaded.slots==e.slots);
  std::filesystem::remove(path);
  std::filesystem::remove_all(creative_saves);
}

static void test_edit_history() {
  Creative e;
  e.start({});
  e.select_slot(3);
  e.rotate(1);
  assert(e.place());
  const HexCoord origin{}, neighbor{1,0}, destination{5,-2};
  e.cursor=neighbor;
  e.select_slot(1);
  assert(e.place());
  e.cursor=origin;
  e.confirm();
  e.rotate(1);
  e.cursor=neighbor;
  e.confirm();
  assert(e.panel==BuildPanel::Move && e.preview_board().size()==1);
  assert(e.board.size()==2 && e.board[0].coord==origin);
  e.back();
  assert(e.cursor==origin && e.board[0].tile.rotation==1);
  e.confirm();
  e.cursor=destination;
  e.rotate(1);
  const auto preview=e.preview_board();
  assert(preview.size()==2 && preview.back().coord==destination && preview.back().tile.rotation==2);
  e.confirm();
  assert(e.board[0].coord==destination && e.board[0].tile.rotation==2);
  e.undo();
  assert(e.cursor==origin && e.board[0].tile.rotation==1);
  e.redo();
  assert(e.cursor==destination && e.board[0].tile.rotation==2);
  e.open_tools();
  e.confirm();
  assert(e.brush.template_index==18 && e.brush.rotation==2 && e.board.size()==2);
  e.open_tools();
  e.navigate(0,-1);
  e.confirm();
  assert(e.panel==BuildPanel::ReplaceLibrary);
  e.navigate(1,0);
  e.confirm();
  assert(e.panel==BuildPanel::Replace && e.preview().template_index==19);
  e.rotate(-1);
  e.back();
  assert(e.board[0].tile.template_index==18 && e.brush.rotation==2);
  e.open_tools();
  e.navigate(0,-1);
  e.confirm();
  e.navigate(1,0);
  e.confirm();
  e.rotate(-1);
  e.confirm();
  assert(e.board[0].tile.template_index==19 && e.board[0].tile.rotation==1);
  e.open_tools();
  e.navigate(0,-1);
  e.navigate(0,-1);
  e.confirm();
  assert(e.board.size()==1 && e.board[0].coord==neighbor);
  e.open_tools();
  assert(e.tool==BuildTool::Undo);
  e.confirm();
  assert(e.board.size()==2 && e.board[0].tile.template_index==19);
  e.undo();
  assert(e.board[0].tile.template_index==18 && e.board[0].tile.rotation==2);
  e.redo();
  e.redo();
  assert(e.board.size()==1 && e.board[0].coord==neighbor);
  e.undo();
  e.confirm();
  e.confirm(); // Picking up and putting back without changes preserves redo.
  assert(e.enabled(BuildTool::Redo));
  e.rotate(1);
  assert(!e.enabled(BuildTool::Redo));
  e.start({});
  for (int i=0;i<25;++i) { e.cursor={i,0}; assert(e.place()); }
  for (int i=0;i<25;++i) e.undo();
  assert(e.board.size()==5 && !e.enabled(BuildTool::Undo));
  for (int i=0;i<25;++i) e.redo();
  assert(e.board.size()==25 && !e.enabled(BuildTool::Redo));
}

int main() {
  test_edit_history();
  test_creative();
  HoldMotion hold;
  hold.press();
  assert(hold.advance(false, 0.016f) == 1.0f);
  hold.press();
  assert(hold.advance(true, 0.016f) == 1.0f);
  assert(hold.advance(true, 0.10f) == 0.0f);
  assert(hold.advance(true, 0.20f) > 0.0f);
  assert(hold.advance(false, 0.016f) == 0.0f);
  assert(hold.advance(true, 0.016f) == 1.0f);

  Camera camera;
  const float start_z = camera.target[2];
  std::vector<PlacedTile> board{{{0,0},{}}};
  camera.pan(0.0f, 1.0f, 1.0f, board);
  assert(camera.target[2] < start_z);
  // Hold outward against the flat edge, then slide sideways and turn back.
  for (int i=0;i<100;++i) camera.pan(0,1,.05f,board);
  assert(std::fabs(camera.target[2]+3)<.001f);
  const float edge_x=camera.target[0];
  camera.pan(1,1,.05f,board);
  assert(camera.target[0]>edge_x && std::fabs(camera.target[2]+3)<.001f);
  camera.pan(0,-1,.05f,board);
  assert(camera.target[2]>-3);
  for (int q=1;q<=8;++q) board.push_back({{q,0},{}});
  for (int i=0;i<200;++i) camera.pan(1,0,.05f,board);
  assert(std::fabs(camera.target[0]-10*1.7320508f)<.001f);
  camera.orbit(1.0f);
  assert(camera.azimuth > 0.0f);
  camera.zoom(-100.0f);
  assert(camera.distance == 14.0f);
  camera.zoom(100.0f);
  assert(camera.distance == 3.0f);
  for (float value : camera.view_matrix()) assert(std::isfinite(value));

  MenuScene scene;
  const auto window = scene.advance(0,1.2f);
  assert(window.duck[1] > .08f && window.duck[1] < .12f);
  MenuScene signs;
  const auto door=signs.advance(0,.5f,MenuLayer::Door);
  assert(door.camera.target[0]<window.camera.target[0] && signs.reveal(2)==1);
  signs.advance(0,.08f,MenuLayer::Door,1);
  const float between=signs.focus(1);
  assert(between>0 && between<1);
  signs.advance(0,0,MenuLayer::Door,0);
  assert(signs.focus(1)==between);
  signs.advance(0,.2f,MenuLayer::Seed,7);
  assert(signs.reveal(0)>signs.reveal(1) && signs.focus(7)==1);
  const auto returned=signs.advance(0,.5f);
  assert(returned.camera.target==window.camera.target);
  for (auto layer : {MenuLayer::Door,MenuLayer::Roof}) {
    MenuScene submenu;
    const int selection=layer==MenuLayer::Door?0:2;
    submenu.advance(selection,1.2f,layer,0);
    const auto first=submenu.pose();
    assert(first.anchor_x<0);
    for (int item : {1,2,0}) {
      const auto before=submenu.pose();
      for (int frame=0;frame<8;++frame) {
        submenu.advance(selection,.05f,layer,item);
        const auto& pose=submenu.pose();
        assert(std::abs(pose.anchor_x-first.anchor_x)<.04f);
        assert(std::abs(pose.height-first.height)<.05f);
        assert(std::abs(pose.camera.azimuth-first.camera.azimuth)<.25f);
        assert(std::abs(pose.camera.distance-first.camera.distance)<.05f);
      }
      assert(submenu.pose().camera.azimuth!=before.camera.azimuth);
    }
  }
  MenuScene pause;
  pause.advance(0,.6f,MenuLayer::Pause,0);
  const auto fixed=pause.pose();
  assert(fixed.anchor_x<0);
  for (int item : {1,0}) {
    for (int frame=0;frame<10;++frame) {
      pause.advance(0,.05f,MenuLayer::Pause,item);
      assert(pause.opening()==1 && pause.pose().anchor_x==fixed.anchor_x);
      assert(pause.pose().height==fixed.height && pause.pose().lean==fixed.lean);
    }
    assert(pause.focus(item)==1);
  }
  const auto moving = scene.advance(1,.25f);
  const float lift=scene.lift(1);
  assert(lift>1 && scene.direction()==1 && scene.leaf_time()<1);
  const auto interrupted = scene.advance(2,0);
  assert(scene.lift(1)==lift && scene.lift(2)==0);
  assert(moving.camera.target == interrupted.camera.target);
  assert(moving.duck == interrupted.duck);
  const auto roof = scene.advance(2,1.2f);
  assert(roof.elevation < 0 && roof.duck[1] > .38f);
  const auto field = scene.advance(1,1.2f);
  assert(scene.direction()==-1 && std::abs(scene.lift(1)-1)<.001f);
  assert(field.duck[1] < .01f && field.camera.distance > window.camera.distance);
  const auto farewell = scene.advance(4,.35f);
  assert(farewell.camera.distance == field.camera.distance && farewell.facing != field.facing);
  const auto village = scene.advance(4,1.4f);
  assert(village.camera.distance > field.camera.distance && scene.progress()==1);
  // Keep the top of the duck on screen throughout the lawn-to-roof jump.
  scene.advance(1,1.5f);
  for (int i=0;i<60;++i) {
    const auto shot = scene.advance(2,1.f/60);
    const auto view = shot.camera.view_matrix(shot.elevation);
    const auto& p = shot.duck;
    const float top = view[1]*p[0]+view[5]*(p[1]+.06f)+view[9]*p[2]+view[13];
    const float z = view[2]*p[0]+view[6]*(p[1]+.06f)+view[10]*p[2]+view[14];
    assert(2.55f*top < -z);
  }
  MenuScene valley_menu;
  const auto sill=valley_menu.advance(0,2.f,MenuLayer::Main,0,true);
  assert(std::abs(sill.duck[0]-.067f)<.0001f);
  const auto ridge=valley_menu.advance(2,2.f,MenuLayer::Main,0,true);
  assert(std::abs(ridge.duck[1]-.371f)<.0001f);
  const auto ground = menu_ground();
  for (const auto& group : ground.indices)
    for (auto index : group) assert(index < ground.vertices.size());

  // Seven full-size hexagons share twelve internal edges. Only the
  // eighteen perimeter edges have side walls, even across different materials.
  assert(ground.indices[4].size()==7*18+18*6);
  double area = 0;
  for (int g=0; g<4; ++g) {
    const auto& indices = ground.indices[g];
    for (std::size_t i=0; i<indices.size(); i+=3) {
      const auto& a = ground.vertices[indices[i]].position;
      const auto& b = ground.vertices[indices[i+1]].position;
      const auto& c = ground.vertices[indices[i+2]].position;
      area += .5*((b[2]-a[2])*(c[0]-a[0])-(b[0]-a[0])*(c[2]-a[2]));
    }
  }
  assert(std::abs(area-7*1.5*std::sqrt(3.)*.525*.525)<.00001);

  BoardEntrance entrance;
  assert(!entrance.active() && entrance.hud()==1);
  entrance.time=0;
  assert(entrance.active() && entrance.pane_radius()==0 && entrance.hud()==0);
  auto shot=window;
  entrance.approach(shot,false);
  assert(shot.camera.target==window.camera.target);
  entrance.advance(1.f);
  entrance.approach(shot,false);
  assert(shot.camera.distance<.02f && entrance.pane_radius()>.01f && entrance.rise()==0);
  auto valley_shot=window;
  entrance.approach(valley_shot,true);
  assert(std::abs(valley_shot.camera.target[0]-.079f)<.0001f);
  assert(std::abs(valley_shot.camera.target[1]-.105f)<.0001f);
  const Camera destination;
  assert(entrance.board_camera(destination).distance<1);
  entrance.advance(1.3f);
  assert(entrance.rise()>.9f && entrance.hud()>0 && entrance.hud()<1);
  entrance.advance(.5f);
  assert(!entrance.active() && entrance.hud()==1);
  const auto landed=entrance.board_camera(destination);
  assert(std::abs(landed.distance-destination.distance)<.001f);
  assert(std::abs(landed.target[0]-destination.target[0])<.001f);

  const Mesh mesh = make_hex_prism(1.0f, 0.25f);
  assert(mesh.indices.size() == 72); // six top, six bottom, twelve side triangles
  assert(!mesh.vertices.empty());
  for (unsigned short index : mesh.indices) assert(index < mesh.vertices.size());
  for (const Vertex& vertex : mesh.vertices)
    for (float value : vertex.position) assert(std::isfinite(value));
  const Mesh terrain = make_terrain_hex({'G', 'G', 'G', 'F', 'F', 'F'}, 1.0f, 0.28f);
  assert(terrain.indices.size() == 72);
  for (unsigned short index : terrain.indices) assert(index < terrain.vertices.size());
  const auto green = terrain.vertices[terrain.indices[0]].color[1];
  const auto forest = terrain.vertices[terrain.indices[9]].color[1];
  assert(green != forest);

  AppState state;
  const auto creative_saves=std::filesystem::temp_directory_path()/
      ("hexhaven-core-nav-"+std::to_string(
          std::chrono::steady_clock::now().time_since_epoch().count()));
  state.open_creative_saves(creative_saves);
  Camera creative_camera;
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Normal);
  state.apply(Action::Back);
  assert(state.screen == Screen::Menu);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Creative);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Worlds);
  state.apply(Action::Confirm,{},&creative_camera);
  assert(state.screen == Screen::Editor && state.editor.cursor == HexCoord{});
  for (int step=0; step<8; ++step) state.move_creative_cursor(5);
  assert(state.editor.cursor.q == 8);
  state.editor.show_grid = false;
  state.apply(Action::Back);
  assert(state.screen == Screen::Worlds);
  state.apply(Action::Back);
  state.apply(Action::Left);
  state.apply(Action::Confirm,{},&creative_camera);
  assert(state.screen == Screen::Editor && state.editor.cursor == HexCoord{} && state.editor.show_grid);
  Camera empty_camera{};
  empty_camera.pan(1,0,1,{});
  assert(empty_camera.target[0]>3.f);
  state.apply(Action::Back);
  assert(state.screen == Screen::Creative);
  state.apply(Action::Back);
  assert(state.screen == Screen::Menu);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Settings);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Music);
  state.apply(Action::Back);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Materials);
  state.apply(Action::Back);
  assert(state.screen == Screen::Settings && state.settings_selection==1);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Controls);
  state.apply(Action::Back);
  state.apply(Action::Right);
  assert(!state.developer_mode && state.settings_selection==3);
  state.apply(Action::Confirm);
  assert(state.developer_mode && state.screen==Screen::Settings);
  state.apply(Action::Right);
  assert(state.settings_selection==0);
  state.apply(Action::Left);
  state.apply(Action::Confirm);
  assert(!state.developer_mode);
  assert(state.screen == Screen::Settings);
  state.apply(Action::Back);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Collection);
  state.move_collection(0,1);
  assert(state.collection_selection==6);
  state.move_collection(1,0);
  assert(state.collection_selection==7);
  state.move_collection(0,-1);
  assert(state.collection_selection==1);
  state.move_collection(-1,0);
  assert(state.collection_selection==0);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Collection);
  state.apply(Action::Back);
  assert(state.screen == Screen::Menu && state.selection == 3);
  state.apply(Action::Right);
  state.apply(Action::Confirm);
  assert(state.screen == Screen::Quit);
  state.apply(Action::Back);
  assert(state.screen == Screen::Quit);

  AppState wrap;
  wrap.apply(Action::Left);
  assert(wrap.selection == 4);
  wrap.apply(Action::Right);
  assert(wrap.selection == 0);
  std::filesystem::remove_all(creative_saves);
}
