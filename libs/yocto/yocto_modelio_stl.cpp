// Model I/O: STL loading and saving.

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

import std.compat;
import yocto.modelio;
import yocto.modelio_detail;

namespace yocto {
using namespace std::string_literals;
using namespace std::string_view_literals;
using namespace modelio_detail;
using modelio_detail::format_value;
using modelio_detail::parse_value;
}  // namespace yocto

// -----------------------------------------------------------------------------
// HELPER FOR STL
// -----------------------------------------------------------------------------
namespace {

// Hash vertices without adding a specialization for a standard library type.
struct stl_vertex_hash {
  size_t operator()(const std::array<float, 3>& value) const {
    const auto hasher = std::hash<float>{};
    auto       h      = (size_t)0;
    for (auto item : value) {
      h ^= hasher(item) + 0x9e3779b9 + (h << 6) + (h >> 2);
    }
    return h;
  }
};

}  // namespace

// -----------------------------------------------------------------------------
// STL PARSING
// -----------------------------------------------------------------------------
namespace yocto {

static void make_unique_vertices(stl_shape& shape) {
  auto vertex_map = unordered_map<array<float, 3>, int, stl_vertex_hash>{};
  auto unique_positions = vector<array<float, 3>>{};
  for (auto& triangle : shape.triangles) {
    for (auto& vertex_id : triangle) {
      auto [vertex_it, inserted] = vertex_map.try_emplace(
          shape.positions[(std::size_t)vertex_id],
          (int)unique_positions.size());
      if (inserted) {
        unique_positions.push_back(shape.positions[(std::size_t)vertex_id]);
      }
      vertex_id = vertex_it->second;
    }
  }
  std::swap(unique_positions, shape.positions);
}

// Load/save stl
bool load_stl(const string& filename, stl_model& stl, string& error,
    bool unique_vertices) {
  stl.shapes.clear();

  // load data
  auto data = vector<byte>{};
  if (!load_binary(filename, data, error)) return false;

  // parse
  auto data_view  = string_view{(const char*)data.data(), data.size()};
  auto read_error = [&filename, &error]() {
    error = "cannot read " + filename;
    return false;
  };

  // assume it is binary and read hader
  auto header = array<char, 80>{};
  if (!read_value(data_view, header)) return read_error();

  // check if binary
  auto binary = header[0] != 's' || header[1] != 'o' || header[2] != 'l' ||
                header[3] != 'i' || header[4] != 'd';

  // check size in case the binary had a bad header
  if (!binary) {
    auto ntriangles = (uint32_t)0;
    if (!read_value(data_view, ntriangles)) return read_error();
    auto length = data.size();
    auto size   = 80 + 4 + (4 * 12 + 2) * (size_t)ntriangles;
    binary      = length == size;
  }

  // switch on type
  if (binary) {
    // Parse the buffer already read for format detection.
    data_view = string_view{(const char*)data.data(), data.size()};

    // skip header
    header = {};
    if (!read_value(data_view, header)) return read_error();

    // read shapes until the end
    auto ntriangles = (uint32_t)0;
    while (!data_view.empty()) {
      // append shape
      auto& shape = stl.shapes.emplace_back();

      // read num triangles
      if (!read_value(data_view, ntriangles)) return read_error();

      // resize buffers
      shape.fnormals  = vector<array<float, 3>>(ntriangles);
      shape.triangles = vector<array<int, 3>>(ntriangles);
      shape.positions = vector<array<float, 3>>(ntriangles * 3);

      // read all data
      for (auto triangle_id = 0; triangle_id < (int)ntriangles; triangle_id++) {
        // read triangle data
        if (!read_value(data_view, shape.fnormals[(std::size_t)triangle_id]))
          return read_error();
        if (!read_value(
                data_view, shape.positions[(std::size_t)(triangle_id * 3 + 0)]))
          return read_error();
        if (!read_value(
                data_view, shape.positions[(std::size_t)(triangle_id * 3 + 1)]))
          return read_error();
        if (!read_value(
                data_view, shape.positions[(std::size_t)(triangle_id * 3 + 2)]))
          return read_error();
        shape.triangles[(std::size_t)triangle_id] = {
            triangle_id * 3 + 0, triangle_id * 3 + 1, triangle_id * 3 + 2};
        // read unused attrobute count
        auto attribute_count = (uint16_t)0;
        if (!read_value(data_view, attribute_count)) return read_error();
      }
    }

    // check if read at least one
    if (stl.shapes.empty()) return read_error();
  } else {
    // parse state
    auto in_solid = false, in_facet = false, in_loop = false;

    // read all lines
    data_view        = string_view{(const char*)data.data(), data.size()};
    auto str         = string_view{};
    auto parse_error = [&filename, &error]() {
      error = "cannot parse " + filename;
      return false;
    };
    while (read_line(data_view, str)) {
      // str
      remove_comment(str);
      skip_whitespace(str);
      if (str.empty()) continue;

      // get command
      auto cmd = ""s;
      if (!parse_value(str, cmd)) return parse_error();
      if (cmd.empty()) continue;

      // switch over command
      if (cmd == "solid") {
        if (in_solid) return parse_error();
        in_solid = true;
        stl.shapes.emplace_back();
      } else if (cmd == "endsolid") {
        if (!in_solid) return parse_error();
        in_solid = false;
      } else if (cmd == "facet") {
        if (!in_solid || in_facet) return parse_error();
        in_facet = true;
        // next command
        if (!parse_value(str, cmd)) return parse_error();
        if (cmd != "normal") return parse_error();
        // vertex normal
        if (!parse_value(str, stl.shapes.back().fnormals.emplace_back()))
          return parse_error();
      } else if (cmd == "endfacet") {
        if (!in_solid || !in_facet || in_loop) return parse_error();
        in_facet = false;
        // check that it was a triangle
        auto last_pos = (int)stl.shapes.back().positions.size() - 3;
        if (stl.shapes.back().triangles.empty() && last_pos != 0)
          return parse_error();
        if (!stl.shapes.back().triangles.empty() &&
            last_pos != stl.shapes.back().triangles.back()[2] + 1)
          return parse_error();
        // add triangle
        stl.shapes.back().triangles.push_back(
            {last_pos + 0, last_pos + 1, last_pos + 2});
      } else if (cmd == "outer") {
        if (!in_solid || !in_facet || in_loop) return parse_error();
        in_loop = true;
        // next command
        if (!parse_value(str, cmd)) return parse_error();
        if (cmd != "loop") return parse_error();
      } else if (cmd == "endloop") {
        if (!in_solid || !in_facet || !in_loop) return parse_error();
        in_loop = false;
      } else if (cmd == "vertex") {
        // vertex position
        if (!parse_value(str, stl.shapes.back().positions.emplace_back()))
          return parse_error();
      } else {
        return parse_error();
      }
    }
  }

  // make unique vertices
  if (unique_vertices) {
    for (auto& shape : stl.shapes) make_unique_vertices(shape);
  }

  // done
  return true;
}

bool save_stl(
    const string& filename, const stl_model& stl, string& error, bool ascii) {
  // switch on format
  if (!ascii) {
    // buffer
    auto buffer = vector<byte>{};

    // header
    auto header = array<char, 80>{0};
    snprintf(header.data(), header.size(), "Binary STL - Written by Yocto/GL");
    write_value(buffer, header);

    // write shapes
    for (auto& shape : stl.shapes) {
      auto ntriangles = (uint32_t)shape.triangles.size();
      write_value(buffer, ntriangles);
      for (auto triangle_idx = 0; triangle_idx < (int)shape.triangles.size();
          triangle_idx++) {
        auto& triangle = shape.triangles[(std::size_t)triangle_idx];
        auto  fnormal  = !shape.fnormals.empty()
                             ? shape.fnormals[(std::size_t)triangle_idx]
                             : triangle_normal(
                                 shape.positions[(std::size_t)triangle[0]],
                                 shape.positions[(std::size_t)triangle[1]],
                                 shape.positions[(std::size_t)triangle[2]]);
        write_value(buffer, fnormal);
        write_value(buffer, shape.positions[(std::size_t)triangle[0]]);
        write_value(buffer, shape.positions[(std::size_t)triangle[1]]);
        write_value(buffer, shape.positions[(std::size_t)triangle[2]]);
        auto attribute_count = (uint16_t)0;
        write_value(buffer, attribute_count);
      }
    }

    // save file
    if (!save_binary(filename, buffer, error)) return false;
  } else {
    // buffer
    auto buffer = string{};

    for (auto& shape : stl.shapes) {
      format_values(buffer, "solid \n");
      for (auto triangle_idx = 0; triangle_idx < (int)shape.triangles.size();
          triangle_idx++) {
        auto& triangle = shape.triangles[(std::size_t)triangle_idx];
        auto  fnormal  = !shape.fnormals.empty()
                             ? shape.fnormals[(std::size_t)triangle_idx]
                             : triangle_normal(
                                 shape.positions[(std::size_t)triangle[0]],
                                 shape.positions[(std::size_t)triangle[1]],
                                 shape.positions[(std::size_t)triangle[2]]);
        format_values(buffer, "facet normal {}\n", fnormal);
        format_values(buffer, "outer loop\n");
        format_values(
            buffer, "vertex {}\n", shape.positions[(std::size_t)triangle[0]]);
        format_values(
            buffer, "vertex {}\n", shape.positions[(std::size_t)triangle[1]]);
        format_values(
            buffer, "vertex {}\n", shape.positions[(std::size_t)triangle[2]]);
        format_values(buffer, "endloop\n");
        format_values(buffer, "endfacet\n");
      }
      format_values(buffer, "endsolid \n");
    }

    // save file
    if (!save_text(filename, buffer, error)) return false;
  }

  // done
  return true;
}

// Get/set data
bool get_triangles(const stl_model& stl, int shape_id,
    vector<array<int, 3>>& triangles, vector<array<float, 3>>& positions,
    vector<array<float, 3>>& fnormals) {
  if (shape_id < 0 || shape_id >= (int)stl.shapes.size()) return false;
  auto& shape = stl.shapes.at((std::size_t)shape_id);
  triangles   = shape.triangles;
  positions   = shape.positions;
  fnormals    = shape.fnormals;
  return true;
}
void add_triangles(stl_model& stl, const vector<array<int, 3>>& triangles,
    const vector<array<float, 3>>& positions,
    const vector<array<float, 3>>& fnormals) {
  auto& shape     = stl.shapes.emplace_back();
  shape.triangles = triangles;
  shape.positions = positions;
  shape.fnormals  = fnormals;
}

}  // namespace yocto
