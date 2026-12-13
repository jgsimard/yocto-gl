// Model I/O: OBJ loading and saving.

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
// IMPLEMENTATION FOR OBJ LOADER AND WRITER
// -----------------------------------------------------------------------------
namespace yocto {

[[nodiscard]] static bool parse_value(string_view& str, obj_vertex& value) {
  value = obj_vertex{0, 0, 0};
  if (!parse_value(str, value.position)) return false;
  if (!str.empty() && str.front() == '/') {
    str.remove_prefix(1);
    if (!str.empty() && str.front() == '/') {
      str.remove_prefix(1);
      if (!parse_value(str, value.normal)) return false;
    } else {
      if (!parse_value(str, value.texcoord)) return false;
      if (!str.empty() && str.front() == '/') {
        str.remove_prefix(1);
        if (!parse_value(str, value.normal)) return false;
      }
    }
  }
  return true;
}

// Input for OBJ textures
[[nodiscard]] static bool parse_value(string_view& str, obj_texture& info) {
  // initialize
  info = obj_texture();

  // get tokens
  auto tokens = vector<string>();
  skip_whitespace(str);
  while (!str.empty()) {
    auto token = ""s;
    if (!parse_value(str, token)) return false;
    tokens.push_back(token);
    skip_whitespace(str);
  }
  if (tokens.empty()) return false;

  // texture name
  info.path = tokens.back();
  for (auto& c : info.path)
    if (c == '\\') c = '/';

  // texture params
  auto last = string();
  for (auto i = 0; i < (int)tokens.size() - 1; i++) {
    if (tokens[(std::size_t)i] == "-bm")
      info.scale = (float)atof(tokens[(std::size_t)(i + 1)].c_str());
    if (tokens[(std::size_t)i] == "-clamp") info.clamp = true;
  }

  return true;
}

// Read obj
static bool load_mtl(const string& filename, obj_model& obj, string& error) {
  // texture map
  auto texture_map = unordered_map<string, int>{};
  auto texture_id  = 0;
  for (auto& texture : obj.textures) texture_map[texture.path] = texture_id++;
  auto parse_texture = [&texture_map, &obj](string_view& str, int& texture_id) {
    auto texture_path = obj_texture{};
    if (!parse_value(str, texture_path)) return false;
    auto texture_it = texture_map.find(texture_path.path);
    if (texture_it == texture_map.end()) {
      auto& texture             = obj.textures.emplace_back();
      texture.path              = texture_path.path;
      texture_id                = (int)obj.textures.size() - 1;
      texture_map[texture.path] = texture_id;
    } else {
      texture_id = texture_it->second;
    }
    return true;
  };

  // load data
  auto data = string{};
  if (!load_text(filename, data, error)) return false;

  // init parsing
  obj.materials.emplace_back();

  // read the file str by str
  auto data_view   = string_view{data.data(), data.size()};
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

    // grab material
    auto& material = obj.materials.back();

    // possible token values
    if (cmd == "newmtl") {
      auto& added_material = obj.materials.emplace_back();
      if (!parse_value(str, added_material.name)) return parse_error();
    } else if (cmd == "illum") {
      if (!parse_value(str, material.illum)) return parse_error();
    } else if (cmd == "Ke") {
      if (!parse_value(str, material.emission)) return parse_error();
    } else if (cmd == "Ka") {
      if (!parse_value(str, material.ambient)) return parse_error();
    } else if (cmd == "Kd") {
      if (!parse_value(str, material.diffuse)) return parse_error();
    } else if (cmd == "Ks") {
      if (!parse_value(str, material.specular)) return parse_error();
    } else if (cmd == "Kt") {
      if (!parse_value(str, material.transmission)) return parse_error();
    } else if (cmd == "Tf") {
      if (!parse_value(str, material.transmission)) return parse_error();
      material.transmission = {std::max(1 - material.transmission[0], 0.0f),
          std::max(1 - material.transmission[1], 0.0f),
          std::max(1 - material.transmission[2], 0.0f)};
      if (std::max(material.transmission[0],
              std::max(material.transmission[1], material.transmission[2])) <
          0.001f)
        material.transmission = {0, 0, 0};
    } else if (cmd == "Tr") {
      if (!parse_value(str, material.opacity)) return parse_error();
      material.opacity = 1 - material.opacity;
    } else if (cmd == "Ns") {
      if (!parse_value(str, material.exponent)) return parse_error();
    } else if (cmd == "d") {
      if (!parse_value(str, material.opacity)) return parse_error();
    } else if (cmd == "map_Ke") {
      if (!parse_texture(str, material.emission_tex)) return parse_error();
    } else if (cmd == "map_Ka") {
      if (!parse_texture(str, material.ambient_tex)) return parse_error();
    } else if (cmd == "map_Kd") {
      if (!parse_texture(str, material.diffuse_tex)) return parse_error();
    } else if (cmd == "map_Ks") {
      if (!parse_texture(str, material.specular_tex)) return parse_error();
    } else if (cmd == "map_Tr") {
      if (!parse_texture(str, material.transmission_tex)) return parse_error();
    } else if (cmd == "map_d" || cmd == "map_Tr") {
      if (!parse_texture(str, material.opacity_tex)) return parse_error();
    } else if (cmd == "map_bump" || cmd == "bump") {
      if (!parse_texture(str, material.bump_tex)) return parse_error();
    } else if (cmd == "map_disp" || cmd == "disp") {
      if (!parse_texture(str, material.displacement_tex)) return parse_error();
    } else if (cmd == "map_norm" || cmd == "norm") {
      if (!parse_texture(str, material.normal_tex)) return parse_error();
    } else {
      continue;
    }
  }

  // remove placeholder material
  obj.materials.erase(obj.materials.begin());

  // done
  return true;
}

// Read obj
static bool load_obx(const string& filename, obj_model& obj, string& error) {
  // texture map
  auto texture_map = unordered_map<string, int>{};
  auto texture_id  = 0;
  for (auto& texture : obj.textures) texture_map[texture.path] = texture_id++;
  auto parse_texture = [&texture_map, &obj](string_view& str, int& texture_id) {
    auto texture_path = obj_texture{};
    if (!parse_value(str, texture_path)) return false;
    auto texture_it = texture_map.find(texture_path.path);
    if (texture_it == texture_map.end()) {
      auto& texture             = obj.textures.emplace_back();
      texture.path              = texture_path.path;
      texture_id                = (int)obj.textures.size() - 1;
      texture_map[texture.path] = texture_id;
    } else {
      texture_id = texture_it->second;
    }
    return true;
  };

  // load data
  auto data = string{};
  if (!load_text(filename, data, error)) return false;

  // init parsing
  obj.cameras.emplace_back();
  obj.environments.emplace_back();

  // read the file str by str
  auto data_view   = string_view{data.data(), data.size()};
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

    // grab elements
    auto& camera      = obj.cameras.back();
    auto& environment = obj.environments.back();

    // read values
    if (cmd == "newCam") {
      auto& added_camera = obj.cameras.emplace_back();
      if (!parse_value(str, added_camera.name)) return parse_error();
    } else if (cmd == "Co") {
      if (!parse_value(str, camera.ortho)) return parse_error();
    } else if (cmd == "Ca") {
      if (!parse_value(str, camera.aspect)) return parse_error();
    } else if (cmd == "Cl") {
      if (!parse_value(str, camera.lens)) return parse_error();
    } else if (cmd == "Cs") {
      if (!parse_value(str, camera.film)) return parse_error();
    } else if (cmd == "Cf") {
      if (!parse_value(str, camera.focus)) return parse_error();
    } else if (cmd == "Cp") {
      if (!parse_value(str, camera.aperture)) return parse_error();
    } else if (cmd == "Cx") {
      if (!parse_value(str, camera.frame)) return parse_error();
    } else if (cmd == "Ct") {
      auto lookat = array<array<float, 3>, 3>{};
      if (!parse_value(str, lookat)) return parse_error();
      camera.frame = flatten(lookat_frame(lookat[0], lookat[1], lookat[2]));
      if (camera.focus == 0)
        camera.focus = length({lookat[1][0] - lookat[0][0],
            lookat[1][1] - lookat[0][1], lookat[1][2] - lookat[0][2]});
    } else if (cmd == "newEnv") {
      auto& added_environment = obj.environments.emplace_back();
      if (!parse_value(str, added_environment.name)) return parse_error();
    } else if (cmd == "Ee") {
      if (!parse_value(str, environment.emission)) return parse_error();
    } else if (cmd == "map_Ee") {
      if (!parse_texture(str, environment.emission_tex)) return parse_error();
    } else if (cmd == "Ex") {
      if (!parse_value(str, environment.frame)) return parse_error();
    } else if (cmd == "Et") {
      auto lookat = array<array<float, 3>, 3>{};
      if (!parse_value(str, lookat)) return parse_error();
      environment.frame = flatten(
          lookat_frame(lookat[0], lookat[1], lookat[2], true));
    } else {
      // unused
    }
  }

  // remove placeholders
  obj.cameras.erase(obj.cameras.begin());
  obj.environments.erase(obj.environments.begin());

  // done
  return true;
}

// Read obj
bool load_obj(const string& filename, obj_model& obj, string& error,
    bool face_varying, bool split_materials) {
  // load data
  auto data = string{};
  if (!load_text(filename, data, error)) return false;

  // parsing state
  auto opositions   = vector<array<float, 3>>{};
  auto onormals     = vector<array<float, 3>>{};
  auto otexcoords   = vector<array<float, 2>>{};
  auto oname        = ""s;
  auto gname        = ""s;
  auto mtllibs      = vector<string>{};
  auto material_map = unordered_map<string, int>{};
  int  cur_material = -1;
  auto cur_shape    = (obj_shape*)nullptr;
  auto cur_shapes   = unordered_map<int, int>{};

  // initialize obj
  obj       = {};
  cur_shape = &obj.shapes.emplace_back();
  if (split_materials) {
    cur_shapes = {{cur_material, (int)obj.shapes.size() - 1}};
  }

  // read the file str by str
  auto data_view   = string_view{data.data(), data.size()};
  auto str         = string_view{};
  auto parse_error = [&filename, &error]() {
    error = "cannot parse " + filename;
    return false;
  };
  auto dependent_error = [&filename, &error]() {
    error = "cannot load " + filename + " since " + error;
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

    // possible token values
    if (cmd == "v") {
      if (!parse_value(str, opositions.emplace_back())) return parse_error();
    } else if (cmd == "vn") {
      if (!parse_value(str, onormals.emplace_back())) return parse_error();
    } else if (cmd == "vt") {
      if (!parse_value(str, otexcoords.emplace_back())) return parse_error();
    } else if (cmd == "f" || cmd == "l" || cmd == "p") {
      // elemnet type
      auto etype = (cmd == "f")   ? obj_etype::face
                   : (cmd == "l") ? obj_etype::line
                                  : obj_etype::point;
      // grab shape and add element
      auto& shape   = *cur_shape;
      auto& element = shape.elements.emplace_back();
      if (cur_material < 0) {
        auto& material              = obj.materials.emplace_back();
        material.name               = "__default__";
        material.diffuse            = {0.8f, 0.8f, 0.8f};
        cur_material                = 0;
        material_map[material.name] = 0;
      }
      element.material = cur_material;
      element.etype    = etype;
      // parse vertices
      skip_whitespace(str);
      while (!str.empty()) {
        auto vert = obj_vertex{};
        if (!parse_value(str, vert)) return parse_error();
        if (vert.position == 0) break;
        if (vert.position < 0)
          vert.position = (int)opositions.size() + vert.position + 1;
        if (vert.texcoord < 0)
          vert.texcoord = (int)otexcoords.size() + vert.texcoord + 1;
        if (vert.normal < 0)
          vert.normal = (int)onormals.size() + vert.normal + 1;
        shape.vertices.push_back(vert);
        element.size += 1;
        skip_whitespace(str);
      }
    } else if (cmd == "o" || cmd == "g") {
      skip_whitespace(str);
      auto& name = cmd == "o" ? oname : gname;
      if (str.empty()) {
        name = "";
      } else {
        if (!parse_value(str, name)) return parse_error();
      }
      if (split_materials) {
        cur_shape       = &obj.shapes.emplace_back();
        cur_shapes      = {{cur_material, (int)obj.shapes.size() - 1}};
        cur_shape->name = oname + gname;
      } else {
        if (!cur_shape->vertices.empty()) {
          cur_shape = &obj.shapes.emplace_back();
        }
        cur_shape->name = oname + gname;
      }
    } else if (cmd == "usemtl") {
      auto mname = string{};
      if (!parse_value(str, mname)) return parse_error();
      auto material_it = material_map.find(mname);
      if (material_it == material_map.end()) return parse_error();
      if (split_materials && cur_material != material_it->second) {
        cur_material  = material_it->second;
        auto shape_it = cur_shapes.find(cur_material);
        if (shape_it == cur_shapes.end()) {
          cur_shape                = &obj.shapes.emplace_back();
          cur_shapes[cur_material] = (int)obj.shapes.size() - 1;
          cur_shape->name          = oname + gname;
        } else {
          cur_shape = &obj.shapes.at((std::size_t)shape_it->second);
        }
      } else {
        cur_material = material_it->second;
      }
    } else if (cmd == "mtllib") {
      auto mtllib = ""s;
      if (!parse_value(str, mtllib)) return parse_error();
      if (std::find(mtllibs.begin(), mtllibs.end(), mtllib) == mtllibs.end()) {
        mtllibs.push_back(mtllib);
        if (!load_mtl(path_join(path_dirname(filename), mtllib), obj, error))
          return dependent_error();
        auto material_id = 0;
        for (auto& material : obj.materials)
          material_map[material.name] = material_id++;
      }
    } else {
      // unused
    }
  }

  // remove empty shapes if splitting by materials
  if (split_materials) {
    obj.shapes.erase(
        std::remove_if(obj.shapes.begin(), obj.shapes.end(),
            [](const obj_shape& shape) { return shape.elements.empty(); }),
        obj.shapes.end());
  }

  // convert vertex data
  if (face_varying) {
    auto ipositions = vector<int>{};
    auto inormals   = vector<int>{};
    auto itexcoords = vector<int>{};
    for (auto& shape : obj.shapes) {
      ipositions.assign(opositions.size() + 1, 0);
      inormals.assign(onormals.size() + 1, 0);
      itexcoords.assign(otexcoords.size() + 1, 0);
      for (auto& vertex : shape.vertices) {
        if (vertex.position != 0 &&
            ipositions[(std::size_t)vertex.position] == 0) {
          shape.positions.push_back(
              opositions[(std::size_t)(vertex.position - 1)]);
          ipositions[(std::size_t)vertex.position] =
              (int)shape.positions.size();
        }
        if (vertex.normal != 0 && inormals[(std::size_t)vertex.normal] == 0) {
          shape.normals.push_back(onormals[(std::size_t)(vertex.normal - 1)]);
          inormals[(std::size_t)vertex.normal] = (int)shape.normals.size();
        }
        if (vertex.texcoord != 0 &&
            itexcoords[(std::size_t)vertex.texcoord] == 0) {
          shape.texcoords.push_back(
              otexcoords[(std::size_t)(vertex.texcoord - 1)]);
          itexcoords[(std::size_t)vertex.texcoord] =
              (int)shape.texcoords.size();
        }
        vertex.position = ipositions[(std::size_t)vertex.position];
        vertex.normal   = inormals[(std::size_t)vertex.normal];
        vertex.texcoord = itexcoords[(std::size_t)vertex.texcoord];
      }
    }
  } else {
    auto vertex_map = unordered_map<obj_vertex, obj_vertex>{};
    for (auto& shape : obj.shapes) {
      vertex_map.clear();
      for (auto& vertex : shape.vertices) {
        auto vertex_it = vertex_map.find(vertex);
        if (vertex_it == vertex_map.end()) {
          auto new_vertex = vertex;
          auto index      = (int)vertex_map.size();
          if (vertex.position > 0) {
            shape.positions.push_back(
                opositions[(std::size_t)(vertex.position - 1)]);
            new_vertex.position = index + 1;
          }
          if (vertex.normal > 0) {
            shape.normals.push_back(onormals[(std::size_t)(vertex.normal - 1)]);
            new_vertex.normal = index + 1;
          }
          if (vertex.texcoord > 0) {
            shape.texcoords.push_back(
                otexcoords[(std::size_t)(vertex.texcoord - 1)]);
            new_vertex.texcoord = index + 1;
          }
          vertex_map[vertex] = new_vertex;
          vertex             = new_vertex;
        } else {
          vertex = vertex_it->second;
        }
      }
    }
  }

  // load extensions
  auto extfilename = replace_extension(filename, ".obx");
  if (path_exists(extfilename)) {
    if (!load_obx(extfilename, obj, error)) return dependent_error();
  }

  // done
  return true;
}

// Read obj
bool load_obj(const string& filename, obj_shape& shape, string& error,
    bool face_varying) {
  // load data
  auto data = string{};
  if (!load_text(filename, data, error)) return false;

  // parsing state
  auto material_map = unordered_map<string, int>{};
  int  cur_material = -1;

  // initialize obj
  shape = {};

  // read the file str by str
  auto data_view   = string_view{data.data(), data.size()};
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

    // possible token values
    if (cmd == "v") {
      if (!parse_value(str, shape.positions.emplace_back()))
        return parse_error();
    } else if (cmd == "vn") {
      if (!parse_value(str, shape.normals.emplace_back())) return parse_error();
    } else if (cmd == "vt") {
      if (!parse_value(str, shape.texcoords.emplace_back()))
        return parse_error();
    } else if (cmd == "f" || cmd == "l" || cmd == "p") {
      // elemnet type
      auto etype = (cmd == "f")   ? obj_etype::face
                   : (cmd == "l") ? obj_etype::line
                                  : obj_etype::point;
      // grab shape and add element
      auto& element    = shape.elements.emplace_back();
      element.material = cur_material;
      element.etype    = etype;
      // parse vertices
      skip_whitespace(str);
      while (!str.empty()) {
        auto vert = obj_vertex{};
        if (!parse_value(str, vert)) return parse_error();
        if (vert.position == 0) break;
        if (vert.position < 0)
          vert.position = (int)shape.positions.size() + vert.position + 1;
        if (vert.texcoord < 0)
          vert.texcoord = (int)shape.texcoords.size() + vert.texcoord + 1;
        if (vert.normal < 0)
          vert.normal = (int)shape.normals.size() + vert.normal + 1;
        shape.vertices.push_back(vert);
        element.size += 1;
        skip_whitespace(str);
      }
    } else if (cmd == "usemtl") {
      auto mname = string{};
      if (!parse_value(str, mname)) return parse_error();
      auto material_it = material_map.find(mname);
      if (material_it == material_map.end()) {
        cur_material        = (int)material_map.size();
        material_map[mname] = cur_material;
      } else {
        cur_material = material_it->second;
      }
    } else {
      // unused
    }
  }

  // convert vertex data
  if (!face_varying) {
    auto opositions = vector<array<float, 3>>{};
    auto onormals   = vector<array<float, 3>>{};
    auto otexcoords = vector<array<float, 2>>{};
    shape.positions.swap(opositions);
    shape.normals.swap(onormals);
    shape.texcoords.swap(otexcoords);
    auto vertex_map = unordered_map<obj_vertex, obj_vertex>{};
    for (auto& vertex : shape.vertices) {
      auto vertex_it = vertex_map.find(vertex);
      if (vertex_it == vertex_map.end()) {
        auto new_vertex = vertex;
        auto index      = (int)vertex_map.size();
        if (vertex.position > 0) {
          shape.positions.push_back(
              opositions[(std::size_t)(vertex.position - 1)]);
          new_vertex.position = index + 1;
        }
        if (vertex.normal > 0) {
          shape.normals.push_back(onormals[(std::size_t)(vertex.normal - 1)]);
          new_vertex.normal = index + 1;
        }
        if (vertex.texcoord > 0) {
          shape.texcoords.push_back(
              otexcoords[(std::size_t)(vertex.texcoord - 1)]);
          new_vertex.texcoord = index + 1;
        }
        vertex_map[vertex] = new_vertex;
        vertex             = new_vertex;
      } else {
        vertex = vertex_it->second;
      }
    }
  }

  // done
  return true;
}

// Format values
static void format_value(string& str, const obj_vertex& value) {
  format_value(str, value.position);
  if (value.texcoord != 0) {
    str += "/";
    format_value(str, value.texcoord);
    if (value.normal != 0) {
      str += "/";
      format_value(str, value.normal);
    }
  } else if (value.normal != 0) {
    str += "//";
    format_value(str, value.normal);
  }
}

// Save obj
static bool save_mtl(
    const string& filename, const obj_model& obj, string& error) {
  // buffer
  auto buffer = string{};

  // save comments
  format_values(buffer, "#\n");
  format_values(buffer, "# Written by Yocto/GL\n");
  format_values(buffer, "# https://github.com/xelatihy/yocto-gl\n");
  format_values(buffer, "#\n\n");
  for (auto& comment : obj.comments) {
    format_values(buffer, "# {}\n", comment);
  }
  format_values(buffer, "\n");

  // write material
  for (auto& material : obj.materials) {
    format_values(buffer, "newmtl {}\n", material.name);
    format_values(buffer, "illum {}\n", material.illum);
    if (material.emission != array<float, 3>{0, 0, 0})
      format_values(buffer, "Ke {}\n", material.emission);
    if (material.ambient != array<float, 3>{0, 0, 0})
      format_values(buffer, "Ka {}\n", material.ambient);
    format_values(buffer, "Kd {}\n", material.diffuse);
    format_values(buffer, "Ks {}\n", material.specular);
    if (material.reflection != array<float, 3>{0, 0, 0})
      format_values(buffer, "Kr {}\n", material.reflection);
    if (material.transmission != array<float, 3>{0, 0, 0})
      format_values(buffer, "Kt {}\n", material.transmission);
    format_values(buffer, "Ns {}\n", (int)material.exponent);
    if (material.opacity != 1)
      format_values(buffer, "d {}\n", material.opacity);
    if (material.emission_tex >= 0)
      format_values(buffer, "map_Ke {}\n",
          obj.textures[(std::size_t)material.emission_tex].path);
    if (material.diffuse_tex >= 0)
      format_values(buffer, "map_Kd {}\n",
          obj.textures[(std::size_t)material.diffuse_tex].path);
    if (material.specular_tex >= 0)
      format_values(buffer, "map_Ks {}\n",
          obj.textures[(std::size_t)material.specular_tex].path);
    if (material.transmission_tex >= 0)
      format_values(buffer, "map_Kt {}\n",
          obj.textures[(std::size_t)material.transmission_tex].path);
    if (material.reflection_tex >= 0)
      format_values(buffer, "map_Kr {}\n",
          obj.textures[(std::size_t)material.reflection_tex].path);
    if (material.exponent_tex >= 0)
      format_values(buffer, "map_Ns {}\n",
          obj.textures[(std::size_t)material.exponent_tex].path);
    if (material.opacity_tex >= 0)
      format_values(buffer, "map_d {}\n",
          obj.textures[(std::size_t)material.opacity_tex].path);
    if (material.bump_tex >= 0)
      format_values(buffer, "map_bump {}\n",
          obj.textures[(std::size_t)material.bump_tex].path);
    if (material.displacement_tex >= 0)
      format_values(buffer, "map_disp {}\n",
          obj.textures[(std::size_t)material.displacement_tex].path);
    if (material.normal_tex >= 0)
      format_values(buffer, "map_norm {}\n",
          obj.textures[(std::size_t)material.normal_tex].path);
    format_values(buffer, "\n");
  }

  // save file
  return save_text(filename, buffer, error);
}

// Save obj
static bool save_obx(
    const string& filename, const obj_model& obj, string& error) {
  // buffer
  auto buffer = string{};

  // save comments
  format_values(buffer, "#\n");
  format_values(buffer, "# Written by Yocto/GL\n");
  format_values(buffer, "# https://github.com/xelatihy/yocto-gl\n");
  format_values(buffer, "#\n\n");
  for (auto& comment : obj.comments) {
    format_values(buffer, "# {}\n", comment);
  }
  format_values(buffer, "\n");

  // cameras
  for (auto& camera : obj.cameras) {
    format_values(buffer, "newCam {}\n", camera.name);
    format_values(buffer, "  Co {}\n", camera.ortho);
    format_values(buffer, "  Ca {}\n", camera.aspect);
    format_values(buffer, "  Cl {}\n", camera.lens);
    format_values(buffer, "  Cs {}\n", camera.film);
    format_values(buffer, "  Cf {}\n", camera.focus);
    format_values(buffer, "  Cp {}\n", camera.aperture);
    format_values(buffer, "  Cx {}\n", camera.frame);
  }

  // environments
  for (auto& environment : obj.environments) {
    format_values(buffer, "newEnv {}\n", environment.name);
    format_values(buffer, "  Ee {}\n", environment.emission);
    if (environment.emission_tex >= 0) {
      format_values(buffer, "  map_Ee {}\n",
          obj.textures[(std::size_t)environment.emission_tex].path);
    }
    format_values(buffer, "  Ex {}\n", environment.frame);
  }

  // save file
  return save_text(filename, buffer, error);
}

// Save obj
bool save_obj(const string& filename, const obj_model& obj, string& error) {
  // buffer
  auto buffer = string{};

  // save comments
  format_values(buffer, "#\n");
  format_values(buffer, "# Written by Yocto/GL\n");
  format_values(buffer, "# https://github.com/xelatihy/yocto-gl\n");
  format_values(buffer, "#\n\n");
  for (auto& comment : obj.comments) {
    format_values(buffer, "# {}\n", comment);
  }
  format_values(buffer, "\n");

  // save material library
  if (!obj.materials.empty()) {
    format_values(buffer, "mtllib {}\n\n",
        replace_extension(path_filename(filename), ".mtl"));
  }

  // save objects
  auto vert_size = obj_vertex{0, 0, 0};
  for (auto& shape : obj.shapes) {
    format_values(buffer, "o {}\n", shape.name);
    for (auto& p : shape.positions) format_values(buffer, "v {}\n", p);
    for (auto& n : shape.normals) format_values(buffer, "vn {}\n", n);
    for (auto& t : shape.texcoords) format_values(buffer, "vt {}\n", t);
    auto cur_material = -1, cur_vertex = 0;
    for (auto& element : shape.elements) {
      if (!obj.materials.empty() && cur_material != element.material) {
        format_values(buffer, "usemtl {}\n",
            obj.materials[(std::size_t)element.material].name);
        cur_material = element.material;
      }
      if (element.etype == obj_etype::face) {
        format_values(buffer, "{}", "f");
      } else if (element.etype == obj_etype::line) {
        format_values(buffer, "{}", "l");
      } else if (element.etype == obj_etype::point) {
        format_values(buffer, "{}", "p");
      }
      for (auto c = 0; c < element.size; c++) {
        auto vert = shape.vertices[(std::size_t)(cur_vertex++)];
        if (vert.position != 0) vert.position += vert_size.position;
        if (vert.normal != 0) vert.normal += vert_size.normal;
        if (vert.texcoord != 0) vert.texcoord += vert_size.texcoord;
        format_values(buffer, " {}", vert);
      }
      format_values(buffer, "\n");
    }
    format_values(buffer, "\n");
    vert_size.position += (int)shape.positions.size();
    vert_size.normal += (int)shape.normals.size();
    vert_size.texcoord += (int)shape.texcoords.size();
  }

  // save file
  if (!save_text(filename, buffer, error)) return false;

  auto dependent_error = [&filename, &error]() {
    error = "cannot save " + filename + " since " + error;
    return false;
  };

  // save mtl
  if (!obj.materials.empty()) {
    if (!save_mtl(replace_extension(filename, ".mtl"), obj, error))
      return dependent_error();
  }

  // save obx
  if (!obj.cameras.empty() || !obj.environments.empty()) {
    if (!save_obx(replace_extension(filename, ".obx"), obj, error))
      return dependent_error();
  }

  // done
  return true;
}

// Save obj
bool save_obj(const string& filename, const obj_shape& shape, string& error) {
  // buffer
  auto buffer = string{};

  // save comments
  format_values(buffer, "#\n");
  format_values(buffer, "# Written by Yocto/GL\n");
  format_values(buffer, "# https://github.com/xelatihy/yocto-gl\n");
  format_values(buffer, "#\n\n");
  format_values(buffer, "\n");

  // save objects
  format_values(buffer, "o {}\n", shape.name);
  for (auto& p : shape.positions) format_values(buffer, "v {}\n", p);
  for (auto& n : shape.normals) format_values(buffer, "vn {}\n", n);
  for (auto& t : shape.texcoords) format_values(buffer, "vt {}\n", t);
  auto cur_material = -1, cur_vertex = 0;
  for (auto& element : shape.elements) {
    if (cur_material != element.material) {
      format_values(
          buffer, "usemtl {}\n", "material" + std::to_string(element.material));
      cur_material = element.material;
    }
    if (element.etype == obj_etype::face) {
      format_values(buffer, "{}", "f");
    } else if (element.etype == obj_etype::line) {
      format_values(buffer, "{}", "l");
    } else if (element.etype == obj_etype::point) {
      format_values(buffer, "{}", "p");
    }
    for (auto c = 0; c < element.size; c++) {
      auto& vert = shape.vertices[(std::size_t)(cur_vertex++)];
      format_values(buffer, " {}", vert);
    }
    format_values(buffer, "\n");
  }

  // save file
  return save_text(filename, buffer, error);
}

// Get obj shape.
void get_positions(const obj_shape& shape, vector<array<float, 3>>& positions) {
  positions = shape.positions;
}
void get_normals(const obj_shape& shape, vector<array<float, 3>>& normals) {
  normals = shape.normals;
}
void get_texcoords(
    const obj_shape& shape, vector<array<float, 2>>& texcoords, bool flipv) {
  texcoords = shape.texcoords;
  if (flipv) {
    for (auto& texcoord : texcoords) texcoord = {texcoord[0], 1 - texcoord[1]};
  }
}
void get_faces(const obj_shape& shape, vector<array<int, 3>>& triangles,
    vector<array<int, 4>>& quads, vector<int>& materials) {
  if (has_quads(shape)) {
    get_quads(shape, quads, materials);
  } else {
    get_triangles(shape, triangles, materials);
  }
}
void get_triangles(const obj_shape& shape, vector<array<int, 3>>& triangles,
    vector<int>& materials) {
  triangles.clear();
  materials.clear();
  triangles.reserve(shape.elements.size());
  materials.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::face) continue;
    for (auto c = 2; c < element.size; c++) {
      triangles.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1,
          shape.vertices[(std::size_t)(cur + c - 1)].position - 1,
          shape.vertices[(std::size_t)(cur + c)].position - 1});
      materials.push_back(element.material);
    }
    cur += element.size;
  }
}
void get_quads(const obj_shape& shape, vector<array<int, 4>>& quads,
    vector<int>& materials) {
  quads.clear();
  materials.clear();
  quads.reserve(shape.elements.size());
  materials.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::face) continue;
    if (element.size == 4) {
      quads.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1,
          shape.vertices[(std::size_t)(cur + 1)].position - 1,
          shape.vertices[(std::size_t)(cur + 2)].position - 1,
          shape.vertices[(std::size_t)(cur + 3)].position - 1});
      materials.push_back(element.material);
    } else {
      for (auto c = 2; c < element.size; c++) {
        quads.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1,
            shape.vertices[(std::size_t)(cur + c - 1)].position - 1,
            shape.vertices[(std::size_t)(cur + c)].position - 1,
            shape.vertices[(std::size_t)(cur + c)].position - 1});
        materials.push_back(element.material);
      }
    }
    cur += element.size;
  }
}
void get_lines(const obj_shape& shape, vector<array<int, 2>>& lines,
    vector<int>& materials) {
  lines.clear();
  materials.clear();
  lines.reserve(shape.elements.size());
  materials.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::line) continue;
    for (auto c = 1; c < element.size; c++) {
      lines.push_back({shape.vertices[(std::size_t)(cur + c - 1)].position - 1,
          shape.vertices[(std::size_t)(cur + c)].position - 1});
      materials.push_back(element.material);
    }
    cur += element.size;
  }
}
void get_points(
    const obj_shape& shape, vector<int>& points, vector<int>& materials) {
  points.clear();
  materials.clear();
  points.reserve(shape.elements.size());
  materials.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::point) continue;
    for (auto c = 0; c < element.size; c++) {
      points.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1});
      materials.push_back(element.material);
    }
    cur += element.size;
  }
}
void get_fvquads(const obj_shape& shape, vector<array<int, 4>>& quadspos,
    vector<array<int, 4>>& quadsnorm, vector<array<int, 4>>& quadstexcoord,
    vector<int>& materials) {
  quadspos.clear();
  quadsnorm.clear();
  quadstexcoord.clear();
  materials.clear();
  quadspos.reserve(shape.elements.size());
  quadsnorm.reserve(shape.elements.size());
  quadstexcoord.reserve(shape.elements.size());
  materials.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::face) continue;
    if (element.size == 4) {
      if (shape.vertices[0].position != 0)
        quadspos.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1,
            shape.vertices[(std::size_t)(cur + 1)].position - 1,
            shape.vertices[(std::size_t)(cur + 2)].position - 1,
            shape.vertices[(std::size_t)(cur + 3)].position - 1});
      if (shape.vertices[0].normal != 0)
        quadsnorm.push_back({shape.vertices[(std::size_t)(cur + 0)].normal - 1,
            shape.vertices[(std::size_t)(cur + 1)].normal - 1,
            shape.vertices[(std::size_t)(cur + 2)].normal - 1,
            shape.vertices[(std::size_t)(cur + 3)].normal - 1});
      if (shape.vertices[0].texcoord != 0)
        quadstexcoord.push_back(
            {shape.vertices[(std::size_t)(cur + 0)].texcoord - 1,
                shape.vertices[(std::size_t)(cur + 1)].texcoord - 1,
                shape.vertices[(std::size_t)(cur + 2)].texcoord - 1,
                shape.vertices[(std::size_t)(cur + 3)].texcoord - 1});
      materials.push_back(element.material);
    } else {
      for (auto c = 2; c < element.size; c++) {
        if (shape.vertices[0].position != 0)
          quadspos.push_back(
              {shape.vertices[(std::size_t)(cur + 0)].position - 1,
                  shape.vertices[(std::size_t)(cur + c - 1)].position - 1,
                  shape.vertices[(std::size_t)(cur + c)].position - 1,
                  shape.vertices[(std::size_t)(cur + c)].position - 1});
        if (shape.vertices[0].normal != 0)
          quadsnorm.push_back(
              {shape.vertices[(std::size_t)(cur + 0)].normal - 1,
                  shape.vertices[(std::size_t)(cur + c - 1)].normal - 1,
                  shape.vertices[(std::size_t)(cur + c)].normal - 1,
                  shape.vertices[(std::size_t)(cur + c)].normal - 1});
        if (shape.vertices[0].texcoord != 0)
          quadstexcoord.push_back(
              {shape.vertices[(std::size_t)(cur + 0)].texcoord - 1,
                  shape.vertices[(std::size_t)(cur + c - 1)].texcoord - 1,
                  shape.vertices[(std::size_t)(cur + c)].texcoord - 1,
                  shape.vertices[(std::size_t)(cur + c)].texcoord - 1});
        materials.push_back(element.material);
      }
    }
    cur += element.size;
  }
}
void get_faces(const obj_shape& shape, int material,
    vector<array<int, 3>>& triangles, vector<array<int, 4>>& quads) {
  if (has_quads(shape)) {
    get_quads(shape, material, quads);
  } else {
    get_triangles(shape, material, triangles);
  }
}
void get_triangles(
    const obj_shape& shape, int material, vector<array<int, 3>>& triangles) {
  triangles.clear();
  if (shape.elements.empty()) return;
  triangles.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::face) continue;
    if (element.material != material) continue;
    for (auto c = 2; c < element.size; c++) {
      triangles.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1,
          shape.vertices[(std::size_t)(cur + c - 1)].position - 1,
          shape.vertices[(std::size_t)(cur + c)].position - 1});
    }
    cur += element.size;
  }
}
void get_quads(
    const obj_shape& shape, int material, vector<array<int, 4>>& quads) {
  quads.clear();
  if (shape.elements.empty()) return;
  quads.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::face) continue;
    if (element.material != material) continue;
    if (element.size == 4) {
      quads.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1,
          shape.vertices[(std::size_t)(cur + 1)].position - 1,
          shape.vertices[(std::size_t)(cur + 2)].position - 1,
          shape.vertices[(std::size_t)(cur + 3)].position - 1});
    } else {
      for (auto c = 2; c < element.size; c++) {
        quads.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1,
            shape.vertices[(std::size_t)(cur + c - 1)].position - 1,
            shape.vertices[(std::size_t)(cur + c)].position - 1,
            shape.vertices[(std::size_t)(cur + c)].position - 1});
      }
    }
    cur += element.size;
  }
}
void get_lines(
    const obj_shape& shape, int material, vector<array<int, 2>>& lines) {
  lines.clear();
  if (shape.elements.empty()) return;
  lines.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::line) continue;
    if (element.material != material) continue;
    for (auto c = 1; c < element.size; c++) {
      lines.push_back({shape.vertices[(std::size_t)(cur + c - 1)].position - 1,
          shape.vertices[(std::size_t)(cur + c)].position - 1});
    }
    cur += element.size;
  }
}
void get_points(const obj_shape& shape, int material, vector<int>& points) {
  points.clear();
  if (shape.elements.empty()) return;
  points.reserve(shape.elements.size());
  auto cur = 0;
  for (auto& element : shape.elements) {
    if (element.etype != obj_etype::point) continue;
    if (element.material != material) continue;
    for (auto c = 0; c < element.size; c++) {
      points.push_back({shape.vertices[(std::size_t)(cur + 0)].position - 1});
    }
    cur += element.size;
  }
}

bool has_quads(const obj_shape& shape) {
  for (auto& element : shape.elements)
    if (element.etype == obj_etype::face && element.size == 4) return true;
  return false;
}

vector<int> get_materials(const obj_shape& shape) {
  auto materials    = vector<int>{};
  auto material_set = unordered_set<int>{};
  for (auto& element : shape.elements) {
    if (material_set.find(element.material) == material_set.end()) {
      material_set.insert(element.material);
      materials.push_back(element.material);
    }
  }
  return materials;
}

// Add obj shape
void add_positions(obj_shape& shape, const vector<array<float, 3>>& positions) {
  shape.positions.insert(
      shape.positions.end(), positions.begin(), positions.end());
}
void add_normals(obj_shape& shape, const vector<array<float, 3>>& normals) {
  shape.normals.insert(shape.normals.end(), normals.begin(), normals.end());
}
void add_texcoords(
    obj_shape& shape, const vector<array<float, 2>>& texcoords, bool flipv) {
  shape.texcoords.insert(
      shape.texcoords.end(), texcoords.begin(), texcoords.end());
  if (flipv) {
    for (auto idx = shape.texcoords.size() - texcoords.size();
        idx < shape.texcoords.size(); idx++)
      shape.texcoords[idx] = {
          shape.texcoords[idx][0], 1 - shape.texcoords[idx][1]};
  }
}
void add_triangles(obj_shape& shape, const vector<array<int, 3>>& triangles,
    int material, bool has_normals, bool has_texcoord) {
  for (auto& triangle : triangles) {
    for (auto c = 0; c < 3; c++) {
      shape.vertices.push_back({
          triangle[(std::size_t)c] + 1,
          !has_texcoord ? 0 : triangle[(std::size_t)c] + 1,
          !has_normals ? 0 : triangle[(std::size_t)c] + 1,
      });
    }
    shape.elements.push_back({3, obj_etype::face, material});
  }
}
void add_quads(obj_shape& shape, const vector<array<int, 4>>& quads,
    int material, bool has_normals, bool has_texcoord) {
  for (auto& quad : quads) {
    auto nv = quad[2] == quad[3] ? 3 : 4;
    for (auto c = 0; c < nv; c++) {
      shape.vertices.push_back({
          quad[(std::size_t)c] + 1,
          !has_texcoord ? 0 : quad[(std::size_t)c] + 1,
          !has_normals ? 0 : quad[(std::size_t)c] + 1,
      });
    }
    shape.elements.push_back({(uint16_t)nv, obj_etype::face, material});
  }
}
void add_lines(obj_shape& shape, const vector<array<int, 2>>& lines,
    int material, bool has_normals, bool has_texcoord) {
  for (auto& line : lines) {
    for (auto c = 0; c < 2; c++) {
      shape.vertices.push_back({
          line[(std::size_t)c] + 1,
          !has_texcoord ? 0 : line[(std::size_t)c] + 1,
          !has_normals ? 0 : line[(std::size_t)c] + 1,
      });
    }
    shape.elements.push_back({2, obj_etype::line, material});
  }
}
void add_points(obj_shape& shape, const vector<int>& points, int material,
    bool has_normals, bool has_texcoord) {
  for (auto& point : points) {
    shape.vertices.push_back({
        point + 1,
        !has_texcoord ? 0 : point + 1,
        !has_normals ? 0 : point + 1,
    });
    shape.elements.push_back({1, obj_etype::point, material});
  }
}
void add_fvquads(obj_shape& shape, const vector<array<int, 4>>& quadspos,
    const vector<array<int, 4>>& quadsnorm,
    const vector<array<int, 4>>& quadstexcoord, int material) {
  for (auto idx = 0; idx < (int)quadspos.size(); idx++) {
    auto nv =
        quadspos[(std::size_t)idx][2] == quadspos[(std::size_t)idx][3] ? 3 : 4;
    for (auto c = 0; c < nv; c++) {
      shape.vertices.push_back({
          quadspos.empty() ? 0 : quadspos[(std::size_t)idx][(std::size_t)c] + 1,
          quadstexcoord.empty()
              ? 0
              : quadstexcoord[(std::size_t)idx][(std::size_t)c] + 1,
          quadsnorm.empty() ? 0
                            : quadsnorm[(std::size_t)idx][(std::size_t)c] + 1,
      });
    }
    shape.elements.push_back({(uint16_t)nv, obj_etype::face, material});
  }
}
void add_quads(obj_shape& shape, const vector<array<int, 4>>& quads,
    const vector<int>& materials, bool has_normals, bool has_texcoord) {
  for (auto idx = 0; idx < (int)quads.size(); idx++) {
    auto& quad = quads[(std::size_t)idx];
    auto  nv   = quad[2] == quad[3] ? 3 : 4;
    for (auto c = 0; c < nv; c++) {
      shape.vertices.push_back({
          quad[(std::size_t)c] + 1,
          !has_texcoord ? 0 : quad[(std::size_t)c] + 1,
          !has_normals ? 0 : quad[(std::size_t)c] + 1,
      });
    }
    shape.elements.push_back(
        {(uint16_t)nv, obj_etype::face, materials[(std::size_t)idx]});
  }
}
void add_lines(obj_shape& shape, const vector<array<int, 2>>& lines,
    const vector<int>& materials, bool has_normals, bool has_texcoord) {
  for (auto idx = 0; idx < (int)lines.size(); idx++) {
    auto& line = lines[(std::size_t)idx];
    for (auto c = 0; c < 2; c++) {
      shape.vertices.push_back({
          line[(std::size_t)c] + 1,
          !has_texcoord ? 0 : line[(std::size_t)c] + 1,
          !has_normals ? 0 : line[(std::size_t)c] + 1,
      });
    }
    shape.elements.push_back({2, obj_etype::line, materials[(std::size_t)idx]});
  }
}
void add_points(obj_shape& shape, const vector<int>& points,
    const vector<int>& materials, bool has_normals, bool has_texcoord) {
  for (auto idx = 0; idx < (int)points.size(); idx++) {
    auto& point = points[(std::size_t)idx];
    shape.vertices.push_back({
        point + 1,
        !has_texcoord ? 0 : point + 1,
        !has_normals ? 0 : point + 1,
    });
    shape.elements.push_back(
        {1, obj_etype::point, materials[(std::size_t)idx]});
  }
}
void add_fvquads(obj_shape& shape, const vector<array<int, 4>>& quadspos,
    const vector<array<int, 4>>& quadsnorm,
    const vector<array<int, 4>>& quadstexcoord, const vector<int>& materials) {
  for (auto idx = 0; idx < (int)quadspos.size(); idx++) {
    auto nv =
        quadspos[(std::size_t)idx][2] == quadspos[(std::size_t)idx][3] ? 3 : 4;
    for (auto c = 0; c < nv; c++) {
      shape.vertices.push_back({
          quadspos.empty() ? 0 : quadspos[(std::size_t)idx][(std::size_t)c] + 1,
          quadstexcoord.empty()
              ? 0
              : quadstexcoord[(std::size_t)idx][(std::size_t)c] + 1,
          quadsnorm.empty() ? 0
                            : quadsnorm[(std::size_t)idx][(std::size_t)c] + 1,
      });
    }
    shape.elements.push_back(
        {(uint16_t)nv, obj_etype::face, materials[(std::size_t)idx]});
  }
}

}  // namespace yocto
