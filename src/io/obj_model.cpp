#include "obj_model.hpp"
#include "assets/art_pack.hpp"
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>

namespace {
using Vec3 = std::array<float,3>;
Vec3 triple(std::istream& input) {
  Vec3 v;
  if (!(input >> v[0] >> v[1] >> v[2])) throw std::runtime_error("Invalid OBJ/MTL vector");
  return v;
}

std::map<std::string,Vec3> read_palette(const std::filesystem::path& path) {
  std::map<std::string,Vec3> colors;
  std::ifstream file(path);
  std::string name;
  for (std::string line; std::getline(file,line);) {
    std::istringstream input(line);
    std::string op;
    input >> op;
    if (op=="newmtl") input >> name;
    else if (op=="Kd") colors[name] = triple(input);
  }
  return colors;
}
}

std::vector<ModelVertex> read_obj_model(const std::filesystem::path& path,
                                        const std::filesystem::path& pack_root) {
  std::ifstream file(path);
  std::vector<Vec3> positions;
  std::vector<ModelVertex> vertices;
  std::map<std::string,Vec3> palette;
  Vec3 color{1,1,1};
  for (std::string line; std::getline(file,line);) {
    std::istringstream input(line);
    std::string op, name;
    input >> op;
    if (op=="mtllib") {
      input >> name;
      palette = read_palette(pack_file(pack_root,path.parent_path(),name,".mtl"));
    } else if (op=="usemtl") {
      input >> name;
      const auto it = palette.find(name);
      if (it==palette.end()) throw std::runtime_error("Missing OBJ material: " + name);
      color = it->second;
    } else if (op=="v") {
      positions.push_back(triple(input));
    } else if (op=="f") {
      std::array<int,3> indices{};
      if (!(input >> indices[0] >> indices[1] >> indices[2]) || input >> name)
        throw std::runtime_error("Expected triangular OBJ face");
      Vec3 p[3];
      for (int i=0; i<3; ++i) {
        if (indices[i]<1 || static_cast<size_t>(indices[i])>positions.size())
          throw std::runtime_error("Invalid OBJ vertex index");
        p[i] = positions[indices[i]-1];
      }
      Vec3 a{}, b{};
      for (int i=0; i<3; ++i) { a[i]=p[1][i]-p[0][i]; b[i]=p[2][i]-p[0][i]; }
      Vec3 n{a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
      const float length=std::sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
      if (length==0) continue;
      for (auto& component : n) component /= length;
      for (const auto& point : p) vertices.push_back({point,n,color});
    }
  }
  if (vertices.empty()) throw std::runtime_error("Empty OBJ: " + path.filename().string());
  return vertices;
}
