//
// # Yocto/ShapeIO: Mesh serialization
//
// Mesh and face-varying mesh loading, saving and presets.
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

export module yocto.shapeio;

import std.compat;
export import yocto.shape;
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
  // SHAPE IO
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Load/save a shape
  shape_data load_shape(const string& filename, bool flip_texcoords = true);
  void       save_shape(const string& filename, const shape_data& shape,
            bool flip_texcoords = true, bool ascii = false);

  // Load/save a subdiv
  fvshape_data load_fvshape(const string& filename, bool flip_texcoords = true);
  void         save_fvshape(const string& filename, const fvshape_data& shape,
              bool flip_texcoords = true, bool ascii = false);

  // Make presets. Supported mostly in IO.
  shape_data   make_shape_preset(const string& type);
  fvshape_data make_fvshape_preset(const string& type);

  }  // namespace yocto
}
