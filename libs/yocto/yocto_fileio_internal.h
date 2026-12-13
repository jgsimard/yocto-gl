// Private filesystem conversions shared by the I/O components.
#ifndef YOCTO_FILEIO_INTERNAL_H
#define YOCTO_FILEIO_INTERNAL_H

import std.compat;
import yocto.fileio;

namespace yocto::fileio_detail {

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

// Joins paths
inline string path_join(const string& patha, const string& pathb) {
  return to_string(to_path(patha) / to_path(pathb));
}
inline string path_join(
    const string& patha, const string& pathb, const string& pathc) {
  return to_string(to_path(patha) / to_path(pathb) / to_path(pathc));
}

}  // namespace yocto::fileio_detail

#endif
