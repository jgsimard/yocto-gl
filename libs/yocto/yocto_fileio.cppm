//
// # Yocto/FileIO: UTF-8 paths and file I/O
//
// Path operations and text/binary file loading and saving.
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

export module yocto.fileio;

import std.compat;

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
  // IO ERROR
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Error reported by the I/O components.
  struct io_error : std::runtime_error {
    using std::runtime_error::runtime_error;
  };

  }  // namespace yocto

  // -----------------------------------------------------------------------------
  // FILE IO
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Using directive
  using byte = unsigned char;

  // Load/save a text file
  string load_text(const string& filename);
  void   save_text(const string& filename, const string& str);

  // Load/save a binary file
  vector<byte> load_binary(const string& filename);
  void         save_binary(const string& filename, const vector<byte>& data);

  }  // namespace yocto

  // -----------------------------------------------------------------------------
  // PATH HELPERS
  // -----------------------------------------------------------------------------
  namespace yocto {

  // Get directory name (not including /)
  string path_dirname(const string& path);

  // Get filename without directory and extension.
  string path_basename(const string& path);

  // Get extension
  string path_extension(const string& path);

  // Get path normalized
  string path_normalized(const string& path);

  // Check if a path exists.
  bool path_exists(const string& path);

  // Replace the extension of a file
  string replace_extension(const string& path, const string& extension);

  // Create a directory and all missing parent directories if needed
  void make_directory(const string& path);

  }  // namespace yocto
}
