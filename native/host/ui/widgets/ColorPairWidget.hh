// SPDX-License-Identifier: GPL-3.0-or-later
#include "Theme.hh"
#pragma once
#include <QColor>
#include <QEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QWidget>
#include <functional>
namespace bts {
// The brush colour pair at the foot of the tool rail: base colour on top to the left, secondary
// below to the right, and a swap corner at the top right, the way Krita and Photoshop show it.
// It only draws; the two ColorPicker rows in Properties own the colours and their popups.
class ColorPairWidget final : public QWidget {
 public:
  std::function<void()> primary_clicked, secondary_clicked, swap_clicked;
  ColorPairWidget(int side, QWidget *parent) : QWidget(parent)
  {
    setFixedSize(side, side);
    // A click must not move keyboard focus out of the viewport.
    setFocusPolicy(Qt::NoFocus);
    setCursor(Qt::PointingHandCursor);
    setAccessibleName("Brush colours");
    refresh_tip();
  }
  void set_colors(const QColor &primary, const QColor &secondary)
  {
    if (primary == primary_ && secondary == secondary_)
      return;
    primary_ = primary;
    secondary_ = secondary;
    refresh_tip();
    update();
  }
  // Enabled while `row` is not hidden on purpose. The rail stays visible when the Properties dock
  // is closed, so only the row's own show/hide state counts, not whether it is on screen.
  void follow(QWidget *row)
  {
    row_ = row;
    row->installEventFilter(this);
    setEnabled(!row->isHidden());
    refresh_tip();
  }

 protected:
  bool eventFilter(QObject *object, QEvent *event) override
  {
    if (object == row_ &&
        (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent))
    {
      setEnabled(!row_->isHidden());
      refresh_tip();
      update();
    }
    return QWidget::eventFilter(object, event);
  }
  void paintEvent(QPaintEvent *) override
  {
    QPainter painter(this);
    if (!isEnabled())
      painter.setOpacity(.4);
    const auto swatch = [&](const QRect &area, const QColor &color) {
      painter.setPen(QColor(bts::theme::Separator));
      painter.setBrush(color);
      painter.drawRect(area.adjusted(0, 0, -1, -1));
      painter.setPen(QColor(bts::theme::Muted));
      painter.setBrush(Qt::NoBrush);
      painter.drawRect(area.adjusted(1, 1, -2, -2));
    };
    swatch(secondary_area(), secondary_);
    swatch(primary_area(), primary_);
    // Two-headed arrow from the primary swatch's corner to the secondary's.
    const QRectF corner = QRectF(swap_area()).adjusted(1.5, 1.5, -1.5, -1.5);
    const qreal head = corner.width() / 3;
    QPainterPath path;
    path.moveTo(corner.left(), corner.top() + head);
    path.lineTo(corner.left(), corner.top());
    path.lineTo(corner.left() + head, corner.top());
    path.moveTo(corner.left(), corner.top());
    path.lineTo(corner.right(), corner.bottom());
    path.moveTo(corner.right() - head, corner.bottom());
    path.lineTo(corner.right(), corner.bottom());
    path.lineTo(corner.right(), corner.bottom() - head);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(bts::theme::Text), 1));
    painter.drawPath(path);
  }
  void mouseReleaseEvent(QMouseEvent *event) override
  {
    if (event->button() != Qt::LeftButton)
      return QWidget::mouseReleaseEvent(event);
    const QPoint at = event->position().toPoint();
    const auto call = [](const std::function<void()> &f) {
      if (f)
        f();
    };
    if (swap_area().contains(at))
      call(swap_clicked);
    else if (primary_area().contains(at))
      call(primary_clicked);
    else if (secondary_area().contains(at))
      call(secondary_clicked);
    event->accept();
  }

 private:
  QColor primary_{Qt::black}, secondary_{Qt::white};
  QWidget *row_ = nullptr;
  // Each swatch covers two thirds of the side; the swatches overlap in the middle third.
  int box() const
  {
    return width() * 2 / 3;
  }
  QRect primary_area() const
  {
    return {0, 0, box(), box()};
  }
  QRect secondary_area() const
  {
    return {width() - box(), height() - box(), box(), box()};
  }
  QRect swap_area() const
  {
    return {box(), 0, width() - box(), height() - box()};
  }
  void refresh_tip()
  {
    setToolTip(isEnabled() ?
                   QString("Base %1, secondary %2. Click a colour to choose it, the arrow to swap")
                       .arg(primary_.name().toUpper(), secondary_.name().toUpper()) :
                   QString("Select a paint layer to choose a color"));
  }
};
}  // namespace bts
