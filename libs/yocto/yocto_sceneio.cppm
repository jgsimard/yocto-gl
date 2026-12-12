//
// # Yocto/SceneIO: Scene serialization
//
// Yocto/SceneIO supports loading and saving scenes from Ply, Obj, Pbrt, glTF
// and a custom Json format.
// Yocto/SceneIO is implemented in `yocto_sceneio.cppm` and `yocto_sceneio*.cpp`
// and depends on `stb_image.h`, `stb_image_write.h`, `tinyexr.h`, `cgltf.h`,
// `cgltf_write.h`.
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

export module yocto.sceneio;

import std.compat;
export import yocto.scene;
export import yocto.imageio;
export import yocto.shapeio;
export import yocto.textureio;

export extern "C++" {
  // -----------------------------------------------------------------------------
  // USING DIRECTIVES
  // -----------------------------------------------------------------------------
  namespace yocto {

  // using directives
  using std::string;
  using std::vector;

  }  // namespace yocto

  // -----------------------------------------------------------------------------
  // SUBDIV IO
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Load/save a subdiv in the supported formats.
  subdiv_data load_subdiv(const string& filename);
  void        save_subdiv(const string& filename, const subdiv_data& subdiv);

  }  // namespace yocto

  // -----------------------------------------------------------------------------
  // SCENE IO
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Load/save a scene in the supported formats.
  scene_data load_scene(const string& filename, bool noparallel = false);
  void       save_scene(
            const string& filename, const scene_data& scene, bool noparallel = false);

  // Add environment
  void add_environment(
      scene_data& scene, const string& name, const string& filename);

  // Make missing scene directories
  void make_scene_directories(const string& filename, const scene_data& scene);

  // Scene presets used for testing.
  scene_data make_scene_preset(const string& type);

  }  // namespace yocto
}
