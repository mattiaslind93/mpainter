// SPDX-License-Identifier: GPL-3.0-or-later
#include "ColorSpaceMetadata.hh"
#include <cassert>
#include <string>
using namespace bts;
int main()
{
  using namespace std::string_literals;
  assert(clean_color_space_metadata("lin_ap1_scene") == "lin_ap1_scene" && "plain interop ID passes");
  assert(clean_color_space_metadata(" ACEScg\0\0"s) == "ACEScg" && "padding is trimmed");
  assert(clean_color_space_metadata("\x06\0\0\0acescg"s) == "acescg" &&
         "length-prefixed Blender 5.2 bake value is decoded");
  assert(!clean_color_space_metadata("\x06") && "truncated length prefix is unusable");
  assert(!clean_color_space_metadata("") && "empty value is unusable");
  assert(!clean_color_space_metadata("\0\0"s) && "NUL-only value is unusable");
  assert(!clean_color_space_metadata("ACE\x01Scg") && "embedded control byte is unusable");
  assert(clean_color_space_metadata("\x05\0\0\0acescg"s) == std::nullopt &&
         "mismatched length prefix is not stripped");
  assert(printable_color_space_metadata("\x06\0\0\0ab"s) == "\\x06\\x00\\x00\\x00ab" &&
         "warning text shows control bytes");
  return 0;
}
