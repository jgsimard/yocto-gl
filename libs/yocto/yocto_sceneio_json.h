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

#pragma once

#include <yyjson.h>

#include "yocto_sceneio_internal.h"

namespace yocto::sceneio_detail {

using json_value    = yyjson_val*;
using json_document = std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)>;
using json_write_document =
    std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)>;

inline std::string_view json_string_view(json_value json) {
  if (!yyjson_is_str(json)) throw io_error("expected a JSON string");
  return {yyjson_get_str(json), yyjson_get_len(json)};
}

inline string json_string(json_value json) {
  return string{json_string_view(json)};
}

// Match the existing scene reader's last-value-wins handling of duplicate keys.
inline json_value json_find(json_value json, std::string_view name) {
  if (!yyjson_is_obj(json)) return nullptr;
  auto result = json_value{};
  auto iter   = yyjson_obj_iter_with(json);
  while (auto key = yyjson_obj_iter_next(&iter)) {
    if (json_string_view(key) == name) result = yyjson_obj_iter_get_val(key);
  }
  return result;
}

inline size_t json_size(json_value json) {
  if (yyjson_is_arr(json) || yyjson_is_obj(json)) return yyjson_get_len(json);
  return !yyjson_is_null(json) && json ? 1 : 0;
}

inline vector<json_value> json_values(json_value json) {
  if (!yyjson_is_arr(json)) throw io_error("expected a JSON array");
  auto values = vector<json_value>{};
  values.reserve(yyjson_arr_size(json));
  auto iter = yyjson_arr_iter_with(json);
  while (auto value = yyjson_arr_iter_next(&iter)) values.push_back(value);
  return values;
}

inline void read_json_value(json_value json, string& value) {
  value = json_string(json);
}
inline void read_json_value(json_value json, bool& value) {
  if (!yyjson_is_bool(json)) throw io_error("expected a JSON boolean");
  value = yyjson_get_bool(json);
}
inline void read_json_value(json_value json, int& value) {
  if (yyjson_is_uint(json))
    value = (int)yyjson_get_uint(json);
  else if (yyjson_is_sint(json))
    value = (int)yyjson_get_sint(json);
  else if (yyjson_is_real(json))
    value = (int)yyjson_get_real(json);
  else
    throw io_error("expected a JSON number");
}
inline void read_json_value(json_value json, float& value) {
  if (yyjson_is_uint(json))
    value = (float)yyjson_get_uint(json);
  else if (yyjson_is_sint(json))
    value = (float)yyjson_get_sint(json);
  else if (yyjson_is_real(json))
    value = (float)yyjson_get_real(json);
  else
    throw io_error("expected a JSON number");
}

template <typename T, size_t N>
inline void read_json_value(json_value json, array<T, N>& value) {
  if (!yyjson_is_arr(json) || yyjson_arr_size(json) < N)
    throw io_error("invalid JSON array");
  auto iter = yyjson_arr_iter_with(json);
  for (auto& item : value) read_json_value(yyjson_arr_iter_next(&iter), item);
}
inline void read_json_value(json_value json, vec2f& value) {
  auto values = array<float, 2>{};
  read_json_value(json, values);
  value = {values[0], values[1]};
}
inline void read_json_value(json_value json, vec3f& value) {
  auto values = array<float, 3>{};
  read_json_value(json, values);
  value = {values[0], values[1], values[2]};
}
inline void read_json_value(json_value json, vec4f& value) {
  auto values = array<float, 4>{};
  read_json_value(json, values);
  value = {values[0], values[1], values[2], values[3]};
}
inline void read_json_value(json_value json, mat2f& value) {
  auto values = array<float, 4>{};
  read_json_value(json, values);
  value = {{values[0], values[1]}, {values[2], values[3]}};
}
inline void read_json_value(json_value json, mat3f& value) {
  auto values = array<float, 9>{};
  read_json_value(json, values);
  value = {{values[0], values[1], values[2]}, {values[3], values[4], values[5]},
      {values[6], values[7], values[8]}};
}
inline void read_json_value(json_value json, mat4f& value) {
  auto values = array<float, 16>{};
  read_json_value(json, values);
  value = {{values[0], values[1], values[2], values[3]},
      {values[4], values[5], values[6], values[7]},
      {values[8], values[9], values[10], values[11]},
      {values[12], values[13], values[14], values[15]}};
}
inline void read_json_value(json_value json, frame2f& value) {
  auto values = array<float, 6>{};
  read_json_value(json, values);
  value = {
      {values[0], values[1]}, {values[2], values[3]}, {values[4], values[5]}};
}
inline void read_json_value(json_value json, frame3f& value) {
  auto values = array<float, 12>{};
  read_json_value(json, values);
  value = {{values[0], values[1], values[2]}, {values[3], values[4], values[5]},
      {values[6], values[7], values[8]}, {values[9], values[10], values[11]}};
}

template <typename T>
  requires std::is_enum_v<T>
inline void read_json_enum(
    json_value json, T& value, const vector<string>& names) {
  value = T{};
  if (!yyjson_is_str(json)) return;
  auto name = json_string_view(json);
  for (auto index = size_t{0}; index < names.size(); index++) {
    if (name == names[index]) {
      value = (T)index;
      return;
    }
  }
}
inline void read_json_value(json_value json, material_type& value) {
  read_json_enum(json, value, material_type_names);
}

template <typename T>
inline void read_json_opt(json_value json, const string& name, T& value) {
  if (!yyjson_is_obj(json)) throw io_error("expected a JSON object");
  if (auto field = json_find(json, name)) read_json_value(field, value);
}

inline yyjson_mut_val* write_json_value(yyjson_mut_doc* doc, bool value) {
  return yyjson_mut_bool(doc, value);
}
inline yyjson_mut_val* write_json_value(yyjson_mut_doc* doc, int value) {
  return yyjson_mut_sint(doc, value);
}
inline yyjson_mut_val* write_json_value(yyjson_mut_doc* doc, float value) {
  return yyjson_mut_real(doc, (double)value);
}
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, const string& value) {
  return yyjson_mut_strncpy(doc, value.data(), value.size());
}
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, const char* value) {
  return yyjson_mut_strcpy(doc, value);
}
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, material_type value) {
  auto index = (size_t)value;
  return write_json_value(
      doc, material_type_names[index < material_type_names.size() ? index : 0]);
}

template <typename T, size_t N>
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, const array<T, N>& value) {
  auto json = yyjson_mut_arr(doc);
  if (!json) throw std::bad_alloc{};
  for (auto& item : value) {
    auto element = write_json_value(doc, item);
    if (!element || !yyjson_mut_arr_append(json, element))
      throw std::bad_alloc{};
  }
  return json;
}
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, const vec2f& value) {
  return write_json_value(doc, array<float, 2>{value.x, value.y});
}
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, const vec3f& value) {
  return write_json_value(doc, array<float, 3>{value.x, value.y, value.z});
}
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, const vec4f& value) {
  return write_json_value(
      doc, array<float, 4>{value.x, value.y, value.z, value.w});
}
inline yyjson_mut_val* write_json_value(
    yyjson_mut_doc* doc, const frame3f& value) {
  return write_json_value(
      doc, array<float, 12>{value.x.x, value.x.y, value.x.z, value.y.x,
               value.y.y, value.y.z, value.z.x, value.z.y, value.z.z, value.o.x,
               value.o.y, value.o.z});
}
inline void json_add(yyjson_mut_doc* doc, yyjson_mut_val* object,
    const string& name, yyjson_mut_val* value) {
  auto key = yyjson_mut_strncpy(doc, name.data(), name.size());
  if (!key || !value || !yyjson_mut_obj_add(object, key, value))
    throw std::bad_alloc{};
}

}  // namespace yocto::sceneio_detail
