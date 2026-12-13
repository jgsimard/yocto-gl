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

#include <cstdio>  // SEEK_SET, SEEK_END and platform file APIs

#include "yocto_fileio_internal.h"

namespace yocto {
using namespace fileio_detail;
}  // namespace yocto

// -----------------------------------------------------------------------------
// PATH HELPERS
// -----------------------------------------------------------------------------
namespace yocto {

// Normalize a path
string path_normalized(const string& path) { return to_string(to_path(path)); }

// Get directory name (not including /)
string path_dirname(const string& path) {
  return to_string(to_path(path).parent_path());
}

// Get filename without directory and extension.
string path_basename(const string& path) {
  return to_string(to_path(path).stem());
}

// Get extension
string path_extension(const string& path) {
  return to_string(to_path(path).extension());
}

// Check if a file can be opened for reading.
bool path_exists(const string& path) { return exists(to_path(path)); }

// Replace the extension of a file
string replace_extension(const string& path, const string& extension) {
  auto ext = to_path(extension).extension();
  return to_string(to_path(path).replace_extension(ext));
}

// Create a directory and all missing parent directories if needed
void make_directory(const string& path) {
  if (path_exists(path)) return;
  try {
    create_directories(to_path(path));
  } catch (...) {
    throw io_error{"cannot create directory " + path};
  }
}

bool make_directory(const string& path, string& error) {
  try {
    make_directory(path);
    return true;
  } catch (...) {
    error = "cannot create directory " + path;
    return false;
  }
}

}  // namespace yocto

// -----------------------------------------------------------------------------
// FILE IO
// -----------------------------------------------------------------------------
namespace yocto {

// Opens a file with a utf8 file name
static FILE* fopen_utf8(const char* filename, const char* mode) {
#ifdef _WIN32
  auto path8    = std::filesystem::u8path(filename);
  auto str_mode = string{mode};
  auto wmode    = std::wstring(str_mode.begin(), str_mode.end());
  return _wfopen(path8.c_str(), wmode.c_str());
#else
  return fopen(filename, mode);
#endif
}

// Opens a file with utf8 filename
FILE* fopen_utf8(const string& filename, const string& mode) {
  return fopen_utf8(filename.c_str(), mode.c_str());
}

// Load a text file
string load_text(const string& filename) {
  // https://stackoverflow.com/questions/174531/how-to-read-the-content-of-a-file-to-a-string-in-c
  auto fs = fopen_utf8(filename.c_str(), "rb");
  if (fs == nullptr) throw io_error("cannot open " + filename);
  auto length = long{0};
  if (fseek(fs, 0, SEEK_END) != 0 || (length = ftell(fs)) < 0 ||
      fseek(fs, 0, SEEK_SET) != 0) {
    fclose(fs);
    throw io_error("cannot read " + filename);
  }
  auto byte_count = (std::size_t)length;
  auto str        = string(byte_count, '\0');
  if (fread(str.data(), 1, byte_count, fs) != byte_count) {
    fclose(fs);
    throw io_error("cannot read " + filename);
  }
  fclose(fs);
  return str;
}

// Save a text file
void save_text(const string& filename, const string& str) {
  auto fs = fopen_utf8(filename.c_str(), "wt");
  if (fs == nullptr) throw io_error("cannot create " + filename);
  if (fprintf(fs, "%s", str.c_str()) < 0) {
    fclose(fs);
    throw io_error("cannot write " + filename);
  }
  fclose(fs);
}

// Load a binary file
vector<byte> load_binary(const string& filename) {
  // https://stackoverflow.com/questions/174531/how-to-read-the-content-of-a-file-to-a-string-in-c
  auto fs = fopen_utf8(filename.c_str(), "rb");
  if (fs == nullptr) throw io_error("cannot open " + filename);
  auto length = long{0};
  if (fseek(fs, 0, SEEK_END) != 0 || (length = ftell(fs)) < 0 ||
      fseek(fs, 0, SEEK_SET) != 0) {
    fclose(fs);
    throw io_error("cannot read " + filename);
  }
  auto byte_count = (std::size_t)length;
  auto data       = vector<byte>(byte_count);
  if (fread(data.data(), 1, byte_count, fs) != byte_count) {
    fclose(fs);
    throw io_error("cannot read " + filename);
  }
  fclose(fs);
  return data;
}

// Save a binary file
void save_binary(const string& filename, const vector<byte>& data) {
  auto fs = fopen_utf8(filename.c_str(), "wb");
  if (fs == nullptr) throw io_error("cannot create " + filename);
  if (fwrite(data.data(), 1, data.size(), fs) != data.size()) {
    fclose(fs);
    throw io_error("cannot write " + filename);
  }
  fclose(fs);
}

}  // namespace yocto
