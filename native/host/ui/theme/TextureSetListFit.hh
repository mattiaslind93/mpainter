// SPDX-License-Identifier: GPL-3.0-or-later
// Height math for the Texture Sets panel: the list is as tall as its whole rows (at most six),
// and the panel is at least heading + list. Kept out of the shell so the theme test runs the
// same fit the shell runs.
#pragma once

#include "Theme.hh"

#include <QAbstractScrollArea>
#include <QLayout>
#include <QListWidget>
#include <QScrollBar>
#include <QSplitter>
#include <QWidget>

#include <algorithm>
#include <vector>

namespace bts::theme::texture_set_fit {

inline constexpr int kMaxRows = 6;

// The rows' own heights (sizeHintForRow); a row is never shorter than kListRowH, the 28 px
// shader button plus 4 px above and below.
inline int rows_height(const std::vector<int> &row_hints)
{
  int total = 0;
  const int shown = std::clamp(int(row_hints.size()), 1, kMaxRows);
  for (int i = 0; i < shown; ++i)
    total += std::max(grid::kListRowH, i < int(row_hints.size()) ? row_hints[i] : 0);
  return total;
}

// `chrome` is what the list widget spends on top of its viewport (frame, a scrollbar).
inline int list_height_for_chrome(const std::vector<int> &row_hints, int chrome)
{
  return rows_height(row_hints) + chrome;
}

inline int list_height(const std::vector<int> &row_hints, int frame_width)
{
  return list_height_for_chrome(row_hints, 2 * frame_width);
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

// The rows of the list that are shown (at most kMaxRows) and their heights.
inline std::vector<int> shown_row_hints(const QListWidget *list)
{
  std::vector<int> hints;
  const int shown = std::min(list->count(), kMaxRows);
  for (int i = 0; i < shown; ++i)
    hints.push_back(list->sizeHintForRow(i));
  return hints;
}

// True when the list's viewport (not the widget) is shorter than its whole rows. Only
// meaningful once the list is laid out.
inline bool viewport_clips_rows(const QListWidget *list)
{
  return list->isVisible() && list->viewport()->height() < rows_height(shown_row_hints(list));
}

// Sizes the list so its VIEWPORT holds every shown row whole, then the panel and the
// splitter's first pane to heading + list. The widget's own height is not the test: the
// viewport is shorter by the frame and by anything the style reserves, and a viewport that
// ends inside the second row cuts the bottom edge of the 28 px button (C-P2-35). Once the
// list is visible its real viewport is measured and the list grows by what is missing.
inline void fit(QListWidget *list, QWidget *panel, QWidget *header, const QWidget *uv_tiles)
{
  list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  const int rows = rows_height(shown_row_hints(list));
  auto *viewport = list->viewport();
  int chrome = 2 * list->frameWidth();
  if (list->isVisible() && viewport->height() > 0 && list->height() > viewport->height())
    chrome = std::max(chrome, list->height() - viewport->height());
  for (int pass = 0; pass < 4; ++pass) {
    list->setFixedHeight(rows + chrome);
    if (!list->isVisible())
      break;
    const int missing = rows - viewport->height();
    if (missing <= 0)
      break;
    chrome += missing;
  }
  const QMargins margins = panel->layout()->contentsMargins();
  // A fixed-height heading (setFixedHeight) states its height as the minimum, which its
  // layout's size hint can be shorter than; the panel needs the larger of them or the
  // list is pushed past the panel's bottom edge.
  const int header_h = std::max({header->sizeHint().height(),
                                 header->minimumSizeHint().height(),
                                 header->minimumHeight(),
                                 header->isVisible() ? header->height() : 0});
  const int panel_h = panel_height(header_h,
                                   list->height(),
                                   panel->layout()->spacing(),
                                   margins.top(),
                                   margins.bottom(),
                                   !uv_tiles || uv_tiles->isHidden() ? 0 :
                                                                       uv_tiles->maximumHeight());
  // Fixed, so the splitter cannot give the panel less than heading + whole rows.
  panel->setFixedHeight(panel_h);
  if (auto *page = qobject_cast<QSplitter *>(panel->parentWidget())) {
    QList<int> sizes = page->sizes();
    if (sizes.size() == 2 && sizes[0] != panel_h) {
      sizes[1] = std::max(0, sizes[0] + sizes[1] - panel_h);
      sizes[0] = panel_h;
      page->setSizes(sizes);
    }
  }
}

} // namespace bts::theme::texture_set_fit
