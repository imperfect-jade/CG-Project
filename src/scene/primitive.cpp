#include "scene/primitive.hpp"

#include <cmath>
#include <stdexcept>

namespace {
using Vec3 = std::array<float, 3>;

Vec3 sub(Vec3 a, Vec3 b) { return {a[0]-b[0], a[1]-b[1], a[2]-b[2]}; }
Vec3 add(Vec3 a, Vec3 b) { return {a[0]+b[0], a[1]+b[1], a[2]+b[2]}; }
Vec3 scale(Vec3 a, float s) { return {a[0]*s, a[1]*s, a[2]*s}; }
float dot(Vec3 a, Vec3 b) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
Vec3 cross(Vec3 a, Vec3 b) {
  return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}

void triangle(std::vector<ModelVertex>& out, Vec3 a, Vec3 b, Vec3 c,
              Vec3 outward, Vec3 color) {
  Vec3 normal = cross(sub(b, a), sub(c, a));
  if (dot(normal, outward) < 0) {
    std::swap(b, c);
    normal = scale(normal, -1.f);
  }
  const float length = std::sqrt(dot(normal, normal));
  if (length == 0) return;
  normal = scale(normal, 1.f / length);
  for (Vec3 point : {a, b, c})
    out.push_back({point, normal, color});
}

void quad(std::vector<ModelVertex>& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d,
          Vec3 outward, Vec3 color) {
  triangle(out, a, b, c, outward, color);
  triangle(out, a, c, d, outward, color);
}

std::array<float, 2> ring_point(int index, int segments, float radius) {
  const float angle = 6.28318530718f * static_cast<float>(index) / segments;
  return {radius * std::cos(angle), radius * std::sin(angle)};
}

void add_cube(std::vector<ModelVertex>& out, Vec3 color) {
  const float h = .5f, r = .25f;
  const Vec3 p000{-r, 0, -r}, p001{-r, 0, r}, p010{-r, h, -r}, p011{-r, h, r};
  const Vec3 p100{r, 0, -r}, p101{r, 0, r}, p110{r, h, -r}, p111{r, h, r};
  quad(out, p001, p101, p111, p011, {0, 0, 1}, color);
  quad(out, p100, p000, p010, p110, {0, 0, -1}, color);
  quad(out, p101, p100, p110, p111, {1, 0, 0}, color);
  quad(out, p000, p001, p011, p010, {-1, 0, 0}, color);
  quad(out, p011, p111, p110, p010, {0, 1, 0}, color);
  quad(out, p000, p100, p101, p001, {0, -1, 0}, color);
}

void add_sphere(std::vector<ModelVertex>& out, Vec3 color) {
  const float radius = .3f;
  const int slices = 10, stacks = 6;
  auto point = [&](int stack, int slice) {
    const float phi = 3.14159265359f * stack / stacks;
    const float theta = 6.28318530718f * slice / slices;
    return Vec3{radius * std::sin(phi) * std::cos(theta),
                radius + radius * std::cos(phi),
                radius * std::sin(phi) * std::sin(theta)};
  };
  for (int stack = 0; stack < stacks; ++stack) {
    for (int slice = 0; slice < slices; ++slice) {
      const Vec3 a = point(stack, slice), b = point(stack + 1, slice);
      const Vec3 c = point(stack + 1, slice + 1), d = point(stack, slice + 1);
      const Vec3 center = scale(add(add(a, b), add(c, d)), .25f);
      const Vec3 outward = sub(center, {0, radius, 0});
      if (stack != 0) triangle(out, a, b, c, outward, color);
      if (stack + 1 != stacks) triangle(out, a, c, d, outward, color);
    }
  }
}

void add_cylinder(std::vector<ModelVertex>& out, Vec3 color, int segments,
                  float bottom_radius, float top_radius, float height) {
  for (int i = 0; i < segments; ++i) {
    const auto a = ring_point(i, segments, bottom_radius);
    const auto b = ring_point(i + 1, segments, bottom_radius);
    const auto c = ring_point(i + 1, segments, top_radius);
    const auto d = ring_point(i, segments, top_radius);
    const Vec3 p0{a[0], 0, a[1]}, p1{b[0], 0, b[1]};
    const Vec3 p2{c[0], height, c[1]}, p3{d[0], height, d[1]};
    const float mid_angle = 6.28318530718f * (i + .5f) / segments;
    const Vec3 outward{std::cos(mid_angle), 0, std::sin(mid_angle)};
    if (bottom_radius > 0) quad(out, p0, p1, p2, p3, outward, color);
    else triangle(out, p0, p1, p2, outward, color);
    if (top_radius > 0) {
      triangle(out, {0, height, 0}, p3, p2, {0, 1, 0}, color);
      triangle(out, {0, 0, 0}, p1, p0, {0, -1, 0}, color);
    } else {
      triangle(out, {0, 0, 0}, p1, p0, {0, -1, 0}, color);
    }
  }
}

void add_hex_prism(std::vector<ModelVertex>& out, Vec3 color) {
  add_cylinder(out, color, 6, .35f, .35f, .4f);
}

void add_cone(std::vector<ModelVertex>& out, Vec3 color) {
  add_cylinder(out, color, 12, .35f, 0.f, .6f);
}

void add_frustum(std::vector<ModelVertex>& out, Vec3 color) {
  add_cylinder(out, color, 12, .40f, .20f, .50f);
}
}

const char* primitive_resource(PrimitiveKind kind) {
  switch (kind) {
    case PrimitiveKind::Cube: return "primitive.cube";
    case PrimitiveKind::Sphere: return "primitive.sphere";
    case PrimitiveKind::Cylinder: return "primitive.cylinder";
    case PrimitiveKind::Cone: return "primitive.cone";
    case PrimitiveKind::HexPrism: return "primitive.hex_prism";
    case PrimitiveKind::Frustum: return "primitive.frustum";
  }
  return "primitive.cube";
}

bool primitive_from_resource(std::string_view resource, PrimitiveKind& kind) {
  for (int i = 0; i < primitive_count; ++i) {
    const auto candidate = static_cast<PrimitiveKind>(i);
    if (resource == primitive_resource(candidate)) {
      kind = candidate;
      return true;
    }
  }
  return false;
}

std::vector<ModelVertex> make_primitive_mesh(PrimitiveKind kind, std::array<float, 3> color) {
  std::vector<ModelVertex> out;
  switch (kind) {
    case PrimitiveKind::Cube: add_cube(out, color); break;
    case PrimitiveKind::Sphere: add_sphere(out, color); break;
    case PrimitiveKind::Cylinder: add_cylinder(out, color, 12, .30f, .30f, .50f); break;
    case PrimitiveKind::Cone: add_cone(out, color); break;
    case PrimitiveKind::HexPrism: add_hex_prism(out, color); break;
    case PrimitiveKind::Frustum: add_frustum(out, color); break;
  }
  return out;
}
