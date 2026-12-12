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

#include <stb_image/stb_image.h>
#include <stb_image/stb_image_resize2.h>
#include <stb_image/stb_image_write.h>
#include <tinyexr/tinyexr.h>

#include "yocto_sceneio_internal.h"

namespace yocto {
using namespace sceneio_detail;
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
  auto ext = path_extension(filename);
  return ext == ".hdr" || ext == ".exr" || ext == ".pfm";
}

bool is_srgb_filename(const string& filename) {
  auto ext = path_extension(filename);
  return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
         ext == ".tga";
}

// Loads a float image.
image<vec4f> load_image(const string& filename) {
  auto ext = path_extension(filename);
  if (ext == ".exr" || ext == ".EXR") {
    auto buffer = load_binary(filename);
    auto width = 0, height = 0;
    auto pixels = (float*)nullptr;
    if (LoadEXRFromMemory(&pixels, &width, &height, buffer.data(),
            buffer.size(), nullptr) != 0)
      throw io_error{"cannot read " + filename};
    auto ret = image<vec4f>{{width, height}, (vec4f*)pixels};
    free(pixels);
    return ret;
  } else if (ext == ".hdr" || ext == ".HDR") {
    auto buffer = load_binary(filename);
    auto width = 0, height = 0, ncomp = 0;
    auto pixels = stbi_loadf_from_memory(
        buffer.data(), (int)buffer.size(), &width, &height, &ncomp, 4);
    if (pixels == nullptr) throw io_error{"cannot read " + filename};
    auto ret = image<vec4f>{{width, height}, (vec4f*)pixels};
    free(pixels);
    return ret;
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
    auto buffer = load_binary(filename);
    auto width = 0, height = 0, ncomp = 0;
    auto pixels = stbi_load_from_memory(
        buffer.data(), (int)buffer.size(), &width, &height, &ncomp, 4);
    if (pixels == nullptr) throw io_error{"cannot read " + filename};
    auto ret = image<vec4b>{{width, height}, (vec4b*)pixels};
    free(pixels);
    return ret;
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
    auto montage_size = vec2i{0, 0};
    for (auto& sub_image : sub_images) {
      montage_size = {montage_size.x + sub_image.size().x,
          max(montage_size.y, sub_image.size().y)};
    }
    auto composite = image<vec4f>(montage_size);
    auto pos       = 0;
    for (auto& sub_image : sub_images) {
      set_region(composite, sub_image, {pos, 0});
      pos += sub_image.size().x;
    }
    return composite;
  } else if (type == "images2") {
    auto sub_types  = vector<string>{"sky", "sunsky"};
    auto sub_images = vector<image<vec4f>>();
    for (auto& sub_type : sub_types)
      sub_images.push_back(make_image_preset(sub_type));
    auto montage_size = vec2i{0, 0};
    for (auto& sub_image : sub_images) {
      montage_size = {montage_size.x + sub_image.size().x,
          max(montage_size.y, sub_image.size().y)};
    }
    auto composite = image<vec4f>(montage_size);
    auto pos       = 0;
    for (auto& sub_image : sub_images) {
      set_region(composite, sub_image, {pos, 0});
      pos += sub_image.size().x;
    }
    return composite;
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
  // write data
  auto stbi_write_data = [](void* context, void* data, int size) {
    auto& buffer = *(vector<byte>*)context;
    buffer.insert(buffer.end(), (byte*)data, (byte*)data + size);
  };

  // grab data for low level apis
  auto [width, height] = image.size();
  auto num_channels    = 4;

  auto ext = path_extension(filename);
  if (ext == ".hdr" || ext == ".HDR") {
    auto buffer = vector<byte>{};
    if (!(bool)stbi_write_hdr_to_func(stbi_write_data, &buffer, width, height,
            num_channels, (const float*)image.data()))
      throw io_error{"cannot write " + filename};
    return save_binary(filename, buffer);
  } else if (ext == ".exr" || ext == ".EXR") {
    auto data  = (byte*)nullptr;
    auto count = (size_t)0;
    if (SaveEXRToMemory((const float*)image.data(), width, height, num_channels,
            1, &data, &count, nullptr) < 0)
      throw io_error{"cannot write " + filename};
    auto buffer = vector<byte>{data, data + count};
    free(data);
    return save_binary(filename, buffer);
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
  // write data
  auto stbi_write_data = [](void* context, void* data, int size) {
    auto& buffer = *(vector<byte>*)context;
    buffer.insert(buffer.end(), (byte*)data, (byte*)data + size);
  };

  // grab data for low level apis
  auto [width, height] = image.size();
  auto num_channels    = 4;

  auto ext = path_extension(filename);
  if (ext == ".hdr" || ext == ".HDR" || ext == ".exr" || ext == ".EXR") {
    return save_image(filename, byte_to_float(image));
  } else if (ext == ".png" || ext == ".PNG") {
    auto buffer = vector<byte>{};
    if (!(bool)stbi_write_png_to_func(stbi_write_data, &buffer, width, height,
            num_channels, (const byte*)image.data(), width * 4))
      throw io_error{"cannot write " + filename};
    return save_binary(filename, buffer);
  } else if (ext == ".jpg" || ext == ".JPG" || ext == ".jpeg" ||
             ext == ".JPEG") {
    auto buffer = vector<byte>{};
    if (!(bool)stbi_write_jpg_to_func(stbi_write_data, &buffer, width, height,
            num_channels, (const byte*)image.data(), 75))
      throw io_error{"cannot write " + filename};
    return save_binary(filename, buffer);
  } else if (ext == ".tga" || ext == ".TGA") {
    auto buffer = vector<byte>{};
    if (!(bool)stbi_write_tga_to_func(stbi_write_data, &buffer, width, height,
            num_channels, (const byte*)image.data()))
      throw io_error{"cannot write " + filename};
    return save_binary(filename, buffer);
  } else if (ext == ".bmp" || ext == ".BMP") {
    auto buffer = vector<byte>{};
    if (!(bool)stbi_write_bmp_to_func(stbi_write_data, &buffer, width, height,
            num_channels, (const byte*)image.data()))
      throw io_error{"cannot write " + filename};
    return save_binary(filename, buffer);
  } else {
    throw io_error{"unsupported format " + filename};
  }
}

}  // namespace yocto

// -----------------------------------------------------------------------------
// TEXTURE IO
// -----------------------------------------------------------------------------
namespace yocto {

// Loads/saves an image. Chooses hdr or ldr based on file name.
texture_data load_texture(const string& filename) {
  auto ext = path_extension(filename);
  if (ext == ".exr" || ext == ".EXR" || ext == ".hdr" || ext == ".HDR") {
    return {.pixelsf = load_image(filename)};
  } else if (ext == ".png" || ext == ".PNG" || ext == ".jpg" || ext == ".JPG" ||
             ext == ".jpeg" || ext == ".JPEG" || ext == ".tga" ||
             ext == ".TGA" || ext == ".bmp" || ext == ".BMP") {
    return {.pixelsb = load_imageb(filename)};
  } else if (ext == ".ypreset" || ext == ".YPRESET") {
    return make_texture_preset(filename);
  } else {
    throw io_error("unsupported format " + filename);
  }
}

// Saves an hdr image.
void save_texture(const string& filename, const texture_data& texture) {
  if (!texture.pixelsf.empty()) {
    save_image(filename, texture.pixelsf);
  } else {
    save_imageb(filename, texture.pixelsb);
  }
}

texture_data make_texture_preset(const string& type) {
  return image_to_texture(make_image_preset(type), !is_srgb_preset(type));
}

}  // namespace yocto
