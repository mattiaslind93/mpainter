// SPDX-License-Identifier: GPL-3.0-or-later
// Height math for the Texture Sets panel: the list is as tall as its whole rows (at most six),
// and the panel is at least heading + list. Kept out of the shell so the theme test can assert it.
#pragma once

#include "Theme.hh"

#include <algorithm>
#include <vector>

namespace bts::theme::texture_set_fit {

inline constexpr int kMaxRows = 6;

// `row_hints` are the rows' own size hints (sizeHintForRow); a row is never shorter than
// kListRowH, the 28 px shader button plus 4 px above and below.
inline int list_height(const std::vector<int> &row_hints, int frame_width)
{
  int total = 0;
  const int shown = std::clamp(int(row_hints.size()), 1, kMaxRows);
  for (int i = 0; i < shown; ++i)
    total += std::max(grid::kListRowH, i < int(row_hints.size()) ? row_hints[i] : 0);
  return total + 2 * frame_width;
}

// Heading + spacing + list (+ spacing + uv tiles) + top and bottom margins.
inline int panel_height(int header_h,
                        int list_h,
                        int spacing,
                        int margin_top,
                        int margin_bottom,
                        int uv_tiles_h = 0)
{
  int h = margin_top + header_h + spacing + list_h + margin_bottom;
  if (uv_tiles_h > 0)
    h += spacing + uv_tiles_h;
  return h;
}

} // namespace bts::theme::texture_set_fit
