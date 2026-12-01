// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Keeps a toolbar row inside the toolbar's width without a scroll area. The row is made of
// segments, each with a priority. When the row is too wide, segments keep their place in the row
// in priority order while they fit; the rest move into a popup opened from a "more" button at
// the end of the row, and move back when there is room again. The widgets themselves move, so their object names, signals
// and state stay the same, and the popup is a child of the toolbar, so findChild() on any
// ancestor still finds them. The row is recomputed when the toolbar is resized or shown and
// when a segment is shown, hidden or changes its own layout.
#include <QBoxLayout>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QEasingCurve>
#include <QPainter>
#include <QPoint>
#include <QPropertyAnimation>
#include <QRect>
#include <QScreen>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>
#include "Theme.hh"
namespace bts {
class ToolbarOverflow : public QObject {
 public:
  // `layout` is the toolbar's own row. `more` is added at its end and opens the popup.
  ToolbarOverflow(QWidget *toolbar, QHBoxLayout *layout, QToolButton *more)
      : QObject(toolbar),
        toolbar_(toolbar),
        layout_(layout),
        more_(more),
        popup_(new QFrame(toolbar, Qt::Popup | Qt::FramelessWindowHint)),
        fade_(new QPropertyAnimation(popup_, "windowOpacity", this))
  {
    popup_->setObjectName("contextToolbarOverflow");
    // A popover, not a window: a rounded panel painted in eventFilter on a
    // transparent window, 8 px inside, and a 110 ms fade in (clean-design).
    // Style sheet backgrounds are not drawn on a translucent top-level on macOS.
    popup_->setAttribute(Qt::WA_TranslucentBackground);
    popup_->installEventFilter(this);
    fade_->setDuration(110);
    fade_->setEasingCurve(QEasingCurve::OutCubic);
    fade_->setStartValue(0.0);
    fade_->setEndValue(1.0);
    popup_layout_ = new QVBoxLayout(popup_);
    popup_layout_->setContentsMargins(8, 8, 8, 8);
    popup_layout_->setSpacing(theme::Space);
    popup_layout_->setSizeConstraint(QLayout::SetFixedSize);
    layout_->addWidget(more_);
    more_->hide();
    connect(more_, &QToolButton::clicked, this, [this] { open(); });
    toolbar_->installEventFilter(this);
  }
  // Appends a segment to the row. A lower priority number is more important and leaves the
  // row later.
  void add(QWidget *segment, int priority)
  {
    layout_->insertWidget(layout_->indexOf(more_), segment);
    entries_.push_back({segment, priority, false});
    segment->installEventFilter(this);
    schedule();
  }
  // A stretch between segments. It never moves into the popup.
  void add_stretch()
  {
    layout_->insertStretch(layout_->indexOf(more_));
    entries_.push_back({nullptr, 0, false});
  }
  QFrame *popup() const
  {
    return popup_;
  }

 protected:
  bool eventFilter(QObject *object, QEvent *event) override
  {
    if (object == popup_) {
      if (event->type() != QEvent::Paint)
        return false;
      QPainter painter(popup_);
      painter.setRenderHint(QPainter::Antialiasing);
      painter.setPen(QColor(255, 255, 255, 20));
      painter.setBrush(QColor(theme::Header));
      painter.drawRoundedRect(QRectF(popup_->rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
      return true;
    }
    switch (event->type()) {
      case QEvent::Resize:
      case QEvent::Show:
      case QEvent::ShowToParent:
      case QEvent::HideToParent:
      case QEvent::LayoutRequest:
        schedule();
        break;
      default:
        break;
    }
    return QObject::eventFilter(object, event);
  }

 private:
  struct Entry {
    QWidget *widget;
    int priority;
    bool overflowed;
  };

  // The owner hid it on purpose; moving between parents alone does not count.
  static bool wanted(const QWidget *widget)
  {
    return !(widget->isHidden() && widget->testAttribute(Qt::WA_WState_ExplicitShowHide));
  }

  // The width the row's layout gives the widget: its hint, kept within its own limits.
  static int width_of(const QWidget *widget)
  {
    return std::min(std::max(widget->sizeHint().width(), widget->minimumWidth()),
                    widget->maximumWidth());
  }

  void schedule()
  {
    if (pending_)
      return;
    pending_ = true;
    QTimer::singleShot(0, this, [this] {
      pending_ = false;
      relayout();
    });
  }

  void relayout()
  {
    const QMargins margins = layout_->contentsMargins();
    const int available = toolbar_->width() - margins.left() - margins.right();
    const int gap = layout_->spacing();
    std::vector<int> widths(entries_.size(), 0);
    for (std::size_t i = 0; i < entries_.size(); ++i)
      if (entries_[i].widget && wanted(entries_[i].widget))
        widths[i] = width_of(entries_[i].widget);
    // Everything stays in the row when it all fits. Otherwise the row also holds the "more"
    // button, and segments take the room left in priority order (lowest number first; within
    // one priority, left to right). A segment that does not fit moves to the popup and the next
    // one is tried, so a wide segment never pushes out narrower ones that fit.
    int total = 0, count = 0;
    for (const int width : widths)
      if (width > 0) {
        total += width;
        ++count;
      }
    std::vector<bool> out(entries_.size(), false);
    bool any_out = false;
    if (total + gap * std::max(0, count - 1) > available) {
      std::vector<std::size_t> order;
      for (std::size_t i = 0; i < entries_.size(); ++i)
        if (widths[i] > 0)
          order.push_back(i);
      std::stable_sort(order.begin(), order.end(), [this](std::size_t a, std::size_t b) {
        return entries_[a].priority < entries_[b].priority;
      });
      int used = width_of(more_);
      // Once a segment of some priority has not fit, nothing of a lower priority (a higher
      // number) stays in the row: Bake must not stay while a view control is gone.
      int missed = std::numeric_limits<int>::max();
      for (const std::size_t i : order) {
        if (entries_[i].priority <= missed && used + gap + widths[i] <= available)
          used += gap + widths[i];
        else {
          missed = std::min(missed, entries_[i].priority);
          out[i] = true;
          any_out = true;
        }
      }
    }
    // Entries before i are already in their new place, so counting them gives the position.
    for (std::size_t i = 0; i < entries_.size(); ++i) {
      Entry &entry = entries_[i];
      if (!entry.widget || entry.overflowed == out[i])
        continue;
      entry.overflowed = out[i];
      int position = 0;
      for (std::size_t j = 0; j < i; ++j)
        if (entries_[j].overflowed == entry.overflowed)
          ++position;
      if (entry.overflowed) {
        layout_->removeWidget(entry.widget);
        popup_layout_->insertWidget(position, entry.widget);
      }
      else {
        popup_layout_->removeWidget(entry.widget);
        layout_->insertWidget(position, entry.widget);
      }
      // Undo/Redo stay icon-only in the row; in the popup they show the shortcut
      // that refresh_history_actions put on the action tooltip.
      for (auto *button : entry.widget->findChildren<QToolButton *>()) {
        if (button->objectName() != "undoToolbar" && button->objectName() != "redoToolbar")
          continue;
        if (entry.overflowed) {
          const QString tip = button->defaultAction() ? button->defaultAction()->toolTip()
                                                      : button->toolTip();
          button->setText(tip.isEmpty() ? button->text() : tip);
          button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
          button->adjustSize();
          button->setMinimumWidth(button->sizeHint().width());
        }
        else {
          button->setMinimumWidth(0);
          button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        }
      }
    }
    more_->setVisible(any_out);
    if (!any_out)
      popup_->hide();
  }

  void open()
  {
    popup_->adjustSize();
    const QPoint corner = more_->mapToGlobal(QPoint(more_->width(), more_->height()));
    // 6 px below the toolbar so the popover does not cover it.
    QPoint at(corner.x() - popup_->width(), corner.y() + 6);
    if (const QScreen *screen = more_->screen()) {
      const QRect area = screen->availableGeometry();
      at.setX(std::clamp(
          at.x(), area.left(), std::max(area.left(), area.right() + 1 - popup_->width())));
    }
    popup_->move(at);
    fade_->stop();
    const bool still = theme::reduce_motion();
    popup_->setWindowOpacity(still ? 1.0 : 0.0);
    popup_->show();
    if (!still)
      fade_->start();
  }

  QWidget *toolbar_;
  QHBoxLayout *layout_;
  QToolButton *more_;
  QFrame *popup_;
  QPropertyAnimation *fade_;
  QVBoxLayout *popup_layout_ = nullptr;
  std::vector<Entry> entries_;
  bool pending_ = false;
};
}  // namespace bts
