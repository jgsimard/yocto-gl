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

#include "yocto_sceneio_json.h"

namespace yocto::sceneio_detail {

// Load/save JSON while retaining ownership of yyjson's document storage.
static json_document load_json(const string& filename) {
  auto text = load_text(filename);
  auto doc  = yyjson_read(text.data(), text.size(), YYJSON_READ_ALLOW_BOM);
  if (!doc) throw io_error("cannot parse " + filename);
  return {doc, yyjson_doc_free};
}
static void save_json(const string& filename, yyjson_mut_doc* doc) {
  auto size   = size_t{0};
  auto buffer = unique_ptr<char, decltype(&std::free)>{
      yyjson_mut_write(doc,
          YYJSON_WRITE_PRETTY_TWO_SPACES | YYJSON_WRITE_INF_AND_NAN_AS_NULL,
          &size),
      std::free};
  if (!buffer) throw io_error("cannot write " + filename);
  save_text(filename, string{buffer.get(), size});
}

// Load a scene in the builtin JSON format.
scene_data load_json_scene(const string& filename, bool noparallel) {
  // open file
  auto document = load_json(filename);
  auto json     = yyjson_doc_get_root(document.get());

  // Only accept the current array-based scene format.
  auto version_node = json_find(json_find(json, "asset"), "version");
  if (!yyjson_equals_str(version_node, "4.2") &&
      !yyjson_equals_str(version_node, "5.0"))
    throw io_error("unsupported format version " + filename);

  // parse json value
  auto get_opt = [](json_value json, const string& key, auto& value) {
    read_json_opt(json, key, value);
  };

  // filenames
  auto shape_filenames   = vector<string>{};
  auto texture_filenames = vector<string>{};
  auto subdiv_filenames  = vector<string>{};

  // scene
  auto scene = scene_data{};

  // parsing values
  try {
    if (json_find(json, "asset")) {
      auto element = json_find(json, "asset");
      get_opt(element, "copyright", scene.copyright);
    }
    if (json_find(json, "cameras")) {
      auto group = json_find(json, "cameras");
      scene.cameras.reserve(json_size(group));
      scene.camera_names.reserve(json_size(group));
      for (auto element : json_values(group)) {
        auto& camera = scene.cameras.emplace_back();
        auto& name   = scene.camera_names.emplace_back();
        get_opt(element, "name", name);
        get_opt(element, "frame", camera.frame);
        get_opt(element, "orthographic", camera.orthographic);
        get_opt(element, "lens", camera.lens);
        get_opt(element, "aspect", camera.aspect);
        get_opt(element, "film", camera.film);
        get_opt(element, "focus", camera.focus);
        get_opt(element, "aperture", camera.aperture);
        if (json_find(element, "lookat")) {
          get_opt(element, "lookat", (mat3f&)camera.frame);
          camera.focus = length(camera.frame.x - camera.frame.y);
          camera.frame = lookat_frame(
              camera.frame.x, camera.frame.y, camera.frame.z);
        }
      }
    }
    if (json_find(json, "textures")) {
      auto group = json_find(json, "textures");
      scene.textures.reserve(json_size(group));
      scene.texture_names.reserve(json_size(group));
      texture_filenames.reserve(json_size(group));
      for (auto element : json_values(group)) {
        [[maybe_unused]] auto& texture = scene.textures.emplace_back();
        auto&                  name    = scene.texture_names.emplace_back();
        auto&                  uri     = texture_filenames.emplace_back();
        get_opt(element, "name", name);
        get_opt(element, "uri", uri);
      }
    }
    if (json_find(json, "materials")) {
      auto group = json_find(json, "materials");
      scene.materials.reserve(json_size(group));
      scene.material_names.reserve(json_size(group));
      for (auto element : json_values(json_find(json, "materials"))) {
        auto& material = scene.materials.emplace_back();
        auto& name     = scene.material_names.emplace_back();
        get_opt(element, "name", name);
        get_opt(element, "type", material.type);
        get_opt(element, "emission", material.emission);
        get_opt(element, "color", material.color);
        get_opt(element, "metallic", material.metallic);
        get_opt(element, "roughness", material.roughness);
        get_opt(element, "ior", material.ior);
        get_opt(element, "trdepth", material.trdepth);
        get_opt(element, "scattering", material.scattering);
        get_opt(element, "scanisotropy", material.scanisotropy);
        get_opt(element, "opacity", material.opacity);
        get_opt(element, "emission_tex", material.emission_tex);
        get_opt(element, "color_tex", material.color_tex);
        get_opt(element, "roughness_tex", material.roughness_tex);
        get_opt(element, "scattering_tex", material.scattering_tex);
        get_opt(element, "normal_tex", material.normal_tex);
      }
    }
    if (json_find(json, "shapes")) {
      auto group = json_find(json, "shapes");
      scene.shapes.reserve(json_size(group));
      scene.shape_names.reserve(json_size(group));
      shape_filenames.reserve(json_size(group));
      for (auto element : json_values(group)) {
        [[maybe_unused]] auto& shape = scene.shapes.emplace_back();
        auto&                  name  = scene.shape_names.emplace_back();
        auto&                  uri   = shape_filenames.emplace_back();
        get_opt(element, "name", name);
        get_opt(element, "uri", uri);
      }
    }
    if (json_find(json, "subdivs")) {
      auto group = json_find(json, "subdivs");
      scene.subdivs.reserve(json_size(group));
      scene.subdiv_names.reserve(json_size(group));
      subdiv_filenames.reserve(json_size(group));
      for (auto element : json_values(group)) {
        auto& subdiv = scene.subdivs.emplace_back();
        auto& name   = scene.subdiv_names.emplace_back();
        auto& uri    = subdiv_filenames.emplace_back();
        get_opt(element, "name", name);
        get_opt(element, "uri", uri);
        get_opt(element, "shape", subdiv.shape);
        get_opt(element, "subdivisions", subdiv.subdivisions);
        get_opt(element, "catmullclark", subdiv.catmullclark);
        get_opt(element, "smooth", subdiv.smooth);
        get_opt(element, "displacement", subdiv.displacement);
        get_opt(element, "displacement_tex", subdiv.displacement_tex);
      }
    }
    if (json_find(json, "instances")) {
      auto group = json_find(json, "instances");
      scene.instances.reserve(json_size(group));
      scene.instance_names.reserve(json_size(group));
      for (auto element : json_values(group)) {
        auto& instance = scene.instances.emplace_back();
        auto& name     = scene.instance_names.emplace_back();
        get_opt(element, "name", name);
        get_opt(element, "frame", instance.frame);
        get_opt(element, "shape", instance.shape);
        get_opt(element, "material", instance.material);
        if (json_find(element, "lookat")) {
          get_opt(element, "lookat", (mat3f&)instance.frame);
          instance.frame = lookat_frame(
              instance.frame.x, instance.frame.y, instance.frame.z, true);
        }
      }
    }
    if (json_find(json, "environments")) {
      auto group = json_find(json, "environments");
      scene.instances.reserve(json_size(group));
      scene.instance_names.reserve(json_size(group));
      for (auto element : json_values(group)) {
        auto& environment = scene.environments.emplace_back();
        auto& name        = scene.environment_names.emplace_back();
        get_opt(element, "name", name);
        get_opt(element, "frame", environment.frame);
        get_opt(element, "emission", environment.emission);
        get_opt(element, "emission_tex", environment.emission_tex);
        if (json_find(element, "lookat")) {
          get_opt(element, "lookat", (mat3f&)environment.frame);
          environment.frame = lookat_frame(environment.frame.x,
              environment.frame.y, environment.frame.z, true);
        }
      }
    }
  } catch (...) {
    throw io_error("cannot parse " + filename);
  }

  // prepare data
  auto dirname = path_dirname(filename);

  // load resources
  try {
    // load shapes
    parallel_zip(shape_filenames, scene.shapes, noparallel,
        [&](auto&& filename, auto&& shape) {
          shape = load_shape(path_join(dirname, filename));
        });
    // load subdivs
    parallel_zip(subdiv_filenames, scene.subdivs, noparallel,
        [&](auto&& filename, auto&& subdiv) {
          subdiv = load_subdiv(path_join(dirname, filename));
        });
    // load textures
    parallel_zip(texture_filenames, scene.textures, noparallel,
        [&](auto&& filename, auto&& texture) {
          texture = load_texture(path_join(dirname, filename));
        });
  } catch (std::exception& except) {
    throw io_error(
        "cannot load " + filename + " since " + string(except.what()));
  }

  // fix scene
  add_missing_camera(scene);
  add_missing_radius(scene);
  trim_memory(scene);

  // done
  return scene;
}

// Save a scene in the builtin JSON format.
void save_json_scene(
    const string& filename, const scene_data& scene, bool noparallel) {
  auto document = json_write_document{
      yyjson_mut_doc_new(nullptr), yyjson_mut_doc_free};
  if (!document) throw std::bad_alloc{};
  auto doc        = document.get();
  auto add_object = [doc](yyjson_mut_val* json, const string& name) {
    auto item = yyjson_mut_obj(doc);
    json_add(doc, json, name, item);
    return item;
  };
  auto add_array = [doc](yyjson_mut_val* json, const string& name) {
    auto item = yyjson_mut_arr(doc);
    json_add(doc, json, name, item);
    return item;
  };
  auto append_object = [doc](yyjson_mut_val* json) {
    auto item = yyjson_mut_obj(doc);
    if (!item || !yyjson_mut_arr_append(json, item)) throw std::bad_alloc{};
    return item;
  };
  auto set_val = [doc](yyjson_mut_val* json, const string& name,
                     const auto& value, const auto& def) {
    if (value == def) return;
    json_add(doc, json, name, write_json_value(doc, value));
  };
  auto set_ref = [doc](yyjson_mut_val* json, const string& name, int value) {
    if (value < 0) return;
    json_add(doc, json, name, write_json_value(doc, value));
  };

  // names
  auto get_name = [](const vector<string>& names, size_t idx) -> string {
    return (idx < names.size()) ? names[idx] : "";
  };
  auto get_filename = [](const vector<string>& names, size_t idx,
                          const string& basename,
                          const string& extension) -> string {
    if (idx < names.size()) {
      return basename + "s/" + names[idx] + extension;
    } else {
      return basename + "s/" + basename + std::to_string(idx) + extension;
    }
  };

  // filenames
  auto shape_filenames   = vector<string>(scene.shapes.size());
  auto texture_filenames = vector<string>(scene.textures.size());
  auto subdiv_filenames  = vector<string>(scene.subdivs.size());
  for (auto idx : range(shape_filenames.size())) {
    shape_filenames[idx] = get_filename(
        scene.shape_names, idx, "shape", ".ply");
  }
  for (auto idx : range(texture_filenames.size())) {
    texture_filenames[idx] = get_filename(scene.texture_names, idx, "texture",
        (scene.textures[idx].pixelsf.empty() ? ".png" : ".hdr"));
  }
  for (auto idx : range(subdiv_filenames.size())) {
    subdiv_filenames[idx] = get_filename(
        scene.subdiv_names, idx, "subdiv", ".obj");
  }

  // save json file
  auto json = yyjson_mut_obj(doc);
  if (!json) throw std::bad_alloc{};
  yyjson_mut_doc_set_root(doc, json);

  // asset
  {
    auto element = add_object(json, "asset");
    set_val(element, "copyright", scene.copyright, "");
    set_val(element, "generator",
        "Yocto/GL - https://github.com/xelatihy/yocto-gl"s, ""s);
    set_val(element, "version", "4.2"s, ""s);
  }

  if (!scene.cameras.empty()) {
    auto default_ = camera_data{};
    auto group    = add_array(json, "cameras");
    for (auto&& [idx, camera] : enumerate(scene.cameras)) {
      auto element = append_object(group);
      set_val(element, "name", get_name(scene.camera_names, idx), "");
      set_val(element, "frame", camera.frame, default_.frame);
      set_val(
          element, "orthographic", camera.orthographic, default_.orthographic);
      set_val(element, "lens", camera.lens, default_.lens);
      set_val(element, "aspect", camera.aspect, default_.aspect);
      set_val(element, "film", camera.film, default_.film);
      set_val(element, "focus", camera.focus, default_.focus);
      set_val(element, "aperture", camera.aperture, default_.aperture);
    }
  }

  if (!scene.textures.empty()) {
    auto group = add_array(json, "textures");
    for (auto&& [idx, texture] : enumerate(scene.textures)) {
      auto element = append_object(group);
      set_val(element, "name", get_name(scene.texture_names, idx), "");
      set_val(element, "uri", texture_filenames[idx], ""s);
    }
  }

  if (!scene.materials.empty()) {
    auto default_ = material_data{};
    auto group    = add_array(json, "materials");
    for (auto&& [idx, material] : enumerate(scene.materials)) {
      auto element = append_object(group);
      set_val(element, "name", get_name(scene.material_names, idx), "");
      set_val(element, "type", material.type, default_.type);
      set_val(element, "emission", material.emission, default_.emission);
      set_val(element, "color", material.color, default_.color);
      set_val(element, "metallic", material.metallic, default_.metallic);
      set_val(element, "roughness", material.roughness, default_.roughness);
      set_val(element, "ior", material.ior, default_.ior);
      set_val(element, "trdepth", material.trdepth, default_.trdepth);
      set_val(element, "scattering", material.scattering, default_.scattering);
      set_val(element, "scanisotropy", material.scanisotropy,
          default_.scanisotropy);
      set_val(element, "opacity", material.opacity, default_.opacity);
      set_val(element, "emission_tex", material.emission_tex,
          default_.emission_tex);
      set_val(element, "color_tex", material.color_tex, default_.color_tex);
      set_val(element, "roughness_tex", material.roughness_tex,
          default_.roughness_tex);
      set_val(element, "scattering_tex", material.scattering_tex,
          default_.scattering_tex);
      set_val(element, "normal_tex", material.normal_tex, default_.normal_tex);
    }
  }

  if (!scene.shapes.empty()) {
    auto group = add_array(json, "shapes");
    for (auto&& [idx, shape] : enumerate(scene.shapes)) {
      auto element = append_object(group);
      set_val(element, "name", get_name(scene.shape_names, idx), "");
      set_val(element, "uri", shape_filenames[idx], "");
    }
  }

  if (!scene.subdivs.empty()) {
    auto default_ = subdiv_data{};
    auto group    = add_array(json, "subdivs");
    for (auto&& [idx, subdiv] : enumerate(scene.subdivs)) {
      auto element = append_object(group);
      set_val(element, "name", get_name(scene.subdiv_names, idx), "");
      set_ref(element, "shape", subdiv.shape);
      set_val(element, "uri", subdiv_filenames[idx], "");
      set_val(
          element, "subdivisions", subdiv.subdivisions, default_.subdivisions);
      set_val(
          element, "catmullclark", subdiv.catmullclark, default_.catmullclark);
      set_val(element, "smooth", subdiv.smooth, default_.smooth);
      set_val(
          element, "displacement", subdiv.displacement, default_.displacement);
      set_val(element, "displacement_tex",
          get_texture_name(scene, subdiv.displacement_tex), "");
    }
  }

  if (!scene.instances.empty()) {
    auto default_ = instance_data{};
    auto group    = add_array(json, "instances");
    for (auto&& [idx, instance] : enumerate(scene.instances)) {
      auto element = append_object(group);
      set_val(element, "name", get_name(scene.instance_names, idx), "");
      set_val(element, "frame", instance.frame, default_.frame);
      set_val(element, "shape", instance.shape, default_.shape);
      set_val(element, "material", instance.material, default_.material);
    }
  }

  if (!scene.environments.empty()) {
    auto default_ = environment_data{};
    auto group    = add_array(json, "environments");
    for (auto&& [idx, environment] : enumerate(scene.environments)) {
      auto element = append_object(group);
      set_val(element, "name", get_name(scene.environment_names, idx), "");
      set_val(element, "frame", environment.frame, default_.frame);
      set_val(element, "emission", environment.emission, default_.emission);
      set_val(element, "emission_tex", environment.emission_tex,
          default_.emission_tex);
    }
  }

  // save json
  save_json(filename, doc);

  // prepare data
  auto dirname = path_dirname(filename);

  // dirname
  try {
    // save shapes
    parallel_zip(shape_filenames, scene.shapes, noparallel,
        [&](auto&& filename, auto&& shape) {
          return save_shape(path_join(dirname, filename), shape);
        });
    // save subdivs
    parallel_zip(subdiv_filenames, scene.subdivs, noparallel,
        [&](auto&& filename, auto&& subdiv) {
          return save_subdiv(path_join(dirname, filename), subdiv);
        });
    // save textures
    parallel_zip(texture_filenames, scene.textures, noparallel,
        [&](auto&& filename, auto&& texture) {
          return save_texture(path_join(dirname, filename), texture);
        });
  } catch (std::exception& except) {
    throw io_error(
        "cannot save " + filename + " since " + string(except.what()));
  }
}

}  // namespace yocto::sceneio_detail
