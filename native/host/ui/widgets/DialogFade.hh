// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Fades an app dialog in over 150 ms (OutCubic) and out over 120 ms (InCubic),
// the way New project does (clean-design sheet timing). Only the dialog's own
// window opacity moves, so nothing beneath it repaints.
//
// - Escape, the title bar's close button and a QDialogButtonBox wired to
//   accept()/reject() all fade out first, then finish with done().
// - Escape or Cancel while the dialog is still fading in turns the fade around
//   from the current alpha; input is never blocked or queued.
// - A dialog subclass that overrides done() calls intercept() first, so its
//   own accept paths (QFileDialog's Open/Save) fade out as well, and calls
//   attach(this, true): Escape and close then go through its reject(), so a
//   reject() that refuses to close (an export in progress) is respected.
// - Reduce motion (theme::reduce_motion()) makes every step instant.
#include "Theme.hh"
#include <QDialog>
#include <QDialogButtonBox>
#include <QEasingCurve>
#include <QEvent>
#include <QKeyEvent>
#include <QPointer>
#include <QPropertyAnimation>
#include <algorithm>
namespace bts {
class DialogFade final : public QObject {
 public:
  static DialogFade *attach(QDialog *dialog, bool overrides_done = false)
  {
    auto *fade = of(dialog);
    if (!fade)
      fade = new DialogFade(dialog);
    fade->overrides_done_ = overrides_done;
    return fade;
  }
  static DialogFade *of(QDialog *dialog)
  {
    return dynamic_cast<DialogFade *>(
        dialog->findChild<QObject *>("btsDialogFade", Qt::FindDirectChildrenOnly));
  }
  // Returns true when the fade has taken over this done(result); the caller
  // returns at once and done() runs again when the fade ends.
  bool intercept(int result)
  {
    if (passing_)
      return false;
    if (!dialog_->isVisible() || theme::reduce_motion()) {
      fade_->stop();
      closing_ = false;
      dialog_->setWindowOpacity(1.0);
      return false;
    }
    result_ = result;
    if (closing_)
      return true;
    closing_ = true;
    const double from = dialog_->windowOpacity();
    fade_->stop();
    fade_->setDuration(std::max(1, int(theme::DialogOutMs * from)));
    fade_->setEasingCurve(QEasingCurve::InCubic);
    fade_->setStartValue(from);
    fade_->setEndValue(0.0);
    fade_->start();
    return true;
  }
  void finish(int result)
  {
    if (!intercept(result))
      dialog_->done(result);
  }

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (watched != dialog_)
      return false;
    switch (event->type()) {
      case QEvent::Show:
        rewire_buttons();
        fade_in();
        break;
      case QEvent::KeyPress: {
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) {
          reject();
          return true;
        }
        break;
      }
      case QEvent::Close:
        if (!passing_ && dialog_->isVisible() && !theme::reduce_motion()) {
          event->ignore();
          reject();
          return true;
        }
        break;
      default:
        break;
    }
    return false;
  }

 private:
  explicit DialogFade(QDialog *dialog)
      : QObject(dialog), dialog_(dialog), fade_(new QPropertyAnimation(dialog, "windowOpacity", this))
  {
    setObjectName("btsDialogFade");
    dialog->installEventFilter(this);
    connect(fade_, &QPropertyAnimation::finished, this, [this] {
      if (!closing_)
        return;
      closing_ = false;
      passing_ = true;
      dialog_->done(result_);
      passing_ = false;
      if (dialog_)
        dialog_->setWindowOpacity(1.0);
    });
  }
  void reject()
  {
    if (overrides_done_)
      dialog_->reject();
    else
      finish(QDialog::Rejected);
  }
  void fade_in()
  {
    if (closing_)
      return;
    fade_->stop();
    if (theme::reduce_motion()) {
      dialog_->setWindowOpacity(1.0);
      return;
    }
    fade_->setDuration(theme::DialogInMs);
    fade_->setEasingCurve(QEasingCurve::OutCubic);
    fade_->setStartValue(0.0);
    fade_->setEndValue(1.0);
    dialog_->setWindowOpacity(0.0);
    fade_->start();
  }
  // Button boxes connected straight to accept()/reject() go through the fade.
  // Connections to anything else (a validating lambda) are left alone.
  void rewire_buttons()
  {
    if (rewired_ || overrides_done_)
      return;
    rewired_ = true;
    for (auto *box : dialog_->findChildren<QDialogButtonBox *>()) {
      if (QObject::disconnect(box, &QDialogButtonBox::accepted, dialog_, &QDialog::accept))
        connect(box, &QDialogButtonBox::accepted, this, [this] { finish(QDialog::Accepted); });
      if (QObject::disconnect(box, &QDialogButtonBox::rejected, dialog_, &QDialog::reject))
        connect(box, &QDialogButtonBox::rejected, this, [this] { finish(QDialog::Rejected); });
    }
  }
  QPointer<QDialog> dialog_;
  QPropertyAnimation *fade_;
  int result_ = QDialog::Rejected;
  bool closing_ = false;
  bool passing_ = false;
  bool rewired_ = false;
  bool overrides_done_ = false;
};
}  // namespace bts
