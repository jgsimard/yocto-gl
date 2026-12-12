//
// Implementation for Yocto/Scene Input and Output functions.
//

//
// LICENSE:
//
// Copyright (c) 2016 -- 2022 Fabio Pellacini
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#ifndef YOCTO_SCENEIO_JSON_H
#define YOCTO_SCENEIO_JSON_H

#include <nlohmann/json.hpp>

#include "yocto_sceneio_internal.h"

namespace yocto {

// Json values
using json_value = nlohmann::ordered_json;

// Json conversions
inline void to_json(json_value& json, vec2f value) {
  nlohmann::to_json(json, (const array<float, 2>&)value);
}
inline void to_json(json_value& json, vec3f value) {
  nlohmann::to_json(json, (const array<float, 3>&)value);
}
inline void to_json(json_value& json, vec4f value) {
  nlohmann::to_json(json, (const array<float, 4>&)value);
}
inline void to_json(json_value& json, const frame2f& value) {
  nlohmann::to_json(json, (const array<float, 6>&)value);
}
inline void to_json(json_value& json, const frame3f& value) {
  nlohmann::to_json(json, (const array<float, 12>&)value);
}
inline void to_json(json_value& json, const mat2f& value) {
  nlohmann::to_json(json, (const array<float, 4>&)value);
}
inline void to_json(json_value& json, const mat3f& value) {
  nlohmann::to_json(json, (const array<float, 9>&)value);
}
inline void to_json(json_value& json, const mat4f& value) {
  nlohmann::to_json(json, (const array<float, 16>&)value);
}
inline void from_json(const json_value& json, vec2f& value) {
  nlohmann::from_json(json, (array<float, 2>&)value);
}
inline void from_json(const json_value& json, vec3f& value) {
  nlohmann::from_json(json, (array<float, 3>&)value);
}
inline void from_json(const json_value& json, vec4f& value) {
  nlohmann::from_json(json, (array<float, 4>&)value);
}
inline void from_json(const json_value& json, frame2f& value) {
  nlohmann::from_json(json, (array<float, 6>&)value);
}
inline void from_json(const json_value& json, frame3f& value) {
  nlohmann::from_json(json, (array<float, 12>&)value);
}
inline void from_json(const json_value& json, mat2f& value) {
  nlohmann::from_json(json, (array<float, 4>&)value);
}
inline void from_json(const json_value& json, mat3f& value) {
  nlohmann::from_json(json, (array<float, 9>&)value);
}
inline void from_json(const json_value& json, mat4f& value) {
  nlohmann::from_json(json, (array<float, 16>&)value);
}

NLOHMANN_JSON_SERIALIZE_ENUM(
    material_type, {
                       {material_type::matte, "matte"},
                       {material_type::glossy, "glossy"},
                       {material_type::reflective, "reflective"},
                       {material_type::transparent, "transparent"},
                       {material_type::refractive, "refractive"},
                       {material_type::subsurface, "subsurface"},
                       {material_type::volumetric, "volumetric"},
                       {material_type::gltfpbr, "gltfpbr"},
                   })

}  // namespace yocto

namespace yocto::sceneio_detail {
scene_data load_json_scene_version40(
    const string& filename, const json_value& json, bool noparallel);
scene_data load_json_scene_version41(
    const string& filename, json_value& json, bool noparallel);
}  // namespace yocto::sceneio_detail

#endif
