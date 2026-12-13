//
// Yocto/GlView: Simple OpenGL viewers.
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
//

export module yocto.rendergui;

import std.compat;
export import yocto.gui;
export import yocto.trace;

export extern "C++" {
#ifdef YOCTO_OPENGL
  namespace yocto {

  // Open a window and show an scene via path tracing
  void show_trace_gui(const string& title, const string& name,
      scene_data& scene, const trace_params& params = {}, float scale = 0,
      bool print = true, bool edit = false);

  // Open a window and show an scene via path tracing in cuda
  void show_cutrace_gui(const string& title, const string& name,
      scene_data& scene, const trace_params& params = {}, bool print = true,
      bool edit = false);

  // GUI callback
  struct gui_input;
  using glview_callback = std::function<void(const gui_input& input,
      vector<int>& updated_shapes, vector<int>& updated_textures)>;

  // Shading type
  enum struct shade_lighting { camlight, eyelight };

  // Shading name
  inline const auto shade_lighting_names = vector<string>{
      "camlight", "eyelight"};

  // Draw options
  struct shade_params {
    int            camera           = 0;
    int            resolution       = 1280;
    bool           wireframe        = false;
    shade_lighting lighting         = shade_lighting::camlight;
    float          exposure         = 0;
    float          gamma            = 2.2f;
    bool           faceted          = false;
    bool           double_sided     = true;
    bool           non_rigid_frames = true;
    float          near             = 0.01f;
    float          far              = 10000.0f;
    bool           hide_environment = false;
    vec4f          background       = vec4f{0.5f, 0.5f, 0.5f, 0.5f};
  };

  // Open a window and show an scene via OpenGL shading
  struct shade_params;
  void show_shade_gui(const string& title, const string& name,
      scene_data& scene, const shade_params& params,
      const glview_callback& widgets_callback  = {},
      const glview_callback& uiupdate_callback = {},
      const glview_callback& update_callback   = {});

  // update camera from mouse
  bool uiupdate_camera_params(const gui_input& input, camera_data& camera);

  // draw trace params
  bool draw_trace_widgets(const gui_input& input, int sample,
      trace_params& params, const vector<string>& camera_names);

  // scene selection
  struct scene_selection {
    int camera      = 0;
    int instance    = 0;
    int environment = 0;
    int shape       = 0;
    int texture     = 0;
    int material    = 0;
    int subdiv      = 0;
  };

  // draw scene editor
  bool draw_scene_widgets(scene_data& scene, scene_selection& selection,
      const function<void()>& before_edit = {});

  }  // namespace yocto
#endif
}
