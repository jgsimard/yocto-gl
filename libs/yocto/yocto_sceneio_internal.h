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

// Private scene I/O helpers; not part of the public header/module interface.
#ifndef YOCTO_SCENEIO_INTERNAL_H
#define YOCTO_SCENEIO_INTERNAL_H

import std.compat;
import yocto;

namespace yocto {
void add_missing_camera(scene_data& scene);
void add_missing_material(scene_data& scene);
void add_missing_lights(scene_data& scene);
}  // namespace yocto

namespace yocto::sceneio_detail {

using std::unique_ptr;
using namespace std::string_literals;

// Load/save a scene in the builtin JSON format.
scene_data load_json_scene(const string& filename, bool noparallel);
void       save_json_scene(
          const string& filename, const scene_data& scene, bool noparallel);

// Load/save a scene from/to OBJ.
scene_data load_obj_scene(const string& filename, bool noparallel);
void       save_obj_scene(
          const string& filename, const scene_data& scene, bool noparallel);

// Load/save a scene from/to PLY. Loads/saves only one mesh with no other
// data.
scene_data load_ply_scene(const string& filename, bool noparallel);
void       save_ply_scene(
          const string& filename, const scene_data& scene, bool noparallel);

// Load/save a scene from/to STL. Loads/saves only one mesh with no other
// data.
scene_data load_stl_scene(const string& filename, bool noparallel);
void       save_stl_scene(
          const string& filename, const scene_data& scene, bool noparallel);

// Load/save a scene from/to glTF.
scene_data load_gltf_scene(const string& filename, bool noparallel);
void       save_gltf_scene(
          const string& filename, const scene_data& scene, bool noparallel);

// Load/save a scene from/to pbrt. This is not robust at all and only
// works on scene that have been previously adapted since the two renderers
// are too different to match.
scene_data load_pbrt_scene(const string& filename, bool noparallel);
void       save_pbrt_scene(
          const string& filename, const scene_data& scene, bool noparallel);

// Load/save a scene from/to mitsuba. This is not robust at all and only
// works on scene that have been previously adapted since the two renderers
// are too different to match. For now, only saving is allowed.
scene_data load_mitsuba_scene(const string& filename, bool noparallel);
void       save_mitsuba_scene(
          const string& filename, const scene_data& scene, bool noparallel);

// Simple parallel for used since our target platforms do not yet support
// parallel algorithms. `Func` takes the integer index.
template <typename T, typename Func>
inline void parallel_for(T num, bool noparallel, Func&& func) {
  if (noparallel) {
    for (auto idx : range(num)) {
      func(idx);
    }
  } else {
    auto              futures  = vector<std::future<void>>{};
    auto              nthreads = std::thread::hardware_concurrency();
    std::atomic<T>    next_idx(0);
    std::atomic<bool> has_error(false);
    for (auto thread_id = 0; thread_id < (int)nthreads; thread_id++) {
      futures.emplace_back(
          std::async(std::launch::async, [&func, &next_idx, &has_error, num]() {
            while (true) {
              if (has_error) break;
              auto idx = next_idx.fetch_add(1);
              if (idx >= num) break;
              try {
                func(idx);
              } catch (std::exception& error) {
                has_error = true;
                throw;
              }
            }
          }));
    }
    for (auto& f : futures) f.get();
  }
}

// Simple parallel for used since our target platforms do not yet support
// parallel algorithms. `Func` takes the integer index.
template <typename Sequence1, typename Sequence2, typename Func>
inline void parallel_zip(Sequence1&& sequence1, Sequence2&& sequence2,
    bool noparallel, Func&& func) {
  if (std::size(sequence1) != std::size(sequence2))
    throw std::out_of_range{"invalid sequence lengths"};
  if (noparallel) {
    for (auto idx : range(sequence1.size())) {
      func(std::forward<Sequence1>(sequence1)[idx],
          std::forward<Sequence2>(sequence2)[idx]);
    }
  } else {
    auto                num      = std::size(sequence1);
    auto                futures  = vector<std::future<void>>{};
    auto                nthreads = std::thread::hardware_concurrency();
    std::atomic<size_t> next_idx(0);
    std::atomic<bool>   has_error(false);
    for (auto thread_id = 0; thread_id < (int)nthreads; thread_id++) {
      futures.emplace_back(std::async(std::launch::async,
          [&func, &next_idx, &has_error, num, &sequence1, &sequence2]() {
            try {
              while (true) {
                auto idx = next_idx.fetch_add(1);
                if (idx >= num) break;
                if (has_error) break;
                func(std::forward<Sequence1>(sequence1)[idx],
                    std::forward<Sequence2>(sequence2)[idx]);
              }
            } catch (...) {
              has_error = true;
              throw;
            }
          }));
    }
    for (auto& f : futures) f.get();
  }
}

// Simple parallel for used since our target platforms do not yet support
// parallel algorithms. `Func` takes a reference to a `T`.
template <typename T, typename Func>
inline void parallel_foreach(vector<T>& values, bool noparallel, Func&& func) {
  return parallel_for(values.size(), noparallel,
      [&func, &values](size_t idx) { return func(values[idx]); });
}
template <typename T, typename Func>
inline void parallel_foreach(
    const vector<T>& values, bool noparallel, Func&& func) {
  return parallel_for(values.size(), noparallel,
      [&func, &values](size_t idx) { return func(values[idx]); });
}

// Make a path from a utf8 string
inline std::filesystem::path to_path(const string& filename) {
  auto filename8 = std::u8string((char8_t*)filename.data(), filename.size());
  return std::filesystem::path(filename8);
}

// Make a utf8 string from a path
inline string to_string(const std::filesystem::path& path) {
  auto string8 = path.u8string();
  return string((char*)string8.data(), string8.size());
}

// Joins paths
inline string path_join(const string& patha, const string& pathb) {
  return to_string(to_path(patha) / to_path(pathb));
}
inline string path_join(
    const string& patha, const string& pathb, const string& pathc) {
  return to_string(to_path(patha) / to_path(pathb) / to_path(pathc));
}

inline vec3f   to_math(const array<float, 3>& value) { return (vec3f&)value; }
inline frame3f to_math(const array<float, 12>& value) {
  return (frame3f&)value;
}

inline array<float, 3> to_array(vec3f value) { return (array<float, 3>&)value; }
inline array<float, 12> to_array(const frame3f& value) {
  return (array<float, 12>&)value;
}

// make element name
[[maybe_unused]] inline string get_element_name(
    const string& name, int idx, size_t size) {
  // there are much better ways to do this, but fine for now
  auto num_str  = std::to_string(idx + 1);
  auto size_str = std::to_string(size + 1);
  while (num_str.size() < size_str.size()) num_str = "0" + num_str;
  return name + num_str;
}

// get name
[[maybe_unused]] inline string get_camera_name(
    const scene_data& scene, int idx) {
  if (idx < 0) return "";
  if (scene.camera_names.empty())
    return get_element_name("camera", idx, scene.cameras.size());
  return scene.camera_names[idx];
}
[[maybe_unused]] inline string get_environment_name(
    const scene_data& scene, int idx) {
  if (idx < 0) return "";
  if (scene.environment_names.empty())
    return get_element_name("environment", idx, scene.environments.size());
  return scene.environment_names[idx];
}
[[maybe_unused]] inline string get_shape_name(
    const scene_data& scene, int idx) {
  if (idx < 0) return "";
  if (scene.shape_names.empty() || scene.shape_names[idx].empty())
    return get_element_name("shape", idx, scene.shapes.size());
  return scene.shape_names[idx];
}
[[maybe_unused]] inline string get_texture_name(
    const scene_data& scene, int idx) {
  if (idx < 0) return "";
  if (scene.texture_names.empty())
    return get_element_name("texture", idx, scene.textures.size());
  return scene.texture_names[idx];
}
[[maybe_unused]] inline string get_instance_name(
    const scene_data& scene, int idx) {
  if (idx < 0) return "";
  if (scene.instance_names.empty())
    return get_element_name("instance", idx, scene.instances.size());
  return scene.instance_names[idx];
}
[[maybe_unused]] inline string get_material_name(
    const scene_data& scene, int idx) {
  if (idx < 0) return "";
  if (scene.material_names.empty())
    return get_element_name("material", idx, scene.materials.size());
  return scene.material_names[idx];
}
[[maybe_unused]] inline string get_subdiv_name(
    const scene_data& scene, int idx) {
  if (idx < 0) return "";
  if (scene.subdiv_names.empty())
    return get_element_name("subdiv", idx, scene.subdivs.size());
  return scene.subdiv_names[idx];
}

[[maybe_unused]] inline string get_camera_name(
    const scene_data& scene, const camera_data& camera) {
  return get_camera_name(scene, (int)(&camera - scene.cameras.data()));
}
[[maybe_unused]] inline string get_environment_name(
    const scene_data& scene, const environment_data& environment) {
  return get_environment_name(
      scene, (int)(&environment - scene.environments.data()));
}
[[maybe_unused]] inline string get_shape_name(
    const scene_data& scene, const shape_data& shape) {
  return get_shape_name(scene, (int)(&shape - scene.shapes.data()));
}
[[maybe_unused]] inline string get_texture_name(
    const scene_data& scene, const texture_data& texture) {
  return get_texture_name(scene, (int)(&texture - scene.textures.data()));
}
[[maybe_unused]] inline string get_instance_name(
    const scene_data& scene, const instance_data& instance) {
  return get_instance_name(scene, (int)(&instance - scene.instances.data()));
}
[[maybe_unused]] inline string get_material_name(
    const scene_data& scene, const material_data& material) {
  return get_material_name(scene, (int)(&material - scene.materials.data()));
}
[[maybe_unused]] inline string get_subdiv_name(
    const scene_data& scene, const subdiv_data& subdiv) {
  return get_subdiv_name(scene, (int)(&subdiv - scene.subdivs.data()));
}

template <typename T>
inline vector<string> make_names(const vector<T>& elements,
    const vector<string>& names, const string& prefix) {
  if (names.size() == elements.size()) return names;
  auto nnames = vector<string>(elements.size());
  for (auto idx : range(elements.size())) {
    // there are much better ways to do this, but fine for now
    auto num_str  = std::to_string(idx + 1);
    auto size_str = std::to_string(elements.size());
    while (num_str.size() < size_str.size()) num_str = "0" + num_str;
    nnames[idx] = prefix + num_str;
  }
  return nnames;
}

// Add missing radius.
inline void add_missing_radius(scene_data& scene, float radius = 0.001f) {
  for (auto& shape : scene.shapes) {
    if (shape.points.empty() && shape.lines.empty()) continue;
    if (!shape.radius.empty()) continue;
    shape.radius.assign(shape.positions.size(), radius);
  }
}

// Reduce memory usage
inline void trim_memory(scene_data& scene) {
  for (auto& shape : scene.shapes) {
    shape.points.shrink_to_fit();
    shape.lines.shrink_to_fit();
    shape.triangles.shrink_to_fit();
    shape.quads.shrink_to_fit();
    shape.positions.shrink_to_fit();
    shape.normals.shrink_to_fit();
    shape.texcoords.shrink_to_fit();
    shape.colors.shrink_to_fit();
    shape.radius.shrink_to_fit();
    shape.tangents.shrink_to_fit();
  }
  for (auto& subdiv : scene.subdivs) {
    subdiv.positions.shrink_to_fit();
    subdiv.normals.shrink_to_fit();
    subdiv.texcoords.shrink_to_fit();
    subdiv.quadspos.shrink_to_fit();
    subdiv.quadsnorm.shrink_to_fit();
    subdiv.quadstexcoord.shrink_to_fit();
  }
  scene.cameras.shrink_to_fit();
  scene.shapes.shrink_to_fit();
  scene.subdivs.shrink_to_fit();
  scene.instances.shrink_to_fit();
  scene.materials.shrink_to_fit();
  scene.textures.shrink_to_fit();
  scene.environments.shrink_to_fit();
}

}  // namespace yocto::sceneio_detail

#endif
