// Model I/O: PLY loading and saving.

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
import yocto.modelio;
import yocto.modelio_detail;

namespace yocto {
using namespace std::string_literals;
using namespace std::string_view_literals;
using namespace modelio_detail;
using modelio_detail::format_value;
using modelio_detail::parse_value;
}  // namespace yocto

// -----------------------------------------------------------------------------
// IMPLEMENTATION FOR PLY LOADER AND WRITER
// -----------------------------------------------------------------------------
namespace yocto {

// Load ply
bool load_ply(const string& filename, ply_model& ply, string& error) {
  // ply type names
  static auto type_map = unordered_map<string, ply_type>{{"char", ply_type::i8},
      {"short", ply_type::i16}, {"int", ply_type::i32}, {"long", ply_type::i64},
      {"uchar", ply_type::u8}, {"ushort", ply_type::u16},
      {"uint", ply_type::u32}, {"ulong", ply_type::u64},
      {"float", ply_type::f32}, {"double", ply_type::f64},
      {"int8", ply_type::i8}, {"int16", ply_type::i16},
      {"int32", ply_type::i32}, {"int64", ply_type::i64},
      {"uint8", ply_type::u8}, {"uint16", ply_type::u16},
      {"uint32", ply_type::u32}, {"uint64", ply_type::u64},
      {"float32", ply_type::f32}, {"float64", ply_type::f64}};

  // load data
  auto data = vector<byte>{};
  if (!load_binary(filename, data, error)) return false;

  // parsing checks
  auto first_line = true;
  auto end_header = false;

  // read header ---------------------------------------------
  auto data_view   = string_view{(const char*)data.data(), data.size()};
  auto str         = string_view{};
  auto parse_error = [&filename, &error]() {
    error = "cannot parse " + filename;
    return false;
  };
  auto read_error = [&filename, &error]() {
    error = "cannot read " + filename;
    return false;
  };
  while (read_line(data_view, str)) {
    // str
    remove_comment(str);
    skip_whitespace(str);
    if (str.empty()) continue;

    // get command
    auto cmd = ""s;
    if (!parse_value(str, cmd)) return parse_error();
    if (cmd.empty()) continue;

    // check magic number
    if (first_line) {
      if (cmd != "ply") return parse_error();
      first_line = false;
      continue;
    }

    // possible token values
    if (cmd == "ply") {
      if (!first_line) return parse_error();
    } else if (cmd == "format") {
      auto fmt = ""s;
      if (!parse_value(str, fmt)) return parse_error();
      if (fmt == "ascii") {
        ply.format = ply_format::ascii;
      } else if (fmt == "binary_little_endian") {
        ply.format = ply_format::binary_little_endian;
      } else if (fmt == "binary_big_endian") {
        ply.format = ply_format::binary_big_endian;
      } else {
        return parse_error();
      }
    } else if (cmd == "comment") {
      skip_whitespace(str);
      ply.comments.emplace_back(str);
    } else if (cmd == "obj_info") {
      skip_whitespace(str);
      // comment is the rest of the str
    } else if (cmd == "element") {
      auto& elem = ply.elements.emplace_back();
      if (!parse_value(str, elem.name)) return parse_error();
      if (!parse_value(str, elem.count)) return parse_error();
    } else if (cmd == "property") {
      if (ply.elements.empty()) return parse_error();
      auto& prop  = ply.elements.back().properties.emplace_back();
      auto  tname = ""s;
      if (!parse_value(str, tname)) return parse_error();
      if (tname == "list") {
        prop.is_list = true;
        if (!parse_value(str, tname)) return parse_error();
        auto itype = type_map.at(tname);
        if (itype != ply_type::u8) return parse_error();
        if (!parse_value(str, tname)) return parse_error();
        prop.type = type_map.at(tname);
      } else {
        prop.is_list = false;
        prop.type    = type_map.at(tname);
      }
      if (!parse_value(str, prop.name)) return parse_error();
    } else if (cmd == "end_header") {
      end_header = true;
      break;
    } else {
      return parse_error();
    }
  }

  // check exit
  if (!end_header) return parse_error();

  // allocate data ---------------------------------
  for (auto& element : ply.elements) {
    for (auto& property : element.properties) {
      auto count = property.is_list ? element.count * 3 : element.count;
      switch (property.type) {
        case ply_type::i8: property.data_i8.reserve(count); break;
        case ply_type::i16: property.data_i16.reserve(count); break;
        case ply_type::i32: property.data_i32.reserve(count); break;
        case ply_type::i64: property.data_i64.reserve(count); break;
        case ply_type::u8: property.data_u8.reserve(count); break;
        case ply_type::u16: property.data_u16.reserve(count); break;
        case ply_type::u32: property.data_u32.reserve(count); break;
        case ply_type::u64: property.data_u64.reserve(count); break;
        case ply_type::f32: property.data_f32.reserve(count); break;
        case ply_type::f64: property.data_f64.reserve(count); break;
      }
      if (property.is_list) property.ldata_u8.reserve(element.count);
    }
  }

  // read data -------------------------------------
  if (ply.format == ply_format::ascii) {
    for (auto& elem : ply.elements) {
      for (auto idx = (size_t)0; idx < elem.count; idx++) {
        if (!read_line(data_view, str)) return read_error();
        for (auto& prop : elem.properties) {
          if (prop.is_list)
            if (!parse_value(str, prop.ldata_u8.emplace_back()))
              return parse_error();
          auto vcount = prop.is_list ? prop.ldata_u8.back() : 1;
          for (auto i = 0; i < vcount; i++) {
            switch (prop.type) {
              case ply_type::i8:
                if (!parse_value(str, prop.data_i8.emplace_back()))
                  return parse_error();
                break;
              case ply_type::i16:
                if (!parse_value(str, prop.data_i16.emplace_back()))
                  return parse_error();
                break;
              case ply_type::i32:
                if (!parse_value(str, prop.data_i32.emplace_back()))
                  return parse_error();
                break;
              case ply_type::i64:
                if (!parse_value(str, prop.data_i64.emplace_back()))
                  return parse_error();
                break;
              case ply_type::u8:
                if (!parse_value(str, prop.data_u8.emplace_back()))
                  return parse_error();
                break;
              case ply_type::u16:
                if (!parse_value(str, prop.data_u16.emplace_back()))
                  return parse_error();
                break;
              case ply_type::u32:
                if (!parse_value(str, prop.data_u32.emplace_back()))
                  return parse_error();
                break;
              case ply_type::u64:
                if (!parse_value(str, prop.data_u64.emplace_back()))
                  return parse_error();
                break;
              case ply_type::f32:
                if (!parse_value(str, prop.data_f32.emplace_back()))
                  return parse_error();
                break;
              case ply_type::f64:
                if (!parse_value(str, prop.data_f64.emplace_back()))
                  return parse_error();
                break;
            }
          }
        }
      }
    }
  } else {
    auto big_endian = ply.format == ply_format::binary_big_endian;
    for (auto& elem : ply.elements) {
      for (auto idx = (size_t)0; idx < elem.count; idx++) {
        for (auto& prop : elem.properties) {
          if (prop.is_list) {
            if (!read_value(
                    data_view, prop.ldata_u8.emplace_back(), big_endian))
              return read_error();
          }
          auto vcount = prop.is_list ? prop.ldata_u8.back() : 1;
          for (auto i = 0; i < vcount; i++) {
            switch (prop.type) {
              case ply_type::i8:
                if (!read_value(
                        data_view, prop.data_i8.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::i16:
                if (!read_value(
                        data_view, prop.data_i16.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::i32:
                if (!read_value(
                        data_view, prop.data_i32.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::i64:
                if (!read_value(
                        data_view, prop.data_i64.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::u8:
                if (!read_value(
                        data_view, prop.data_u8.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::u16:
                if (!read_value(
                        data_view, prop.data_u16.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::u32:
                if (!read_value(
                        data_view, prop.data_u32.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::u64:
                if (!read_value(
                        data_view, prop.data_u64.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::f32:
                if (!read_value(
                        data_view, prop.data_f32.emplace_back(), big_endian))
                  return read_error();
                break;
              case ply_type::f64:
                if (!read_value(
                        data_view, prop.data_f64.emplace_back(), big_endian))
                  return read_error();
                break;
            }
          }
        }
      }
    }
  }

  // done
  return true;
}

// save ply
bool save_ply(const string& filename, const ply_model& ply, string& error) {
  // ply type names
  static auto type_map = unordered_map<ply_type, string>{{ply_type::i8, "char"},
      {ply_type::i16, "short"}, {ply_type::i32, "int"}, {ply_type::i64, "uint"},
      {ply_type::u8, "uchar"}, {ply_type::u16, "ushort"},
      {ply_type::u32, "uint"}, {ply_type::u64, "ulong"},
      {ply_type::f32, "float"}, {ply_type::f64, "double"}};
  static auto format_map = unordered_map<ply_format, string>{
      {ply_format::ascii, "ascii"},
      {ply_format::binary_little_endian, "binary_little_endian"},
      {ply_format::binary_big_endian, "binary_big_endian"}};

  // buffer
  auto header = string{};

  // header
  format_values(header, "ply\n");
  format_values(header, "format {} 1.0\n", format_map.at(ply.format));
  format_values(header, "comment Written by Yocto/GL\n");
  format_values(header, "comment https://github.com/xelatihy/yocto-gl\n");
  for (auto& comment : ply.comments)
    format_values(header, "comment {}\n", comment);
  for (auto& elem : ply.elements) {
    format_values(header, "element {} {}\n", elem.name, (uint64_t)elem.count);
    for (auto& prop : elem.properties) {
      if (prop.is_list) {
        format_values(header, "property list uchar {} {}\n",
            type_map[prop.type], prop.name);
      } else {
        format_values(
            header, "property {} {}\n", type_map[prop.type], prop.name);
      }
    }
  }

  format_values(header, "end_header\n");

  // properties
  if (ply.format == ply_format::ascii) {
    // buffer
    auto buffer = header;

    for (auto& elem : ply.elements) {
      auto cur = vector<size_t>(elem.properties.size(), 0);
      for (auto idx = (size_t)0; idx < elem.count; idx++) {
        for (auto pidx = (size_t)0; pidx < elem.properties.size(); pidx++) {
          auto& prop = elem.properties[pidx];
          if (prop.is_list)
            format_values(buffer, "{} ", (int)prop.ldata_u8[idx]);
          auto vcount = prop.is_list ? prop.ldata_u8[idx] : 1;
          for (auto i = 0; i < vcount; i++) {
            switch (prop.type) {
              case ply_type::i8:
                format_values(buffer, "{} ", prop.data_i8[cur[pidx]++]);
                break;
              case ply_type::i16:
                format_values(buffer, "{} ", prop.data_i16[cur[pidx]++]);
                break;
              case ply_type::i32:
                format_values(buffer, "{} ", prop.data_i32[cur[pidx]++]);
                break;
              case ply_type::i64:
                format_values(buffer, "{} ", prop.data_i64[cur[pidx]++]);
                break;
              case ply_type::u8:
                format_values(buffer, "{} ", prop.data_u8[cur[pidx]++]);
                break;
              case ply_type::u16:
                format_values(buffer, "{} ", prop.data_u16[cur[pidx]++]);
                break;
              case ply_type::u32:
                format_values(buffer, "{} ", prop.data_u32[cur[pidx]++]);
                break;
              case ply_type::u64:
                format_values(buffer, "{} ", prop.data_u64[cur[pidx]++]);
                break;
              case ply_type::f32:
                format_values(buffer, "{} ", prop.data_f32[cur[pidx]++]);
                break;
              case ply_type::f64:
                format_values(buffer, "{} ", prop.data_f64[cur[pidx]++]);
                break;
            }
          }
        }
        format_values(buffer, "\n");
      }
    }

    // save file
    if (!save_text(filename, buffer, error)) return false;
  } else {
    // buffer
    auto buffer = vector<byte>{
        (const byte*)header.data(), (const byte*)header.data() + header.size()};

    auto big_endian = ply.format == ply_format::binary_big_endian;
    for (auto& elem : ply.elements) {
      auto cur = vector<size_t>(elem.properties.size(), 0);
      for (auto idx = (size_t)0; idx < elem.count; idx++) {
        for (auto pidx = (size_t)0; pidx < elem.properties.size(); pidx++) {
          auto& prop = elem.properties[pidx];
          if (prop.is_list) write_value(buffer, prop.ldata_u8[idx], big_endian);
          auto vcount = prop.is_list ? prop.ldata_u8[idx] : 1;
          for (auto i = 0; i < vcount; i++) {
            switch (prop.type) {
              case ply_type::i8:
                write_value(buffer, prop.data_i8[cur[pidx]++], big_endian);
                break;
              case ply_type::i16:
                write_value(buffer, prop.data_i16[cur[pidx]++], big_endian);
                break;
              case ply_type::i32:
                write_value(buffer, prop.data_i32[cur[pidx]++], big_endian);
                break;
              case ply_type::i64:
                write_value(buffer, prop.data_i64[cur[pidx]++], big_endian);
                break;
              case ply_type::u8:
                write_value(buffer, prop.data_u8[cur[pidx]++], big_endian);
                break;
              case ply_type::u16:
                write_value(buffer, prop.data_u16[cur[pidx]++], big_endian);
                break;
              case ply_type::u32:
                write_value(buffer, prop.data_u32[cur[pidx]++], big_endian);
                break;
              case ply_type::u64:
                write_value(buffer, prop.data_u64[cur[pidx]++], big_endian);
                break;
              case ply_type::f32:
                write_value(buffer, prop.data_f32[cur[pidx]++], big_endian);
                break;
              case ply_type::f64:
                write_value(buffer, prop.data_f64[cur[pidx]++], big_endian);
                break;
            }
          }
        }
      }
    }

    // save file
    if (!save_binary(filename, buffer, error)) return false;
  }

  // done
  return true;
}

}  // namespace yocto
