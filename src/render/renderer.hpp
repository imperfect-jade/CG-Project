#pragma once
#include "app/app_state.hpp"
#include "scene/hex_mesh.hpp"
#include "scene/camera.hpp"
#include "game/normal_demo.hpp"

#include <SDL.h>
#include "gles.hpp"
#include <array>
#include <string>

class Renderer {
 public:
  bool init(const Mesh& mesh, const Mesh& task_mesh, const std::string& asset_dir, std::string& error);
  void draw(const AppState& state, const NormalDemo& demo, const Camera& camera, int width, int height);
  void shutdown();

 private:
  struct Gl {
    decltype(&glCreateShader) create_shader{};
    decltype(&glShaderSource) shader_source{};
    decltype(&glCompileShader) compile_shader{};
    decltype(&glGetShaderiv) get_shader_iv{};
    decltype(&glGetShaderInfoLog) get_shader_log{};
    decltype(&glCreateProgram) create_program{};
    decltype(&glAttachShader) attach_shader{};
    decltype(&glBindAttribLocation) bind_attrib{};
    decltype(&glLinkProgram) link_program{};
    decltype(&glGetProgramiv) get_program_iv{};
    decltype(&glGetProgramInfoLog) get_program_log{};
    decltype(&glUseProgram) use_program{};
    decltype(&glGenBuffers) gen_buffers{};
    decltype(&glBindBuffer) bind_buffer{};
    decltype(&glBufferData) buffer_data{};
    decltype(&glGetUniformLocation) get_uniform{};
    decltype(&glUniformMatrix4fv) uniform_matrix{};
    decltype(&glUniform3f) uniform3{};
    decltype(&glUniform1f) uniform1{};
    decltype(&glEnableVertexAttribArray) enable_attrib{};
    decltype(&glVertexAttribPointer) attrib_pointer{};
    decltype(&glDrawElements) draw_elements{};
    decltype(&glClearColor) clear_color{};
    decltype(&glClear) clear{};
    decltype(&glEnable) enable{};
    decltype(&glViewport) viewport{};
    decltype(&glDeleteBuffers) delete_buffers{};
    decltype(&glDeleteShader) delete_shader{};
    decltype(&glDeleteProgram) delete_program{};
  } gl_;
  GLuint program_ = 0;
  GLuint vertex_buffer_ = 0;
  GLuint index_buffer_ = 0;
  GLsizei index_count_ = 0;
  GLsizei task_index_start_ = 0;
  GLsizei task_index_count_ = 0;
  std::array<GLsizei, 8> label_start_{};
  std::array<GLsizei, 8> label_count_{};
  GLint mvp_location_ = -1;
  GLint offset_location_ = -1;
  GLint tint_location_ = -1;
  GLint rotation_location_ = -1;
};
