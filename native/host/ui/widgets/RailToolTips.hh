// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Shows the tooltips of a vertical rail's buttons beside the rail, centred on
// the button, instead of under the pointer where they covered the next tool
// (C-P3-9). The utility rail on the right edge shows them to its left.
#include <QApplication>
#include <QEvent>
#include <QHelpEvent>
#include <QToolButton>
#include <QToolTip>
#include <QWidget>
namespace bts {
class RailToolTips final : public QObject {
 public:
  RailToolTips(QWidget *rail, bool left_of_rail) : QObject(rail), rail_(rail), left_(left_of_rail)
  {
    for (auto *button : rail->findChildren<QToolButton *>())
      button->installEventFilter(this);
  }

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (event->type() != QEvent::ToolTip)
      return false;
    auto *button = qobject_cast<QToolButton *>(watched);
    if (!button || button->toolTip().isEmpty())
      return false;
    const QPoint top = button->mapTo(rail_, QPoint(0, 0));
    const int gap = 8;
    QToolTip::showText(rail_->mapToGlobal(QPoint(left_ ? -gap : rail_->width() + gap, top.y())),
                       button->toolTip(),
                       button,
                       {},
                       -1);
    // QToolTip offsets the label from the point it is given; place it exactly:
    // beside the rail, centred on the button.
    for (auto *label : QApplication::topLevelWidgets())
      if (label->inherits("QTipLabel") && label->isVisible()) {
        const int y = top.y() + (button->height() - label->height()) / 2;
        const int x = left_ ? -gap - label->width() : rail_->width() + gap;
        label->move(rail_->mapToGlobal(QPoint(x, y)));
      }
    return true;
  }

 private:
  QWidget *rail_;
  bool left_;
};
}  // namespace bts
