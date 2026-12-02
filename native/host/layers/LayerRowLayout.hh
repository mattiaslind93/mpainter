// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QModelIndex>
#include <QRect>
#include "Theme.hh"
namespace bts {
inline constexpr int layer_controls_width = 60;
// The selection bar of a row spans the list edge to edge; what the row shows
// (eye, thumbnail, name, blend and opacity) sits on the panel's column, label_left
// to line_right (theme::grid::responsive). The Layers list sets these two insets
// whenever its width moves a column (layer_row_insets), 0 and 0 at the minimum
// width. Every function below takes the full row and applies them, so painting and
// hit testing cannot disagree. There is one Layers list in the application.
struct LayerRowInset {
  int left = 0;
  int right = 0;
};
inline LayerRowInset &layer_row_inset()
{
  static LayerRowInset inset;
  return inset;
}
// Insets for a pane `pane_width` wide (the Layers page; its list sits 9 px in from
// each side): the label padding on the left, and on the right the clearance beyond
// the minimum width's 16 px. Both are 0 at the minimum, so 296 keeps today's look.
constexpr LayerRowInset layer_row_insets(int pane_width)
{
  const auto m = theme::grid::responsive(pane_width);
  const int right = m.trailing - theme::grid::responsive(theme::grid::kMinPanelWidth).trailing;
  return {m.label_left - theme::grid::kLabelLeft, right > 0 ? right : 0};
}
inline QRect layer_content_rect(const QRect &row)
{
  const auto inset = layer_row_inset();
  return row.adjusted(inset.left, 0, -inset.right, 0);
}
inline QRect layer_controls_rect(const QRect &full)
{
  const QRect row = layer_content_rect(full);
  return row.adjusted(row.width() - layer_controls_width, 0, 0, 0);
}
inline QRect layer_effect_controls_rect(const QRect &full)
{
  const QRect row = layer_content_rect(full);
  return row.adjusted(row.width() - 94, 0, -2, 0);
}
inline QRect layer_effect_blend_rect(const QRect &row)
{
  const auto box = layer_effect_controls_rect(row);
  return {box.left(), box.top(), 40, box.height()};
}
inline QRect layer_effect_opacity_rect(const QRect &row)
{
  const auto box = layer_effect_controls_rect(row);
  return {box.left() + 40, box.top(), 32, box.height()};
}
inline QRect layer_effect_delete_rect(const QRect &row)
{
  const auto box = layer_effect_controls_rect(row);
  return {box.right() - 19, box.top(), 20, box.height()};
}
inline QRect layer_eye_rect(const QRect &full, int indent = 0)
{
  const QRect row = layer_content_rect(full);
  // 5 px: the eye's ink began 1 px left of label_left at 4 (C-P3-32).
  return {row.left() + 5 + indent, row.center().y() - 8, 16, 16};
}
inline int layer_thumbnail_x(const QModelIndex &index, const QRect &full)
{
  return layer_content_rect(full).left() + 26 + index.data(Qt::UserRole + 2).toInt() * 20 +
         (index.data(Qt::UserRole + 3).toBool() ? 30 : 0);
}
inline QRect layer_mask_rect(const QModelIndex &index, const QRect &row)
{
  return {layer_thumbnail_x(index, row) + 30, row.center().y() - 12, 24, 24};
}
inline QRect layer_geometry_rect(const QModelIndex &index, const QRect &row)
{
  return {layer_thumbnail_x(index, row) + (index.data(Qt::UserRole + 6).toBool() ? 60 : 30),
          row.center().y() - 12,
          24,
          24};
}

inline QRect layer_instance_rect(const QModelIndex &index, const QRect &row)
{
  return {layer_geometry_rect(index, row).left() + 30, row.center().y() - 12, 24, 24};
}
}  // namespace bts
