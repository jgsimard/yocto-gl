//
// Simpler image viewer.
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

#ifdef YOCTO_OPENGL

#include <glad/gl.h>

import std.compat;
import yocto.rendergui;
import yocto.gui_gl;
import yocto.cutrace;
import yocto.cli;

namespace yocto {
using namespace gui_detail;
}

// -----------------------------------------------------------------------------
// PARALLEL HELPERS
// -----------------------------------------------------------------------------
namespace yocto {

// Simple parallel for used since our target platforms do not yet support
// parallel algorithms. `Func` takes the two integer indices.
template <typename T, typename Func>
inline void parallel_for(T num1, T num2, Func&& func) {
  auto              futures  = vector<std::future<void>>{};
  auto              nthreads = std::thread::hardware_concurrency();
  std::atomic<T>    next_idx(0);
  std::atomic<bool> has_error(false);
  for (auto thread_id = 0; thread_id < (int)nthreads; thread_id++) {
    futures.emplace_back(std::async(
        std::launch::async, [&func, &next_idx, &has_error, num1, num2]() {
          try {
            while (true) {
              auto j = next_idx.fetch_add(1);
              if (j >= num2) break;
              if (has_error) break;
              for (auto i = (T)0; i < num1; i++) func(i, j);
            }
          } catch (...) {
            has_error = true;
            throw;
          }
        }));
  }
  for (auto& f : futures) f.get();
}

}  // namespace yocto

// -----------------------------------------------------------------------------
// SCENE DRAWING
// -----------------------------------------------------------------------------
namespace yocto {

// Opengl texture
struct glscene_texture {
  // texture properties
  int width  = 0;
  int height = 0;

  // opengl state
  uint texture = 0;
};

// Create texture
static void set_texture(
    glscene_texture& gltexture, const texture_data& texture);

// Clean texture
static void clear_texture(glscene_texture& gltexture);

// Opengl shape
struct glscene_shape {
  // Shape properties
  int num_positions = 0;
  int num_normals   = 0;
  int num_texcoords = 0;
  int num_colors    = 0;
  int num_tangents  = 0;
  int num_points    = 0;
  int num_lines     = 0;
  int num_triangles = 0;
  int num_quads     = 0;

  // OpenGl state
  uint  vertexarray = 0;
  uint  positions   = 0;
  uint  normals     = 0;
  uint  texcoords   = 0;
  uint  colors      = 0;
  uint  tangents    = 0;
  uint  points      = 0;
  uint  lines       = 0;
  uint  triangles   = 0;
  uint  quads       = 0;
  float point_size  = 1;
};

// Create shape
static void set_shape(glscene_shape& glshape, const shape_data& shape);

// Clean shape
static void clear_shape(glscene_shape& glshape);

// Opengl scene
struct glscene_state {
  // scene objects
  vector<glscene_shape>   shapes   = {};
  vector<glscene_texture> textures = {};

  // programs
  uint program  = 0;
  uint vertex   = 0;
  uint fragment = 0;
};

// init scene
static void init_glscene(glscene_state& glscene, const scene_data& scene);

// update scene
static void update_glscene(glscene_state& glscene, const scene_data& scene,
    const vector<int>& updated_shapes, const vector<int>& updated_textures);

// Clear an OpenGL scene
static void clear_scene(glscene_state& scene);

// draw scene
static void draw_scene(glscene_state& glscene, const scene_data& scene,
    vec4i viewport, const shade_params& params);

}  // namespace yocto

// -----------------------------------------------------------------------------
// RENDERER VIEW HELPERS
// -----------------------------------------------------------------------------
namespace yocto {

bool uiupdate_camera_params(const gui_input& input, camera_data& camera) {
  if (input.mouse.x && input.modifiers.x && !input.onwidgets) {
    auto dolly  = 0.0f;
    auto pan    = vec2f{0, 0};
    auto rotate = vec2f{0, 0};
    if (input.modifiers.y) {
      pan   = (input.cursor - input.last) * camera.focus / 200.0f;
      pan.x = -pan.x;
    } else if (input.modifiers.z) {
      dolly = (input.cursor.y - input.last.y) / 100.0f;
    } else {
      rotate = (input.cursor - input.last) / 100.0f;
    }
    auto [frame, focus] = camera_turntable(
        camera.frame, camera.focus, rotate, dolly, pan);
    if (camera.frame != frame || camera.focus != focus) {
      camera.frame = frame;
      camera.focus = focus;
      return true;
    }
  }
  return false;
}

// draw trace params
bool draw_trace_widgets(
    int sample, trace_params& params, const vector<string>& camera_names) {
  auto edited = 0;
  draw_gui_progressbar("sample", sample, params.samples);
  if (draw_gui_header("render")) {
    edited += draw_gui_combobox("camera", params.camera, camera_names);
    edited += draw_gui_slider("resolution", params.resolution, 180, 4096);
    edited += draw_gui_slider("samples", params.samples, 16, 4096);
    edited += draw_gui_combobox(
        "tracer", (int&)params.sampler, trace_sampler_names);
    edited += draw_gui_combobox(
        "false color", (int&)params.falsecolor, trace_falsecolor_names);
    edited += draw_gui_slider("bounces", params.bounces, 1, 128);
    edited += draw_gui_slider("batch", params.batch, 1, 16);
    edited += draw_gui_slider("clamp", params.clamp, 10, 1000);
    edited += draw_gui_checkbox("envhidden", params.envhidden);
    continue_gui_line();
    edited += draw_gui_checkbox("filter", params.tentfilter);
    edited += draw_gui_slider("pratio", params.pratio, 1, 64);
    edited += draw_gui_checkbox("denoise", params.denoise);
    end_gui_header();
  }
  return (bool)edited;
}

bool draw_scene_widgets(scene_data& scene, scene_selection& selection,
    const function<void()>& before_edit) {
  auto edited = 0;
  if (draw_gui_header("cameras")) {
    draw_gui_combobox("camera", selection.camera, scene.camera_names);
    auto camera = scene.cameras.at((std::size_t)selection.camera);
    edited += draw_gui_checkbox("ortho", camera.orthographic);
    edited += draw_gui_slider("lens", camera.lens, 0.001f, 1);
    edited += draw_gui_slider("aspect", camera.aspect, 0.1f, 5);
    edited += draw_gui_slider("film", camera.film, 0.1f, 0.5f);
    edited += draw_gui_slider("focus", camera.focus, 0.001f, 100);
    edited += draw_gui_slider("aperture", camera.aperture, 0, 1);
    if (edited) {
      if (before_edit) before_edit();
      scene.cameras.at((std::size_t)selection.camera) = camera;
    }
    end_gui_header();
  }
  if (draw_gui_header("environments")) {
    draw_gui_combobox(
        "environment", selection.environment, scene.environment_names);
    auto environment = scene.environments.at(
        (std::size_t)selection.environment);
    edited += draw_gui_coloredithdr("emission", environment.emission);
    edited += draw_gui_combobox(
        "emission_tex", environment.emission_tex, scene.texture_names, true);
    if (edited) {
      if (before_edit) before_edit();
      scene.environments.at((std::size_t)selection.environment) = environment;
    }
    end_gui_header();
  }
  if (draw_gui_header("instances")) {
    draw_gui_combobox("instance", selection.instance, scene.instance_names);
    auto instance = scene.instances.at((std::size_t)selection.instance);
    edited += draw_gui_combobox("shape", instance.shape, scene.shape_names);
    edited += draw_gui_combobox(
        "material", instance.material, scene.material_names);
    if (edited) {
      if (before_edit) before_edit();
      scene.instances.at((std::size_t)selection.instance) = instance;
    }
    end_gui_header();
  }
  if (draw_gui_header("materials")) {
    draw_gui_combobox("material", selection.material, scene.material_names);
    auto material = scene.materials.at((std::size_t)selection.material);
    edited += draw_gui_coloredithdr("emission", material.emission);
    edited += draw_gui_combobox(
        "emission_tex", material.emission_tex, scene.texture_names, true);
    edited += draw_gui_coloredithdr("color", material.color);
    edited += draw_gui_combobox(
        "color_tex", material.color_tex, scene.texture_names, true);
    edited += draw_gui_slider("roughness", material.roughness, 0, 1);
    edited += draw_gui_combobox(
        "roughness_tex", material.roughness_tex, scene.texture_names, true);
    edited += draw_gui_slider("metallic", material.metallic, 0, 1);
    edited += draw_gui_slider("ior", material.ior, 0.1f, 5);
    if (edited) {
      if (before_edit) before_edit();
      scene.materials.at((std::size_t)selection.material) = material;
    }
    end_gui_header();
  }
  if (draw_gui_header("shapes")) {
    draw_gui_combobox("shape", selection.shape, scene.shape_names);
    auto& shape = scene.shapes.at((std::size_t)selection.shape);
    draw_gui_label("points", (int)shape.points.size());
    draw_gui_label("lines", (int)shape.lines.size());
    draw_gui_label("triangles", (int)shape.triangles.size());
    draw_gui_label("quads", (int)shape.quads.size());
    draw_gui_label("positions", (int)shape.positions.size());
    draw_gui_label("normals", (int)shape.normals.size());
    draw_gui_label("texcoords", (int)shape.texcoords.size());
    draw_gui_label("colors", (int)shape.colors.size());
    draw_gui_label("radius", (int)shape.radius.size());
    draw_gui_label("tangents", (int)shape.tangents.size());
    end_gui_header();
  }
  if (draw_gui_header("textures")) {
    draw_gui_combobox("texture", selection.texture, scene.texture_names);
    auto& texture = scene.textures.at((std::size_t)selection.texture);
    draw_gui_label(
        "width", max(texture.pixelsb.size().x, texture.pixelsf.size().x));
    draw_gui_label(
        "height", max(texture.pixelsb.size().y, texture.pixelsf.size().y));
    draw_gui_label("clamp", texture.clamp);
    draw_gui_label("nearest", texture.nearest);
    draw_gui_label("byte", !texture.pixelsb.empty());
    end_gui_header();
  }
  if (draw_gui_header("subdivs")) {
    draw_gui_combobox("subdiv", selection.subdiv, scene.subdiv_names);
    auto& subdiv = scene.subdivs.at((std::size_t)selection.subdiv);
    draw_gui_label("quadspos", (int)subdiv.quadspos.size());
    draw_gui_label("quadsnorm", (int)subdiv.quadsnorm.size());
    draw_gui_label("quadstexcoord", (int)subdiv.quadstexcoord.size());
    draw_gui_label("positions", (int)subdiv.positions.size());
    draw_gui_label("normals", (int)subdiv.normals.size());
    draw_gui_label("texcoords", (int)subdiv.texcoords.size());
    end_gui_header();
  }
  return (bool)edited;
}

}  // namespace yocto

// -----------------------------------------------------------------------------
// RENDERER VIEW
// -----------------------------------------------------------------------------
namespace yocto {

// Open a window and show an scene via path tracing
void show_trace_gui(const string& title, const string& name, scene_data& scene,
    const trace_params& params_, float scale, bool edit) {
  // copy params and camera
  auto params = params_;

  // rendering context
  auto context = make_trace_context();

  // build bvh
  auto bvh = make_trace_bvh(scene, params);

  // init renderer
  auto lights = make_trace_lights(scene);

  // fix renderer type if no lights
  if (lights.lights.empty() && is_sampler_lit(params)) {
    params.sampler = trace_sampler_type::eyelight;
  }

  // init state
  auto state  = make_trace_state(scene, params);
  auto render = image<vec4f>{state.render.size()};

  // opengl image
  auto glimage     = glimage_state{};
  auto glparams    = glimage_params{};
  glparams.tonemap = true;
  if (scale > 0) {
    glparams.scale = scale;
    glparams.fit   = false;
  }

  // top level combo
  auto names    = vector<string>{name};
  auto selected = 0;

  // camera names
  auto camera_names = scene.camera_names;
  if (camera_names.empty()) {
    for (auto idx : range(scene.cameras.size())) {
      camera_names.push_back("camera" + std::to_string(idx + 1));
    }
  }

  // render previews
  auto render_preview = [&]() -> bool {
    // preview
    auto pparams = params;
    pparams.resolution /= params.pratio;
    pparams.samples = 1;
    auto pstate     = make_trace_state(scene, pparams);
    trace_samples(pstate, scene, bvh, lights, pparams);
    auto preview = get_image(pstate);
    for (auto idx : range(state.render.size())) {
      auto pij    = clamp(idx / params.pratio, {0, 0}, preview.size() - 1);
      render[idx] = preview[pij];
    }
    return true;
  };

  // reset rendering
  auto render_reset = [&]() {
    // make sure we can start
    trace_cancel(context);
    state = make_trace_state(scene, params);
    if (render.size() != state.render.size()) render = state.render.size();
  };

  // start rendering batch
  auto render_start = [&]() {
    trace_cancel(context);
    trace_start(context, state, scene, bvh, lights, params);
  };

  // cancel
  auto render_cancel = [&]() { trace_cancel(context); };

  // check if batch is done and update image
  auto render_done = [&]() {
    if (context.done) {
      get_image(render, state);
      return true;
    } else {
      return false;
    }
  };

  // prepare selection
  auto selection = scene_selection{};

  // callbacks
  auto callbacks = gui_callbacks{};
  callbacks.init = [&](const gui_input&) {
    init_image(glimage);
    render_reset();
    render_preview();
    set_image(glimage, render);
    render_start();
  };
  callbacks.clear = [&](const gui_input&) { clear_image(glimage); };
  callbacks.draw  = [&](const gui_input& input) {
    // update image
    if (render_done()) {
      set_image(glimage, render);
      render_start();
    }
    update_image_params(input, render, glparams);
    draw_image(glimage, glparams);
  };
  callbacks.widgets = [&](const gui_input& input) {
    auto edited = 0;
    draw_gui_combobox("name", selected, names);
    auto current = (int)state.samples;  // TODO maybe an atomic?
    draw_gui_progressbar("sample", current, params.samples);
    if (draw_gui_header("render")) {
      auto render_edited = 0;
      auto tparams       = params;
      render_edited += draw_gui_combobox(
          "camera", tparams.camera, camera_names);
      render_edited += draw_gui_slider(
          "resolution", tparams.resolution, 180, 4096);
      render_edited += draw_gui_slider("samples", tparams.samples, 16, 4096);
      render_edited += draw_gui_combobox(
          "tracer", (int&)tparams.sampler, trace_sampler_names);
      render_edited += draw_gui_combobox(
          "false color", (int&)tparams.falsecolor, trace_falsecolor_names);
      render_edited += draw_gui_slider("bounces", tparams.bounces, 1, 128);
      render_edited += draw_gui_slider("batch", tparams.batch, 1, 16);
      render_edited += draw_gui_slider("clamp", tparams.clamp, 10, 1000);
      render_edited += draw_gui_checkbox("envhidden", tparams.envhidden);
      continue_gui_line();
      render_edited += draw_gui_checkbox("filter", tparams.tentfilter);
      render_edited += draw_gui_slider("pratio", tparams.pratio, 1, 64);
      render_edited += draw_gui_checkbox("denoise", tparams.denoise);
      end_gui_header();
      if (render_edited) {
        render_cancel();
        params = tparams;
        render_reset();
        if (render_preview()) set_image(glimage, render);
        render_start();
      }
    }
    if (draw_gui_header("tonemap")) {
      edited += draw_gui_slider("exposure", glparams.exposure, -5, 5);
      edited += draw_gui_checkbox("filmic", glparams.filmic);
      end_gui_header();
      if (edited) set_image(glimage, render);
    }
    draw_image_widgets(input, render, glparams);
    if (edit) {
      if (draw_scene_widgets(scene, selection, [&]() { render_cancel(); })) {
        render_reset();
        if (render_preview()) set_image(glimage, render);
        render_start();
      }
    }
  };
  callbacks.uiupdate = [&](const gui_input& input) {
    auto camera = scene.cameras[(std::size_t)params.camera];
    if (uiupdate_camera_params(input, camera)) {
      render_cancel();
      scene.cameras[(std::size_t)params.camera] = camera;
      render_reset();
      if (render_preview()) set_image(glimage, render);
      render_start();
    }
  };

  // run ui
  show_gui_window({1280 + 320, 720}, title, callbacks);

  // done
  render_cancel();
}

#if YOCTO_CUDA

// Open a window and show an scene via path tracing
void show_cutrace_gui(const string& title, const string& name,
    scene_data& scene, const trace_params& params_, bool print, bool edit) {
  // copy params and camera
  auto params = params_;

  // initialize context
  auto context = make_cutrace_context(params);

  // upload scene to the gpu
  auto cuscene = make_cutrace_scene(context, scene, params);

  // build bvh
  auto bvh = make_cutrace_bvh(context, cuscene, params);

  // init lights
  auto lights = make_cutrace_lights(context, scene, params);

  // fix renderer type if no lights
  // if (lights.lights.empty() && is_sampler_lit(params)) {
  //   params.sampler = trace_sampler_type::eyelight;
  // }

  // state
  auto state = make_cutrace_state(context, scene, params);

  // preview state
  auto pparams = params;
  pparams.resolution /= params.pratio;
  pparams.samples = 1;
  auto pstate     = make_cutrace_state(context, scene, pparams);

  // init state
  auto image = make_image(state.width, state.height, true);

  // opengl image
  auto glimage     = glimage_state{};
  auto glparams    = glimage_params{};
  glparams.tonemap = true;

  // top level combo
  auto names    = vector<string>{name};
  auto selected = 0;

  // camera names
  auto camera_names = scene.camera_names;
  if (camera_names.empty()) {
    for (auto idx : range(scene.cameras.size())) {
      camera_names.push_back("camera" + std::to_string(idx + 1));
    }
  }

  // render preview
  auto render_preview = [&]() -> bool {
    auto pparams = params;
    pparams.resolution /= params.pratio;
    pparams.samples = 1;
    reset_cutrace_state(context, pstate, scene, pparams);
    trace_start(context, pstate, cuscene, bvh, lights, scene, pparams);
    trace_samples(context, pstate, cuscene, bvh, lights, scene, pparams);
    auto preview = get_rendered_image(pstate);
    for (auto idx = 0; idx < state.width * state.height; idx++) {
      auto i = idx % image.width, j = idx / image.width;
      auto pi           = clamp(i / params.pratio, 0, preview.width - 1),
           pj           = clamp(j / params.pratio, 0, preview.height - 1);
      image.pixels[idx] = preview.pixels[pj * preview.width + pi];
    }
    return true;
  };

  // reset renderer
  auto render_reset = [&]() {
    reset_cutrace_state(context, state, scene, params);
    if (image.width != state.width || image.height != state.height)
      image = make_image(state.width, state.height, true);
  };

  // render samples synchronously
  auto render_samples = [&]() {
    if (state.samples >= params.samples) return false;
    if (state.samples == 0) {
      trace_start(context, state, cuscene, bvh, lights, scene, params);
    }
    trace_samples(context, state, cuscene, bvh, lights, scene, params);
    get_image(image, state);
    return true;
  };

  // prepare selection
  auto selection = scene_selection{};

  // callbacks
  auto callbacks = gui_callbacks{};
  callbacks.init = [&](const gui_input& input) {
    init_image(glimage);
    render_reset();
    if (render_preview()) set_image(glimage, image);
  };
  callbacks.clear = [&](const gui_input& input) { clear_image(glimage); };
  callbacks.draw  = [&](const gui_input& input) {
    update_image_params(input, image, glparams);
    draw_image(glimage, glparams);
    if (render_samples()) set_image(glimage, image);
  };
  callbacks.widgets = [&](const gui_input& input) {
    auto edited = 0;
    draw_gui_combobox("name", selected, names);
    auto current = state.samples;
    draw_gui_progressbar("sample", current, params.samples);
    if (draw_gui_header("render")) {
      auto edited  = 0;
      auto tparams = params;
      edited += draw_gui_combobox("camera", tparams.camera, camera_names);
      edited += draw_gui_slider("resolution", tparams.resolution, 180, 4096);
      edited += draw_gui_slider("samples", tparams.samples, 16, 4096);
      edited += draw_gui_combobox(
          "tracer", (int&)tparams.sampler, trace_sampler_names);
      edited += draw_gui_combobox(
          "false color", (int&)tparams.falsecolor, trace_falsecolor_names);
      edited += draw_gui_slider("bounces", tparams.bounces, 1, 128);
      edited += draw_gui_slider("batch", tparams.batch, 1, 16);
      edited += draw_gui_slider("clamp", tparams.clamp, 10, 1000);
      edited += draw_gui_checkbox("envhidden", tparams.envhidden);
      continue_gui_line();
      edited += draw_gui_checkbox("filter", tparams.tentfilter);
      edited += draw_gui_slider("pratio", tparams.pratio, 1, 64);
      edited += draw_gui_checkbox("denoise", tparams.denoise);
      end_gui_header();
      if (edited) {
        params = tparams;
        render_reset();
        if (render_preview()) set_image(glimage, image);
      }
    }
    if (draw_gui_header("tonemap")) {
      edited += draw_gui_slider("exposure", glparams.exposure, -5, 5);
      edited += draw_gui_checkbox("filmic", glparams.filmic);
      end_gui_header();
    }
    draw_image_widgets(input, image, glparams);
    if (edit) {
      if (draw_scene_widgets(scene, selection, [&]() {})) {
        render_reset();
        if (render_preview()) set_image(glimage, image);
      }
    }
  };
  callbacks.uiupdate = [&](const gui_input& input) {
    auto camera = scene.cameras[params.camera];
    if (uiupdate_camera_params(input, camera)) {
      scene.cameras[params.camera] = camera;
      update_cutrace_cameras(context, cuscene, scene, params);
      render_reset();
      if (render_preview()) set_image(glimage, image);
    }
  };

  // run ui
  show_gui_window({1280 + 320, 720}, title, callbacks);
}

#else

static void exit_nocuda() { throw std::runtime_error{"Cuda not linked"}; }

// Open a window and show an scene via path tracing
void show_cutrace_gui(const string&, const string&, scene_data&,
    const trace_params&, bool, bool) {
  exit_nocuda();
}

#endif

void show_shade_gui(const string& title, const string& name, scene_data& scene,
    const shade_params& params_, const glview_callback& widgets_callback,
    const glview_callback& uiupdate_callback,
    const glview_callback& update_callback) {
  // glscene
  auto glscene = glscene_state{};

  // draw params
  auto params = params_;

  // top level combo
  auto names    = vector<string>{name};
  auto selected = 0;

  // camera names
  auto camera_names = scene.camera_names;
  if (camera_names.empty()) {
    for (auto idx : range((int)scene.cameras.size())) {
      camera_names.push_back("camera" + std::to_string(idx + 1));
    }
  }

  // gpu updates
  auto updated_shapes   = vector<int>{};
  auto updated_textures = vector<int>{};

  // callbacks
  auto callbacks  = gui_callbacks{};
  callbacks.init  = [&](const gui_input&) { init_glscene(glscene, scene); };
  callbacks.clear = [&](const gui_input&) { clear_scene(glscene); };
  callbacks.draw  = [&](const gui_input& input) {
    draw_scene(glscene, scene, input.framebuffer, params);
  };
  callbacks.widgets = [&](const gui_input& input) {
    draw_gui_combobox("name", selected, names);
    if (draw_gui_header("shade")) {
      draw_gui_combobox("camera", params.camera, camera_names);
      draw_gui_checkbox("wireframe", params.wireframe);
      continue_gui_line();
      draw_gui_checkbox("faceted", params.faceted);
      continue_gui_line();
      draw_gui_checkbox("double sided", params.double_sided);
      draw_gui_combobox(
          "lighting", (int&)params.lighting, shade_lighting_names);
      draw_gui_slider("exposure", params.exposure, -10, 10);
      draw_gui_slider("gamma", params.gamma, 0.1f, 4);
      draw_gui_slider("near", params.near, 0.01f, 1.0f);
      draw_gui_slider("far", params.far, 1000.0f, 10000.0f);
      draw_gui_coloredit("background", params.background);
      end_gui_header();
    }
    // draw_scene_widgets(scene, selection, {});
    if (widgets_callback) {
      widgets_callback(input, updated_shapes, updated_textures);
      if (!updated_shapes.empty() || !updated_textures.empty()) {
        update_glscene(glscene, scene, updated_shapes, updated_textures);
        updated_shapes.clear();
        updated_textures.clear();
      }
    }
  };
  callbacks.update = [&](const gui_input& input) {
    if (update_callback) {
      update_callback(input, updated_shapes, updated_textures);
      if (!updated_shapes.empty() || !updated_textures.empty()) {
        update_glscene(glscene, scene, updated_shapes, updated_textures);
        updated_shapes.clear();
        updated_textures.clear();
      }
    }
  };
  callbacks.uiupdate = [&](const gui_input& input) {
    // handle mouse and keyboard for navigation
    if (uiupdate_callback) {
      uiupdate_callback(input, updated_shapes, updated_textures);
      if (!updated_shapes.empty() || !updated_textures.empty()) {
        update_glscene(glscene, scene, updated_shapes, updated_textures);
        updated_shapes.clear();
        updated_textures.clear();
      }
    }
    auto camera = scene.cameras.at((std::size_t)params.camera);
    if (uiupdate_camera_params(input, camera)) {
      scene.cameras.at((std::size_t)params.camera) = camera;
    }
  };

  // run ui
  show_gui_window({1280 + 320, 720}, title, callbacks);
}

}  // namespace yocto

// -----------------------------------------------------------------------------
// SCENE DRAWING
// -----------------------------------------------------------------------------
namespace yocto {

#ifndef _WIN32
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverlength-strings"
#endif

static const char* glscene_vertex =
    R"(
#version 330

layout(location = 0) in vec3 positions;           // vertex position (in mesh coordinate frame)
layout(location = 1) in vec3 normals;             // vertex normal (in mesh coordinate frame)
layout(location = 2) in vec2 texcoords;           // vertex texcoords
layout(location = 3) in vec4 colors;              // vertex color
layout(location = 4) in vec4 tangents;            // vertex tangent space

uniform mat4 frame;             // shape transform
uniform mat4 frameit;           // shape transform

uniform mat4 view;              // inverse of the camera frame (as a matrix)
uniform mat4 projection;        // camera projection

out vec3 position;              // [to fragment shader] vertex position (in world coordinate)
out vec3 normal;                // [to fragment shader] vertex normal (in world coordinate)
out vec2 texcoord;              // [to fragment shader] vertex texture coordinates
out vec4 scolor;                // [to fragment shader] vertex color
out vec4 tangsp;                // [to fragment shader] vertex tangent space

// main function
void main() {
  // copy values
  position = positions;
  normal = normals;
  tangsp = tangents;
  texcoord = texcoords;
  scolor = colors;

  // world projection
  position = (frame * vec4(position,1)).xyz;
  normal = (frameit * vec4(normal,0)).xyz;
  tangsp.xyz = (frame * vec4(tangsp.xyz,0)).xyz;

  // clip
  gl_Position = projection * view * vec4(position,1);
}
)";

static const char* glscene_fragment =
    R"(
#version 330

in vec3 position;  // [from vertex shader] position in world space
in vec3 normal;    // [from vertex shader] normal in world space
in vec2 texcoord;  // [from vertex shader] texcoord
in vec4 scolor;    // [from vertex shader] color
in vec4 tangsp;    // [from vertex shader] tangent space

uniform int element;
uniform bool unlit;
uniform bool faceted;
uniform vec4 highlight;
uniform bool double_sided;

uniform vec3 emission;            // material ke
uniform vec3 color;               // material kd
uniform float specular;           // material ks
uniform float metallic;           // material km
uniform float roughness;          // material rs
uniform float opacity;            // material op

uniform bool emission_tex_on;     // material ke texture on
uniform sampler2D emission_tex;   // material ke texture
uniform bool color_tex_on;        // material kd texture on
uniform sampler2D color_tex;      // material kd texture
uniform bool roughness_tex_on;    // material rs texture on
uniform sampler2D roughness_tex;  // material rs texture
uniform bool normalmap_tex_on;    // material normal texture on
uniform sampler2D normalmap_tex;  // material normal texture

uniform int  lighting;            // eyelight shading
uniform vec3 ambient;             // ambient light
uniform int  lights_num;          // number of lights
uniform vec3 lights_direction[16];// light positions
uniform vec3 lights_emission[16]; // light intensities

uniform mat4 frame;              // shape transform
uniform mat4 frameit;            // shape transform

uniform vec3 eye;              // camera position
uniform mat4 view;             // inverse of the camera frame (as a matrix)
uniform mat4 projection;       // camera projection

uniform float exposure;
uniform float gamma;

out vec4 frag_color;

float pif = 3.14159265;

struct shade_brdf {
  vec3  emission;
  vec3  diffuse;
  vec3  specular;
  float roughness;
  float opacity;
};

vec3 eval_brdf_color(vec3 value, sampler2D tex, bool tex_on) {
  vec3 result = value;
  if (tex_on) result *= texture(tex, texcoord).rgb;
  return result;
}
float eval_brdf_value(float value, sampler2D tex, bool tex_on) {
  float result = value;
  if (tex_on) result *= texture(tex, texcoord).r;
  return result;
}

shade_brdf eval_brdf() {
  vec4 emission_t = vec4(emission, 1);
  if (emission_tex_on) emission_t *= texture(emission_tex, texcoord);
  vec4 base_t = scolor * vec4(color, opacity);
  if (color_tex_on) base_t *= pow(texture(color_tex, texcoord), vec4(2.2,2.2,2.2,1));
  float metallic_t = metallic;
  float roughness_t = roughness;
  roughness_t = roughness_t * roughness_t;
  if (roughness_t < 0.03 * 0.03) roughness_t = 0.03 * 0.03;
  float specular_t = specular;

  // color?
  shade_brdf brdf;
  brdf.emission  = emission_t.xyz;
  brdf.diffuse   = base_t.xyz * (1 - metallic_t);
  brdf.specular  = specular_t * (base_t.xyz * metallic_t + vec3(0.04) * (1 - metallic_t));
  brdf.roughness = roughness_t;
  brdf.opacity   = base_t.w;
  return brdf;
}

vec3 eval_brdfcos(shade_brdf brdf, vec3 n, vec3 incoming, vec3 outgoing) {
  vec3 halfway = normalize(incoming+outgoing);
  float ndi = dot(incoming,n), ndo = dot(outgoing,n), ndh = dot(halfway,n);
  if(ndi<=0 || ndo <=0) return vec3(0);
  vec3 diff = ndi * brdf.diffuse / pif;
  if(ndh<=0) return diff;
  float cos2 = ndh * ndh;
  float tan2 = (1 - cos2) / cos2;
  float alpha2 = brdf.roughness * brdf.roughness;
  float d = alpha2 / (pif * cos2 * cos2 * (alpha2 + tan2) * (alpha2 + tan2));
  float lambda_o = (-1 + sqrt(1 + (1 - ndo * ndo) / (ndo * ndo))) / 2;
  float lambda_i = (-1 + sqrt(1 + (1 - ndi * ndi) / (ndi * ndi))) / 2;
  float g = 1 / (1 + lambda_o + lambda_i);
  vec3 spec = ndi * brdf.specular * d * g / (4*ndi*ndo);
  return diff+spec;
}

vec3 apply_normal_map(vec2 texcoord, vec3 normal, vec4 tangsp) {
  if(!normalmap_tex_on) return normal;
  vec3 tangu = normalize((frame * vec4(normalize(tangsp.xyz),0)).xyz);
  vec3 tangv = normalize(cross(normal, tangu));
  if(tangsp.w < 0) tangv = -tangv;
  vec3 texture = 2 * texture(normalmap_tex,texcoord).xyz - 1;
  // texture.y = -texture.y;
  return normalize( tangu * texture.x + tangv * texture.y + normal * texture.z );
}

vec3 triangle_normal(vec3 position) {
  vec3 fdx = dFdx(position);
  vec3 fdy = dFdy(position);
  return normalize((frame * vec4(normalize(cross(fdx, fdy)), 0)).xyz);
}

#define element_points 1
#define element_lines 2
#define element_triangles 3

vec3 eval_normal(vec3 outgoing) {
  vec3 norm;
  if (element == element_triangles) {
    if (faceted) {
      norm = triangle_normal(position);
    } else {
      norm = normalize(normal);
    }
    // apply normal map
    norm = apply_normal_map(texcoord, norm, tangsp);
    if (double_sided) norm = faceforward(norm, -outgoing, norm);
  }

  if (element == element_lines) {
    vec3 tangent = normalize(normal);
    norm         = normalize(outgoing - tangent * dot(outgoing, tangent));
  }

  return norm;
}

#define lighting_eyelight 0
#define lighting_camlight 1

// main
void main() {
  // view vector
  vec3 outgoing = normalize(eye - position);
  vec3 n = eval_normal(outgoing);

  // get material color from textures
  shade_brdf brdf = eval_brdf();
  if(brdf.opacity < 0.005) discard;

  if(unlit) {
    frag_color = vec4(brdf.emission + brdf.diffuse, brdf.opacity);
    return;
  }

  // emission
  vec3 radiance = brdf.emission;

  // check early exit
  if(brdf.diffuse != vec3(0,0,0) || brdf.specular != vec3(0,0,0)) {
    // eyelight shading
    if(lighting == lighting_eyelight) {
      vec3 incoming = outgoing;
      radiance += pif * eval_brdfcos(brdf, n, incoming, outgoing);
    }
    if(lighting == lighting_camlight) {
      // accumulate ambient
      radiance += ambient * brdf.diffuse;
      // foreach light
      for(int lid = 0; lid < lights_num; lid ++) {
        radiance += lights_emission[lid] *
          eval_brdfcos(brdf, n, lights_direction[lid], outgoing);
      }
    }
  }

  // final color correction
  radiance = pow(radiance * pow(2,exposure), vec3(1/gamma));

  // highlighting
  if(highlight.w > 0) {
    if(mod(int(gl_FragCoord.x)/4 + int(gl_FragCoord.y)/4, 2)  == 0)
        radiance = highlight.xyz * highlight.w + radiance * (1-highlight.w);
  }

  // output final color by setting gl_FragColor
  frag_color = vec4(radiance, brdf.opacity);
}
)";

#ifndef _WIN32
#pragma GCC diagnostic pop
#endif

// Create texture
static void set_texture(
    glscene_texture& gltexture, const texture_data& texture) {
  if (!gltexture.texture ||
      gltexture.width !=
          max(texture.pixelsb.size().x, texture.pixelsf.size().x) ||
      gltexture.height !=
          max(texture.pixelsb.size().y, texture.pixelsf.size().y)) {
    if (!gltexture.texture) glGenTextures(1, &gltexture.texture);
    glBindTexture(GL_TEXTURE_2D, gltexture.texture);
    if (!texture.pixelsb.empty()) {
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texture.pixelsb.size().x,
          texture.pixelsb.size().y, 0, GL_RGBA, GL_UNSIGNED_BYTE,
          texture.pixelsb.data());
    } else {
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texture.pixelsf.size().x,
          texture.pixelsf.size().y, 0, GL_RGBA, GL_FLOAT,
          texture.pixelsf.data());
    }
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(
        GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  } else {
    glBindTexture(GL_TEXTURE_2D, gltexture.texture);
    if (!texture.pixelsb.empty()) {
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, texture.pixelsb.size().x,
          texture.pixelsb.size().y, GL_RGBA, GL_UNSIGNED_BYTE,
          texture.pixelsb.data());
    } else {
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, texture.pixelsf.size().x,
          texture.pixelsf.size().y, GL_RGBA, GL_FLOAT, texture.pixelsf.data());
    }
    glGenerateMipmap(GL_TEXTURE_2D);
  }
}

// Clean texture
static void clear_texture(glscene_texture& gltexture) {
  if (gltexture.texture) {
    glDeleteTextures(1, &gltexture.texture);
    gltexture.texture = 0;
  }
}

// Create shape
static void set_shape(glscene_shape& glshape, const shape_data& shape) {
  auto set_vertex = [](uint& buffer, int& num, const auto& data,
                        const auto& def, int location) {
    if (data.empty()) {
      if (buffer) glDeleteBuffers(1, &buffer);
      buffer = 0;
      num    = 0;
      glDisableVertexAttribArray(location);
      if constexpr (sizeof(def) == sizeof(float))
        glVertexAttrib1f(location, (float)def);
      if constexpr (sizeof(def) == sizeof(vec2f))
        glVertexAttrib2fv(location, (float*)&def.x);
      if constexpr (sizeof(def) == sizeof(vec3f))
        glVertexAttrib3fv(location, (float*)&def.x);
      if constexpr (sizeof(def) == sizeof(vec4f))
        glVertexAttrib4fv(location, (float*)&def.x);
    } else {
      if (!buffer || (int)data.size() != num) {
        if (buffer) glDeleteBuffers(1, &buffer);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(data.front()),
            data.data(), GL_STATIC_DRAW);
        num = (int)data.size();
      } else {
        // we have enough space
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferSubData(GL_ARRAY_BUFFER, 0, data.size() * sizeof(data.front()),
            data.data());
      }
      glBindBuffer(GL_ARRAY_BUFFER, buffer);
      glEnableVertexAttribArray(location);
      glVertexAttribPointer(location, sizeof(data.front()) / sizeof(float),
          GL_FLOAT, false, 0, nullptr);
    }
  };

  auto set_indices = [](uint& buffer, int& num, const auto& data) {
    if (data.empty()) {
      if (buffer) glDeleteBuffers(1, &buffer);
      buffer = 0;
      num    = 0;
    } else {
      if (!buffer || (int)data.size() != num) {
        if (buffer) glDeleteBuffers(1, &buffer);
        glGenBuffers(1, &buffer);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
            data.size() * sizeof(data.front()), data.data(), GL_STATIC_DRAW);
        num = (int)data.size();
      } else {
        // we have enough space
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0,
            data.size() * sizeof(data.front()), data.data());
      }
    }
  };

  if (!glshape.vertexarray) glGenVertexArrays(1, &glshape.vertexarray);
  glBindVertexArray(glshape.vertexarray);
  set_indices(glshape.points, glshape.num_points, shape.points);
  set_indices(glshape.lines, glshape.num_lines, shape.lines);
  set_indices(glshape.triangles, glshape.num_triangles, shape.triangles);
  set_indices(
      glshape.quads, glshape.num_quads, quads_to_triangles(shape.quads));
  set_vertex(glshape.positions, glshape.num_positions, shape.positions,
      vec3f{0, 0, 0}, 0);
  set_vertex(
      glshape.normals, glshape.num_normals, shape.normals, vec3f{0, 0, 1}, 1);
  set_vertex(glshape.texcoords, glshape.num_texcoords, shape.texcoords,
      vec2f{0, 0}, 2);
  set_vertex(
      glshape.colors, glshape.num_colors, shape.colors, vec4f{1, 1, 1, 1}, 3);
  set_vertex(glshape.tangents, glshape.num_tangents, shape.tangents,
      vec4f{0, 0, 1, 1}, 4);
  glBindVertexArray(0);
}

// Clean shape
static void clear_shape(glscene_shape& glshape) {
  if (glshape.vertexarray) glDeleteVertexArrays(1, &glshape.vertexarray);
  if (glshape.positions) glDeleteBuffers(1, &glshape.positions);
  if (glshape.normals) glDeleteBuffers(1, &glshape.normals);
  if (glshape.texcoords) glDeleteBuffers(1, &glshape.texcoords);
  if (glshape.colors) glDeleteBuffers(1, &glshape.colors);
  if (glshape.tangents) glDeleteBuffers(1, &glshape.tangents);
  if (glshape.points) glDeleteBuffers(1, &glshape.points);
  if (glshape.lines) glDeleteBuffers(1, &glshape.lines);
  if (glshape.triangles) glDeleteBuffers(1, &glshape.triangles);
  if (glshape.quads) glDeleteBuffers(1, &glshape.quads);
  glshape = {};
  assert_glerror();
}

// init scene
static void init_glscene(glscene_state& glscene, const scene_data& ioscene) {
  // program
  set_program(glscene.program, glscene.vertex, glscene.fragment, glscene_vertex,
      glscene_fragment);

  // textures
  for (auto& iotexture : ioscene.textures) {
    auto& gltexture = glscene.textures.emplace_back();
    set_texture(gltexture, iotexture);
  }

  // shapes
  for (auto& ioshape : ioscene.shapes) {
    auto& glshape = glscene.shapes.emplace_back();
    set_shape(glshape, ioshape);
  }
}

// update scene
static void update_glscene(glscene_state& glscene, const scene_data& scene,
    const vector<int>& updated_shapes, const vector<int>& updated_textures) {
  for (auto shape_id : updated_shapes) {
    set_shape(glscene.shapes[(std::size_t)shape_id],
        scene.shapes[(std::size_t)shape_id]);
  }
  for (auto texture_id : updated_textures) {
    set_texture(glscene.textures[(std::size_t)texture_id],
        scene.textures[(std::size_t)texture_id]);
  }
}

// Clear an OpenGL scene
static void clear_scene(glscene_state& glscene) {
  for (auto& texture : glscene.textures) clear_texture(texture);
  for (auto& shape : glscene.shapes) clear_shape(shape);
  if (glscene.program) glDeleteProgram(glscene.program);
  if (glscene.vertex) glDeleteProgram(glscene.vertex);
  if (glscene.fragment) glDeleteProgram(glscene.fragment);
}

[[maybe_unused]] static void draw_shape(glscene_shape& shape) {
  if (shape.vertexarray == 0) return;
  glBindVertexArray(shape.vertexarray);

  if (shape.points) {
    glPointSize(shape.point_size);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.points);
    glDrawElements(
        GL_POINTS, (GLsizei)shape.num_points * 1, GL_UNSIGNED_INT, nullptr);
    glPointSize(shape.point_size);
  }
  if (shape.lines) {
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.lines);
    glDrawElements(
        GL_LINES, (GLsizei)shape.num_lines * 2, GL_UNSIGNED_INT, nullptr);
  }
  if (shape.triangles) {
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.triangles);
    glDrawElements(GL_TRIANGLES, (GLsizei)shape.num_triangles * 3,
        GL_UNSIGNED_INT, nullptr);
  }
  if (shape.quads) {
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.quads);
    glDrawElements(
        GL_TRIANGLES, (GLsizei)shape.num_quads * 3, GL_UNSIGNED_INT, nullptr);
  }

  glBindVertexArray(0);
  assert_glerror();
}

static void draw_scene(glscene_state& glscene, const scene_data& scene,
    vec4i viewport, const shade_params& params) {
  // check errors
  assert_glerror();

  // viewport and framebuffer
  glViewport(viewport.x, viewport.y, viewport.z, viewport.w);
  glClearColor(params.background.x, params.background.y, params.background.z,
      params.background.w);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST);

  // set program
  auto& program = glscene.program;
  glUseProgram(program);

  // camera
  auto& camera        = scene.cameras.at((std::size_t)params.camera);
  auto  camera_aspect = (float)viewport.z / (float)viewport.w;
  auto  camera_yfov =
      camera_aspect >= 0
           ? (2 * atan(camera.film / (camera_aspect * 2 * camera.lens)))
           : (2 * atan(camera.film / (2 * camera.lens)));
  auto view_matrix       = frame_to_mat(inverse(camera.frame));
  auto projection_matrix = perspective_mat(
      camera_yfov, camera_aspect, params.near, params.far);
  glUniform3f(glGetUniformLocation(program, "eye"), camera.frame.o.x,
      camera.frame.o.y, camera.frame.o.z);
  glUniformMatrix4fv(
      glGetUniformLocation(program, "view"), 1, false, &view_matrix.x.x);
  glUniformMatrix4fv(glGetUniformLocation(program, "projection"), 1, false,
      &projection_matrix.x.x);

  // params
  glUniform1f(glGetUniformLocation(program, "exposure"), params.exposure);
  glUniform1f(glGetUniformLocation(program, "gamma"), params.gamma);
  glUniform1i(glGetUniformLocation(program, "double_sided"),
      params.double_sided ? 1 : 0);

  static auto lights_direction = vector<vec3f>{normalize(vec3f{1, 1, 1}),
      normalize(vec3f{-1, 1, 1}), normalize(vec3f{-1, -1, 1}),
      normalize(vec3f{0.1f, 0.5f, -1})};
  static auto lights_emission  = vector<vec3f>{vec3f{pif / 2, pif / 2, pif / 2},
       vec3f{pif / 2, pif / 2, pif / 2}, vec3f{pif / 4, pif / 4, pif / 4},
       vec3f{pif / 4, pif / 4, pif / 4}};
  if (params.lighting == shade_lighting::camlight) {
    glUniform1i(glGetUniformLocation(program, "lighting"), 1);
    glUniform3f(glGetUniformLocation(program, "ambient"), 0, 0, 0);
    glUniform1i(glGetUniformLocation(program, "lights_num"),
        (int)lights_direction.size());
    for (auto lid : range((int)lights_direction.size())) {
      auto is        = std::to_string(lid);
      auto direction = transform_direction(
          camera.frame, lights_direction[(std::size_t)lid]);
      glUniform3f(glGetUniformLocation(
                      program, ("lights_direction[" + is + "]").c_str()),
          direction.x, direction.y, direction.z);
      glUniform3f(glGetUniformLocation(
                      program, ("lights_emission[" + is + "]").c_str()),
          lights_emission[(std::size_t)lid].x,
          lights_emission[(std::size_t)lid].y,
          lights_emission[(std::size_t)lid].z);
    }
  } else if (params.lighting == shade_lighting::eyelight) {
    glUniform1i(glGetUniformLocation(program, "lighting"), 0);
    glUniform1i(glGetUniformLocation(program, "lights_num"), 0);
  } else {
    throw std::invalid_argument{"unknown lighting type"};
  }

  // helper
  auto set_texture = [&glscene](uint program, const char* name,
                         const char* name_on, int texture_idx, int unit) {
    if (texture_idx >= 0) {
      auto& gltexture = glscene.textures.at((std::size_t)texture_idx);
      glActiveTexture(GL_TEXTURE0 + unit);
      glBindTexture(GL_TEXTURE_2D, gltexture.texture);
      glUniform1i(glGetUniformLocation(program, name), unit);
      glUniform1i(glGetUniformLocation(program, name_on), 1);
    } else {
      glActiveTexture(GL_TEXTURE0 + unit);
      glBindTexture(GL_TEXTURE_2D, 0);
      glUniform1i(glGetUniformLocation(program, name), unit);
      glUniform1i(glGetUniformLocation(program, name_on), 0);
    }
  };

  // draw instances
  if (params.wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
  for (auto& instance : scene.instances) {
    auto& glshape  = glscene.shapes.at((std::size_t)instance.shape);
    auto& material = scene.materials.at((std::size_t)instance.material);

    auto shape_xform     = frame_to_mat(instance.frame);
    auto shape_inv_xform = transpose(
        frame_to_mat(inverse(instance.frame, params.non_rigid_frames)));
    glUniformMatrix4fv(
        glGetUniformLocation(program, "frame"), 1, false, &shape_xform.x.x);
    glUniformMatrix4fv(glGetUniformLocation(program, "frameit"), 1, false,
        &shape_inv_xform.x.x);
    glUniform1i(glGetUniformLocation(program, "faceted"),
        (params.faceted || glshape.normals == 0) ? 1 : 0);

    glUniform1i(glGetUniformLocation(program, "unlit"), 0);
    glUniform3f(glGetUniformLocation(program, "emission"), material.emission.x,
        material.emission.y, material.emission.z);
    glUniform3f(glGetUniformLocation(program, "color"), material.color.x,
        material.color.y, material.color.z);
    glUniform1f(glGetUniformLocation(program, "specular"), 1);
    glUniform1f(glGetUniformLocation(program, "metallic"), material.metallic);
    glUniform1f(glGetUniformLocation(program, "roughness"), material.roughness);
    glUniform1f(glGetUniformLocation(program, "opacity"), material.opacity);
    if (material.type == material_type::matte ||
        material.type == material_type::transparent ||
        material.type == material_type::refractive ||
        material.type == material_type::subsurface ||
        material.type == material_type::volumetric) {
      glUniform1f(glGetUniformLocation(program, "specular"), 0);
    }
    if (material.type == material_type::reflective) {
      glUniform1f(glGetUniformLocation(program, "metallic"), 1);
    }
    glUniform1i(glGetUniformLocation(program, "double_sided"),
        params.double_sided ? 1 : 0);
    set_texture(
        program, "emission_tex", "emission_tex_on", material.emission_tex, 0);
    set_texture(program, "color_tex", "color_tex_on", material.color_tex, 1);
    set_texture(program, "roughness_tex", "roughness_tex_on",
        material.roughness_tex, 3);
    set_texture(
        program, "normalmap_tex", "normalmap_tex_on", material.normal_tex, 5);
    assert_glerror();

    if (glshape.points)
      glUniform1i(glGetUniformLocation(program, "element"), 1);
    if (glshape.lines) glUniform1i(glGetUniformLocation(program, "element"), 2);
    if (glshape.triangles)
      glUniform1i(glGetUniformLocation(program, "element"), 3);
    if (glshape.quads) glUniform1i(glGetUniformLocation(program, "element"), 3);
    assert_glerror();

    glBindVertexArray(glshape.vertexarray);
    if (glshape.points) {
      glPointSize(glshape.point_size);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glshape.points);
      glDrawElements(
          GL_POINTS, (GLsizei)glshape.num_points * 1, GL_UNSIGNED_INT, nullptr);
      glPointSize(glshape.point_size);
    }
    if (glshape.lines) {
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glshape.lines);
      glDrawElements(
          GL_LINES, (GLsizei)glshape.num_lines * 2, GL_UNSIGNED_INT, nullptr);
    }
    if (glshape.triangles) {
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glshape.triangles);
      glDrawElements(GL_TRIANGLES, (GLsizei)glshape.num_triangles * 3,
          GL_UNSIGNED_INT, nullptr);
    }
    if (glshape.quads) {
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, glshape.quads);
      glDrawElements(GL_TRIANGLES, (GLsizei)glshape.num_quads * 3,
          GL_UNSIGNED_INT, nullptr);
    }

    glBindVertexArray(0);
    assert_glerror();
  }
  if (params.wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

  // done
  glUseProgram(0);
}

}  // namespace yocto

#endif
