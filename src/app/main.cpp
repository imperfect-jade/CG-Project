#include "app_state.hpp"
#include "render/renderer.hpp"
#include "scene/hex_mesh.hpp"

#include <SDL.h>
#include "render/gles.hpp"
#include <cstring>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
  const bool smoke = argc > 1 && std::strcmp(argv[1], "--smoke") == 0;
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
    std::cerr << "SDL init: " << SDL_GetError() << '\n';
    return 1;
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
  if (!renderer.init(make_hex_prism(1.0f, 0.28f), assets, error)) {
    std::cerr << "Renderer: " << error << '\n';
    SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit(); return 1;
  }
  SDL_GameController* controller = nullptr;
  for (int i = 0; i < SDL_NumJoysticks(); ++i)
    if (SDL_IsGameController(i)) { controller = SDL_GameControllerOpen(i); break; }
  AppState state;
  int frames = 0;
  int result = 0;
  while (state.screen != Screen::Quit) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_QUIT) state.screen = Screen::Quit;
      if (event.type == SDL_KEYDOWN && !event.key.repeat) {
        switch (event.key.keysym.sym) {
          case SDLK_UP: state.apply(Action::Up); break;
          case SDLK_DOWN: state.apply(Action::Down); break;
          case SDLK_RETURN: case SDLK_SPACE: state.apply(Action::Confirm); break;
          case SDLK_ESCAPE: state.apply(Action::Back); break;
        }
      }
      if (event.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (event.cbutton.button) {
          case SDL_CONTROLLER_BUTTON_DPAD_UP: state.apply(Action::Up); break;
          case SDL_CONTROLLER_BUTTON_DPAD_DOWN: state.apply(Action::Down); break;
          case SDL_CONTROLLER_BUTTON_A: state.apply(Action::Confirm); break;
          case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_START: state.apply(Action::Back); break;
        }
      }
    }
    const char* label = state.screen == Screen::Normal ? "Normal - Esc/B: menu" :
        state.screen == Screen::Creative ? "Creative - Esc/B: menu" :
        state.selection == 0 ? "Menu: Normal - Up/Down, Enter/A, Esc/B" :
        state.selection == 1 ? "Menu: Creative - Up/Down, Enter/A, Esc/B" :
        "Menu: Exit - Up/Down, Enter/A";
    SDL_SetWindowTitle(window, label);
    int width, height;
    SDL_GL_GetDrawableSize(window, &width, &height);
    renderer.draw(state, width, height);
    if (smoke && get_error && get_error() != GL_NO_ERROR) {
      std::cerr << "GLES draw error\n";
      result = 1;
      state.screen = Screen::Quit;
    }
    SDL_GL_SwapWindow(window);
    if (smoke) {
      ++frames;
      if (frames == 1) state.apply(Action::Confirm);
      if (frames == 2) {
        state.apply(Action::Back);
        state.apply(Action::Down);
        state.apply(Action::Confirm);
      }
      if (frames >= 3) state.screen = Screen::Quit;
    }
  }
  if (controller) SDL_GameControllerClose(controller);
  renderer.shutdown();
  SDL_GL_DeleteContext(context);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return result;
}
