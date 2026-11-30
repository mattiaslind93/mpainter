// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <string_view>
namespace bts {
namespace color_metadata_detail {
inline std::uint32_t le32(const char *p)
{
  const auto *b = reinterpret_cast<const unsigned char *>(p);
  return std::uint32_t(b[0]) | std::uint32_t(b[1]) << 8 | std::uint32_t(b[2]) << 16 |
         std::uint32_t(b[3]) << 24;
}
}  // namespace color_metadata_detail

// One attribute from an OpenEXR header: its type name and its raw value bytes.
struct ExrAttribute {
  std::string type, value;
};

// Parses the attributes of the first header of an OpenEXR file from its leading
// bytes. Layout (OpenEXR File Layout): magic 76 2f 31 01, a 4-byte version
// field, then attributes as name\0 type\0 int32 size, value[size], ended by an
// empty name. Returns nothing when the bytes are not an EXR or the header is cut.
inline std::optional<std::map<std::string, ExrAttribute>> read_exr_header_attributes(
    std::string_view bytes)
{
  using color_metadata_detail::le32;
  if (bytes.size() < 8 || std::memcmp(bytes.data(), "\x76\x2f\x31\x01", 4) != 0)
    return {};
  std::map<std::string, ExrAttribute> attributes;
  std::size_t at = 8;
  const auto token = [&](std::string &out) {
    const auto end = bytes.find('\0', at);
    if (end == std::string_view::npos || end - at > 255)
      return false;
    out.assign(bytes.substr(at, end - at));
    at = end + 1;
    return true;
  };
  for (;;) {
    std::string name, type;
    if (!token(name))
      return {};
    if (name.empty())
      return attributes;
    if (!token(type) || at + 4 > bytes.size())
      return {};
    const auto size = le32(bytes.data() + at);
    at += 4;
    if (size > bytes.size() - at)
      return {};
    attributes.emplace(name, ExrAttribute{type, std::string(bytes.substr(at, size))});
    at += size;
  }
}

// The text of a string-typed EXR attribute. A `string` value is its bytes. A
// `stringvector` value is a sequence of int32 length + characters; the first
// element is the text. Writers that store the color space as a one-element
// string vector payload under the `string` type name (value "\x06\0\0\0acescg")
// are read the same way: when the first four bytes are a length that covers
// exactly the rest of the value, that element is the text.
inline std::optional<std::string> exr_attribute_text(const ExrAttribute &attribute)
{
  using color_metadata_detail::le32;
  std::string_view value = attribute.value;
  if (attribute.type == "stringvector") {
    if (value.size() < 4 || le32(value.data()) > value.size() - 4)
      return {};
    return std::string(value.substr(4, le32(value.data())));
  }
  if (attribute.type != "string")
    return {};
  if (value.size() > 4 && le32(value.data()) == value.size() - 4)
    value.remove_prefix(4);
  return std::string(value);
}

// The 8 floats of an EXR `chromaticities` attribute (red, green, blue, white xy).
inline std::optional<std::array<float, 8>> exr_attribute_chromaticities(const ExrAttribute &attribute)
{
  if (attribute.type != "chromaticities" || attribute.value.size() != 32)
    return {};
  std::array<float, 8> xy;
  std::memcpy(xy.data(), attribute.value.data(), 32);
  return xy;
}

// A color space name from metadata (oiio:ColorSpace, colorInteropID or the EXR
// colorSpace attribute) with padding trimmed. The same string vector element
// encoding as above is accepted. Returns nothing when the value is empty or
// holds control bytes, which happens when a reader stopped at the first NUL of
// such a value and kept only the length byte ("\x06").
inline std::optional<std::string> clean_color_space_metadata(std::string_view value)
{
  if (value.size() > 4 && color_metadata_detail::le32(value.data()) == value.size() - 4)
    value.remove_prefix(4);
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

// Printable form of a raw metadata value for log lines, with control bytes as \xNN.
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
