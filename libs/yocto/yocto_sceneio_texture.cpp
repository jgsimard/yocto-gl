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

import std.compat;
import yocto.textureio;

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
