// Private types and inline helpers shared by PBRT loading and saving.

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

module;

#include <cstdio>

export module yocto.pbrtio_detail;

import std.compat;

export namespace yocto::pbrtio_detail {

using std::array;
using std::pair;
using std::string;
using std::string_view;
using std::unordered_map;
using std::vector;
using namespace std::string_literals;
using namespace std::string_view_literals;
using std::cos;
using std::sin;

// Opens a file with a utf8 file name
inline FILE* fopen_utf8(const char* filename, const char* mode) {
#ifdef _WIN32
  auto path8    = std::filesystem::u8path(filename);
  auto str_mode = string{mode};
  auto wmode    = std::wstring(str_mode.begin(), str_mode.end());
  return _wfopen(path8.c_str(), wmode.c_str());
#else
  return fopen(filename, mode);
#endif
}

// Load a text file
inline bool load_text(const string& filename, string& str, string& error) {
  // https://stackoverflow.com/questions/174531/how-to-read-the-content-of-a-file-to-a-string-in-c
  auto fs = fopen_utf8(filename.c_str(), "rb");
  if (fs == nullptr) {
    error = "cannot open " + filename;
    return false;
  }
  auto length = long{0};
  if (fseek(fs, 0, SEEK_END) != 0 || (length = ftell(fs)) < 0 ||
      fseek(fs, 0, SEEK_SET) != 0) {
    fclose(fs);
    error = "cannot read " + filename;
    return false;
  }
  auto byte_count = (std::size_t)length;
  str             = string(byte_count, '\0');
  if (fread(str.data(), 1, byte_count, fs) != byte_count) {
    fclose(fs);
    error = "cannot read " + filename;
    return false;
  }
  fclose(fs);
  return true;
}

// Save a text file
inline bool save_text(
    const string& filename, const string& str, string& error) {
  auto fs = fopen_utf8(filename.c_str(), "wt");
  if (fs == nullptr) {
    error = "cannot create " + filename;
    return false;
  }
  if (fprintf(fs, "%s", str.c_str()) < 0) {
    fclose(fs);
    error = "cannot write " + filename;
    return false;
  }
  fclose(fs);
  return true;
}

// Make a path from a utf8 string
inline std::filesystem::path to_path(const string& filename) {
  auto filename8 = std::u8string(
      (const char8_t*)filename.data(), filename.size());
  return std::filesystem::path(filename8);
}

// Make a utf8 string from a path
inline string to_string(const std::filesystem::path& path) {
  auto string8 = path.u8string();
  return string((char*)string8.data(), string8.size());
}

// Get directory name (not including /)
inline string path_dirname(const string& filename) {
  return to_string(to_path(filename).parent_path());
}

// Get filename without directory.
inline string path_filename(const string& filename) {
  return to_string(to_path(filename).filename());
}

// Joins paths
inline string path_join(const string& patha, const string& pathb) {
  return to_string(to_path(patha) / to_path(pathb));
}

inline array<float, 3> neg(const array<float, 3>& a) {
  return {-a[0], -a[1], -a[2]};
}
inline array<float, 3> add(const array<float, 3>& a, const array<float, 3>& b) {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
inline array<float, 3> sub(const array<float, 3>& a, const array<float, 3>& b) {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
inline array<float, 3> mul(const array<float, 3>& a, float b) {
  return {a[0] * b, a[1] * b, a[2] * b};
}
inline array<float, 3> div(const array<float, 3>& a, float b) {
  return {a[0] / b, a[1] / b, a[2] / b};
}

inline float dot(const array<float, 3>& a, const array<float, 3>& b) {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
inline array<float, 3> cross(
    const array<float, 3>& a, const array<float, 3>& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
      a[0] * b[1] - a[1] * b[0]};
}
inline float length(const array<float, 3>& a) { return sqrt(dot(a, a)); }
inline array<float, 3> normalize(const array<float, 3>& a) {
  auto l = length(a);
  return (l != 0) ? div(a, l) : a;
}

inline array<array<float, 3>, 4> lookat_frame(const array<float, 3>& eye,
    const array<float, 3>& center, const array<float, 3>& up,
    bool inv_xz = false) {
  auto w = normalize(sub(eye, center));
  auto u = normalize(cross(up, w));
  auto v = normalize(cross(w, u));
  if (inv_xz) {
    w = neg(w);
    u = neg(u);
  }
  return {u, v, w, eye};
}

inline array<array<float, 3>, 3> mul(
    const array<array<float, 3>, 3>& a, float b) {
  return {mul(a[0], b), mul(a[1], b), mul(a[2], b)};
}
inline array<float, 3> mul(
    const array<array<float, 3>, 3>& a, const array<float, 3>& b) {
  return add(mul(a[0], b[0]), add(mul(a[1], b[1]), mul(a[2], b[2])));
}
inline array<array<float, 3>, 4> mul(
    const array<array<float, 3>, 4>& a, const array<array<float, 3>, 4>& b) {
  auto al = array<array<float, 3>, 3>{a[0], a[1], a[2]};
  return {
      mul(al, b[0]), mul(al, b[1]), mul(al, b[2]), add(mul(al, b[3]), a[3])};
}

inline array<array<float, 3>, 4> translation_frame(const array<float, 3>& a) {
  return {array<float, 3>{1, 0, 0}, array<float, 3>{0, 1, 0},
      array<float, 3>{0, 0, 1}, a};
}
inline array<array<float, 3>, 4> scaling_frame(const array<float, 3>& a) {
  return {array<float, 3>{a[0], 0, 0}, array<float, 3>{0, a[1], 0},
      array<float, 3>{0, 0, a[2]}, array<float, 3>{0, 0, 0}};
}
inline array<array<float, 3>, 4> rotation_frame(
    const array<float, 3>& axis, float angle) {
  auto s = std::sin(angle), c = std::cos(angle);
  auto vv = normalize(axis);
  return {array<float, 3>{c + (1 - c) * vv[0] * vv[0],
              (1 - c) * vv[0] * vv[1] + s * vv[2],
              (1 - c) * vv[0] * vv[2] - s * vv[1]},
      array<float, 3>{(1 - c) * vv[0] * vv[1] - s * vv[2],
          c + (1 - c) * vv[1] * vv[1], (1 - c) * vv[1] * vv[2] + s * vv[0]},
      array<float, 3>{(1 - c) * vv[0] * vv[2] + s * vv[1],
          (1 - c) * vv[1] * vv[2] - s * vv[0], c + (1 - c) * vv[2] * vv[2]},
      array<float, 3>{0, 0, 0}};
}

inline array<array<float, 3>, 3> transpose(const array<array<float, 3>, 3>& a) {
  return {
      array<float, 3>{a[0][0], a[1][0], a[2][0]},
      array<float, 3>{a[0][1], a[1][1], a[2][1]},
      array<float, 3>{a[0][2], a[1][2], a[2][2]},
  };
}
inline float determinant(const array<array<float, 3>, 3>& a) {
  return dot(a[0], cross(a[1], a[2]));
}
inline array<array<float, 3>, 3> adjoint(const array<array<float, 3>, 3>& a) {
  return transpose(array<array<float, 3>, 3>{
      cross(a[1], a[2]), cross(a[2], a[0]), cross(a[0], a[1])});
}
inline array<array<float, 3>, 3> inverse(const array<array<float, 3>, 3>& a) {
  return mul(adjoint(a), (1 / determinant(a)));
}

inline array<array<float, 3>, 4> inverse(
    const array<array<float, 3>, 4>& a, bool non_rigid = false) {
  auto m    = array<array<float, 3>, 3>{a[0], a[1], a[2]};
  auto minv = non_rigid ? inverse(m) : transpose(m);
  return {minv[0], minv[1], minv[2], neg(mul(minv, a[3]))};
}

// frame/mat conversion
inline array<array<float, 3>, 4> mat_to_frame(
    const array<array<float, 4>, 4>& m) {
  return {array<float, 3>{m[0][0], m[0][1], m[0][2]},
      array<float, 3>{m[1][0], m[1][1], m[1][2]},
      array<float, 3>{m[2][0], m[2][1], m[2][2]},
      array<float, 3>{m[3][0], m[3][1], m[3][2]}};
}
inline array<array<float, 4>, 4> frame_to_mat(
    const array<array<float, 3>, 4>& f) {
  return {array<float, 4>{f[0][0], f[0][1], f[0][2], 0},
      array<float, 4>{f[1][0], f[1][1], f[1][2], 0},
      array<float, 4>{f[2][0], f[2][1], f[2][2], 0},
      array<float, 4>{f[3][0], f[3][1], f[3][2], 1}};
}

inline array<float, 12> flatten(const array<array<float, 3>, 4>& a) {
  return (const array<float, 12>&)a;
}
inline array<array<float, 3>, 4> unflatten(const array<float, 12>& a) {
  return (const array<array<float, 3>, 4>&)a;
}

inline array<array<float, 4>, 4> unflatten(const array<float, 16>& a) {
  return (const array<array<float, 4>, 4>&)a;
}

// Formats values to string
inline void format_value(string& str, const string& value) { str += value; }
inline void format_value(string& str, const char* value) { str += value; }
template <typename T>
inline void format_value(string& str, T value) {
  auto buffer = array<char, 64>{};
  if constexpr (std::is_same_v<T, float>) {
#ifdef _WIN32
    auto result = std::to_chars(
        buffer.data(), buffer.data() + buffer.size(), value);
    str.append(buffer.data(), result.ptr);
#else
    auto len = snprintf(buffer.data(), buffer.size(), "%.9g", (double)value);
    str.append(buffer.data(), buffer.data() + len);
#endif
  } else if constexpr (std::is_same_v<T, double>) {
#ifdef _WIN32
    auto result = std::to_chars(
        buffer.data(), buffer.data() + buffer.size(), value);
    str.append(buffer.data(), result.ptr);
#else
    auto len = snprintf(buffer.data(), buffer.size(), "%.17g", value);
    str.append(buffer.data(), buffer.data() + len);
#endif
  } else {
    auto result = std::to_chars(
        buffer.data(), buffer.data() + buffer.size(), value);
    str.append(buffer.data(), result.ptr);
  }
}
template <typename T, size_t N>
inline void format_value(string& str, const array<T, N>& value) {
  for (auto i = std::size_t{0}; i < N; i++) {
    if (i != 0) str += " ";
    format_value(str, value[(std::size_t)i]);
  }
}

// Foramt to file
inline void format_values(string& str, string_view fmt) {
  auto pos = fmt.find("{}"sv);
  if (pos != string::npos) throw std::invalid_argument("bad format string");
  str += fmt;
}
template <typename Arg, typename... Args>
inline void format_values(
    string& str, string_view fmt, const Arg& arg, const Args&... args) {
  auto pos = fmt.find("{}"sv);
  if (pos == string::npos) throw std::invalid_argument("bad format string");
  str += fmt.substr(0, pos);
  format_value(str, arg);
  format_values(str, fmt.substr(pos + 2), args...);
}

// Pbrt type
enum struct pbrt_type {
  // clang-format off
  real, integer, boolean, string, point, normal, vector, texture, color,
  point2, vector2, spectrum
  // clang-format on
};

// Pbrt value
struct pbrt_value {
  string                  name     = {};
  pbrt_type               type     = pbrt_type::real;
  int                     value1i  = 0;
  float                   value1f  = 0;
  array<float, 2>         value2f  = {0, 0};
  array<float, 3>         value3f  = {0, 0, 0};
  bool                    value1b  = false;
  string                  value1s  = {};
  vector<float>           vector1f = {};
  vector<array<float, 2>> vector2f = {};
  vector<array<float, 3>> vector3f = {};
  vector<int>             vector1i = {};
};

// Pbrt command
struct pbrt_command {
  string                    name   = {};
  string                    type   = {};
  vector<pbrt_value>        values = {};
  array<array<float, 3>, 4> frame  = {array<float, 3>{1, 0, 0},
       array<float, 3>{0, 1, 0}, array<float, 3>{0, 0, 1},
       array<float, 3>{0, 0, 0}};
  array<array<float, 3>, 4> frend  = {array<float, 3>{1, 0, 0},
       array<float, 3>{0, 1, 0}, array<float, 3>{0, 0, 1},
       array<float, 3>{0, 0, 0}};
};

}  // namespace yocto::pbrtio_detail
