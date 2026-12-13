// Private implementation helpers shared by the model format readers and
// writers.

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

export module yocto.modelio_detail;

import std.compat;

export namespace yocto::modelio_detail {

using std::array;
using std::string;
using std::string_view;
using std::unordered_map;
using std::unordered_set;
using std::vector;
using namespace std::string_literals;
using namespace std::string_view_literals;
using byte = unsigned char;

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

// Load a binary file
inline bool load_binary(
    const string& filename, vector<byte>& data, string& error) {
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
  data            = vector<byte>(byte_count);
  if (fread(data.data(), 1, byte_count, fs) != byte_count) {
    fclose(fs);
    error = "cannot read " + filename;
    return false;
  }
  fclose(fs);
  return true;
}

// Save a binary file
inline bool save_binary(
    const string& filename, const vector<byte>& data, string& error) {
  auto fs = fopen_utf8(filename.c_str(), "wb");
  if (fs == nullptr) {
    error = "cannot create " + filename;
    return false;
  }
  if (fwrite(data.data(), 1, data.size(), fs) != data.size()) {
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

// Replaces extensions
inline string replace_extension(const string& filename, const string& ext) {
  return to_string(to_path(filename).replace_extension(ext));
}

// Check if a file can be opened for reading.
inline bool path_exists(const string& filename) {
  return exists(to_path(filename));
}

inline array<float, 3> cross(
    const array<float, 3>& a, const array<float, 3>& b) {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
      a[0] * b[1] - a[1] * b[0]};
}
inline float length(const array<float, 3>& a) {
  return sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
}
inline array<float, 3> normalize(const array<float, 3>& a) {
  auto l = length(a);
  if (l == 0) return a;
  return {a[0] / l, a[1] / l, a[2] / l};
}

inline array<float, 3> triangle_normal(const array<float, 3>& p0,
    const array<float, 3>& p1, const array<float, 3>& p2) {
  return normalize(cross({p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]},
      {p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]}));
}

inline array<array<float, 3>, 4> lookat_frame(const array<float, 3>& eye,
    const array<float, 3>& center, const array<float, 3>& up,
    bool inv_xz = false) {
  auto w = normalize(
      {eye[0] - center[0], eye[1] - center[1], eye[2] - center[2]});
  auto u = normalize(cross(up, w));
  auto v = normalize(cross(w, u));
  if (inv_xz) {
    w = {-w[0], -w[1], -w[2]};
    u = {-u[0], -u[1], -u[2]};
  }
  return {u, v, w, eye};
}

inline array<float, 12> flatten(const array<array<float, 3>, 4>& a) {
  return (const array<float, 12>&)a;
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
    str.append(buffer.begin(), buffer.begin() + len);
#endif
  } else if constexpr (std::is_same_v<T, double>) {
#ifdef _WIN32
    auto result = std::to_chars(
        buffer.data(), buffer.data() + buffer.size(), value);
    str.append(buffer.data(), result.ptr);
#else
    auto len = snprintf(buffer.data(), buffer.size(), "%.17g", value);
    str.append(buffer.begin(), buffer.begin() + len);
#endif
  } else {
    auto result = std::to_chars(
        buffer.data(), buffer.data() + buffer.size(), value);
    str.append(buffer.data(), result.ptr);
  }
}
inline void format_value(string& str, bool value) {
  format_value(str, value ? 1 : 0);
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

inline bool is_newline(char c) { return c == '\r' || c == '\n'; }
inline bool is_space(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}
inline void skip_whitespace(string_view& str) {
  while (!str.empty() && is_space(str.front())) str.remove_prefix(1);
}

inline void remove_comment(
    string_view& str, char comment_char = '#', bool handle_quotes = false) {
  if (!handle_quotes) {
    while (!str.empty() && is_newline(str.back())) str.remove_suffix(1);
    auto cpy = str;
    while (!cpy.empty() && cpy.front() != comment_char) cpy.remove_prefix(1);
    str.remove_suffix(cpy.size());
  } else {
    while (!str.empty() && is_newline(str.back())) str.remove_suffix(1);
    auto cpy       = str;
    auto in_string = false;
    while (!cpy.empty()) {
      if (cpy.front() == '"') in_string = !in_string;
      if (cpy.front() == comment_char && !in_string) break;
      cpy.remove_prefix(1);
    }
    str.remove_suffix(cpy.size());
  }
}

// Read a line
inline bool read_line(string_view& str, string_view& line) {
  if (str.empty()) return false;
  auto data = str.data();
  auto size = (size_t)0;
  while (!str.empty()) {
    if (str.front() == '\n') {
      str.remove_prefix(1);
      size++;
      break;
    } else {
      str.remove_prefix(1);
      size++;
    }
  }
  line = {data, size};
  return true;
}

// Parse values from a string
[[nodiscard]] inline bool parse_value(string_view& str, string_view& value) {
  skip_whitespace(str);
  if (str.empty()) return false;
  if (str.front() != '"') {
    auto cpy = str;
    while (!cpy.empty() && !is_space(cpy.front())) cpy.remove_prefix(1);
    value = str;
    value.remove_suffix(cpy.size());
    str.remove_prefix(str.size() - cpy.size());
  } else {
    if (str.front() != '"') return false;
    str.remove_prefix(1);
    if (str.empty()) return false;
    auto cpy = str;
    while (!cpy.empty() && cpy.front() != '"') cpy.remove_prefix(1);
    if (cpy.empty()) return false;
    value = str;
    value.remove_suffix(cpy.size());
    str.remove_prefix(str.size() - cpy.size());
    str.remove_prefix(1);
  }
  return true;
}
[[nodiscard]] inline bool parse_value(string_view& str, string& value) {
  auto valuev = string_view{};
  if (!parse_value(str, valuev)) return false;
  value = string{valuev};
  return true;
}
[[nodiscard]] bool parse_value(string_view& str, float& value);
[[nodiscard]] bool parse_value(string_view& str, double& value);

template <typename T>
[[nodiscard]] inline bool parse_value(string_view& str, T& value) {
  skip_whitespace(str);
  auto result = std::from_chars(str.data(), str.data() + str.size(), value);
  if (result.ptr == str.data()) return false;
  str.remove_prefix((std::size_t)(result.ptr - str.data()));
  return true;
}
[[nodiscard]] inline bool parse_value(string_view& str, bool& value) {
  auto valuei = 0;
  if (!parse_value(str, valuei)) return false;
  value = (bool)valuei;
  return true;
}
template <typename T, size_t N>
[[nodiscard]] inline bool parse_value(string_view& str, array<T, N>& value) {
  for (auto i = std::size_t{0}; i < N; i++)
    if (!parse_value(str, value[(std::size_t)i])) return false;
  return true;
}

template <typename T>
[[nodiscard]] inline bool read_value(string_view& str, T& value) {
  if (str.size() < sizeof(value)) return false;
  memcpy(&value, str.data(), sizeof(T));
  str.remove_prefix(sizeof(T));
  return true;
}

// Write data from a file
template <typename T>
inline void write_value(vector<byte>& data, const T& value) {
  if constexpr (sizeof(T) == 1) {
    data.push_back(*(const byte*)&value);
  } else {
    data.insert(
        data.end(), (const byte*)(&value), (const byte*)(&value) + sizeof(T));
  }
}

template <typename T>
inline T swap_endian(T value) {
  // https://stackoverflow.com/questions/105252/how-do-i-convert-between-big-endian-and-little-endian-values-in-c
  static_assert(sizeof(char) == 1, "sizeof(char) == 1");
  union {
    T             value;
    unsigned char bytes[sizeof(T)];
  } source, dest;
  source.value = value;
  for (auto k = (size_t)0; k < sizeof(T); k++)
    dest.bytes[k] = source.bytes[sizeof(T) - k - 1];
  return dest.value;
}

template <typename T>
[[nodiscard]] inline bool read_value(
    string_view& fs, T& value, bool big_endian) {
  if (!read_value(fs, value)) return false;
  if (big_endian) value = swap_endian(value);
  return true;
}

template <typename T>
inline void write_value(vector<byte>& data, const T& value_, bool big_endian) {
  auto value = big_endian ? swap_endian(value_) : value_;
  return write_value(data, value);
}

}  // namespace yocto::modelio_detail
