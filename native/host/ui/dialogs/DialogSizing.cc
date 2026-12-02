// SPDX-License-Identifier: GPL-3.0-or-later
#include "DialogSizing.hh"

#include <QDialog>
#include <QEvent>
#include <QGuiApplication>
#include <QLayout>
#include <QPointer>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>

#include <algorithm>

namespace bts {
namespace {

// Space left free around a dialog on the available screen before its form scrolls.
constexpr int ScreenMargin = 80;
// Text lines of form a dialog keeps visible at its minimum height.
constexpr int MinimumVisibleLines = 12;

QScreen *dialog_screen(const QDialog &dialog)
{
  if (const QWidget *parent = dialog.parentWidget())
    if (QScreen *screen = parent->window()->screen())
      return screen;
  if (QScreen *screen = dialog.screen())
    return screen;
  return QGuiApplication::primaryScreen();
}

QSize screen_limit(const QDialog &dialog)
{
  const QScreen *screen = dialog_screen(dialog);
  if (!screen)
    return {QWIDGETSIZE_MAX, QWIDGETSIZE_MAX};
  const QSize available = screen->availableGeometry().size();
  return {std::max(0, available.width() - ScreenMargin),
          std::max(0, available.height() - ScreenMargin)};
}

int scroll_chrome_width(const QScrollArea &scroll)
{
  const int bar = scroll.style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, &scroll);
  return bar + 2 * scroll.frameWidth();
}

// The form's height when it is laid out at `width`.
int content_height(QWidget &body, int width)
{
  if (QLayout *layout = body.layout())
    layout->activate();
  const int hint = body.sizeHint().height();
  if (body.hasHeightForWidth())
    return std::max(hint, body.heightForWidth(width));
  return hint;
}

// Keeps the scroll bar's width free on the right while the bar is hidden, so the
// form's right-hand column stays put when the bar appears.
class ScrollBarRoom final : public QObject {
 public:
  explicit ScrollBarRoom(QScrollArea &scroll) : QObject(&scroll), scroll_(&scroll)
  {
    QLayout *form = scroll.widget() ? scroll.widget()->layout() : nullptr;
    if (!form)
      return;
    const int bar = scroll.style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, &scroll);
    const QMargins base = form->contentsMargins();
    // The form's right margin holds the bar's width while the bar is hidden and
    // gives it back when the bar takes that space.
    const auto reserve = [form, base, bar](bool shown) {
      form->setContentsMargins(base.left(), base.top(), base.right() + (shown ? 0 : bar),
                               base.bottom());
    };
    connect(scroll.verticalScrollBar(), &QScrollBar::rangeChanged, this,
            [reserve](int, int max) { reserve(max > 0); });
    reserve(scroll.verticalScrollBar()->maximum() > 0);
  }

 private:
  QPointer<QScrollArea> scroll_;
};

// Keeps the scroll area at least as wide as the form, so the form never needs a
// horizontal scroll bar and nothing is cropped at its right edge.
int pin_minimum_width(QScrollArea &scroll)
{
  QWidget *body = scroll.widget();
  if (QLayout *layout = body->layout())
    layout->activate();
  const int width = body->minimumSizeHint().width() + scroll_chrome_width(scroll);
  scroll.setMinimumWidth(std::max(scroll.minimumWidth(), width));
  scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  return width;
}

// The dialog size at which the scroll area shows the whole form without scrolling.
QSize full_content_size(QDialog &dialog, QScrollArea &scroll, int dialog_width)
{
  QWidget *body = scroll.widget();
  const int min_width = pin_minimum_width(scroll);
  const int chrome_width = dialog.minimumSizeHint().width() - min_width;
  const int body_width = std::max(min_width, dialog_width - std::max(0, chrome_width)) -
                         scroll_chrome_width(scroll);
  const int full_height = content_height(*body, body_width) + 2 * scroll.frameWidth();

  // Let the dialog's own layout add everything around the scroll area (buttons,
  // headers, side columns) by asking it for its size with the form fully shown.
  const int saved_minimum = scroll.minimumHeight();
  scroll.setMinimumHeight(full_height);
  if (QLayout *layout = dialog.layout())
    layout->activate();
  const QSize full = dialog.minimumSizeHint().expandedTo(dialog.sizeHint());
  scroll.setMinimumHeight(saved_minimum);
  if (QLayout *layout = dialog.layout())
    layout->activate();
  return full;
}

// Minimum height that keeps the whole form visible, or a useful part of it.
int minimum_height(QDialog &dialog, QScrollArea &scroll, QSize target, FormMinimum minimum)
{
  const QSize limit = screen_limit(dialog);
  if (minimum == FormMinimum::WholeForm)
    return std::min(target.height(), limit.height());
  const int lines = MinimumVisibleLines * scroll.widget()->fontMetrics().lineSpacing();
  return std::min({target.height(), limit.height(), dialog.minimumSizeHint().height() + lines});
}

class ContentFollow final : public QObject {
 public:
  ContentFollow(QDialog &dialog, QScrollArea &scroll, QSize preferred, FormMinimum minimum)
      : QObject(&dialog), dialog_(&dialog), scroll_(&scroll), preferred_(preferred),
        minimum_(minimum), fitted_(dialog.size())
  {
    scroll.widget()->installEventFilter(this);
  }

  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (event->type() == QEvent::LayoutRequest && !pending_) {
      pending_ = true;
      QTimer::singleShot(0, this, [this] {
        pending_ = false;
        follow();
      });
    }
    return QObject::eventFilter(watched, event);
  }

 private:
  void follow()
  {
    if (!dialog_ || !scroll_ || !scroll_->widget())
      return;
    const QSize target = scroll_dialog_target_size(*dialog_, *scroll_, preferred_);
    const int min_height = minimum_height(*dialog_, *scroll_, target, minimum_);
    dialog_->setMinimumHeight(min_height);
    // Follow the form both ways while the dialog still has the size we gave it;
    // once the user has resized it, only grow so their choice is kept.
    const bool user_sized = dialog_->size() != fitted_;
    const QSize next = user_sized ? dialog_->size().expandedTo(target) : target;
    if (next != dialog_->size())
      dialog_->resize(next);
    fitted_ = user_sized ? fitted_ : dialog_->size();
  }

  QPointer<QDialog> dialog_;
  QPointer<QScrollArea> scroll_;
  QSize preferred_;
  FormMinimum minimum_;
  QSize fitted_;
  bool pending_ = false;
};

}  // namespace

QSize scroll_dialog_target_size(QDialog &dialog, QScrollArea &scroll, QSize preferred)
{
  const QSize limit = screen_limit(dialog);
  const int width = std::min(
      limit.width(),
      std::max({preferred.width(), dialog.minimumSizeHint().width(), dialog.width()}));
  const QSize full = full_content_size(dialog, scroll, width);
  return QSize(std::max(width, std::min(limit.width(), full.width())),
               std::min(limit.height(), std::max(preferred.height(), full.height())));
}

void fit_dialog_to_scroll_content(QDialog &dialog,
                                  QScrollArea &scroll,
                                  QSize preferred,
                                  FormMinimum minimum)
{
  if (!scroll.widget())
    return;
  dialog.ensurePolished();
  scroll.widget()->ensurePolished();
  new ScrollBarRoom(scroll);
  pin_minimum_width(scroll);
  const QSize target = scroll_dialog_target_size(dialog, scroll, preferred);
  const QSize limit = screen_limit(dialog);
  // A minimum width the caller set (Baking keeps 840 px) is kept.
  const int min_width = std::max(dialog.minimumWidth(), dialog.minimumSizeHint().width());
  dialog.setMinimumSize(std::min(min_width, limit.width()),
                        minimum_height(dialog, scroll, target, minimum));
  dialog.resize(target);
  new ContentFollow(dialog, scroll, preferred, minimum);
}

}  // namespace bts
