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

namespace yocto {
using namespace sceneio_detail;
using std::unique_ptr;
using namespace std::string_literals;
}  // namespace yocto

// -----------------------------------------------------------------------------
// INDIVIDUAL ELEMENTS
// -----------------------------------------------------------------------------
namespace yocto {

// load subdiv
subdiv_data load_subdiv(const string& filename) {
  auto lsubdiv         = load_fvshape(filename);
  auto subdiv          = subdiv_data{};
  subdiv.quadspos      = lsubdiv.quadspos;
  subdiv.quadsnorm     = lsubdiv.quadsnorm;
  subdiv.quadstexcoord = lsubdiv.quadstexcoord;
  subdiv.positions     = lsubdiv.positions;
  subdiv.normals       = lsubdiv.normals;
  subdiv.texcoords     = lsubdiv.texcoords;
  return subdiv;
}

// save subdiv
void save_subdiv(const string& filename, const subdiv_data& subdiv) {
  auto ssubdiv          = fvshape_data{};
  ssubdiv.quadspos      = subdiv.quadspos;
  ssubdiv.quadsnorm     = subdiv.quadsnorm;
  ssubdiv.quadstexcoord = subdiv.quadstexcoord;
  ssubdiv.positions     = subdiv.positions;
  ssubdiv.normals       = subdiv.normals;
  ssubdiv.texcoords     = subdiv.texcoords;
  save_fvshape(filename, ssubdiv);
}

}  // namespace yocto

// -----------------------------------------------------------------------------
// PLY CONVERSION
// -----------------------------------------------------------------------------
namespace yocto::sceneio_detail {

scene_data load_ply_scene(const string& filename, bool noparallel) {
  // scene
  auto scene = scene_data{};

  // load ply mesh and make instance
  auto shape = load_shape(filename);
  scene.shapes.push_back(shape);
  scene.instances.push_back({{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}},
      (int)scene.shapes.size() - 1, -1});

  // fix scene
  add_missing_material(scene);
  add_missing_camera(scene);
  add_missing_radius(scene);
  add_missing_lights(scene);

  // done
  return scene;
}

void save_ply_scene(
    const string& filename, const scene_data& scene, bool noparallel) {
  // save shape
  if (scene.shapes.empty()) throw std::invalid_argument{"empty shape"};
  return save_shape(filename, scene.shapes.front());
}

}  // namespace yocto::sceneio_detail

// -----------------------------------------------------------------------------
// STL CONVERSION
// -----------------------------------------------------------------------------
namespace yocto::sceneio_detail {

scene_data load_stl_scene(const string& filename, bool noparallel) {
  // scene
  auto scene = scene_data{};

  // load ply mesh and make instance
  scene.shapes.push_back(load_shape(filename));
  scene.instances.push_back({{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}},
      (int)scene.shapes.size() - 1, -1});

  // fix scene
  add_missing_material(scene);
  add_missing_camera(scene);
  add_missing_radius(scene);
  add_missing_lights(scene);

  // done
  return scene;
}

void save_stl_scene(
    const string& filename, const scene_data& scene, bool noparallel) {
  // save shape
  if (scene.shapes.empty()) throw std::invalid_argument{"empty shape"};
  return save_shape(filename, scene.shapes.front());
}

}  // namespace yocto::sceneio_detail
