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

#include <stb_image.h>
#include <stb_image_resize2.h>
#include <stb_image_write.h>
#include <OpenEXR/openexr.h>

#include "yocto_fileio_internal.h"

import yocto.imageio;

namespace yocto {
using namespace fileio_detail;
using std::unique_ptr;
using namespace std::string_literals;
}  // namespace yocto

// -----------------------------------------------------------------------------
// IMAGE IO
// -----------------------------------------------------------------------------
namespace yocto {

// Check if an image is HDR based on filename.
bool is_hdr_filename(const string& filename) {
  auto ext = path_extension(filename);
  return ext == ".hdr" || ext == ".exr" || ext == ".pfm";
}

bool is_ldr_filename(const string& filename) {
  auto ext = path_extension(filename);
  return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
         ext == ".tga";
}

// Check if an image is linear/sRGB based on filename.
bool is_linear_filename(const string& filename) {
  return is_hdr_filename(filename);
}

bool is_srgb_filename(const string& filename) {
  return is_ldr_filename(filename);
}

// Shared stb loading and ownership for byte and float pixels.
template <typename Pixel, typename Loader>
static image<Pixel> load_stbi_image(const string& filename, Loader loader) {
  auto buffer = load_binary(filename);
  auto width = 0, height = 0, ncomp = 0;
  auto pixels = unique_ptr<void, decltype(&stbi_image_free)>{
      loader(buffer.data(), (int)buffer.size(), &width, &height, &ncomp, 4),
      stbi_image_free};
  if (!pixels) throw io_error{"cannot read " + filename};
  return image<Pixel>{{width, height},
      std::span{(const Pixel*)pixels.get(), (size_t)width * (size_t)height}};
}

// Shared stb writing for encoders with optional trailing arguments.
static void append_image_data(void* context, void* data, int size) {
  auto& buffer = *(vector<byte>*)context;
  buffer.insert(buffer.end(), (byte*)data, (byte*)data + size);
}

template <typename Writer, typename Scalar, typename... Args>
static void save_stbi_image(const string& filename, Writer writer, int width,
    int height, const Scalar* pixels, Args... args) {
  auto buffer = vector<byte>{};
  if (!writer(append_image_data, &buffer, width, height, 4, pixels, args...))
    throw io_error{"cannot write " + filename};
  save_binary(filename, buffer);
}

// Own the native EXR resources while converting directly to interleaved RGBA.
struct exr_file {
  exr_context_t context = nullptr;
  ~exr_file() {
    if (context) exr_finish(&context);
  }
};
struct exr_decoder {
  exr_const_context_t   context;
  exr_decode_pipeline_t pipeline = {};
  explicit exr_decoder(exr_const_context_t ctx) : context{ctx} {
    pipeline.pipe_size = sizeof(pipeline);
  }
  ~exr_decoder() { exr_decoding_destroy(context, &pipeline); }
};
struct exr_encoder {
  exr_const_context_t   context;
  exr_encode_pipeline_t pipeline = {};
  explicit exr_encoder(exr_const_context_t ctx) : context{ctx} {
    pipeline.pipe_size = sizeof(pipeline);
  }
  ~exr_encoder() { exr_encoding_destroy(context, &pipeline); }
};

static image<vec4f> load_exr_image(const string& filename) {
  auto check = [&](exr_result_t result) {
    if (result != EXR_ERR_SUCCESS) throw io_error{"cannot read " + filename};
  };
  auto options = exr_context_initializer_t EXR_DEFAULT_CONTEXT_INITIALIZER;
  options.error_handler_fn = [](exr_const_context_t, exr_result_t,
                                 const char*) {};
  auto file                = exr_file{};
  check(exr_start_read(&file.context, filename.c_str(), &options));
  auto window = exr_attr_box2i_t{};
  check(exr_get_data_window(file.context, 0, &window));
  auto width  = (int64_t)window.max.x - window.min.x + 1;
  auto height = (int64_t)window.max.y - window.min.y + 1;
  if (width <= 0 || height <= 0 ||
      width > std::numeric_limits<int32_t>::max() / (int)sizeof(vec4f) ||
      height > std::numeric_limits<int>::max())
    throw io_error{"invalid EXR dimensions " + filename};
  auto pixels  = image<vec4f>{{(int)width, (int)height}, {0, 0, 0, 1}};
  auto storage = exr_storage_t{};
  check(exr_get_storage(file.context, 0, &storage));
  auto  decoder     = exr_decoder{file.context};
  auto& pipeline    = decoder.pipeline;
  auto  initialized = false;
  auto  grayscale   = false;
  auto  decode      = [&](const exr_chunk_info_t& chunk, int x, int y) {
    if (!initialized) {
      check(exr_decoding_initialize(file.context, 0, &chunk, &pipeline));
      grayscale = pipeline.channel_count == 1;
    } else {
      check(exr_decoding_update(file.context, 0, &chunk, &pipeline));
    }
    auto rgb = 0;
    for (auto i = 0; i < pipeline.channel_count; i++) {
      auto& channel         = pipeline.channels[i];
      auto  name            = std::string_view{channel.channel_name};
      auto  offset          = grayscale || name == "R" ? 0
                                    : name == "G"            ? 1
                                    : name == "B"            ? 2
                                    : name == "A"            ? 3
                                                             : -1;
      channel.decode_to_ptr = nullptr;
      if (offset < 0) continue;
      if (channel.x_samples != 1 || channel.y_samples != 1)
        throw io_error{"unsupported EXR channel sampling " + filename};
      if (offset < 3) rgb |= 1 << offset;
      channel.user_bytes_per_element = sizeof(float);
      channel.user_data_type         = EXR_PIXEL_FLOAT;
      channel.user_pixel_stride      = sizeof(vec4f);
      channel.user_line_stride =
          (std::int32_t)((unsigned long)((int)width) * sizeof(vec4f));
      channel.decode_to_ptr =
          (uint8_t*)(pixels.data() + (size_t)y * (std::size_t)width + x) +
          (unsigned long)offset * sizeof(float);
    }
    if (!grayscale && rgb != 7)
      throw io_error{"missing EXR RGB channels " + filename};
    if (!initialized) {
      check(exr_decoding_choose_default_routines(file.context, 0, &pipeline));
      initialized = true;
    }
    check(exr_decoding_run(file.context, 0, &pipeline));
  };
  if (storage == EXR_STORAGE_SCANLINE) {
    auto y = (int64_t)window.min.y;
    while (y <= window.max.y) {
      auto chunk = exr_chunk_info_t{};
      check(exr_read_scanline_chunk_info(file.context, 0, (int)y, &chunk));
      decode(chunk, 0, (int)(y - window.min.y));
      y += chunk.height;
    }
  } else if (storage == EXR_STORAGE_TILED) {
    auto tiles_x = int32_t{}, tiles_y = int32_t{};
    auto tile_width = int32_t{}, tile_height = int32_t{};
    check(exr_get_tile_counts(file.context, 0, 0, 0, &tiles_x, &tiles_y));
    check(exr_get_tile_sizes(file.context, 0, 0, 0, &tile_width, &tile_height));
    for (auto y = 0; y < tiles_y; y++)
      for (auto x = 0; x < tiles_x; x++) {
        auto chunk = exr_chunk_info_t{};
        check(exr_read_tile_chunk_info(file.context, 0, x, y, 0, 0, &chunk));
        decode(chunk, x * tile_width, y * tile_height);
      }
  } else {
    throw io_error{"unsupported EXR storage " + filename};
  }
  if (grayscale)
    for (auto& pixel : pixels)
      pixel = vec4f{pixel.x, pixel.x, pixel.x, pixel.x};
  return pixels;
}

static void save_exr_image(const string& filename, const image<vec4f>& pixels) {
  auto [width, height] = pixels.size();
  if (width <= 0 || height <= 0 ||
      width > std::numeric_limits<int32_t>::max() / (int)sizeof(vec4f))
    throw io_error{"invalid EXR dimensions " + filename};
  auto check = [&](exr_result_t result) {
    if (result != EXR_ERR_SUCCESS) throw io_error{"cannot write " + filename};
  };
  auto options = exr_context_initializer_t EXR_DEFAULT_CONTEXT_INITIALIZER;
  options.error_handler_fn = [](exr_const_context_t, exr_result_t,
                                 const char*) {};
  auto file                = exr_file{};
  check(exr_start_write(
      &file.context, filename.c_str(), EXR_WRITE_FILE_DIRECTLY, &options));
  auto part = 0;
  check(exr_add_part(file.context, nullptr, EXR_STORAGE_SCANLINE, &part));
  check(exr_initialize_required_attr_simple(file.context, part, width, height,
      width < 16 && height < 16 ? EXR_COMPRESSION_NONE : EXR_COMPRESSION_ZIP));
  check(exr_set_zip_compression_level(file.context, part, 6));
  for (auto name : {"A", "B", "G", "R"})
    check(exr_add_channel(file.context, part, name, EXR_PIXEL_HALF,
        EXR_PERCEPTUALLY_LOGARITHMIC, 1, 1));
  check(exr_write_header(file.context));
  {
    auto  encoder     = exr_encoder{file.context};
    auto& pipeline    = encoder.pipeline;
    auto  initialized = false;
    for (auto y = 0; y < height;) {
      auto chunk = exr_chunk_info_t{};
      check(exr_write_scanline_chunk_info(file.context, part, y, &chunk));
      if (!initialized)
        check(exr_encoding_initialize(file.context, part, &chunk, &pipeline));
      else
        check(exr_encoding_update(file.context, part, &chunk, &pipeline));
      for (auto i = 0; i < pipeline.channel_count; i++) {
        auto& channel = pipeline.channels[i];
        auto  name    = std::string_view{channel.channel_name};
        auto  offset  = name == "R" ? 0 : name == "G" ? 1 : name == "B" ? 2 : 3;
        channel.user_bytes_per_element = sizeof(float);
        channel.user_data_type         = EXR_PIXEL_FLOAT;
        channel.user_pixel_stride      = sizeof(vec4f);
        channel.user_line_stride =
            (std::int32_t)((unsigned long)width * sizeof(vec4f));
        channel.encode_from_ptr =
            (const uint8_t*)(pixels.data() + (size_t)y * (std::size_t)width) +
            (unsigned long)offset * sizeof(float);
      }
      if (!initialized) {
        check(exr_encoding_choose_default_routines(
            file.context, part, &pipeline));
        initialized = true;
      }
      check(exr_encoding_run(file.context, part, &pipeline));
      y += chunk.height;
    }
  }
  check(exr_finish(&file.context));
}

// Loads a float image.
image<vec4f> load_image(const string& filename) {
  auto ext = path_extension(filename);
  if (ext == ".exr" || ext == ".EXR") {
    return load_exr_image(filename);
  } else if (ext == ".hdr" || ext == ".HDR") {
    return load_stbi_image<vec4f>(filename, stbi_loadf_from_memory);
  } else if (ext == ".png" || ext == ".PNG" || ext == ".jpg" || ext == ".JPG" ||
             ext == ".jpeg" || ext == ".JPEG" || ext == ".tga" ||
             ext == ".TGA" || ext == ".bmp" || ext == ".BMP") {
    return byte_to_float(load_imageb(filename));
  } else if (ext == ".ypreset" || ext == ".YPRESET") {
    auto ret = make_image_preset(filename);
    return is_srgb_preset(filename) ? srgb_to_rgb(ret) : ret;
  } else {
    throw io_error{"unsupported format " + filename};
  }
}

// Loads a byte image.
image<vec4b> load_imageb(const string& filename) {
  auto ext = path_extension(filename);
  if (ext == ".exr" || ext == ".EXR" || ext == ".hdr" || ext == ".HDR") {
    return float_to_byte(load_image(filename));
  } else if (ext == ".png" || ext == ".PNG" || ext == ".jpg" || ext == ".JPG" ||
             ext == ".jpeg" || ext == ".JPEG" || ext == ".tga" ||
             ext == ".TGA" || ext == ".bmp" || ext == ".BMP") {
    return load_stbi_image<vec4b>(filename, stbi_load_from_memory);
  } else if (ext == ".ypreset" || ext == ".YPRESET") {
    return float_to_byte(load_image(filename));
  } else {
    throw io_error{"unsupported format " + filename};
  }
}

bool is_linear_preset(const string& type_) {
  auto type = path_basename(type_);
  return type.find("sky") != string::npos;
}
bool is_srgb_preset(const string& type_) {
  auto type = path_basename(type_);
  return type.find("sky") == string::npos;
}

// Assemble preset images in a horizontal row.
static image<vec4f> make_image_montage(const vector<image<vec4f>>& images) {
  auto montage_size = vec2i{0, 0};
  for (auto& image : images) {
    montage_size = {
        montage_size.x + image.size().x, max(montage_size.y, image.size().y)};
  }
  auto composite = image<vec4f>(montage_size);
  auto pos       = 0;
  for (auto& image : images) {
    set_region(composite, image, {pos, 0});
    pos += image.size().x;
  }
  return composite;
}

image<vec4f> make_image_preset(const string& type_) {
  auto type    = path_basename(type_);
  auto extents = vec2i{1024, 1024};
  if (type.find("sky") != string::npos) extents = {2048, 1024};
  if (type.find("images2") != string::npos) extents = {2048, 1024};
  if (type == "grid") {
    return make_grid(extents);
  } else if (type == "checker") {
    return make_checker(extents);
  } else if (type == "bumps") {
    return make_bumps(extents);
  } else if (type == "uvramp") {
    return make_uvramp(extents);
  } else if (type == "gammaramp") {
    return make_gammaramp(extents);
  } else if (type == "uvgrid") {
    return make_uvgrid(extents);
  } else if (type == "colormapramp") {
    return make_colormapramp(extents);
  } else if (type == "sky") {
    return make_sunsky(
        extents, pif / 4, 3.0f, false, 1.0f, 1.0f, vec3f{0.7f, 0.7f, 0.7f});
  } else if (type == "sunsky") {
    return make_sunsky(
        extents, pif / 4, 3.0f, true, 1.0f, 1.0f, vec3f{0.7f, 0.7f, 0.7f});
  } else if (type == "bump-normal") {
    return make_bumps(extents);
    // TODO(fabio): fix color space
    // img   = srgb_to_rgb(bump_to_normal(img, 0.05f));
  } else if (type == "images1") {
    auto sub_types  = vector<string>{"grid", "uvgrid", "checker", "gammaramp",
         "bumps", "bump-normal", "noise", "fbm", "blackbodyramp"};
    auto sub_images = vector<image<vec4f>>();
    for (auto& sub_type : sub_types)
      sub_images.push_back(make_image_preset(sub_type));
    return make_image_montage(sub_images);
  } else if (type == "images2") {
    auto sub_types  = vector<string>{"sky", "sunsky"};
    auto sub_images = vector<image<vec4f>>();
    for (auto& sub_type : sub_types)
      sub_images.push_back(make_image_preset(sub_type));
    return make_image_montage(sub_images);
  } else if (type == "test-floor") {
    return add_border(make_grid(extents), 0.0025f);
  } else if (type == "test-grid") {
    return make_grid(extents);
  } else if (type == "test-checker") {
    return make_checker(extents);
  } else if (type == "test-bumps") {
    return make_bumps(extents);
  } else if (type == "test-uvramp") {
    return make_uvramp(extents);
  } else if (type == "test-gammaramp") {
    return make_gammaramp(extents);
  } else if (type == "test-colormapramp") {
    return make_colormapramp(extents);
    // TODO(fabio): fix color space
    // img   = srgb_to_rgb(img);
  } else if (type == "test-uvgrid") {
    return make_uvgrid(extents);
  } else if (type == "test-sky") {
    return make_sunsky(
        extents, pif / 4, 3.0f, false, 1.0f, 1.0f, vec3f{0.7f, 0.7f, 0.7f});
  } else if (type == "test-sunsky") {
    return make_sunsky(
        extents, pif / 4, 3.0f, true, 1.0f, 1.0f, vec3f{0.7f, 0.7f, 0.7f});
  } else if (type == "test-bumps-normal") {
    return bump_to_normal(make_bumps(extents), 0.05f);
  } else if (type == "test-bumps-displacement") {
    return make_bumps(extents);
    // TODO(fabio): fix color space
    // img   = srgb_to_rgb(img);
  } else if (type == "test-checker-opacity") {
    return make_checker(extents, 1.0f, vec4f{1, 1, 1, 1}, vec4f{0, 0, 0, 0});
  } else if (type == "test-grid-opacity") {
    return make_grid(extents, 1.0f, vec4f{1, 1, 1, 1}, vec4f{0, 0, 0, 0});
  } else {
    throw io_error{"unknown preset " + type};
  }
}

// Saves a float image.
void save_image(const string& filename, const image<vec4f>& image) {
  // grab data for low level apis
  auto [width, height] = image.size();

  auto ext = path_extension(filename);
  if (ext == ".hdr" || ext == ".HDR") {
    return save_stbi_image(filename, stbi_write_hdr_to_func, width, height,
        (const float*)image.data());
  } else if (ext == ".exr" || ext == ".EXR") {
    return save_exr_image(filename, image);
  } else if (ext == ".png" || ext == ".PNG" || ext == ".jpg" || ext == ".JPG" ||
             ext == ".jpeg" || ext == ".JPEG" || ext == ".tga" ||
             ext == ".TGA" || ext == ".bmp" || ext == ".BMP") {
    return save_imageb(filename, float_to_byte(image));
  } else {
    throw io_error{"unsupported format " + filename};
  }
}

// Saves a byte image.
void save_imageb(const string& filename, const image<vec4b>& image) {
  // grab data for low level apis
  auto [width, height] = image.size();

  auto ext = path_extension(filename);
  if (ext == ".hdr" || ext == ".HDR" || ext == ".exr" || ext == ".EXR") {
    return save_image(filename, byte_to_float(image));
  } else if (ext == ".png" || ext == ".PNG") {
    return save_stbi_image(filename, stbi_write_png_to_func, width, height,
        (const byte*)image.data(), width * 4);
  } else if (ext == ".jpg" || ext == ".JPG" || ext == ".jpeg" ||
             ext == ".JPEG") {
    return save_stbi_image(filename, stbi_write_jpg_to_func, width, height,
        (const byte*)image.data(), 75);
  } else if (ext == ".tga" || ext == ".TGA") {
    return save_stbi_image(filename, stbi_write_tga_to_func, width, height,
        (const byte*)image.data());
  } else if (ext == ".bmp" || ext == ".BMP") {
    return save_stbi_image(filename, stbi_write_bmp_to_func, width, height,
        (const byte*)image.data());
  } else {
    throw io_error{"unsupported format " + filename};
  }
}

}  // namespace yocto
