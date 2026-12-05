#include "renderer.hpp"
#include "bitmap_font.hpp"
#include "game/rules.hpp"
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <iomanip>

namespace {
using Matrix = std::array<float, 16>;

Matrix multiply(const Matrix& a, const Matrix& b) {
  Matrix out{};
  for (int col = 0; col < 4; ++col)
    for (int row = 0; row < 4; ++row)
      for (int k = 0; k < 4; ++k)
        out[col * 4 + row] += a[k * 4 + row] * b[col * 4 + k];
  return out;
}

std::string read_file(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  std::ostringstream content;
  content << file.rdbuf();
  return content.str();
}

void append_label(Mesh& mesh, const char* word, float center_x, float bottom_y) {
  const std::size_t length = std::char_traits<char>::length(word);
  const float pixel = 0.011f;
  const float left = center_x - static_cast<float>(length * 6 - 1) * pixel * 0.5f;
  for (std::size_t letter = 0; letter < length; ++letter) {
    const auto rows = bitmap_glyph(word[letter]);
    for (int row = 0; row < 7; ++row)
      for (int col = 0; col < 5; ++col) {
        if (rows[row][col] != '#') continue;
        const float x = left + static_cast<float>(letter * 6 + col) * pixel;
        const float y = bottom_y + static_cast<float>(6 - row) * pixel;
        const auto start = static_cast<unsigned short>(mesh.vertices.size());
        mesh.vertices.push_back({{x, y, 0}, {1, 1, 1}});
        mesh.vertices.push_back({{x + pixel, y, 0}, {1, 1, 1}});
        mesh.vertices.push_back({{x, y + pixel, 0}, {1, 1, 1}});
        mesh.vertices.push_back({{x + pixel, y + pixel, 0}, {1, 1, 1}});
        mesh.indices.insert(mesh.indices.end(), {start, static_cast<unsigned short>(start + 1),
            static_cast<unsigned short>(start + 2), static_cast<unsigned short>(start + 1),
            static_cast<unsigned short>(start + 3), static_cast<unsigned short>(start + 2)});
      }
  }
}

void append_text(TerrainMesh& mesh, const std::string& word, float x, float y,
                 float pixel, std::array<float, 3> color) {
  for (std::size_t letter = 0; letter < word.size(); ++letter) {
    const auto rows = bitmap_glyph(word[letter]);
    for (int row = 0; row < 7; ++row)
      for (int col = 0; col < 5; ++col) {
        if (rows[row][col] != '#') continue;
        const float left = x + static_cast<float>(letter * 6 + col) * pixel;
        const float bottom = y + static_cast<float>(6 - row) * pixel;
        const auto base = static_cast<unsigned short>(mesh.vertices.size());
        for (int corner = 0; corner < 4; ++corner) {
          const float vx = left + (corner & 1 ? pixel : 0.0f);
          const float vy = bottom + (corner & 2 ? pixel : 0.0f);
          mesh.vertices.push_back({{vx, vy, 0}, {0, 0}, {0, 1, 0},
                                   {color[0], color[1], color[2]}});
        }
        mesh.indices[4].insert(mesh.indices[4].end(), {base, static_cast<unsigned short>(base + 1),
            static_cast<unsigned short>(base + 2), static_cast<unsigned short>(base + 1),
            static_cast<unsigned short>(base + 3), static_cast<unsigned short>(base + 2)});
      }
  }
}

void append_box(TerrainMesh& mesh, float x, float y, float width, float height,
                std::array<float, 3> color) {
  const auto base = static_cast<unsigned short>(mesh.vertices.size());
  for (int corner = 0; corner < 4; ++corner)
    mesh.vertices.push_back({{x + (corner & 1 ? width : 0.0f),
                              y + (corner & 2 ? height : 0.0f), 0},
                             {0, 0}, {0, 1, 0}, {color[0], color[1], color[2]}});
  mesh.indices[4].insert(mesh.indices[4].end(), {base, static_cast<unsigned short>(base + 1),
      static_cast<unsigned short>(base + 2), static_cast<unsigned short>(base + 1),
      static_cast<unsigned short>(base + 3), static_cast<unsigned short>(base + 2)});
}

void append_surface_quad(TerrainMesh& mesh, const std::array<std::array<float, 3>, 4>& corners,
                         std::array<float, 3> color) {
  const auto base = static_cast<unsigned short>(mesh.vertices.size());
  for (const auto& point : corners)
    mesh.vertices.push_back({{point[0], point[1], point[2]}, {0, 0}, {0, 1, 0},
                             {color[0], color[1], color[2]}});
  mesh.indices[4].insert(mesh.indices[4].end(), {base, static_cast<unsigned short>(base + 1),
      static_cast<unsigned short>(base + 2), static_cast<unsigned short>(base + 1),
      static_cast<unsigned short>(base + 3), static_cast<unsigned short>(base + 2)});
}

void append_task_marker(TerrainMesh& mesh, float x, float y, float z, float radius,
                        char terrain, bool highlighted) {
  const std::array<float, 3> color = highlighted ? std::array<float, 3>{1.0f, 0.88f, 0.30f}
      : terrain == 'F' ? std::array<float, 3>{0.31f, 0.92f, 0.41f}
      : terrain == 'W' ? std::array<float, 3>{0.38f, 0.72f, 1.0f}
                       : std::array<float, 3>{1.0f, 0.58f, 0.32f};
  append_surface_quad(mesh, {{{x, y, z - radius}, {x + radius, y, z},
                              {x - radius, y, z}, {x, y, z + radius}}}, color);
}

void append_contact_markers(TerrainMesh& mesh, HexCoord coord, const PlacementScore& score) {
  constexpr float pi = 3.14159265358979323846f;
  const float x = 1.7320508f * (coord.q + coord.r * 0.5f);
  const float z = 1.5f * coord.r;
  for (int direction = 0; direction < 6; ++direction) {
    if (score.edges[direction] == 0) continue;
    const float a = (direction + 0.5f) * pi / 3.0f;
    const float b = (direction + 1.5f) * pi / 3.0f;
    const auto point = [&](float angle, float radius) {
      return std::array<float, 3>{x + radius * std::cos(angle), 0.54f,
                                  z + radius * std::sin(angle)};
    };
    append_surface_quad(mesh, {{point(a, 0.78f), point(b, 0.78f),
                                point(a, 0.92f), point(b, 0.92f)}},
                        score.edges[direction] > 0
                            ? std::array<float, 3>{0.31f, 0.95f, 0.45f}
                            : std::array<float, 3>{1.0f, 0.36f, 0.31f});
  }
}

void append_task_outline(TerrainMesh& mesh, float x, float y, float z) {
  constexpr float pi = 3.14159265358979323846f;
  const std::array<float, 3> gold{1.0f, 0.87f, 0.24f};
  for (int edge = 0; edge < 6; ++edge) {
    const float a = (edge + 0.5f) * pi / 3.0f;
    const float b = (edge + 1.5f) * pi / 3.0f;
    const auto point = [&](float angle, float radius) {
      return std::array<float, 3>{x + radius * std::cos(angle), y,
                                  z + radius * std::sin(angle)};
    };
    append_surface_quad(mesh, {{point(a, 0.82f), point(b, 0.82f),
                                point(a, 1.04f), point(b, 1.04f)}}, gold);
  }
}

using Color = std::array<float, 3>;
constexpr Color parchment{1.0f, 0.95f, 0.83f};
constexpr Color ink{0.12f, 0.26f, 0.24f};
constexpr Color pine{0.10f, 0.21f, 0.21f};

// Rounded silhouette in screen coordinates, with circular corners in display pixels.
void rounded_panel(TerrainMesh& mesh, float x, float y, float w, float h,
                   float radius, float aspect, Color color) {
  const float ry = std::min(radius, h / 2);
  const float rx = std::min(ry / aspect, w / 2);
  const auto base = static_cast<unsigned short>(mesh.vertices.size());
  for (int corner = 0; corner < 4; ++corner) {
    const float cx = x + (corner == 0 || corner == 3 ? w - rx : rx);
    const float cy = y + (corner < 2 ? h - ry : ry);
    for (int step = 0; step <= 5; ++step) {
      const float angle = (corner + step / 5.f) * 1.5707963f;
      mesh.vertices.push_back({{cx + rx * std::cos(angle), cy + ry * std::sin(angle), 0},
          {0,0}, {0,1,0}, {color[0],color[1],color[2]}});
      const auto index = static_cast<unsigned short>(mesh.vertices.size() - 1);
      if (index > base + 1)
        mesh.indices[4].insert(mesh.indices[4].end(), {base, static_cast<unsigned short>(index-1), index});
    }
  }
}

bool project_tile(const Matrix& m, HexCoord cell, float elevation, float& x, float& y) {
  const float wx = 1.7320508f * (cell.q + 0.5f * cell.r), wz = 1.5f * cell.r;
  const float w = m[3]*wx + m[7]*elevation + m[11]*wz + m[15];
  if (w <= 0) return false;
  x = (m[0]*wx + m[4]*elevation + m[8]*wz + m[12])/w;
  y = (m[1]*wx + m[5]*elevation + m[9]*wz + m[13])/w;
  return std::abs(x) < 1 && std::abs(y) < 1;
}

void quest_badge(TerrainMesh& hud, float x, float y, float aspect, const Quest& quest,
                 int remaining, const QuestOutcome* outcome = nullptr) {
  const bool success = outcome && (outcome->new_completion || outcome->close_flag);
  const bool failed = outcome && outcome->status == QuestStatus::Failed;
  const Color paper = failed ? Color{1,.74f,.64f} : success ? Color{.78f,.94f,.69f} : parchment;
  const char icon = quest.flag ? '!' : quest.terrain == 'W' ? '~' : quest.terrain == 'F' ? '^' : '#';
  const Color accent = quest.terrain == 'W' ? Color{.10f,.43f,.53f} :
                       quest.terrain == 'F' ? Color{.16f,.42f,.25f} : Color{.61f,.31f,.18f};
  std::string label = quest.flag ? "" : quest.kind == QuestKind::Exact ? "=" : ">";
  label += std::to_string(remaining);
  if (outcome && outcome->merged_flag) label = "MERGE";
  if (success) label += " +" + std::to_string(outcome->points) + " X" + std::to_string(outcome->tiles);
  constexpr float pixel = .0056f;
  const float width = .085f + label.size()*6*pixel;
  const float left = std::clamp(x-width/2, -.99f, .99f-width);
  rounded_panel(hud,left,y,width,.080f,.027f,aspect,ink);
  rounded_panel(hud,left+.003f,y+.005f,width-.006f,.075f,.025f,aspect,paper);
  append_text(hud,std::string(1,icon),left+.014f,y+.019f,.0065f,accent);
  append_text(hud,label,left+.061f,y+.021f,pixel,ink);
}
}  // namespace

bool Renderer::init(const Mesh& mesh, const std::string& asset_dir, std::string& error) {
#define LOAD(field, symbol) \
  gl_.field = reinterpret_cast<decltype(gl_.field)>(SDL_GL_GetProcAddress(#symbol)); \
  if (!gl_.field) { error = "Missing GLES function: " #symbol; return false; }
  LOAD(create_shader, glCreateShader)
  LOAD(shader_source, glShaderSource)
  LOAD(compile_shader, glCompileShader)
  LOAD(get_shader_iv, glGetShaderiv)
  LOAD(get_shader_log, glGetShaderInfoLog)
  LOAD(create_program, glCreateProgram)
  LOAD(attach_shader, glAttachShader)
  LOAD(bind_attrib, glBindAttribLocation)
  LOAD(link_program, glLinkProgram)
  LOAD(get_program_iv, glGetProgramiv)
  LOAD(get_program_log, glGetProgramInfoLog)
  LOAD(use_program, glUseProgram)
  LOAD(gen_buffers, glGenBuffers)
  LOAD(bind_buffer, glBindBuffer)
  LOAD(buffer_data, glBufferData)
  LOAD(get_uniform, glGetUniformLocation)
  LOAD(uniform_matrix, glUniformMatrix4fv)
  LOAD(uniform3, glUniform3f)
  LOAD(uniform1, glUniform1f)
  LOAD(enable_attrib, glEnableVertexAttribArray)
  LOAD(attrib_pointer, glVertexAttribPointer)
  LOAD(draw_elements, glDrawElements)
  LOAD(clear_color, glClearColor)
  LOAD(clear, glClear)
  LOAD(enable, glEnable)
  LOAD(viewport, glViewport)
  LOAD(delete_buffers, glDeleteBuffers)
  LOAD(delete_shader, glDeleteShader)
  LOAD(delete_program, glDeleteProgram)
  LOAD(gen_textures, glGenTextures)
  LOAD(bind_texture, glBindTexture)
  LOAD(tex_image, glTexImage2D)
  LOAD(tex_parameter, glTexParameteri)
  LOAD(delete_textures, glDeleteTextures)
  LOAD(active_texture, glActiveTexture)
  LOAD(uniform1i, glUniform1i)
  LOAD(disable, glDisable)
  LOAD(blend_func, glBlendFunc)
  LOAD(scissor, glScissor)
#undef LOAD

  auto compile = [&](GLenum type, const std::string& file) -> GLuint {
    const std::string source = read_file(asset_dir + "/shaders/" + file);
    if (source.empty()) { error = "Cannot read shader: " + file; return 0; }
    const char* text = source.c_str();
    const GLuint shader = gl_.create_shader(type);
    gl_.shader_source(shader, 1, &text, nullptr);
    gl_.compile_shader(shader);
    GLint ok = 0;
    gl_.get_shader_iv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      char log[1024]{};
      gl_.get_shader_log(shader, sizeof(log), nullptr, log);
      error = file + ": " + log;
      gl_.delete_shader(shader);
      return 0;
    }
    return shader;
  };
  const GLuint vertex = compile(GL_VERTEX_SHADER, "basic.vert");
  if (!vertex) return false;
  const GLuint fragment = compile(GL_FRAGMENT_SHADER, "basic.frag");
  if (!fragment) { gl_.delete_shader(vertex); return false; }
  program_ = gl_.create_program();
  gl_.attach_shader(program_, vertex);
  gl_.attach_shader(program_, fragment);
  gl_.bind_attrib(program_, 0, "a_position");
  gl_.bind_attrib(program_, 1, "a_color");
  gl_.link_program(program_);
  gl_.delete_shader(vertex);
  gl_.delete_shader(fragment);
  GLint linked = 0;
  gl_.get_program_iv(program_, GL_LINK_STATUS, &linked);
  if (!linked) {
    char log[1024]{};
    gl_.get_program_log(program_, sizeof(log), nullptr, log);
    error = std::string("Shader link: ") + log;
    shutdown();
    return false;
  }
  mvp_location_ = gl_.get_uniform(program_, "u_mvp");
  offset_location_ = gl_.get_uniform(program_, "u_offset");
  tint_location_ = gl_.get_uniform(program_, "u_tint");
  rotation_location_ = gl_.get_uniform(program_, "u_rotation");
  Mesh combined = mesh;
  index_count_ = static_cast<GLsizei>(mesh.indices.size());
  const char* labels[] = {"NORMAL", "CREATIVE", "EXIT"};
  for (int i = 0; i < 3; ++i) {
    label_start_[i] = static_cast<GLsizei>(combined.indices.size());
    append_label(combined, labels[i], (i - 1) * 0.49f, -0.59f);
    label_count_[i] = static_cast<GLsizei>(combined.indices.size()) - label_start_[i];
  }
  for (int i = 3; i < 5; ++i) {
    label_start_[i] = static_cast<GLsizei>(combined.indices.size());
    append_label(combined, i == 3 ? "A ENTER B BACK" : "B BACK", 0.0f, -0.84f);
    label_count_[i] = static_cast<GLsizei>(combined.indices.size()) - label_start_[i];
  }
  gl_.gen_buffers(1, &vertex_buffer_);
  gl_.gen_buffers(1, &index_buffer_);
  gl_.bind_buffer(GL_ARRAY_BUFFER, vertex_buffer_);
  gl_.buffer_data(GL_ARRAY_BUFFER, combined.vertices.size() * sizeof(Vertex), combined.vertices.data(), GL_STATIC_DRAW);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_);
  gl_.buffer_data(GL_ELEMENT_ARRAY_BUFFER, combined.indices.size() * sizeof(unsigned short), combined.indices.data(), GL_STATIC_DRAW);
  gl_.enable(GL_DEPTH_TEST);
  const GLuint terrain_vertex = compile(GL_VERTEX_SHADER, "terrain.vert");
  if (!terrain_vertex) return false;
  const GLuint terrain_fragment = compile(GL_FRAGMENT_SHADER, "terrain.frag");
  if (!terrain_fragment) { gl_.delete_shader(terrain_vertex); return false; }
  terrain_program_ = gl_.create_program();
  gl_.attach_shader(terrain_program_, terrain_vertex);
  gl_.attach_shader(terrain_program_, terrain_fragment);
  gl_.bind_attrib(terrain_program_, 0, "a_position");
  gl_.bind_attrib(terrain_program_, 1, "a_uv");
  gl_.bind_attrib(terrain_program_, 2, "a_normal");
  gl_.bind_attrib(terrain_program_, 3, "a_color");
  gl_.link_program(terrain_program_);
  gl_.delete_shader(terrain_vertex);
  gl_.delete_shader(terrain_fragment);
  gl_.get_program_iv(terrain_program_, GL_LINK_STATUS, &linked);
  if (!linked) {
    char log[1024]{};
    gl_.get_program_log(terrain_program_, sizeof(log), nullptr, log);
    error = std::string("Terrain shader link: ") + log;
    shutdown();
    return false;
  }
  terrain_mvp_ = gl_.get_uniform(terrain_program_, "u_mvp");
  terrain_offset_ = gl_.get_uniform(terrain_program_, "u_offset");
  terrain_rotation_ = gl_.get_uniform(terrain_program_, "u_rotation");
  terrain_tint_ = gl_.get_uniform(terrain_program_, "u_tint");
  terrain_textured_ = gl_.get_uniform(terrain_program_, "u_textured");
  terrain_unlit_ = gl_.get_uniform(terrain_program_, "u_unlit");
  terrain_opacity_ = gl_.get_uniform(terrain_program_, "u_opacity");
  gl_.use_program(terrain_program_);
  gl_.uniform1(terrain_opacity_, 1);
  gl_.uniform1i(gl_.get_uniform(terrain_program_, "u_texture"), 0);
  gl_.gen_textures(4, textures_.data());
  const char* names[] = {"grass", "forest", "water", "village"};
  for (int i = 0; i < 4; ++i) {
    const std::string path = asset_dir + "/packs/test_placeholder/textures/" + names[i] + ".png";
    int width = 0, height = 0, channels = 0;
    unsigned char* pixels = stbi_load(path.c_str(), &width, &height, &channels, 3);
    if (!pixels) { error = "Cannot decode texture: " + path; shutdown(); return false; }
    gl_.bind_texture(GL_TEXTURE_2D, textures_[i]);
    gl_.tex_image(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    stbi_image_free(pixels);
  }
  return true;
}

void Renderer::draw(const AppState& state, const NormalFlow& flow, const Camera& camera,
                    int width, int height, float award_time) {
  if (state.screen == Screen::Normal) { draw_normal(flow, camera, width, height, award_time); return; }
  if (width <= 0 || height <= 0) return;
  gl_.viewport(0, 0, width, height);
  gl_.clear_color(0.10f, 0.13f, 0.18f, 1.0f);
  gl_.clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  const float f = 1.7320508f;
  const float aspect = static_cast<float>(width) / static_cast<float>(height);
  const Matrix projection = {f / aspect, 0, 0, 0, 0, f, 0, 0,
                             0, 0, -1.002002f, -1, 0, 0, -0.2002002f, 0};
  const Matrix view = {1, 0, 0, 0, 0, 0.857493f, 0.514496f, 0,
                       0, -0.514496f, 0.857493f, 0, 0, 0, -5.830952f, 1};
  const Matrix mvp = multiply(projection, view);
  gl_.use_program(program_);
  gl_.uniform_matrix(mvp_location_, 1, GL_FALSE, mvp.data());
  gl_.bind_buffer(GL_ARRAY_BUFFER, vertex_buffer_);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_);
  gl_.enable_attrib(0);
  gl_.enable_attrib(1);
  gl_.attrib_pointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
  gl_.attrib_pointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, color)));
  gl_.uniform1(rotation_location_, 0.0f);
  const int count = state.screen == Screen::Menu ? 3 : 1;
  for (int i = 0; i < count; ++i) {
    gl_.uniform3(offset_location_, count == 3 ? (i - 1) * 2.2f : 0.0f, 0, 0);
    const float shade = count == 3 && i != state.selection ? 0.48f : 1.0f;
    const float red = state.screen == Screen::Creative || (count == 3 && i == 1) ? 0.83f : 1.0f;
    const float blue = state.screen == Screen::Creative || (count == 3 && i == 1) ? 1.3f : 1.0f;
    gl_.uniform3(tint_location_, shade * red, shade, shade * blue);
    gl_.draw_elements(GL_TRIANGLES, index_count_, GL_UNSIGNED_SHORT, nullptr);
  }
  const Matrix identity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  gl_.uniform_matrix(mvp_location_, 1, GL_FALSE, identity.data());
  const int first = count == 3 ? 0 : 1;
  const int last = count == 3 ? 3 : 2;
  for (int i = first; i < last; ++i) {
    gl_.uniform3(offset_location_, count == 3 ? 0.0f : -((i - 1) * 0.49f), 0, 0);
    const float light = count == 3 && i != state.selection ? 0.45f : 1.0f;
    gl_.uniform3(tint_location_, light, light, light);
    gl_.draw_elements(GL_TRIANGLES, label_count_[i], GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(label_start_[i]) * sizeof(unsigned short)));
  }
  const int footer = count == 3 ? 3 : 4;
  gl_.uniform3(offset_location_, 0, 0, 0);
  gl_.uniform3(tint_location_, 0.7f, 0.7f, 0.7f);
  gl_.draw_elements(GL_TRIANGLES, label_count_[footer], GL_UNSIGNED_SHORT,
      reinterpret_cast<const void*>(static_cast<std::size_t>(label_start_[footer]) * sizeof(unsigned short)));
}

void Renderer::shutdown() {
  for (GpuMesh* gpu : {&board_gpu_, &current_gpu_, &next_gpu_, &marker_gpu_,
                       &preview_marker_gpu_, &hud_gpu_, &award_gpu_}) {
    if (gpu->index) gl_.delete_buffers(1, &gpu->index);
    if (gpu->vertex) gl_.delete_buffers(1, &gpu->vertex);
    *gpu = {};
  }
  if (textures_[0]) gl_.delete_textures(4, textures_.data());
  textures_ = {};
  if (terrain_program_) gl_.delete_program(terrain_program_);
  terrain_program_ = 0;
  if (index_buffer_) gl_.delete_buffers(1, &index_buffer_);
  if (vertex_buffer_) gl_.delete_buffers(1, &vertex_buffer_);
  if (program_) gl_.delete_program(program_);
  index_buffer_ = vertex_buffer_ = program_ = 0;
}

void Renderer::upload(GpuMesh& gpu, const TerrainMesh& mesh) {
  if (!gpu.vertex) gl_.gen_buffers(1, &gpu.vertex);
  if (!gpu.index) gl_.gen_buffers(1, &gpu.index);
  std::vector<unsigned short> indices;
  for (int group = 0; group < 5; ++group) {
    gpu.start[group] = static_cast<GLsizei>(indices.size());
    gpu.count[group] = static_cast<GLsizei>(mesh.indices[group].size());
    indices.insert(indices.end(), mesh.indices[group].begin(), mesh.indices[group].end());
  }
  gl_.bind_buffer(GL_ARRAY_BUFFER, gpu.vertex);
  gl_.buffer_data(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(TerrainVertex),
                  mesh.vertices.data(), GL_DYNAMIC_DRAW);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, gpu.index);
  gl_.buffer_data(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned short),
                  indices.data(), GL_DYNAMIC_DRAW);
}

void Renderer::draw_mesh(const GpuMesh& mesh, bool textured) {
  gl_.bind_buffer(GL_ARRAY_BUFFER, mesh.vertex);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, mesh.index);
  for (int attrib = 0; attrib < 4; ++attrib) gl_.enable_attrib(attrib);
  gl_.attrib_pointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, position)));
  gl_.attrib_pointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, uv)));
  gl_.attrib_pointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, normal)));
  gl_.attrib_pointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, color)));
  for (int group = 0; group < 5; ++group) {
    if (!mesh.count[group]) continue;
    const bool use_texture = textured && group < 4;
    gl_.uniform1(terrain_textured_, use_texture ? 1.0f : 0.0f);
    if (use_texture) gl_.bind_texture(GL_TEXTURE_2D, textures_[group]);
    gl_.draw_elements(GL_TRIANGLES, mesh.count[group], GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(mesh.start[group]) * sizeof(unsigned short)));
  }
}

void Renderer::draw_normal(const NormalFlow& flow, const Camera& camera, int width,
                           int height, float award_time) {
  if (width <= 0 || height <= 0) return;
  gl_.viewport(0, 0, width, height);
  gl_.clear_color(0.08f, 0.12f, 0.16f, 1.0f);
  gl_.clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  gl_.enable(GL_DEPTH_TEST);
  gl_.use_program(terrain_program_);
  gl_.active_texture(GL_TEXTURE0);
  const GameSession* game = flow.game();
  const bool legal = game && game->current() && game->can_place();
  const TurnForecast forecast = legal ? game->forecast() : TurnForecast{};
  const PlacementScore& preview_score = forecast.placement;
  const RegionMap regions = game ? analyze_regions(game->board()) : RegionMap{};
  const float f = 1.7320508f;
  const float aspect = static_cast<float>(width) / static_cast<float>(height);
  const Matrix projection = {f / aspect, 0, 0, 0, 0, f, 0, 0,
                             0, 0, -1.002002f, -1, 0, 0, -0.2002002f, 0};
  const Matrix mvp = multiply(projection, camera.view_matrix());
  gl_.uniform_matrix(terrain_mvp_, 1, GL_FALSE, mvp.data());
  gl_.uniform1(terrain_unlit_, 0.0f);
  gl_.uniform1(terrain_rotation_, 0.0f);
  gl_.uniform3(terrain_offset_, 0, 0, 0);
  gl_.uniform3(terrain_tint_, 1, 1, 1);
  if (game && (cached_seed_ != game->seed() || cached_draw_count_ != game->draw_count() ||
               cached_board_size_ != game->board().size())) {
    TerrainMesh board;
    for (const PlacedTile& placed : game->board())
      append_world_tile(board, make_textured_tile(placed.tile.edges, 1.0f, 0.28f),
                        placed.coord.q, placed.coord.r, placed.tile.rotation);
    upload(board_gpu_, board);
    if (game->current())
      upload(current_gpu_, make_textured_tile(game->current()->edges, 1.0f, 0.28f));
    if (game->next())
      upload(next_gpu_, make_textured_tile(game->next()->edges, 1.0f, 0.28f));
    cached_seed_ = game->seed();
    cached_draw_count_ = game->draw_count();
    cached_board_size_ = game->board().size();
  }
  const int panel = std::min(width / 5, height / 5);
  const int margin = std::max(6, height / 40);
  if (game) {
    draw_mesh(board_gpu_, true);
    TerrainMesh markers;
    for (std::size_t i=0;i<game->board().size();++i) {
      const PlacedTile& placed=game->board()[i];
      if (!placed.tile.quest || (placed.tile.quest->status != QuestStatus::Active &&
                                !placed.tile.quest->flag)) continue;
      const float x = 1.7320508f * (placed.coord.q + placed.coord.r * 0.5f);
      const float z = 1.5f * placed.coord.r;
      append_task_marker(markers, x, 0.30f, z,
                         game->highlight_tasks() ? 0.31f : 0.17f,
                         placed.tile.quest->terrain, game->highlight_tasks());
      if (game->highlight_tasks()) append_task_outline(markers, x, 0.32f, z);
    }
    if (game->highlight_tasks()) {
      for (std::size_t i=0;i<game->board().size();++i) {
        const PlacedTile& placed=game->board()[i];
        bool member=false;
        for(std::size_t anchor=0;anchor<game->board().size();++anchor) {
          const auto& marked=game->board()[anchor].tile.quest;
          if(!marked || (marked->status!=QuestStatus::Active && !marked->flag)) continue;
          member|=regions.region_for(i,marked->terrain)==regions.region_for(anchor,marked->terrain);
        }
        if(member) append_task_outline(markers,
            1.7320508f*(placed.coord.q+placed.coord.r*0.5f),0.34f,
            1.5f*placed.coord.r);
      }
    }
    if (game->current() && flow.page() == NormalPage::Playing) {
      const HexCoord cursor = game->cursor();
      gl_.uniform3(terrain_offset_, 1.7320508f * (cursor.q + cursor.r * 0.5f),
                   0.38f, 1.5f * cursor.r);
      gl_.uniform1(terrain_rotation_, -game->current()->rotation * 1.04719755f);
      if (game->can_place()) gl_.uniform3(terrain_tint_, 1.0f, 1.0f, 1.0f);
      else gl_.uniform3(terrain_tint_, 1.4f, 0.35f, 0.35f);
      draw_mesh(current_gpu_, true);
      if (game->current()->quest)
        append_task_marker(markers, 1.7320508f * (cursor.q + cursor.r * 0.5f),
                           0.69f, 1.5f * cursor.r,
                           game->highlight_tasks() ? 0.31f : 0.17f,
                           game->current()->quest->terrain, game->highlight_tasks());
      if (game->current()->quest && game->highlight_tasks())
        append_task_outline(markers, 1.7320508f * (cursor.q + cursor.r * 0.5f),
                            0.71f, 1.5f * cursor.r);
      if (legal) append_contact_markers(markers, cursor, preview_score);
      gl_.uniform1(terrain_rotation_, 0.0f);
      gl_.uniform3(terrain_offset_, 0, 0, 0);
      gl_.uniform3(terrain_tint_, 1, 1, 1);
    }
    if (!markers.vertices.empty()) {
      upload(marker_gpu_, markers);
      gl_.uniform1(terrain_unlit_, 1.0f);
      draw_mesh(marker_gpu_, false);
      gl_.uniform1(terrain_unlit_, 0.0f);
    }
    if (game->next() && flow.page() == NormalPage::Playing) {
      const int x = width - panel - margin, y = margin;
      gl_.enable(GL_SCISSOR_TEST);
      gl_.scissor(x, y, panel, panel);
      gl_.clear(GL_DEPTH_BUFFER_BIT);
      gl_.disable(GL_SCISSOR_TEST);
      gl_.viewport(x, y, panel, panel);
      TerrainMesh tray;
      rounded_panel(tray,-1,-1,2,2,.30f,1,pine);
      upload(hud_gpu_,tray);
      const Matrix tray_view = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
      gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,tray_view.data());
      gl_.disable(GL_DEPTH_TEST);
      gl_.uniform1(terrain_unlit_,1);
      draw_mesh(hud_gpu_,false);
      gl_.uniform1(terrain_unlit_,0);
      gl_.enable(GL_DEPTH_TEST);
      Camera preview;
      preview.target = {0, 0, 0};
      preview.distance = 3.35f;
      const Matrix preview_projection = {f, 0, 0, 0, 0, f, 0, 0,
                                         0, 0, -1.002002f, -1, 0, 0, -0.2002002f, 0};
      const Matrix preview_mvp = multiply(preview_projection, preview.view_matrix());
      gl_.uniform_matrix(terrain_mvp_, 1, GL_FALSE, preview_mvp.data());
      draw_mesh(next_gpu_, true);
      if (game->next()->quest) {
        TerrainMesh preview_marker;
        append_task_marker(preview_marker, 0, 0.30f, 0, 0.22f,
                           game->next()->quest->terrain, true);
        if (game->highlight_tasks()) append_task_outline(preview_marker, 0, 0.32f, 0);
        upload(preview_marker_gpu_, preview_marker);
        gl_.uniform1(terrain_unlit_, 1.0f);
        draw_mesh(preview_marker_gpu_, false);
        gl_.uniform1(terrain_unlit_, 0.0f);
      }
      gl_.viewport(0, 0, width, height);
    }
  }

  TerrainMesh hud;
  const std::array<float, 3> white{0.92f, 0.94f, 0.89f};
  const std::array<float, 3> gold{1.0f, 0.81f, 0.38f};
  const float px = 0.010f;
  auto line = [&](const std::string& text, float x, float y, bool selected = false) {
    append_text(hud, text, x, y, px, selected ? gold : white);
  };
  TerrainMesh award;
  if (flow.page() == NormalPage::Playing) {
    for (std::size_t i = 0; i <= game->board().size(); ++i) {
      const bool candidate=i==game->board().size();
      const Quest* q=candidate
          ? (game->current()&&game->current()->quest ? &*game->current()->quest : nullptr)
          : (game->board()[i].tile.quest ? &*game->board()[i].tile.quest : nullptr);
      if(!q || (q->status!=QuestStatus::Active && !q->flag)) continue;
      QuestProgress p=candidate?QuestProgress{}
          :quest_progress(game->board(),regions,i);
      const QuestOutcome* outcome=nullptr;
      if(legal) for(const auto& o:forecast.quests)
        if(o.tile_index==i) {outcome=&o;break;}
      const HexCoord c=candidate?game->cursor():game->board()[i].coord;
      float x, y;
      if (!project_tile(mvp, c, candidate ? 1.12f : .80f, x, y)) continue;
      const int remaining = q->flag ? (outcome ? outcome->open_edges : p.open_edges)
          : outcome ? outcome->remaining : candidate ? q->target : p.remaining;
      quest_badge(hud, x, y, aspect, *q, remaining, outcome);
    }
  }

  if (flow.page() == NormalPage::Entry) {
    line("NORMAL", -0.42f, 0.44f, true);
    int row = 0;
    if (game) {
      line("CONTINUE", -0.42f, 0.15f, flow.entry_selection() == row);
      ++row;
    }
    line("NEW RANDOM", -0.42f, 0.15f - row * 0.16f, flow.entry_selection() == row);
    ++row;
    line("ENTER SEED", -0.42f, 0.15f - row * 0.16f, flow.entry_selection() == row);
    line("A SELECT B BACK", -0.42f, -0.66f);
  } else if (flow.page() == NormalPage::SeedEntry) {
    line("ENTER SEED", -0.42f, 0.42f, true);
    line(flow.seed_text(), -0.42f, 0.12f);
    append_box(hud, -0.42f + flow.seed_digit_index() * 6 * px, 0.07f, 5 * px, 0.012f, gold);
    line("LEFT RIGHT DIGIT", -0.42f, -0.25f);
    line("UP DOWN CHANGE", -0.42f, -0.39f);
    line("A START B BACK", -0.42f, -0.63f);
  } else if (flow.page() == NormalPage::ConfirmNew) {
    line("REPLACE GAME", -0.45f, 0.20f, true);
    line("A YES B BACK", -0.45f, -0.16f);
  } else if (flow.page() == NormalPage::Playing) {
    const std::string total = std::to_string(game->score());
    const float scoreWidth = .14f + .05f * total.size();
    rounded_panel(hud,.96f-scoreWidth,.82f,scoreWidth,.12f,.06f,aspect,pine);
    append_text(hud,"*",.98f-scoreWidth,.85f,.008f,gold);
    append_text(hud,total,1.055f-scoreWidth,.85f,.0084f,parchment);

    const float dockCenter = 1.f - (panel + 2.f*margin)/width;
    const float dockTop = -1.f + 2.f*(panel+margin)/height;
    const std::string stock = "X" + std::to_string(game->remaining());
    rounded_panel(hud,dockCenter-.095f,-.935f,.19f,.072f,.034f,aspect,pine);
    append_text(hud,stock,dockCenter-stock.size()*.018f,-.922f,.006f,parchment);
    if (game->next() && game->next()->quest) {
      const Quest& next = *game->next()->quest;
      quest_badge(hud,dockCenter,dockTop-.025f,aspect,next,next.target);
    }
  } else if (flow.page() == NormalPage::Paused) {
    rounded_panel(hud,-.48f,-.42f,.96f,.87f,.055f,aspect,parchment);
    append_text(hud,"PAUSED",-.165f,.27f,.009f,ink);
    for (int i=0; i<2; ++i) {
      const float y = .065f - i*.16f;
      const bool selected = flow.pause_selection()==i;
      if (selected) rounded_panel(hud,-.33f,y-.03f,.66f,.12f,.04f,aspect,pine);
      const std::string label = i==0 ? "CONTINUE" : "MAIN MENU";
      append_text(hud,label,-static_cast<float>(label.size())*.023f,y,.0077f,selected ? parchment : ink);
    }
    std::ostringstream seed;
    seed << "SEED " << std::setw(8) << std::setfill('0') << game->seed()
         << "   RULES " << normal_rules_version;
    append_text(hud,seed.str(),-.36f,-.315f,.0052f,ink);
  } else {
    line("FINISHED", -0.34f, 0.24f, true);
    if (game) line("FINAL " + std::to_string(game->score()), -0.34f, 0.05f, true);
    if (game) line("TASKS " + std::to_string(game->completed_total()) +
        " NUMBER " + std::to_string(game->completed_quests()) +
        " FLAGS " + std::to_string(game->completed_flags()), -0.34f, -0.07f);
    line("A OR B BACK", -0.34f, -0.14f);
  }
  if (game && award_time > 0 && game->board().size() > 1 &&
      (flow.page() == NormalPage::Playing || flow.page() == NormalPage::Finished)) {
    float x, y;
    if (project_tile(mvp,game->board().back().coord,1.2f,x,y)) {
      const TurnAward& last = game->last_award();
      const std::string value = "+" + std::to_string(last.total_points());
      const float w = .065f + value.size()*.048f;
      x = std::clamp(x-w/2,-.98f,.98f-w);
      y += .10f + .15f*(1.f-award_time);
      rounded_panel(award,x,y,w,.096f,.048f,aspect,last.compact_points ? gold : Color{1,.87f,.58f});
      append_text(award,value,x+.033f,y+.020f,.008f,ink);
    }
  }
  upload(hud_gpu_, hud);
  const Matrix identity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  gl_.disable(GL_DEPTH_TEST);
  gl_.uniform_matrix(terrain_mvp_, 1, GL_FALSE, identity.data());
  gl_.uniform1(terrain_unlit_, 1.0f);
  gl_.uniform1(terrain_rotation_, 0.0f);
  gl_.uniform3(terrain_offset_, 0, 0, 0);
  gl_.uniform3(terrain_tint_, 1, 1, 1);
  draw_mesh(hud_gpu_, false);
  if (!award.vertices.empty()) {
    upload(award_gpu_,award);
    gl_.enable(GL_BLEND);
    gl_.blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    gl_.uniform1(terrain_opacity_,std::min(1.f,award_time*4.f));
    draw_mesh(award_gpu_,false);
    gl_.uniform1(terrain_opacity_,1);
    gl_.disable(GL_BLEND);
  }
  gl_.enable(GL_DEPTH_TEST);
}
