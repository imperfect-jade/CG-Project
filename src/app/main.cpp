#include "app_state.hpp"
#include "audio/music.hpp"
#include "normal_flow.hpp"
#include "hold_motion.hpp"
#include "reward_rumble.hpp"
#include "render/renderer.hpp"
#include "scene/camera.hpp"
#include "io/image_png.hpp"
#include "io/obj_scene.hpp"
#include <SDL.h>
#include "render/gles.hpp"
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <random>
#include <string>

namespace {
int stick_direction(float sx, float sy, float azimuth) {
  const float c = std::cos(azimuth), s = std::sin(azimuth);
  const float dx = sx * c - sy * s, dz = -sx * s - sy * c;
  float best = -2.0f;
  int direction = 0;
  for (int i = 0; i < 6; ++i) {
    const float x = 1.7320508f * (hex_neighbors[i].q + hex_neighbors[i].r * 0.5f);
    const float z = 1.5f * hex_neighbors[i].r;
    const float dot = (x * dx + z * dz) / std::sqrt(x * x + z * z);
    if (dot > best) { best = dot; direction = i; }
  }
  return direction;
}
}

int main(int argc, char** argv) {
  const bool smoke = argc > 1 && std::strcmp(argv[1], "--smoke") == 0;
  bool tour = argc > 1 && std::strcmp(argv[1], "--menu-demo") == 0;
  float tour_time = 0;
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
    std::cerr << "SDL init: " << SDL_GetError() << '\n'; return 1;
  }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  SDL_Window* window = SDL_CreateWindow("Hexhaven", SDL_WINDOWPOS_CENTERED,
      SDL_WINDOWPOS_CENTERED, 1024, 768, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN
#ifndef _WIN32
      | SDL_WINDOW_FULLSCREEN_DESKTOP
#endif
  );
  if (!window) { std::cerr << "Window: " << SDL_GetError() << '\n'; SDL_Quit(); return 1; }
  SDL_GLContext context = SDL_GL_CreateContext(window);
  if (!context) {
    std::cerr << "GLES context: " << SDL_GetError() << '\n';
    SDL_DestroyWindow(window); SDL_Quit(); return 1;
  }
  SDL_GL_SetSwapInterval(1);
  using GetString = const GLubyte* (*)(GLenum);
  const auto get_string = reinterpret_cast<GetString>(SDL_GL_GetProcAddress("glGetString"));
  using GetError = GLenum (*)();
  const auto get_error = reinterpret_cast<GetError>(SDL_GL_GetProcAddress("glGetError"));
  std::cout << "SDL video: " << SDL_GetCurrentVideoDriver() << '\n';
  if (get_string) {
    std::cout << "GL vendor: " << get_string(GL_VENDOR) << '\n';
    std::cout << "GL renderer: " << get_string(GL_RENDERER) << '\n';
    std::cout << "GL version: " << get_string(GL_VERSION) << '\n';
  }
  char* base = SDL_GetBasePath();
  const std::string assets = std::string(base ? base : "./") + "assets";
  SDL_free(base);
  Renderer renderer;
  std::string error;
  if (!renderer.init(assets, error)) {
    std::cerr << "Renderer: " << error << '\n';
    SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit(); return 1;
  }
  SDL_GameController* controller = nullptr;
  for (int i = 0; i < SDL_NumJoysticks(); ++i)
    if (SDL_IsGameController(i)) { controller = SDL_GameControllerOpen(i); break; }
  // TRIMUI's mali SDL reports its physical A/B and X/Y in opposite order.
  const bool trimui_buttons = std::strcmp(SDL_GetCurrentVideoDriver(), "mali") == 0;
  RewardRumble rumble(trimui_buttons, controller);
  Music music;
  music.init(std::filesystem::u8path(assets));
  AppState state;
  auto& flow=state.normal;
  const auto root=std::filesystem::u8path(assets).parent_path();
  std::filesystem::path smoke_creative;
  if (!smoke) {
    flow.open_profile(root/"player.profile");
    flow.open_saves(root/"saves"/"normal");
    state.open_creative_saves(root/"saves"/"creative");
  } else {
    smoke_creative=std::filesystem::temp_directory_path()/
        ("hexhaven-smoke-creative-"+std::to_string(SDL_GetPerformanceCounter()));
    if (!std::filesystem::create_directory(smoke_creative)) return 1;
    state.open_creative_saves(smoke_creative);
  }
  const auto slots_path=root/"creative.slots";
  if (!smoke) state.editor.load_slots(slots_path,flow.profile());
  const auto output_root = smoke ? smoke_creative : root;
  BoardEntrance entrance;
  Tutorial tutorial(output_root/"tutorial.txt");
  auto hint_visible=[&] {
    if (state.screen==Screen::Editor)
      return !state.read_only && !state.editor.photo_mode && state.editor.panel==BuildPanel::Map;
    return state.screen==Screen::Normal && flow.page()==NormalPage::Playing &&
           !flow.game()->world() && !flow.deck_open() && !entrance.active() && !flow.notice();
  };
  const auto screenshot_folder = output_root/"screenshots";
  const auto export_folder = output_root/"exports";
  bool pending_screenshot = false;
  Camera camera;
  std::array<HoldMotion, 4> camera_holds;
  float cursor_repeat = 0.0f;
  float award_time = 0.0f;
  bool cursor_held = false;
  auto enter_normal = [&] {
    flow.enter(); camera = {}; camera_holds = {}; cursor_held = false; award_time = 0.0f;
  };
  auto center_editor = [&] {
    const auto cell = state.editor.cursor;
    camera.target = {1.7320508f*(cell.q+.5f*cell.r),0,1.5f*cell.r};
  };
  auto back = [&] {
    if (state.screen != Screen::Normal) {
      const auto previous=state.editor.cursor;
      state.apply(Action::Back,flow.profile(),&camera);
      if (state.screen==Screen::Editor && !(previous==state.editor.cursor)) center_editor();
      return;
    }
    if (flow.page() == NormalPage::Entry) state.apply(Action::Back,{},&camera);
    else flow.back(camera);
    camera_holds = {};
    cursor_held = false;
  };
  auto place = [&] {
    const auto previous = flow.game()->discoveries().size();
    if (!flow.place(camera)) return;
    if (!flow.game()->world()) tutorial.placed();
    award_time = 1.0f;
    if (flow.game()->last_award().is_major_reward() || flow.game()->discoveries().size()!=previous) rumble.pulse();
  };
  bool confirmed=false;
  auto confirm = [&] {
    confirmed=true;
    if (state.screen == Screen::Music) {
      if (state.music_row == 0) music.toggle();
      else if (state.music_row == 1) music.toggle_repeat();
      else music.select_track(state.music_row-2);
      return;
    }
    if (state.screen == Screen::Materials) { renderer.choose_material(); return; }
    if (state.screen != Screen::Normal) {
      const Screen before = state.screen;
      const auto previous=state.editor.cursor;
      const auto blocks=state.editor.board.size();
      const bool selecting=state.editor.browsing();
      const bool assigning=before==Screen::Editor &&
          state.editor.panel==BuildPanel::Assign;
      state.apply(Action::Confirm,flow.profile(),&camera);
      if (before==Screen::Editor && state.screen==Screen::Editor) {
        if (state.editor.board.size()>blocks) tutorial.placed();
        if (selecting && state.editor.panel==BuildPanel::Map) tutorial.advance(Tutorial::Library);
      }
      if (before==Screen::Editor && state.screen==Screen::Editor && !(previous==state.editor.cursor))
        center_editor();
      if (assigning && !smoke) state.editor.save_slots(slots_path);
      if (before!=Screen::Editor && state.screen==Screen::Editor) {
        tutorial.begin(true,state.current_world_path.empty());
        camera_holds = {};
        cursor_held = false;
      }
      if (state.screen == Screen::Materials) renderer.enter_materials();
      if (before != Screen::Normal && state.screen == Screen::Normal) enter_normal();
      return;
    }
    if (flow.deck_open()) return;
    const bool fresh=flow.page()==NormalPage::NewGame || flow.page()==NormalPage::SeedEntry;
    const bool choosing=flow.choosing_game() || flow.page()==NormalPage::Finished;
    auto random_seed=[] { return std::random_device{}()%100000000U; };
    if (flow.page()==NormalPage::Maps) {
      if (!state.worlds.empty()) flow.choose_map(state.worlds[flow.map_index()]);
    } else if (flow.page()==NormalPage::Entry || flow.page()==NormalPage::NewGame || flow.page()==NormalPage::Detail) {
      flow.entry_confirm(flow.page()!=NormalPage::Entry && flow.option()==0 ? random_seed():0);
    } else if (flow.page()==NormalPage::Saves) {
      flow.confirm_save();
    } else if (flow.page() == NormalPage::SeedEntry) {
      flow.seed_confirm();
    } else if (flow.page() == NormalPage::Playing) {
      place();
    }
    else if (flow.page() == NormalPage::Paused) {
      if (flow.pause_confirm()) state.apply(Action::Back,{},&camera);
    } else if (flow.page()==NormalPage::Finished) flow.finish_confirm(flow.option()==1?random_seed():0);
    if (choosing && flow.viewing()) {
      tutorial.begin(false,fresh && !flow.game()->world());
      camera=flow.camera();
      award_time=0;
      entrance.time=0;
    }
  };
  auto rotate = [&](int step) {
    if (hint_visible()) tutorial.advance(Tutorial::Rotate);
    if (state.screen==Screen::Editor) state.editor.rotate(step);
    else if (state.screen==Screen::Normal && flow.page()==NormalPage::Playing) flow.game()->rotate(step);
  };
  auto library = [&] {
    if (state.screen==Screen::Editor) state.editor.open_library();
    else if (state.screen==Screen::Worlds) state.request_world_manage();
    else if (state.screen==Screen::Normal) {
      if (flow.page()==NormalPage::Saves) flow.request_delete();
      else flow.toggle_deck();
    }
  };
  auto toggle_overlay = [&] {
    if (state.screen==Screen::Worlds && state.world_prompt==WorldPrompt::None && state.worlds_selection>0) {
      state.screen=Screen::Normal;
      state.selection=0;
      enter_normal();
      flow.maps(state.worlds_selection-1);
      flow.choose_map(state.worlds[flow.map_index()]);
    } else if (state.screen==Screen::Editor) {
      state.editor.open_tools();
      if (state.editor.panel==BuildPanel::Tools) tutorial.advance(Tutorial::Tools);
    } else if (state.screen == Screen::Normal && flow.page() == NormalPage::Playing)
      flow.game()->toggle_task_highlight();
  };
  auto direction_key = [&](int horizontal, int vertical) {
    if (state.screen==Screen::Editor && !state.editor.can_move_cursor()) {
      state.editor.navigate(horizontal,vertical);
      return;
    }
    if (state.screen == Screen::Editor ||
        (state.screen == Screen::Normal && flow.viewing())) {
      if (vertical > 0) camera_holds[0].press();
      if (vertical < 0) camera_holds[1].press();
      if (horizontal < 0) camera_holds[2].press();
      if (horizontal > 0) camera_holds[3].press();
      return;
    }
    if (state.screen == Screen::Collection) {
      state.move_collection(horizontal,vertical);
      return;
    }
    if (state.screen == Screen::Music) {
      const int rows = music.count()+2;
      state.music_row = (state.music_row + (horizontal ? horizontal : -vertical) + rows) % rows;
      return;
    }
    if (state.screen == Screen::Worlds) {
      if (!horizontal && !vertical) return;
      const int step = horizontal ? horizontal : -vertical;
      const int direction = step < 0 ? -1 : 1;
      if (state.world_prompt != WorldPrompt::None) state.move_world_prompt(direction);
      else state.move_world_selection(direction);
      return;
    }
    if (state.screen == Screen::Creative) {
      const int step = horizontal ? horizontal : -vertical;
      if (step) state.apply(step < 0 ? Action::Left : Action::Right, flow.profile(), &camera);
      return;
    }
    if (state.screen == Screen::Settings) {
      const int step = horizontal ? horizontal : -vertical;
      state.apply(step < 0 ? Action::Left : Action::Right);
      return;
    }
    if (state.screen == Screen::Materials) { renderer.move_material(horizontal ? horizontal : -vertical); return; }
    if (state.screen != Screen::Normal) {
      if (horizontal) state.apply(horizontal < 0 ? Action::Left : Action::Right,{},&camera);
      return;
    }
    switch (flow.page()) {
      case NormalPage::Maps: flow.select_map(horizontal?horizontal:-2*vertical,int(state.worlds.size())); break;
      case NormalPage::Detail:
      case NormalPage::NewGame:
      case NormalPage::Entry: if (vertical) flow.entry_move(vertical > 0 ? -1 : 1); break;
      case NormalPage::SeedEntry:
        if (horizontal) flow.seed_move_digit(horizontal);
        if (vertical) {
          flow.seed_change_digit(vertical > 0 ? 1 : -1);
          music.rustle();
        }
        break;
      case NormalPage::Saves: if (vertical) flow.select_save(-vertical); break;
      case NormalPage::Review: break;
      case NormalPage::Paused: if (vertical) flow.pause_move(vertical > 0 ? -1 : 1); break;
      case NormalPage::Playing:
      case NormalPage::Finished: if (vertical && flow.game()->world()) flow.entry_move(-vertical); break;
    }
  };
  Uint32 last_tick = SDL_GetTicks();
  int frames = 0, result = 0;
  bool trigger_down[2]{};
  Performance perf;
  FrameStats stats;
  const auto frequency=SDL_GetPerformanceFrequency();
  auto now=[&] { return 1000.*SDL_GetPerformanceCounter()/frequency; };
  double start=0;
  if (smoke) state.developer_mode=true;
  auto cursor=[&] {
    return state.screen==Screen::Normal && flow.game() ? flow.game()->cursor() : state.editor.cursor;
  };
  auto tiles=[&]() -> int {
    if (state.screen==Screen::Editor) return state.editor.board.size();
    if (state.screen==Screen::Normal && flow.game()) return flow.game()->board().size();
    return 0;
  };
  while (state.screen != Screen::Quit) {
    if (state.developer_mode && !perf.active) perf.start(output_root/"performance");
    if (perf.active) {
      const double tick=now();
      if (start) perf.record(stats,tick-start);
      stats={};
      start=tick;
      stats.log_ms=now()-tick;
      renderer.monitor(&stats);
    }
    confirmed=false;
    const auto old_cursor=cursor();
    const int old_slot=state.editor.slot;
    const int old_tiles=perf.active ? tiles() : 0;
    const auto old_camera=camera;
    const auto old_panel=state.editor.panel;
    rumble.update();
    music.update();
    const int previous_selection=state.selection;
    const auto previous_screen=state.screen;
    const auto previous_page=flow.page();
    const int previous_creative=state.creative_selection;
    const int previous_collection=state.collection_selection;
    const int previous_item=state.settings_selection;
    const int previous_save=flow.selected();
    const int previous_entry=flow.entry_selection();
    const int previous_pause=flow.pause_selection();
    const int previous_digit=flow.seed_digit_index();
    const bool in_flight=entrance.active();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_KEYDOWN || event.type == SDL_CONTROLLERBUTTONDOWN) tour = false;
      if (event.type==SDL_QUIT) { state.screen=Screen::Quit; break; }
      auto& book=state.screen==Screen::Editor?state.editor.book:flow.book;
      if (book.open() || (hint_visible() && tutorial.step()!=Tutorial::None)) {
        const auto key=event.type==SDL_KEYDOWN && !event.key.repeat?event.key.keysym.sym:SDLK_UNKNOWN;
        const int btn=event.type==SDL_CONTROLLERBUTTONDOWN?event.cbutton.button:-1;
        if (book.open()) {
          if (key==SDLK_ESCAPE || btn==(trimui_buttons?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B)
              || btn==SDL_CONTROLLER_BUTTON_BACK || btn==SDL_CONTROLLER_BUTTON_START) book.page=-1;
          else if (key==SDLK_UP || key==SDLK_LEFT || btn==SDL_CONTROLLER_BUTTON_DPAD_UP ||
                   btn==SDL_CONTROLLER_BUTTON_DPAD_LEFT) book.turn(-1);
          else if (key==SDLK_DOWN || key==SDLK_RIGHT || btn==SDL_CONTROLLER_BUTTON_DPAD_DOWN ||
                   btn==SDL_CONTROLLER_BUTTON_DPAD_RIGHT) book.turn(1);
          continue;
        }
        if (key==SDLK_TAB || btn==SDL_CONTROLLER_BUTTON_START) {
          tutorial.skip();
          continue;
        }
      }
      if (in_flight || entrance.active()) {
        if (event.type==SDL_KEYDOWN && !event.key.repeat &&
            (event.key.keysym.sym==SDLK_RETURN || event.key.keysym.sym==SDLK_SPACE ||
             event.key.keysym.sym==SDLK_ESCAPE)) entrance={};
        if (event.type==SDL_CONTROLLERBUTTONDOWN &&
            (event.cbutton.button==SDL_CONTROLLER_BUTTON_A ||
             event.cbutton.button==SDL_CONTROLLER_BUTTON_B)) entrance={};
        continue;
      }
      if (state.screen==Screen::Normal && flow.deck_open()) {
        const auto key=event.type==SDL_KEYDOWN && !event.key.repeat?event.key.keysym.sym:SDLK_UNKNOWN;
        const int btn=event.type==SDL_CONTROLLERBUTTONDOWN?event.cbutton.button:-1;
        if (key==SDLK_ESCAPE || key==SDLK_x || btn==(trimui_buttons?SDL_CONTROLLER_BUTTON_A:SDL_CONTROLLER_BUTTON_B)
            || btn==(trimui_buttons?SDL_CONTROLLER_BUTTON_Y:SDL_CONTROLLER_BUTTON_X)) flow.toggle_deck();
        else if (key==SDLK_LEFT || btn==SDL_CONTROLLER_BUTTON_DPAD_LEFT) flow.move_deck(-1);
        else if (key==SDLK_RIGHT || btn==SDL_CONTROLLER_BUTTON_DPAD_RIGHT) flow.move_deck(1);
        else if (key==SDLK_UP || btn==SDL_CONTROLLER_BUTTON_DPAD_UP) flow.move_deck(-4);
        else if (key==SDLK_DOWN || btn==SDL_CONTROLLER_BUTTON_DPAD_DOWN) flow.move_deck(4);
        continue;
      }
      if (state.screen==Screen::Editor && state.editor.photo_mode) {
        if ((event.type==SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym==SDLK_F12) ||
            (event.type==SDL_CONTROLLERBUTTONDOWN &&
             event.cbutton.button==(trimui_buttons ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A)))
          state.editor.screenshot_requested=true;
        if ((event.type==SDL_KEYDOWN && !event.key.repeat &&
             (event.key.keysym.sym==SDLK_ESCAPE || event.key.keysym.sym==SDLK_p)) ||
            (event.type==SDL_CONTROLLERBUTTONDOWN &&
             event.cbutton.button==(trimui_buttons ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B)))
          { if (state.read_only) back(); else state.editor.toggle_photo(); }
        if (state.read_only && ((event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_x) ||
            (event.type==SDL_CONTROLLERBUTTONDOWN && event.cbutton.button==
             (trimui_buttons?SDL_CONTROLLER_BUTTON_Y:SDL_CONTROLLER_BUTTON_X))))
          state.editor.export_requested=true;
        if (event.type==SDL_KEYDOWN || event.type==SDL_CONTROLLERBUTTONDOWN ||
            event.type==SDL_CONTROLLERAXISMOTION) continue;
      }
      if (event.type == SDL_KEYDOWN && !event.key.repeat) {
        const auto key=event.key.keysym.sym;
        if (state.screen==Screen::Editor && (event.key.keysym.mod & KMOD_CTRL) &&
            (key==SDLK_z || key==SDLK_y)) {
          const auto previous=state.editor.cursor;
          if (key==SDLK_z) state.editor.undo();
          else state.editor.redo();
          if (!(previous==state.editor.cursor)) center_editor();
          continue;
        }
        switch (key) {
          case SDLK_g:
            if (state.screen==Screen::Editor && state.editor.panel==BuildPanel::Map)
              state.editor.show_grid=!state.editor.show_grid;
            break;
          case SDLK_UP: direction_key(0, 1); break;
          case SDLK_DOWN: direction_key(0, -1); break;
          case SDLK_LEFT: direction_key(-1, 0); break;
          case SDLK_RIGHT: direction_key(1, 0); break;
          case SDLK_q: rotate(1); break;
          case SDLK_e: rotate(-1); break;
          case SDLK_x: library(); break;
          case SDLK_HOME: if (state.screen==Screen::Editor) center_editor(); break;
          case SDLK_p:
            if (state.screen==Screen::Editor && state.editor.panel==BuildPanel::Map)
              state.editor.toggle_photo();
            break;
          case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: case SDLK_5: case SDLK_6: case SDLK_7:
            if (state.screen==Screen::Editor && state.editor.panel==BuildPanel::Map)
              state.editor.select_slot(event.key.keysym.sym-SDLK_1);
            break;
          case SDLK_F12:
            if (state.screen==Screen::Editor) state.editor.screenshot_requested=true;
            break;
          case SDLK_y: toggle_overlay(); break;
          case SDLK_RETURN: case SDLK_SPACE: confirm(); break;
          case SDLK_ESCAPE: back(); break;
          default: break;
        }
      }
      if (event.type==SDL_CONTROLLERAXISMOTION &&
          (event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT || event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) {
        const int side=event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
        if (event.caxis.value<8000) trigger_down[side]=false;
        if (!trigger_down[side] && event.caxis.value>16000) {
          trigger_down[side]=true;
          if (state.screen==Screen::Editor && state.editor.panel==BuildPanel::Map)
            state.editor.select_slot((state.editor.slot+(side?1:6))%7);
        }
      }
      if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        const auto button = static_cast<SDL_GameControllerButton>(event.cbutton.button);
        const bool physical_a = button == (trimui_buttons ? SDL_CONTROLLER_BUTTON_B : SDL_CONTROLLER_BUTTON_A);
        const bool physical_b = button == (trimui_buttons ? SDL_CONTROLLER_BUTTON_A : SDL_CONTROLLER_BUTTON_B);
        if (physical_a) confirm();
        else if (physical_b || button == SDL_CONTROLLER_BUTTON_BACK || button == SDL_CONTROLLER_BUTTON_START) back();
        else if (button == (trimui_buttons ? SDL_CONTROLLER_BUTTON_Y : SDL_CONTROLLER_BUTTON_X)) library();
        else if (button == (trimui_buttons ? SDL_CONTROLLER_BUTTON_X : SDL_CONTROLLER_BUTTON_Y)) {
          toggle_overlay();
        }
        else {
          switch (button) {
            case SDL_CONTROLLER_BUTTON_DPAD_UP: direction_key(0, 1); break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: direction_key(0, -1); break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: direction_key(-1, 0); break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: direction_key(1, 0); break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
              rotate(1);
              break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
              rotate(-1);
              break;
            default: break;
          }
        }
      }
      if (state.screen==Screen::Quit) break;
    }
    if (state.screen == Screen::Quit) break;
    const Uint32 tick = SDL_GetTicks();
    const float seconds = std::fmin((tick - last_tick) * 0.001f, 0.05f);
    last_tick = tick;
    const auto saves_before_tick=state.creative_saves;
    state.tick_creative(seconds,camera);
    if (tour) {
      tour_time += seconds;
      if (tour_time >= 3.f) {
        tour_time = 0;
        state.apply(Action::Right,{},&camera);
      }
    }
    if (previous_creative!=state.creative_selection ||
        (previous_screen!=state.screen && state.screen==Screen::Creative) ||
        state.collection_selection!=previous_collection || state.selection!=previous_selection || state.settings_selection!=previous_item ||
        (state.screen==Screen::Normal && flow.page()==NormalPage::Paused &&
         (previous_page!=flow.page() || previous_pause!=flow.pause_selection())) ||
        (previous_screen!=state.screen && (state.screen==Screen::Settings || state.screen==Screen::Collection || state.screen==Screen::Menu)) ||
        (state.screen==Screen::Normal && flow.choosing_game() &&
         (previous_screen!=state.screen || flow.page()!=previous_page ||
          flow.selected()!=previous_save || flow.entry_selection()!=previous_entry || flow.seed_digit_index()!=previous_digit)))
      music.rustle();
    entrance.advance(seconds);
    award_time = std::fmax(0.0f, award_time - seconds);
    const bool editing = state.screen == Screen::Editor && state.editor.can_move_cursor();
    if (editing || (!flow.deck_open() && !entrance.active() && state.screen == Screen::Normal && flow.viewing())) {
      if (!editing && flow.page()==NormalPage::Playing) flow.advance_notice(seconds);
      const Uint8* keys = SDL_GetKeyboardState(nullptr);
      auto held = [&](SDL_Scancode key, SDL_GameControllerButton button) {
        return keys[key] || (controller && SDL_GameControllerGetButton(controller, button));
      };
      const float up = camera_holds[0].advance(held(SDL_SCANCODE_UP, SDL_CONTROLLER_BUTTON_DPAD_UP), seconds);
      const float down = camera_holds[1].advance(held(SDL_SCANCODE_DOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN), seconds);
      const float left = camera_holds[2].advance(held(SDL_SCANCODE_LEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT), seconds);
      const float turn = camera_holds[3].advance(held(SDL_SCANCODE_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT), seconds);
      camera.zoom(up - down);
      camera.orbit((turn - left) * 0.12f);
      float right = static_cast<float>(keys[SDL_SCANCODE_D]) - static_cast<float>(keys[SDL_SCANCODE_A]);
      float forward = static_cast<float>(keys[SDL_SCANCODE_W]) - static_cast<float>(keys[SDL_SCANCODE_S]);
      float cursor_x = static_cast<float>(keys[SDL_SCANCODE_L]) - static_cast<float>(keys[SDL_SCANCODE_J]);
      float cursor_y = static_cast<float>(keys[SDL_SCANCODE_I]) - static_cast<float>(keys[SDL_SCANCODE_K]);
      if (controller) {
        const float lx = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
        const float ly = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
        const float rx = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX) / 32767.0f;
        const float ry = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY) / 32767.0f;
        right += std::fabs(lx) >= 0.20f ? lx : 0.0f;
        forward -= std::fabs(ly) >= 0.20f ? ly : 0.0f;
        cursor_x += std::fabs(rx) >= 0.35f ? rx : 0.0f;
        cursor_y -= std::fabs(ry) >= 0.35f ? ry : 0.0f;
      }
      const float pan_length = std::sqrt(right * right + forward * forward);
      if (pan_length > 1.0f) { right /= pan_length; forward /= pan_length; }
      if (editing) camera.pan(right, forward, seconds, {});
      else camera.pan(right, forward, seconds, flow.game()->board());
      if ((editing ? !state.editor.photo_mode : flow.page()==NormalPage::Playing) && cursor_x * cursor_x + cursor_y * cursor_y > 0.20f) {
        cursor_repeat -= seconds;
        if (!cursor_held || cursor_repeat <= 0.0f) {
          const int direction = stick_direction(cursor_x, cursor_y, camera.azimuth);
          if (editing) {
            state.move_creative_cursor(direction);
            const auto cell = state.editor.cursor;
            if (std::hypot(1.7320508f*(cell.q+.5f*cell.r)-camera.target[0],
                           1.5f*cell.r-camera.target[2]) > .35f*camera.distance) center_editor();
          } else flow.game()->move_cursor(direction);
          cursor_repeat = cursor_held ? 0.16f : 0.32f;
          cursor_held = true;
        }
      } else { cursor_held = false; cursor_repeat = 0.0f; }
    }
    const bool normal_saved=state.screen==Screen::Normal && !entrance.active() &&
                            flow.tick_autosave(seconds,camera);
    if (hint_visible()) {
      const bool normal=state.screen==Screen::Normal;
      if (camera.target!=old_camera.target) tutorial.advance(Tutorial::Pan);
      if (!(cursor()==old_cursor)) tutorial.advance(Tutorial::Move);
      if (!normal && old_slot!=state.editor.slot) tutorial.advance(Tutorial::Slot);
      tutorial.tick(seconds,normal && flow.game()->current()->quest.has_value(),
                    normal && flow.game()->current()->is_river());
    }
    if (state.screen==Screen::Editor) {
      if (state.editor.export_requested) {
        state.editor.export_requested=false;
        const auto path=next_scene_obj_path(export_folder);
        state.creative_message=renderer.export_scene(path,state.editor.board)
            ? U"已导出场景" : U"导出失败";
      }
      if (state.editor.screenshot_requested) {
        state.editor.screenshot_requested=false;
        pending_screenshot=true;
      }
    }
    int width, height;
    SDL_GL_GetDrawableSize(window, &width, &height);
    if (perf.active && !state.developer_mode) {
      renderer.monitor(nullptr);
      perf.stop();
      start=0;
    }
    if (perf.active) {
      stats.width=width;
      stats.height=height;
      stats.distance=camera.distance;
      stats.tiles=tiles();
      stats.scene=state.screen==Screen::Editor ? "creative-"+std::to_string(int(state.editor.panel)) :
                  state.screen==Screen::Normal ? "normal-"+std::to_string(int(flow.page())) :
                  "menu-"+std::to_string(int(state.screen));
      if (previous_screen==state.screen) {
        if (camera.target!=old_camera.target || camera.azimuth!=old_camera.azimuth ||
            camera.distance!=old_camera.distance) stats.actions+="camera ";
        if (!(old_cursor==cursor())) stats.actions+=old_panel==BuildPanel::Move &&
            state.screen==Screen::Editor ? "move " : "preview ";
        if (confirmed) stats.actions+="confirm ";
        if (stats.tiles>old_tiles) stats.actions+="place ";
      }
      if (normal_saved || state.creative_saves!=saves_before_tick) stats.actions+="autosave ";
      stats.update_ms=now()-start-stats.log_ms;
    }
    const double render_start=perf.active ? now() : 0;
    renderer.draw(state, flow, camera, width, height, award_time, music, seconds, entrance);
    if (flow.asking()) renderer.draw_save_prompt(flow,width,height);
    if (state.world_prompt != WorldPrompt::None)
      renderer.draw_world_prompt(state,width,height);
    const bool creative=state.screen==Screen::Editor;
    const auto& book=creative?state.editor.book:flow.book;
    if (book.open()) renderer.draw_guide(creative,book.page,width,height);
    else if (!pending_screenshot && hint_visible() && tutorial.step()!=Tutorial::None)
      renderer.draw_hint(creative,tutorial.step(),creative || flow.game()->can_place(),width,height);
    const double capture_start=perf.active ? now() : 0;
    if (!state.pending_thumbnail.empty()) {
      CreativeThumbnail thumbnail;
      if (renderer.capture_thumbnail(state.thumbnail_data,thumbnail))
        CreativeMapStore::write_thumbnail(state.pending_thumbnail,thumbnail.width,thumbnail.height,
                                          thumbnail.rgba.data());
      state.pending_thumbnail.clear();
      state.thumbnail_data={};
    }
    if (pending_screenshot) {
      pending_screenshot=false;
      if (state.screen==Screen::Editor && width>0 && height>0) {
        std::vector<unsigned char> pixels;
        if (renderer.capture_screenshot(width,height,pixels)) {
          const auto path=next_screenshot_path(screenshot_folder);
          state.creative_message=write_png(path,width,height,pixels.data())
              ? U"已保存截图" : U"截图失败";
        } else state.creative_message=U"截图失败";
      }
    }
    if (perf.active) {
      stats.render_ms=capture_start-render_start;
      stats.capture_ms=now()-capture_start;
      renderer.draw_performance(perf,width,height);
    }
    if (smoke && get_error && get_error() != GL_NO_ERROR) {
      std::cerr << "GLES draw error\n"; result = 1; state.screen = Screen::Quit;
    }
    const double swap_start=perf.active ? now() : 0;
    SDL_GL_SwapWindow(window);
    if (perf.active) stats.swap_ms=now()-swap_start;
    if (smoke) {
      ++frames;
      if (frames == 1) confirm();
      if (frames == 2) { flow.entry_confirm(0); flow.entry_confirm(12345678); entrance.time=0; }
      // Sample the window, rising camera and HUD before exercising placement.
      if (frames == 3) entrance.time=.9f;
      if (frames == 4) entrance.time=1.6f;
      if (frames == 5) entrance.time=2.2f;
      if (frames == 6) entrance={};
      if (frames >= 7 && frames <= 10) place();
      if (frames == 12) { back(); flow.pause_move(2); confirm(); }
      if (frames == 13) { flow.book.page=-1; flow.pause_move(1); confirm(); }
      if (frames == 14) { flow.pause_move(1); confirm(); direction_key(1,0); confirm(); }
      if (frames == 15) confirm();
      if (frames == 16) library();
      if (frames == 17) { rotate(-1); rotate(-1); rotate(-1); }
      if (frames == 18) { confirm(); rotate(1); }
      if (frames == 19) confirm();
      if (frames == 20) { state.move_creative_cursor(5); state.editor.select_slot(3); }
      if (frames == 21) confirm();
      if (frames == 22) rotate(1);
      if (frames == 23) toggle_overlay();
      if (frames == 24) { direction_key(0,-1); confirm(); }
      if (frames == 25) { direction_key(1,0); confirm(); }
      if (frames == 26) { confirm(); confirm(); state.move_creative_cursor(0); }
      if (frames == 27) { rotate(1); confirm(); }
      if (frames == 28) { toggle_overlay(); direction_key(0,-1); direction_key(0,-1); confirm(); }
      if (frames == 29) state.editor.undo();
      if (frames == 30) state.editor.redo();
      // Screenshot and OBJ export remain available from the tool menu.
      if (frames == 31) {
        state.editor.screenshot_requested = true;
        state.editor.export_requested = true;
      }
      if (frames == 32) {
        if (!std::filesystem::exists(export_folder/"scene-01.obj") ||
            !std::filesystem::exists(export_folder/"scene-01.mtl") ||
            !std::filesystem::exists(screenshot_folder/"screenshot-01.png")) {
          std::cerr << "Creative export failed\n";
          result=1;
        }
        back();
      }
      if (frames == 33) confirm(); // Save and exit.
      if (frames == 34) {
        CreativeThumbnail thumbnail;
        if (state.screen!=Screen::Creative || state.worlds.size()!=1 ||
            !CreativeMapStore::read_thumbnail(creative_thumbnail_path(state.worlds.front().path),thumbnail)) {
          std::cerr << "Creative save or thumbnail failed\n";
          result=1;
        }
        confirm(); // Continue from disk.
      }
      if (frames == 35) {
        if (state.screen!=Screen::Editor || state.editor.board.empty() ||
            state.worlds.empty() || state.editor.board.size()!=state.worlds.front().tiles) {
          std::cerr << "Creative reload failed\n";
          result=1;
        }
        back();
      }
      if (frames == 36) { state.move_creative_selection(-1); confirm(); }
      if (frames == 37) {
        state.screen=Screen::Settings;
        state.settings_selection=3;
      }
      if (frames == 38) confirm();
      if (frames == 39) {
        if (perf.active || perf.failed || state.developer_mode) result=1;
        state.screen=Screen::Quit;
      }
    }
  }
  if (perf.active) {
    perf.record(stats,now()-start);
    perf.stop();
    if (smoke && perf.failed) result=1;
  }
  if (smoke && !smoke_creative.empty()) {
    std::error_code ec;
    std::filesystem::remove_all(smoke_creative,ec);
  }
  music.close();
  rumble.stop();
  if (controller) SDL_GameControllerClose(controller);
  renderer.shutdown();
  SDL_GL_DeleteContext(context);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return result;
}
