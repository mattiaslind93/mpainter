// SPDX-License-Identifier: GPL-3.0-or-later
#include "Theme.hh"
#include "SliderHitArea.hh"
#if defined(Q_OS_MAC) && defined(WITH_BTS_HOST)
#include "MacAppearance.hh"
#endif
#include <QApplication>
#include <QDir>
#include <QImage>
#include <QStandardPaths>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QMenu>
#include <QPropertyAnimation>
#include <QGuiApplication>
#include <QScreen>
#include <QMouseEvent>
#include <QTabletEvent>
#include <QPointer>
#include <QProxyStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>
#include <QPainter>
#include <QPainterPath>
#include <QWindow>
#include <QDateTime>
#include <chrono>
#include <cstdio>
#include <limits>

namespace bts::theme {
namespace {
class OptionStyle final : public QProxyStyle {
 public:
  OptionStyle() : QProxyStyle(QStyleFactory::create("Fusion")) {}
  void drawControl(ControlElement element,
                   const QStyleOption *option,
                   QPainter *painter,
                   const QWidget *widget = nullptr) const override
  {
    const auto *menu = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
    if (element == CE_MenuItem && menu && qobject_cast<const QComboBox *>(widget)) {
      // The combo popup's delegate paints rows with the base style's highlight, which is the
      // palette's Accent. A panel selection is the muted tint (C-P3-45). The fill covers the
      // whole row; the text is drawn in a row moved right so its first ink lands where the
      // closed field's 8 px padding puts it (C-P3-45b).
      auto row = *menu;
      constexpr int TextShift = 1;
      // Rows are painted on the item view's viewport inside the rounded popup window. Clip to
      // the popup's rounded rect, inside its hairline, so a selected first or last row follows
      // the curve and leaves the corner pixels transparent.
      painter->save();
      if (const auto *viewport = dynamic_cast<const QWidget *>(painter->device())) {
        if (const QWidget *popup = viewport->window(); popup && popup != viewport) {
          const QPoint origin = viewport->mapTo(popup, QPoint(0, 0));
          const QRectF popupRect(QPointF(-origin.x(), -origin.y()), QSizeF(popup->size()));
          QPainterPath clip;
          clip.addRoundedRect(popupRect.adjusted(1, 1, -1, -1), RadiusPx - 1, RadiusPx - 1);
          painter->setRenderHint(QPainter::Antialiasing);
          painter->setClipPath(clip, Qt::IntersectClip);
        }
      }
      struct Restore {
        QPainter *p;
        ~Restore() { p->restore(); }
      } restore{painter};
      if (menu->state & State_Selected) {
        painter->fillRect(menu->rect, QColor(SelectionMuted));
        row.state &= ~State_Selected;
        row.palette.setColor(QPalette::Text, QColor(Heading));
        row.palette.setColor(QPalette::WindowText, QColor(Heading));
        row.palette.setColor(QPalette::ButtonText, QColor(Heading));
      }
      row.rect.translate(TextShift, 0);
      QProxyStyle::drawControl(element, &row, painter, widget);
      return;
    }
    if (element != CE_MenuItem || !menu || qobject_cast<const QComboBox *>(widget)) {
      QProxyStyle::drawControl(element, option, painter, widget);
      return;
    }
    auto text = *menu;
    text.checked = false;
    // The row under the pointer is a rounded muted tint, not a full-width
    // accent bar (clean-design selection). The text keeps its normal colour.
    if ((menu->state & State_Selected) && (menu->state & State_Enabled) &&
        menu->menuItemType != QStyleOptionMenuItem::Separator)
    {
      painter->save();
      painter->setRenderHint(QPainter::Antialiasing);
      painter->setPen(Qt::NoPen);
      painter->setBrush(QColor(SelectionMuted));
      painter->drawRoundedRect(QRectF(menu->rect).adjusted(0, 0.5, 0, -0.5), RadiusPx, RadiusPx);
      painter->restore();
      text.state &= ~State_Selected;
    }
    QProxyStyle::drawControl(element, &text, painter, widget);
    if (menu->checkType == QStyleOptionMenuItem::NotCheckable)
      return;
    QStyleOption indicator;
    indicator.state = menu->state;
    indicator.state &= ~(State_On | State_Off);
    indicator.state |= menu->checked ? State_On : State_Off;
    if (menu->state & State_Selected)
      indicator.state |= State_MouseOver;
    const QRect logical(menu->rect.left() + 7, menu->rect.center().y() - 7, 16, 16);
    indicator.rect = visualRect(menu->direction, menu->rect, logical);
    drawPrimitive(menu->checkType == QStyleOptionMenuItem::Exclusive ? PE_IndicatorRadioButton :
                                                                       PE_IndicatorCheckBox,
                  &indicator,
                  painter,
                  widget);
  }
  void drawPrimitive(PrimitiveElement element,
                     const QStyleOption *option,
                     QPainter *painter,
                     const QWidget *widget = nullptr) const override
  {
    if ((element == PE_PanelMenu || element == PE_FrameMenu) && widget &&
        widget->inherits("QComboBoxPrivateContainer"))
    {
      // The combo list keeps its field fill and the field radius. The container window is
      // translucent (PopoverPolish) and the item view paints nothing, so the corners are
      // cleared here and show the desktop through.
      painter->save();
      painter->setRenderHint(QPainter::Antialiasing);
      painter->setCompositionMode(QPainter::CompositionMode_Source);
      painter->fillRect(option->rect, Qt::transparent);
      painter->setCompositionMode(QPainter::CompositionMode_SourceOver);
      painter->setPen(QPen(QColor(Border), 1));
      painter->setBrush(QColor(Input));
      painter->drawRoundedRect(QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5),
                               RadiusPx,
                               RadiusPx);
      painter->restore();
      return;
    }
    if ((element == PE_PanelMenu || element == PE_FrameMenu) && qobject_cast<const QMenu *>(widget))
    {
      // Paper with a hairline and popover corners. The window is translucent
      // (PopoverPolish), so only the rounded shape is painted.
      if (element == PE_FrameMenu)
        return;
      painter->save();
      painter->setRenderHint(QPainter::Antialiasing);
      painter->setCompositionMode(QPainter::CompositionMode_Source);
      painter->fillRect(option->rect, Qt::transparent);
      painter->setCompositionMode(QPainter::CompositionMode_SourceOver);
      painter->setPen(QPen(QColor(Border), 1));
      painter->setBrush(QColor(Menu));
      painter->drawRoundedRect(QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5),
                               RadiusPopoverPx,
                               RadiusPopoverPx);
      painter->restore();
      return;
    }
    if (element != PE_IndicatorCheckBox && element != PE_IndicatorItemViewItemCheck &&
        element != PE_IndicatorRadioButton && element != PE_IndicatorMenuCheckMark)
    {
      QProxyStyle::drawPrimitive(element, option, painter, widget);
      return;
    }
    const bool enabled = option->state & State_Enabled;
    const bool hovered = enabled && (option->state & (State_MouseOver | State_HasFocus));
    const bool checked = option->state & State_On;
    const bool mixed = option->state & State_NoChange;
    const bool radio = element == PE_IndicatorRadioButton;
    const QRectF box = QRectF(option->rect).adjusted(1, 1, -1, -1);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const bool texture_row = widget && widget->objectName() == "textureSetLoaded";
    painter->setPen(QPen(QColor(hovered     ? Accent :
                                texture_row ? Muted :
                                              OptionOutline),
                         hovered ? 2 : 1));
    painter->setBrush(QColor(enabled ? OptionInner : Raised));
    if (radio)
      painter->drawEllipse(box);
    else
      painter->drawRoundedRect(box, RadiusCheckPx, RadiusCheckPx);
    if (checked || mixed || element == PE_IndicatorMenuCheckMark) {
      // XML's item is white; Mattias requests the XML turquoise accent for the mark.
      const QColor mark = enabled ? QColor(Accent) : QColor(Accent).lighter(125);
      painter->setPen(QPen(mark, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      if (radio) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(mark);
        painter->drawEllipse(box.adjusted(3, 3, -3, -3));
      }
      else if (mixed) {
        painter->drawLine(QPointF(box.left() + 3, box.center().y()),
                          QPointF(box.right() - 3, box.center().y()));
      }
      else {
        QPainterPath check;
        check.moveTo(box.left() + box.width() * .22, box.top() + box.height() * .52);
        check.lineTo(box.left() + box.width() * .43, box.top() + box.height() * .73);
        check.lineTo(box.left() + box.width() * .80, box.top() + box.height() * .27);
        painter->drawPath(check);
      }
    }
    painter->restore();
  }
  int pixelMetric(PixelMetric metric,
                  const QStyleOption *option = nullptr,
                  const QWidget *widget = nullptr) const override
  {
    // Room inside a menu so the rows clear its rounded corners.
    if ((metric == PM_MenuHMargin || metric == PM_MenuVMargin) &&
        qobject_cast<const QMenu *>(widget))
      return Space;
    return QProxyStyle::pixelMetric(metric, option, widget);
  }
  int styleHint(StyleHint hint,
                const QStyleOption *option = nullptr,
                const QWidget *widget = nullptr,
                QStyleHintReturn *returnData = nullptr) const override
  {
    // Text-only dialog buttons everywhere: Linux desktop themes otherwise put
    // stock icons on OK, Cancel, Apply and Open.
    if (hint == SH_DialogButtonBox_ButtonsHaveIcons)
      return 0;
#ifdef Q_OS_MAC
    if (hint == SH_UnderlineShortcut)
      return 0;
    // Cancel left of the primary action on every Mac window, including the
    // offscreen platform the UI tour runs on.
    if (hint == SH_DialogButtonLayout)
      return QDialogButtonBox::MacLayout;
#endif
    return QProxyStyle::styleHint(hint, option, widget, returnData);
  }
};
// Catch the small halo outside a widget too, without growing its painted handle.
// Forward a centered press and retain the pointer offset throughout the gesture:
// grabbing the halo must never jump the value or change native undo/signals.
class SliderHitFilter final : public QObject {
  QPointer<QWidget> active_;
  QPointF offset_;
  bool forwarding_ = false;

 public:
  explicit SliderHitFilter(QObject *parent) : QObject(parent) {}
  bool eventFilter(QObject *object, QEvent *event) override
  {
    if (forwarding_)
      return false;
    const auto type = event->type();
    const bool tablet = type == QEvent::TabletPress || type == QEvent::TabletMove ||
                        type == QEvent::TabletRelease;
    const bool mouse = type == QEvent::MouseButtonPress || type == QEvent::MouseMove ||
                       type == QEvent::MouseButtonRelease;
    if (!mouse && !tablet)
      return false;
    auto *receiver = qobject_cast<QWidget *>(object);
    if (!receiver)
      return false;
    auto *pointer = static_cast<QSinglePointEvent *>(event);
    const bool press = type == QEvent::MouseButtonPress || type == QEvent::TabletPress;
    const bool release = type == QEvent::MouseButtonRelease || type == QEvent::TabletRelease;
    if (release && pointer->button() != Qt::LeftButton)
      return false;
    if (press) {
      if (pointer->button() != Qt::LeftButton || active_)
        return false;
      QWidget *best = nullptr;
      QPointF center;
      double distance = std::numeric_limits<double>::max();
      auto *window = receiver->window();
      auto candidates = window->findChildren<QWidget *>();
      candidates.prepend(window);
      for (auto *widget : candidates) {
        if (widget->window() != window || !widget->isVisible() || !widget->isEnabled())
          continue;
        const auto local = widget->mapFromGlobal(pointer->globalPosition());
        for (const auto &visual : slider_handles(widget)) {
          if (!doubled_handle(visual).contains(local) ||
              !widget->visibleRegion().contains(visual.center().toPoint()))
            continue;
          const auto delta = local - visual.center();
          const double d = delta.x() * delta.x() + delta.y() * delta.y();
          if (d < distance) {
            best = widget;
            center = visual.center();
            distance = d;
          }
        }
      }
      if (!best)
        return false;  // Track clicks, keyboard and wheel retain their existing behavior.
      active_ = best;
      offset_ = best->mapFromGlobal(pointer->globalPosition()) - center;
      best->grabMouse();
    }
    if (!active_)
      return false;
    auto target = active_;
    const auto position = target->mapFromGlobal(pointer->globalPosition()) - offset_;
    const auto mapped = press   ? QEvent::MouseButtonPress :
                        release ? QEvent::MouseButtonRelease :
                                  QEvent::MouseMove;
    QMouseEvent forwarded(mapped,
                          position,
                          target->mapToGlobal(position),
                          press || release ? Qt::LeftButton : Qt::NoButton,
                          release ? Qt::NoButton : Qt::LeftButton,
                          pointer->modifiers());
    forwarding_ = true;
    QCoreApplication::sendEvent(target, &forwarded);
    forwarding_ = false;
    if (release) {
      active_.clear();
      if (target && QWidget::mouseGrabber() == target)
        target->releaseMouse();
    }
    event->accept();
    return true;
  }
};
// Menus, combo box lists, the toolbar's overflow popup (property "popover") and
// tooltips. Menus and tooltips are paper on a translucent window, so their
// corners can be rounded (10 px). Menus, combo lists and marked popups fade in
// over 110 ms and vanish at once (clean-design popoverIn / popoverOut). One
// animation per popup, on the window's opacity only, so nothing under it
// repaints.
//
// Order matters, because a popup that is mapped at full opacity for one frame
// flashes before the fade starts:
//  - Polish (before the native window exists) and Hide leave the popup at
//    opacity 0, so the window is created and every later mapping happens
//    invisible;
//  - Show only arms the fade, and the fade starts one event-loop turn later,
//    after the popup has its final geometry and its first frame is queued;
//  - Hide stops the fade, so open, close, open starts from 0 again and never
//    from wherever the last fade stopped.
// Qt's own scroll and fade effects are switched off in apply(); they ran a
// second animation (a pixmap copy of the popup) on top of this one.
class PopoverPolish final : public QObject {
 public:
  explicit PopoverPolish(QObject *parent) : QObject(parent) {}
  bool eventFilter(QObject *object, QEvent *event) override
  {
    const auto type = event->type();
    if (type == QEvent::Move) {
      if (object->isWidgetType())
        keep_settled(static_cast<QWidget *>(object));
      return false;
    }
    if (type != QEvent::Polish && type != QEvent::Show && type != QEvent::Hide)
      return false;
    auto *widget = qobject_cast<QWidget *>(object);
    if (!widget || !widget->isWindow())
      return false;
    const bool menu = qobject_cast<QMenu *>(widget) != nullptr;
    const bool combo = widget->inherits("QComboBoxPrivateContainer");
    const bool tip = widget->inherits("QTipLabel");
    const bool marked = widget->property("popover").toBool();
    if (!menu && !combo && !tip && !marked)
      return false;
    if (type == QEvent::Polish) {
      if ((menu || tip || combo) && !widget->testAttribute(Qt::WA_TranslucentBackground) &&
          !widget->testAttribute(Qt::WA_WState_Created))
        widget->setAttribute(Qt::WA_TranslucentBackground);
      if (!tip)
        rest(widget);
      return false;
    }
    if (tip)
      return false;
    if (type == QEvent::Hide) {
      rest(widget);
      return false;
    }
    arm(widget);
    return false;
  }

 private:
  // BTS_POPOVER_TRACE=1: one line per step, with a monotonic time in microseconds
  // (the same clock as the trace in theme_test) so the order of Qt's moves and
  // the settle turns can be read off.
  static bool tracing()
  {
    static const bool on = qEnvironmentVariableIntValue("BTS_POPOVER_TRACE") != 0;
    return on;
  }
  static long long now_us()
  {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }
  static void trace(const char *what, const QWidget *widget, int turn = -1)
  {
    if (!tracing())
      return;
    const QRect g = widget->geometry();
    std::fprintf(stderr, "polish %lldus %s turn=%d geometry x=%d y=%d w=%d h=%d popoverShown=%d,%d\n",
                 now_us(), what, turn, g.x(), g.y(), g.width(), g.height(),
                 widget->property("popoverShown").toRect().x(),
                 widget->property("popoverShown").toRect().y());
  }
  // The rectangle settle_combo ended on is final while the popup fades in: a later
  // Move that only changes the position (the platform window applying its frame
  // margin once the native window exists, scroller arrows) is put back, so every
  // open of one list ends on the same rectangle (C-P3-30). A resize, or a popup
  // that is not in its first 250 ms, is left alone. Setting the guard property
  // keeps the put-back from re-entering.
  static void keep_settled(QWidget *widget)
  {
    if (!widget->isWindow() || !widget->isVisible())
      return;
    const QVariant settled = widget->property("popoverSettled");
    if (!settled.isValid() || widget->property("popoverRestoring").toBool())
      return;
    const qint64 age = QDateTime::currentMSecsSinceEpoch() -
                       widget->property("popoverSettledAt").toLongLong();
    if (age > 250)
      return;
    const QRect want = settled.toRect();
    const QRect now = widget->geometry();
    if (now == want)
      return;
    if (tracing()) {
      std::fprintf(stderr,
                   "polish %lldus late Move x=%d y=%d size %dx%d (settled %d,%d %dx%d) pos=%d,%d "
                   "frame=%d,%d %dx%d window=%d,%d margins=%d,%d,%d,%d\n",
                   now_us(), now.x(), now.y(), now.width(), now.height(), want.x(), want.y(),
                   want.width(), want.height(), widget->pos().x(), widget->pos().y(),
                   widget->frameGeometry().x(), widget->frameGeometry().y(),
                   widget->frameGeometry().width(), widget->frameGeometry().height(),
                   widget->windowHandle() ? widget->windowHandle()->geometry().x() : -1,
                   widget->windowHandle() ? widget->windowHandle()->geometry().y() : -1,
                   widget->windowHandle() ? widget->windowHandle()->frameMargins().left() : -1,
                   widget->windowHandle() ? widget->windowHandle()->frameMargins().top() : -1,
                   widget->windowHandle() ? widget->windowHandle()->frameMargins().right() : -1,
                   widget->windowHandle() ? widget->windowHandle()->frameMargins().bottom() : -1);
    }
    if (now.size() != want.size())
      return;
    widget->setProperty("popoverRestoring", true);
    widget->setGeometry(want);
    widget->setProperty("popoverRestoring", false);
    trace("restored", widget);
  }
  static QPropertyAnimation *fade_of(QWidget *widget)
  {
    auto *fade = widget->findChild<QPropertyAnimation *>("popoverFade",
                                                         Qt::FindDirectChildrenOnly);
    if (!fade) {
      fade = new QPropertyAnimation(widget, "windowOpacity", widget);
      fade->setObjectName("popoverFade");
      fade->setDuration(PopoverInMs);
      fade->setEasingCurve(QEasingCurve::OutCubic);
      fade->setStartValue(0.0);
      fade->setEndValue(1.0);
    }
    return fade;
  }
  // Hidden or about to be: no fade running, and the next mapping starts clear.
  static void rest(QWidget *widget)
  {
    if (auto *fade = widget->findChild<QPropertyAnimation *>("popoverFade",
                                                             Qt::FindDirectChildrenOnly))
      fade->stop();
    widget->setProperty("popoverArmed", false);
    widget->setProperty("popoverSettled", QVariant());
    widget->setWindowOpacity(reduce_motion() ? 1.0 : 0.0);
  }
  static void arm(QWidget *widget)
  {
    auto *fade = fade_of(widget);
    fade->stop();
    if (reduce_motion()) {
      widget->setWindowOpacity(1.0);
      return;
    }
    widget->setWindowOpacity(0.0);
    widget->setProperty("popoverArmed", true);
    widget->setProperty("popoverGeometry", widget->geometry());
    // What QComboBox::showPopup placed: the same code path, so the same rectangle,
    // on every open of one list. The first open of a tall list was moved 2 px down
    // after show (scroller arrows and the frame margin land once the popup is
    // polished), the later ones were not (C-P3-30).
    widget->setProperty("popoverShown", widget->geometry());
    widget->setProperty("popoverSettled", QVariant());
    trace("arm", widget);
    defer_start(widget, fade, 3);
  }
  // A combo popup that Qt only nudged after show() (same size, other position) goes
  // back to where showPopup put it, then is kept on its screen; so a list opens at
  // the same place every time instead of 2 px lower the first time.
  static void settle_combo(QWidget *widget)
  {
    if (!widget->inherits("QComboBoxPrivateContainer"))
      return;
    QRect target = widget->geometry();
    const QRect shown = widget->property("popoverShown").toRect();
    if (shown.isValid() && shown.size() == target.size())
      target.moveTopLeft(shown.topLeft());
    if (const QScreen *screen = widget->screen()) {
      const QRect area = screen->availableGeometry();
      if (target.height() > area.height())
        target.setHeight(area.height());
      if (target.width() > area.width())
        target.setWidth(area.width());
      target.moveLeft(qBound(area.left(), target.left(), area.right() + 1 - target.width()));
      target.moveTop(qBound(area.top(), target.top(), area.bottom() + 1 - target.height()));
    }
    if (target != widget->geometry())
      widget->setGeometry(target);
  }
  // Starts the fade on a later event-loop turn. Qt may still move or resize a
  // popup after show() (scroller arrows, scrollTo, screen clamping), so each
  // turn first lets pending layout run and only starts once the geometry is the
  // same as on the turn before; the window stays at opacity 0 until then.
  static void defer_start(QWidget *widget, QPropertyAnimation *fade, int turns_left)
  {
    QMetaObject::invokeMethod(
        fade,
        [widget = QPointer<QWidget>(widget), fade = QPointer<QPropertyAnimation>(fade),
         turns_left] {
          // Closed again before this turn, or an earlier call already started it.
          if (!widget || !fade || !widget->isVisible() ||
              !widget->property("popoverArmed").toBool())
            return;
          widget->ensurePolished();
          if (auto *layout = widget->layout())
            layout->activate();
          trace("settle before", widget, 3 - turns_left);
          settle_combo(widget);
          trace("settle after", widget, 3 - turns_left);
          const QRect seen = widget->property("popoverGeometry").toRect();
          if (widget->geometry() != seen && turns_left > 0) {
            widget->setProperty("popoverGeometry", widget->geometry());
            defer_start(widget, fade, turns_left - 1);
            return;
          }
          widget->setProperty("popoverArmed", false);
          if (widget->inherits("QComboBoxPrivateContainer")) {
            widget->setProperty("popoverSettled", widget->geometry());
            widget->setProperty("popoverSettledAt", QDateTime::currentMSecsSinceEpoch());
          }
          trace("fade start", widget);
          fade->start();
        },
        Qt::QueuedConnection);
  }
};
// The combo chevron: 8x5 px of ink, 1.5 px stroke, text colour at 60 % (Disabled colour when
// disabled), in a 12x8 image drawn at 3x and scaled by the stylesheet. QSS can only take an
// image from a file, so the two PNGs are written to the cache folder when the theme is applied
// and the CHEVRON_NORMAL / CHEVRON_DISABLED placeholders are replaced by their paths.
QString chevron_file(const QString &name, QColor ink)
{
  constexpr int Scale = 3;
  QImage image(12 * Scale, 8 * Scale, QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(Scale, Scale);
    painter.setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath chevron;
    chevron.moveTo(2, 1.5);
    chevron.lineTo(6, 6.5);
    chevron.lineTo(10, 1.5);
    painter.drawPath(chevron);
  }
  const QString folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
                         "/theme";
  QDir().mkpath(folder);
  const QString path = folder + "/" + name + ".png";
  image.save(path, "PNG");
  return QDir::fromNativeSeparators(path);
}
QString with_chevrons(QString sheet)
{
  QColor normal(Text);
  normal.setAlphaF(0.6);
  sheet.replace("CHEVRON_NORMAL", chevron_file("combo-chevron", normal));
  QColor disabled(Disabled);
  disabled.setAlphaF(0.6);
  sheet.replace("CHEVRON_DISABLED", chevron_file("combo-chevron-disabled", disabled));
  return sheet;
}
}  // namespace

QPalette palette()
{
  QPalette p;
  const auto set = [&](QPalette::ColorRole role, const char *token) {
    p.setColor(role, QColor(token));
  };
  set(QPalette::Window, Surface);
  set(QPalette::WindowText, Text);
  set(QPalette::Base, Canvas);
  set(QPalette::AlternateBase, ListAlternate);
  set(QPalette::Text, Text);
  set(QPalette::Button, Raised);
  set(QPalette::ButtonText, ButtonText);
  set(QPalette::BrightText, Heading);
  set(QPalette::Highlight, Selection);
  set(QPalette::HighlightedText, Heading);
  set(QPalette::Link, Accent);
  set(QPalette::LinkVisited, Accent);
  set(QPalette::ToolTipBase, Menu);
  set(QPalette::ToolTipText, Heading);
  set(QPalette::PlaceholderText, Placeholder);
  set(QPalette::Light, LineStrong);
  set(QPalette::Midlight, Hover);
  set(QPalette::Mid, Border);
  set(QPalette::Dark, Canvas);
  set(QPalette::Shadow, Separator);
  set(QPalette::Accent, Accent);
  for (auto role :
       {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::PlaceholderText})
    p.setColor(QPalette::Disabled, role, QColor(Disabled));
  p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(Raised));
  p.setColor(QPalette::Disabled, QPalette::HighlightedText, QColor(Muted));
  return p;
}
void apply(QApplication &app)
{
  // Title bars and system dialogs follow the app's dark theme, not the OS setting.
  QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
#if defined(Q_OS_MAC) && defined(WITH_BTS_HOST)
  force_macos_dark_appearance();
  reduce_motion_source = &macos_reduce_motion;
  macos_watch_keys();
#endif
  app.installEventFilter(new SliderHitFilter(&app));
  app.installEventFilter(new PopoverPolish(&app));
  // PopoverPolish is the only popup animation. Qt's own combo scroll, menu
  // scroll and fade, and tooltip effects each run a second one on top of it.
  for (auto effect : {Qt::UI_AnimateCombo, Qt::UI_AnimateMenu, Qt::UI_FadeMenu,
                      Qt::UI_AnimateTooltip, Qt::UI_FadeTooltip})
    QApplication::setEffectEnabled(effect, false);
  app.setStyle(new OptionStyle);
  app.setPalette(palette());
  auto menu_palette = palette();
  menu_palette.setColor(QPalette::Window, QColor(Menu));
  app.setPalette(menu_palette, "QMenu");
  app.setStyleSheet(with_chevrons(qss(QString::fromLatin1(R"(
  QWidget { color: @Text@; }
  QDialog, QMessageBox, QMainWindow, QDockWidget, QScrollArea, QStackedWidget {
    background: @Surface@;
  }
  QWidget:disabled { color: @Disabled@; }
  QDockWidget::title { background: @Surface@; color: @Heading@; padding: 6px; }
  QToolBar { background: @Surface@; border: 0; spacing: 4px; }
  QToolBar::separator { background: @Border@; width: 1px; margin: 4px; }
  /* Group with space and a small heading, not with a box (clean-design):
     a hairline under an AccentText title, no filled panel. */
  QGroupBox { background: transparent; border: none; border-top: 1px solid @Border@;
    border-radius: 0; margin-top: 16px; padding-top: 8px; }
  QGroupBox::title { color: @AccentText@; font-weight: 600; subcontrol-origin: margin;
    left: 0; padding: 0 0 4px 0; }
  QPushButton { background: @Raised@; color: @ButtonText@; border: 1px solid @Border@;
    border-radius: @Radius@; padding: 4px 12px; min-height: 20px; }
  QPushButton:hover { background: @Hover@; }
  QPushButton:pressed { background: @Input@; }
  /* A toggle that is on is not the selected thing: neutral gray with a 1 px
     accent edge and Heading text (Accent text on Raised is 3.2:1). ui.md §3.4. */
  QPushButton:checked { background: @Raised@; border-color: @Accent@; color: @Heading@; }
  QPushButton:focus { border-color: @Accent@; }
  /* The one primary action of a dialog, in its button row, carries the strong
     turquoise. Only there: Qt makes any focused button in a dialog its
     default, and a filled form button read as selected. The fill is
     PrimaryFill, so white reaches 4.52:1; the label is semibold too. */
  QDialogButtonBox QPushButton:default, QPushButton[primary="true"] { background: @PrimaryFill@;
    border-color: @PrimaryFill@; color: @OnAccent@; font-weight: 600; }
  QDialogButtonBox QPushButton:default:hover, QPushButton[primary="true"]:hover {
    background: @ListActive@; border-color: @Accent@; }
  QDialogButtonBox QPushButton:default:pressed, QPushButton[primary="true"]:pressed {
    background: @ListSelection@; }
  /* Advanced setup is a secondary action; a focus or auto-default ring in
     Accent made it look like the selected or primary button (P3-g). */
  QPushButton#configureSkewBaking:focus, QPushButton#configureSkewBaking:default {
    background: @Raised@; color: @ButtonText@; border-color: @Border@; font-weight: 400;
  }
  QPushButton:disabled, QDialogButtonBox QPushButton:default:disabled,
  QPushButton[primary="true"]:disabled { background: @Surface@;
    color: @Disabled@; border-color: @Border@; font-weight: 400; }
  /* Plain: text only, for secondary actions that sit in a row of their own. */
  QPushButton[plain="true"] { background: transparent; border-color: transparent;
    color: @AccentText@; padding: 4px 8px; }
  QPushButton[plain="true"]:hover { background: @Paper@; }
  QToolButton[plain="true"] { background: transparent; border-color: transparent;
    color: @AccentText@; padding: 2px 8px; }
  QToolButton[plain="true"]:hover { background: @Paper@; border-color: @Paper@; }
  QToolButton[plain="true"]:disabled { color: @Disabled@; }
  QAbstractItemView { background: @Canvas@; alternate-background-color: @ListAlternate@;
    color: @Text@; border: 1px solid @Border@; selection-background-color: @SelectionMuted@;
    selection-color: @Heading@; outline: none; }
  QAbstractItemView::item:hover { background: @Paper@; }
  QAbstractItemView::item:selected { background: @SelectionMuted@; color: @Heading@; }
  QHeaderView, QHeaderView::section, QTableCornerButton::section {
    background: @Surface@; color: @Muted@; border: 0; border-bottom: 1px solid @Border@;
    padding: 4px; font-weight: 600;
  }
  QTextEdit, QPlainTextEdit, QLineEdit, QComboBox, QAbstractSpinBox {
    background: @Input@; color: @Text@; border: 1px solid @Border@; border-radius: @Radius@;
    selection-background-color: @Selection@; selection-color: @Heading@; padding: 2px 4px;
  }
  QAbstractSpinBox:focus { border-color: @Accent@; }
  QComboBox QAbstractItemView { background: @Menu@; color: @Text@; border: 1px solid @Border@;
    selection-background-color: @SelectionMuted@; selection-color: @Heading@; }
  QCheckBox, QRadioButton { spacing: 6px; background: transparent; }
  QCheckBox::indicator, QRadioButton::indicator, QGroupBox::indicator,
  QAbstractItemView::indicator { width: 16px; height: 16px; }
  QProgressBar { background: @Input@; color: @Heading@; border: 1px solid @Border@;
    border-radius: @Radius@; text-align: center; }
  QProgressBar::chunk { background: @Selection@; border-radius: @Radius@; }
  QLabel#projectSection { color: @AccentText@; font-weight: 600; }
  QLabel#projectValidationError { color: @Error@; }
  QLabel#projectValidationError[hint="true"] { color: @Muted@; }
  QLabel#uvWorkflowDescription { color: @Muted@; }
  QLabel#minimumSizeHint, QLabel#minimumFlowHint { color: @Muted@; }
  QLabel[help="true"] { color: @Muted@; }
  QLabel[warning="true"] { color: @Warning@; }

  QMainWindow, QWidget#workspaceRoot, QWidget#toolRail, QWidget#utilityRail,
  QWidget#materialProperties, QScrollArea#propertiesScroll {
    background: @Surface@; color: @Heading@;
  }
  QWidget#contextToolbar, QWidget#shelfFilter { background: @Header@; }
  QFrame#contextToolbarOverflow { background: transparent; border: none; }
  QWidget#dockHeader { background: @Surface@; border-bottom: 1px solid @Separator@; }
  QLabel#dockTitle { color: @Heading@; font-size: 11px; font-weight: 600; }
  QLabel#sectionTitle { color: @AccentText@; font-weight: 600; }
  /* A section heading is AccentText, semibold, sentence case, with a hairline
     under it (clean-design section heading). No band: the space above and the
     line below say "this is a heading". */
  QLabel#propertySectionTitle, QToolButton#propertySectionTitle,
  QToolButton[sectionTitle="true"], QToolButton[sectionTitle="true"]:checked,
  QToolButton#fillTransformDisclosure, QToolButton#fill3dDisclosure,
  QToolButton#fillWarpDisclosure, QToolButton[disclosure="true"],
  QToolButton[disclosure="true"]:checked {
    color: @AccentText@; font-weight: 600; background: transparent; border: none;
    border-bottom: 1px solid @Border@; border-radius: 0; padding: 4px 2px 4px 0; text-align: left;
  }
  QToolButton#propertySectionTitle:hover, QToolButton[sectionTitle="true"]:hover,
  QToolButton#fillTransformDisclosure:hover, QToolButton#fill3dDisclosure:hover,
  QToolButton#fillWarpDisclosure:hover, QToolButton[disclosure="true"]:hover {
    background: transparent; color: @Heading@; border-bottom-color: @LineStrong@;
  }
  QToolButton#propertySectionTitle:pressed, QToolButton[sectionTitle="true"]:pressed,
  QToolButton#fillTransformDisclosure:pressed, QToolButton#fill3dDisclosure:pressed,
  QToolButton#fillWarpDisclosure:pressed, QToolButton[disclosure="true"]:pressed {
    background: transparent; color: @Heading@;
  }
  /* The hairline under a property section heading is drawn by the heading
     itself so it spans the content column (x 12-279), not the whole panel
     width. The border stays, transparent, so the heading keeps its height. */
  QToolButton#propertySectionTitle, QToolButton#propertySectionTitle:hover {
    border-bottom-color: transparent;
  }
  QLabel { color: @Text@; background: transparent; }
  QLabel:disabled { color: @Muted@; }
  QSplitter::handle { background: @Separator@; }
  QSplitter::handle:hover { background: @Accent@; }
  QToolButton { background: @Tool@; border: 1px solid transparent; border-radius: @Radius@; color: @Text@; }
  QToolButton:hover { background: @Hover@; border-color: @Hover@; }
  QToolButton:pressed { background: @Input@; }
  QToolButton:checked { background: @Raised@; color: @Heading@; border-color: @Accent@; }
  QWidget#assetShelf, QWidget#textureSetPanel { background: @Canvas@; }
  QListWidget#shelfCategories { background: @Canvas@; padding: 2px 0; }
  QListWidget#shelfCategories::item { background: transparent; border: none; padding: 0; }
  QListWidget#shelfAssets { background: @Canvas@; padding: 2px; }
  QListWidget#shelfAssets::item { padding: 0; border: 0; border-radius: @Radius@; }
  QToolButton:disabled { color: @Muted@; background: transparent; border-color: transparent; }
  QToolButton:checked:disabled, QPushButton:checked:disabled,
  QCheckBox[fillChannelToggle="true"]:checked:disabled {
    background: @Surface@; border-color: @Hover@; color: @Disabled@;
  }
  QToolButton#shelfCategoryChip { background: @Canvas@; border: 1px solid @Border@; padding: 2px 4px; }
  QLineEdit, QComboBox, QDoubleSpinBox {
    background: @Input@; color: @Text@; border: 1px solid @Border@;
    border-radius: @Radius@; min-height: 20px; padding: 0 4px;
  }
  QLineEdit:focus, QDoubleSpinBox:focus, QComboBox:focus { border-color: @Accent@; }
  QLineEdit:disabled { color: @Muted@; }
  QAbstractSpinBox:disabled, QAbstractSpinBox:disabled QLineEdit {
    color: @Disabled@; background: transparent;
  }
  /* A spin box is a flat field with no up/down cells (C-P2-52a): the value changes by
     typing, dragging and the wheel. NoButtons makes the style skip the cells; a rule on
     the two subcontrols (width 0, no border) keeps Fusion from drawing a bevelled cell
     there anyway, the same lesson as the combo's ::drop-down. */
  QAbstractSpinBox { qproperty-buttonSymbols: NoButtons; }
  QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { width: 0; height: 0;
    border: none; background: transparent; }
  QTabWidget::pane { background: @Surface@; border: none; border-top: 1px solid @Border@; }
  /* Tabs switch instantly; the selected one carries a 2 px accent line under
     its label instead of a filled block. */
  QTabBar::tab {
    color: @TabText@; background: transparent; border: none;
    border-bottom: 2px solid transparent; padding: 0 8px; height: 32px; font-size: 11px;
    font-weight: 600;
  }
  QTabBar::tab:selected { color: @Heading@; border-bottom-color: @Accent@; }
  QTabBar::tab:hover { color: @Text@; }
  QListWidget { background: @Canvas@; color: @Heading@; border: none; outline: none; }
  QListWidget::item { min-height: 22px; border: 1px solid transparent; border-radius: @RadiusRow@;
    padding: 0 4px; }
  /* A selected row is a muted turquoise tint with a 1 px accent edge on the
     left; the strong accent is kept for the one primary action. */
  QListWidget::item:selected { background: @SelectionMuted@; border-color: transparent;
    border-left-color: @Accent@; color: @Heading@; }
  QListWidget::item:hover { background: @Paper@; }
  QListWidget::item:selected:hover { background: @SelectionMuted@; }
  QListWidget#layerStack::item { padding: 0; border-radius: 0; }
  /* The row widget carries its own insets (apply_texture_set_columns), so the item itself
     adds none: a 1 px border and 4 px padding would push the content 5 px off the column lines. */
  QListWidget#textureSets::item { padding: 0; border: none; }
  QListWidget#shelfCategories { border: none; border-right: 1px solid @Separator@; font-size: 10px; }
  QListWidget#shelfCategories::item { min-height: 18px; }
  QPlainTextEdit { background: @Input@; color: @Text@; border: 1px solid @Border@; }
  QSlider::groove:horizontal { height: 2px; background: @Border@; }
  QSlider::handle:horizontal {
    width: 7px; height: 7px; margin: -3px 0; border-radius: 4px; background: @Accent@;
  }
  QSlider::handle:horizontal:disabled { background: @Muted@; }
  /* The filled part of a slider shows a value; it is not the thing being acted
     on, and a panel of them carried every bit of accent on screen at once. The
     accent stays on the handle. docs/design/ui.md §3.4, §7.4. */
  QSlider::sub-page:horizontal { background: @LineStrong@; }
  QSlider::sub-page:horizontal:disabled { background: @Hover@; }
  QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }
  QScrollBar:horizontal { background: transparent; height: 8px; margin: 0; }
  QScrollBar::handle { background: @ScrollHandle@; min-height: 20px; min-width: 20px;
    border-radius: 4px; }
  QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
  QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
  /* A bar that floats over the panel instead of taking width from it: no
     track, a rounded handle, and a little inset so it does not sit against the
     panel edge. See OverlayScroll.hh. */
  QScrollBar#overlayScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
  QScrollBar#overlayScrollBar::handle:vertical {
    background: @ScrollHandle@; min-height: 24px; border-radius: 3px;
    margin: 2px 2px 2px 3px;
  }
  QScrollBar#overlayScrollBar::handle:vertical:hover { background: @ScrollHover@; }
  QStatusBar { background: @Status@; color: @Text@; border-top: 1px solid @Separator@; }
  QStatusBar::item { border: none; }
  /* QMenu is painted by OptionStyle: paper, a hairline and 10 px corners on a
     translucent window, so the text stays on an opaque fill. */
  QMenuBar { background: @MenuBar@; color: @Heading@; border-bottom: 1px solid @Separator@; }
  QMenuBar::item { padding: 4px 8px; background: transparent; border-radius: @Radius@; }
  QMenuBar::item:selected { background: @SelectionMuted@; }
  QToolTip { background: @Menu@; color: @Heading@; border: 1px solid @Border@;
    border-radius: @RadiusPopover@; padding: 4px 8px; }
  QCheckBox[fillChannelToggle="true"] {
    spacing: 0; padding: 4px 6px; color: @Text@; background: @Raised@; border: 1px solid @Border@;
    border-radius: @Radius@;
  }
  QCheckBox[fillChannelToggle="true"]::indicator { width: 0; height: 0; border: 0; image: none; }
  QCheckBox[fillChannelToggle="true"]:checked { background: @Raised@; border-color: @Accent@; color: @Heading@; }
  QToolButton[artistChannelToggle="true"] { background: @Raised@; border: 1px solid @Border@; color: @Text@; }
  QToolButton[artistChannelToggle="true"]:checked { background: @Raised@; border-color: @Accent@; color: @Heading@; }
  QToolButton#fillMaterialMode, QToolButton[fillChannelHeader="true"] {
    background: @Raised@; border: 1px solid @Border@; padding: 4px 8px; text-align: left;
  }
  QPushButton#colorSwatch { min-height: 28px; border: 1px solid @Border@; }
  QToolButton#fillSettingsTab, QToolButton#fillMaterialTab { min-width: 28px; min-height: 20px; }
  QDoubleSpinBox#metallicControl, QDoubleSpinBox#roughnessControl, QDoubleSpinBox#materialBump,
  QDoubleSpinBox#materialDisplacement, QDoubleSpinBox#materialAmbientOcclusion, QDoubleSpinBox[userChannelValue="true"] {
    /* Same hairline and radius as every other value field, so no slider row
       goes without a border (Mattias, 2026-12-01). The fill bar shows through. */
    background: transparent; border: 1px solid @Border@; border-radius: @Radius@;
    padding: 0 4px; min-height: 18px;
  }
  QDoubleSpinBox#metallicControl:focus, QDoubleSpinBox#roughnessControl:focus,
  QDoubleSpinBox#materialBump:focus, QDoubleSpinBox#materialDisplacement:focus,
  QDoubleSpinBox#materialAmbientOcclusion:focus, QDoubleSpinBox[userChannelValue="true"]:focus {
    border-color: @Accent@; }
  QLineEdit, QTextEdit, QPlainTextEdit { background: @Input@; }
  QAbstractSpinBox, QDoubleSpinBox { background: @Number@; }
  /* Every spin box, flatField or not, is the 28 px flat field of the combos: Input fill,
     1 px hairline, 6 px radius, hover lightens the fill, focus is the accent border. Rules
     with an id, a property or the toolbar in front of the type are more specific and keep
     their own height and fill. The editor inside paints nothing, so the fill and the
     hover show through. */
  QAbstractSpinBox { min-height: 26px; max-height: 26px; padding: 0 4px; }
  QAbstractSpinBox:hover { background: @Hover@; }
  QDoubleSpinBox[userChannelValue="true"]:hover { background: transparent; }
  QAbstractSpinBox QLineEdit { background: transparent; border: none; padding: 0; }
  /* The property grid (theme::grid): numbers right-aligned with 8 px inside the
     field's edge, measured to the ink (1 px border, 1 px padding, the editor's
     own margins and the glyph's side bearing make up the rest), the
     editor's line box spanning the whole 28 px field, and a field that is off
     because its pen-pressure button is off keeps the same trough and text, so
     it reads as the same kind of field (C-P2-21: #F3F4F6 on #303338). */
  QDoubleSpinBox[propertyGrid="true"],
  QDoubleSpinBox#metallicControl[propertyGrid="true"], QDoubleSpinBox#roughnessControl[propertyGrid="true"],
  QDoubleSpinBox#materialBump[propertyGrid="true"] { padding: 0 1px; min-height: 0; }
  QDoubleSpinBox[propertyGrid="true"] QLineEdit { padding: 0; min-height: 0; }
  QDoubleSpinBox[propertyGrid="true"]:disabled {
    background: @Number@; color: @Text@; border: 1px solid @Border@; }
  QDoubleSpinBox[propertyGrid="true"]:disabled QLineEdit { color: @Text@; background: transparent; }
  QAbstractSpinBox QLineEdit { min-height: 0; }
  /* The theme's min-height (20 px of content, plus padding and border) beat a
     control's own fixed height, so Save brush preset was 30 px and the toolbar
     fields 22 px clipped to 21, with no bottom border. These state their size. */
  QPushButton#clearBrushAlpha { padding: 0; }
  QPushButton#saveBrushPresetButton { min-height: 26px; max-height: 26px; padding: 0 12px; }
  QWidget#contextToolbar QAbstractSpinBox { min-height: 0; }
  /* The toolbar's combos are 28 px fields like the number fields next to them:
     flat Input fill, 1 px hairline, 6 px radius, 8 px inside. The theme's
     min-height (20 px plus frame) made them 22 px tall (C-P2-27). */
  QWidget#contextToolbar QComboBox {
    min-height: 0; background: @Input@; border: 1px solid @Border@;
    border-radius: @Radius@; padding: 0 8px;
  }
  /* Open Image is a 28 px field like the combos: the QPushButton rule's min-height
     (20 px plus padding and frame) made it 30 px tall (P2-30). */
  QWidget#contextToolbar QPushButton#openReferenceImageButton {
    min-height: 0; background: @Input@; border: 1px solid @Border@;
    border-radius: @Radius@; padding: 0 12px;
  }
  QWidget#contextToolbar QPushButton#openReferenceImageButton:hover { background: @Hover@; }
  QWidget#contextToolbar QPushButton#openReferenceImageButton:pressed { background: @Input@; }
  QWidget#contextToolbar QComboBox:focus { border-color: @Accent@; }
  /* The same flat 28 px field for a control outside the toolbar and the Properties
     grid (Layers, Texture Sets): theme::grid::flat_field() sets the property.
     The height is stated here, not only with setFixedHeight(): a stylesheet's
     min-height or max-height makes QStyleSheetStyle::setGeometry() call
     setMinimumHeight/setMaximumHeight on the widget at polish, which overwrote
     the fixed height's minimum (the theme's min-height: 20px made every combo
     22 px, C-P2-33/34). min and max 26 px plus the 1 px border on each side is
     28 px == theme::grid::kControlH, and no vertical padding adds to it. */
  QComboBox[flatField="true"], QLineEdit[flatField="true"], QAbstractSpinBox[flatField="true"],
  QToolButton[flatField="true"], QPushButton[flatField="true"] {
    min-height: 26px; max-height: 26px; background: @Input@; border: 1px solid @Border@;
    border-radius: @Radius@; padding: 0 8px;
  }
  QAbstractSpinBox[flatField="true"], QLineEdit[flatField="true"] { padding: 0 4px; }
  QAbstractSpinBox[flatField="true"] QLineEdit { padding: 0; min-height: 0; }
  QComboBox[flatField="true"]:focus, QLineEdit[flatField="true"]:focus,
  QAbstractSpinBox[flatField="true"]:focus { border-color: @Accent@; }
  /* "Main shader" in a Texture Sets row is a flat field too (C-P2-35). */
  QPushButton#textureSetShader { min-height: 26px; max-height: 26px; padding: 0 12px; }
  QToolButton[flatField="true"], QPushButton[flatField="true"] { color: @Text@; }
  QToolButton[flatField="true"]:hover, QPushButton[flatField="true"]:hover { background: @Hover@; }
  QToolButton[flatField="true"]:pressed, QPushButton[flatField="true"]:pressed { background: @Input@; }
  QToolButton[flatField="true"]:checked { background: @Selection@; border-color: @Selection@; }
  QToolButton[flatField="true"]:disabled, QPushButton[flatField="true"]:disabled {
    color: @Muted@; background: transparent; }
  /* Every QComboBox, flatField or not (hosted panels never set it): the flat
     28 px field, text 8 px from the left, 28 px on the right for the chevron
     OptionStyle::drawComplexControl draws. No ::drop-down or ::down-arrow rule:
     either stops Qt from calling the style. */
  QComboBox {
    background: @Input@; color: @Text@; border: 1px solid @Border@; border-radius: @Radius@;
    min-height: 26px; max-height: 26px; padding: 0 0 0 8px;
  }
  QComboBox:hover, QWidget#contextToolbar QComboBox:hover { background: @Hover@; }
  QComboBox:focus, QWidget#contextToolbar QComboBox:focus { border-color: @Accent@; }
  QComboBox:disabled { color: @Disabled@; background: @Input@; }
  QComboBox[flatField="true"], QWidget#contextToolbar QComboBox { padding: 0 0 0 8px; }
  /* The arrow cell is a transparent 24 px area, 3 px in from the inside edge, so the
     chevron (12x8 image) is centred 16 px from the field's edge. A rule on ::drop-down is
     what stops Qt from asking the base style (Fusion) for its raised cell and bevel. */
  QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: right center;
    width: 24px; margin-right: 3px; border: none; background: transparent; }
  QComboBox::down-arrow { image: url("CHEVRON_NORMAL"); width: 12px; height: 8px; }
  QComboBox::down-arrow:disabled { image: url("CHEVRON_DISABLED"); }
  QComboBox QAbstractItemView { background: transparent; border: none; }
  QWidget#toolRail QToolButton, QWidget#utilityRail QToolButton { background: transparent; }
  QWidget#toolRail QToolButton:hover, QWidget#utilityRail QToolButton:hover { background: @Raised@; border-color: @Raised@; }
  QWidget#toolRail QToolButton:checked, QWidget#utilityRail QToolButton:checked { background: @Selection@; border-color: @Selection@; }
  QWidget#utilityRail QToolButton[panelOpen="true"] { background: @Selection@; }
  QWidget#utilityRail QToolButton[toggleButton="true"], QWidget#utilityRail QToolButton[toggleButton="true"]:checked { background: transparent; border-color: transparent; }
  QFrame#utilityRailDivider { background: @Border@; border: none; }
  QScrollBar::handle:hover { background: @ScrollHover@; }
  /* A tool button with a menu (C-P2-52b). InstantPopup draws ::menu-indicator, MenuButtonPopup
     draws ::menu-button with ::menu-arrow inside it. Without a rule on them Fusion paints a
     bevelled cell; here both are transparent and borderless and show the combo's chevron. The
     button's popupMode property is 1 for MenuButtonPopup, 2 for InstantPopup. Section titles
     and disclosure triangles have no menu and are not touched. */
  QToolButton::menu-indicator { image: url("CHEVRON_NORMAL"); width: 12px; height: 8px;
    subcontrol-origin: padding; subcontrol-position: bottom right; right: 2px; bottom: 3px;
    border: none; background: transparent; }
  QToolButton::menu-indicator:disabled { image: url("CHEVRON_DISABLED"); }
  QToolButton[popupMode="1"] { padding-right: 16px; }
  QToolButton::menu-button { subcontrol-origin: padding; subcontrol-position: right center;
    width: 16px; border: none; background: transparent; }
  QToolButton::menu-arrow { image: url("CHEVRON_NORMAL"); width: 12px; height: 8px; }
  QToolButton::menu-arrow:disabled { image: url("CHEVRON_DISABLED"); }
  QWidget#toolRail QToolButton[popupMode="1"] { padding-right: 0; }
  QWidget#toolRail QToolButton::menu-button { width: 10px; }
  QWidget#toolRail QToolButton::menu-arrow { width: 8px; height: 5px; }
)"))));
}
}  // namespace bts::theme
