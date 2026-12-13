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

#include "yocto_sceneio_internal.h"

import yocto.modelio;
import yocto.pbrtio;

namespace yocto {
using namespace sceneio_detail;
using std::unique_ptr;
using namespace std::string_literals;
}  // namespace yocto

// -----------------------------------------------------------------------------
// OBJ CONVERSION
// -----------------------------------------------------------------------------
namespace yocto::sceneio_detail {

// Loads an OBJ
scene_data load_obj_scene(const string& filename, bool noparallel) {
  // load obj
  auto obj = load_obj(filename, false, true);

  // scene
  auto scene = scene_data{};

  // convert cameras
  scene.cameras.reserve(obj.cameras.size());
  for (auto& ocamera : obj.cameras) {
    auto& camera        = scene.cameras.emplace_back();
    camera.frame        = to_math(ocamera.frame);
    camera.orthographic = ocamera.ortho;
    camera.film         = ocamera.film;
    camera.aspect       = ocamera.aspect;
    camera.focus        = ocamera.focus;
    camera.lens         = ocamera.lens;
    camera.aperture     = ocamera.aperture;
  }

  // convert between roughness and exponent
  auto exponent_to_roughness = [](float exponent) {
    if (exponent >= 1000) return 0.0f;
    auto roughness = exponent;
    roughness      = pow(2 / (roughness + 2), 1 / 4.0f);
    if (roughness < 0.01f) roughness = 0;
    if (roughness > 0.99f) roughness = 1;
    return roughness;
  };

  // handler for textures
  auto texture_paths = vector<string>{};
  for (auto& otexture : obj.textures) {
    scene.textures.emplace_back();
    texture_paths.emplace_back(otexture.path);
  }

  // handler for materials
  scene.materials.reserve(obj.materials.size());
  for (auto& omaterial : obj.materials) {
    auto& material        = scene.materials.emplace_back();
    material.type         = material_type::gltfpbr;
    material.emission     = to_math(omaterial.emission);
    material.emission_tex = omaterial.emission_tex;
    if (max(to_math(omaterial.transmission)) > 0.1f) {
      material.type      = material_type::transparent;
      material.color     = to_math(omaterial.transmission);
      material.color_tex = omaterial.transmission_tex;
    } else if (max(to_math(omaterial.specular)) > 0.2f) {
      material.type      = material_type::reflective;
      material.color     = to_math(omaterial.specular);
      material.color_tex = omaterial.specular_tex;
    } else if (max(to_math(omaterial.specular)) > 0) {
      material.type      = material_type::glossy;
      material.color     = to_math(omaterial.diffuse);
      material.color_tex = omaterial.diffuse_tex;
    } else {
      material.type      = material_type::matte;
      material.color     = to_math(omaterial.diffuse);
      material.color_tex = omaterial.diffuse_tex;
    }
    material.roughness  = exponent_to_roughness(omaterial.exponent);
    material.ior        = omaterial.ior;
    material.metallic   = 0;
    material.opacity    = omaterial.opacity;
    material.normal_tex = omaterial.normal_tex;
  }

  // convert shapes
  scene.shapes.reserve(obj.shapes.size());
  scene.instances.reserve(obj.shapes.size());
  for (auto& oshape : obj.shapes) {
    if (oshape.elements.empty()) continue;
    auto& shape       = scene.shapes.emplace_back();
    auto& instance    = scene.instances.emplace_back();
    instance.shape    = (int)scene.shapes.size() - 1;
    instance.material = oshape.elements.front().material;
    get_positions(oshape, (vector<array<float, 3>>&)shape.positions);
    get_normals(oshape, (vector<array<float, 3>>&)shape.normals);
    get_texcoords(oshape, (vector<array<float, 2>>&)shape.texcoords, true);
    get_faces(oshape, instance.material,
        (vector<array<int, 3>>&)shape.triangles,
        (vector<array<int, 4>>&)shape.quads);
    get_lines(oshape, instance.material, (vector<array<int, 2>>&)shape.lines);
    get_points(oshape, instance.material, shape.points);
  }

  // convert environments
  scene.environments.reserve(obj.environments.size());
  for (auto& oenvironment : obj.environments) {
    auto& environment        = scene.environments.emplace_back();
    environment.frame        = to_math(oenvironment.frame);
    environment.emission     = to_math(oenvironment.emission);
    environment.emission_tex = oenvironment.emission_tex;
  }

  // names
  scene.camera_names   = make_names(scene.cameras, {}, "camera");
  scene.texture_names  = make_names(scene.textures, {}, "texture");
  scene.material_names = make_names(scene.materials, {}, "material");
  scene.shape_names    = make_names(scene.shapes, {}, "shape");
  scene.subdiv_names   = make_names(scene.subdivs, {}, "subdiv");
  scene.instance_names = make_names(scene.instances, {}, "instance");

  // dirname
  auto dirname = path_dirname(filename);

  try {
    // load textures
    parallel_zip(texture_paths, scene.textures, noparallel,
        [&](auto&& path, auto&& texture) {
          texture = load_texture(path_join(dirname, path));
        });
  } catch (std::exception& except) {
    throw io_error(
        "cannot load " + filename + " since " + string(except.what()));
  }

  // fix scene
  add_missing_camera(scene);
  add_missing_radius(scene);

  // done
  return scene;
}

void save_obj_scene(
    const string& filename, const scene_data& scene, bool noparallel) {
  // build obj
  auto obj = obj_model{};

  // convert cameras
  for (auto& camera : scene.cameras) {
    auto& ocamera    = obj.cameras.emplace_back();
    ocamera.name     = get_camera_name(scene, camera);
    ocamera.frame    = to_array(camera.frame);
    ocamera.ortho    = camera.orthographic;
    ocamera.film     = camera.film;
    ocamera.aspect   = camera.aspect;
    ocamera.focus    = camera.focus;
    ocamera.lens     = camera.lens;
    ocamera.aperture = camera.aperture;
  }

  // helper
  auto roughness_to_exponent = [](float roughness) -> float {
    if (roughness < 0.01f) return 10000;
    if (roughness > 0.99f) return 10;
    return 2 / pow(roughness, 4.0f) - 2;
  };

  // convert textures
  for (auto& texture : scene.textures) {
    auto& otexture = obj.textures.emplace_back();
    otexture.path  = "textures/" + get_texture_name(scene, texture) +
                    (!texture.pixelsf.empty() ? ".hdr"s : ".png"s);
  }

  // convert materials
  for (auto& material : scene.materials) {
    auto& omaterial        = obj.materials.emplace_back();
    omaterial.name         = get_material_name(scene, material);
    omaterial.illum        = 2;
    omaterial.emission     = to_array(material.emission);
    omaterial.diffuse      = to_array(material.color);
    omaterial.specular     = {0, 0, 0};
    omaterial.exponent     = roughness_to_exponent(material.roughness);
    omaterial.opacity      = material.opacity;
    omaterial.emission_tex = material.emission_tex;
    omaterial.diffuse_tex  = material.color_tex;
    omaterial.normal_tex   = material.normal_tex;
  }

  // convert objects
  for (auto& instance : scene.instances) {
    auto& shape     = scene.shapes[(std::size_t)instance.shape];
    auto  positions = shape.positions, normals = shape.normals;
    for (auto& p : positions) p = transform_point(instance.frame, p);
    for (auto& n : normals) n = transform_normal(instance.frame, n);
    auto& oshape = obj.shapes.emplace_back();
    oshape.name  = get_shape_name(scene, shape);
    add_positions(oshape, (const vector<array<float, 3>>&)positions);
    add_normals(oshape, (const vector<array<float, 3>>&)normals);
    add_texcoords(
        oshape, (const vector<array<float, 2>>&)shape.texcoords, true);
    add_triangles(oshape, (const vector<array<int, 3>>&)shape.triangles,
        instance.material, !shape.normals.empty(), !shape.texcoords.empty());
    add_quads(oshape, (const vector<array<int, 4>>&)shape.quads,
        instance.material, !shape.normals.empty(), !shape.texcoords.empty());
    add_lines(oshape, (const vector<array<int, 2>>&)shape.lines,
        instance.material, !shape.normals.empty(), !shape.texcoords.empty());
    add_points(oshape, shape.points, instance.material, !shape.normals.empty(),
        !shape.texcoords.empty());
  }

  // convert environments
  for (auto& environment : scene.environments) {
    auto& oenvironment        = obj.environments.emplace_back();
    oenvironment.name         = get_environment_name(scene, environment);
    oenvironment.frame        = to_array(environment.frame);
    oenvironment.emission     = to_array(environment.emission);
    oenvironment.emission_tex = environment.emission_tex;
  }

  // save obj
  save_obj(filename, obj);

  // dirname
  auto dirname = path_dirname(filename);

  try {
    // save textures
    parallel_foreach(scene.textures, noparallel, [&](auto& texture) {
      auto path = "textures/" + get_texture_name(scene, texture) +
                  (!texture.pixelsf.empty() ? ".hdr"s : ".png"s);
      return save_texture(path_join(dirname, path), texture);
    });
  } catch (std::exception& except) {
    throw io_error(
        "cannot save " + filename + " since " + string(except.what()));
  }
}

}  // namespace yocto::sceneio_detail

// -----------------------------------------------------------------------------
// IMPLEMENTATION OF PBRT
// -----------------------------------------------------------------------------
namespace yocto::sceneio_detail {

// load pbrt scenes
scene_data load_pbrt_scene(const string& filename, bool noparallel) {
  // load pbrt
  auto pbrt = load_pbrt(filename);

  // scene
  auto scene = scene_data{};

  // convert cameras
  for (auto& pcamera : pbrt.cameras) {
    auto& camera  = scene.cameras.emplace_back();
    camera.frame  = to_math(pcamera.frame);
    camera.aspect = pcamera.aspect;
    camera.film   = 0.036f;
    camera.lens   = pcamera.lens;
    camera.focus  = pcamera.focus;
  }

  // convert material
  auto texture_paths = vector<string>{};
  for (auto& ptexture : pbrt.textures) {
    scene.textures.emplace_back();
    texture_paths.push_back(ptexture.filename);
  }

  // material type map
  auto material_type_map = unordered_map<pbrt_mtype, material_type>{
      {pbrt_mtype::matte, material_type::matte},
      {pbrt_mtype::plastic, material_type::glossy},
      {pbrt_mtype::metal, material_type::reflective},
      {pbrt_mtype::glass, material_type::refractive},
      {pbrt_mtype::thinglass, material_type::transparent},
      {pbrt_mtype::subsurface, material_type::matte},
  };

  // convert material
  for (auto& pmaterial : pbrt.materials) {
    auto& material = scene.materials.emplace_back();
    material.type  = material_type_map.at(pmaterial.type);
    if (to_math(pmaterial.emission) != vec3f{0, 0, 0}) {
      material.type = material_type::matte;
    }
    material.emission  = to_math(pmaterial.emission);
    material.color     = to_math(pmaterial.color);
    material.ior       = pmaterial.ior;
    material.roughness = pmaterial.roughness;
    material.opacity   = pmaterial.opacity;
    material.color_tex = pmaterial.color_tex;
  }

  // convert shapes
  auto shapes_paths = vector<string>{};
  for (auto& pshape : pbrt.shapes) {
    auto& shape = scene.shapes.emplace_back();
    shapes_paths.emplace_back(pshape.filename_);
    shape.positions = (const vector<vec3f>&)pshape.positions;
    shape.normals   = (const vector<vec3f>&)pshape.normals;
    shape.texcoords = (const vector<vec2f>&)pshape.texcoords;
    shape.triangles = (const vector<vec3i>&)pshape.triangles;
    for (auto& uv : shape.texcoords) uv.y = 1 - uv.y;
    if (!pshape.instanced) {
      auto& instance    = scene.instances.emplace_back();
      instance.frame    = to_math(pshape.frame);
      instance.shape    = (int)scene.shapes.size() - 1;
      instance.material = pshape.material;
    } else {
      for (auto& frame : pshape.instances) {
        auto& instance    = scene.instances.emplace_back();
        instance.frame    = to_math(frame) * to_math(pshape.frame);
        instance.shape    = (int)scene.shapes.size() - 1;
        instance.material = pshape.material;
      }
    }
  }

  // convert environments
  for (auto& penvironment : pbrt.environments) {
    auto& environment        = scene.environments.emplace_back();
    environment.frame        = to_math(penvironment.frame);
    environment.emission     = to_math(penvironment.emission);
    environment.emission_tex = penvironment.emission_tex;
  }

  // lights
  for (auto& plight : pbrt.lights) {
    auto& shape = scene.shapes.emplace_back();
    shapes_paths.emplace_back();
    shape.triangles   = (const vector<vec3i>&)plight.area_triangles;
    shape.positions   = (const vector<vec3f>&)plight.area_positions;
    shape.normals     = (const vector<vec3f>&)plight.area_normals;
    auto& material    = scene.materials.emplace_back();
    material.emission = to_math(plight.area_emission);
    auto& instance    = scene.instances.emplace_back();
    instance.shape    = (int)scene.shapes.size() - 1;
    instance.material = (int)scene.materials.size() - 1;
    instance.frame    = to_math(plight.area_frame);
  }

  // dirname
  auto dirname = path_dirname(filename);

  try {
    // load shapes
    parallel_foreach(scene.shapes, noparallel, [&](auto& shape) {
      auto& path = shapes_paths[(std::size_t)(&shape - &scene.shapes.front())];
      if (path.empty()) return;
      shape = load_shape(path_join(dirname, path));
    });
    // load textures
    parallel_foreach(scene.textures, noparallel, [&](auto& texture) {
      auto& path =
          texture_paths[(std::size_t)(&texture - &scene.textures.front())];
      texture = load_texture(path_join(dirname, path));
    });
  } catch (std::exception& except) {
    throw io_error(
        "cannot load " + filename + " since " + string(except.what()));
  }

  // fix scene
  add_missing_camera(scene);
  add_missing_radius(scene);

  // done
  return scene;
}

// Save a pbrt scene
void save_pbrt_scene(
    const string& filename, const scene_data& scene, bool noparallel) {
  // save pbrt
  auto pbrt = pbrt_model{};

  // convert camera
  auto& camera       = scene.cameras.front();
  auto& pcamera      = pbrt.cameras.emplace_back();
  pcamera.frame      = to_array(camera.frame);
  pcamera.lens       = camera.lens;
  pcamera.aspect     = camera.aspect;
  pcamera.resolution = {1280, (int)(1280 / pcamera.aspect)};

  // convert textures
  for (auto& texture : scene.textures) {
    auto& ptexture    = pbrt.textures.emplace_back();
    ptexture.filename = "textures/" + get_texture_name(scene, texture) +
                        (!texture.pixelsf.empty() ? ".hdr" : ".png");
  }

  // material type map
  auto material_type_map = unordered_map<material_type, pbrt_mtype>{
      {material_type::matte, pbrt_mtype::matte},
      {material_type::glossy, pbrt_mtype::plastic},
      {material_type::reflective, pbrt_mtype::metal},
      {material_type::refractive, pbrt_mtype::glass},
      {material_type::transparent, pbrt_mtype::thinglass},
      {material_type::subsurface, pbrt_mtype::matte},
      {material_type::volumetric, pbrt_mtype::matte},
  };

  // convert materials
  for (auto& material : scene.materials) {
    auto& pmaterial     = pbrt.materials.emplace_back();
    pmaterial.name      = get_material_name(scene, material);
    pmaterial.type      = material_type_map.at(material.type);
    pmaterial.emission  = to_array(material.emission);
    pmaterial.color     = to_array(material.color);
    pmaterial.roughness = material.roughness;
    pmaterial.ior       = material.ior;
    pmaterial.opacity   = material.opacity;
    pmaterial.color_tex = material.color_tex;
  }

  // convert instances
  for (auto& instance : scene.instances) {
    auto& pshape     = pbrt.shapes.emplace_back();
    pshape.filename_ = get_shape_name(scene, instance.shape) + ".ply";
    pshape.frame     = to_array(instance.frame);
    pshape.frend     = to_array(instance.frame);
    pshape.material  = instance.material;
  }

  // convert environments
  for (auto& environment : scene.environments) {
    auto& penvironment        = pbrt.environments.emplace_back();
    penvironment.emission     = to_array(environment.emission);
    penvironment.emission_tex = environment.emission_tex;
  }

  // save pbrt
  save_pbrt(filename, pbrt);

  // dirname
  auto dirname = path_dirname(filename);

  try {
    // save shapes
    parallel_foreach(scene.shapes, noparallel, [&](auto& shape) {
      auto path = "shapes/" + get_shape_name(scene, shape) + ".ply";
      return save_shape(path_join(dirname, path), shape);
    });
    // save textures
    parallel_foreach(scene.textures, noparallel, [&](auto& texture) {
      auto path = "textures/" + get_texture_name(scene, texture) +
                  (!texture.pixelsf.empty() ? ".hdr"s : ".png"s);
      return save_texture(path_join(dirname, path), texture);
    });
  } catch (std::exception& except) {
    throw io_error(
        "cannot save " + filename + " since " + string(except.what()));
  }
}

}  // namespace yocto::sceneio_detail

// -----------------------------------------------------------------------------
// IMPLEMENTATION OF MITSUBA
// -----------------------------------------------------------------------------
namespace yocto::sceneio_detail {

// load mitsuba scenes
scene_data load_mitsuba_scene(const string& filename) {
  // not implemented
  throw io_error(
      "cannot load " + filename + " since format is not supported for reading");
}

// To xml helpers
static void xml_attribute(string& xml, const string& name, bool value) {
  xml += " " + name + "=\"" + (value ? string("true") : string("false")) + "\"";
}
static void xml_attribute(string& xml, const string& name, int value) {
  xml += " " + name + "=\"" + std::to_string(value) + "\"";
}
static void xml_attribute(string& xml, const string& name, float value) {
  xml += " " + name + "=\"" + std::to_string(value) + "\"";
}
static void xml_attribute(string& xml, const string& name, const char* value) {
  xml += " " + name + "=\"" + string(value) + "\"";
}
static void xml_attribute(
    string& xml, const string& name, const string& value) {
  xml += " " + name + "=\"" + value + "\"";
}
static void xml_attribute(string& xml, const string& name, vec3f value) {
  xml += " " + name + "=\"" + std::to_string(value.x) + " " +
         std::to_string(value.y) + " " + std::to_string(value.z) + "\"";
}
static void xml_attribute(
    string& xml, const string& name, const frame3f& value) {
  xml += " " + name + "=\"" + std::to_string(value.x.x) + " " +
         std::to_string(value.y.x) + " " + std::to_string(value.z.x) + " " +
         std::to_string(value.o.x) + " " + std::to_string(value.x.y) + " " +
         std::to_string(value.y.y) + " " + std::to_string(value.z.y) + " " +
         std::to_string(value.o.y) + " " + std::to_string(value.x.z) + " " +
         std::to_string(value.y.z) + " " + std::to_string(value.z.z) + " " +
         std::to_string(value.o.z) + " 0 0 0 1\"";
}
template <typename T, typename... Ts>
static void xml_attributes(
    string& xml, const string& name, const T& value, const Ts&... attributes) {
  xml_attribute(xml, name, value);
  if constexpr (sizeof...(attributes) != 0) xml_attributes(xml, attributes...);
}
template <typename... Ts>
static void xml_element(string& xml, const string& indent, const string& name,
    const Ts&... attributes) {
  xml += indent + "<" + name;
  xml_attributes(xml, attributes...);
  xml += "/>\n";
}
template <typename... Ts>
static void xml_begin(
    string& xml, string& indent, const string& name, const Ts&... attributes) {
  xml += indent + "<" + name;
  xml_attributes(xml, attributes...);
  xml += ">\n";
  indent += "  ";
}
static void xml_end(string& xml, string& indent, const string& name) {
  indent = indent.substr(0, indent.size() - 2);
  xml += indent + "</" + name + ">\n";
}
template <typename T>
static void xml_default(
    string& xml, const string& indent, const string& name, const T& value) {
  xml_element(xml, indent, "default", "name", name, "value", value);
}
template <typename T>
static void xml_property(string& xml, const string& indent, const string& type,
    const string& name, const T& value, const string& ref) {
  if (ref.empty()) {
    if (name.empty()) {
      xml_element(xml, indent, type, "value", value);
    } else {
      xml_element(xml, indent, type, "name", name, "value", value);
    }
  } else {
    xml_element(xml, indent, type, "name", name, "value", ref);
  }
}
static void xml_property(string& xml, const string& indent, const string& name,
    int value, const string& ref = "") {
  xml_property(xml, indent, "integer", name, value, ref);
}
static void xml_property(string& xml, const string& indent, const string& name,
    float value, const string& ref = "") {
  xml_property(xml, indent, "float", name, value, ref);
}
static void xml_property(string& xml, const string& indent, const string& name,
    bool value, const string& ref = "") {
  xml_property(xml, indent, "boolean", name, value, ref);
}
static void xml_property(string& xml, const string& indent, const string& name,
    const char* value, const string& ref = "") {
  xml_property(xml, indent, "string", name, value, ref);
}
static void xml_property(string& xml, const string& indent, const string& name,
    const string& value, const string& ref = "") {
  xml_property(xml, indent, "string", name, value, ref);
}
static void xml_property(string& xml, const string& indent, const string& name,
    const frame3f& value, const string& ref = "") {
  xml_property(xml, indent, "matrix", name, value, ref);
}
static void xml_property(string& xml, const string& indent, const string& name,
    vec3f value, const string& ref = "") {
  xml_property(xml, indent, "rgb", name, value, ref);
}

// Save a mitsuba scene
void save_mitsuba_scene(
    const string& filename, const scene_data& scene, bool noparallel) {
  // write xml directly
  auto xml = string{};

  // begin
  auto indent = string{};
  xml_begin(xml, indent, "scene", "version", "3.0.0");

  // defaults
  xml_default(xml, indent, "integrator", "path");
  xml_default(xml, indent, "spp", 64);
  xml_default(xml, indent, "resx", 1440);
  xml_default(xml, indent, "resy", 720);
  xml_default(xml, indent, "pixel_format", "rgb");
  xml_default(xml, indent, "max_depth", 8);
  xml_default(xml, indent, "rr_depth", 64);

  // integrator
  xml_begin(xml, indent, "integrator", "type", "$integrator");
  xml_property(xml, indent, "max_depth", 0, "$max_depth");
  xml_property(xml, indent, "rr_depth", 0, "$rr_depth");
  xml_property(xml, indent, "hide_emitters", false);
  xml_end(xml, indent, "integrator");

  // film
  xml_begin(xml, indent, "film", "type", "hdrfilm", "id", "film");
  xml_property(xml, indent, "width", 0, "$resx");
  xml_property(xml, indent, "height", 0, "$resy");
  xml_element(xml, indent, "rfilter", "type", "box");
  xml_property(xml, indent, "pixel_format", "", "$pixel_format");
  xml_end(xml, indent, "film");

  // sampler
  xml_begin(xml, indent, "sampler", "type", "independent", "id", "sampler");
  xml_property(xml, indent, "sample_count", 0, "$spp");
  xml_end(xml, indent, "sampler");

  // camera
  auto& camera = scene.cameras.at(0);
  xml_begin(xml, indent, "sensor", "type", "perspective");
  xml_property(xml, indent, "fov_axis", "smaller");
  xml_property(xml, indent, "fov", 20.0f);
  xml_begin(xml, indent, "transform", "name", "to_world");
  xml_element(xml, indent, "lookat", "origin", camera.frame.o, "target",
      camera.frame.o - camera.frame.z, "up", vec3f{0, 1, 0});
  xml_end(xml, indent, "transform");
  xml_element(xml, indent, "ref", "id", "sampler");
  xml_element(xml, indent, "ref", "id", "film");
  xml_end(xml, indent, "sensor");

  // textures
  auto tid = 0;
  for (auto& texture : scene.textures) {
    if (texture.pixelsf.empty()) {
      xml_begin(xml, indent, "texture", "type", "bitmap", "id",
          "texture" + std::to_string(tid));
      xml_property(xml, indent, "filename",
          "textures/" + get_texture_name(scene, texture) +
              (texture.pixelsf.empty() ? ".png" : ".hdr"));
      xml_end(xml, indent, "texture");
    }
    tid += 1;
  }

  // environments
  for (auto& environment : scene.environments) {
    if (environment.emission_tex != invalidid) {
      auto& texture = scene.textures.at((std::size_t)environment.emission_tex);
      xml_begin(xml, indent, "emitter", "type", "envmap");
      xml_property(xml, indent, "scale", mean(environment.emission));
      xml_property(xml, indent, "filename",
          "textures/" + get_texture_name(scene, texture) + ".hdr");
      xml_end(xml, indent, "emitter");
    } else {
      xml_begin(xml, indent, "emitter", "type", "constant");
      xml_property(xml, indent, "rgb", "radiance", environment.emission, "");
      xml_end(xml, indent, "emitter");
    }
  }

  // property or texture
  auto xml_property_or_texture = [](string& xml, const string& indent,
                                     const string& name, auto value,
                                     int texture) {
    if (texture == invalidid) {
      xml_property(xml, indent, "rgb", name, value, "");
    } else {
      xml_element(xml, indent, "ref", "id", "texture" + std::to_string(texture),
          "name", name);
    }
  };

  // materials
  auto mid = 0;
  for (auto& material : scene.materials) {
    // xml_begin(xml, indent, "bsdf", "type", "twosided", "id",
    //     "material" + std::to_string(mid));
    switch (material.type) {
      case material_type::matte: {
        xml_begin(xml, indent, "bsdf", "type", "diffuse", "id",
            "material" + std::to_string(mid));
        xml_property_or_texture(
            xml, indent, "reflectance", material.color, material.color_tex);
        xml_end(xml, indent, "bsdf");
      } break;
      case material_type::reflective: {
        xml_begin(xml, indent, "bsdf", "type",
            material.roughness < 0.03f ? "conductor" : "roughconductor", "id",
            "material" + std::to_string(mid));
        xml_property_or_texture(
            xml, indent, "eta", reflectivity_to_eta(material.color), invalidid);
        xml_property_or_texture(xml, indent, "k", vec3f{0, 0, 0}, invalidid);
        if (material.roughness >= 0.03f) {
          xml_property(
              xml, indent, "alpha", material.roughness * material.roughness);
        }
        xml_end(xml, indent, "bsdf");
      } break;
      case material_type::glossy: {
        xml_begin(xml, indent, "bsdf", "type",
            material.roughness < 0.03f ? "plastic" : "roughplastic", "id",
            "material" + std::to_string(mid));
        xml_property_or_texture(xml, indent, "diffuse_reflectance",
            material.color, material.color_tex);
        if (material.roughness >= 0.03f) {
          xml_property(
              xml, indent, "alpha", material.roughness * material.roughness);
        }
        xml_end(xml, indent, "bsdf");
      } break;
      case material_type::transparent: {
        xml_begin(xml, indent, "bsdf", "type",
            material.roughness < 0.03f ? "conductor" : "roughconductor", "id",
            "material" + std::to_string(mid));
        xml_property_or_texture(
            xml, indent, "eta", reflectivity_to_eta(material.color), invalidid);
        xml_property_or_texture(xml, indent, "k", vec3f{0, 0, 0}, invalidid);
        if (material.roughness >= 0.03f) {
          xml_property_or_texture(
              xml, indent, "alpha", material.roughness, invalidid);
        }
        xml_end(xml, indent, "bsdf");
      } break;
      case material_type::volumetric:
      case material_type::subsurface:
      case material_type::refractive: {
        xml_begin(xml, indent, "bsdf", "type",
            material.roughness < 0.03f ? "dielectric" : "roughdielectric", "id",
            "material" + std::to_string(mid));
        xml_property(xml, indent, "int_ior", 1.5f);
        if (material.roughness >= 0.03f) {
          xml_property_or_texture(
              xml, indent, "alpha", material.roughness, invalidid);
        }
        xml_end(xml, indent, "bsdf");
        if (material.color != vec3f{1, 1, 1}) {
          xml_begin(xml, indent, "medium", "type", "homogeneous", "id",
              "medium" + std::to_string(mid));
          xml_property(xml, indent, "albedo", material.scattering);
          auto density = -log(clamp(material.color, 0.0001f, 1.0f)) /
                         material.trdepth;
          xml_property(xml, indent, "sigma_t", mean(density));
          xml_end(xml, indent, "medium");
        }
      } break;
      case material_type::gltfpbr: {
        xml_begin(xml, indent, "bsdf", "type", "diffuse", "id",
            "material" + std::to_string(mid));
        xml_property_or_texture(
            xml, indent, "reflectance", material.color, material.color_tex);
        xml_end(xml, indent, "bsdf");
      } break;
    }
    // todo
    // xml_end(xml, indent, "bsdf");
    mid += 1;
  }

  // flattened instances
  for (auto& instance : scene.instances) {
    auto& shape    = scene.shapes[(std::size_t)instance.shape];
    auto& material = scene.materials[(std::size_t)instance.material];
    xml_begin(xml, indent, "shape", "type", "ply");
    xml_property(xml, indent, "filename",
        "shapes/" + get_shape_name(scene, shape) + ".ply");
    if (instance.frame != frame3f{}) {
      xml_begin(xml, indent, "transform", "name", "to_world");
      xml_property(xml, indent, "", instance.frame);
      xml_end(xml, indent, "transform");
    }
    if (material.emission != vec3f{0, 0, 0}) {
      xml_property(xml, indent, "flip_normals", true);
      xml_begin(xml, indent, "emitter", "type", "area");
      xml_property(xml, indent, "rgb", "radiance", material.emission, "");
      xml_end(xml, indent, "emitter");
    }
    xml_element(xml, indent, "ref", "id",
        "material" + std::to_string(instance.material));
    if (material.type == material_type::refractive &&
        material.color != vec3f{1, 1, 1}) {
      xml_element(xml, indent, "ref", "name", "interior", "id",
          "medium" + std::to_string(instance.material));
    }
    xml_end(xml, indent, "shape");
  }

  // close
  xml_end(xml, indent, "scene");

  // save xml
  save_text(filename, xml);

  // dirname
  auto dirname = path_dirname(filename);

  auto triangulate = [](const shape_data& shape) -> shape_data {
    if (shape.quads.empty()) return shape;
    auto tshape      = shape;
    tshape.triangles = quads_to_triangles(shape.quads);
    tshape.quads.clear();
    return tshape;
  };

  try {
    // save shapes
    parallel_foreach(scene.shapes, noparallel, [&](auto& shape) {
      auto path = "shapes/" + get_shape_name(scene, shape) + ".ply";
      return save_shape(path_join(dirname, path), triangulate(shape));
    });
    // save textures
    parallel_foreach(scene.textures, noparallel, [&](auto& texture) {
      auto path = "textures/" + get_texture_name(scene, texture) +
                  (!texture.pixelsf.empty() ? ".hdr"s : ".png"s);
      return save_texture(path_join(dirname, path), texture);
    });
  } catch (std::exception& except) {
    throw io_error(
        "cannot save " + filename + " since " + string(except.what()));
  }
}

}  // namespace yocto::sceneio_detail
