// SPDX-License-Identifier: GPL-3.0-or-later
// The Texture Sets settings columns. One label line (label_left), one field line
// (field_left) and one right edge (field_left + field_width, at most kFieldMax) for every
// row of the settings, all from theme::grid::responsive(pane): Size, Displacement, AO mixing,
// Bump to normal, UV padding, and the full-width buttons. The channel format combos keep the
// minus in the trailing column, so they end on the field's right edge too (C-P2-44).
// Header-only so the theme test runs exactly what the shell runs.
#pragma once

#include "Theme.hh"

#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLayout>
#include <QMargins>
#include <QPoint>
#include <QScrollArea>
#include <QString>
#include <QWidget>

#include <algorithm>

namespace bts {

// The Size, Channels and Mesh maps headings: the style of a Properties section heading
// (sentence case, accent colour, semibold, hairline), without the fold chevron (C-P3-42).
inline QLabel *texture_set_heading(const QString &text, QWidget *parent)
{
  auto *heading = new QLabel(text, parent);
  heading->setObjectName("propertySectionTitle");
  // Text origin on label_left, like PropertySectionHeading (C-P2-50): no style indent.
  heading->setIndent(0);
  heading->setContentsMargins(0, 0, 0, 0);
  return heading;
}

// A label wider than the label column keeps the column: it is elided, and its tooltip has
// the whole text. It never moves the field line.
inline void fit_settings_label(QLabel *label, int width)
{
  if (!label->property("fullText").isValid())
    label->setProperty("fullText", label->text());
  const QString full = label->property("fullText").toString();
  const QString shown = label->fontMetrics().elidedText(full, Qt::ElideRight, width);
  if (label->text() != shown)
    label->setText(shown);
  if (shown != full)
    label->setToolTip(full);
  else if (label->toolTip() == full)
    label->setToolTip(QString());
  if (label->width() != width)
    label->setFixedWidth(width);
}

// The Size row: width combo, Link button, height combo. Link is 64 px and both combos are
// multiples of 4, so every start edge sits on the 4 px grid; the first combo takes the
// remainder and the row still ends on `content_width` (C-P3-40).
inline void fit_size_row(QWidget *row, int content_width)
{
  auto *box = row ? row->layout() : nullptr;
  if (!box || box->count() != 3)
    return;
  constexpr int kLinkWidth = 64;
  const int gaps = 2 * box->spacing();
  const int available = std::max(0, content_width - kLinkWidth - gaps);
  const int second = std::max(4, available / 2 / 4 * 4);
  const int first = std::max(4, available - second);
  const int widths[3] = {first, kLinkWidth, second};
  for (int i = 0; i < 3; ++i)
    if (QWidget *w = box->itemAt(i)->widget();
        w && (w->minimumWidth() != widths[i] || w->maximumWidth() != widths[i]))
      w->setFixedWidth(widths[i]);
}

// `scroll` is the settings scroll area, `scope_root` its widget, `settings` the column of
// rows and `tile_layout` / `settings_layout` the two layouts whose side margins carry the
// label line.
inline void apply_settings_columns(QScrollArea *scroll,
                                   QWidget *scope_root,
                                   QWidget *settings,
                                   QLayout *tile_layout,
                                   QLayout *settings_layout)
{
  namespace g = theme::grid;
  const int pane = scroll->width();
  auto *viewport = scroll->viewport();
  if (pane <= 0 || viewport->width() <= 0)
    return;
  const auto m = g::responsive(pane);
  const int x0 = viewport->mapTo(scroll, QPoint(0, 0)).x();
  const int left = std::max(0, m.label_left - x0);
  // The right line is a width cap on the content, not a margin worked out from the
  // viewport's width: QScrollArea sizes a height-for-width content to the viewport
  // with or without the scrollbar's room depending on the pass, so a margin
  // measured from the viewport put the right edge 8 px past line_right at 444 px
  // (C-P2-34). The cap holds the edge on line_right whatever the scrollbar does;
  // a viewport narrower than the line simply gives the content less.
  scope_root->setMaximumWidth(std::max(left, m.line_right - x0));
  for (auto *layout : {tile_layout, settings_layout}) {
    const QMargins now = layout->contentsMargins();
    if (now.left() != left || now.right() != 0)
      layout->setContentsMargins(left, now.top(), 0, now.bottom());
  }
  // Rows of label + choice: the label is the label column, the choice starts on field_left
  // and ends on the field's right edge. The 28 px button column and the right margin stay
  // empty past it.
  for (auto *label : settings->findChildren<QLabel *>()) {
    if (!label->property("settingsLabel").toBool())
      continue;
    fit_settings_label(label, m.label_width);
    if (auto *row_widget = label->parentWidget()) {
      if (auto *choice = row_widget->findChild<QComboBox *>(QString(), Qt::FindDirectChildrenOnly)) {
        choice->setMaximumWidth(m.field_width);
        // The row itself ends where the choice does. Wider, a box layout whose items
        // are all at their maximum shares the spare width out between them and pushes
        // the choice right of field_left.
        row_widget->setMaximumWidth(m.content_width);
      }
      // A form of several label+field rows (Displacement) has no row widget per field:
      // every growing combo and spin box in it takes the same cap. Fixed-width columns
      // (min == max) keep their width.
      if (qobject_cast<QFormLayout *>(row_widget->layout()))
        g::cap_fields(row_widget, m.field_width);
    }
  }
  // A full-width button, and the Size row, run from label_left to the field's right edge:
  // a row without a trailing icon leaves the button column empty (C-P2-43).
  for (const char *name : {"configureChannelsButton",
                           "displacementRestoreDefaults",
                           "bakeMeshMaps",
                           "textureSetSizeRow",
                           "uvTileResolution"})
    if (auto *wide = scope_root->findChild<QWidget *>(name))
      wide->setMaximumWidth(m.content_width);
  fit_size_row(scope_root->findChild<QWidget *>("textureSetSizeRow"), m.content_width);
}

}  // namespace bts
