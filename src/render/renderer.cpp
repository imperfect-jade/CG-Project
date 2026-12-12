#include "renderer.hpp"
#include "audio/music.hpp"
#include "bitmap_font.hpp"
#include "pack_glyphs.hpp"
#include "scene/decoration.hpp"
#include <cctype>
#include <string_view>
#include "game/rules.hpp"
#define STBI_WINDOWS_UTF8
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
#include <limits>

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

void append_label(Mesh& mesh, const char* word, float center_x, float bottom_y, float pixel) {
  const std::size_t length = std::char_traits<char>::length(word);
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

void append_contact_markers(TerrainMesh& mesh, HexCoord coord, const PlacementScore& score,
                            bool joined) {
  constexpr float pi = 3.14159265358979323846f;
  const float x = 1.7320508f * (coord.q + coord.r * 0.5f);
  const float z = 1.5f * coord.r;
  for (int direction = 0; direction < 6; ++direction) {
    if (!joined && score.edges[direction] == 0) continue;
    const float a = (direction + 0.5f) * pi / 3.0f;
    const float b = (direction + 1.5f) * pi / 3.0f;
    const auto point = [&](float t, float radius) {
      const float dx = (1-t) * std::cos(a) + t * std::cos(b);
      const float dz = (1-t) * std::sin(a) + t * std::sin(b);
      return std::array<float, 3>{x + radius * dx, joined ? .155f : .54f, z + radius * dz};
    };
    std::array<float,3> color{1.f, .97f, .75f};
    if (score.edges[direction] > 0) color = {.31f, .95f, .45f};
    if (score.edges[direction] < 0) color = {1.f, .36f, .31f};
    if (joined) {
      // Mark the corners and leave the water across the shared edge visible.
      for (float t : {0.f, .80f})
        append_surface_quad(mesh, {{point(t,.945f), point(t+.2f,.945f),
                                    point(t,1.f), point(t+.2f,1.f)}}, color);
    } else {
      append_surface_quad(mesh, {{point(0,.78f), point(1,.78f),
                                  point(0,.92f), point(1,.92f)}}, color);
    }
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
  LOAD(get_error, glGetError)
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
  LOAD(draw_arrays, glDrawArrays)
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
  const char* labels[] = {"NORMAL", "CREATIVE", "SETTINGS", "EXIT", "A ENTER B BACK", "B BACK"};
  for (int i = 0; i < 6; ++i) {
    label_start_[i] = static_cast<GLsizei>(combined.indices.size());
    append_label(combined, labels[i], i < 4 ? (i-1.5f)*.46f : 0.f, i < 4 ? -.59f : -.84f, i < 4 ? .0078f : .010f);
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
  diffuse_ = gl_.get_uniform(terrain_program_, "u_diffuse");
  specular_ = gl_.get_uniform(terrain_program_, "u_specular");
  eye_ = gl_.get_uniform(terrain_program_, "u_eye");
  terrain_opacity_ = gl_.get_uniform(terrain_program_, "u_opacity");
  gl_.use_program(terrain_program_);
  gl_.uniform1(terrain_opacity_, 1);
  gl_.uniform1i(gl_.get_uniform(terrain_program_, "u_texture"), 0);
  const auto assets = std::filesystem::u8path(asset_dir);
  std::ifstream font(assets/"fonts"/"title-glyphs.bin",std::ios::binary);
  title_glyphs_.resize(65536*32);
  if (!font.read(reinterpret_cast<char*>(title_glyphs_.data()),title_glyphs_.size())) {
    error = "Missing song title font"; shutdown(); return false;
  }
  TerrainMesh quad;
  for (int i=0; i<4; ++i) {
    const float u=i%2, v=i/2;
    quad.vertices.push_back({{2*u-1,2*v-1,0},{u,1-v},{0,1,0},{1,1,1}});
  }
  quad.indices[0]={0,1,2,1,3,2};
  upload(backdrop_quad_,quad);
  packs_ = discover_art_packs(assets/"packs");
  layout_ = assets/"layouts"/"countryside.json";
  preference_ = assets.parent_path()/"selected_pack.txt";
  std::string preferred = "cozy";
  std::ifstream settings(preference_);
  if (settings) std::getline(settings,preferred);
  for (const auto& id : {preferred,std::string("cozy"),std::string("orchard")}) {
    for (int i=0; i<static_cast<int>(packs_.size()); ++i) {
      if (packs_[i].id != id || !activate_pack(i,error)) continue;
      if (id != preferred) pack_message_ = "SAVED PACK UNAVAILABLE";
      return true;
    }
  }
  if (error.empty()) error = "No usable built-in terrain pack";
  shutdown();
  return false;
}

bool Renderer::activate_pack(int index, std::string& error) {
  const ArtPack& pack = packs_[index];
  if (!pack.error.empty()) { error = pack.error; return false; }
  decltype(textures_) staged{};
  float aspect = 0;
  for (std::size_t i=0; i<staged.size(); ++i) {
    const bool board = i==4;
    const auto& path = i<4 ? pack.terrain[i].texture :
                       board ? pack.board_background : pack.bank_texture;
    if (path.empty()) continue;
    gl_.gen_textures(1,&staged[i]);
    int width, height, channels;
    auto* pixels = stbi_load(path.u8string().c_str(),&width,&height,&channels,4);
    if (!pixels || (!board && ((width & (width-1)) || (height & (height-1))))) {
      error = board ? "Invalid board PNG" : "Invalid repeatable PNG";
      stbi_image_free(pixels);
      gl_.delete_textures(staged.size(),staged.data());
      return false;
    }
    if (board) aspect = static_cast<float>(width)/height;
    gl_.bind_texture(GL_TEXTURE_2D,staged[i]);
    gl_.tex_image(GL_TEXTURE_2D,0,GL_RGBA,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    stbi_image_free(pixels);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, board ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, board ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    if (gl_.get_error() != GL_NO_ERROR) {
      error = "Texture upload failed";
      gl_.delete_textures(staged.size(),staged.data());
      return false;
    }
  }
  PropBuffers props;
  try {
    const auto defaults = std::find_if(packs_.begin(),packs_.end(),
        [](const ArtPack& entry){ return entry.id=="cozy"; });
    auto meshes = build_decorations(layout_,pack,defaults==packs_.end() ? pack : *defaults);
    for (const auto& entry : meshes) {
      auto& gpu = props[entry.first];
      const auto& vertices = entry.second;
      gl_.gen_buffers(1,&gpu.vertex);
      gl_.bind_buffer(GL_ARRAY_BUFFER,gpu.vertex);
      gl_.buffer_data(GL_ARRAY_BUFFER,vertices.size()*sizeof(TerrainVertex),vertices.data(),GL_STATIC_DRAW);
      if (gl_.get_error()!=GL_NO_ERROR) throw std::runtime_error("Decoration upload failed");
      gpu.count = static_cast<GLsizei>(vertices.size());
    }
  } catch (const std::exception& ex) {
    release_decorations(props);
    gl_.delete_textures(staged.size(),staged.data());
    error = ex.what();
    return false;
  }
  props.swap(decorations_);
  release_decorations(props);
  backdrop_aspect_=aspect;
  textures_.swap(staged);
  gl_.delete_textures(staged.size(),staged.data());
  active_pack_ = index;
  return true;
}

namespace {
// Keep the existing HUD font and add the ideographs used by the shipped manifests.
void pack_name(TerrainMesh& mesh, const ArtPack& pack, float x, float y, Color color) {
  std::string_view name = pack.name.empty() ? pack.id : pack.name;
  for (float start=x; !name.empty() && x-start < 1.1f;) {
    if (static_cast<unsigned char>(name.front()) < 128) {
      append_text(mesh,std::string(1,static_cast<char>(std::toupper(name.front()))),x,y,.006f,color);
      name.remove_prefix(1);
      x += .037f;
      continue;
    }
    const PackGlyph* glyph = nullptr;
    for (const auto& candidate : pack_glyphs)
      if (name.substr(0,std::string_view(candidate.utf8).size()) == candidate.utf8) { glyph=&candidate; break; }
    if (!glyph) { append_text(mesh,"?",x,y,.006f,color); break; }
    constexpr float step = .0030f;
    for (int row=0; row<22; ++row) {
      const auto bits = glyph->rows[row];
      for (int col=0; col<22;) {
        if (!(bits & (1u<<col))) { ++col; continue; }
        const int left = col++;
        while (col<22 && (bits & (1u<<col))) ++col;
        append_box(mesh,x+step*left,y+step*(21-row),(col-left)*step,step,color);
      }
    }
    x += 23*step;
    name.remove_prefix(std::string_view(glyph->utf8).size());
  }
}
}

void Renderer::backdrop(int width, int height, float brightness) {
  gl_.viewport(0,0,width,height);
  gl_.clear_color(.10f,.13f,.18f,1);
  gl_.clear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  if (!textures_[4]) return;
  const float ratio = backdrop_aspect_*height/width;
  const Matrix cover = {std::max(1.f,ratio),0,0,0, 0,std::max(1.f,1.f/ratio),0,0,
                        0,0,1,0, 0,0,0,1};
  gl_.disable(GL_DEPTH_TEST);
  gl_.use_program(terrain_program_);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,cover.data());
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,brightness,brightness,brightness);
  gl_.uniform3(eye_,0,3,0);
  gl_.uniform3(diffuse_,1,1,1);
  gl_.uniform1(specular_,0);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform1(terrain_textured_,1);
  gl_.active_texture(GL_TEXTURE0);
  gl_.bind_texture(GL_TEXTURE_2D,textures_[4]);
  bind_vertices(backdrop_quad_.vertex);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER,backdrop_quad_.index);
  gl_.draw_elements(GL_TRIANGLES,6,GL_UNSIGNED_SHORT,nullptr);
  gl_.enable(GL_DEPTH_TEST);
}

void Renderer::draw_settings(const AppState& state, const Music& music, int width, int height) {
  if (width<=0 || height<=0) return;
  const float aspect = static_cast<float>(width)/height;
  gl_.viewport(0,0,width,height);
  gl_.disable(GL_DEPTH_TEST);
  gl_.use_program(terrain_program_);
  const Matrix identity = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,identity.data());
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform3(eye_,0,3,0);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_unlit_,1);
  TerrainMesh panel;
  rounded_panel(panel,-.76f,-.76f,1.52f,1.52f,.06f,aspect,parchment);
  TerrainMesh swatches;
  if (state.screen == Screen::Materials) {
    material_panel(panel,swatches,aspect);
  } else if (state.screen == Screen::Music) {
    music_panel(panel,music,state.music_row,aspect);
  } else if (state.screen == Screen::Controls) {
    append_text(panel,"CONTROLS",-.63f,.55f,.009f,ink);
    const char* bindings[][2] = {
      {"LEFT STICK","MOVE TILE"},{"RIGHT STICK","PAN CAMERA"},{"UP DOWN","ZOOM"},
      {"LEFT RIGHT","ORBIT CAMERA"},{"L1 R1","ROTATE TILE"},{"A","PLACE TILE"},
      {"Y","MARK QUESTS"},{"B","PAUSE"}
    };
    for (int i=0; i<8; ++i) {
      const float y=.34f-.12f*i;
      append_text(panel,bindings[i][0],-.60f,y,.0065f,pine);
      append_text(panel,bindings[i][1],.02f,y,.0065f,ink);
    }
    append_text(panel,"B BACK",-.60f,-.65f,.0055f,ink);
  } else {
    append_text(panel,"SETTINGS",-.63f,.55f,.009f,ink);
    const char* labels[]={"MUSIC","MATERIALS","CONTROLS"};
    for (int i=0; i<3; ++i) {
      const float y=.29f-.19f*i;
      const bool selected=state.settings_selection==i;
      if (selected) rounded_panel(panel,-.65f,y-.035f,1.30f,.14f,.035f,aspect,pine);
      const Color color=selected?parchment:ink;
      append_text(panel,labels[i],-.58f,y,.008f,color);
      if (i==0) append_text(panel,music.enabled()?"ON":"OFF",.40f,y,.008f,color);
    }
    if (music.enabled()) append_text(panel,music.status(),-.60f,-.36f,.0065f,ink);
    append_text(panel,"A OPEN    B BACK",-.60f,-.65f,.0055f,ink);
  }
  upload(hud_gpu_,panel);
  draw_mesh(hud_gpu_,false);
  if (!swatches.vertices.empty()) {
    upload(hud_gpu_,swatches);
    draw_mesh(hud_gpu_,true);
  }
  gl_.enable(GL_DEPTH_TEST);
}

void Renderer::music_panel(TerrainMesh& panel, const Music& music, int row, float aspect) {
  append_text(panel,"MUSIC",-.63f,.60f,.009f,ink);
  auto highlight = [&](int item, float y) {
    if (row!=item) return ink;
    rounded_panel(panel,-.66f,y-.017f,1.32f,.097f,.02f,aspect,pine);
    return parchment;
  };
  const auto power = highlight(0,.43f);
  append_text(panel,"PLAYBACK",-.61f,.43f,.007f,power);
  append_text(panel,music.enabled()?"ON":"OFF",.39f,.43f,.007f,power);
  const auto mode = highlight(1,.31f);
  append_text(panel,"MODE",-.61f,.31f,.007f,mode);
  append_text(panel,music.repeats_one()?"REPEAT ONE":"IN ORDER",.16f,.31f,.0068f,mode);

  constexpr int visible = 7;
  const int first = std::max(0,row-2-visible+1);
  for (int i=first; i<std::min(first+visible,music.count()); ++i) {
    const float y=.13f-(i-first)*.115f;
    const auto color=highlight(i+2,y);
    append_text(panel,std::to_string(i+1),-.61f,y+.007f,.0055f,color);
    if (music.enabled() && i==music.current()) append_box(panel,-.68f,y+.004f,.015f,.055f,pine);
    const auto title=music.title(i);
    constexpr float px=.0038f;
    const auto advance=[](char32_t ch){return ch<128 ? 10 : 16;};
    int length=0;
    for (auto ch : title) length += advance(ch);
    constexpr float left=-.51f, right=.61f;
    const float excess=std::max(0.f,length*px-(right-left));
    const float shift=(row==i+2 && excess>0)
        ? std::clamp(std::fmod(SDL_GetTicks()*.00020f,excess+.40f)-.20f,0.f,excess) : 0.f;
    float x=left-shift;
    for (char32_t ch : title) {
      const auto* glyph=&title_glyphs_[32*(ch<65536 ? ch : U'?')];
      for (int r=0;r<16;++r) {
        for (int c=0;c<16;) {
          auto filled=[&](int col){return glyph[r*2+col/8] & (128>>(col%8));};
          if (!filled(c)) { ++c; continue; }
          const int start=c++;
          while (c<16 && filled(c)) ++c;
          const float x0=std::max(left,x+px*start), x1=std::min(right,x+px*c);
          if (x1>x0) append_box(panel,x0,y+(15-r)*px*aspect,x1-x0,px*aspect,color);
        }
      }
      x+=px*advance(ch);
      if (x>=right) break;
    }
  }
  if (music.count()==0 || (music.enabled() && music.current()<0))
    append_text(panel,music.status().empty()?"NO MP3 FILES":music.status(),-.60f,.21f,.0055f,ink);
  append_text(panel,row<2?"A CHANGE    B BACK":"A PLAY    B BACK",-.60f,-.69f,.0055f,ink);
}

void Renderer::material_panel(TerrainMesh& panel, TerrainMesh& swatches, float aspect) {
  append_text(panel,"MATERIAL PACKS",-.63f,.55f,.009f,ink);
  const int first = std::max(0,selected_pack_-2);
  for (int i=first; i<std::min(first+3,static_cast<int>(packs_.size())); ++i) {
    const float y=.30f-.17f*(i-first);
    const bool selected=i==selected_pack_;
    if (selected) rounded_panel(panel,-.65f,y-.025f,1.30f,.12f,.035f,aspect,pine);
    const Color color=selected?parchment:ink;
    pack_name(panel,packs_[i],-.58f,y,color);
    if (i==active_pack_ || !packs_[i].error.empty())
      append_text(panel,i==active_pack_?"ACTIVE":"INVALID",.35f,y+.008f,.0057f,color);
  }
  append_text(panel,"ACTIVE SURFACES",-.61f,-.20f,.0055f,ink);
  const char* labels[]={"GRASS","FOREST","WATER","VILLAGE"};
  for (int i=0;i<4;++i) {
    const float x=-.60f+.31f*i;
    const auto base=static_cast<unsigned short>(swatches.vertices.size());
    for (int corner=0;corner<4;++corner) {
      const float u=corner&1, v=(corner>>1)&1;
      swatches.vertices.push_back({{x+u*.25f,-.43f+v*.17f,0},{u,v},{0,1,0},{1,1,1}});
    }
    auto& indices=swatches.indices[i];
    for (int corner : {0,1,2,1,3,2}) indices.push_back(base+corner);
    append_text(panel,labels[i],x,-.50f,.005f,ink);
  }
  std::string note=pack_message_.empty()?"A APPLY    B BACK":pack_message_;
  for (char& ch:note) ch=static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  append_text(panel,note.substr(0,38),-.60f,-.65f,.005f,ink);

}

void Renderer::move_material(int step) {
  const int count = static_cast<int>(packs_.size());
  selected_pack_ = (selected_pack_+step+count)%count;
  pack_message_.clear();
}

void Renderer::choose_material() {
  if (!activate_pack(selected_pack_,pack_message_)) return;
  std::ofstream settings(preference_);
  settings << packs_[active_pack_].id << '\n';
  settings.close();
  pack_message_ = settings ? "" : "PREFERENCE WRITE FAILED";
}

void Renderer::draw(const AppState& state, const NormalFlow& flow, const Camera& camera,
                    int width, int height, float award_time, const Music& music) {
  if (width<=0 || height<=0) return;
  backdrop(width,height,state.screen == Screen::Menu || state.screen == Screen::Creative ? .48f : 1.f);
  if (state.screen == Screen::Music || state.screen == Screen::Settings || state.screen == Screen::Controls || state.screen == Screen::Materials) {
    draw_settings(state,music,width,height);
    return;
  }
  if (state.screen == Screen::Normal) { draw_normal(flow, camera, width, height, award_time); return; }
  if (width <= 0 || height <= 0) return;
  gl_.viewport(0, 0, width, height);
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
  const int count = state.screen == Screen::Menu ? 4 : 1;
  for (int i = 0; i < count; ++i) {
    gl_.uniform3(offset_location_, count == 4 ? (i - 1.5f) * 1.85f : 0.0f, 0, 0);
    const float shade = count == 4 && i != state.selection ? 0.48f : 1.0f;
    const float red = state.screen == Screen::Creative || (count == 4 && i == 1) ? 0.83f : 1.0f;
    const float blue = state.screen == Screen::Creative || (count == 4 && i == 1) ? 1.3f : 1.0f;
    gl_.uniform3(tint_location_, shade * red, shade, shade * blue);
    gl_.draw_elements(GL_TRIANGLES, index_count_, GL_UNSIGNED_SHORT, nullptr);
  }
  const Matrix identity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  gl_.uniform_matrix(mvp_location_, 1, GL_FALSE, identity.data());
  const int first = count == 4 ? 0 : 1;
  const int last = count == 4 ? 4 : 2;
  for (int i = first; i < last; ++i) {
    gl_.uniform3(offset_location_, count == 4 ? 0.0f : -((i - 1.5f) * .46f), 0, 0);
    const float light = count == 4 && i != state.selection ? 0.45f : 1.0f;
    gl_.uniform3(tint_location_, light, light, light);
    gl_.draw_elements(GL_TRIANGLES, label_count_[i], GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(label_start_[i]) * sizeof(unsigned short)));
  }
  const int footer = count == 4 ? 4 : 5;
  gl_.uniform3(offset_location_, 0, 0, 0);
  gl_.uniform3(tint_location_, 0.7f, 0.7f, 0.7f);
  gl_.draw_elements(GL_TRIANGLES, label_count_[footer], GL_UNSIGNED_SHORT,
      reinterpret_cast<const void*>(static_cast<std::size_t>(label_start_[footer]) * sizeof(unsigned short)));
}

void Renderer::release_decorations(PropBuffers& buffers) {
  for (auto& entry : buffers) gl_.delete_buffers(1,&entry.second.vertex);
  buffers.clear();
}

void Renderer::shutdown() {
  release_decorations(decorations_);
  auto release = [&](GpuMesh& gpu) {
    if (gpu.index) gl_.delete_buffers(1, &gpu.index);
    if (gpu.vertex) gl_.delete_buffers(1, &gpu.vertex);
    gpu = {};
  };
  for (auto& gpu : board_batches_) release(gpu);
  board_batches_.clear();
  board_batch_count_ = 0;
  for (GpuMesh* gpu : {&current_gpu_, &next_gpu_, &marker_gpu_,
                       &hud_gpu_, &award_gpu_, &backdrop_quad_}) release(*gpu);
  if (textures_[0]) gl_.delete_textures(textures_.size(), textures_.data());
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
  for (int group = 0; group < terrain_groups; ++group) {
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

void Renderer::bind_vertices(GLuint buffer) {
  gl_.bind_buffer(GL_ARRAY_BUFFER,buffer);
  for (int attrib = 0; attrib < 4; ++attrib) gl_.enable_attrib(attrib);
  gl_.attrib_pointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, position)));
  gl_.attrib_pointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, uv)));
  gl_.attrib_pointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, normal)));
  gl_.attrib_pointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(TerrainVertex),
                     reinterpret_cast<void*>(offsetof(TerrainVertex, color)));
}

void Renderer::draw_decorations(const Tile& tile) {
  const auto pose = decoration_pose(tile);
  draw_props(pose.key,pose.rotation);
}

void Renderer::draw_props(const std::string& key, int rotation) {
  const auto& props = decorations_.at(key);
  gl_.uniform1(terrain_rotation_, rotation * 1.04719755f);
  bind_vertices(props.vertex);
  gl_.uniform1(terrain_textured_,0);
  gl_.uniform3(diffuse_,1,1,1);
  gl_.uniform1(specular_,0);
  gl_.draw_arrays(GL_TRIANGLES,0,props.count);
}

void Renderer::draw_mesh(const GpuMesh& mesh, bool textured) {
  bind_vertices(mesh.vertex);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, mesh.index);
  for (int group = 0; group < terrain_groups; ++group) {
    if (!mesh.count[group]) continue;
    const bool bank = group == bank_group && textures_[bank_group];
    const bool use_texture = textured && (group < 4 || bank);
    gl_.uniform1(terrain_textured_, use_texture ? 1.0f : 0.0f);
    if (use_texture && bank) {
      gl_.uniform3(diffuse_,1,1,1);
      gl_.uniform1(specular_,0);
      gl_.bind_texture(GL_TEXTURE_2D,textures_[bank_group]);
    } else if (use_texture) {
      const auto& surface = packs_[active_pack_].terrain[group];
      gl_.uniform3(diffuse_,surface.diffuse[0],surface.diffuse[1],surface.diffuse[2]);
      gl_.uniform1(specular_,surface.specular);
      gl_.bind_texture(GL_TEXTURE_2D,textures_[group]);
    } else {
      if (group==bank_group) gl_.uniform3(diffuse_,.96f,.83f,.63f);
      else gl_.uniform3(diffuse_,1,1,1);
      gl_.uniform1(specular_,0);
    }
    gl_.draw_elements(GL_TRIANGLES, mesh.count[group], GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(mesh.start[group]) * sizeof(unsigned short)));
  }
}

void Renderer::prepare_tiles(const GameSession& game, bool joined) {
  const bool changed = cached_seed_ != game.seed() || cached_draw_count_ != game.draw_count() ||
                       cached_board_size_ != game.board().size();
  std::array<char, 6> edges{};
  if (game.current())
    for (int d = 0; d < 6; ++d) edges[d] = game.current()->edge(d);
  const bool new_shape = changed || edges != cached_edges_ || joined != cached_joined_;
  if (changed || joined != cached_joined_ ||
      (joined && (new_shape || !(cached_cursor_ == game.cursor())))) {
    // Include both banks in the same preview. Moving away or pausing restores
    // the board from the placed tiles alone.
    auto placed = game.board();
    if (joined) placed.push_back({game.cursor(), *game.current()});
    // Detailed shorelines can exhaust GLES2's 16-bit indices on long boards.
    constexpr std::size_t capacity = 1u + std::numeric_limits<unsigned short>::max();
    TerrainMesh board;
    board_batch_count_ = 0;
    shores_.clear();
    auto flush = [&] {
      if (board_batch_count_ == board_batches_.size()) board_batches_.emplace_back();
      upload(board_batches_[board_batch_count_++], board);
      board = {};
    };
    for (const auto& piece : placed) {
      const auto contacts = score_placement(placed, piece.coord, piece.tile);
      for (int d=0; d<6; ++d)
        if (const auto* key = shoreline_layout(piece.tile,contacts,d))
          shores_.push_back({piece.coord,key,5-d});
      const auto mesh = make_textured_tile(piece.tile, 1.f, .28f, contacts);
      if (board.vertices.size()+mesh.vertices.size() > capacity) flush();
      append_world_tile(board, mesh, piece.coord.q, piece.coord.r, 0);
    }
    if (!board.vertices.empty()) flush();
  }
  if (new_shape && !joined && game.current())
    upload(current_gpu_, make_textured_tile(*game.current(), 1.f, .28f));
  if (changed && game.next())
    upload(next_gpu_, make_textured_tile(*game.next(), 1.f, .28f));
  cached_seed_ = game.seed();
  cached_draw_count_ = game.draw_count();
  cached_board_size_ = game.board().size();
  cached_cursor_ = game.cursor();
  cached_edges_ = edges;
  cached_joined_ = joined;
}

void Renderer::draw_normal(const NormalFlow& flow, const Camera& camera, int width,
                           int height, float award_time) {
  if (width <= 0 || height <= 0) return;
  gl_.viewport(0, 0, width, height);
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
  const Matrix view = camera.view_matrix();
  const Matrix mvp = multiply(projection, view);
  gl_.uniform3(eye_,camera.target[0]+view[2]*camera.distance,
               camera.target[1]+view[6]*camera.distance,camera.target[2]+view[10]*camera.distance);
  gl_.uniform_matrix(terrain_mvp_, 1, GL_FALSE, mvp.data());
  gl_.uniform1(terrain_unlit_, 0.0f);
  gl_.uniform1(terrain_rotation_, 0.0f);
  gl_.uniform3(terrain_offset_, 0, 0, 0);
  gl_.uniform3(terrain_tint_, 1, 1, 1);
  const auto& mouths = preview_score.lake_mouths;
  const bool joined = legal && flow.page() == NormalPage::Playing &&
      (game->current()->is_river() || std::any_of(mouths.begin(), mouths.end(), [](bool m) { return m; }));
  const int panel = std::min(width / 5, height / 5);
  const int margin = std::max(6, height / 40);
  if (game) {
    prepare_tiles(*game, joined);
    for (std::size_t i=0; i<board_batch_count_; ++i) draw_mesh(board_batches_[i], true);
    for (const auto& placed : game->board()) {
      gl_.uniform3(terrain_offset_,1.7320508f*(placed.coord.q+.5f*placed.coord.r),0,1.5f*placed.coord.r);
      draw_decorations(placed.tile);
    }
    for (const auto& shore : shores_) {
      gl_.uniform3(terrain_offset_,1.7320508f*(shore.coord.q+.5f*shore.coord.r),0,1.5f*shore.coord.r);
      draw_props(shore.key,shore.rotation);
    }
    gl_.uniform3(terrain_offset_,0,0,0);
    gl_.uniform1(terrain_rotation_,0);
    TerrainMesh markers;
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
      const float lift = joined ? 0.f : .38f;
      gl_.uniform3(terrain_offset_, 1.7320508f * (cursor.q + cursor.r * 0.5f),
                   lift, 1.5f * cursor.r);
      if (!legal) gl_.uniform3(terrain_tint_, 1.4f, 0.35f, 0.35f);
      if (!joined) draw_mesh(current_gpu_, true);
      draw_decorations(*game->current());
      if (game->current()->quest && game->highlight_tasks())
        append_task_outline(markers, 1.7320508f * (cursor.q + cursor.r * 0.5f),
                            lift + .33f, 1.5f * cursor.r);
      if (legal) append_contact_markers(markers, cursor, preview_score, joined);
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
      const int layers = std::min(game->stock(), 3);
      constexpr float tileHeight = .28f;
      Camera preview;
      preview.target = {0, -.5f * layers * tileHeight, 0};
      preview.distance = 2.85f;
      const Matrix preview_projection = {f, 0, 0, 0, 0, f, 0, 0,
                                         0, 0, -1.002002f, -1, 0, 0, -0.2002002f, 0};
      const Matrix preview_view = preview.view_matrix();
      const Matrix preview_mvp = multiply(preview_projection, preview_view);
      gl_.uniform3(eye_,preview.target[0]+preview_view[2]*preview.distance,
                   preview.target[1]+preview_view[6]*preview.distance,preview.target[2]+preview_view[10]*preview.distance);
      gl_.uniform_matrix(terrain_mvp_, 1, GL_FALSE, preview_mvp.data());
      // The lower tiles show only their wooden edges; the top is the actual next draw.
      for (int layer = layers; layer > 0; --layer) {
        gl_.uniform3(terrain_offset_, .045f * layer, -tileHeight * layer, 0);
        gl_.uniform3(terrain_tint_, .78f, .71f, .60f);
        draw_mesh(next_gpu_, false);
      }
      gl_.uniform3(terrain_offset_, 0, 0, 0);
      gl_.uniform3(terrain_tint_, 1, 1, 1);
      draw_mesh(next_gpu_, true);
      draw_decorations(*game->next());
      gl_.viewport(0, 0, width, height);
    }
  }

  TerrainMesh hud;
  const Color gold{1.0f, 0.81f, 0.38f};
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
      if (!project_tile(mvp, c, candidate && !joined ? 1.12f : .80f, x, y)) continue;
      const int remaining = q->flag ? (outcome ? outcome->open_edges : p.open_edges)
          : outcome ? outcome->remaining : candidate ? q->target : p.remaining;
      quest_badge(hud, x, y, aspect, *q, remaining, outcome);
    }
  }

  const bool paused = flow.page() == NormalPage::Paused;
  const bool finished = flow.page() == NormalPage::Finished;
  if (flow.page() != NormalPage::Playing) {
    const float bottom = finished ? -.56f : -.42f;
    rounded_panel(hud,-.48f,bottom,.96f,.45f-bottom,.055f,aspect,parchment);
  }
  auto centered_text = [&](const std::string& label, float y, float pixel, Color color) {
    append_text(hud,label,-.5f*(6*label.size()-1)*pixel,y,pixel,color);
  };
  auto dialog_button = [&](const std::string& label, float y, bool selected) {
    if (selected) rounded_panel(hud,-.33f,y-.03f,.66f,.12f,.04f,aspect,pine);
    centered_text(label,y,.0077f,selected ? parchment : ink);
  };
  if (flow.page() == NormalPage::Entry) {
    centered_text("NORMAL",.28f,.009f,ink);
    const int first_new = game ? 1 : 0;
    const float first_y = game ? .105f : .055f;
    if (game) dialog_button("CONTINUE",first_y,flow.entry_selection()==0);
    dialog_button("NEW RANDOM",first_y-.15f*first_new,flow.entry_selection()==first_new);
    dialog_button("ENTER SEED",first_y-.15f*(first_new+1),flow.entry_selection()==first_new+1);
    centered_text("A SELECT    B BACK",-.34f,.0056f,ink);
  } else if (flow.page() == NormalPage::SeedEntry) {
    centered_text("ENTER SEED",.28f,.009f,ink);
    const std::string digits = flow.seed_text();
    constexpr float step = .092f;
    for (int i=0; i<8; ++i) {
      const float x = (i-3.5f)*step;
      const bool active = i==flow.seed_digit_index();
      rounded_panel(hud,x-.041f,-.035f,.082f,.16f,.018f,aspect,
                    active ? pine : Color{.88f,.83f,.70f});
      append_text(hud,digits.substr(i,1),x-.025f,.010f,.010f,active ? parchment : ink);
    }
    centered_text("LEFT RIGHT  SELECT DIGIT",-.15f,.0053f,ink);
    centered_text("UP DOWN  CHANGE VALUE",-.225f,.0053f,ink);
    centered_text("A START    B BACK",-.34f,.0056f,ink);
  } else if (flow.page() == NormalPage::ConfirmNew) {
    centered_text("REPLACE GAME",.28f,.009f,ink);
    centered_text("STARTING A NEW GAME",.105f,.0062f,ink);
    centered_text("REPLACES THIS RUN",.02f,.0062f,ink);
    dialog_button("A REPLACE",-.16f,true);
    centered_text("B BACK",-.34f,.0056f,ink);
  } else if (flow.page() == NormalPage::Playing) {
    const std::string total = std::to_string(game->score());
    const std::string pending = joined ? "+" + std::to_string(forecast.total_points()) : "";
    const float extra = joined ? .03f + .036f * pending.size() : 0.f;
    const float scoreWidth = .14f + .05f * total.size() + extra;
    rounded_panel(hud,.96f-scoreWidth,.82f,scoreWidth,.12f,.06f,aspect,pine);
    append_text(hud,"*",.98f-scoreWidth,.85f,.008f,gold);
    append_text(hud,total,1.055f-scoreWidth,.85f,.0084f,parchment);
    if (joined) append_text(hud,pending,.953f-extra,.858f,.006f,{.70f,.91f,.77f});

    const float dockCenter = 1.f - (panel + 2.f*margin)/width;
    const float dockTop = -1.f + 2.f*(panel+margin)/height;
    const std::string stock = "X" + std::to_string(game->remaining());
    append_text(hud,stock,dockCenter-stock.size()*.018f+.003f,-.926f,.006f,ink);
    append_text(hud,stock,dockCenter-stock.size()*.018f,-.922f,.006f,parchment);
    if (game->next() && game->next()->quest) {
      const Quest& next = *game->next()->quest;
      quest_badge(hud,dockCenter,dockTop-.025f,aspect,next,next.target);
    }
  } else if (paused) {
    append_text(hud,"PAUSED",-.165f,.27f,.009f,ink);
    dialog_button("CONTINUE",.065f,flow.pause_selection()==0);
    dialog_button("MAIN MENU",-.095f,flow.pause_selection()==1);
    std::ostringstream seed;
    seed << "SEED " << std::setw(8) << std::setfill('0') << game->seed()
         << "   RULES " << normal_rules_version;
    append_text(hud,seed.str(),-.36f,-.315f,.0052f,ink);
  } else if (finished) {
    append_text(hud,"FINAL SCORE",-.231f,.30f,.007f,ink);
    const std::string score = std::to_string(game->score());
    append_text(hud,score,-.039f*score.size(),.13f,.013f,pine);
    auto stat = [&](const char* label, int count, float y) {
      const std::string number = std::to_string(count);
      append_text(hud,label,-.33f,y,.0065f,ink);
      append_text(hud,number,.33f-.039f*number.size(),y,.0065f,ink);
    };
    stat("TASKS TOTAL",game->completed_total(),-.035f);
    stat("NUMBER QUESTS",game->completed_quests(),-.15f);
    stat("FLAGS",game->completed_flags(),-.265f);
    dialog_button("BACK",-.445f,true);
  }
  if (flow.page() == NormalPage::Playing && award_time > 0 && game->board().size() > 1) {
    float x, y;
    if (project_tile(mvp,game->board().back().coord,1.2f,x,y)) {
      const TurnAward& last = game->last_award();
      const std::string value = "+" + std::to_string(last.total_points());
      const bool perfect = last.compact_points > 0;
      const bool milestone = last.milestone_tiles > 0;
      y += .10f + .15f*(1.f-award_time);
      if (last.is_major_reward()) {
        std::string caption = perfect ? "PERFECT" : milestone ? "MILESTONE" : "QUEST";
        if (milestone) caption += "  +" + std::to_string(last.milestone_tiles) + " TILES";
        const float age = 1.f - award_time;
        const float pulse = 1.f + .16f * std::sin(3.14159f * std::min(age / .24f, 1.f));
        const float digit = .012f * pulse;
        const float labelPixel = .0055f;
        const float w = std::max(value.size()*6*digit + .13f,
                                 caption.size()*6*labelPixel + .06f);
        x = std::clamp(x-w/2, -.98f, .98f-w);
        y = std::clamp(y,-.97f,.79f);
        rounded_panel(award,x,y,w,.19f,.055f,aspect,ink);
        rounded_panel(award,x+.004f,y+.007f,w-.008f,.181f,.052f,aspect,gold);
        append_text(award,caption,x+(w-caption.size()*6*labelPixel)/2,y+.023f,labelPixel,ink);
        append_text(award,value,x+(w-value.size()*6*digit)/2,y+.077f,digit,ink);
        append_text(award,"*",x+.017f,y+.104f,.0045f,ink);
        append_text(award,"*",x+w-.041f,y+.104f,.0045f,ink);
      } else {
        const float w = .065f + value.size()*.048f;
        x = std::clamp(x-w/2,-.98f,.98f-w);
        rounded_panel(award,x,y,w,.096f,.048f,aspect,Color{1,.87f,.58f});
        append_text(award,value,x+.033f,y+.020f,.008f,ink);
      }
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
