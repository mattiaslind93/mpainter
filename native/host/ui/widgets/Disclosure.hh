// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A disclosure heading ("Physical size", "Details") that folds its content
// open and shut the way Properties sections do: 220 ms on the critically
// damped clean-design "small" spring, the heading still, only what is below
// it moving. The content keeps its natural height inside a clip, so its rows
// are never squeezed on top of each other while the clip grows. A click while
// it moves turns it around from where it is; Reduce motion makes it instant.
#include "Theme.hh"
#include <QEasingCurve>
#include <QEvent>
#include <QPropertyAnimation>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
namespace bts {
class DisclosureClip final : public QWidget {
 public:
  DisclosureClip(QWidget *content, QWidget *parent) : QWidget(parent), content_(content)
  {
    setObjectName(content->objectName() + "Clip");
    content->setParent(this);
    content->installEventFilter(this);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  }
  QSize sizeHint() const override
  {
    return {content_->sizeHint().width(), natural_height(width())};
  }
  QSize minimumSizeHint() const override
  {
    return {content_->minimumSizeHint().width(), 0};
  }
  bool hasHeightForWidth() const override
  {
    return true;
  }
  int heightForWidth(int width) const override
  {
    return std::min(natural_height(width), maximumHeight());
  }
  int natural_height(int width) const
  {
    return content_->hasHeightForWidth() ? content_->heightForWidth(width) :
                                           content_->sizeHint().height();
  }

 protected:
  void resizeEvent(QResizeEvent *event) override
  {
    QWidget::resizeEvent(event);
    place();
  }
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (watched == content_ && event->type() == QEvent::LayoutRequest) {
      updateGeometry();
      place();
    }
    return QWidget::eventFilter(watched, event);
  }

 private:
  void place()
  {
    content_->setGeometry(0, 0, width(), std::max(natural_height(width()), height()));
  }
  QWidget *content_;
};

// Wraps `content` in a clip, wires `heading` (checked = open) to fold it and
// returns the clip, which takes the content's place in the layout.
inline QWidget *make_disclosure(QToolButton *heading, QWidget *content, QWidget *parent)
{
  heading->setCheckable(true);
  heading->setProperty("disclosure", true);
  heading->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  heading->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  auto *clip = new DisclosureClip(content, parent);
  auto *fold = new QPropertyAnimation(clip, "maximumHeight", clip);
  fold->setDuration(theme::FoldMs);
  QEasingCurve spring(QEasingCurve::BezierSpline);
  spring.addCubicBezierSegment(QPointF(0.325, 0.5), QPointF(0.15, 1.0), QPointF(1.0, 1.0));
  fold->setEasingCurve(spring);
  const auto settle = [clip, heading] {
    const bool open = heading->isChecked();
    clip->setVisible(open);
    clip->setMaximumHeight(open ? QWIDGETSIZE_MAX : 0);
  };
  QObject::connect(fold, &QPropertyAnimation::finished, clip, settle);
  QObject::connect(heading, &QToolButton::toggled, clip, [=](bool open) {
    heading->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    const int current = clip->isHidden() ? 0 : std::min(clip->height(), clip->maximumHeight());
    fold->stop();
    if (theme::reduce_motion() || !clip->window()->isVisible()) {
      settle();
      return;
    }
    clip->setMaximumHeight(current);
    clip->setVisible(true);
    fold->setStartValue(current);
    const int width = clip->width() > 0 ? clip->width() :
                      clip->parentWidget() ? clip->parentWidget()->contentsRect().width() :
                                             1;
    fold->setEndValue(open ? clip->natural_height(std::max(width, 1)) : 0);
    fold->start();
  });
  heading->setArrowType(heading->isChecked() ? Qt::DownArrow : Qt::RightArrow);
  settle();
  return clip;
}
}  // namespace bts
