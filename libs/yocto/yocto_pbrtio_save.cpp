// PBRT serialization and saving.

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
import yocto.pbrtio;
import yocto.pbrtio_detail;

namespace yocto::pbrtio_detail {
using namespace std::string_literals;
using namespace std::string_view_literals;

// pbrt value construction
static pbrt_value make_pbrt_value(
    const string& name, const string& val, pbrt_type type = pbrt_type::string) {
  auto pbrt    = pbrt_value{};
  pbrt.name    = name;
  pbrt.type    = type;
  pbrt.value1s = val;
  return pbrt;
}
static pbrt_value make_pbrt_value(
    const string& name, bool val, pbrt_type type = pbrt_type::boolean) {
  auto pbrt    = pbrt_value{};
  pbrt.name    = name;
  pbrt.type    = type;
  pbrt.value1b = val;
  return pbrt;
}
static pbrt_value make_pbrt_value(
    const string& name, int val, pbrt_type type = pbrt_type::integer) {
  auto pbrt    = pbrt_value{};
  pbrt.name    = name;
  pbrt.type    = type;
  pbrt.value1i = val;
  return pbrt;
}
static pbrt_value make_pbrt_value(
    const string& name, float val, pbrt_type type = pbrt_type::real) {
  auto pbrt    = pbrt_value{};
  pbrt.name    = name;
  pbrt.type    = type;
  pbrt.value1f = val;
  return pbrt;
}
static pbrt_value make_pbrt_value(const string& name,
    const array<float, 3>& val, pbrt_type type = pbrt_type::color) {
  auto pbrt    = pbrt_value{};
  pbrt.name    = name;
  pbrt.type    = type;
  pbrt.value3f = val;
  return pbrt;
}
static pbrt_value make_pbrt_value(const string& name,
    const vector<array<float, 2>>& val, pbrt_type type = pbrt_type::point2) {
  auto pbrt     = pbrt_value{};
  pbrt.name     = name;
  pbrt.type     = type;
  pbrt.vector2f = val;
  return pbrt;
}
static pbrt_value make_pbrt_value(const string& name,
    const vector<array<float, 3>>& val, pbrt_type type = pbrt_type::point) {
  auto pbrt     = pbrt_value{};
  pbrt.name     = name;
  pbrt.type     = type;
  pbrt.vector3f = val;
  return pbrt;
}
static pbrt_value make_pbrt_value(const string& name,
    const vector<array<int, 3>>& val, pbrt_type type = pbrt_type::integer) {
  auto pbrt     = pbrt_value{};
  pbrt.name     = name;
  pbrt.type     = type;
  pbrt.vector1i = {
      (const int*)val.data(), (const int*)val.data() + val.size() * 3};
  return pbrt;
}

static void format_value(string& str, const pbrt_value& value) {
  static auto type_labels = unordered_map<pbrt_type, string>{
      {pbrt_type::real, "float"},
      {pbrt_type::integer, "integer"},
      {pbrt_type::boolean, "bool"},
      {pbrt_type::string, "string"},
      {pbrt_type::point, "point"},
      {pbrt_type::normal, "normal"},
      {pbrt_type::vector, "vector"},
      {pbrt_type::texture, "texture"},
      {pbrt_type::color, "rgb"},
      {pbrt_type::point2, "point2"},
      {pbrt_type::vector2, "vector2"},
      {pbrt_type::spectrum, "spectrum"},
  };

  auto format_vector = [](string& str, auto& values) {
    str += "[ ";
    for (auto& value : values) {
      str += " ";
      format_value(str, value);
    }
    str += " ]";
  };

  format_values(str, "\"{} {}\" ", type_labels.at(value.type), value.name);
  switch (value.type) {
    case pbrt_type::real:
      if (!value.vector1f.empty()) {
        format_vector(str, value.vector1f);
      } else {
        format_value(str, value.value1f);
      }
      break;
    case pbrt_type::integer:
      if (!value.vector1f.empty()) {
        format_vector(str, value.vector1i);
      } else {
        format_value(str, value.value1i);
      }
      break;
    case pbrt_type::boolean:
      format_values(str, "\"{}\"", value.value1b ? "true" : "false");
      break;
    case pbrt_type::string:
    case pbrt_type::texture: format_values(str, "\"{}\"", value.value1s); break;
    case pbrt_type::point:
    case pbrt_type::vector:
    case pbrt_type::normal:
    case pbrt_type::color:
      if (!value.vector3f.empty()) {
        format_vector(str, value.vector3f);
      } else {
        format_values(str, "[ {} ]", value.value3f);
      }
      break;
    case pbrt_type::spectrum: format_vector(str, value.vector1f); break;
    case pbrt_type::point2:
    case pbrt_type::vector2:
      if (!value.vector2f.empty()) {
        format_vector(str, value.vector2f);
      } else {
        format_values(str, "[ {} ]", value.value2f);
      }
      break;
  }
}

static void format_value(string& str, const vector<pbrt_value>& values) {
  for (auto& value : values) {
    str += " ";
    format_value(str, value);
  }
}

}  // namespace yocto::pbrtio_detail

namespace yocto {
using namespace std::string_literals;
using namespace std::string_view_literals;
using namespace pbrtio_detail;

bool save_pbrt(const string& filename, const pbrt_model& pbrt, string& error,
    bool ply_meshes) {
  // buffer
  auto buffer = string{};

  // save comments
  format_values(buffer, "#\n");
  format_values(buffer, "# Written by Yocto/GL\n");
  format_values(buffer, "# https://github.com/xelatihy/yocto-gl\n");
  format_values(buffer, "#\n\n");
  for (auto& comment : pbrt.comments) {
    format_values(buffer, "# {}\n", comment);
  }
  format_values(buffer, "\n");

  for (auto& camera : pbrt.cameras) {
    auto command = pbrt_command{};
    command.type = "image";
    command.values.push_back(
        make_pbrt_value("xresolution", camera.resolution[0]));
    command.values.push_back(
        make_pbrt_value("yresolution", camera.resolution[1]));
    command.values.push_back(make_pbrt_value("filename", "image.exr"s));
    format_values(buffer, "Film \"{}\" {}\n", command.type, command.values);
  }

  for (auto& camera : pbrt.cameras) {
    auto command  = pbrt_command{};
    command.type  = "perspective";
    auto cframe   = unflatten(camera.frame);
    command.frame = unflatten(camera.frame);
    command.values.push_back(
        make_pbrt_value("fov", 2 * std::tan(0.036f / (2 * camera.lens)) * 180 /
                                   (float)std::numbers::pi));
    format_values(buffer, "LookAt {} {} {}\n", cframe[3],
        sub(cframe[3], cframe[2]), cframe[1]);
    format_values(buffer, "Camera \"{}\" {}\n", command.type, command.values);
  }

  format_values(buffer, "\nWorldBegin\n\n");

  for (auto& light : pbrt.lights) {
    auto command  = pbrt_command{};
    command.frame = unflatten(light.frame);
    if (light.distant) {
      command.type = "distance";
      command.values.push_back(make_pbrt_value("L", light.emission));
    } else {
      command.type = "point";
      command.values.push_back(make_pbrt_value("I", light.emission));
    }
    format_values(buffer, "AttributeBegin\n");
    format_values(buffer, "Transform {}\n", frame_to_mat(command.frame));
    format_values(
        buffer, "LightSource \"{}\" {}\n", command.type, command.values);
    format_values(buffer, "AttributeEnd\n");
  }

  for (auto& environment : pbrt.environments) {
    auto command  = pbrt_command{};
    command.frame = unflatten(environment.frame);
    command.type  = "infinite";
    command.values.push_back(make_pbrt_value("L", environment.emission));
    command.values.push_back(
        make_pbrt_value("mapname", environment.emission_tex));
    format_values(buffer, "AttributeBegin\n");
    format_values(buffer, "Transform {}\n", frame_to_mat(command.frame));
    format_values(
        buffer, "LightSource \"{}\" {}\n", command.type, command.values);
    format_values(buffer, "AttributeEnd\n");
  }

  auto reflectivity_to_eta1 = [](float reflectivity) {
    return (1 + std::sqrt(reflectivity)) / (1 - std::sqrt(reflectivity));
  };
  auto reflectivity_to_eta =
      [&](const array<float, 3>& reflectivity) -> array<float, 3> {
    return {reflectivity_to_eta1(reflectivity[0]),
        reflectivity_to_eta1(reflectivity[1]),
        reflectivity_to_eta1(reflectivity[2])};
  };

  for (auto& material : pbrt.materials) {
    auto command = pbrt_command{};
    switch (material.type) {
      case pbrt_mtype::matte: {
        command.type = "matte";
        command.values.push_back(make_pbrt_value("Kd", material.color));
      } break;
      case pbrt_mtype::plastic: {
        command.type = "matte";
        command.values.push_back(make_pbrt_value("Kd", material.color));
        command.values.push_back(
            make_pbrt_value("Ks", array<float, 3>{1, 1, 1}));
        command.values.push_back(
            make_pbrt_value("roughness", std::pow(material.roughness, 2.0f)));
        command.values.push_back(
            make_pbrt_value("eta", reflectivity_to_eta(material.color)));
        command.values.push_back(make_pbrt_value("remaproughness", false));
      } break;
      case pbrt_mtype::metal: {
        command.type = "metal";
        command.values.push_back(
            make_pbrt_value("Kr", array<float, 3>{1, 1, 1}));
        command.values.push_back(
            make_pbrt_value("roughness", std::pow(material.roughness, 2.0f)));
        command.values.push_back(
            make_pbrt_value("eta", reflectivity_to_eta(material.color)));
        command.values.push_back(make_pbrt_value("remaproughness", false));
      } break;
      case pbrt_mtype::thinglass: {
        command.type = "uber";
        command.values.push_back(
            make_pbrt_value("Ks", array<float, 3>{1, 1, 1}));
        command.values.push_back(make_pbrt_value("Kt", material.color));
        command.values.push_back(
            make_pbrt_value("roughness", std::pow(material.roughness, 2.0f)));
        command.values.push_back(
            make_pbrt_value("eta", reflectivity_to_eta(material.color)));
        command.values.push_back(make_pbrt_value("remaproughness", false));
      } break;
      case pbrt_mtype::glass: {
        command.type = "glass";
        command.values.push_back(
            make_pbrt_value("Kr", array<float, 3>{1, 1, 1}));
        command.values.push_back(
            make_pbrt_value("Kt", array<float, 3>{1, 1, 1}));
        command.values.push_back(
            make_pbrt_value("roughness", std::pow(material.roughness, 2.0f)));
        command.values.push_back(make_pbrt_value("eta", material.ior));
        command.values.push_back(make_pbrt_value("remaproughness", false));
      } break;
      case pbrt_mtype::subsurface: {
        command.type = "matte";
        command.values.push_back(make_pbrt_value("Kd", material.color));
      } break;
    }

    format_values(buffer,
        "MakeNamedMaterial \"{}\" \"string type\" \"{}\" {}\n", material.name,
        command.type, command.values);
  }

  auto object_id = 0;
  for (auto& shape : pbrt.shapes) {
    auto& material = pbrt.materials.at((std::size_t)shape.material);
    auto  command  = pbrt_command{};
    command.frame  = unflatten(shape.frame);
    if (ply_meshes) {
      command.type = "plymesh";
      command.values.push_back(make_pbrt_value("filename", shape.filename_));
    } else {
      command.type = "trianglemesh";
      command.values.push_back(make_pbrt_value("indices", shape.triangles));
      command.values.push_back(
          make_pbrt_value("P", shape.positions, pbrt_type::point));
      if (!shape.normals.empty())
        command.values.push_back(
            make_pbrt_value("N", shape.triangles, pbrt_type::normal));
      if (!shape.texcoords.empty())
        command.values.push_back(make_pbrt_value("uv", shape.texcoords));
    }
    if (ply_meshes) {
      auto ply = ply_model{};
      add_positions(ply, shape.positions);
      add_normals(ply, shape.normals);
      add_texcoords(ply, shape.texcoords);
      add_triangles(ply, shape.triangles);
      if (!save_ply(path_dirname(filename) + "/" + shape.filename_, ply, error))
        return false;
    }
    auto object = "object" + std::to_string(object_id++);
    if (!shape.instances.empty())
      format_values(buffer, "ObjectBegin \"{}\"\n", object);
    format_values(buffer, "AttributeBegin\n");
    format_values(
        buffer, "Transform {}\n", frame_to_mat(unflatten(shape.frame)));
    if (material.emission != array<float, 3>{0, 0, 0}) {
      auto acommand = pbrt_command{};
      acommand.type = "diffuse";
      acommand.values.push_back(make_pbrt_value("L", material.emission));
      format_values(buffer, "AreaLightSource \"{}\" {}\n", acommand.type,
          acommand.values);
    }
    format_values(buffer, "NamedMaterial \"{}\"\n", material.name);
    format_values(buffer, "Shape \"{}\" {}\n", command.type, command.values);
    format_values(buffer, "AttributeEnd\n");
    if (!shape.instances.empty()) format_values(buffer, "ObjectEnd\n");
    for (auto& iframe : shape.instances) {
      format_values(buffer, "AttributeBegin\n");
      format_values(buffer, "Transform {}\n", frame_to_mat(unflatten(iframe)));
      format_values(buffer, "ObjectInstance \"{}\"\n", object);
      format_values(buffer, "AttributeEnd\n");
    }
  }

  format_values(buffer, "\nWorldEnd\n\n");

  // save file
  return save_text(filename, buffer, error);
}

}  // namespace yocto
