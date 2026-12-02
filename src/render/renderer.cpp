#include "renderer.hpp"

#include <array>
#include <cstddef>
#include <fstream>
#include <sstream>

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

std::array<const char*, 7> glyph(char c) {
  switch (c) {
    case 'A': return {".###.","#...#","#...#","#####","#...#","#...#","#...#"};
    case 'B': return {"####.","#...#","#...#","####.","#...#","#...#","####."};
    case 'C': return {".####","#....","#....","#....","#....","#....",".####"};
    case 'D': return {"####.","#...#","#...#","#...#","#...#","#...#","####."};
    case 'E': return {"#####","#....","#....","####.","#....","#....","#####"};
    case 'I': return {"#####","..#..","..#..","..#..","..#..","..#..","#####"};
    case 'K': return {"#...#","#..#.","#.#..","##...","#.#..","#..#.","#...#"};
    case 'L': return {"#....","#....","#....","#....","#....","#....","#####"};
    case 'M': return {"#...#","##.##","#.#.#","#.#.#","#...#","#...#","#...#"};
    case 'N': return {"#...#","##..#","#.#.#","#..##","#...#","#...#","#...#"};
    case 'O': return {".###.","#...#","#...#","#...#","#...#","#...#",".###."};
    case 'P': return {"####.","#...#","#...#","####.","#....","#....","#...."};
    case 'R': return {"####.","#...#","#...#","####.","#.#..","#..#.","#...#"};
    case 'S': return {".####","#....","#....",".###.","....#","....#","####."};
    case 'T': return {"#####","..#..","..#..","..#..","..#..","..#..","..#.."};
    case 'V': return {"#...#","#...#","#...#","#...#","#...#",".#.#.","..#.."};
    case 'X': return {"#...#","#...#",".#.#.","..#..",".#.#.","#...#","#...#"};
    case 'Y': return {"#...#","#...#",".#.#.","..#..","..#..","..#..","..#.."};
    default: return {".....",".....",".....",".....",".....",".....","....."};
  }
}

void append_label(Mesh& mesh, const char* word, float center_x, float bottom_y) {
  const std::size_t length = std::char_traits<char>::length(word);
  const float pixel = 0.011f;
  const float left = center_x - static_cast<float>(length * 6 - 1) * pixel * 0.5f;
  for (std::size_t letter = 0; letter < length; ++letter) {
    const auto rows = glyph(word[letter]);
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
}  // namespace

bool Renderer::init(const Mesh& mesh, const Mesh& task_mesh, const std::string& asset_dir, std::string& error) {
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
  task_index_start_ = static_cast<GLsizei>(combined.indices.size());
  task_index_count_ = static_cast<GLsizei>(task_mesh.indices.size());
  const auto vertex_offset = static_cast<unsigned short>(combined.vertices.size());
  combined.vertices.insert(combined.vertices.end(), task_mesh.vertices.begin(), task_mesh.vertices.end());
  for (unsigned short index : task_mesh.indices)
    combined.indices.push_back(static_cast<unsigned short>(vertex_offset + index));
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
  const char* normal_labels[] = {"A PLACE B BACK Y MARK", "READY", "PLACED"};
  const float normal_y[] = {-0.84f, 0.75f, 0.75f};
  for (int i = 5; i < 8; ++i) {
    label_start_[i] = static_cast<GLsizei>(combined.indices.size());
    append_label(combined, normal_labels[i - 5], 0.0f, normal_y[i - 5]);
    label_count_[i] = static_cast<GLsizei>(combined.indices.size()) - label_start_[i];
  }
  gl_.gen_buffers(1, &vertex_buffer_);
  gl_.gen_buffers(1, &index_buffer_);
  gl_.bind_buffer(GL_ARRAY_BUFFER, vertex_buffer_);
  gl_.buffer_data(GL_ARRAY_BUFFER, combined.vertices.size() * sizeof(Vertex), combined.vertices.data(), GL_STATIC_DRAW);
  gl_.bind_buffer(GL_ELEMENT_ARRAY_BUFFER, index_buffer_);
  gl_.buffer_data(GL_ELEMENT_ARRAY_BUFFER, combined.indices.size() * sizeof(unsigned short), combined.indices.data(), GL_STATIC_DRAW);
  gl_.enable(GL_DEPTH_TEST);
  return true;
}

void Renderer::draw(const AppState& state, const NormalDemo& demo, const Camera& camera, int width, int height) {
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
  const Matrix mvp = multiply(projection, state.screen == Screen::Normal ? camera.view_matrix() : view);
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
  if (state.screen == Screen::Normal) {
    gl_.uniform3(offset_location_, 1.7320508f, demo.placed ? 0.0f : 0.35f, 0.0f);
    gl_.uniform3(tint_location_, demo.highlight ? 1.55f : 1.0f,
                                demo.highlight ? 1.45f : 1.0f,
                                demo.highlight ? 0.55f : 1.0f);
    gl_.uniform1(rotation_location_, demo.angle_radians());
    gl_.draw_elements(GL_TRIANGLES, task_index_count_, GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(task_index_start_) * sizeof(unsigned short)));
    gl_.uniform1(rotation_location_, 0.0f);
  }
  const Matrix identity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  gl_.uniform_matrix(mvp_location_, 1, GL_FALSE, identity.data());
  const int first = count == 3 ? 0 : state.screen == Screen::Creative ? 1 : 8;
  const int last = count == 3 ? 3 : state.screen == Screen::Creative ? 2 : 8;
  for (int i = first; i < last; ++i) {
    gl_.uniform3(offset_location_, count == 3 ? 0.0f : -((i - 1) * 0.49f), 0, 0);
    const float light = count == 3 && i != state.selection ? 0.45f : 1.0f;
    gl_.uniform3(tint_location_, light, light, light);
    gl_.draw_elements(GL_TRIANGLES, label_count_[i], GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(label_start_[i]) * sizeof(unsigned short)));
  }
  const int footer = count == 3 ? 3 : state.screen == Screen::Creative ? 4 : 5;
  gl_.uniform3(offset_location_, 0, 0, 0);
  gl_.uniform3(tint_location_, 0.7f, 0.7f, 0.7f);
  gl_.draw_elements(GL_TRIANGLES, label_count_[footer], GL_UNSIGNED_SHORT,
      reinterpret_cast<const void*>(static_cast<std::size_t>(label_start_[footer]) * sizeof(unsigned short)));
  if (state.screen == Screen::Normal) {
    const int status = demo.placed ? 7 : 6;
    gl_.uniform3(tint_location_, 1.0f, 1.0f, 1.0f);
    gl_.draw_elements(GL_TRIANGLES, label_count_[status], GL_UNSIGNED_SHORT,
        reinterpret_cast<const void*>(static_cast<std::size_t>(label_start_[status]) * sizeof(unsigned short)));
  }
}

void Renderer::shutdown() {
  if (index_buffer_) gl_.delete_buffers(1, &index_buffer_);
  if (vertex_buffer_) gl_.delete_buffers(1, &vertex_buffer_);
  if (program_) gl_.delete_program(program_);
  index_buffer_ = vertex_buffer_ = program_ = 0;
}
