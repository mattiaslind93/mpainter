// SPDX-License-Identifier: GPL-3.0-or-later
#include "ColorSpaceMetadata.hh"
#include <cassert>
#include <cstdint>
#include <string>
using namespace bts;
namespace {
std::string attribute(const std::string &name, const std::string &type, const std::string &value)
{
  const auto n = std::uint32_t(value.size());
  const char size[4] = {char(n), char(n >> 8), char(n >> 16), char(n >> 24)};
  return name + '\0' + type + '\0' + std::string(size, 4) + value;
}
}  // namespace
int main()
{
  using namespace std::string_literals;
  // Header bytes laid out like the reporter's bake: colorSpace and colorInteropID
  // with a 4-byte length before the characters, size 10.
  const auto header = "\x76\x2f\x31\x01\x02\0\0\0"s +
                      attribute("Software", "string", "Blender 5.2.0 LTS") +
                      attribute("colorSpace", "string", "\x06\0\0\0ACEScg"s) +
                      attribute("colorInteropID", "string", "\x06\0\0\0acescg"s) +
                      attribute("tags", "stringvector", "\x03\0\0\0abc\x01\0\0\0d"s) + '\0' +
                      "pixel data follows"s;
  const auto parsed = read_exr_header_attributes(header);
  assert(parsed && parsed->size() == 4 && "header attributes parse");
  assert(parsed->at("colorInteropID").type == "string" &&
         parsed->at("colorInteropID").value.size() == 10 && "full 10-byte value is kept");
  assert(exr_attribute_text(parsed->at("colorInteropID")) == "acescg" &&
         "length-prefixed colorInteropID reads as acescg");
  assert(exr_attribute_text(parsed->at("colorSpace")) == "ACEScg" &&
         "length-prefixed colorSpace reads as ACEScg");
  assert(exr_attribute_text(parsed->at("Software")) == "Blender 5.2.0 LTS" &&
         "plain string attribute is unchanged");
  assert(exr_attribute_text(parsed->at("tags")) == "abc" && "stringvector gives its first element");
  assert(!read_exr_header_attributes(header.substr(0, 40)) && "cut header is rejected");
  assert(!read_exr_header_attributes("not an exr") && "non-EXR bytes are rejected");

  assert(clean_color_space_metadata("lin_ap1_scene") == "lin_ap1_scene" && "plain interop ID passes");
  assert(clean_color_space_metadata(" ACEScg\0\0"s) == "ACEScg" && "padding is trimmed");
  assert(clean_color_space_metadata("\x06\0\0\0acescg"s) == "acescg" &&
         "length-prefixed value is read");
  assert(!clean_color_space_metadata("\x06") && "value cut at the first NUL is unusable");
  assert(!clean_color_space_metadata("") && "empty value is unusable");
  assert(!clean_color_space_metadata("\0\0"s) && "NUL-only value is unusable");
  assert(!clean_color_space_metadata("ACE\x01Scg") && "embedded control byte is unusable");
  assert(printable_color_space_metadata("\x06\0\0\0ab"s) == "\\x06\\x00\\x00\\x00ab" &&
         "log text shows control bytes");
  return 0;
}
