//
// # Yocto/TextureIO: Texture serialization
//
// Scene texture loading, saving and presets.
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

export module yocto.textureio;

import std.compat;
export import yocto.scene;
export import yocto.imageio;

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
  // TEXTURE IO
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Load/save a texture in the supported formats.
  texture_data load_texture(const string& filename);
  void save_texture(const string& filename, const texture_data& texture);

  // Make presets. Supported mostly in IO.
  texture_data make_texture_preset(const string& type);

  // Make presets. Supported mostly in IO.
  bool make_texture_preset(
      const string& filname, texture_data& texture, string& error);

  }  // namespace yocto
}
