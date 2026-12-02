// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Runs a callback when a widget is resized. One event filter, no timers; the
// callback is also run once by call(). Used by the panels whose columns follow
// theme::grid::responsive() without a PropertyGrid of their own.
#include <QEvent>
#include <QObject>
#include <QWidget>
#include <functional>
namespace bts {
class ResizeHook final : public QObject {
 public:
  ResizeHook(QWidget *watched, std::function<void()> callback)
      : QObject(watched), callback_(std::move(callback))
  {
    watched->installEventFilter(this);
  }
  void call() const
  {
    if (callback_)
      callback_();
  }

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (event->type() == QEvent::Resize || event->type() == QEvent::Show)
      call();
    return QObject::eventFilter(watched, event);
  }

 private:
  std::function<void()> callback_;
};
}  // namespace bts
