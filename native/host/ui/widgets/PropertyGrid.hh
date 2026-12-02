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
#include <QHBoxLayout>
#include <QLabel>
#include <QMargins>
#include <QObject>
#include <QPointer>
#include <QScrollArea>
#include <QWidget>
#include <algorithm>
namespace bts {
class PropertyGrid final : public QObject {
 public:
  // Marks a whole panel widget (a layout of its own, such as LevelsPanel) so it
  // follows the content block: inset to the label edge, ending where the
  // dividers end. Call before the first apply()/refresh().
  static void mark_panel(QWidget *panel)
  {
    if (panel)
      panel->setProperty("propertyPanel", true);
  }
  // `panel` is the scroll area's widget; its layout's side margins carry the
  // padding, starting from the margins it has now.
  PropertyGrid(QScrollArea *scroll, QWidget *panel)
      : QObject(scroll), scroll_(scroll), panel_(panel)
  {
    base_margins_ = panel->layout() ? panel->layout()->contentsMargins() : QMargins();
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
    if (applied_ && m.padding == last_.padding && m.label_width == last_.label_width &&
        m.field_width == last_.field_width)
      return;
    applied_ = true;
    last_ = m;
    panel_->setUpdatesEnabled(false);
    if (auto *layout = panel_->layout())
      layout->setContentsMargins(base_margins_.left() + m.padding,
                                 base_margins_.top(),
                                 base_margins_.right() + m.padding,
                                 base_margins_.bottom());
    for (auto *line : panel_->findChildren<QWidget *>()) {
      if (line->property("propertyContent").toBool()) {
        line->setFixedWidth(m.content_width);
        continue;
      }
      if (line->property("propertyPanel").toBool()) {
        // A whole panel (Levels, Filter, ...): its controls span the content block,
        // label edge to the end of the button column, like the rows around it.
        if (auto *inner = line->layout();
            inner && !line->property("propertyPanelInset").toBool()) {
          const QMargins own = inner->contentsMargins();
          inner->setContentsMargins(own.left() + g::kRowInset, own.top(), own.right(),
                                    own.bottom());
          line->setProperty("propertyPanelInset", true);
        }
        line->setMaximumWidth(m.line_right - base_margins_.left() - m.padding);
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
  theme::grid::Responsive last_{};
  bool applied_ = false;
};
}  // namespace bts
