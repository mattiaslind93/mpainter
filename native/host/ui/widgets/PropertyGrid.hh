// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Keeps the Properties grid responsive. One event filter on the scroll area's
// viewport; a Resize event measures the viewport, asks theme::grid::responsive()
// for the columns and applies them to every row, section and content line below
// the panel. No timers and no polling: it only runs when the width changes by
// enough to move a column, which is a multiple of 4 px.
#include "PropertySection.hh"
#include "Theme.hh"
#include <QEvent>
#include <QLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMargins>
#include <QObject>
#include <QPointer>
#include <QScrollArea>
#include <QWidget>
#include <QAbstractSpinBox>
#include <QStyle>
#include <algorithm>
#include <vector>
namespace bts {
// A field in a panel's own rows (Stencil, Projection, Alpha, ...) put on the property grid:
// 28 px tall, and a spin box right-aligned without step arrows, as align_property_rows does
// for the Properties rows.
inline void grid_field(QWidget *field)
{
  namespace g = theme::grid;
  if (auto *spin = qobject_cast<QAbstractSpinBox *>(field)) {
    spin->setFixedHeight(g::kControlH);
    spin->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setProperty("propertyGrid", true);
    spin->style()->unpolish(spin);
    spin->style()->polish(spin);
  }
  else {
    g::flat_field(field);
  }
}
// One label-field row on the grid: label column, field column and a 28 px trailing column
// (empty, or `trailing`), the shape PropertyGrid::apply_width sizes from
// theme::grid::responsive(). The row's left edge is the hosting panel's, which
// PropertyGrid::mark_panel insets to label_left. The field ends on the field's right edge,
// not on line_right.
inline QWidget *grid_row(QWidget *parent, const QString &text, QWidget *field,
                         QWidget *trailing = nullptr, int left_margin = 0)
{
  namespace g = theme::grid;
  auto *line = new QWidget(parent);
  line->setProperty("propertyGrid", true);
  auto *layout = new QHBoxLayout(line);
  layout->setContentsMargins(left_margin, 0, 0, 0);
  layout->setSpacing(g::kButtonGap);
  auto *label = new QLabel(text, line);
  label->setFixedWidth(g::kLabelWidth);
  label->setContentsMargins(0, 0, 0, 2 * g::cap_lift(label->font(), g::kControlH));
  layout->addWidget(label);
  grid_field(field);
  field->setFixedWidth(g::kFieldWidth);
  layout->addWidget(field);
  if (!trailing) {
    trailing = new QWidget(line);
    trailing->setFixedSize(g::kButtonSize, g::kControlH);
  }
  layout->addWidget(trailing);
  layout->addStretch(1);
  line->setSizePolicy(line->sizePolicy().horizontalPolicy(), QSizePolicy::Maximum);
  return line;
}
// A row of toggle chips from the grid's left edge: 28 px tall, a fixed 4 px gap, and the
// leftover width stays on the right instead of being shared out as spacing.
inline QHBoxLayout *chip_row(QWidget *line)
{
  namespace g = theme::grid;
  auto *layout = new QHBoxLayout(line);
  layout->setContentsMargins(g::kRowInset, 0, 0, 0);
  layout->setSpacing(g::kButtonGap);
  layout->addStretch(1);
  return layout;
}
// Adds a chip before the trailing stretch, or at `index` when given.
inline void add_chip(QHBoxLayout *layout, QWidget *chip, int index = -1)
{
  namespace g = theme::grid;
  chip->setFixedHeight(g::kControlH);
  // As wide as its text, rounded up to the 4 px grid, so every chip starts on a multiple
  // of 4 (C-P3-36); the 4 px gap keeps the next one there.
  chip->ensurePolished();
  chip->setFixedWidth((chip->sizeHint().width() + g::kGrid - 1) / g::kGrid * g::kGrid);
  chip->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  layout->insertWidget(index >= 0 ? index : layout->count() - 1, chip);
}
// The side padding of theme::grid::responsive() for any container. It stores each
// layout's margins as they are when added (the base) and sets base + padding on
// the left and right whenever the width moves a padding step. At the minimum
// width the padding is 0, so nothing moves. With a `watched` widget it follows
// that widget's Resize events (one filter, no timers); PropertyGrid drives it
// from its own viewport filter instead.
class SidePadding final : public QObject {
 public:
  explicit SidePadding(QWidget *watched = nullptr)
      : QObject(watched), watched_(watched)
  {
    if (watched)
      watched->installEventFilter(this);
  }
  // Adds a layout; its current margins are the base. Applies the current padding.
  void add(QLayout *layout)
  {
    if (!layout)
      return;
    entries_.push_back({layout, layout->contentsMargins()});
    layout->setContentsMargins(side_margins(entries_.back().base));
  }
  // The margins `layout` had when it was added.
  QMargins base(const QLayout *layout) const
  {
    for (const auto &entry : entries_)
      if (entry.layout == layout)
        return entry.base;
    return {};
  }
  void apply()
  {
    if (watched_)
      apply_width(watched_->width());
  }
  // The padding for a width, so a test can drive it without a window.
  void apply_width(int width)
  {
    const auto m = theme::grid::responsive(width);
    set_padding(m.padding, m.shift);
  }
  // `shift` is extra room on the left only (past the field's maximum width).
  void set_padding(int padding, int shift = 0)
  {
    if (padding == padding_ && shift == shift_)
      return;
    padding_ = padding;
    shift_ = shift;
    for (const auto &entry : entries_)
      if (entry.layout)
        entry.layout->setContentsMargins(side_margins(entry.base));
  }
  int padding() const
  {
    return padding_;
  }

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (event->type() == QEvent::Resize && watched == watched_)
      apply();
    return QObject::eventFilter(watched, event);
  }

 private:
  struct Entry {
    QPointer<QLayout> layout;
    QMargins base;
  };
  QMargins side_margins(const QMargins &base) const
  {
    return {base.left() + padding_ + shift_, base.top(), base.right() + padding_, base.bottom()};
  }
  QPointer<QWidget> watched_;
  std::vector<Entry> entries_;
  int padding_ = 0;
  int shift_ = 0;
};
class PropertyGrid final : public QObject {
 public:
  // Marks a whole panel widget (a layout of its own, such as LevelsPanel) so it
  // follows the content block: inset to the label edge, ending where the
  // dividers end. Call before the first apply()/refresh().
  static void mark_panel(QWidget *panel)
  {
    if (!panel)
      return;
    panel->setProperty("propertyPanel", true);
    // A Maximum vertical policy caps the panel at its sizeHint height, which is the
    // unwrapped height; rows that wrap at a narrow width then overflow the panel.
    // Preferred lets the parent give it its heightForWidth.
    if (panel->sizePolicy().verticalPolicy() == QSizePolicy::Maximum)
      panel->setSizePolicy(panel->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
  }
  // `panel` is the scroll area's widget; its layout's side margins carry the
  // padding, starting from the margins it has now.
  PropertyGrid(QScrollArea *scroll, QWidget *panel)
      : QObject(scroll), scroll_(scroll), panel_(panel)
  {
    side_.add(panel->layout());
    base_margins_ = side_.base(panel->layout());
    scroll->viewport()->installEventFilter(this);
  }
  // Applies the grid for the viewport's current width. Called after the rows
  // are aligned, and from the Resize filter.
  void apply()
  {
    if (!scroll_ || !panel_)
      return;
    apply_width(scroll_->viewport()->width());
  }
  // After rows were added or aligned: apply again even if the width is the same.
  void refresh()
  {
    applied_ = false;
    apply();
  }
  // The same pass for a given width, so a test can drive it without a window.
  void apply_width(int available)
  {
    namespace g = theme::grid;
    const int widest = widest_label();
    const g::Responsive m = g::responsive(available, widest);
    if (applied_ && available == last_available_ && m.padding == last_.padding &&
        m.shift == last_.shift && m.label_width == last_.label_width && m.field_width == last_.field_width)
      return;
    applied_ = true;
    last_available_ = available;
    last_ = m;
    panel_->setUpdatesEnabled(false);
    side_.set_padding(m.padding, m.shift);
    for (auto *line : panel_->findChildren<QWidget *>()) {
      if (line->property("propertyContent").toBool()) {
        line->setFixedWidth(m.content_width);
        continue;
      }
      if (line->property("propertyPanel").toBool()) {
        // A whole panel (Levels, Filter, ...): its controls span the content block,
        // label edge to the end of the button column, like the rows around it.
        if (auto *inner = line->layout()) {
          if (!line->property("propertyPanelInset").toBool()) {
            const QMargins own = inner->contentsMargins();
            line->setProperty("propertyPanelBaseRight", own.right());
            inner->setContentsMargins(own.left() + g::kRowInset, own.top(), own.right(),
                                      own.bottom());
            line->setProperty("propertyPanelInset", true);
          }
          // The panel gets the whole column width. A maximum width made the parent
          // lay it out narrower than the width it measured heightForWidth at, so the
          // rows that wrapped at the narrower width overlapped (Warp at 296 px).
          // The right edge on line_right is a layout margin instead.
          const int column = available - base_margins_.left() - base_margins_.right() -
                             2 * m.padding - m.shift;
          const int cap = m.line_right - base_margins_.left() - m.padding - m.shift;
          const QMargins own = inner->contentsMargins();
          inner->setContentsMargins(own.left(), own.top(),
                                    line->property("propertyPanelBaseRight").toInt() +
                                        std::max(0, column - cap),
                                    own.bottom());
        }
        continue;
      }
      if (line->property("propertyHint").toBool()) {
        line->setMaximumWidth(g::kRowInset + m.content_width);
        continue;
      }
      if (!line->property("propertyGrid").toBool())
        continue;
      auto *layout = qobject_cast<QHBoxLayout *>(line->layout());
      if (!layout || layout->count() < 2)
        continue;
      if (auto *label = qobject_cast<QLabel *>(layout->itemAt(0)->widget()))
        label->setFixedWidth(m.label_width);
      if (auto *value = layout->itemAt(1)->widget())
        value->setFixedWidth(m.field_width);
    }
    for (auto *child : panel_->findChildren<QWidget *>()) {
      if (auto *section = dynamic_cast<PropertySection *>(child))
        section->set_content_width(m.content_width);
    }
    panel_->setUpdatesEnabled(true);
  }
  const theme::grid::Responsive &metrics() const
  {
    return last_;
  }

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (event->type() == QEvent::Resize && scroll_ && watched == scroll_->viewport())
      apply();
    return QObject::eventFilter(watched, event);
  }

 private:
  // The longest label on a grid row, so a long name widens the column for every
  // row alike (align_property_rows does the same at build time).
  int widest_label() const
  {
    int widest = theme::grid::kLabelWidth;
    for (auto *line : panel_->findChildren<QWidget *>()) {
      if (!line->property("propertyGrid").toBool())
        continue;
      auto *layout = qobject_cast<QHBoxLayout *>(line->layout());
      if (!layout || layout->count() < 2)
        continue;
      if (auto *label = qobject_cast<QLabel *>(layout->itemAt(0)->widget()))
        widest = std::max(widest, label->sizeHint().width());
    }
    return widest;
  }
  QPointer<QScrollArea> scroll_;
  QPointer<QWidget> panel_;
  QMargins base_margins_;
  SidePadding side_{nullptr};
  theme::grid::Responsive last_{};
  bool applied_ = false;
  int last_available_ = -1;
};
}  // namespace bts
