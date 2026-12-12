//
// # Yocto/ImageIO: Image serialization
//
// Image loading, saving, color-space classification and presets.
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

export module yocto.imageio;

import std.compat;
export import yocto.image;
export import yocto.fileio;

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
  // IMAGE IO
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Check if an image is HDR or LDR based on filename.
  bool is_linear_filename(const string& filename);
  bool is_srgb_filename(const string& filename);

  // Loads/saves a 4 channels float/byte image in linear/srgb color space.
  image<vec4f> load_image(const string& filename);
  void         save_image(const string& filename, const image<vec4f>& image);

  // Loads/saves a byte image.
  image<vec4b> load_imageb(const string& filename);
  void         save_imageb(const string& filename, const image<vec4b>& image);

  // Make presets. Supported mostly in IO.
  bool         is_linear_preset(const string& type_);
  bool         is_srgb_preset(const string& type_);
  image<vec4f> make_image_preset(const string& type);

  }  // namespace yocto
}
