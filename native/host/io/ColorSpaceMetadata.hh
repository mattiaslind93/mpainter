// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
namespace bts {
// Cleans a color space name read from image metadata (oiio:ColorSpace or the
// EXR colorInteropID). Some writers store a length-prefixed string inside the
// EXR string attribute (Blender 5.2 bakes write "\x06\0\0\0acescg"), and readers
// that stop at the first NUL then see only "\x06". Returns the usable name, or
// nothing when the value is empty or still holds control bytes, so the caller
// can fall back to a default space instead of failing the import.
inline std::optional<std::string> clean_color_space_metadata(std::string_view value)
{
  if (value.size() > 4) {
    const auto *b = reinterpret_cast<const unsigned char *>(value.data());
    const std::uint32_t length = std::uint32_t(b[0]) | std::uint32_t(b[1]) << 8 |
                                 std::uint32_t(b[2]) << 16 | std::uint32_t(b[3]) << 24;
    if (length == value.size() - 4)
      value.remove_prefix(4);
  }
  const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\0'; };
  while (!value.empty() && blank(value.front()))
    value.remove_prefix(1);
  while (!value.empty() && blank(value.back()))
    value.remove_suffix(1);
  if (value.empty())
    return {};
  for (const char c : value)
    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f)
      return {};
  return std::string(value);
}
// Printable form of a raw metadata value for warnings, with control bytes as \xNN.
inline std::string printable_color_space_metadata(std::string_view value)
{
  static constexpr char hex[] = "0123456789abcdef";
  std::string out;
  for (const char c : value.substr(0, 64)) {
    const auto u = static_cast<unsigned char>(c);
    if (u < 0x20 || u >= 0x7f) {
      out += "\\x";
      out += hex[u >> 4];
      out += hex[u & 15];
    }
    else
      out += c;
  }
  return out;
}
}  // namespace bts
