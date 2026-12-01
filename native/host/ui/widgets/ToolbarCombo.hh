// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A toolbar combo drawn as one flat surface: Input fill, 1 px Border hairline, 6 px radius, and
// the chevron on the same surface. The style sheet's combo box and Fusion's arrow cell are not
// used, so there is no bevelled or separate arrow cell (C-P2-27). Size hints still come from
// QComboBox and the style sheet's padding.
#include <QComboBox>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include "Theme.hh"
namespace bts {
class ToolbarCombo : public QComboBox {
 public:
  using QComboBox::QComboBox;

 protected:
  void paintEvent(QPaintEvent *) override
  {
    const bool enabled = isEnabled();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(QPen(QColor(hasFocus() ? theme::Accent : theme::Border), 1));
    painter.setBrush(QColor(theme::Input));
    painter.drawRoundedRect(box, theme::RadiusPx, theme::RadiusPx);
    constexpr int pad = 8, chevron_zone = 20;
    painter.setPen(QColor(enabled ? theme::Text : theme::Muted));
    const QRect text(pad, 0, width() - pad - chevron_zone, height());
    painter.drawText(
        text, Qt::AlignLeft | Qt::AlignVCenter,
        fontMetrics().elidedText(currentText(), Qt::ElideRight, text.width()));
    const QPointF c(width() - chevron_zone / 2.0 - 2, height() / 2.0);
    painter.setPen(QPen(QColor(enabled ? theme::ButtonText : theme::Disabled), 1.5,
                        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath chevron;
    chevron.moveTo(c.x() - 3.5, c.y() - 1.5);
    chevron.lineTo(c.x(), c.y() + 2);
    chevron.lineTo(c.x() + 3.5, c.y() - 1.5);
    painter.drawPath(chevron);
  }
};
}  // namespace bts
