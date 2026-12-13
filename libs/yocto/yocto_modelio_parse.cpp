// Floating-point parsing shared by the model and PBRT readers.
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

module;

#include <fast_float/fast_float.h>

module yocto.modelio_detail;

namespace yocto::modelio_detail {

template <typename T>
static bool parse_floating_point(string_view& str, T& value) {
  skip_whitespace(str);
  auto result = fast_float::from_chars(
      str.data(), str.data() + str.size(), value);
  if (result.ptr == str.data()) return false;
  str.remove_prefix((std::size_t)(result.ptr - str.data()));
  return true;
}

bool parse_value(string_view& str, float& value) {
  return parse_floating_point(str, value);
}
bool parse_value(string_view& str, double& value) {
  return parse_floating_point(str, value);
}

}  // namespace yocto::modelio_detail
