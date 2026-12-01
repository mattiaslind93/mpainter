// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A titled group inside the Properties panel: a heading that folds the group
// away, the controls under it, and the spacing the interface guide gives a
// section. It hides itself whenever everything inside it is hidden, so a
// heading never stands over empty space — docs/design/ui.md §7.2.
#include "Theme.hh"
#include <QEasingCurve>
#include <QEvent>
#include <QPointer>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
namespace bts {
// Shows the rows of a section at their natural height and clips them while the
// section folds. Animating the rows' own container squeezed every row into the
// shrinking height, so they were drawn on top of each other for a few frames.
class PropertySectionClip final : public QWidget {
 public:
  explicit PropertySectionClip(QWidget *parent) : QWidget(parent), rows_(new QWidget(this))
  {
    rows_->installEventFilter(this);
    // Always its natural height, cut only by the fold's maximum height. A
    // shrinkable clip let a cramped column squeeze open sections above a fold.
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  }
  QWidget *rows() const
  {
    return rows_;
  }
  QSize sizeHint() const override
  {
    return rows_->sizeHint();
  }
  QSize minimumSizeHint() const override
  {
    return {rows_->minimumSizeHint().width(), 0};
  }

 protected:
  void resizeEvent(QResizeEvent *event) override
  {
    QWidget::resizeEvent(event);
    place_rows();
  }
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (watched == rows_ && event->type() == QEvent::LayoutRequest) {
      updateGeometry();
      place_rows();
    }
    return QWidget::eventFilter(watched, event);
  }

 private:
  void place_rows()
  {
    const int natural = rows_->hasHeightForWidth() ? rows_->heightForWidth(width()) :
                                                     rows_->sizeHint().height();
    rows_->setGeometry(0, 0, width(), std::max(natural, height()));
  }
  QWidget *rows_;
};

class PropertySection final : public QWidget {
 public:
  explicit PropertySection(const QString &title,
                           QWidget *parent = nullptr,
                           bool folded_by_default = false)
      : QWidget(parent), key_("properties/folded/" + QString(title).remove(' ').toLower())
  {
    setObjectName("propertySection" + QString(title).remove(' '));
    // A section is exactly as tall as what is in it. Without this the scroll
    // area stretches the column to its viewport and the spare pixels are shared
    // out among the sections, so folding one changed the height of the rest.
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    // The property grid: 8 px from the heading to the first row and between
    // rows (theme::grid::kRowGap); sections are kSectionGap apart.
    layout->setSpacing(theme::grid::kRowGap);
    heading_ = new QToolButton(this);
    heading_->setObjectName("propertySectionTitle");
    heading_->setText(title);
    heading_->setCheckable(true);
    heading_->setAutoRaise(true);
    heading_->setFocusPolicy(Qt::StrongFocus);
    heading_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    heading_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    heading_->setToolTip("Fold this section away");
    layout->addWidget(heading_);
    content_ = new PropertySectionClip(this);
    content_layout_ = new QVBoxLayout(content_->rows());
    content_layout_->setContentsMargins(0, 0, 0, 0);
    content_layout_->setSpacing(theme::grid::kRowGap);
    // Somewhere to put spare height. A column whose items have all reached
    // their maximum spreads what is left over as equal gaps between them, so
    // folding a section elsewhere changed the spacing of every row in here.
    content_layout_->addStretch(1);
    layout->addWidget(content_);
    // Folding is only a convenience if it is remembered. A section that springs
    // back open on every selection is an extra click, not a simplification.
    // A short move gives the fold somewhere to come from; without it the panel
    // reflows in a single frame and the eye loses its place. ui.md §8.
    // 220 ms on a critically damped curve (clean-design "small" spring); the
    // heading stays where it is and only the rows below it move.
    fold_ = new QPropertyAnimation(content_, "maximumHeight", this);
    fold_->setDuration(FoldMilliseconds);
    QEasingCurve spring(QEasingCurve::BezierSpline);
    spring.addCubicBezierSegment(QPointF(0.325, 0.5), QPointF(0.15, 1.0), QPointF(1.0, 1.0));
    fold_->setEasingCurve(spring);
    connect(fold_, &QPropertyAnimation::valueChanged, this, [this] { hold_heading(); });
    connect(fold_, &QPropertyAnimation::finished, this, [this] {
      const bool folded = heading_->isChecked();
      content_->setVisible(!folded);
      if (!folded)
        content_->setMaximumHeight(QWIDGETSIZE_MAX);
      hold_heading();
    });
    heading_->setChecked(QSettings().value(key_, folded_by_default).toBool());
    connect(heading_, &QToolButton::toggled, this, [this](bool folded) {
      QSettings().setValue(key_, folded);
      apply_fold(true);
    });
    apply_fold(false);
    hide();
  }
  void add(QWidget *widget)
  {
    content_layout_->insertWidget(content_layout_->count() - 1, widget);
  }
  // The rows live in here, so the panel's own alignment pass needs to reach
  // them: findChildren on the panel stops at the section.
  QWidget *content() const
  {
    return content_->rows();
  }
  // Called once the panel has decided what each control should show. isHidden()
  // reports an explicit hide rather than "not on screen", so a section nested in
  // a hidden parent still reads its own contents correctly.
  void sync_visibility()
  {
    for (auto *child :
         content_->rows()->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
      if (!child->isHidden()) {
        show();
        return;
      }
    hide();
  }
  bool folded() const
  {
    return heading_->isChecked();
  }

 private:
  // Restoring a remembered fold at startup must not animate; only a click does.
  void apply_fold(bool animate)
  {
    const bool folded = heading_->isChecked();
    heading_->setArrowType(folded ? Qt::RightArrow : Qt::DownArrow);
    // A click during a fold turns it around from where it is now.
    const int current = content_->isHidden() ? 0 : content_->height();
    fold_->stop();
    if (!animate || theme::reduce_motion()) {
      content_->setMaximumHeight(folded ? 0 : QWIDGETSIZE_MAX);
      content_->setVisible(!folded);
      return;
    }
    if (!folded)
      content_->setVisible(true);
    const int open = std::max(content_->sizeHint().height(), content_->minimumSizeHint().height());
    content_->setMaximumHeight(current);
    remember_heading();
    fold_->setStartValue(current);
    fold_->setEndValue(folded ? 0 : open);
    fold_->start();
  }
  // Where the heading sits in its scroll area when the fold starts.
  void remember_heading()
  {
    scroll_ = nullptr;
    for (QWidget *up = parentWidget(); up; up = up->parentWidget())
      if (auto *scroll = qobject_cast<QScrollArea *>(up)) {
        scroll_ = scroll;
        break;
      }
    if (scroll_ && scroll_->widget())
      heading_y_ = heading_->mapTo(scroll_->viewport(), QPoint(0, 0)).y();
  }
  // Scrolls so the heading sits where it was in the viewport when the fold
  // started. Absolute, so a frame where the scroll range lags cannot add up.
  void hold_heading()
  {
    if (!scroll_ || !scroll_->widget())
      return;
    QWidget *column = scroll_->widget();
    if (QLayout *layout = column->layout())
      layout->activate();
    const int target = heading_->mapTo(column, QPoint(0, 0)).y() - heading_y_;
    keep_room(*scroll_, target);
    scroll_->verticalScrollBar()->setValue(target);
  }
  // A fold near the end of the column would shrink the scroll range under the
  // heading and drag it down. Keep the column tall enough for the current view
  // instead; the spare room goes away as the user scrolls back up, so nothing
  // ever jumps.
  static void keep_room(QScrollArea &scroll, int value)
  {
    QWidget *column = scroll.widget();
    if (!column)
      return;
    if (!column->property("foldRoomBase").isValid()) {
      column->setProperty("foldRoomBase", column->minimumHeight());
      QPointer<QScrollArea> area(&scroll);
      QObject::connect(scroll.verticalScrollBar(), &QScrollBar::valueChanged, column, [area](int now) {
        if (area)
          keep_room(*area, now);
      });
    }
    const int base = column->property("foldRoomBase").toInt();
    const int natural = column->layout() ? column->layout()->minimumSize().height() : base;
    const int needed = value + scroll.viewport()->height();
    const int minimum = needed > std::max(natural, base) ? needed : base;
    if (column->minimumHeight() != minimum)
      column->setMinimumHeight(minimum);
  }
  static constexpr int FoldMilliseconds = 220;
  QPointer<QScrollArea> scroll_;
  int heading_y_ = 0;
  QToolButton *heading_ = nullptr;
  PropertySectionClip *content_ = nullptr;
  QVBoxLayout *content_layout_ = nullptr;
  QPropertyAnimation *fold_ = nullptr;
  QString key_;
};
}  // namespace bts
