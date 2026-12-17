#include "renderer.hpp"
#include "audio/music.hpp"
#include "bitmap_font.hpp"
#include "pack_glyphs.hpp"
#include "scene/decoration.hpp"
#include "scene/primitive.hpp"
#include "io/obj_model.hpp"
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
#include <chrono>
#include <ctime>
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

// Grid rings are translated with the cursor. Ring zero marks the selected cell.
TerrainMesh grid_ring(int ring) {
  TerrainMesh mesh;
  for (int q=-ring; q<=ring; ++q) for (int r=-ring; r<=ring; ++r) {
    if (std::max({std::abs(q),std::abs(r),std::abs(q+r)})!=ring) continue;
    const float x=1.7320508f*(q+.5f*r), z=1.5f*r;
    auto point=[&](int i,float radius) {
      const float angle=(i+.5f)*1.04719755f;
      return std::array<float,3>{x+radius*std::cos(angle),0,z+radius*std::sin(angle)};
    };
    for (int i=0;i<6;++i) {
      const float inside=ring ? .926f : .88f;
      append_surface_quad(mesh,{{point(i,inside),point(i+1,inside),point(i,.97f),point(i+1,.97f)}},
                          ring ? std::array<float,3>{1,.98f,.86f} : std::array<float,3>{1,.79f,.29f});
    }
  }
  return mesh;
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
constexpr Color honey{1,.81f,.41f};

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

bool Renderer::init(const std::string& asset_dir, std::string& error) {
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
  LOAD(generate_mipmap, glGenerateMipmap)
  LOAD(delete_textures, glDeleteTextures)
  LOAD(active_texture, glActiveTexture)
  LOAD(uniform1i, glUniform1i)
  LOAD(disable, glDisable)
  LOAD(blend_func, glBlendFunc)
  LOAD(scissor, glScissor)
  LOAD(gen_framebuffers, glGenFramebuffers)
  LOAD(bind_framebuffer, glBindFramebuffer)
  LOAD(framebuffer_texture, glFramebufferTexture2D)
  LOAD(framebuffer_renderbuffer, glFramebufferRenderbuffer)
  LOAD(check_framebuffer, glCheckFramebufferStatus)
  LOAD(delete_framebuffers, glDeleteFramebuffers)
  LOAD(gen_renderbuffers, glGenRenderbuffers)
  LOAD(bind_renderbuffer, glBindRenderbuffer)
  LOAD(renderbuffer_storage, glRenderbufferStorage)
  LOAD(delete_renderbuffers, glDeleteRenderbuffers)
  LOAD(read_pixels, glReadPixels)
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
  GLint linked = 0;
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
  terrain_scale_ = gl_.get_uniform(terrain_program_, "u_scale");
  terrain_light_dir_ = gl_.get_uniform(terrain_program_, "u_light_dir");
  terrain_light_color_ = gl_.get_uniform(terrain_program_, "u_light_color");
  terrain_light_intensity_ = gl_.get_uniform(terrain_program_, "u_light_intensity");
  terrain_tint_ = gl_.get_uniform(terrain_program_, "u_tint");
  terrain_textured_ = gl_.get_uniform(terrain_program_, "u_textured");
  silhouette_ = gl_.get_uniform(terrain_program_, "u_silhouette");
  terrain_unlit_ = gl_.get_uniform(terrain_program_, "u_unlit");
  diffuse_ = gl_.get_uniform(terrain_program_, "u_diffuse");
  specular_ = gl_.get_uniform(terrain_program_, "u_specular");
  eye_ = gl_.get_uniform(terrain_program_, "u_eye");
  terrain_opacity_ = gl_.get_uniform(terrain_program_, "u_opacity");
  gl_.use_program(terrain_program_);
  gl_.uniform1(terrain_opacity_, 1);
  gl_.uniform1(terrain_scale_, 1);
  gl_.uniform3(terrain_light_dir_, .4f, .9f, .3f);
  gl_.uniform3(terrain_light_color_, 1, 1, 1);
  gl_.uniform1(terrain_light_intensity_, 1);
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
  upload(menu_ground_,menu_ground());
  for (int i=0;i<3;++i) upload(grid_rings_[i],grid_ring(i));
  for (int i=0;i<primitive_count;++i)
    upload_model(primitives_[i], make_primitive_mesh(static_cast<PrimitiveKind>(i)));
  TerrainMesh sky;
  append_box(sky,-1,-1,2,2,{1.f,.91f,.74f});
  for (auto& v : sky.vertices) {
    if (v.position[1] < 0) continue;
    v.color[0]=.48f; v.color[1]=.77f; v.color[2]=.85f;
  }
  upload(menu_sky_,sky);
  packs_ = discover_art_packs(assets/"packs");
  layout_ = assets/"layouts"/"countryside.json";
  try { layout_data_ = read_decoration_layout(layout_); } catch (const std::exception&) {}
  preference_ = assets.parent_path()/"selected_pack.txt";
  std::string preferred;
  std::ifstream settings(preference_);
  if (std::getline(settings,preferred)) {
    for (int i=0; i<static_cast<int>(packs_.size()); ++i)
      if (packs_[i].id == preferred && activate_pack(i,error)) return true;
    pack_message_ = "SAVED PACK UNAVAILABLE";
  }
  for (int i=0; i<static_cast<int>(packs_.size()); ++i)
    if (packs_[i].id != preferred && activate_pack(i,error)) return true;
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
    // Keep the backdrop and bank filters unchanged.
    const bool surface=i<4;
    if (surface) gl_.generate_mipmap(GL_TEXTURE_2D);
    gl_.tex_parameter(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                      surface ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR);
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
  std::map<std::string, std::vector<ModelVertex>> raw_models;
  try {
    auto stage = [&](PropBuffer& gpu, const std::vector<TerrainVertex>& vertices) {
      gl_.gen_buffers(1,&gpu.vertex);
      gl_.bind_buffer(GL_ARRAY_BUFFER,gpu.vertex);
      if (stats_) stats_->uploads+=vertices.size()*sizeof(TerrainVertex);
      gl_.buffer_data(GL_ARRAY_BUFFER,vertices.size()*sizeof(TerrainVertex),vertices.data(),GL_STATIC_DRAW);
      if (gl_.get_error()!=GL_NO_ERROR) throw std::runtime_error("Decoration upload failed");
      gpu.count = static_cast<GLsizei>(vertices.size());
      gpu.bounds=decoration_bounds(vertices);
    };
    const int levels=pack.id=="valley" ? 4 : 1;
    for (int level=0;level<levels;++level) {
      auto meshes=build_decorations(layout_,pack,packs_.front(),level);
      for (const auto& entry : meshes.tiles) {
        auto& gpu=props.tiles[level][entry.first];
        stage(gpu,entry.second);
        if (level>0) {
          // Use one conservative volume across switches, including landmark roofs.
          auto& bounds=props.tiles[0].at(entry.first).bounds;
          bounds.radius=std::max(bounds.radius,gpu.bounds.radius);
          bounds.bottom=std::min(bounds.bottom,gpu.bounds.bottom);
          bounds.top=std::max(bounds.top,gpu.bounds.top);
        }
      }
      if (level==0) {
        stage(props.village,meshes.village);
        stage(props.duck,meshes.duck);
      }
    }
    auto stage_model = [&](const std::string& slot, const ArtPack& source) {
      if (props.models.count(slot)) return;
      auto model = read_obj_model(source.models.at(slot), source.directory);
      upload_model(props.models[slot], model);
      raw_models.emplace(slot, std::move(model));
    };
    for (const auto& entry : pack.models) stage_model(entry.first, pack);
    for (const auto& entry : packs_.front().models) stage_model(entry.first, packs_.front());
  } catch (const std::exception& ex) {
    release_decorations(props);
    gl_.delete_textures(staged.size(),staged.data());
    error = ex.what();
    return false;
  }
  std::swap(props,decorations_);
  tile_lods_.clear();
  models_.swap(raw_models);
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
  if (stats_) stats_->draw(6);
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
  } else {
    append_text(panel,"CONTROLS",-.63f,.55f,.009f,ink);
    const char* bindings[][2] = {
      {"LEFT STICK","PAN CAMERA"},{"RIGHT STICK","MOVE TILE"},{"UP DOWN","ZOOM"},
      {"LEFT RIGHT","ORBIT CAMERA"},{"L1 R1","ROTATE TILE"},{"A","PLACE TILE"},
      {"Y","MARK QUESTS"},{"B","PAUSE"}
    };
    for (int i=0; i<8; ++i) {
      const float y=.34f-.12f*i;
      append_text(panel,bindings[i][0],-.60f,y,.0065f,pine);
      append_text(panel,bindings[i][1],.02f,y,.0065f,ink);
    }
    append_text(panel,"B BACK",-.60f,-.65f,.0055f,ink);
  }
  // Move both text and live swatches on the same sheet beside the roof.
  for (auto* sheet : {&panel,&swatches}) {
    for (auto& vertex : sheet->vertices) {
      auto& p=vertex.position;
      p[0]=.80f*p[0]-.305f-.08f*(1-menu_.reveal());
      p[1]=.94f*p[1]+.04f*p[0]+.015f*menu_.swing();
    }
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

namespace {
void falling_leaves(TerrainMesh& mesh, const MenuScene& scene, float aspect) {
  constexpr Color colors[]={{.92f,.48f,.22f},{.98f,.77f,.29f},{.57f,.72f,.32f}};
  for (int i=0;i<8;++i) {
    const float t=(scene.leaf_time()-.047f*i)/(.82f+.09f*(i%3));
    if (t<=0 || t>=1) continue;
    const float phase=6.f*t+2.1f*i;
    const float x=scene.direction()*(-.92f+.48f*(i%4)+.59f*t+.11f*std::sin(phase));
    const float y=1.08f-2.2f*t+.12f*std::sin(.7f*phase);
    const float angle=.83f*std::sin(phase)+.37f*i;
    const float size=(.040f+.010f*(i%3))*std::sin(3.14159f*t);
    const float c=size*std::cos(angle),s=size*std::sin(angle);
    auto point=[&](float u,float v) {
      v*=std::cos(1.3f*phase);
      return std::array<float,3>{x+(u*c-v*s)/aspect,y+u*s+v*c,0};
    };
    auto color=colors[i%3];
    for (float side : {-1.f,1.f}) {
      append_surface_quad(mesh,{{point(-1,0),point(-.43f,side*.4f),
                                 point(1,0),point(.26f,side*.34f)}},color);
      for (auto& channel : color) channel*=.77f;
    }
  }
}

void sign_text(TerrainMesh& mesh, const std::vector<unsigned char>& font,
               std::u32string_view label, float x, float y, float px, float aspect, Color color) {
  auto advance=[](char32_t c){ return c<128 ? 10.f : 18.f; };
  for (char32_t ch:label) x-=.5f*px*advance(ch);
  for (char32_t ch : label) {
    const auto* glyph=font.data()+32*ch;
    for (int r=0;r<16;++r) {
      for (int c=0;c<16;++c)
        if (glyph[r*2+c/8] & (128>>(c%8)))
          append_box(mesh,x+c*px,y+(6-r)*px*aspect,px,px*aspect,color);
    }
    x+=advance(ch)*px;
  }
}

void paper_tab(TerrainMesh& panel, int i, float lift, bool active, float aspect,
               const std::vector<unsigned char>& font) {
  constexpr std::u32string_view labels[] = {U"普通模式",U"创造模式",U"设置",U"收藏图鉴",U"退出"};
  const float x=(i-2.f)*.382f, y=-.809f;
  const float sign=i%2 ? -1.f : 1.f;
  const float angle=sign*(.013f+.032f*lift);
  const float c=std::cos(angle),s=std::sin(angle);
  const float scale=1+.065f*lift;
  const Color stock{1,.965f,.86f};
  const Color paper=active ? ink : stock;
  const Color print=active ? stock : pine;
  rounded_panel(panel,x-.171f,y-.104f,.342f,.18f,.039f,aspect,{.39f,.32f,.22f});
  rounded_panel(panel,x-.172f,y-.094f,.344f,.18f,.038f,aspect,{1,.86f,.55f});
  const auto start=panel.vertices.size();
  rounded_panel(panel,-.21f,-.09f,.42f,.18f,.035f,aspect,paper);
  // Small fibres stay fixed to the sheet when it moves.
  for (int k=0;k<48;++k) {
    const float u=.001f*((k*137+i*41)%389-194);
    const float v=.001f*((k*67+i*11)%149-74);
    const float tint=active ? 1.13f : .95f;
    append_box(panel,u,v,.002f+.001f*(k%5),.002f,
               {paper[0]*tint,paper[1]*tint,paper[2]*tint});
  }
  sign_text(panel,font,labels[i],0,0,.0039f,aspect,print);
  for (size_t j=start;j<panel.vertices.size();++j) {
    auto& vertex=panel.vertices[j];
    auto& p=vertex.position;
    const float curl=std::max(0.f,(sign*p[0]-.13f)/.08f);
    const float u=p[0]*scale*.82f, v=p[1]*scale;
    p[0]=x+c*u-s*v/aspect;
    p[1]=y+.013f+.028f*lift+s*u*aspect+c*v+lift*curl*curl*.022f;
    for (float& channel : vertex.color) channel*=1-.1f*lift*curl;
  }
}
}

void Renderer::draw_sky(float opacity) {
  const Matrix identity = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  gl_.disable(GL_DEPTH_TEST);
  gl_.use_program(terrain_program_);
  gl_.active_texture(GL_TEXTURE0);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,identity.data());
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform3(eye_,0,3,0);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_unlit_,1);
  if (opacity<1) {
    gl_.enable(GL_BLEND);
    gl_.blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    gl_.uniform1(terrain_opacity_,opacity);
  }
  draw_mesh(menu_sky_,false);
  gl_.uniform1(terrain_opacity_,1);
  gl_.disable(GL_BLEND);
  gl_.enable(GL_DEPTH_TEST);
}

namespace {
void hang_signs(TerrainMesh& mesh, const std::vector<unsigned char>& font,
                const MenuScene& scene, MenuLayer layer, int item, const NormalFlow& flow,
                const Matrix& mvp, float aspect, bool lawn_continue = false, bool developer = false) {
  const bool lawn=layer==MenuLayer::Lawn;
  const bool roof=layer==MenuLayer::Roof;
  const bool paused=layer==MenuLayer::Pause;
  const bool seed=layer==MenuLayer::Seed;
  const auto& pose=scene.pose();
  // Blend the projected mount with the safe reading area during an orbit.
  const float x=roof?-.073f:-.048f, y=roof?.429f:.186f, z=roof?-.045f:.183f;
  const float w=std::max(.01f,mvp[3]*x+mvp[7]*y+mvp[11]*z+mvp[15]);
  const float base=pose.anchor_x;
  const float cx=paused ? base : std::clamp((mvp[0]*x+mvp[4]*y+mvp[8]*z+mvp[12])/w,base-.015f,base+.015f);
  const float top=paused ? pose.height : std::clamp((mvp[1]*x+mvp[5]*y+mvp[9]*z+mvp[13])/w,pose.height-.02f,pose.height+.02f);
  const Color brass{.99f,.73f,.29f}, wood{.38f,.23f,.14f}, gold{1,.86f,.51f};
  const int count=roof?4:paused?3:seed?2:lawn?(lawn_continue?3:2):flow.entry_count();
  auto pin=[&](float u,float v,float size) {
    rounded_panel(mesh,u-size/aspect,v-size,2*size/aspect,2*size,size,aspect,wood);
    rounded_panel(mesh,u-.71f*size/aspect,v-.57f*size,1.42f*size/aspect,1.42f*size,size,aspect,brass);
  };
  auto cord=[&](float a,float b,float c,float d) {
    for (float width : {.006f,.0027f}) {
      append_surface_quad(mesh,{{{a-width,b,0},{a+width,b,0},{c-width,d,0},{c+width,d,0}}},
                          width>.004f?wood:gold);
    }
  };
  const float spacing=seed?.322f:.285f;
  const auto row_y=[&](int i) { return top-.29f-spacing*i+.055f*(1-scene.reveal(i)); };
  const float swing=paused ? 0.f : .02f*scene.swing();
  for (float edge : {-1.f,1.f}) {
    const float u=cx+edge*.244f;
    cord(cx,top,u,row_y(0));
    cord(u,row_y(0),u+pose.lean,row_y(count-1));
  }
  pin(cx,top,.024f);
  constexpr std::u32string_view options[]={U"继续游戏",U"随机新局",U"输入种子",U"我的对局"};
  const std::u32string_view settings[]={U"音乐设置",U"美术包",U"按键说明",developer?U"开发者模式 开":U"开发者模式 关"};
  for (int i=0;i<count;++i) {
    const int index=layer==MenuLayer::Door?i+4-count:i;
    const float show=scene.reveal(i);
    const bool active=seed ? i==1 : item==index;
    // In pause only the ink, backing and leaf change with selection.
    const float lift=paused ? 0.f : seed ? (i==1?1.f:0.f) : scene.focus(index);
    const float half=paused?.35f:seed?.42f:.325f+.020f*lift;
    const float angle=(i%2?.018f:-.018f)+lift*.030f+swing-.045f*(1-show);
    const float c=std::cos(angle),s=std::sin(angle);
    const float u=cx+.024f*lift+pose.lean*i/(count-1)-.035f*(1-show);
    const float v=row_y(i);
    const float scale=.92f+.08f*show;
    const auto start=mesh.vertices.size();
    const Color face=active?pine:parchment;
    const Color print=active?parchment:ink;
    rounded_panel(mesh,-half+.008f,-.131f,2*half,.210f,.038f,aspect,wood);
    rounded_panel(mesh,-half,-.119f,2*half,.215f,.034f,aspect,active?brass:Color{.83f,.62f,.39f});
    rounded_panel(mesh,-half,-.095f,2*half,.207f,.034f,aspect,face);
    if (seed && i==1) {
      const auto digits=flow.seed_text();
      for (int k=0;k<8;++k) {
        const float at=(k-3.5f)*.095f;
        if (k==item) rounded_panel(mesh,at-.042f,-.066f,.084f,.15f,.016f,aspect,gold);
        append_text(mesh,digits.substr(k,1),at-.025f,-.026f,.010f,k==item?ink:parchment);
      }
    } else {
      std::u32string_view label;
      if (seed) label=U"输入种子";
      else if (paused) label=i==0?U"继续游戏":i==1?U"保存对局":U"返回主菜单";
      else if (lawn) label=lawn_continue ? (i==0?U"继续建造":i==1?U"新建世界":U"我的世界")
                                        : (i==0?U"新建世界":U"我的世界");
      else if (roof) label=settings[i];
      else label=options[i+4-count];
      sign_text(mesh,font,label,0,.005f,roof && i==3 ? .00425f : .0055f+lift*.0006f,aspect,print);
      pin(-half+.044f,.013f,.014f);
      pin(half-.044f,.013f,.014f);
      if (active) {
        // A two-tone folded leaf points at the active line.
        append_surface_quad(mesh,{{{-half-.062f,-.020f,0},{-half-.043f,.060f,0},
                                  {-half+.018f,.009f,0},{-half+.005f,.059f,0}}},gold);
        append_surface_quad(mesh,{{{-half-.058f,-.026f,0},{-half+.01f,.005f,0},
                                  {-half-.018f,-.064f,0},{-half+.002f,-.045f,0}}},brass);
      }
    }
    for (size_t j=start;j<mesh.vertices.size();++j) {
      auto& p=mesh.vertices[j].position;
      const float a=p[0]*scale,b=p[1]*scale;
      p[0]=u+a*c-b*s/aspect;
      p[1]=v+b*c+a*s*aspect;
    }
  }
  // Compact keyboard/controller legend at the edge of the scene.
  const float left=-.93f;
  const float width=seed?1.43f:1.08f;
  rounded_panel(mesh,left,-.925f,width,.125f,.038f,aspect,pine);
#ifdef _WIN32
  const char* accept="ENTER", *back="ESC";
#else
  const char* accept="A", *back="B";
#endif
  float pos=left+.04f;
  sign_text(mesh,font,seed?U"左右选位  上下调数":U"上下选择",
              pos+(seed?.298f:.135f),-.862f,.0036f,aspect,parchment);
  pos+=seed?.68f:.35f;
  append_text(mesh,accept,pos,-.886f,.0063f,gold);
  sign_text(mesh,font,U"确认",pos+.265f,-.862f,.0036f,aspect,parchment);
  append_text(mesh,back,pos+.39f,-.886f,.0063f,gold);
  sign_text(mesh,font,U"返回",pos+.585f,-.862f,.0036f,aspect,parchment);
}
}

void Renderer::draw_collection(int selected, const NormalFlow& flow, int width, int height) {
  struct Caption { const char32_t* clue; const char32_t* before; const char32_t* after; };
  static constexpr Caption captions[] = {
    {U"让相邻的村落汇成一座城",U"单局连通聚落",U"块"},
    {U"让一片树林长成森林",U"单局连通林地",U"块"},
    {U"让湖水延伸到远方",U"单局连通水域",U"块"},
    {U"让更多河段流入同一水系",U"单局同一水系含河流",U"块"},
    {U"在一局中多次完美拼接",U"单局完美拼接",U"次"},
    {U"完成更多的数量任务",U"累计完成数量任务",U"个"},
    {U"在旅途中不断铺设地块",U"累计放置地块",U"块"},
    {U"沿途多种下几片树林",U"累计放置含林地地块",U"块"}
  };
  static_assert(std::size(captions)==landmarks.size());
  const auto& unlocked=flow.profile().unlocked;
  const float aspect=float(width)/height;
  constexpr Color paper{1,.97f,.87f}, sage{.82f,.87f,.77f}, gold{1,.73f,.27f};
  constexpr float detail=.343f;
  auto column=[](int i){ return -.727f+.334f*(i%2); };
  auto row=[](int i){ return .445f-.326f*(i/2); };
  TerrainMesh page;
  auto label=[&](std::u32string_view s,float x,float y,float px,Color c) {
    sign_text(page,title_glyphs_,s,x,y,px,aspect,c);
  };
  rounded_panel(page,-.943f,-.889f,1.886f,1.77f,.082f,aspect,pine);
  rounded_panel(page,-.943f,-.864f,1.886f,1.75f,.082f,aspect,parchment);
  rounded_panel(page,-.903f,.661f,1.806f,.183f,.052f,aspect,ink);
  label(U"收藏图鉴",-.667f,.762f,.0053f,paper);
  label(U"已收藏",.503f,.76f,.0041f,parchment);
  append_text(page,std::to_string(unlocked.count())+"/"+std::to_string(landmarks.size()),.66f,.723f,.008f,gold);
  for (int i=0;i<int(landmarks.size());++i) {
    const float x=column(i),y=row(i);
    if (selected==i) rounded_panel(page,x-.16f,y-.158f,.32f,.316f,.046f,aspect,ink);
    rounded_panel(page,x-.149f,y-.143f,.298f,.286f,.037f,aspect,
                  selected==i ? gold : unlocked[i] ? paper : sage);
  }
  rounded_panel(page,-.214f,-.674f,1.114f,1.283f,.053f,aspect,paper);
  const bool open=unlocked[selected];
  const auto& item=landmarks[selected];
  const auto& caption=captions[selected];
  rounded_panel(page,detail-.167f,.437f,.334f,.123f,.062f,aspect,open?ink:sage);
  label(open?U"已解锁":U"未解锁",detail,.505f,.0039f,open?paper:ink);
  label(open?item.name:U"神秘地标",detail,-.356f,.0058f,ink);
  std::u32string description=caption.clue;
  if (open) {
    description=caption.before;
    for (char digit:std::to_string(item.target)) description+=digit;
    description+=caption.after;
  }
  label(description,detail,-.541f,.00415f,ink);
  if (flow.profile_error()) label(U"成就档案异常",-.56f,-.761f,.0038f,ink);
#ifdef _WIN32
  label(U"方向键选择    ESC 返回",detail,-.76f,.00345f,pine);
#else
  label(U"方向键选择    B 返回",detail,-.76f,.00345f,pine);
#endif
  upload(hud_gpu_,page);
  draw_mesh(hud_gpu_,false);

  gl_.clear(GL_DEPTH_BUFFER_BIT);
  gl_.enable(GL_DEPTH_TEST);
  gl_.uniform1(terrain_unlit_,0);
  const Camera camera{{0,.23f,0},.32f,3.2f};
  const Matrix projection={2.55f,0,0,0, 0,2.55f,0,0, 0,0,-1.002f,-1, 0,0,-.2002f,0};
  const auto view=camera.view_matrix(.43f);
  const auto mvp=multiply(projection,view);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,mvp.data());
  gl_.uniform3(eye_,view[2]*camera.distance,.23f+view[6]*camera.distance,view[10]*camera.distance);
  auto model=[&](int i,float x,float y,float size) {
    const Tile tile{landmarks[i].tile.edges,base_template_count+i};
    // All locked models share a plain plinth, hiding even the shoreline pattern.
    auto& mesh=unlocked[i]?catalog_tiles_[base_template_count+i]:plinth_;
    if (!mesh.vertex) {
      const Tile grass{tile_templates[0].edges,0};
      upload(mesh,make_textured_tile(unlocked[i]?tile:grass,1.f,.28f));
    }
    const int side=int(height*size);
    gl_.viewport(int((1+x)*width-side)/2,int((1+y)*height-side)/2,side,side);
    gl_.uniform1(terrain_rotation_,0);
    gl_.uniform1(silhouette_,unlocked[i]?0.f:1.f);
    if (unlocked[i]) gl_.uniform3(terrain_tint_,1,1,1);
    else gl_.uniform3(terrain_tint_,.48f,.59f,.53f);
    draw_mesh(mesh,unlocked[i]);
    if (!unlocked[i]) gl_.uniform3(terrain_tint_,.18f,.31f,.29f);
    draw_decorations(tile);
  };
  for (int i=0;i<int(landmarks.size());++i) model(i,column(i),row(i),.175f);
  model(selected,detail,.079f,.45f);
  gl_.uniform1(silhouette_,0);
  gl_.viewport(0,0,width,height);
}

void Renderer::draw_performance(const Performance& perf,int width,int height) {
  if (!stats_ || width<=0 || height<=0) return;
  stats_->pack=active_pack_>=0 ? packs_[active_pack_].id : "none";
  stats_->group=FrameStats::Overlay;
  auto lines=perf.lines;
  if (perf.failed) lines[2]="LOG STOPPED";
  if (overlay_lines_!=lines) {
    overlay_lines_=lines;
    TerrainMesh panel;
    append_box(panel,.014f,.365f,.966f,.202f,{.025f,.065f,.076f});
    for (int i=0;i<3;++i)
      append_text(panel,lines[i],.036f,.512f-i*.061f,.0045f,
                  i==0 ? Color{.55f,1,.77f} : Color{1,.96f,.83f});
    upload(overlay_gpu_,panel);
  }
  gl_.viewport(0,0,width,height);
  gl_.use_program(terrain_program_);
  gl_.disable(GL_DEPTH_TEST);
  const Matrix identity={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,identity.data());
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform1(terrain_scale_,1);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform1(terrain_opacity_,1);
  gl_.enable(GL_BLEND);
  gl_.blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  gl_.uniform1(terrain_opacity_,.88f);
  draw_mesh(overlay_gpu_,false);
  gl_.uniform1(terrain_opacity_,1);
  gl_.disable(GL_BLEND);
  gl_.enable(GL_DEPTH_TEST);
  stats_->group=FrameStats::Interface;
}

void Renderer::draw_save_prompt(const NormalFlow& flow,int width,int height) {
  if (width<=0 || height<=0) return;
  const float aspect=float(width)/height;
  gl_.viewport(0,0,width,height);
  gl_.use_program(terrain_program_);
  gl_.disable(GL_DEPTH_TEST);
  const Matrix identity={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,identity.data());
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform1(terrain_scale_,1);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform1(terrain_opacity_,1);
  TerrainMesh panel;
  append_box(panel,-1,-1,2,2,pine);
  gl_.enable(GL_BLEND);
  gl_.blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  gl_.uniform1(terrain_opacity_,.72f);
  upload(hud_gpu_,panel);
  draw_mesh(hud_gpu_,false);
  gl_.disable(GL_BLEND);
  gl_.uniform1(terrain_opacity_,1);
  panel={};
  rounded_panel(panel,-.625f,-.639f,1.25f,1.265f,.07f,aspect,pine);
  rounded_panel(panel,-.61f,-.60f,1.22f,1.21f,.06f,aspect,parchment);
  using P=NormalFlow::Prompt;
  const auto action=flow.prompt();
  auto label=[&](std::u32string_view text,float y,float px,Color color) {
    sign_text(panel,title_glyphs_,text,0,y,px,aspect,color);
  };
  label(action==P::Menu?U"返回主菜单前保存？":action==P::Quit?U"退出游戏前保存？":
        action==P::New?U"新开局前保存？":U"读档前保存？",.448f,.0056f,pine);
  label(!flow.message().empty()?flow.message():action==P::Menu?U"本次运行仍可继续当前对局":
        U"不保存将丢失当前未存进度",.266f,.00395f,{.55f,.26f,.12f});
  const bool exit=action==P::Menu || action==P::Quit;
  const char32_t* choices[]={exit?U"保存并退出":U"保存并切换",exit?U"不保存退出":U"不保存切换",U"取消"};
  for (int i=0;i<3;++i) {
    const float y=.052f-i*.224f;
    const bool selected=i==flow.choice();
    if (selected) rounded_panel(panel,-.42f,y-.094f,.84f,.19f,.04f,aspect,pine);
    label(choices[i],y+.009f,.00495f,selected?parchment:ink);
  }
  upload(hud_gpu_,panel);
  draw_mesh(hud_gpu_,false);
  gl_.enable(GL_DEPTH_TEST);
}

void Renderer::draw_world_prompt(const AppState& state,int width,int height) {
  if (width<=0 || height<=0 || state.world_prompt==WorldPrompt::None) return;
  const float aspect=float(width)/height;
  gl_.viewport(0,0,width,height);
  gl_.use_program(terrain_program_);
  gl_.disable(GL_DEPTH_TEST);
  const Matrix identity={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,identity.data());
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform1(terrain_scale_,1);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform1(terrain_opacity_,1);
  TerrainMesh panel;
  append_box(panel,-1,-1,2,2,pine);
  gl_.enable(GL_BLEND);
  gl_.blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
  gl_.uniform1(terrain_opacity_,.72f);
  upload(hud_gpu_,panel);
  draw_mesh(hud_gpu_,false);
  gl_.disable(GL_BLEND);
  gl_.uniform1(terrain_opacity_,1);
  panel={};
  rounded_panel(panel,-.625f,-.639f,1.25f,1.265f,.07f,aspect,pine);
  rounded_panel(panel,-.61f,-.60f,1.22f,1.21f,.06f,aspect,parchment);
  auto label=[&](std::u32string_view text,float y,float px,Color color) {
    sign_text(panel,title_glyphs_,text,0,y,px,aspect,color);
  };
  int number=0;
  if (state.worlds_selection>0 &&
      state.worlds_selection<=static_cast<int>(state.worlds.size()))
    number=state.worlds[state.worlds_selection-1].number;
  const auto name=creative_world_name(number);
  const bool remove=state.world_prompt==WorldPrompt::Delete;
  const auto title=remove ? U"删除 "+name+U"？" : U"管理 "+name;
  label(title,.448f,.0052f,pine);
  label(!state.creative_message.empty()?state.creative_message:
        remove?U"删除后无法恢复，地图文件与缩略图将一并移除":
               U"复制会生成一个自动编号的新世界",.266f,.0037f,{.55f,.26f,.12f});
  const std::u32string_view choices[]={remove?U"确认删除":U"复制世界",
                                       remove?U"取消":U"删除世界",
                                       remove?U"":U"取消"};
  const int count=remove?2:3;
  const int selected=remove?state.world_delete_choice:state.world_manage_choice;
  for (int i=0;i<count;++i) {
    const float y=.052f-i*.224f;
    const bool active=i==selected;
    if (active) rounded_panel(panel,-.42f,y-.094f,.84f,.19f,.04f,aspect,
                              remove&&i==0?Color{.55f,.20f,.12f}:pine);
    label(choices[i],y+.009f,.00495f,active?parchment:ink);
  }
  upload(hud_gpu_,panel);
  draw_mesh(hud_gpu_,false);
  gl_.enable(GL_DEPTH_TEST);
}

void Renderer::draw_menu(const AppState& state, const NormalFlow& flow, int width, int height,
                         float seconds, const BoardEntrance& entrance, const Music& music) {
  const int selection=state.selection;
  MenuLayer layer=MenuLayer::Main;
  int item=0;
  switch (state.screen) {
    case Screen::Normal:
      if (flow.page()==NormalPage::SeedEntry) { layer=MenuLayer::Seed; item=flow.seed_digit_index(); }
      else { layer=MenuLayer::Door; item=flow.page()==NormalPage::Saves ? 3 : flow.entry_selection()+4-flow.entry_count(); }
      break;
    case Screen::Creative:
    case Screen::Worlds: layer=MenuLayer::Lawn; item=state.creative_selection; break;
    case Screen::Settings: layer=MenuLayer::Roof; item=state.settings_selection; break;
    case Screen::Music: layer=MenuLayer::Music; break;
    case Screen::Controls: layer=MenuLayer::Controls; break;
    case Screen::Materials: layer=MenuLayer::Materials; break;
    default: break;
  }
  const bool valley = packs_[active_pack_].id=="valley" ||
                      !packs_[active_pack_].models.count("building.cottage");
  auto shot=menu_.advance(selection,seconds,layer,item,valley);
  if (entrance.active()) entrance.approach(shot,valley);
  const float aspect=static_cast<float>(width)/height;
  gl_.viewport(0,0,width,height);
  gl_.clear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  draw_sky(1);
  gl_.uniform1(terrain_unlit_,0);
  const float f=2.55f;
  const Matrix projection = {f/aspect,0,0,0, 0,f,0,0, 0,0,-1.0002f,-1, 0,0,-.002f,0};
  const auto& camera = shot.camera;
  const auto view = camera.view_matrix(shot.elevation);
  const auto mvp = multiply(projection,view);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,mvp.data());
  gl_.uniform3(eye_,camera.target[0]+view[2]*camera.distance,
               camera.target[1]+view[6]*camera.distance,camera.target[2]+view[10]*camera.distance);
  draw_mesh(menu_ground_,true);
  draw_props(decorations_.village);
  gl_.uniform3(terrain_offset_,shot.duck[0],shot.duck[1],shot.duck[2]);
  gl_.uniform1(terrain_rotation_,shot.facing);
  draw_props(decorations_.duck);

  if (entrance.active()) {
    // The scene behind the expanding pane is the actual board, clipped in screen space.
    if (entrance.pane_radius()>0) {
      const int radius=static_cast<int>(height*.5f*f*entrance.pane_radius()/camera.distance);
      gl_.enable(GL_SCISSOR_TEST);
      gl_.scissor(width/2-radius,height/2-radius,2*radius,2*radius);
    }
    return;
  }
  if (layer==MenuLayer::Music || layer==MenuLayer::Materials || layer==MenuLayer::Controls) {
    draw_settings(state,music,width,height);
    return;
  }
  const Matrix identity = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  gl_.disable(GL_DEPTH_TEST);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,identity.data());
  TerrainMesh panel;
  if (state.screen==Screen::Collection) {
    draw_collection(state.collection_selection,flow,width,height);
    return;
  }
  falling_leaves(panel,menu_,aspect);
  rounded_panel(panel,-.936f,.772f,.48f,.14f,.04f,aspect,pine);
  if (state.screen==Screen::Normal && flow.page()==NormalPage::Saves) {
    auto label=[&](std::u32string_view text,float x,float y,float px,Color color) {
      sign_text(panel,title_glyphs_,text,x,y,px,aspect,color);
    };
    label(U"我的对局",-.694f,.842f,.0044f,parchment);
    rounded_panel(panel,-.92f,-.72f,1.84f,1.41f,.065f,aspect,parchment);
    const auto& saves=flow.saves();
    const int n=int(saves.size()), selected=flow.selected();
    const int first=std::clamp(selected-2,0,std::max(0,n-5));
    if (!n) label(U"暂无存档，暂停时可保存对局",0,.10f,.005f,ink);
    else {
      rounded_panel(panel,.51f,.773f,.40f,.14f,.04f,aspect,pine);
      append_text(panel,std::to_string(selected+1)+"/"+std::to_string(n),.59f,.817f,.006f,parchment);
      label(U"保存时间",-.58f,.553f,.0038f,ink);
      label(U"种子",-.11f,.553f,.0038f,ink);
      label(U"得分",.235f,.553f,.0038f,ink);
      label(U"已放置",.50f,.553f,.0038f,ink);
    }
    for (int i=first;i<std::min(n,first+5);++i) {
      const auto& s=saves[i];
      const float y=.35f-.208f*(i-first);
      const bool active=i==selected;
      const Color color=active?parchment:ink;
      if (active) rounded_panel(panel,-.87f,y-.094f,1.74f,.18f,.04f,aspect,pine);
      using namespace std::chrono;
      const auto stamp=system_clock::to_time_t(time_point_cast<system_clock::duration>(
          s.time-decltype(s.time)::clock::now()+system_clock::now()+milliseconds(500)));
      std::ostringstream date,seed;
      date << std::put_time(std::localtime(&stamp),"%m/%d %H:%M");
      seed << std::setw(8) << std::setfill('0') << s.seed;
      append_text(panel,date.str(),-.805f,y-.019f,.0064f,color);
      if (!s.error.empty()) { label(s.error,.20f,y,.004f,color); continue; }
      append_text(panel,seed.str(),-.265f,y-.019f,.0064f,color);
      append_text(panel,std::to_string(s.score),.135f,y-.019f,.0064f,color);
      append_text(panel,std::to_string(s.turns),.46f,y-.019f,.0064f,color);
      label(s.finished?U"回顾":U"继续",.738f,y+.006f,.0039f,color);
    }
    const bool asking=flow.prompt()==NormalFlow::Prompt::Delete;
    auto note=flow.message();
    if (asking) note=U"确认永久删除所选存档？";
    if (!note.empty()) label(note,0,-.602f,.00375f,{.61f,.20f,.10f});
    rounded_panel(panel,-.91f,-.925f,1.82f,.14f,.045f,aspect,pine);
#ifdef _WIN32
    label(asking?U"ENTER 确认    ESC 取消":U"上下选择   ENTER 打开   X 删除   ESC 返回",0,-.85f,.00385f,parchment);
#else
    label(asking?U"A 确认    B 取消":U"上下选择   A 打开   X 删除   B 返回",0,-.85f,.00385f,parchment);
#endif
  } else if (state.screen==Screen::Worlds) {
    struct ThumbQuad { GLuint texture; float x, y, w, h; };
    sign_text(panel,title_glyphs_,U"我的世界",-.694f,.842f,.0044f,aspect,parchment);
    rounded_panel(panel,-.92f,-.72f,1.84f,1.41f,.065f,aspect,parchment);
    auto label=[&](std::u32string_view text,float x,float y,float px,Color color) {
      sign_text(panel,title_glyphs_,text,x,y,px,aspect,color);
    };
    const int total=static_cast<int>(state.worlds.size())+1;
    const int first=(state.worlds_selection/4)*4;
    const float card_w=.82f, card_h=.56f;
    auto card_x=[](int slot){ return slot%2==0 ? -.88f : .06f; };
    auto card_y=[](int slot){ return slot/2==0 ? .05f : -.55f; };
    auto u32=[](int value) {
      std::u32string text;
      for (char c : std::to_string(std::max(0,value))) text.push_back(c);
      return text;
    };
    std::vector<ThumbQuad> thumbs;
    for (int i=first;i<std::min(total,first+4);++i) {
      const int slot=i-first;
      const float x=card_x(slot), y=card_y(slot);
      const bool active=i==state.worlds_selection;
      const Color panel_color=active?pine:Color{.95f,.92f,.82f};
      const Color text_color=active?parchment:ink;
      rounded_panel(panel,x-.012f,y-.012f,card_w+.024f,card_h+.024f,.042f,aspect,
                    active?honey:Color{.76f,.69f,.54f});
      rounded_panel(panel,x,y,card_w,card_h,.034f,aspect,panel_color);
      const float cx=x+card_w*.5f;
      if (i==0) {
        const Color accent=active?honey:pine;
        append_box(panel,cx-.085f,y+.30f,.17f,.026f,accent);
        append_box(panel,cx-.013f,y+.17f,.026f,.286f,accent);
        label(U"新建世界",cx,y+.10f,.0045f,text_color);
        continue;
      }
      const auto& entry=state.worlds[i-1];
      const float th=.32f, tw=th*(4.f/3.f)/aspect;
      const float tx=x+(card_w-tw)*.5f, ty=y+card_h-.035f-th;
      rounded_panel(panel,tx-.008f,ty-.008f,tw+.016f,th+.016f,.028f,aspect,
                    active?Color{.17f,.29f,.29f}:Color{.80f,.84f,.72f});
      const GLuint tex=world_thumbnail_texture(entry);
      if (tex) thumbs.push_back({tex,tx,ty,tw,th});
      else if (!entry.error.empty())
        label(U"!",cx,ty+th*.5f-.028f,.007f,active?honey:Color{.61f,.20f,.10f});
      else
        label(U"空",cx,ty+th*.5f-.025f,.0045f,active?Color{.60f,.70f,.67f}:Color{.45f,.52f,.47f});
      const auto name=creative_world_name(entry.number);
      label(name,cx,y+.170f,.0040f,text_color);
      if (!entry.error.empty()) {
        label(entry.error,cx,y+.088f,.00345f,active?Color{1,.74f,.62f}:Color{.61f,.20f,.10f});
      } else {
        const auto info=U"地块 "+u32(entry.tiles)+U"   物件 "+u32(entry.objects);
        label(info,cx,y+.086f,.00325f,text_color);
        using namespace std::chrono;
        const auto stamp=system_clock::to_time_t(time_point_cast<system_clock::duration>(
            entry.time-decltype(entry.time)::clock::now()+system_clock::now()+milliseconds(500)));
        std::ostringstream date;
        date << std::put_time(std::localtime(&stamp),"%m/%d %H:%M");
        const float pixel=.0031f;
        const float width=date.str().size()*6.f*pixel;
        append_text(panel,date.str(),cx-width*.5f,y+.038f,pixel,
                    active?Color{.82f,.86f,.80f}:Color{.35f,.42f,.39f});
      }
    }
    if (state.worlds.size()>4) {
      const int pages=(total+3)/4;
      const int page=first/4+1;
      append_text(panel,std::to_string(page)+"/"+std::to_string(pages),.72f,.735f,.006f,pine);
    }
    if (!state.creative_message.empty())
      label(state.creative_message,0,-.755f,.00345f,Color{.61f,.20f,.10f});
    rounded_panel(panel,-.91f,-.925f,1.82f,.14f,.045f,aspect,pine);
#ifdef _WIN32
    label(U"方向键选择   ENTER 继续   X 管理   ESC 返回",0,-.85f,.00365f,parchment);
#else
    label(U"方向键选择   A 继续   X 管理   B 返回",0,-.85f,.0038f,parchment);
#endif
    upload(hud_gpu_,panel);
    draw_mesh(hud_gpu_,false);
    for (const auto& thumb : thumbs)
      draw_texture_quad(thumb.texture,thumb.x,thumb.y,thumb.w,thumb.h);
    gl_.enable(GL_DEPTH_TEST);
    return;
  } else if (layer==MenuLayer::Main) {
    append_text(panel,"HEXHAVEN",-.884f,.811f,.008f,parchment);
    for (int i=0;i<5;++i) paper_tab(panel,i,menu_.lift(i),i==selection,aspect,title_glyphs_);
  } else {
    sign_text(panel,title_glyphs_,layer==MenuLayer::Roof?U"游戏设置":layer==MenuLayer::Lawn?U"创造模式":U"普通模式",
              -.694f,.842f,.0044f,aspect,parchment);
    hang_signs(panel,title_glyphs_,menu_,layer,item,flow,mvp,aspect,
               state.can_continue_creative(),state.developer_mode);
  }
  upload(hud_gpu_,panel);
  draw_mesh(hud_gpu_,false);
  gl_.enable(GL_DEPTH_TEST);
}

void Renderer::draw(const AppState& state, const NormalFlow& flow, const Camera& camera,
                    int width, int height, float award_time, const Music& music, float seconds,
                    const BoardEntrance& entrance) {
  if (width<=0 || height<=0) return;
  if (state.screen==Screen::Editor) {
    draw_editor(state,camera,width,height);
    return;
  }
  if (cached_brush_!=-1) editor_preview_={};
  cached_brush_=-1;
  gl_.use_program(terrain_program_);
  gl_.uniform1(terrain_scale_, 1);
  gl_.uniform3(terrain_light_dir_, .4f, .9f, .3f);
  gl_.uniform3(terrain_light_color_, 1, 1, 1);
  gl_.uniform1(terrain_light_intensity_, 1);
  if (state.screen!=Screen::Normal || flow.choosing_game()) {
    cached_draw_count_=-1;
    if (pause_signs_.opening()>0) pause_signs_={};
    draw_menu(state,flow,width,height,seconds,entrance,music);
    return;
  }
  const bool paused=flow.page()==NormalPage::Paused;
  if (paused || pause_signs_.opening()>0)
    pause_signs_.advance(0,seconds,paused?MenuLayer::Pause:MenuLayer::Main,flow.pause_selection());
  const bool window=entrance.time<BoardEntrance::through_window;
  if (window) {
    draw_menu(state,flow,width,height,seconds,entrance,music);
    if (entrance.pane_radius()==0) return;
  }
  backdrop(width,height,1);
  if (entrance.active()) draw_sky(1-entrance.rise());
  draw_normal(flow,entrance.active()?entrance.board_camera(camera):camera,
              width,height,award_time,entrance);
  if (window) gl_.disable(GL_SCISSOR_TEST);
}

namespace {
std::u32string_view tile_name(int id) {
  constexpr std::u32string_view names[]={
    U"草甸",U"密林",U"湖泊",U"村庄",U"林间草地",U"湖岸草地",U"乡间村落",
    U"湖畔森林",U"林中村落",U"湖畔村落",U"林野村庄",U"水岸村庄",
    U"浅湾",U"湖心岬角",U"林缘草甸",U"孤舍",U"林中村口",U"滨水村庄",
    U"直河",U"缓弯",U"急弯"
  };
  static_assert(std::size(names)==base_template_count);
  return id<base_template_count ? names[id] : landmarks[id-base_template_count].name;
}

constexpr Matrix ui_identity={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
}

void Renderer::thumbnail(int id,float x,float y,float size,int width,int height) {
  const Tile tile{tile_definition(id).edges,id};
  auto& mesh=catalog_tiles_[id];
  if (!mesh.vertex) upload(mesh,make_textured_tile(tile,1.f,.28f));
  const int side=int(height*size);
  gl_.viewport(int((1+x)*width-side)/2,int((1+y)*height-side)/2,side,side);
  const Camera camera{{0,.14f,0},0,3.3f};
  const Matrix projection={2.65f,0,0,0, 0,2.65f,0,0, 0,0,-1.002f,-1, 0,0,-.2002f,0};
  const auto view=camera.view_matrix(.82f);
  const auto mvp=multiply(projection,view);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,mvp.data());
  gl_.uniform3(eye_,0,.14f+view[6]*camera.distance,view[10]*camera.distance);
  gl_.uniform1(terrain_unlit_,0);
  gl_.uniform1(terrain_rotation_,0);
  draw_mesh(mesh,true);
  draw_decorations(tile);
}

GLuint Renderer::world_thumbnail_texture(const CreativeMapEntry& entry) {
  if (entry.path.empty()) return 0;
  const auto key=entry.path.u8string();
  const auto path=creative_thumbnail_path(entry.path);
  auto& cached=world_thumbnails_[key];
  auto clear_cached=[&] {
    if (cached.texture) gl_.delete_textures(1,&cached.texture);
    cached={};
  };
  std::error_code ec;
  if (!std::filesystem::exists(path,ec) || ec) {
    clear_cached();
    return 0;
  }
  const auto time=std::filesystem::last_write_time(path,ec);
  if (ec) {
    clear_cached();
    return 0;
  }
  if (cached.texture && cached.time==time) return cached.texture;
  CreativeThumbnail thumbnail;
  if (!CreativeMapStore::read_thumbnail(path,thumbnail)) {
    clear_cached();
    return 0;
  }
  if (cached.texture) gl_.delete_textures(1,&cached.texture);
  cached={};
  gl_.gen_textures(1,&cached.texture);
  gl_.bind_texture(GL_TEXTURE_2D,cached.texture);
  gl_.tex_image(GL_TEXTURE_2D,0,GL_RGBA,thumbnail.width,thumbnail.height,0,
                GL_RGBA,GL_UNSIGNED_BYTE,thumbnail.rgba.data());
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  cached.time=time;
  return cached.texture;
}

void Renderer::draw_texture_quad(GLuint texture,float x,float y,float width,float height) {
  if (!texture || width<=0 || height<=0) return;
  TerrainMesh quad;
  const float xs[]={x,x+width,x,x+width};
  const float ys[]={y,y,y+height,y+height};
  const float us[]={0,1,0,1};
  const float vs[]={0,0,1,1};
  for (int i=0;i<4;++i)
    quad.vertices.push_back({{xs[i],ys[i],0},{us[i],vs[i]},{0,1,0},{1,1,1}});
  quad.indices[4]={0,1,2,1,3,2};
  upload(thumb_gpu_,quad);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_scale_,1);
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform1(terrain_textured_,1);
  gl_.uniform3(diffuse_,1,1,1);
  gl_.uniform1(specular_,0);
  gl_.active_texture(GL_TEXTURE0);
  gl_.bind_texture(GL_TEXTURE_2D,texture);
  bind_vertices(thumb_gpu_.vertex);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER,thumb_gpu_.index);
  if (stats_) stats_->draw(thumb_gpu_.count[4]);
  gl_.draw_elements(GL_TRIANGLES,thumb_gpu_.count[4],GL_UNSIGNED_SHORT,
      reinterpret_cast<const void*>(static_cast<std::size_t>(thumb_gpu_.start[4])*sizeof(unsigned short)));
  gl_.uniform1(terrain_textured_,0);
}

bool Renderer::capture_thumbnail(const CreativeMapData& map,CreativeThumbnail& thumbnail) {
  constexpr int width=256, height=192;
  GLuint texture=0, framebuffer=0, depth=0;
  gl_.gen_textures(1,&texture);
  gl_.bind_texture(GL_TEXTURE_2D,texture);
  gl_.tex_image(GL_TEXTURE_2D,0,GL_RGBA,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
  gl_.tex_parameter(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  gl_.gen_renderbuffers(1,&depth);
  gl_.bind_renderbuffer(GL_RENDERBUFFER,depth);
  gl_.renderbuffer_storage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT16,width,height);
  gl_.gen_framebuffers(1,&framebuffer);
  gl_.bind_framebuffer(GL_FRAMEBUFFER,framebuffer);
  gl_.framebuffer_texture(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
  gl_.framebuffer_renderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);
  auto cleanup=[&] {
    gl_.bind_framebuffer(GL_FRAMEBUFFER,0);
    if (framebuffer) gl_.delete_framebuffers(1,&framebuffer);
    if (depth) gl_.delete_renderbuffers(1,&depth);
    if (texture) gl_.delete_textures(1,&texture);
  };
  if (gl_.check_framebuffer(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
    cleanup();
    return false;
  }
  gl_.viewport(0,0,width,height);
  gl_.enable(GL_DEPTH_TEST);
  gl_.clear_color(.55f,.72f,.73f,1.f);
  gl_.clear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  gl_.use_program(terrain_program_);
  gl_.active_texture(GL_TEXTURE0);
  gl_.uniform1(terrain_opacity_,1);
  gl_.uniform1(terrain_scale_,1);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(silhouette_,0);
  gl_.uniform1(terrain_textured_,0);
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform1(terrain_unlit_,0);
  gl_.uniform3(diffuse_,1,1,1);
  gl_.uniform1(specular_,0);
  const auto light=map.lighting.normalized_direction();
  gl_.uniform3(terrain_light_dir_,light[0],light[1],light[2]);
  gl_.uniform3(terrain_light_color_,map.lighting.color[0],map.lighting.color[1],map.lighting.color[2]);
  gl_.uniform1(terrain_light_intensity_,map.lighting.intensity);
  Camera camera;
  if (map.board.empty()) {
    camera.target={0,0,0};
    camera.distance=10.f;
  } else {
    camera.fit(map.board);
    camera.azimuth=.32f;
  }
  const float aspect=float(width)/height;
  const float f=1.7320508f;
  const Matrix projection={f/aspect,0,0,0, 0,f,0,0, 0,0,-1.002002f,-1, 0,0,-.2002002f,0};
  const auto view=camera.view_matrix(.80f);
  const auto mvp=multiply(projection,view);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,mvp.data());
  gl_.uniform3(eye_,camera.target[0]+view[2]*camera.distance,
               view[6]*camera.distance,camera.target[2]+view[10]*camera.distance);
  editor_preview_=map.board;
  editor_extras_.clear();
  for (const auto& piece : map.board) {
    if (piece.tile.template_index<base_template_count) continue;
    auto parts=default_scene_objects(piece.tile,piece.coord,layout_data_,true);
    editor_extras_.insert(editor_extras_.end(),parts.begin(),parts.end());
  }
  upload_board(map.board);
  draw_board(map.board,nullptr);
  Creative preview;
  preview.board=map.board;
  preview.objects=map.objects;
  preview.panel=BuildPanel::Map;
  draw_objects(preview);
  CreativeThumbnail result;
  result.width=width;
  result.height=height;
  result.rgba.resize(static_cast<std::size_t>(width)*height*4);
  gl_.read_pixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,result.rgba.data());
  cleanup();
  cached_brush_=-1;
  cached_revision_=0;
  cached_cursor_={};
  cached_draw_count_=-1;
  thumbnail=std::move(result);
  return true;
}

bool Renderer::capture_screenshot(int width, int height, std::vector<unsigned char>& rgba) {
  if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return false;
  const std::size_t stride = static_cast<std::size_t>(width) * 4;
  std::vector<unsigned char> flipped;
  try {
    flipped.resize(stride * static_cast<std::size_t>(height));
  } catch (const std::exception&) {
    return false;
  }
  gl_.read_pixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, flipped.data());
  rgba.resize(flipped.size());
  for (int y = 0; y < height; ++y) {
    const auto* source = flipped.data() + stride * static_cast<std::size_t>(height - 1 - y);
    auto* target = rgba.data() + stride * static_cast<std::size_t>(y);
    std::copy(source, source + stride, target);
  }
  return true;
}

bool Renderer::scene_models(std::map<std::string, std::vector<ModelVertex>>& models,
                            std::string& error) const {
  if (models_.empty()) {
    error = "No decoration models loaded";
    return false;
  }
  models = models_;
  return true;
}

void Renderer::draw_object_library(const Creative& e,int width,int height) {
  const float aspect=float(width)/height;
  const int n=int(e.object_choices.size());
  const int start=e.object_focus/Creative::page_size*Creative::page_size;
  const int end=std::min(start+Creative::page_size,n);
  const bool assigning=e.panel==BuildPanel::ObjectAssign;
  TerrainMesh page;
  auto text=[&](const auto& name,float x,float y,float scale,Color color) {
    sign_text(page,title_glyphs_,name,x,y,scale,aspect,color);
  };
  rounded_panel(page,-.95f,-.93f,1.90f,1.86f,.065f,aspect,parchment);
  rounded_panel(page,-.91f,.63f,1.82f,.24f,.04f,aspect,pine);
  text(assigning?U"指定物件快捷槽":U"物件库",-.72f,.75f,.0049f,honey);
  constexpr std::u32string_view categories[]={U"基本体",U"装饰"};
  for (int i=0;i<2;++i) {
    const float x=-.10f+.30f*i;
    if (i==e.object_category) rounded_panel(page,x-.13f,.675f,.26f,.15f,.035f,aspect,honey);
    text(categories[i],x,.75f,.0041f,i==e.object_category?pine:parchment);
  }
  auto x=[](int i){return -.69f+.46f*(i%Creative::columns);};
  auto y=[](int i){return .34f-.49f*((i%Creative::page_size)/Creative::columns);};
  for (int i=start;i<end;++i) {
    const bool active=i==e.object_focus;
    const auto& resource=e.object_catalog[e.object_choices[i]].resource;
    rounded_panel(page,x(i)-.213f,y(i)-.224f,.426f,.452f,.04f,aspect,
                  active?pine:Color{.89f,.86f,.74f});
    const auto label=object_display_name(resource);
    text(label,x(i),y(i)+.04f,.00355f,active?honey:ink);
    append_text(page,resource,x(i)-.15f,y(i)-.14f,.0042f,active?parchment:Color{.45f,.48f,.43f});
  }
  if (!n) text(e.object_category==0?U"没有可用基本体":U"没有可用装饰",0,.08f,.005f,pine);
  if (assigning) {
    text(U"指定快捷槽",-.65f,-.53f,.0039f,pine);
    for (int i=0;i<7;++i) {
      float u=-.29f+.17f*i;
      rounded_panel(page,u-.07f,-.61f,.14f,.16f,.03f,aspect,i==e.object_assign_slot?honey:pine);
      append_text(page,std::to_string(i+1),u-.019f,-.56f,.008f,i==e.object_assign_slot?ink:parchment);
    }
  } else if (n) {
    const auto label=object_display_name(e.object_catalog[e.object_choices[std::clamp(e.object_focus,0,n-1)]].resource);
    text(label,-.55f,-.53f,.0042f,ink);
    append_text(page,std::to_string(e.object_focus+1)+"/"+std::to_string(n),.59f,-.56f,.008f,pine);
  }
  rounded_panel(page,-.91f,-.86f,1.82f,.17f,.04f,aspect,pine);
#ifdef _WIN32
  text(assigning?U"方向键选槽   ENTER 绑定   ESC 取消":
       U"方向键选择   Q/E 分类   ENTER 使用   X 设快捷   ESC 返回",
       0,-.77f,.0033f,parchment);
#else
  text(assigning?U"方向键选槽   A 绑定   B 取消":
       U"方向键选择   L/R 分类   A 使用   X 设快捷   B 返回",
       0,-.77f,.0034f,parchment);
#endif
  upload(hud_gpu_,page);
  draw_mesh(hud_gpu_,false);
}

void Renderer::draw_object_tools(TerrainMesh& panel,const Creative& e,float aspect) {
  constexpr int count=static_cast<int>(ObjectAction::Back)+1;
  constexpr std::u32string_view labels[]={
      U"选中/切换",U"X -0.25",U"X +0.25",U"Z -0.25",U"Z +0.25",
      U"左转 60°",U"右转 60°",U"缩小",U"放大",U"更换颜色",
      U"更换贴图",U"高光 -",U"高光 +",U"绑定/解除",U"删除物件",U"返回"};
  static_assert(std::size(labels)==count);
  rounded_panel(panel,-.91f,-.88f,1.82f,1.73f,.06f,aspect,pine);
  sign_text(panel,title_glyphs_,U"物件工具",-.65f,.76f,.0048f,aspect,honey);
  if (const auto* object=e.selected()) {
    const auto name=object_display_name(object->resource);
    sign_text(panel,title_glyphs_,name,-.15f,.76f,.0038f,aspect,parchment);
  } else sign_text(panel,title_glyphs_,U"未选中物件",-.15f,.76f,.0038f,aspect,parchment);
  const int rows=(count+1)/2;
  for (int i=0;i<count;++i) {
    const int col=i/rows, row=i%rows;
    const float cx=col==0?-.44f:.44f;
    const float y=.61f-.134f*row;
    const bool active=i==std::clamp(e.object_tool_focus,0,count-1);
    if (active) rounded_panel(panel,cx-.36f,y-.065f,.72f,.13f,.028f,aspect,honey);
    sign_text(panel,title_glyphs_,labels[i],cx,y,.0038f,aspect,active?pine:parchment);
  }
  rounded_panel(panel,-.91f,-.93f,1.82f,.13f,.04f,aspect,pine);
#ifdef _WIN32
  sign_text(panel,title_glyphs_,U"方向键选择   ENTER 执行   ESC 返回   CTRL+Z 撤销",
            0,-.86f,.0032f,aspect,parchment);
#else
  sign_text(panel,title_glyphs_,U"方向键选择   A 执行   B 返回",0,-.86f,.0038f,aspect,parchment);
#endif
}

void Renderer::draw_lighting(TerrainMesh& panel,const Creative& e,float aspect) {
  constexpr int count=static_cast<int>(LightAction::Back)+1;
  constexpr std::u32string_view labels[]={
      U"方位 -15°",U"方位 +15°",U"高度 +15°",U"高度 -15°",U"上一光色",
      U"下一光色",U"强度 -",U"强度 +",U"重置光照",U"返回"};
  static_assert(std::size(labels)==count);
  rounded_panel(panel,-.91f,-.88f,1.82f,1.73f,.06f,aspect,pine);
  sign_text(panel,title_glyphs_,U"光照",-.66f,.76f,.0048f,aspect,honey);
  const auto unit=e.lighting.normalized_direction();
  const int azimuth=int(std::lround(std::atan2(unit[2],unit[0])*57.29578f));
  const int elevation=int(std::lround(std::asin(std::clamp(unit[1],-1.f,1.f))*57.29578f));
  std::string info="AZ "+std::to_string(azimuth)+"  EL "+std::to_string(elevation)+
                   "  I "+std::to_string(int(std::lround(e.lighting.intensity*100.f)))+"%";
  append_text(panel,info,-.18f,.755f,.0058f,parchment);
  const int rows=(count+1)/2;
  for (int i=0;i<count;++i) {
    const int col=i/rows, row=i%rows;
    const float cx=col==0?-.44f:.44f;
    const float y=.58f-.134f*row;
    const bool active=i==std::clamp(e.light_focus,0,count-1);
    if (active) rounded_panel(panel,cx-.36f,y-.065f,.72f,.13f,.028f,aspect,honey);
    sign_text(panel,title_glyphs_,labels[i],cx,y,.0038f,aspect,active?pine:parchment);
  }
  rounded_panel(panel,-.91f,-.93f,1.82f,.13f,.04f,aspect,pine);
#ifdef _WIN32
  sign_text(panel,title_glyphs_,U"方向键选择   ENTER 执行   ESC 返回",0,-.86f,.0034f,aspect,parchment);
#else
  sign_text(panel,title_glyphs_,U"方向键选择   A 执行   B 返回",0,-.86f,.0038f,aspect,parchment);
#endif
}

void Renderer::draw_library(const Creative& e,int width,int height) {
  const float aspect=float(width)/height;
  const int n=int(e.choices.size());
  const int start=e.focus/Creative::page_size*Creative::page_size;
  const int end=std::min(start+Creative::page_size,n);
  const bool assigning=e.panel==BuildPanel::Assign;
  TerrainMesh page;
  auto text=[&](std::u32string_view name,float x,float y,float scale,Color color) {
    sign_text(page,title_glyphs_,name,x,y,scale,aspect,color);
  };
  rounded_panel(page,-.95f,-.93f,1.90f,1.86f,.065f,aspect,parchment);
  rounded_panel(page,-.91f,.63f,1.82f,.24f,.04f,aspect,pine);
  text(e.panel==BuildPanel::ReplaceLibrary?U"替换为":U"地块库",-.75f,.75f,.0049f,honey);
  constexpr std::u32string_view categories[]={U"全部",U"草地",U"林地",U"水系",U"聚落",U"地标"};
  for (int i=0;i<6;++i) {
    const float x=-.46f+.245f*i;
    if (i==e.category) rounded_panel(page,x-.105f,.675f,.21f,.15f,.035f,aspect,honey);
    text(categories[i],x,.75f,.0041f,i==e.category?pine:parchment);
  }
  auto x=[](int i){return -.69f+.46f*(i%Creative::columns);};
  auto y=[](int i){return .34f-.49f*((i%Creative::page_size)/Creative::columns);};
  for (int i=start;i<end;++i) {
    const bool active=i==e.focus;
    rounded_panel(page,x(i)-.213f,y(i)-.224f,.426f,.452f,.04f,aspect,
                  active?pine:Color{.89f,.86f,.74f});
    text(tile_name(e.choices[i]),x(i),y(i)-.146f,.00355f,active?honey:ink);
  }
  if (!n) text(U"尚未解锁地标",0,.08f,.005f,pine);
  if (assigning) {
    text(U"指定快捷槽",-.65f,-.53f,.0039f,pine);
    for (int i=0;i<7;++i) {
      float u=-.29f+.17f*i;
      rounded_panel(page,u-.07f,-.61f,.14f,.16f,.03f,aspect,i==e.assign_slot?honey:pine);
      append_text(page,std::to_string(i+1),u-.019f,-.56f,.008f,i==e.assign_slot?ink:parchment);
    }
  } else if (n) {
    const auto& edges=tile_definition(e.choices[e.focus]).edges;
    text(U"六边地形",-.7f,-.53f,.0039f,ink);
    for (int d=0;d<6;++d) {
      const auto c=edges[d];
      const auto label=c=='G'?U"草":c=='F'?U"林":c=='W'?U"水":U"村";
      const Color colors[]={{.74f,.84f,.42f},{.35f,.66f,.45f},{.44f,.78f,.87f},{.95f,.63f,.39f}};
      const float u=-.4f+.15f*d;
      rounded_panel(page,u-.063f,-.60f,.126f,.14f,.025f,aspect,colors[terrain_group(c)]);
      text(label,u,-.53f,.0038f,pine);
    }
    append_text(page,std::to_string(e.focus+1)+"/"+std::to_string(n),.59f,-.56f,.008f,pine);
  }
  rounded_panel(page,-.91f,-.86f,1.82f,.17f,.04f,aspect,pine);
#ifdef _WIN32
  text(e.panel==BuildPanel::ReplaceLibrary?U"方向键选择   Q/E 分类   ENTER 预览   ESC 取消":
       assigning?U"左右选槽   ENTER 绑定   ESC 取消":U"方向键选择   Q/E 分类   ENTER 使用   X 设快捷   ESC 返回",
       0,-.77f,.00325f,parchment);
#else
  text(e.panel==BuildPanel::ReplaceLibrary?U"方向键选择   L/R 分类   A 预览   B 取消":
       assigning?U"左右选槽   A 绑定   B 取消":U"方向键选择   L/R 分类   A 使用   X 设快捷   B 返回",
       0,-.77f,.0033f,parchment);
#endif
  upload(hud_gpu_,page);
  draw_mesh(hud_gpu_,false);
  gl_.clear(GL_DEPTH_BUFFER_BIT);
  gl_.enable(GL_DEPTH_TEST);
  for (int i=start;i<end;++i) thumbnail(e.choices[i],x(i),y(i)+.070f,.175f,width,height);
  gl_.viewport(0,0,width,height);
}

void Renderer::draw_editor(const AppState& state, const Camera& camera, int width, int height) {
  const auto& e=state.editor;
  backdrop(width,height,.82f);
  gl_.disable(GL_DEPTH_TEST);
  gl_.use_program(terrain_program_);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_scale_,1);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.uniform3(terrain_offset_,0,0,0);
  const auto light = e.lighting.normalized_direction();
  gl_.uniform3(terrain_light_dir_,light[0],light[1],light[2]);
  gl_.uniform3(terrain_light_color_,e.lighting.color[0],e.lighting.color[1],e.lighting.color[2]);
  gl_.uniform1(terrain_light_intensity_,e.lighting.intensity);
  if (e.browsing() || e.panel==BuildPanel::Assign) {
    gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,ui_identity.data());
    draw_library(e,width,height);
    return;
  }
  if (e.object_browsing() || e.panel==BuildPanel::ObjectAssign) {
    gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,ui_identity.data());
    draw_object_library(e,width,height);
    return;
  }
  const float aspect=float(width)/height;
  const float f=1.7320508f;
  const Matrix projection={f/aspect,0,0,0, 0,f,0,0, 0,0,-1.002002f,-1, 0,0,-.2002002f,0};
  const auto view=camera.view_matrix(.80f);
  const auto mvp=multiply(projection,view);
  const auto cell=e.cursor;
  const float x=f*(cell.q+.5f*cell.r), z=1.5f*cell.r;
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,mvp.data());
  gl_.uniform3(terrain_offset_,x,0,z);
  if (e.grid_visible()) {
    gl_.enable(GL_BLEND);
    gl_.blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    for (int i=2;i>0;--i) {
      gl_.uniform1(terrain_opacity_,i==2?.39f:.74f);
      draw_mesh(grid_rings_[i],false);
    }
    gl_.disable(GL_BLEND);
    gl_.uniform1(terrain_opacity_,1);
  }
  const Tile* occupied=e.placed_at_cursor();
  const auto& preview=e.preview();
  const Tile& current=occupied?*occupied:preview;
  // Include the preview in adjacency for both sides of every shared edge.
  if (cached_brush_!=preview.template_index || cached_rotation_!=preview.rotation || editor_edges_!=preview.edges ||
      cached_revision_!=e.revision || !(cached_cursor_==cell)) {
    editor_preview_=e.preview_board();
    editor_extras_=e.preview_extras(editor_preview_);
    upload_board(editor_preview_);
    cached_revision_=e.revision;
    cached_cursor_=cell;
    cached_brush_=preview.template_index;
    cached_rotation_=preview.rotation;
    editor_edges_=preview.edges;
    cached_draw_count_=-1; // Normal shares the board buffers.
  }
  gl_.enable(GL_DEPTH_TEST);
  gl_.uniform3(eye_,camera.target[0]+view[2]*camera.distance,view[6]*camera.distance,
               camera.target[2]+view[10]*camera.distance);
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform1(terrain_unlit_,0);
  draw_board(editor_preview_, nullptr);
  draw_objects(e);
  if (e.photo_mode) return;
  gl_.uniform1(terrain_rotation_,0);
  gl_.uniform1(terrain_unlit_,1);
  gl_.uniform3(terrain_offset_,x,.165f,z);
  if (occupied && e.staging()) gl_.uniform3(terrain_tint_,1,.38f,.35f);
  draw_mesh(grid_rings_[0],false);
  gl_.uniform3(terrain_tint_,1,1,1);
  gl_.disable(GL_DEPTH_TEST);
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform_matrix(terrain_mvp_,1,GL_FALSE,ui_identity.data());
  TerrainMesh hud;
  if (e.panel==BuildPanel::ObjectTools || e.panel==BuildPanel::Lighting) {
    if (e.panel==BuildPanel::ObjectTools) draw_object_tools(hud,e,aspect);
    else draw_lighting(hud,e,aspect);
    upload(hud_gpu_,hud);
    draw_mesh(hud_gpu_,false);
    gl_.enable(GL_DEPTH_TEST);
    return;
  }
  rounded_panel(hud,-.94f,.78f,.68f,.14f,.04f,aspect,pine);
  sign_text(hud,title_glyphs_,tile_name(current.template_index),-.70f,.85f,.0042f,aspect,parchment);
  append_text(hud,std::to_string(current.rotation*60),-.46f,.826f,.007f,honey);
  sign_text(hud,title_glyphs_,U"度",-.30f,.85f,.0034f,aspect,honey);
  const auto coords="Q "+std::to_string(cell.q)+"   R "+std::to_string(cell.r);
  const float w=.09f+.0384f*coords.size();
  rounded_panel(hud,.94f-w,.79f,w,.12f,.04f,aspect,pine);
  append_text(hud,coords,.985f-w,.828f,.0064f,parchment);
  rounded_panel(hud,-.23f,.79f,.54f,.12f,.04f,aspect,pine);
  const bool blocked=occupied && e.staging();
  const auto status=blocked?U"已占用":occupied?U"已选中":
                    e.panel==BuildPanel::Move?U"移动中":e.panel==BuildPanel::Replace?U"替换中":U"预览";
  sign_text(hud,title_glyphs_,status,-.07f,.85f,.0038f,aspect,blocked?Color{1,.61f,.48f}:honey);
  append_text(hud,std::to_string(e.board.size()),.06f,.826f,.0068f,parchment);
  sign_text(hud,title_glyphs_,U"块",.26f,.85f,.0034f,aspect,parchment);
  if (e.save_error) sign_text(hud,title_glyphs_,U"快捷栏保存失败",0,.68f,.004f,aspect,pine);
  else if (!state.creative_message.empty())
    sign_text(hud,title_glyphs_,state.creative_message,0,.68f,.0040f,aspect,pine);
  if (e.panel==BuildPanel::ConfirmDelete) {
    rounded_panel(hud,-.72f,-.26f,1.44f,.52f,.06f,aspect,pine);
    sign_text(hud,title_glyphs_,U"删除地块及绑定物件？",0,.12f,.0046f,aspect,honey);
    sign_text(hud,title_glyphs_,U"确认后可用撤销恢复",0,-.05f,.0036f,aspect,parchment);
#ifdef _WIN32
    sign_text(hud,title_glyphs_,U"ENTER 删除    ESC 取消",0,-.17f,.0036f,aspect,parchment);
#else
    sign_text(hud,title_glyphs_,U"A 删除    B 取消",0,-.17f,.0036f,aspect,parchment);
#endif
    upload(hud_gpu_,hud);
    draw_mesh(hud_gpu_,false);
    gl_.enable(GL_DEPTH_TEST);
    return;
  }
  if (e.panel==BuildPanel::ReplaceChoice) {
    rounded_panel(hud,-.76f,-.36f,1.52f,.72f,.06f,aspect,pine);
    sign_text(hud,title_glyphs_,U"替换地块布景",0,.23f,.0048f,aspect,honey);
    const std::u32string_view options[]={U"保留当前布景",U"使用新地块默认布景",U"取消"};
    for (int i=0;i<3;++i) {
      const float y=.09f-.16f*i;
      if (e.replace_choice==i) rounded_panel(hud,-.71f,y-.07f,1.42f,.14f,.03f,aspect,honey);
      sign_text(hud,title_glyphs_,options[i],0,y,.0040f,aspect,e.replace_choice==i?pine:parchment);
    }
#ifdef _WIN32
    sign_text(hud,title_glyphs_,U"上下选择    ENTER 确认    ESC 取消",0,-.32f,.0032f,aspect,parchment);
#else
    sign_text(hud,title_glyphs_,U"上下选择    A 确认    B 取消",0,-.32f,.0034f,aspect,parchment);
#endif
    upload(hud_gpu_,hud);
    draw_mesh(hud_gpu_,false);
    gl_.enable(GL_DEPTH_TEST);
    return;
  }
  if (e.panel==BuildPanel::Tools) {
    const int first=static_cast<int>(e.first_tool());
    const int count=static_cast<int>(BuildTool::Screenshot)+1-first;
    const std::u32string_view labels[]={U"复制",U"替换",U"删除",U"撤销",U"重做",
                                      e.show_grid?U"隐藏网格":U"显示网格",
                                      e.river_snap?U"关闭河流吸附":U"开启河流吸附",U"镜头取景",U"摄影模式",U"保存世界",
                                      U"物件库",U"物件工具",U"光照",U"清除布景",U"物件模式",
                                      U"导出 OBJ",U"截图"};
    const int rows=(count+1)/2;
    rounded_panel(hud,-.90f,-.88f,1.80f,1.72f,.06f,aspect,pine);
    sign_text(hud,title_glyphs_,occupied?U"地块操作":U"建造工具",-.65f,.75f,.0046f,aspect,honey);
    for (int i=first;i<first+count;++i) {
      const auto action=static_cast<BuildTool>(i);
      const int offset=i-first;
      const int col=offset/rows, row=offset%rows;
      const float cx=col==0?-.44f:.44f;
      const float y=.60f-.132f*row;
      const bool active=e.tool==action;
      const bool enabled=e.enabled(action);
      if (active) rounded_panel(hud,cx-.34f,y-.064f,.68f,.128f,.028f,aspect,enabled?honey:ink);
      const auto color=!enabled?Color{.55f,.62f,.59f}:active?pine:parchment;
      sign_text(hud,title_glyphs_,labels[i],cx,y,.00375f,aspect,color);
    }
    rounded_panel(hud,-.91f,-.93f,1.82f,.13f,.04f,aspect,pine);
#ifdef _WIN32
    sign_text(hud,title_glyphs_,U"方向键选择   ENTER 确认   ESC 返回   CTRL+Z/Y 撤销重做",
              0,-.86f,.0031f,aspect,parchment);
#else
    sign_text(hud,title_glyphs_,U"方向键选择    A 确认    B 返回",0,-.86f,.0038f,aspect,parchment);
#endif
    upload(hud_gpu_,hud);
    draw_mesh(hud_gpu_,false);
    gl_.enable(GL_DEPTH_TEST);
    return;
  }
  if (e.panel==BuildPanel::Leave) {
    rounded_panel(hud,-.69f,-.36f,1.38f,.75f,.06f,aspect,pine);
    sign_text(hud,title_glyphs_,U"保存本次建造？",0,.26f,.005f,aspect,honey);
    const std::u32string_view choices[]={U"保存并退出",U"不保存退出",U"继续建造"};
    for (int i=0;i<3;++i) {
      const float y=.105f-i*.145f;
      const bool active=e.leave_choice==i;
      if (active) rounded_panel(hud,-.50f,y-.068f,1.0f,.136f,.032f,aspect,honey);
      sign_text(hud,title_glyphs_,choices[i],0,y,.0042f,aspect,active?pine:parchment);
    }
#ifdef _WIN32
    sign_text(hud,title_glyphs_,U"上下选择    ENTER 确认    ESC 取消",0,-.31f,.0033f,aspect,parchment);
#else
    sign_text(hud,title_glyphs_,U"上下选择    A 确认    B 取消",0,-.31f,.0035f,aspect,parchment);
#endif
    upload(hud_gpu_,hud);
    draw_mesh(hud_gpu_,false);
    gl_.enable(GL_DEPTH_TEST);
    return;
  }
  const bool object_mode=e.edit_mode==EditMode::Object && e.panel==BuildPanel::Map;
  if (!e.staging() && e.slots_visible() && !object_mode) for (int i=0;i<7;++i) {
    const float u=(i-3)*.192f;
    const bool selected=e.slots[i]==e.brush.template_index && i==e.slot;
    rounded_panel(hud,u-.089f,-.77f,.178f,.222f,.024f,aspect,selected?honey:parchment);
    append_text(hud,std::to_string(i+1),u-.078f,-.753f,.0046f,ink);
  }
  if (!e.staging() && e.slots_visible() && object_mode) for (int i=0;i<7;++i) {
    const float u=(i-3)*.192f;
    const bool selected=e.object_slots[i]==e.object_brush && i==e.object_slot;
    rounded_panel(hud,u-.089f,-.77f,.178f,.222f,.024f,aspect,selected?honey:parchment);
    append_text(hud,std::to_string(i+1),u-.078f,-.753f,.0042f,ink);
    sign_text(hud,title_glyphs_,object_display_name(e.object_slots[i]),u,-.635f,.00255f,aspect,ink);
  }
  if (object_mode) {
    rounded_panel(hud,-.23f,.79f,.46f,.12f,.04f,aspect,honey);
    sign_text(hud,title_glyphs_,U"物件模式",0,.828f,.0036f,aspect,pine);
  }
  if (e.slots_visible()) rounded_panel(hud,-.95f,-.94f,1.9f,.13f,.04f,aspect,pine);
#ifdef _WIN32
  if (e.slots_visible()) sign_text(hud,title_glyphs_,e.panel==BuildPanel::Move?U"IJKL 移格   Q/E 旋转   ENTER 放下   ESC 取消":
            e.panel==BuildPanel::Replace?U"Q/E 旋转   ENTER 确认替换   ESC 取消":
            object_mode?U"X 物件库   Q/E 旋转物件   ENTER 放置   O 物件工具   H 光照   M 地块模式":
            occupied?U"ENTER 拿起    Q/E 旋转    Y 操作    X 地块库    M 物件模式    ESC 返回":
            U"X 地块库   Q/E 旋转   1-7 切换   ENTER 放置   Y 工具   M 物件模式   ESC 返回",
            0,-.872f,.00305f,aspect,parchment);
#else
  if (e.slots_visible()) sign_text(hud,title_glyphs_,e.panel==BuildPanel::Move?U"右摇杆移格    L/R 旋转    A 放下    B 取消":
            e.panel==BuildPanel::Replace?U"L/R 旋转    A 确认替换    B 取消":
            object_mode?U"X 物件库   L/R 旋转   A 放置   Y 工具   START 切换模式":
            occupied?U"A 拿起    L/R 旋转    Y 操作    X 地块库    B 返回":
            U"X 地块库   L/R 旋转   L2/R2 切换   A 放置   Y 工具   B 返回",
            0,-.872f,.0031f,aspect,parchment);
#endif
  upload(hud_gpu_,hud);
  draw_mesh(hud_gpu_,false);
  gl_.clear(GL_DEPTH_BUFFER_BIT);
  gl_.enable(GL_DEPTH_TEST);
  if (!e.staging() && e.slots_visible()) for (int i=0;i<7;++i) thumbnail(e.slots[i],(i-3)*.192f,-.646f,.11f,width,height);
  gl_.viewport(0,0,width,height);
}

void Renderer::release_decorations(PropBuffers& buffers) {
  for (auto& level : buffers.tiles)
    for (auto& entry : level) gl_.delete_buffers(1,&entry.second.vertex);
  for (auto& entry : buffers.models) gl_.delete_buffers(1,&entry.second.vertex);
  gl_.delete_buffers(1,&buffers.village.vertex);
  gl_.delete_buffers(1,&buffers.duck.vertex);
  buffers = {};
}

void Renderer::upload_model(PropBuffer& gpu, const std::vector<ModelVertex>& model) {
  std::vector<TerrainVertex> vertices;
  vertices.reserve(model.size());
  for (const auto& v : model)
    vertices.push_back({{v.position[0], v.position[1], v.position[2]},
                        {v.position[0], v.position[2]},
                        {v.normal[0], v.normal[1], v.normal[2]},
                        {v.color[0], v.color[1], v.color[2]}});
  gl_.gen_buffers(1, &gpu.vertex);
  gl_.bind_buffer(GL_ARRAY_BUFFER, gpu.vertex);
  if (stats_) stats_->uploads+=vertices.size() * sizeof(TerrainVertex);
  gl_.buffer_data(GL_ARRAY_BUFFER, vertices.size() * sizeof(TerrainVertex),
                  vertices.data(), GL_STATIC_DRAW);
  if (gl_.get_error() != GL_NO_ERROR) throw std::runtime_error("Model upload failed");
  gpu.count = static_cast<GLsizei>(vertices.size());
}

void Renderer::shutdown() {
  release_decorations(decorations_);
  for (auto& primitive : primitives_)
    if (primitive.vertex) gl_.delete_buffers(1, &primitive.vertex);
  auto release = [&](GpuMesh& gpu) {
    if (gpu.index) gl_.delete_buffers(1, &gpu.index);
    if (gpu.vertex) gl_.delete_buffers(1, &gpu.vertex);
    gpu = {};
  };
  for (auto& gpu : board_batches_) release(gpu);
  board_batches_.clear();
  board_batch_count_ = 0;
  for (auto& tile : catalog_tiles_) release(tile);
  for (auto& ring : grid_rings_) release(ring);
  for (GpuMesh* gpu : {&current_gpu_, &next_gpu_, &marker_gpu_,
                       &overlay_gpu_, &hud_gpu_, &award_gpu_, &backdrop_quad_, &menu_ground_, &menu_sky_, &plinth_,
                       &thumb_gpu_}) release(*gpu);
  for (auto& entry : world_thumbnails_)
    if (entry.second.texture) gl_.delete_textures(1, &entry.second.texture);
  world_thumbnails_.clear();
  if (textures_[0]) gl_.delete_textures(textures_.size(), textures_.data());
  textures_ = {};
  if (terrain_program_) gl_.delete_program(terrain_program_);
  terrain_program_ = 0;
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
  if (stats_) stats_->uploads+=mesh.vertices.size() * sizeof(TerrainVertex);
  gl_.buffer_data(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(TerrainVertex),
                  mesh.vertices.data(), GL_DYNAMIC_DRAW);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, gpu.index);
  if (stats_) stats_->uploads+=indices.size() * sizeof(unsigned short);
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
  const auto pose = decoration_pose(tile,tile.landmark_id());
  draw_props(pose.key,pose.rotation);
}

void Renderer::draw_props(const std::string& key, int rotation) {
  gl_.uniform1(terrain_rotation_, rotation * 1.04719755f);
  draw_props(decorations_.tiles[0].at(key));
}

void Renderer::draw_props(const PropBuffer& props) {
  bind_vertices(props.vertex);
  gl_.uniform1(terrain_textured_,0);
  gl_.uniform3(diffuse_,1,1,1);
  gl_.uniform1(specular_,0);
  if (stats_) stats_->group=FrameStats::Props;
  if (stats_) stats_->draw(props.count);
  if (stats_) stats_->group=FrameStats::Interface;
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
    if (stats_) stats_->draw(mesh.count[group]);
    gl_.draw_elements(GL_TRIANGLES, mesh.count[group], GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(mesh.start[group]) * sizeof(unsigned short)));
  }
}

void Renderer::upload_board(const std::vector<PlacedTile>& placed) {
  const auto start=stats_ ? SDL_GetPerformanceCounter() : 0;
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
  for (std::size_t i=0;i<placed.size();++i) {
    const auto& piece=placed[i];
    const auto contacts = score_placement(placed, piece.coord, piece.tile);
    for (int d=0; d<6; ++d)
      if (const auto* key = shoreline_layout(piece.tile,contacts,d))
        shores_.push_back({i,piece.coord,key,5-d});
    const auto mesh = make_textured_tile(piece.tile, 1.f, .28f, contacts);
    if (board.vertices.size()+mesh.vertices.size() > capacity) flush();
    append_world_tile(board, mesh, piece.coord.q, piece.coord.r, 0);
  }
  if (!board.vertices.empty()) flush();
  if (stats_) {
    ++stats_->rebuilds;
    stats_->rebuild_ms+=1000.*(SDL_GetPerformanceCounter()-start)/SDL_GetPerformanceFrequency();
  }
}

void Renderer::draw_objects(const Creative& e) {
  auto draw_object = [&](const SceneObject& object) {
    const PropBuffer* props = nullptr;
    if (object.kind == ObjectKind::Primitive) {
      const int index = static_cast<int>(object.primitive);
      if (index >= 0 && index < primitive_count) props = &primitives_[index];
    } else {
      const auto found = decorations_.models.find(object.resource);
      if (found != decorations_.models.end()) props = &found->second;
    }
    if (!props || !props->count) return;
    const auto world = object_transform(object, editor_preview_);
    gl_.uniform3(terrain_offset_, world.position[0], world.position[1], world.position[2]);
    gl_.uniform1(terrain_rotation_, world.rotation);
    gl_.uniform1(terrain_scale_, world.scale);
    gl_.uniform3(terrain_tint_, object.color[0], object.color[1], object.color[2]);
    int texture = -1;
    if (object.texture == "G") texture = 0;
    else if (object.texture == "F") texture = 1;
    else if (object.texture == "W") texture = 2;
    else if (object.texture == "V") texture = 3;
    const bool use_texture = texture >= 0 && textures_[texture];
    gl_.uniform1(terrain_textured_, use_texture ? 1.f : 0.f);
    if (use_texture) gl_.bind_texture(GL_TEXTURE_2D, textures_[texture]);
    gl_.uniform3(diffuse_, 1, 1, 1);
    gl_.uniform1(specular_, object.specular);
    bind_vertices(props->vertex);
    if (stats_) stats_->group=FrameStats::Objects;
    if (stats_) stats_->draw(props->count);
    if (stats_) stats_->group=FrameStats::Interface;
    gl_.draw_arrays(GL_TRIANGLES, 0, props->count);
  };
  for (const auto& object : e.objects)
    if (!e.hidden_by_preview(object)) draw_object(object);
  for (const auto& object : editor_extras_) draw_object(object);
  if (!e.photo_mode)
  if (const auto* selected = e.selected()) {
    const auto world = object_transform(*selected, editor_preview_);
    gl_.uniform3(terrain_offset_, world.position[0], 0.06f, world.position[2]);
    gl_.uniform1(terrain_rotation_, world.rotation);
    gl_.uniform1(terrain_scale_, std::clamp(world.scale, 0.55f, 2.5f));
    gl_.uniform3(terrain_tint_, 1.f, .79f, .29f);
    gl_.uniform1(terrain_unlit_, 1);
    gl_.uniform1(terrain_textured_, 0);
    gl_.uniform3(diffuse_, 1, 1, 1);
    gl_.uniform1(specular_, 0);
    draw_mesh(grid_rings_[0],false);
    gl_.uniform1(terrain_unlit_, 0);
    gl_.uniform1(terrain_scale_, 1);
    gl_.uniform1(terrain_rotation_, 0);
  }
  gl_.uniform3(terrain_offset_, 0, 0, 0);
  gl_.uniform1(terrain_rotation_, 0);
  gl_.uniform1(terrain_scale_, 1);
  gl_.uniform3(terrain_tint_, 1, 1, 1);
  gl_.uniform1(terrain_textured_, 0);
  gl_.uniform3(diffuse_, 1, 1, 1);
  gl_.uniform1(specular_, 0);
}

void Renderer::draw_board(const std::vector<PlacedTile>& pieces, const Matrix* decoration_mvp,
                          float diameter_scale) {
  if (stats_) stats_->group=FrameStats::Terrain;
  for (std::size_t i=0; i<board_batch_count_; ++i) draw_mesh(board_batches_[i], true);
  if (stats_) stats_->group=FrameStats::Props;
  if (decoration_mvp) {
    const auto& mvp=*decoration_mvp;
    const bool use_lod=!decorations_.tiles[1].empty();
    tile_lods_.resize(pieces.size(),-1);
    for (std::size_t i=0;i<pieces.size();++i) {
      const auto& placed=pieces[i];
      const auto pose=decoration_pose(placed.tile,placed.tile.landmark_id());
      const auto& full=decorations_.tiles[0].at(pose.key);
      const float x=1.7320508f*(placed.coord.q+.5f*placed.coord.r), z=1.5f*placed.coord.r;
      const float depth=mvp[3]*x+mvp[7]*.14f+mvp[11]*z+mvp[15];
      int& level=tile_lods_[i];
      level=use_lod ? decoration_lod(diameter_scale/std::max(.001f,depth),level) : 0;
      if (!full.bounds.intersects(mvp,x,z)) continue;
      const auto& props=level==0 ? full : decorations_.tiles[level].at(pose.key);
      if (stats_) ++stats_->lod_tiles[level];
      gl_.uniform3(terrain_offset_,x,0,z);
      gl_.uniform1(terrain_rotation_,pose.rotation*1.04719755f);
      draw_props(props);
    }
  }
  for (const auto& shore : shores_) {
    gl_.uniform3(terrain_offset_,1.7320508f*(shore.coord.q+.5f*shore.coord.r),0,1.5f*shore.coord.r);
    // A joined candidate is appended after the placed board and keeps LOD0.
    const int level=decoration_mvp && shore.tile<pieces.size() ? tile_lods_[shore.tile] : 0;
    gl_.uniform1(terrain_rotation_,shore.rotation*1.04719755f);
    draw_props(decorations_.tiles[level].at(shore.key));
  }
  if (stats_) stats_->group=FrameStats::Interface;
  gl_.uniform3(terrain_offset_,0,0,0);
  gl_.uniform1(terrain_rotation_,0);
}

void Renderer::prepare_tiles(const GameSession& game, bool joined) {
  if (cached_seed_!=game.seed() || cached_draw_count_<0) tile_lods_.clear();
  const bool changed = cached_seed_ != game.seed() || cached_draw_count_ != game.draw_count() ||
                       cached_board_size_ != game.board().size() ||
                       cached_unlocks_ != game.opening_profile().unlocked;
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
    upload_board(placed);
  }
  if (new_shape && !joined && game.current())
    upload(current_gpu_, make_textured_tile(*game.current(), 1.f, .28f));
  if (changed && game.next())
    upload(next_gpu_, make_textured_tile(*game.next(), 1.f, .28f));
  cached_unlocks_ = game.opening_profile().unlocked;
  cached_seed_ = game.seed();
  cached_draw_count_ = game.draw_count();
  cached_board_size_ = game.board().size();
  cached_cursor_ = game.cursor();
  cached_edges_ = edges;
  cached_joined_ = joined;
}

void Renderer::draw_normal(const NormalFlow& flow, const Camera& source, int width,
                           int height, float award_time, const BoardEntrance& entrance) {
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
  Camera camera=source;
  float elevation=.11f+.49f*entrance.rise();
  const float amount=pause_signs_.opening();
  if (amount>0) {
    // Frame the last tile on the right throughout pause, independent of focus.
    const auto cell=game->board().back().coord;
    camera.azimuth-=amount*.37f;
    elevation-=amount*.08f;
    camera.distance+=amount*(3.25f-source.distance);
    const float shift=.32f*camera.distance;
    const float x=1.7320508f*(cell.q+.5f*cell.r)-shift*std::cos(camera.azimuth);
    const float z=1.5f*cell.r+shift*std::sin(camera.azimuth);
    camera.target[0]+=amount*(x-source.target[0]);
    camera.target[2]+=amount*(z-source.target[2]);
  }
  const Matrix view = camera.view_matrix(elevation);
  const Matrix mvp = multiply(projection, view);
  gl_.uniform3(eye_,camera.target[0]+view[2]*camera.distance,
               camera.target[1]+view[6]*camera.distance,camera.target[2]+view[10]*camera.distance);
  gl_.uniform_matrix(terrain_mvp_, 1, GL_FALSE, mvp.data());
  gl_.uniform1(terrain_unlit_, 0.0f);
  gl_.uniform1(terrain_rotation_, 0.0f);
  gl_.uniform3(terrain_offset_, 0, 0, 0);
  gl_.uniform3(terrain_tint_, 1, 1, 1);
  const float opacity=entrance.hud();
  const bool settled=entrance.rise()>=1;
  const auto& mouths = preview_score.lake_mouths;
  const bool joined = settled && legal && flow.page() == NormalPage::Playing &&
      (game->current()->is_river() || std::any_of(mouths.begin(), mouths.end(), [](bool m) { return m; }));
  const int panel = std::min(width / 5, height / 5);
  const int margin = std::max(6, height / 40);
  if (game) {
    prepare_tiles(*game, joined);
    draw_board(game->board(), &mvp, height*f);
    if (entrance.rise() < .68f) return;
    TerrainMesh markers;
    if (settled && flow.page()!=NormalPage::Review && game->highlight_tasks()) {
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
                   lift+12.f*(1.f-entrance.rise()), 1.5f * cursor.r);
      if (!legal) gl_.uniform3(terrain_tint_, 1.4f, 0.35f, 0.35f);
      if (!joined) draw_mesh(current_gpu_, true);
      draw_decorations(*game->current());
      if (settled && game->current()->quest && game->highlight_tasks())
        append_task_outline(markers, 1.7320508f * (cursor.q + cursor.r * 0.5f),
                            lift + .33f, 1.5f * cursor.r);
      if (settled && legal) append_contact_markers(markers, cursor, preview_score, joined);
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
    if (game->next() && flow.page() == NormalPage::Playing && opacity>0) {
      const int x = width - panel - margin, y = margin-static_cast<int>((1-opacity)*(panel+margin));
      gl_.enable(GL_SCISSOR_TEST);
      gl_.scissor(x, y, panel, panel);
      gl_.clear(GL_DEPTH_BUFFER_BIT);
      gl_.disable(GL_SCISSOR_TEST);
      gl_.viewport(x, y, panel, panel);
      const int layers = std::min(game->remaining()-2, 3);
      constexpr float tileHeight = .28f;
      Camera preview;
      preview.target = {0, -.5f * layers * tileHeight, 0};
      preview.distance = 2.85f;
      if (game->next()->template_index >= base_template_count) {
        preview.target[1] += .26f;
        preview.distance = 3.30f;
      }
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

  if (opacity==0) return;
  TerrainMesh hud;
  const Color gold{1.0f, 0.81f, 0.38f};
  TerrainMesh award;
  if (flow.page() == NormalPage::Playing) {
    for (std::size_t i = 0; i <= game->board().size(); ++i) {
      const bool candidate=i==game->board().size();
      if (candidate && !game->current()) continue;
      const Tile& tile = candidate ? *game->current() : game->board()[i].tile;
      const auto& q = tile.quest;
      if(!q || (q->status!=QuestStatus::Active && !q->flag)) continue;
      QuestProgress p=candidate?QuestProgress{}
          :quest_progress(game->board(),regions,i);
      const QuestOutcome* outcome=nullptr;
      if(legal) for(const auto& o:forecast.quests)
        if(o.tile_index==i) {outcome=&o;break;}
      const HexCoord c=candidate?game->cursor():game->board()[i].coord;
      float x, y;
      const float lift = candidate && !joined ? .38f : 0.f;
      if (!project_tile(mvp,c,.80f+lift,x,y)) continue;
      if (tile.template_index >= base_template_count) {
        const auto pose = decoration_pose(tile,tile.landmark_id());
        const float top = decorations_.tiles[0].at(pose.key).bounds.top;
        float roof_x, roof_y;
        if (project_tile(mvp,c,top+lift+.10f,roof_x,roof_y))
          y = std::max(y,roof_y);
      }
      y = std::min(y,.90f);
      const int remaining = q->flag ? (outcome ? outcome->open_edges : p.open_edges)
          : outcome ? outcome->remaining : candidate ? q->target : p.remaining;
      quest_badge(hud, x, y, aspect, *q, remaining, outcome);
    }
  }

  const bool paused = flow.page() == NormalPage::Paused;
  const bool finished = flow.page() == NormalPage::Finished;
  const float extra = finished && !game->discoveries().empty()
      ? .10f + .092f*((game->discoveries().size()+1)/2) : 0.f;
  if (finished) rounded_panel(hud,-.48f,-.56f-extra/2,.96f,1.01f+extra,.055f,aspect,parchment);
  auto centered_text = [&](const std::string& label, float y, float pixel, Color color) {
    append_text(hud,label,-.5f*(6*label.size()-1)*pixel,y,pixel,color);
  };
  auto dialog_button = [&](const std::string& label, float y, bool selected) {
    if (selected) rounded_panel(hud,-.33f,y-.03f,.66f,.12f,.04f,aspect,pine);
    centered_text(label,y,.0077f,selected ? parchment : ink);
  };
  if (flow.page() == NormalPage::Playing) {
    if (const auto* item = flow.notice()) {
      rounded_panel(hud,-.95f,.76f,.86f,.18f,.05f,aspect,pine);
      sign_text(hud,title_glyphs_,U"解锁",-.805f,.85f,.0044f,aspect,gold);
      sign_text(hud,title_glyphs_,item->name,-.40f,.85f,.0047f,aspect,parchment);
    }
    if (flow.profile_error()) {
      rounded_panel(hud,-.95f,-.93f,.83f,.115f,.035f,aspect,ink);
      sign_text(hud,title_glyphs_,U"成就档案未保存",-.535f,-.87f,.0046f,aspect,gold);
    }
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
  } else if (flow.page()==NormalPage::Review) {
    rounded_panel(hud,-.94f,.76f,.90f,.15f,.04f,aspect,pine);
    sign_text(hud,title_glyphs_,U"终局回顾",-.718f,.84f,.0042f,aspect,parchment);
    append_text(hud,std::to_string(game->score()),-.46f,.81f,.008f,parchment);
#ifdef _WIN32
    const auto hint=U"ESC 返回";
#else
    const auto hint=U"B 返回";
#endif
    rounded_panel(hud,-.94f,-.92f,.45f,.13f,.04f,aspect,pine);
    sign_text(hud,title_glyphs_,hint,-.72f,-.85f,.0041f,aspect,parchment);
  } else if (paused) {
    rounded_panel(hud,-.936f,.772f,.48f,.14f,.04f,aspect,pine);
    sign_text(hud,title_glyphs_,U"游戏暂停",-.694f,.842f,.0044f,aspect,parchment);
    hang_signs(hud,title_glyphs_,pause_signs_,MenuLayer::Pause,flow.pause_selection(),flow,mvp,aspect);
    std::ostringstream seed;
    seed << "SEED " << std::setw(8) << std::setfill('0') << game->seed()
         << "   RULES " << normal_rules_version;
    rounded_panel(hud,.21f,-.925f,.745f,.125f,.038f,aspect,parchment);
    append_text(hud,seed.str(),.248f,-.884f,.0049f,ink);
  } else if (finished) {
    const auto first = hud.vertices.size();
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
    if (extra > 0) {
      sign_text(hud,title_glyphs_,U"本局新解锁",0,-.335f,.0039f,aspect,pine);
      for (std::size_t i=0; i<game->discoveries().size(); ++i)
        sign_text(hud,title_glyphs_,definition(game->discoveries()[i]).name,
                  i%2 ? .22f : -.22f,-.43f-.092f*(i/2),.00355f,aspect,ink);
    }
    dialog_button("BACK",-.445f-extra,true);
    for (auto i=first; i<hud.vertices.size(); ++i) hud.vertices[i].position[1]+=extra/2;
  }
  if (!flow.message().empty() && (paused || finished || flow.message()==U"保存失败")) {
    rounded_panel(hud,-.74f,-.715f,.72f,.133f,.04f,aspect,pine);
    sign_text(hud,title_glyphs_,flow.message(),-.38f,-.645f,.0041f,aspect,parchment);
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
  if (opacity<1) {
    gl_.enable(GL_BLEND);
    gl_.blend_func(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    gl_.uniform1(terrain_opacity_,opacity);
    gl_.uniform3(terrain_offset_,0,-.04f*(1-opacity),0);
  }
  draw_mesh(hud_gpu_, false);
  if (opacity<1) {
    gl_.uniform1(terrain_opacity_,1);
    gl_.disable(GL_BLEND);
  }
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
