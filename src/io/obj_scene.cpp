#include "obj_scene.hpp"
#include "scene/primitive.hpp"
#include "scene/terrain_mesh.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {
using Vec3 = std::array<float, 3>;

bool finite_vec(const Vec3& v) {
  return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

bool read_vec(std::istream& in, Vec3& out) {
  return static_cast<bool>(in >> out[0] >> out[1] >> out[2]) && finite_vec(out);
}

fs::path resolve_local(const fs::path& root, const fs::path& base,
                       const std::string& name, const char* extension) {
  std::error_code ec;
  const fs::path relative_path = fs::u8path(name);
  if (relative_path.is_absolute() || relative_path.extension() != extension)
    throw std::runtime_error("Invalid OBJ dependency path: " + name);
  const auto canonical_root = fs::weakly_canonical(root, ec);
  if (ec) throw std::runtime_error("Invalid OBJ directory");
  const auto resolved = fs::weakly_canonical(base / relative_path, ec);
  if (ec) throw std::runtime_error("Missing OBJ dependency: " + name);
  const auto relative = resolved.lexically_relative(canonical_root);
  if (relative.empty() || *relative.begin() == "..")
    throw std::runtime_error("OBJ dependency escapes directory: " + name);
  if (!fs::is_regular_file(resolved, ec) || ec)
    throw std::runtime_error("Missing OBJ dependency: " + name);
  return resolved;
}

std::map<std::string, Vec3> read_palette(const fs::path& path) {
  std::map<std::string, Vec3> colors;
  std::ifstream file(path);
  if (!file) throw std::runtime_error("Cannot read MTL");
  std::string name;
  for (std::string line; std::getline(file, line);) {
    std::istringstream input(line);
    std::string op;
    input >> op;
    if (op == "newmtl") {
      if (!(input >> name)) throw std::runtime_error("Invalid MTL material");
    } else if (op == "Kd") {
      Vec3 color{};
      if (name.empty() || !read_vec(input, color))
        throw std::runtime_error("Invalid MTL Kd");
      colors[name] = color;
    }
  }
  return colors;
}

int parse_index(const std::string& token) {
  const auto slash = token.find('/');
  const std::string number = slash == std::string::npos ? token : token.substr(0, slash);
  if (number.empty()) throw std::runtime_error("Invalid OBJ face index");
  std::size_t consumed = 0;
  const int value = std::stoi(number, &consumed);
  if (consumed != number.size()) throw std::runtime_error("Invalid OBJ face index");
  return value;
}

std::string material_name(const std::string& raw, std::size_t index) {
  return raw.empty() ? "material_" + std::to_string(index) : raw;
}

void transform_vertices(const std::vector<ModelVertex>& source, const SceneObject& object,
                        const std::vector<PlacedTile>& board, const Vec3& tint,
                        std::vector<ModelVertex>& out) {
  const auto world = object_transform(object, board);
  for (const auto& vertex : source) {
    const Vec3 local{vertex.position[0] * world.scale, vertex.position[1] * world.scale,
                     vertex.position[2] * world.scale};
    const auto position = rotate_ground(local[0], local[2], world.rotation);
    const auto normal = rotate_ground(vertex.normal[0], vertex.normal[2], world.rotation);
    ModelVertex transformed = vertex;
    transformed.position = {world.position[0] + position[0], world.position[1] + local[1],
                            world.position[2] + position[1]};
    const float length = std::sqrt(normal[0] * normal[0] + vertex.normal[1] * vertex.normal[1] +
                                   normal[1] * normal[1]);
    if (length > 1e-6f) {
      transformed.normal = {normal[0] / length, vertex.normal[1] / length, normal[1] / length};
    }
    transformed.color = {vertex.color[0] * tint[0], vertex.color[1] * tint[1],
                         vertex.color[2] * tint[2]};
    out.push_back(transformed);
  }
}

void add_part(std::map<std::string, ObjScenePart>& parts, const std::string& material,
              Vec3 diffuse, std::vector<ModelVertex> vertices) {
  if (vertices.empty()) return;
  auto& part = parts[material];
  if (part.material.empty()) {
    part.material = material;
    part.diffuse = diffuse;
  }
  part.vertices.insert(part.vertices.end(), vertices.begin(), vertices.end());
}

int numbered_suffix(const std::string& stem, const std::string& prefix,
                    const std::string& extension) {
  if (stem.size() <= prefix.size() + extension.size()) return 0;
  if (stem.compare(0, prefix.size(), prefix) != 0) return 0;
  if (stem.compare(stem.size() - extension.size(), extension.size(), extension) != 0) return 0;
  const auto digits = stem.substr(prefix.size(),
                                  stem.size() - prefix.size() - extension.size());
  if (digits.empty() || digits.size() > 6) return 0;
  for (char c : digits)
    if (c < '0' || c > '9') return 0;
  return std::stoi(digits);
}

bool write_file_atomic(const fs::path& path, const std::string& content) {
  std::error_code ec;
  if (!path.parent_path().empty()) fs::create_directories(path.parent_path(), ec);
  if (ec) return false;
  auto temp = path;
  temp += ".tmp";
  std::ofstream out(temp, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  out.close();
  if (!out) {
    std::error_code ignore;
    fs::remove(temp, ignore);
    return false;
  }
  fs::rename(temp, path, ec);
  if (ec) {
    std::error_code ignore;
    fs::remove(temp, ignore);
    return false;
  }
  return true;
}
}

fs::path next_scene_obj_path(const fs::path& folder) {
  int next = 1;
  std::error_code ec;
  if (fs::is_directory(folder, ec)) {
    for (const auto& entry : fs::directory_iterator(folder, ec)) {
      if (!entry.is_regular_file(ec)) continue;
      const int number = numbered_suffix(entry.path().filename().u8string(),
                                         "scene-", ".obj");
      if (number >= next) next = number + 1;
    }
  }
  std::ostringstream name;
  name << "scene-" << std::setw(2) << std::setfill('0') << next << ".obj";
  return folder / name.str();
}

bool write_scene_obj(const fs::path& path, const std::vector<ObjScenePart>& parts,
                     std::string& error) {
  if (path.empty() || path.extension() != ".obj" || parts.empty()) {
    error = "Empty OBJ scene";
    return false;
  }
  const auto mtl_path = path.parent_path() / (path.stem().u8string() + ".mtl");
  std::ostringstream obj, mtl;
  obj << std::setprecision(9);
  mtl << std::setprecision(9);
  obj << "# Hexhaven scene export\n";
  obj << "mtllib " << mtl_path.filename().u8string() << "\n";
  std::size_t vertex_base = 1;
  std::vector<std::string> materials;
  for (std::size_t part_index = 0; part_index < parts.size(); ++part_index) {
    const auto& part = parts[part_index];
    if (part.vertices.empty() || part.vertices.size() % 3 != 0) {
      error = "Invalid OBJ mesh part";
      return false;
    }
    if (!finite_vec(part.diffuse)) {
      error = "Invalid OBJ material color";
      return false;
    }
    for (std::size_t i = 0; i < part.vertices.size(); ++i) {
      const auto& vertex = part.vertices[i];
      if (!finite_vec(vertex.position) || !finite_vec(vertex.normal) ||
          !finite_vec(vertex.color)) {
        error = "Invalid OBJ vertex";
        return false;
      }
    }
    const std::string name = material_name(part.material, part_index);
    if (std::find(materials.begin(), materials.end(), name) == materials.end()) {
      materials.push_back(name);
      mtl << "newmtl " << name << "\n";
      mtl << "Kd " << part.diffuse[0] << ' ' << part.diffuse[1] << ' ' << part.diffuse[2] << "\n";
      mtl << "Ks 0.1 0.1 0.1\nNs 16\n";
    }
    obj << "usemtl " << name << "\n";
    for (const auto& vertex : part.vertices)
      obj << "v " << vertex.position[0] << ' ' << vertex.position[1] << ' '
          << vertex.position[2] << "\n";
    for (std::size_t i = 0; i < part.vertices.size(); i += 3)
      obj << "f " << vertex_base + i << ' ' << vertex_base + i + 1 << ' '
          << vertex_base + i + 2 << "\n";
    vertex_base += part.vertices.size();
  }
  if (!write_file_atomic(mtl_path, mtl.str()) ||
      !write_file_atomic(path, obj.str())) {
    error = "Cannot write OBJ/MTL";
    return false;
  }
  return true;
}

bool read_scene_obj(const fs::path& path, std::vector<ModelVertex>& vertices,
                    std::string& error) {
  vertices.clear();
  try {
    if (path.empty() || path.extension() != ".obj")
      throw std::runtime_error("Expected an OBJ file");
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open OBJ file");
    const fs::path root = path.parent_path();
    std::vector<Vec3> positions;
    std::map<std::string, Vec3> palette;
    Vec3 color{1.f, 1.f, 1.f};
    std::vector<ModelVertex> result;
    for (std::string line; std::getline(file, line);) {
      std::istringstream input(line);
      std::string op;
      input >> op;
      if (op == "mtllib") {
        std::string name;
        if (!(input >> name)) throw std::runtime_error("Missing MTL file name");
        palette = read_palette(resolve_local(root, root, name, ".mtl"));
      } else if (op == "usemtl") {
        std::string name;
        if (!(input >> name)) throw std::runtime_error("Missing material name");
        const auto found = palette.find(name);
        if (found == palette.end())
          throw std::runtime_error("Unknown OBJ material: " + name);
        color = found->second;
      } else if (op == "v") {
        Vec3 point{};
        if (!read_vec(input, point)) throw std::runtime_error("Invalid OBJ vertex");
        positions.push_back(point);
      } else if (op == "f") {
        std::array<std::string, 4> tokens;
        int count = 0;
        while (count < 4 && input >> tokens[count]) ++count;
        if (count != 3) throw std::runtime_error("Expected triangular OBJ face");
        std::array<int, 3> indices{};
        for (int i = 0; i < 3; ++i) {
          indices[i] = parse_index(tokens[i]);
          if (indices[i] < 1 || static_cast<std::size_t>(indices[i]) > positions.size())
            throw std::runtime_error("Invalid OBJ face index");
        }
        Vec3 p[3];
        for (int i = 0; i < 3; ++i) p[i] = positions[indices[i] - 1];
        Vec3 a{}, b{};
        for (int i = 0; i < 3; ++i) {
          a[i] = p[1][i] - p[0][i];
          b[i] = p[2][i] - p[0][i];
        }
        Vec3 n{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
               a[0] * b[1] - a[1] * b[0]};
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (length == 0) continue;
        for (auto& component : n) component /= length;
        for (const auto& point : p) result.push_back({point, n, color});
      }
    }
    if (result.empty()) throw std::runtime_error("Empty OBJ model");
    vertices = std::move(result);
    return true;
  } catch (const std::exception& err) {
    error = err.what();
    return false;
  }
}

bool export_creative_obj(const fs::path& path, const std::vector<PlacedTile>& board,
                         const std::vector<SceneObject>& objects,
                         const std::map<std::string, std::vector<ModelVertex>>& models,
                         std::string& error) {
  std::map<std::string, ObjScenePart> parts;
  const std::array<Vec3, terrain_groups> terrain_colors{{
      {{.56f, .72f, .36f}}, {{.25f, .48f, .30f}}, {{.25f, .50f, .74f}},
      {{.72f, .56f, .36f}}, {{.65f, .54f, .40f}}, {{.91f, .81f, .62f}}}};
  const char* terrain_names[terrain_groups] = {
      "terrain_G", "terrain_F", "terrain_W", "terrain_V",
      "terrain_plain", "terrain_bank"};
  for (const auto& placed : board) {
    const auto contacts = score_placement(board, placed.coord, placed.tile);
    const auto tile_mesh = make_textured_tile(placed.tile, 1.f, .28f, contacts);
    TerrainMesh world;
    append_world_tile(world, tile_mesh, placed.coord.q, placed.coord.r, 0);
    for (int group = 0; group < terrain_groups; ++group) {
      std::vector<ModelVertex> vertices;
      const auto& indices = world.indices[group];
      for (std::size_t i = 0; i + 2 < indices.size(); i += 3)
        for (int j = 0; j < 3; ++j) {
          const auto& source = world.vertices[indices[i + j]];
          ModelVertex vertex;
          vertex.position = {source.position[0], source.position[1], source.position[2]};
          vertex.normal = {source.normal[0], source.normal[1], source.normal[2]};
          vertex.color = terrain_colors[group];
          vertices.push_back(vertex);
        }
      add_part(parts, terrain_names[group], terrain_colors[group], std::move(vertices));
    }
  }
  for (const auto& object : objects) {
    std::vector<ModelVertex> mesh;
    if (object.kind == ObjectKind::Primitive) {
      mesh = make_primitive_mesh(object.primitive);
    } else {
      const auto found = models.find(object.resource);
      if (found == models.end()) continue;
      mesh = found->second;
    }
    std::vector<ModelVertex> transformed;
    transform_vertices(mesh, object, board, object.color, transformed);
    // Group triangles by their baked vertex color so MTL round-trips preserve them.
    std::map<std::array<int, 3>, std::vector<ModelVertex>> groups;
    for (std::size_t i = 0; i + 2 < transformed.size(); i += 3) {
      Vec3 color{};
      for (int j = 0; j < 3; ++j)
        for (int c = 0; c < 3; ++c) color[c] += transformed[i + j].color[c] / 3.f;
      const std::array<int, 3> key{
          static_cast<int>(std::lround(std::clamp(color[0], 0.f, 1.f) * 255.f)),
          static_cast<int>(std::lround(std::clamp(color[1], 0.f, 1.f) * 255.f)),
          static_cast<int>(std::lround(std::clamp(color[2], 0.f, 1.f) * 255.f))};
      auto& group = groups[key];
      for (int j = 0; j < 3; ++j) group.push_back(transformed[i + j]);
    }
    int group_index = 0;
    for (auto& group : groups) {
      Vec3 diffuse{};
      for (int c = 0; c < 3; ++c) diffuse[c] = group.second.front().color[c];
      add_part(parts, "object_" + std::to_string(object.id) + "_" +
                          std::to_string(group_index++),
               diffuse, std::move(group.second));
    }
  }
  std::vector<ObjScenePart> list;
  for (auto& entry : parts) list.push_back(std::move(entry.second));
  if (list.empty()) {
    error = "Empty OBJ scene";
    return false;
  }
  return write_scene_obj(path, list, error);
}
