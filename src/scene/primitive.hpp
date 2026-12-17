#pragma once
#include "io/obj_model.hpp"
#include "scene/scene_object.hpp"

#include <array>
#include <string_view>
#include <vector>

constexpr int primitive_count = 6;
const char* primitive_resource(PrimitiveKind kind);
bool primitive_from_resource(std::string_view resource, PrimitiveKind& kind);
std::vector<ModelVertex> make_primitive_mesh(PrimitiveKind kind,
                                             std::array<float, 3> color = {1.f, 1.f, 1.f});
