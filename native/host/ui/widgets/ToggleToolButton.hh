// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "Theme.hh"
#include <QColor>
#include <QPainter>
#include <QPaintEvent>
#include <QToolButton>

namespace bts {
// A tool button for an on/off switch (Console, Assets). It has no fill when on: the theme
// colours the icon with the accent and this adds a small dot under it. Panel buttons stay a
// plain QToolButton, which the theme fills while their panel is open.
class ToggleToolButton final : public QToolButton {
 public:
  using QToolButton::QToolButton;

 protected:
  void paintEvent(QPaintEvent *event) override
  {
    QToolButton::paintEvent(event);
    if (!isChecked())
      return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(bts::theme::Accent));
    p.drawEllipse(QPointF(width() / 2.0, height() - 3.0), 1.5, 1.5);
  }
};
}  // namespace bts
