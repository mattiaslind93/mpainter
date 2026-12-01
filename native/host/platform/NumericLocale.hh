// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "Theme.hh"
#include <QApplication>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QLineEdit>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegion>
#include <QResizeEvent>
#include <QShowEvent>
#include <QStyleOptionSpinBox>
#include <cmath>
#include <functional>
namespace bts {
inline QLocale numeric_locale()
{
  auto locale = QLocale::c();
  locale.setNumberOptions(QLocale::OmitGroupSeparator | QLocale::RejectGroupSeparator);
  return locale;
}
// Call before constructing QApplication or any UI; filenames, names and dates
// are not rewritten. C's LC_NUMERIC is separately pinned after QApplication.
inline void initialize_numeric_locale()
{
  QLocale::setDefault(numeric_locale());
}
inline QString numeric_input(QString text)
{
  return text.replace(',', '.');
}
// A number field that behaves the way Blender's does: drag across it to change
// the value, click it to type one. Where the value has a real range, the field
// also draws it as a filled track, which is what lets a separate slider under
// the field go away entirely. docs/design/ui.md §7.4.
class NumericSpinBox : public QDoubleSpinBox {
 public:
  explicit NumericSpinBox(QWidget *parent = nullptr) : QDoubleSpinBox(parent)
  {
    setLocale(numeric_locale());
    setGroupSeparatorShown(false);
    if (auto *edit = lineEdit()) {
      edit->installEventFilter(this);
      edit->setReadOnly(true);
      // The fill is painted by this widget, so the editor must not cover it.
      edit->setStyleSheet("background: transparent;");
      connect(this, &QAbstractSpinBox::editingFinished, this, [edit] {
        edit->setReadOnly(true);
        edit->deselect();
      });
    }
    // No per-widget cursor here. macOS registers a cursor rect per widget, and
    // with hundreds of these built and torn down while a project is created,
    // that over-releases inside Cocoa's autorelease pool and takes the process
    // with it. Bisected against the released build, which does not crash on the
    // same New Project flow. The filled track is what says the field is
    // draggable; Blender does not change the cursor over a number field either.
  }
  // Draw the value as a filled track. Only meaningful for a bounded range.
  void set_track(bool on)
  {
    track_ = on;
    update();
  }
  bool track() const
  {
    return track_;
  }
  // Show only the decimals that carry information (1.000000000000 reads as
  // 1.0) while the field keeps its full precision for typing and for the
  // value. Opt-in: fields elsewhere keep their fixed decimals.
  void set_trim_zeros(bool on, int minimum_decimals = 1)
  {
    trim_zeros_ = on;
    minimum_decimals_ = minimum_decimals;
    setValue(value());
    lineEdit()->setText(textFromValue(value()));
  }
  // A drag across the field is one gesture, the way pressing and releasing a
  // slider handle was. Undo scoping and the material preview hang off these,
  // so a field that replaced a slider keeps the slider's grouping.
  std::function<void()> drag_started, drag_finished;
  void setSuffix(const QString &suffix)
  {
    QDoubleSpinBox::setSuffix(suffix);
    if (suffix.trimmed() == "%")
      setDecimals(2);
  }

 protected:
  QValidator::State validate(QString &text, int &position) const override
  {
    // A comma is a decimal separator, never thousands grouping. Two separators
    // remain invalid; do not silently reinterpret 1,234.56 as another number.
    text = numeric_input(text);
    return QDoubleSpinBox::validate(text, position);
  }
  double valueFromText(const QString &text) const override
  {
    return QDoubleSpinBox::valueFromText(numeric_input(text));
  }
  QString textFromValue(double value) const override
  {
    QString text =
        numeric_locale().toString(value, 'f', suffix().trimmed() == "%" ? 2 : decimals());
    if (trim_zeros_) {
      const qsizetype point = text.indexOf(numeric_locale().decimalPoint());
      if (point >= 0) {
        qsizetype end = text.size();
        while (end > point + 1 + minimum_decimals_ && text[end - 1] == u'0')
          --end;
        if (end == point + 1)
          --end;
        text.truncate(end);
      }
    }
    return text;
  }
  void fixup(QString &text) const override
  {
    text = numeric_input(text);
    QDoubleSpinBox::fixup(text);
  }
  bool event(QEvent *event) override
  {
    if (event->type() == QEvent::Polish && suffix().trimmed() == "%" && decimals() != 2)
      setDecimals(2);
    return QDoubleSpinBox::event(event);
  }

  bool eventFilter(QObject *target, QEvent *event) override
  {
    auto *edit = lineEdit();
    if (target != edit || !isEnabled() || !edit->isReadOnly())
      return QDoubleSpinBox::eventFilter(target, event);
    if (event->type() == QEvent::MouseButtonPress) {
      auto *mouse = static_cast<QMouseEvent *>(event);
      if (mouse->button() != Qt::LeftButton)
        return false;
      pressed_ = true;
      dragged_ = false;
      press_ = mouse->globalPosition().toPoint();
      press_value_ = value();
      return true;
    }
    if (event->type() == QEvent::MouseMove && pressed_) {
      auto *mouse = static_cast<QMouseEvent *>(event);
      const int dx = mouse->globalPosition().toPoint().x() - press_.x();
      if (!dragged_ && std::abs(dx) < QApplication::startDragDistance())
        return true;
      if (!dragged_ && drag_started)
        drag_started();
      dragged_ = true;
      // Across the width of the field is the whole range, which is how a drag
      // stays predictable; Shift slows it down for the last decimals.
      const double span = maximum() - minimum();
      const double per_pixel = span > 0 && span < 1e6 ? span / std::max(1, width()) : singleStep();
      const double scale = (mouse->modifiers() & Qt::ShiftModifier) ? 0.1 : 1.0;
      setValue(press_value_ + dx * per_pixel * scale);
      return true;
    }
    if (event->type() == QEvent::MouseButtonRelease && pressed_) {
      pressed_ = false;
      if (dragged_) {
        if (drag_finished)
          drag_finished();
        return true;
      }
      // A click with no drag is a request to type, so hand the field over.
      edit->setReadOnly(false);
      edit->setFocus(Qt::MouseFocusReason);
      edit->selectAll();
      return true;
    }
    return QDoubleSpinBox::eventFilter(target, event);
  }

  // The value's line box spans the whole field, top to bottom, the same box the
  // row gives its label. The editor used to keep its own minimum height from
  // the top, so the digits had 8 px above them in every field and sat low in a
  // short one; now digits and label share a baseline at any field height.
  void resizeEvent(QResizeEvent *event) override
  {
    QDoubleSpinBox::resizeEvent(event);
    center_editor();
  }
  void showEvent(QShowEvent *event) override
  {
    QDoubleSpinBox::showEvent(event);
    center_editor();
  }
  void center_editor()
  {
    if (auto *edit = lineEdit()) {
      QRect r = edit->geometry();
      r.setTop(0);
      r.setHeight(height() - 2 * bts::theme::grid::cap_lift(font(), height()));
      edit->setGeometry(r);
    }
  }
  void paintEvent(QPaintEvent *event) override
  {
    QDoubleSpinBox::paintEvent(event);
    const double span = maximum() - minimum();
    if (!track_ || span <= 0 || !lineEdit() || !lineEdit()->isReadOnly())
      return;
    const double filled = std::clamp((value() - minimum()) / span, 0.0, 1.0);
    // The track fills the whole field, frame included, so frame and fill read
    // as one surface with the field's 6 px radius: no inset, no inner corner,
    // no dark notch at the left edge, at 0 and at full value alike.
    const QRectF outer = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
    QPainterPath shape;
    shape.addRoundedRect(outer, bts::theme::RadiusPx, bts::theme::RadiusPx);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    // Two tones, the way a Blender slider reads: the track a step below the
    // field it sits in, the filled part a step above.
    painter.fillPath(shape, QColor(bts::theme::Border));
    const double edge = outer.left() + outer.width() * filled;
    if (filled > 0) {
      painter.save();
      painter.setClipPath(shape);
      painter.fillRect(QRectF(outer.left(), outer.top(), edge - outer.left(), outer.height()),
                       QColor(bts::theme::OptionInner));
      painter.restore();
    }
    // A hairline where the two meet reads as an edge rather than a gradient,
    // which is what tells you the exact value at a glance.
    if (filled > 0 && filled < 1) {
      // The marker never touches the digits: it is cut out of the text's line
      // box plus a 4 px margin on each side (C-P2-25). The line box, not the
      // ink, so it holds for any value and any font.
      painter.save();
      QRegion visible(rect());
      if (auto *edit = lineEdit(); edit && !edit->text().isEmpty()) {
        const QFontMetrics metrics = edit->fontMetrics();
        const QRect avail = edit->geometry().marginsRemoved(edit->textMargins());
        const int text_width = metrics.horizontalAdvance(edit->text());
        const int align = int(edit->alignment());
        // QLineEdit keeps 2 px of its own inside the frame; count them in.
        int left = avail.left() + 2;
        if (align & Qt::AlignRight)
          left = avail.right() - 1 - text_width;
        else if (align & Qt::AlignHCenter)
          left = avail.center().x() - text_width / 2;
        const int margin = 4;
        const int top = edit->geometry().center().y() - metrics.height() / 2;
        visible -= QRect(left - margin, top, text_width + 2 * margin, metrics.height());
      }
      painter.setClipRegion(visible);
      painter.setPen(QPen(QColor(bts::theme::Muted), 1));
      const double x = std::floor(edge) + .5;
      painter.drawLine(QPointF(x, outer.top() + 1), QPointF(x, outer.bottom() - 1));
      painter.restore();
    }
    // The frame on top, so focus still shows.
    painter.setPen(QPen(QColor(hasFocus() ? bts::theme::Accent : bts::theme::Border), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(shape);
  }

 private:
  bool track_ = false, pressed_ = false, dragged_ = false;
  bool trim_zeros_ = false;
  int minimum_decimals_ = 1;
  QPoint press_;
  double press_value_ = 0;
};
}  // namespace bts
