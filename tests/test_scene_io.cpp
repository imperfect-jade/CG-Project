#include "app/creative.hpp"
#include "io/image_png.hpp"
#include "io/obj_scene.hpp"
#include "scene/primitive.hpp"

#include <cassert>
#include <chrono>
#include <cmath>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {
fs::path temp_folder(const std::string& name) {
  const auto folder = fs::temp_directory_path() /
      (name + "-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directories(folder);
  return folder;
}

std::vector<unsigned char> bytes(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return std::vector<unsigned char>(std::istreambuf_iterator<char>(in), {});
}

unsigned int read_u32(const std::vector<unsigned char>& data, std::size_t offset) {
  return (static_cast<unsigned int>(data[offset]) << 24) |
         (static_cast<unsigned int>(data[offset + 1]) << 16) |
         (static_cast<unsigned int>(data[offset + 2]) << 8) |
         static_cast<unsigned int>(data[offset + 3]);
}

std::vector<unsigned char> decode_png_pixels(const fs::path& path, int& width, int& height) {
  const auto data = bytes(path);
  const unsigned char signature[] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
  assert(data.size() > 8);
  for (std::size_t i = 0; i < sizeof(signature); ++i) assert(data[i] == signature[i]);
  std::size_t offset = 8;
  std::vector<unsigned char> idat;
  bool saw_ihdr = false, saw_iend = false;
  while (offset + 12 <= data.size()) {
    const auto length = read_u32(data, offset);
    const std::string type(reinterpret_cast<const char*>(data.data() + offset + 4), 4);
    const std::size_t start = offset + 8;
    assert(start + length + 4 <= data.size());
    if (type == "IHDR") {
      assert(length == 13);
      width = static_cast<int>(read_u32(data, start));
      height = static_cast<int>(read_u32(data, start + 4));
      assert(data[start + 8] == 8 && data[start + 9] == 6);
      saw_ihdr = true;
    } else if (type == "IDAT") {
      idat.insert(idat.end(), data.begin() + start, data.begin() + start + length);
    } else if (type == "IEND") {
      assert(length == 0);
      saw_iend = true;
    }
    offset = start + length + 4;
  }
  assert(saw_ihdr && saw_iend && !idat.empty());
  assert(idat.size() > 6 && idat[0] == 0x78);
  std::vector<unsigned char> raw;
  std::size_t at = 2;
  while (at < idat.size()) {
    const unsigned char header = idat[at++];
    assert((header & 6) == 0); // Stored deflate blocks.
    const bool last = (header & 1) != 0;
    const unsigned short length = static_cast<unsigned short>(idat[at] | (idat[at + 1] << 8));
    const unsigned short inverse = static_cast<unsigned short>(idat[at + 2] | (idat[at + 3] << 8));
    assert(static_cast<unsigned short>(length ^ 0xffffu) == inverse);
    at += 4;
    assert(at + length <= idat.size());
    raw.insert(raw.end(), idat.begin() + at, idat.begin() + at + length);
    at += length;
    if (last) break;
  }
  assert(at + 4 == idat.size()); // Trailing Adler-32.
  const std::size_t stride = static_cast<std::size_t>(width) * 4;
  assert(raw.size() == (stride + 1) * static_cast<std::size_t>(height));
  std::vector<unsigned char> pixels;
  for (int y = 0; y < height; ++y) {
    assert(raw[y * (stride + 1)] == 0);
    const auto begin = raw.begin() + y * (stride + 1) + 1;
    pixels.insert(pixels.end(), begin, begin + stride);
  }
  return pixels;
}

void test_png_writer() {
  const auto folder = temp_folder("hexhaven-png-test");
  assert(next_screenshot_path(folder) == folder / "screenshot-01.png");
  const unsigned char pixels[] = {
      1, 2, 3, 255, 10, 20, 30, 40,
      200, 150, 100, 50, 0, 0, 0, 0};
  const auto path = folder / "shot.png";
  assert(write_png(path, 2, 2, pixels));
  int width = 0, height = 0;
  const auto decoded = decode_png_pixels(path, width, height);
  assert(width == 2 && height == 2 && decoded.size() == sizeof(pixels));
  for (std::size_t i = 0; i < sizeof(pixels); ++i) assert(decoded[i] == pixels[i]);
  assert(next_screenshot_path(folder) == folder / "screenshot-01.png");
  assert(write_png(folder / "screenshot-01.png", 2, 2, pixels));
  assert(write_png(folder / "screenshot-03.png", 2, 2, pixels));
  assert(next_screenshot_path(folder) == folder / "screenshot-04.png");

  // An unusable destination leaves an existing screenshot intact.
  auto blocked = folder / "keep.png";
  assert(write_png(blocked, 1, 1, pixels));
  fs::create_directory(folder / "keep.png.tmp");
  assert(!write_png(blocked, 1, 1, pixels + 4));
  int kept_width = 0, kept_height = 0;
  const auto kept = decode_png_pixels(blocked, kept_width, kept_height);
  assert(kept_width == 1 && kept_height == 1 && kept[0] == 1 && kept[1] == 2 && kept[2] == 3);

  assert(!write_png(folder / "bad.png", 0, 1, pixels));
  assert(!write_png(folder / "bad.png", 1, 1, nullptr));
  assert(!write_png(folder / "bad.png", 20000, 20000, pixels));
  fs::remove_all(folder);
}

ObjScenePart triangle_part(const std::array<float, 3>& color) {
  ObjScenePart part;
  part.material = "sample";
  part.diffuse = color;
  part.vertices = {
      ModelVertex{{0.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, color},
      ModelVertex{{1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, color},
      ModelVertex{{0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, color},
  };
  return part;
}

void test_obj_scene() {
  const auto folder = temp_folder("hexhaven-obj-test");
  const auto path = folder / "mesh.obj";
  const std::array<float, 3> color{.25f, .5f, .75f};
  std::string error;
  assert(write_scene_obj(path, {triangle_part(color)}, error));
  assert(fs::exists(path) && fs::exists(folder / "mesh.mtl"));
  const auto data = bytes(path);
  const std::string content(data.begin(), data.end());
  assert(content.find("mtllib mesh.mtl") != std::string::npos);
  assert(content.find("usemtl sample") != std::string::npos);
  std::vector<ModelVertex> vertices;
  assert(read_scene_obj(path, vertices, error));
  assert(vertices.size() == 3);
  for (const auto& vertex : vertices) {
    assert(std::fabs(vertex.color[0] - color[0]) < 1e-5f);
    assert(std::fabs(vertex.color[1] - color[1]) < 1e-5f);
    assert(std::fabs(vertex.color[2] - color[2]) < 1e-5f);
  }
  // The face is flat-shaded from its winding.
  assert(std::fabs(vertices[0].normal[2] - 1.f) < 1e-5f);

  assert(!write_scene_obj(folder / "empty.obj", {}, error));
  auto degenerate = triangle_part(color);
  degenerate.vertices.pop_back();
  assert(!write_scene_obj(folder / "bad.obj", {degenerate}, error));
  auto nonfinite = triangle_part(color);
  nonfinite.vertices[0].position[0] = std::numeric_limits<float>::quiet_NaN();
  assert(!write_scene_obj(folder / "bad.obj", {nonfinite}, error));
  auto bad_color = triangle_part(color);
  bad_color.diffuse[0] = std::numeric_limits<float>::infinity();
  assert(!write_scene_obj(folder / "bad.obj", {bad_color}, error));
  assert(!write_scene_obj(folder / "scene.txt", {triangle_part(color)}, error));

  // Invalid dependencies and malformed faces are rejected by the reader.
  assert(!read_scene_obj(folder / "missing.obj", vertices, error) && !error.empty());
  std::ofstream(folder / "escape.obj")
      << "mtllib ../outside.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
  assert(!read_scene_obj(folder / "escape.obj", vertices, error));
  std::ofstream(folder / "unknown.obj")
      << "mtllib mesh.mtl\nusemtl unknown\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
  assert(!read_scene_obj(folder / "unknown.obj", vertices, error));
  std::ofstream(folder / "quad.obj")
      << "mtllib mesh.mtl\nusemtl sample\nv 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\nf 1 2 3 4\n";
  assert(!read_scene_obj(folder / "quad.obj", vertices, error));

  // Export covers the board, primitives and loaded decoration models.
  const auto export_path = folder / "scene-01.obj";
  assert(next_scene_obj_path(folder) == export_path);
  assert(write_scene_obj(folder / "scene-03.obj", {triangle_part(color)}, error));
  assert(next_scene_obj_path(folder) == folder / "scene-04.obj");
  Creative e;
  e.start({});
  assert(e.place());
  SceneObject primitive;
  primitive.id = 1;
  primitive.kind = ObjectKind::Primitive;
  primitive.primitive = PrimitiveKind::Sphere;
  primitive.resource = "primitive.sphere";
  e.objects.push_back(primitive);
  SceneObject model;
  model.id = 2;
  model.kind = ObjectKind::Model;
  model.resource = "tree.broadleaf";
  model.position = {.4f, .2f, -.2f};
  e.objects.push_back(model);
  std::map<std::string, std::vector<ModelVertex>> models;
  models["tree.broadleaf"] = make_primitive_mesh(PrimitiveKind::Cylinder);
  assert(export_creative_obj(export_path, e.board, e.objects, models, error));
  assert(fs::exists(folder / "scene-01.mtl"));
  std::vector<ModelVertex> exported;
  assert(read_scene_obj(export_path, exported, error));
  assert(exported.size() > 30 && exported.size() % 3 == 0);
  for (const auto& vertex : exported) {
    assert(std::isfinite(vertex.position[0]) && std::isfinite(vertex.position[1]) &&
           std::isfinite(vertex.position[2]));
  }

  // A model without loaded mesh data still exports its board and primitives.
  models.clear();
  const auto partial_path = folder / "partial.obj";
  assert(export_creative_obj(partial_path, e.board, e.objects, models, error));
  std::vector<ModelVertex> partial;
  assert(read_scene_obj(partial_path, partial, error) && partial.size() < exported.size());
  assert(!export_creative_obj(folder / "nothing.obj", {}, {}, models, error));

  std::error_code ec;
  fs::remove_all(folder, ec);
}
}

int main() {
  test_png_writer();
  test_obj_scene();
  return 0;
}
