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

#include <cgltf.h>
#include <cgltf_write.h>
#include <string.h>  // C API declarations avoid GCC's imported fortify-wrapper bug.

#include "yocto_sceneio_internal.h"

namespace yocto {
using namespace sceneio_detail;
using std::unique_ptr;
using namespace std::string_literals;
}  // namespace yocto

// -----------------------------------------------------------------------------
// GLTF CONVERSION
// -----------------------------------------------------------------------------
namespace yocto::sceneio_detail {

// save binary shape
static void save_binshape(const string& filename, const shape_data& shape) {
  auto write_values = [](vector<byte>& buffer, const auto& values) {
    if (values.empty()) return;
    buffer.insert(buffer.end(), (const byte*)values.data(),
        (const byte*)values.data() + values.size() * sizeof(values.front()));
  };

  auto buffer = vector<byte>{};

  write_values(buffer, shape.positions);
  write_values(buffer, shape.normals);
  write_values(buffer, shape.texcoords);
  write_values(buffer, shape.colors);
  write_values(buffer, shape.radius);
  write_values(buffer, shape.points);
  write_values(buffer, shape.lines);
  write_values(buffer, shape.triangles);
  write_values(buffer, quads_to_triangles(shape.quads));

  save_binary(filename, buffer);
}

// Load a scene
scene_data load_gltf_scene(const string& filename, bool noparallel) {
  // load gltf data
  auto data = load_binary(filename);

  // parse glTF
  auto options = cgltf_options{};
  memset(&options, 0, sizeof(options));
  auto cgltf_ptr    = (cgltf_data*)nullptr;
  auto cgltf_result = cgltf_parse(
      &options, data.data(), data.size(), &cgltf_ptr);
  if (cgltf_result != cgltf_result_success) {
    throw io_error{"cannot parse " + filename};
  }

  // load buffers
  auto dirname_      = path_dirname(filename);
  dirname_           = dirname_.empty() ? string{"./"} : (dirname_ + "/");
  auto buffer_result = cgltf_load_buffers(
      &options, cgltf_ptr, dirname_.c_str());
  if (buffer_result != cgltf_result_success) {
    cgltf_free(cgltf_ptr);
    throw io_error{"cannot load " + filename + " since cannot load buffers"};
  }

  // setup parsing
  auto& cgltf       = *cgltf_ptr;
  auto  cgltf_guard = std::unique_ptr<cgltf_data, void (*)(cgltf_data*)>(
      cgltf_ptr, cgltf_free);

  // scene
  auto scene = scene_data{};

  // convert cameras
  auto cameras = vector<camera_data>{};
  for (auto idx : range(cgltf.cameras_count)) {
    auto& gcamera = cgltf.cameras[idx];
    auto& camera  = cameras.emplace_back();
    if (gcamera.type == cgltf_camera_type_orthographic) {
      auto& gortho  = gcamera.data.orthographic;
      auto  xmag    = gortho.xmag;
      auto  ymag    = gortho.ymag;
      camera.aspect = xmag / ymag;
      camera.lens   = ymag;  // this is probably bogus
      camera.film   = 0.036f;
    } else if (gcamera.type == cgltf_camera_type_perspective) {
      auto& gpersp  = gcamera.data.perspective;
      camera.aspect = gpersp.has_aspect_ratio ? gpersp.aspect_ratio : 0.0f;
      auto yfov     = gpersp.yfov;
      if (camera.aspect == 0) camera.aspect = 16.0f / 9.0f;
      camera.film = 0.036f;
      if (camera.aspect >= 1) {
        camera.lens = (camera.film / camera.aspect) / (2 * tan(yfov / 2));
      } else {
        camera.lens = camera.film / (2 * tan(yfov / 2));
      }
      camera.focus = 1;
    } else {
      throw io_error{
          "cannot load " + filename + " for unsupported camera type"};
    }
  }

  // convert color textures
  auto get_texture = [&cgltf](const cgltf_texture_view& gview) -> int {
    if (gview.texture == nullptr) return -1;
    auto& gtexture = *gview.texture;
    if (gtexture.image == nullptr) return -1;
    return (int)(gtexture.image - cgltf.images);
  };

  // https://stackoverflow.com/questions/3418231/replace-part-of-a-string-with-another-string
  auto replace = [](const std::string& str_, const std::string& from,
                     const std::string& to) -> string {
    auto str = str_;
    if (from.empty()) return str;
    size_t start_pos = 0;
    while ((start_pos = str.find(from, start_pos)) != std::string::npos) {
      str.replace(start_pos, from.length(), to);
      start_pos += to.length();
    }
    return str;
  };

  // convert textures
  auto texture_paths = vector<string>{};
  for (auto idx : range(cgltf.images_count)) {
    auto& gimage = cgltf.images[idx];
    scene.textures.emplace_back();
    texture_paths.push_back(replace(gimage.uri, "%20", " "));
  }

  // convert materials
  for (auto idx : range(cgltf.materials_count)) {
    auto& gmaterial   = cgltf.materials[idx];
    auto& material    = scene.materials.emplace_back();
    material.type     = material_type::gltfpbr;
    material.emission = {gmaterial.emissive_factor[0],
        gmaterial.emissive_factor[1], gmaterial.emissive_factor[2]};
    if (gmaterial.has_emissive_strength)
      material.emission *= gmaterial.emissive_strength.emissive_strength;
    material.emission_tex = get_texture(gmaterial.emissive_texture);
    material.normal_tex   = get_texture(gmaterial.normal_texture);
    if (gmaterial.has_pbr_metallic_roughness) {
      auto& gpbr        = gmaterial.pbr_metallic_roughness;
      material.type     = material_type::gltfpbr;
      material.color    = {gpbr.base_color_factor[0], gpbr.base_color_factor[1],
             gpbr.base_color_factor[2]};
      material.opacity  = gpbr.base_color_factor[3];
      material.metallic = gpbr.metallic_factor;
      material.roughness     = gpbr.roughness_factor;
      material.color_tex     = get_texture(gpbr.base_color_texture);
      material.roughness_tex = get_texture(gpbr.metallic_roughness_texture);
    }
    if (gmaterial.has_transmission) {
      auto& gtransmission = gmaterial.transmission;
      auto  transmission  = gtransmission.transmission_factor;
      if (transmission > 0) {
        material.type      = material_type::transparent;
        material.color     = {transmission, transmission, transmission};
        material.color_tex = get_texture(gtransmission.transmission_texture);
        // material.roughness = 0; // leave it set from before
      }
    }
  }

  // convert meshes
  auto mesh_primitives = vector<vector<instance_data>>{};
  for (auto idx : range(cgltf.meshes_count)) {
    auto& gmesh      = cgltf.meshes[idx];
    auto& primitives = mesh_primitives.emplace_back();
    if (gmesh.primitives == nullptr) continue;
    for (auto primitive_idx : range(gmesh.primitives_count)) {
      auto& gprimitive = gmesh.primitives[primitive_idx];
      if (gprimitive.attributes == nullptr) continue;
      auto& shape       = scene.shapes.emplace_back();
      auto& instance    = primitives.emplace_back();
      instance.shape    = (int)scene.shapes.size() - 1;
      instance.material = gprimitive.material
                              ? (int)(gprimitive.material - cgltf.materials)
                              : -1;
      for (auto attribute_idx : range(gprimitive.attributes_count)) {
        auto& gattribute = gprimitive.attributes[attribute_idx];
        auto& gaccessor  = *gattribute.data;
        if (gaccessor.is_sparse)
          throw io_error{
              "cannot load " + filename + " for unsupported sparse accessor"};
        auto gname          = string{gattribute.name};
        auto count          = gaccessor.count;
        auto components     = cgltf_num_components(gaccessor.type);
        auto dcomponents    = components;
        auto attribute_data = (float*)nullptr;
        if (gname == "POSITION") {
          if (components != 3)
            throw io_error{"cannot load " + filename +
                           " for unsupported position components"};
          shape.positions.resize(count);
          attribute_data = (float*)shape.positions.data();
        } else if (gname == "NORMAL") {
          if (components != 3)
            throw io_error{"cannot load " + filename +
                           " for unsupported normal components"};
          shape.normals.resize(count);
          attribute_data = (float*)shape.normals.data();
        } else if (gname == "TEXCOORD" || gname == "TEXCOORD_0") {
          if (components != 2)
            throw io_error{"cannot load " + filename +
                           " for unsupported texture components"};
          shape.texcoords.resize(count);
          attribute_data = (float*)shape.texcoords.data();
        } else if (gname == "COLOR" || gname == "COLOR_0") {
          if (components != 3 && components != 4)
            throw io_error{"cannot load " + filename +
                           " for unsupported color components"};
          shape.colors.resize(count);
          attribute_data = (float*)shape.colors.data();
          if (components == 3) {
            dcomponents = 4;
            for (auto& c : shape.colors) c.w = 1;
          }
        } else if (gname == "TANGENT") {
          if (components != 4)
            throw io_error{"cannot load " + filename +
                           " for unsupported tangent components"};
          shape.tangents.resize(count);
          attribute_data = (float*)shape.tangents.data();
        } else if (gname == "RADIUS") {
          if (components != 1)
            throw io_error{"cannot load " + filename +
                           " for unsupported radius components"};
          shape.radius.resize(count);
          attribute_data = (float*)shape.radius.data();
        } else {
          // ignore
          continue;
        }
        // convert values
        for (auto vertex_idx : range(count)) {
          if (!cgltf_accessor_read_float(&gaccessor, vertex_idx,
                  &attribute_data[vertex_idx * dcomponents], components))
            throw io_error{"cannot load " + filename +
                           " for unsupported accessor conversion"};
        }
        // fixes
        if (gname == "TANGENT") {
          for (auto& t : shape.tangents) t.w = -t.w;
        }
      }
      // indices
      if (gprimitive.indices == nullptr) {
        if (gprimitive.type == cgltf_primitive_type_triangles) {
          shape.triangles.resize(shape.positions.size() / 3);
          for (auto i = 0; i < (int)shape.positions.size() / 3; i++)
            shape.triangles[(std::size_t)i] = {i * 3 + 0, i * 3 + 1, i * 3 + 2};
        } else if (gprimitive.type == cgltf_primitive_type_triangle_fan) {
          shape.triangles.resize(shape.positions.size() - 2);
          for (auto i = 2; i < (int)shape.positions.size(); i++)
            shape.triangles[(std::size_t)(i - 2)] = {0, i - 1, i};
        } else if (gprimitive.type == cgltf_primitive_type_triangle_strip) {
          shape.triangles.resize(shape.positions.size() - 2);
          for (auto i = 2; i < (int)shape.positions.size(); i++)
            shape.triangles[(std::size_t)(i - 2)] = {i - 2, i - 1, i};
        } else if (gprimitive.type == cgltf_primitive_type_lines) {
          shape.lines.resize(shape.positions.size() / 2);
          for (auto i = 0; i < (int)shape.positions.size() / 2; i++)
            shape.lines[(std::size_t)i] = {i * 2 + 0, i * 2 + 1};
        } else if (gprimitive.type == cgltf_primitive_type_line_loop) {
          shape.lines.resize(shape.positions.size());
          for (auto i = 1; i < (int)shape.positions.size(); i++)
            shape.lines[(std::size_t)(i - 1)] = {i - 1, i};
          shape.lines.back() = {(int)shape.positions.size() - 1, 0};
        } else if (gprimitive.type == cgltf_primitive_type_line_strip) {
          shape.lines.resize(shape.positions.size() - 1);
          for (auto i = 1; i < (int)shape.positions.size(); i++)
            shape.lines[(std::size_t)(i - 1)] = {i - 1, i};
        } else if (gprimitive.type == cgltf_primitive_type_points) {
          throw io_error{
              "cannot load " + filename + " for unsupported point primitive"};
        } else {
          throw io_error{
              "cannot load " + filename + " for unsupported primitive type"};
        }
      } else {
        auto& gaccessor = *gprimitive.indices;
        if (gaccessor.type != cgltf_type_scalar)
          throw io_error{"cannot load " + filename +
                         " for unsupported non-scalar indices"};
        auto indices = vector<int>(gaccessor.count);
        for (auto index_idx : range(gaccessor.count)) {
          if (!cgltf_accessor_read_uint(
                  &gaccessor, index_idx, (cgltf_uint*)&indices[index_idx], 1))
            throw io_error{
                "cannot load " + filename + " for unsupported accessor type"};
        }
        if (gprimitive.type == cgltf_primitive_type_triangles) {
          shape.triangles.resize(indices.size() / 3);
          for (auto i = 0; i < (int)indices.size() / 3; i++) {
            shape.triangles[(std::size_t)i] = {
                indices[(std::size_t)(i * 3 + 0)],
                indices[(std::size_t)(i * 3 + 1)],
                indices[(std::size_t)(i * 3 + 2)]};
          }
        } else if (gprimitive.type == cgltf_primitive_type_triangle_fan) {
          shape.triangles.resize(indices.size() - 2);
          for (auto i = 2; i < (int)indices.size(); i++) {
            shape.triangles[(std::size_t)(i - 2)] = {indices[0],
                indices[(std::size_t)(i - 1)], indices[(std::size_t)(i + 0)]};
          }
        } else if (gprimitive.type == cgltf_primitive_type_triangle_strip) {
          shape.triangles.resize(indices.size() - 2);
          for (auto i = 2; i < (int)indices.size(); i++) {
            shape.triangles[(std::size_t)(i - 2)] = {
                indices[(std::size_t)(i - 2)], indices[(std::size_t)(i - 1)],
                indices[(std::size_t)(i + 0)]};
          }
        } else if (gprimitive.type == cgltf_primitive_type_lines) {
          shape.lines.resize(indices.size() / 2);
          for (auto i = 0; i < (int)indices.size() / 2; i++) {
            shape.lines[(std::size_t)i] = {indices[(std::size_t)(i * 2 + 0)],
                indices[(std::size_t)(i * 2 + 1)]};
          }
        } else if (gprimitive.type == cgltf_primitive_type_line_loop) {
          shape.lines.resize(indices.size());
          for (auto i : range(indices.size())) {
            shape.lines[i] = {
                indices[i + 0], indices[i + 1] % (int)indices.size()};
          }
        } else if (gprimitive.type == cgltf_primitive_type_line_strip) {
          shape.lines.resize(indices.size() - 1);
          for (auto i = 0; i < (int)indices.size() - 1; i++) {
            shape.lines[(std::size_t)i] = {
                indices[(std::size_t)(i + 0)], indices[(std::size_t)(i + 1)]};
          }
        } else if (gprimitive.type == cgltf_primitive_type_points) {
          throw io_error{
              "cannot load " + filename + " for unsupported points indices"};
        } else {
          throw io_error{
              "cannot load " + filename + " for unsupported primitive type"};
        }
      }
    }
  }

  // convert nodes
  for (auto idx : range(cgltf.nodes_count)) {
    auto& gnode = cgltf.nodes[idx];
    if (gnode.camera != nullptr) {
      auto& camera = scene.cameras.emplace_back();
      camera       = cameras.at((std::size_t)(gnode.camera - cgltf.cameras));
      auto xform   = mat4f{
            {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
      cgltf_node_transform_world(&gnode, &xform.x.x);
      camera.frame = mat_to_frame(xform);
    }
    if (gnode.mesh != nullptr) {
      for (auto& primitive :
          mesh_primitives.at((std::size_t)(gnode.mesh - cgltf.meshes))) {
        auto& instance = scene.instances.emplace_back();
        instance       = primitive;
        auto xform     = mat4f{
                {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
        cgltf_node_transform_world(&gnode, &xform.x.x);
        instance.frame = mat_to_frame(xform);
      }
    }
  }

  // dirname
  auto dirname = path_dirname(filename);

  try {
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
  add_missing_material(scene);
  add_missing_camera(scene);
  add_missing_radius(scene);
  add_missing_lights(scene);

  // done
  return scene;
}

// Load a scene
void save_gltf_scene(
    const string& filename, const scene_data& scene, bool noparallel) {
  // prepare data
  auto cgltf_ptr = (cgltf_data*)malloc(sizeof(cgltf_data));
  memset(cgltf_ptr, 0, sizeof(cgltf_data));
  auto& cgltf = *cgltf_ptr;
  // cgltf_free invokes this callback even for manually constructed scenes.
  cgltf.memory.free_func = [](void*, void* pointer) { free(pointer); };

  // helpers
  auto copy_string = [](const string& str) -> char* {
    if (str.empty()) return nullptr;
    auto copy = (char*)malloc(str.size() + 1);
    if (copy == nullptr) return nullptr;
    memcpy(copy, str.c_str(), str.size() + 1);
    return copy;
  };
  auto alloc_array = [](cgltf_size& size, auto*& ptr, size_t count) {
    using type =
        typename std::remove_pointer_t<std::remove_reference_t<decltype(ptr)>>;
    size = count;
    ptr  = (type*)malloc(count * sizeof(type));
    memset(ptr, 0, count * sizeof(type));
  };

  // asset
  cgltf.asset.version   = copy_string("2.0");
  cgltf.asset.generator = copy_string(
      "Yocto/GL - https://github.com/xelatihy/yocto-gl");
  cgltf.asset.copyright = copy_string(scene.copyright);

  // cameras
  if (!scene.cameras.empty()) {
    alloc_array(cgltf.cameras_count, cgltf.cameras, scene.cameras.size());
    for (auto idx : range(scene.cameras.size())) {
      auto& camera       = scene.cameras[idx];
      auto& gcamera      = cgltf.cameras[idx];
      gcamera.name       = copy_string(get_camera_name(scene, camera));
      gcamera.type       = cgltf_camera_type_perspective;
      auto& gperspective = gcamera.data.perspective;
      gperspective.has_aspect_ratio = true;
      gperspective.aspect_ratio     = camera.aspect;
      gperspective.yfov             = (float)(0.660593);  // TODO(fabio): yfov
      gperspective.znear = (float)(0.001);  // TODO(fabio): configurable?
    }
  }

  // textures
  if (!scene.textures.empty()) {
    alloc_array(cgltf.textures_count, cgltf.textures, scene.textures.size());
    alloc_array(cgltf.images_count, cgltf.images, scene.textures.size());
    alloc_array(cgltf.samplers_count, cgltf.samplers, 1);
    auto& gsampler  = cgltf.samplers[0];
    gsampler.name   = copy_string("sampler");
    gsampler.wrap_s = cgltf_wrap_mode_repeat;
    gsampler.wrap_t = cgltf_wrap_mode_repeat;
    for (auto idx : range(scene.textures.size())) {
      auto& texture    = scene.textures[idx];
      auto& gtexture   = cgltf.textures[idx];
      auto& gimage     = cgltf.images[idx];
      auto  name       = get_texture_name(scene, texture);
      gimage.name      = copy_string(name);
      gimage.uri       = copy_string("textures/" + name + ".png");
      gtexture.name    = copy_string(name);
      gtexture.sampler = &gsampler;
      gtexture.image   = &gimage;
    }
  }

  // materials
  if (!scene.materials.empty()) {
    alloc_array(cgltf.materials_count, cgltf.materials, scene.materials.size());
    for (auto idx : range(scene.materials.size())) {
      auto& material  = scene.materials[idx];
      auto& gmaterial = cgltf.materials[idx];
      gmaterial.name  = copy_string(get_material_name(scene, material));
      auto emission_scale =
          max(material.emission) > 1.0f ? max(material.emission) : 1.0f;
      gmaterial.emissive_factor[0] = material.emission.x / emission_scale;
      gmaterial.emissive_factor[1] = material.emission.y / emission_scale;
      gmaterial.emissive_factor[2] = material.emission.z / emission_scale;
      if (emission_scale > 1.0f) {
        gmaterial.has_emissive_strength               = true;
        gmaterial.emissive_strength.emissive_strength = emission_scale;
      }
      gmaterial.has_pbr_metallic_roughness = true;
      auto& gpbr                           = gmaterial.pbr_metallic_roughness;
      gpbr.base_color_factor[0]            = material.color.x;
      gpbr.base_color_factor[1]            = material.color.y;
      gpbr.base_color_factor[2]            = material.color.z;
      gpbr.base_color_factor[3]            = material.opacity;
      gpbr.metallic_factor                 = material.metallic;
      gpbr.roughness_factor                = material.roughness;
      if (material.emission_tex != invalidid) {
        gmaterial.emissive_texture.texture = cgltf.textures +
                                             material.emission_tex;
        gmaterial.emissive_texture.scale = 1.0f;
      }
      if (material.normal_tex != invalidid) {
        gmaterial.normal_texture.texture = cgltf.textures + material.normal_tex;
        gmaterial.normal_texture.scale   = 1.0f;
      }
      if (material.color_tex != invalidid) {
        gpbr.base_color_texture.texture = cgltf.textures + material.color_tex;
        gpbr.base_color_texture.scale   = 1.0f;
      }
      if (material.roughness_tex != invalidid) {
        gpbr.metallic_roughness_texture.texture = cgltf.textures +
                                                  material.roughness_tex;
        gpbr.metallic_roughness_texture.scale = 1.0f;
      }
    }
  }

  // buffers
  auto shape_accessor_start = vector<int>{};
  if (!scene.shapes.empty()) {
    alloc_array(cgltf.buffers_count, cgltf.buffers, scene.shapes.size());
    alloc_array(
        cgltf.accessors_count, cgltf.accessors, scene.shapes.size() * 6);
    alloc_array(
        cgltf.buffer_views_count, cgltf.buffer_views, scene.shapes.size() * 6);
    shape_accessor_start.resize(scene.shapes.size(), 0);
    cgltf.accessors_count    = 0;
    cgltf.buffer_views_count = 0;
    auto add_vertex = [](cgltf_data& cgltf, cgltf_buffer& gbuffer, size_t count,
                          cgltf_type type, const float* data) {
      if (count == 0) return;
      auto  components         = cgltf_num_components(type);
      auto& gbufferview        = cgltf.buffer_views[cgltf.buffer_views_count++];
      gbufferview.buffer       = &gbuffer;
      gbufferview.offset       = gbuffer.size;
      gbufferview.size         = sizeof(float) * components * count;
      gbufferview.type         = cgltf_buffer_view_type_vertices;
      auto& gaccessor          = cgltf.accessors[cgltf.accessors_count++];
      gaccessor.buffer_view    = &gbufferview;
      gaccessor.count          = count;
      gaccessor.type           = type;
      gaccessor.component_type = cgltf_component_type_r_32f;
      gaccessor.has_min        = true;
      gaccessor.has_max        = true;
      for (auto component : range(components)) {
        gaccessor.min[component] = flt_max;
        gaccessor.max[component] = flt_min;
        for (auto idx : range(count)) {
          gaccessor.min[component] = min(
              gaccessor.min[component], data[idx * components + component]);
          gaccessor.max[component] = max(
              gaccessor.max[component], data[idx * components + component]);
        }
      }
      gbuffer.size += gbufferview.size;
    };
    auto add_element = [](cgltf_data& cgltf, cgltf_buffer& gbuffer,
                           size_t count, cgltf_type type) {
      if (count == 0) return;
      auto  components         = cgltf_num_components(type);
      auto& gbufferview        = cgltf.buffer_views[cgltf.buffer_views_count++];
      gbufferview.buffer       = &gbuffer;
      gbufferview.offset       = gbuffer.size;
      gbufferview.size         = sizeof(int) * components * count;
      gbufferview.type         = cgltf_buffer_view_type_indices;
      auto& gaccessor          = cgltf.accessors[cgltf.accessors_count++];
      gaccessor.buffer_view    = &gbufferview;
      gaccessor.count          = count * components;
      gaccessor.type           = cgltf_type_scalar;
      gaccessor.component_type = cgltf_component_type_r_32u;
      gbuffer.size += gbufferview.size;
    };
    for (auto idx : range(scene.shapes.size())) {
      auto& shape               = scene.shapes[idx];
      auto& gbuffer             = cgltf.buffers[idx];
      shape_accessor_start[idx] = (int)cgltf.accessors_count;
      gbuffer.uri               = copy_string(
          "shapes/" + get_shape_name(scene, shape) + ".bin");
      add_vertex(cgltf, gbuffer, shape.positions.size(), cgltf_type_vec3,
          (const float*)shape.positions.data());
      add_vertex(cgltf, gbuffer, shape.normals.size(), cgltf_type_vec3,
          (const float*)shape.normals.data());
      add_vertex(cgltf, gbuffer, shape.texcoords.size(), cgltf_type_vec2,
          (const float*)shape.texcoords.data());
      add_vertex(cgltf, gbuffer, shape.colors.size(), cgltf_type_vec4,
          (const float*)shape.colors.data());
      add_vertex(cgltf, gbuffer, shape.radius.size(), cgltf_type_scalar,
          (const float*)shape.radius.data());
      add_element(cgltf, gbuffer, shape.points.size(), cgltf_type_scalar);
      add_element(cgltf, gbuffer, shape.lines.size(), cgltf_type_vec2);
      add_element(cgltf, gbuffer, shape.triangles.size(), cgltf_type_vec3);
      add_element(cgltf, gbuffer, quads_to_triangles(shape.quads).size(),
          cgltf_type_vec3);
    }
  }

  // meshes
  using mesh_key = pair<int, int>;
  struct mesh_hash {
    auto operator()(const pair<int, int>& key) const {
      auto packed = ((uint64_t)key.first << 32) | (uint64_t)key.second;
      return std::hash<uint64_t>()(packed);
    }
  };
  auto mesh_map = unordered_map<mesh_key, size_t, mesh_hash>{};
  if (!scene.instances.empty()) {
    alloc_array(cgltf.meshes_count, cgltf.meshes, scene.instances.size());
    cgltf.meshes_count = 0;
    for (auto idx : range(scene.instances.size())) {
      auto& instance = scene.instances[idx];
      if (mesh_map.find({instance.shape, instance.material}) != mesh_map.end())
        continue;
      mesh_map[{instance.shape, instance.material}] = cgltf.meshes_count;
      auto& shape = scene.shapes[(std::size_t)instance.shape];
      auto& gmesh = cgltf.meshes[cgltf.meshes_count++];
      alloc_array(gmesh.primitives_count, gmesh.primitives, 1);
      auto& gprimitive    = gmesh.primitives[0];
      gprimitive.material = cgltf.materials + instance.material;
      alloc_array(gprimitive.attributes_count, gprimitive.attributes, 5);
      gprimitive.attributes_count = 0;
      auto cur_accessor = shape_accessor_start[(std::size_t)instance.shape];
      if (!shape.positions.empty()) {
        auto& gattribute = gprimitive.attributes[gprimitive.attributes_count++];
        gattribute.type  = cgltf_attribute_type_position;
        gattribute.name  = copy_string("POSITION");
        gattribute.data  = cgltf.accessors + cur_accessor++;
      }
      if (!shape.normals.empty()) {
        auto& gattribute = gprimitive.attributes[gprimitive.attributes_count++];
        gattribute.type  = cgltf_attribute_type_normal;
        gattribute.name  = copy_string("NORMAL");
        gattribute.data  = cgltf.accessors + cur_accessor++;
      }
      if (!shape.texcoords.empty()) {
        auto& gattribute = gprimitive.attributes[gprimitive.attributes_count++];
        gattribute.type  = cgltf_attribute_type_texcoord;
        gattribute.name  = copy_string("TEXCOORD_0");
        gattribute.data  = cgltf.accessors + cur_accessor++;
      }
      if (!shape.colors.empty()) {
        auto& gattribute = gprimitive.attributes[gprimitive.attributes_count++];
        gattribute.type  = cgltf_attribute_type_color;
        gattribute.name  = copy_string("COLOR_0");
        gattribute.data  = cgltf.accessors + cur_accessor++;
      }
      if (!shape.radius.empty()) {
        auto& gattribute = gprimitive.attributes[gprimitive.attributes_count++];
        gattribute.type  = cgltf_attribute_type_invalid;
        gattribute.name  = copy_string("RADIUS");
        gattribute.data  = cgltf.accessors + cur_accessor++;
      }
      if (!shape.points.empty()) {
        gprimitive.type    = cgltf_primitive_type_points;
        gprimitive.indices = cgltf.accessors + cur_accessor++;
      } else if (!shape.lines.empty()) {
        gprimitive.type    = cgltf_primitive_type_lines;
        gprimitive.indices = cgltf.accessors + cur_accessor++;
      } else if (!shape.triangles.empty()) {
        gprimitive.type    = cgltf_primitive_type_triangles;
        gprimitive.indices = cgltf.accessors + cur_accessor++;
      } else if (!shape.quads.empty()) {
        gprimitive.type    = cgltf_primitive_type_triangles;
        gprimitive.indices = cgltf.accessors + cur_accessor++;
      }
    }
  }

  // nodes
  if (!scene.cameras.empty() || !scene.instances.empty()) {
    alloc_array(cgltf.nodes_count, cgltf.nodes,
        scene.cameras.size() + scene.instances.size() + 1);
    for (auto idx : range(scene.cameras.size())) {
      auto& camera = scene.cameras[idx];
      auto& gnode  = cgltf.nodes[idx];
      gnode.name   = copy_string(get_camera_name(scene, camera));
      auto xform   = frame_to_mat(camera.frame);
      memcpy(gnode.matrix, &xform, sizeof(mat4f));
      gnode.has_matrix = true;
      gnode.camera     = cgltf.cameras + idx;
    }
    for (auto idx : range(scene.instances.size())) {
      auto& instance = scene.instances[idx];
      auto& gnode    = cgltf.nodes[idx + scene.cameras.size()];
      gnode.name     = copy_string(get_instance_name(scene, instance));
      auto xform     = frame_to_mat(instance.frame);
      memcpy(gnode.matrix, &xform, sizeof(mat4f));
      gnode.has_matrix = true;
      gnode.mesh       = cgltf.meshes +
                   mesh_map.at({instance.shape, instance.material});
    }
    // root children
    auto& groot = cgltf.nodes[cgltf.nodes_count - 1];
    groot.name  = copy_string("root");
    alloc_array(groot.children_count, groot.children, cgltf.nodes_count - 1);
    for (auto idx : range(cgltf.nodes_count - 1))
      groot.children[idx] = cgltf.nodes + idx;
    // scene
    alloc_array(cgltf.scenes_count, cgltf.scenes, 1);
    auto& gscene = cgltf.scenes[0];
    alloc_array(gscene.nodes_count, gscene.nodes, 1);
    gscene.nodes[0] = cgltf.nodes + cgltf.nodes_count - 1;
    cgltf.scene     = cgltf.scenes;
  }

  // save gltf
  auto options = cgltf_options{};
  memset(&options, 0, sizeof(options));
  auto result = cgltf_write_file(&options, filename.c_str(), &cgltf);
  if (result != cgltf_result_success) {
    cgltf_free(&cgltf);
    throw io_error{"cannot save " + filename};
  }

  // cleanup
  cgltf_free(&cgltf);

  // get filename from name
  auto make_filename = [filename](const string& name, const string& group,
                           const string& extension) {
    return path_join(path_dirname(filename), group, name + extension);
  };

  // dirname
  auto dirname = path_dirname(filename);

  try {
    // save shapes
    parallel_foreach(scene.shapes, noparallel, [&](auto& shape) {
      auto path = "shapes/" + get_shape_name(scene, shape) + ".bin";
      return save_binshape(path_join(dirname, path), shape);
    });
    // save textures
    parallel_foreach(scene.textures, noparallel, [&](auto& texture) {
      auto path = "textures/" + get_texture_name(scene, texture) + ".png";
      return save_texture(path_join(dirname, path), texture);
    });
  } catch (std::exception& except) {
    throw io_error(
        "cannot save " + filename + " since " + string(except.what()));
  }
}

}  // namespace yocto::sceneio_detail
