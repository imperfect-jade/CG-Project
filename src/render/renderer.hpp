#pragma once
#include "app/app_state.hpp"
#include "app/performance.hpp"
#include "scene/camera.hpp"
#include "scene/menu_scene.hpp"
#include "app/normal_flow.hpp"
#include "scene/terrain_mesh.hpp"
#include "scene/primitive.hpp"
#include "scene/decoration.hpp"
#include "io/obj_model.hpp"
#include <map>

#include <SDL.h>
#include "gles.hpp"
#include "assets/art_pack.hpp"
#include <array>
#include <string>
#include <vector>

class Music;

class Renderer {
 public:
  bool init(const std::string& asset_dir, std::string& error);
  void draw(const AppState& state, const NormalFlow& flow, const Camera& camera,
            int width, int height, float award_time, const Music& music, float seconds,
            const BoardEntrance& entrance);
  void draw_save_prompt(const NormalFlow&,int width,int height);
  void draw_world_prompt(const AppState&,int width,int height);
  bool capture_thumbnail(const CreativeMapData&,CreativeThumbnail&);
  bool capture_screenshot(int width, int height, std::vector<unsigned char>& rgba);
  bool scene_models(std::map<std::string, std::vector<ModelVertex>>& models, std::string& error) const;
  void monitor(FrameStats* stats) { stats_=stats; }
  void draw_performance(const Performance&,int width,int height);
  void shutdown();
  void enter_materials() { selected_pack_ = active_pack_; }
  void move_material(int step);
  void choose_material();

 private:
  bool activate_pack(int index, std::string& error);
  void draw_settings(const AppState& state, const Music& music, int width, int height);
  void material_panel(TerrainMesh& panel, TerrainMesh& swatches, float aspect);
  std::vector<ArtPack> packs_;
  int selected_pack_ = 0, active_pack_ = -1;
  std::filesystem::path preference_;
  std::string pack_message_;
  struct Gl {
    decltype(&glGetError) get_error{};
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
    decltype(&glDrawArrays) draw_arrays{};
    decltype(&glDrawElements) draw_elements{};
    decltype(&glClearColor) clear_color{};
    decltype(&glClear) clear{};
    decltype(&glEnable) enable{};
    decltype(&glViewport) viewport{};
    decltype(&glDeleteBuffers) delete_buffers{};
    decltype(&glDeleteShader) delete_shader{};
    decltype(&glDeleteProgram) delete_program{};
    decltype(&glGenTextures) gen_textures{};
    decltype(&glBindTexture) bind_texture{};
    decltype(&glTexImage2D) tex_image{};
    decltype(&glTexParameteri) tex_parameter{};
    decltype(&glGenerateMipmap) generate_mipmap{};
    decltype(&glDeleteTextures) delete_textures{};
    decltype(&glActiveTexture) active_texture{};
    decltype(&glUniform1i) uniform1i{};
    decltype(&glDisable) disable{};
    decltype(&glBlendFunc) blend_func{};
    decltype(&glScissor) scissor{};
    decltype(&glGenFramebuffers) gen_framebuffers{};
    decltype(&glBindFramebuffer) bind_framebuffer{};
    decltype(&glFramebufferTexture2D) framebuffer_texture{};
    decltype(&glFramebufferRenderbuffer) framebuffer_renderbuffer{};
    decltype(&glCheckFramebufferStatus) check_framebuffer{};
    decltype(&glDeleteFramebuffers) delete_framebuffers{};
    decltype(&glGenRenderbuffers) gen_renderbuffers{};
    decltype(&glBindRenderbuffer) bind_renderbuffer{};
    decltype(&glRenderbufferStorage) renderbuffer_storage{};
    decltype(&glDeleteRenderbuffers) delete_renderbuffers{};
    decltype(&glReadPixels) read_pixels{};
  } gl_;
  struct GpuMesh {
    GLuint vertex = 0;
    GLuint index = 0;
    std::array<GLsizei, terrain_groups> start{};
    std::array<GLsizei, terrain_groups> count{};
  };
  struct PropBuffer { GLuint vertex = 0; GLsizei count = 0; DecorationBounds bounds; };
  struct PropBuffers {
    std::array<std::map<std::string,PropBuffer>,4> tiles;
    std::map<std::string,PropBuffer> models;
    PropBuffer village, duck;
  };
  PropBuffers decorations_;
  std::array<PropBuffer, primitive_count> primitives_{};
  std::vector<int> tile_lods_;
  struct ShoreInstance { std::size_t tile; HexCoord coord; std::string key; int rotation; };
  std::vector<ShoreInstance> shores_;
  std::filesystem::path layout_;
  void release_decorations(PropBuffers& buffers);
  void upload_model(PropBuffer& gpu, const std::vector<ModelVertex>& model);
  void draw_objects(const Creative& editor);
  void bind_vertices(GLuint buffer);
  void draw_props(const PropBuffer& props);
  void draw_decorations(const Tile& tile);
  void draw_props(const std::string& key, int rotation);
  void upload(GpuMesh& gpu, const TerrainMesh& mesh);
  void draw_mesh(const GpuMesh& mesh, bool textured);
  void upload_board(const std::vector<PlacedTile>& placed);
  void draw_board(const std::vector<PlacedTile>& placed, const std::array<float,16>* decoration_mvp,
                  float diameter_scale=0);
  std::vector<PlacedTile> editor_preview_;
  std::vector<SceneObject> editor_extras_;
  DecorationLayout layout_data_;
  std::map<std::string, std::vector<ModelVertex>> models_;
  void draw_library(const Creative& editor,int width,int height);
  void draw_object_library(const Creative& editor,int width,int height);
  void draw_object_tools(TerrainMesh& panel,const Creative& editor,float aspect);
  void draw_lighting(TerrainMesh& panel,const Creative& editor,float aspect);
  struct CachedThumbnail { GLuint texture=0; std::filesystem::file_time_type time{}; };
  std::map<std::string,CachedThumbnail> world_thumbnails_;
  GLuint world_thumbnail_texture(const CreativeMapEntry&);
  void draw_texture_quad(GLuint texture,float x,float y,float width,float height);
  GpuMesh thumb_gpu_;
  void thumbnail(int id,float x,float y,float size,int width,int height);
  unsigned cached_revision_ = 0;
  int cached_brush_ = -1;
  int cached_rotation_ = -1;
  std::array<char,6> editor_edges_{};
  void prepare_tiles(const GameSession& game, bool joined);
  void draw_normal(const NormalFlow& flow, const Camera& camera, int width, int height,
                   float award_time, const BoardEntrance& entrance);
  void draw_editor(const AppState& state, const Camera& camera, int width, int height);
  std::array<GpuMesh,3> grid_rings_;
  GLuint terrain_program_ = 0;
  std::vector<unsigned char> title_glyphs_;
  float backdrop_aspect_ = 0;
  GpuMesh backdrop_quad_;
  GpuMesh menu_ground_, menu_sky_, plinth_;
  MenuScene menu_, pause_signs_;
  void draw_menu(const AppState& state, const NormalFlow& flow, int width, int height,
                 float seconds, const BoardEntrance& entrance, const Music& music);
  void draw_collection(int selected, const NormalFlow& flow, int width, int height);
  std::array<GpuMesh, Creative::type_count> catalog_tiles_{};
  GLint silhouette_ = -1;
  void draw_sky(float opacity);
  void backdrop(int width, int height, float brightness);
  void music_panel(TerrainMesh& panel, const Music& music, int row, float aspect);
  // Four surfaces, the board background and the optional bank texture.
  std::array<GLuint, 6> textures_{};
  std::vector<GpuMesh> board_batches_;
  std::size_t board_batch_count_ = 0;
  FrameStats* stats_=nullptr;
  GpuMesh overlay_gpu_;
  std::array<std::string,3> overlay_lines_{};
  GpuMesh current_gpu_, next_gpu_, marker_gpu_, hud_gpu_, award_gpu_;
  std::bitset<landmarks.size()> cached_unlocks_;
  std::size_t cached_board_size_ = 0;
  int cached_draw_count_ = -1;
  std::uint32_t cached_seed_ = 0;
  HexCoord cached_cursor_{};
  std::array<char, 6> cached_edges_{};
  bool cached_joined_ = false;
  GLint terrain_mvp_ = -1, terrain_offset_ = -1, terrain_rotation_ = -1, terrain_scale_ = -1;
  GLint terrain_light_dir_ = -1, terrain_light_color_ = -1, terrain_light_intensity_ = -1;
  GLint diffuse_ = -1, specular_ = -1, eye_ = -1;
  GLint terrain_tint_ = -1, terrain_textured_ = -1, terrain_unlit_ = -1, terrain_opacity_ = -1;
};
