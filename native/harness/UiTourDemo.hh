// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Offscreen tour of the views a UI review looks at: the workspace at two window
// sizes, every right-hand tab, the main dialogs, the toolbar overflow and the
// baking mode. Each view is saved as a PNG named after it, so a before and an
// after build can be compared side by side. A fold is also timed, to show that
// the system's Reduce motion setting turns animation off. BTS_UI_TOUR_DEMO=1.
#include "AlphaPanel.hh"
#include "AnchorPanel.hh"
#include "ColorSelectionPanel.hh"
#include "CompareMaskPanel.hh"
#include "FillPanel.hh"
#include "FilterPanel.hh"
#include "FolderPropertiesPanel.hh"
#include "ImportedEffectPanel.hh"
#include "LevelsPanel.hh"
#include "MaskFillPanel.hh"
#include "MaskGeneratorPanel.hh"
#include "ProjectionPanel.hh"
#include "StencilPanel.hh"
#include "Theme.hh"
#include "WarpPanel.hh"
#include "ViewportDemoCapture.hh"
#include <QAction>
#include <algorithm>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileDialog>
#include <QFormLayout>
#include <QHelpEvent>
#include <QToolTip>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
#include <QSpinBox>
#include <QToolButton>
#include <functional>
#include <memory>
#include <optional>
#include <vector>
namespace bts {
class UiTourDemo final : public QObject {
  struct Expect {
    QString name;
    std::function<void(QWidget *)> setup;
    std::function<void(QWidget *)> close;
    int phase = 0;
  };
  QWidget *w, *v;
  QString output, mesh;
  std::function<QJsonObject()> state;
  QTimer timer, watch, boxes;
  std::vector<std::function<void()>> steps;
  size_t next = 0;
  int ticks = 0, frame = 0, waited = 0;
  bool in_step = false;
  bool panel_printed = false;
  std::function<bool()> gate;  // when set, steps wait until it holds
  std::optional<Expect> expect;
  QJsonArray captures, motion;
  template<class T> T *get(const char *name, QWidget *root = nullptr)
  {
    auto *value = (root ? root : w)->findChild<T *>(name);
    if (!value)
      qFatal("UI tour control missing: %s", name);
    return value;
  }
  // BTS_UI_TOUR_INSPECTOR_WIDTH=<px> sets the right inspector's width before every shot.
  // The width is that of the "inspectorSplitter" pane in workspaceSplitter (the fixed right rail
  // sits after it, so the last pane is not the inspector). Pane 0 gives or takes the difference.
  void apply_inspector_width()
  {
    bool ok = false;
    const int width = qEnvironmentVariableIntValue("BTS_UI_TOUR_INSPECTOR_WIDTH", &ok);
    if (!ok || width <= 0)
      return;
    auto *splitter = w->findChild<QSplitter *>("workspaceSplitter");
    auto *inspector = w->findChild<QWidget *>("inspectorSplitter");
    if (!splitter || !inspector || splitter->count() < 2)
      return;
    const int index = splitter->indexOf(inspector);
    if (index <= 0)
      return;
    QList<int> sizes = splitter->sizes();
    if (sizes[index] == width)
      return;
    const int delta = width - sizes[index];
    sizes[index] = width;
    sizes.front() = std::max(0, sizes.front() - delta);
    splitter->setSizes(sizes);
    QElapsedTimer settle;
    settle.start();
    while (settle.elapsed() < 50)
      QApplication::processEvents(QEventLoop::AllEvents, 10);
  }
  void print_panel(const QString &name)
  {
    const bool forced = qEnvironmentVariableIsSet("BTS_UI_TOUR_INSPECTOR_WIDTH");
    if (!forced && !qEnvironmentVariableIsSet("BTS_UI_TOUR_WINDOW_SHOT"))
      return;
    auto *inspector = w->findChild<QWidget *>("inspectorSplitter");
    auto *scroll = w->findChild<QScrollArea *>("propertiesScroll");
    if (!inspector || !scroll)
      return;
    std::printf("BTS_UI_TOUR_PANEL %s inspector=%d viewport=%d\n",
                qPrintable(forced ? name : QStringLiteral("default")),
                inspector->width(),
                scroll->viewport()->width());
    std::fflush(stdout);
  }
  void save(QWidget *widget, const QString &name)
  {
    apply_inspector_width();
    print_panel(name);
    // On a real screen, hold a window still so an outside tool can photograph
    // it with its title bar (BTS_UI_TOUR_WINDOW_SHOT=1, never set offscreen).
    if (widget->isWindow() && qEnvironmentVariableIsSet("BTS_UI_TOUR_WINDOW_SHOT")) {
      widget->raise();
      widget->activateWindow();
      std::printf("BTS_UI_TOUR_SHOT %s %d %d\n", qPrintable(name), widget->width(), widget->height());
      std::fflush(stdout);
      QElapsedTimer clock;
      clock.start();
      while (clock.elapsed() < 2500)
        QApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    if (!widget->grab().save(output + "/" + name + ".png"))
      qFatal("UI tour could not save %s", qPrintable(name));
    captures.append(QJsonObject{{"name", name},
                                {"width", widget->width()},
                                {"height", widget->height()},
                                {"dpr", widget->devicePixelRatioF()}});
  }
  void window(const QString &name)
  {
    if (!capture_demo_window(w, v).save(output + "/" + name + ".png"))
      qFatal("UI tour could not save %s", qPrintable(name));
    captures.append(QJsonObject{{"name", name}, {"width", w->width()}, {"height", w->height()}});
  }
  QWidget *dialog()
  {
    if (auto *modal = QApplication::activeModalWidget(); modal && modal != w &&
                                                         !qobject_cast<QMessageBox *>(modal))
      return modal;
    for (auto *top : QApplication::topLevelWidgets())
      if (top != w && top->isVisible() && !qobject_cast<QMessageBox *>(top) &&
          !top->windowFlags().testFlag(Qt::Popup) && !top->windowFlags().testFlag(Qt::ToolTip) &&
          top->windowType() != Qt::SplashScreen && top->width() > 120 && top->height() > 80)
        return top;
    return nullptr;
  }
  // Open a window with trigger, let setup arrange it, then save and close it.
  void open(const QString &name,
            std::function<void()> trigger,
            std::function<void(QWidget *)> setup = {},
            std::function<void(QWidget *)> close = {})
  {
    steps.push_back([=, this] {
      expect = Expect{name, setup, close ? close : [](QWidget *d) {
                        if (auto *box = qobject_cast<QDialog *>(d))
                          box->reject();
                        else
                          d->close();
                      }};
      trigger();
    });
  }
  void tab(const QString &name)
  {
    auto *tabs = get<QTabWidget>("layerSettingsTabs");
    for (int i = 0; i < tabs->count(); ++i)
      if (tabs->tabText(i) == name)
        tabs->setCurrentIndex(i);
  }
  void views(const QString &size)
  {
    steps.push_back([=, this] {
      tab("Layers");
      window("arbetsyta-lager-" + size);
    });
    steps.push_back([=, this] {
      save(get<QWidget>("layerSettingsTabs"), "lager-panel-" + size);
      tab("Texture Sets");
    });
    steps.push_back([=, this] {
      window("arbetsyta-texture-sets-" + size);
      save(get<QWidget>("layerSettingsTabs"), "texture-sets-panel-" + size);
      tab("Properties");
    });
    steps.push_back([=, this] {
      window("arbetsyta-properties-" + size);
      save(get<QWidget>("layerSettingsTabs"), "properties-panel-" + size);
    });
  }
  // Fold the first open Properties section and sample its height while it moves.
  void time_fold()
  {
    steps.push_back([this] {
      tab("Properties");
      QToolButton *heading = nullptr;
      for (auto *button : get<QWidget>("layerSettingsTabs")->findChildren<QToolButton *>(
               "propertySectionTitle"))
        if (button->isVisible() && !button->isChecked()) {
          heading = button;
          break;
        }
      if (!heading) {
        motion.append(QJsonObject{{"error", "no open section"}});
        return;
      }
      auto *section = heading->parentWidget();
      const int open = section->height();
      QElapsedTimer clock;
      clock.start();
      heading->click();
      QApplication::processEvents();
      // One sample per height change: [ms since the click, section height].
      QJsonArray samples{QJsonArray{double(clock.elapsed()), section->height()}};
      int last = section->height();
      while (clock.elapsed() < 400) {
        QApplication::processEvents(QEventLoop::AllEvents, 5);
        if (section->height() != last) {
          last = section->height();
          samples.append(QJsonArray{double(clock.elapsed()), last});
        }
      }
      motion.append(QJsonObject{{"section", section->objectName()},
                                {"reduce_motion", theme::reduce_motion()},
                                {"open_height", open},
                                {"first_sample", samples.first()},
                                {"samples", samples}});
      heading->click();
      QApplication::processEvents();
    });
  }
  // Preferences, Reassign Texture Sets and Recover snapshot, each at the size
  // it opens with and at its minimum size, every Preferences tab included.
  void dialog_set(const QString &name, std::function<void()> trigger)
  {
    for (const bool smallest : {false, true}) {
      const QString base = name + (smallest ? "-minsta" : "-standard");
      open(base, trigger, [this, base, smallest, calls = std::make_shared<int>(0)](QWidget *d) {
        if (smallest)
          d->resize(1, 1);  // the layout holds it at its real minimum
        if (++*calls != 2)
          return;
        auto *tabs = d->findChild<QTabWidget *>("preferencesSections");
        if (!tabs)
          return;
        for (int i = 1; i < tabs->count(); ++i) {
          tabs->setCurrentIndex(i);
          if (smallest)
            d->resize(1, 1);
          QElapsedTimer clock;
          clock.start();
          while (clock.elapsed() < 200)
            QApplication::processEvents(QEventLoop::AllEvents, 5);
          save(d, base + "-" + tabs->tabText(i).toLower().replace(' ', '-'));
        }
        tabs->setCurrentIndex(0);
        if (smallest)
          d->resize(1, 1);
      });
    }
  }
  // ---- BTS_UI_TOUR_PANELS: a plain grab of every panel, many widths, no window hold ----
  static void settle(int milliseconds)
  {
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < milliseconds)
      QApplication::processEvents(QEventLoop::AllEvents, 10);
  }
  void panel_missing(const QString &name, const QString &reason)
  {
    std::printf("BTS_UI_TOUR_PANEL_MISSING %s %s\n", qPrintable(name), qPrintable(reason));
    std::fflush(stdout);
  }
  // Like save() for a pixmap that the caller prepares: sets the inspector width, lets
  // the layout run for ~100 ms, never holds the window.
  void save_quiet(const QString &name, const std::function<QPixmap()> &grab)
  {
    apply_inspector_width();
    settle(100);
    if (!panel_printed) {
      panel_printed = true;
      auto *inspector = w->findChild<QWidget *>("inspectorSplitter");
      auto *scroll = w->findChild<QScrollArea *>("propertiesScroll");
      if (inspector && scroll)
        std::printf("BTS_UI_TOUR_PANEL default inspector=%d viewport=%d\n",
                    inspector->width(),
                    scroll->viewport()->width());
    }
    const QPixmap picture = grab();
    if (picture.isNull() || !picture.save(output + "/" + name + ".png")) {
      panel_missing(name, "grab or save failed");
      return;
    }
    std::printf("BTS_UI_TOUR_PANEL_SHOT %s %dx%d\n", qPrintable(name), picture.width(), picture.height());
    std::fflush(stdout);
    captures.append(QJsonObject{{"name", name},
                                {"width", picture.width()},
                                {"height", picture.height()},
                                {"dpr", picture.devicePixelRatioF()}});
  }
  void save_quiet(QWidget *widget, const QString &name)
  {
    save_quiet(name, [widget] { return widget->grab(); });
  }
  // The whole content of a scroll area: its inner widget at the viewport's width and its
  // own height, grabbed and put back. No event runs in between.
  static QPixmap grab_inner(QScrollArea *area)
  {
    QWidget *inner = area->widget();
    if (!inner)
      return {};
    const QSize old = inner->size();
    const int width = area->viewport()->width();
    int height = old.height();
    if (QLayout *layout = inner->layout()) {
      layout->activate();
      height = std::max({height,
                         layout->hasHeightForWidth() ? layout->totalHeightForWidth(width) :
                                                       layout->sizeHint().height(),
                         layout->minimumSize().height()});
    }
    else
      height = std::max(height, inner->sizeHint().height());
    inner->resize(width, height);
    if (QLayout *layout = inner->layout())
      layout->activate();
    const QPixmap picture = inner->grab();
    inner->resize(old);
    return picture;
  }
  // Shows a panel inside its column even when the shell hides it for the current
  // document, grabs it at the column's width and hides it again.
  void show_shot(QWidget *panel, const QString &name, const QString &reason_if_empty)
  {
    apply_inspector_width();
    settle(100);
    struct Saved {
      QWidget *widget;
      bool hidden;
      int max_height;
    };
    std::vector<Saved> saved;
    for (QWidget *up = panel; up && up != w; up = up->parentWidget())
      saved.push_back({up, up->isHidden(), up->maximumHeight()});
    for (const auto &item : saved) {
      if (item.hidden)
        item.widget->setVisible(true);
      if (item.max_height == 0)
        item.widget->setMaximumHeight(QWIDGETSIZE_MAX);
    }
    for (auto it = saved.rbegin(); it != saved.rend(); ++it) {
      it->widget->ensurePolished();
      if (it->widget->layout())
        it->widget->layout()->activate();
    }
    settle(100);
    if (name == "panel-warp" && qEnvironmentVariableIsSet("BTS_UI_TOUR_WARP_CHAIN")) {
      settle(50);
      dump_warp_chain(panel);
    }
    if (panel->width() < 20 || panel->height() < 8)
      panel_missing(name, reason_if_empty + " (size " + QString::number(panel->width()) + "x" +
                              QString::number(panel->height()) + ")");
    else
      save_quiet(name, [panel] { return panel->grab(); });
    for (auto it = saved.rbegin(); it != saved.rend(); ++it) {
      if (it->max_height == 0)
        it->widget->setMaximumHeight(it->max_height);
      if (it->hidden)
        it->widget->setVisible(false);
    }
    settle(50);
  }
  // The panel in place in the Properties column (C-P2-41): the Properties tab, the panel
  // and its ancestors shown, every sibling at each level hidden (the paint-mode brush
  // stack, the other effect panels, the other sections; labels stay), then the whole
  // propertiesScroll content grabbed. Everything is put back afterwards.
  void hosted_shot(QWidget *panel, const QString &name)
  {
    tab("Properties");
    apply_inspector_width();
    settle(100);
    auto *scroll = w->findChild<QScrollArea *>("propertiesScroll");
    if (!scroll || !scroll->widget()) {
      panel_missing(name, "propertiesScroll not found");
      return;
    }
    if (!scroll->widget()->isAncestorOf(panel)) {
      panel_missing(name, "panel is not inside propertiesScroll");
      return;
    }
    struct Saved {
      QWidget *widget;
      bool hidden;
      int max_height;
    };
    std::vector<Saved> saved;
    const auto remember = [&](QWidget *widget) {
      saved.push_back({widget, widget->isHidden(), widget->maximumHeight()});
    };
    for (QWidget *up = panel; up && up != scroll->viewport(); up = up->parentWidget()) {
      remember(up);
      QWidget *parent = up->parentWidget();
      if (!parent || up == scroll->widget())
        continue;
      for (QObject *child : parent->children()) {
        auto *sibling = qobject_cast<QWidget *>(child);
        if (!sibling || sibling == up || qobject_cast<QLabel *>(sibling) ||
            sibling->isWindow() || sibling->isHidden())
          continue;
        remember(sibling);
      }
    }
    // Siblings were remembered visible, ancestors as they were: show the chain, hide the rest.
    for (const auto &item : saved) {
      QWidget *widget = item.widget;
      const bool on_chain = widget == panel || widget->isAncestorOf(panel);
      if (on_chain) {
        if (item.hidden)
          widget->setVisible(true);
        if (item.max_height == 0)
          widget->setMaximumHeight(QWIDGETSIZE_MAX);
      }
      else
        widget->setVisible(false);
    }
    for (auto it = saved.rbegin(); it != saved.rend(); ++it) {
      it->widget->ensurePolished();
      if (it->widget->layout())
        it->widget->layout()->activate();
    }
    settle(150);
    if (panel->width() < 20 || panel->height() < 8)
      panel_missing(name, "panel has no size in the column");
    else
      save_quiet(name, [scroll] { return grab_inner(scroll); });
    for (auto it = saved.rbegin(); it != saved.rend(); ++it) {
      if (it->max_height == 0)
        it->widget->setMaximumHeight(it->max_height);
      it->widget->setVisible(!it->hidden);
    }
    settle(50);
  }
  template<class T> void hosted_panel_shot(const QString &name)
  {
    if (auto *panel = find_panel<T>())
      hosted_shot(panel, "props-hosted-" + name);
    else
      panel_missing("props-hosted-" + name, "not found in the workspace");
  }
  // BTS_UI_TOUR_WARP_CHAIN=1: one stderr line per widget from the Warp panel up to the
  // window, to see which ancestor drops heightForWidth. Diagnostic only.
  static void dump_warp_chain(QWidget *panel)
  {
    const auto policy = [](QSizePolicy::Policy p) {
      switch (p) {
        case QSizePolicy::Fixed: return "Fixed";
        case QSizePolicy::Minimum: return "Minimum";
        case QSizePolicy::Maximum: return "Maximum";
        case QSizePolicy::Preferred: return "Preferred";
        case QSizePolicy::MinimumExpanding: return "MinimumExpanding";
        case QSizePolicy::Expanding: return "Expanding";
        default: return "Ignored";
      }
    };
    for (QWidget *up = panel; up; up = up->parentWidget()) {
      QLayout *layout = up->layout();
      const bool hfw = layout && layout->hasHeightForWidth();
      const QRect g = up->geometry();
      std::fprintf(stderr,
                   "WARP_CHAIN %s '%s' geo=%d,%d %dx%d vpol=%s widgetHfw=%d widgetHfwAtW=%d "
                   "layoutHfw=%d layoutHfwAtW=%d layoutHint=%d min=%d max=%d visible=%d "
                   "hpol=%s maxW=%d hintW=%d\n",
                   up->metaObject()->className(),
                   qPrintable(up->objectName()),
                   g.x(),
                   g.y(),
                   g.width(),
                   g.height(),
                   policy(up->sizePolicy().verticalPolicy()),
                   int(up->hasHeightForWidth()),
                   up->hasHeightForWidth() ? up->heightForWidth(up->width()) : -1,
                   int(hfw),
                   hfw ? layout->heightForWidth(up->width()) : -1,
                   layout ? layout->sizeHint().height() : -1,
                   up->minimumSize().height(),
                   up->maximumSize().height(),
                   int(up->isVisible()),
                   policy(up->sizePolicy().horizontalPolicy()),
                   up->maximumWidth(),
                   up->sizeHint().width());
    }
    QFormLayout *form = nullptr;
    if (QLayout *outer = panel->layout())
      for (int i = 0; i < outer->count() && !form; ++i)
        if (auto *inner = outer->itemAt(i)->layout())
          form = qobject_cast<QFormLayout *>(inner);
    if (!form) {
      std::fprintf(stderr, "WARP_CHAIN no QFormLayout in the panel\n");
      return;
    }
    const int width = panel->width();
    std::fprintf(stderr,
                 "WARP_CHAIN panel width=%d height=%d panelHfw=%d panelHeightForWidth=%d "
                 "formHfw=%d formHeightForWidth=%d formMinimumHeightForWidth=%d formSizeHint=%d "
                 "formGeometry=%d,%d %dx%d\n",
                 width,
                 panel->height(),
                 int(panel->hasHeightForWidth()),
                 panel->hasHeightForWidth() ? panel->heightForWidth(width) : -1,
                 int(form->hasHeightForWidth()),
                 form->heightForWidth(width),
                 form->minimumHeightForWidth(width),
                 form->sizeHint().height(),
                 form->geometry().x(),
                 form->geometry().y(),
                 form->geometry().width(),
                 form->geometry().height());
    for (int row = 0; row < form->rowCount(); ++row) {
      for (const auto role : {QFormLayout::LabelRole, QFormLayout::FieldRole, QFormLayout::SpanningRole}) {
        QLayoutItem *item = form->itemAt(row, role);
        if (!item)
          continue;
        const QRect g = item->geometry();
        QWidget *child = item->widget();
        std::fprintf(stderr,
                     "WARP_CHAIN row=%d role=%d %s '%s' geo=%d,%d %dx%d hint=%d\n",
                     row,
                     int(role),
                     child ? child->metaObject()->className() : "layout",
                     child ? qPrintable(child->objectName()) : "",
                     g.x(),
                     g.y(),
                     g.width(),
                     g.height(),
                     item->sizeHint().height());
      }
    }
    std::fflush(stderr);
  }
  // The panels have no Q_OBJECT, so findChild<T *>() would match any QWidget.
  template<class T> T *find_panel()
  {
    for (auto *child : w->findChildren<QWidget *>())
      if (auto *match = dynamic_cast<T *>(child))
        return match;
    return nullptr;
  }
  template<class T> void panel_shot(const QString &name)
  {
    if (auto *panel = find_panel<T>())
      show_shot(panel, "panel-" + name, "empty without a matching document state");
    else
      panel_missing("panel-" + name, "not found in the workspace");
  }
  QWidget *tab_page(const QString &name)
  {
    auto *tabs = get<QTabWidget>("layerSettingsTabs");
    for (int i = 0; i < tabs->count(); ++i)
      if (tabs->tabText(i) == name)
        return tabs->widget(i);
    return nullptr;
  }
  static QComboBox *first_visible_combo(QWidget *root)
  {
    if (!root)
      return nullptr;
    for (auto *combo : root->findChildren<QComboBox *>())
      if (combo->isVisibleTo(root) && combo->isEnabled() && combo->width() > 40 && combo->count() > 1)
        return combo;
    return nullptr;
  }
  // One combo in four states at the current inspector width, for the flat-combo check
  // (C-P2-45): <name>-normal, -hover, -focus, -open (the field with its list open) and
  // -open-list (the popup window). Each picture is the combo's own row, so the field is
  // measured at the width the user sees. Hover and focus are set on the widget without
  // moving the pointer.
  void combo_shots(QComboBox *combo, const QString &name)
  {
    if (!combo) {
      panel_missing(name, "no visible combo");
      return;
    }
    QWidget *row = combo->parentWidget() ? combo->parentWidget() : combo;
    w->activateWindow();
    settle(80);
    save_quiet(row, name + "-normal");
    combo->setAttribute(Qt::WA_UnderMouse, true);
    combo->update();
    settle(60);
    save_quiet(row, name + "-hover");
    combo->setAttribute(Qt::WA_UnderMouse, false);
    combo->setFocus(Qt::TabFocusReason);
    combo->update();
    settle(60);
    save_quiet(row, name + "-focus");
    combo->showPopup();
    settle(400);
    save_quiet(row, name + "-open");
    if (QWidget *list = combo->view() ? combo->view()->window() : nullptr; list && list->isVisible())
      save_quiet(list, name + "-open-list");
    else
      panel_missing(name + "-open-list", "popup not visible");
    combo->hidePopup();
    settle(100);
    combo->clearFocus();
    combo->update();
  }
  void panel_tour()
  {
    steps.push_back([this] {
      tab("Properties");
      settle(150);
      // 1. Every section of the paint-mode Properties column unfolded, then folded back.
      std::vector<QToolButton *> opened;
      for (const char *title :
           {"Brush", "Jitter", "Stencil", "Channels", "Alignment", "Alpha", "Material"}) {
        auto *section = w->findChild<QWidget *>(QString("propertySection") + title);
        if (!section) {
          panel_missing(QString("props-all-open:") + title, "section not found");
          continue;
        }
        if (section->isHidden())
          panel_missing(QString("props-all-open:") + title, "section hidden in this mode");
        if (auto *heading = section->findChild<QToolButton *>("propertySectionTitle");
            heading && heading->isChecked()) {
          heading->setChecked(false);
          opened.push_back(heading);
        }
      }
      settle(450);  // the fold animation is 220 ms
      auto *scroll = get<QScrollArea>("propertiesScroll");
      save_quiet("props-all-open", [scroll] { return grab_inner(scroll); });
      // The Follow Path row (label and its 28 px field) at the current inspector width.
      if (auto *follow = w->findChild<QToolButton *>("brushFollowPath");
          follow && follow->parentWidget() && follow->isVisible()) {
        QWidget *line = follow->parentWidget();
        save_quiet(line, "follow-path");
      }
      else
        panel_missing("follow-path", "brushFollowPath is not visible");
      for (auto *heading : opened)
        heading->setChecked(true);
      settle(450);
    });
    steps.push_back([this] {
      tab("Properties");
      panel_shot<LevelsPanel>("levels");
      panel_shot<MaskFillPanel>("maskfill");
      panel_shot<ImportedEffectPanel>("importedeffect");
      panel_shot<MaskGeneratorPanel>("maskgenerator");
      panel_shot<CompareMaskPanel>("comparemask");
      panel_shot<ColorSelectionPanel>("colorselection");
      panel_shot<FilterPanel>("filter");
      panel_shot<AnchorPanel>("anchor");
      panel_shot<FolderPropertiesPanel>("folderproperties");
      panel_shot<ProjectionPanel>("projection");
      panel_shot<StencilPanel>("stencil");
      panel_shot<AlphaPanel>("alpha");
      panel_shot<WarpPanel>("warp");
    });
    steps.push_back([this] {
      hosted_panel_shot<LevelsPanel>("levels");
      hosted_panel_shot<FilterPanel>("filter");
      hosted_panel_shot<CompareMaskPanel>("comparemask");
      hosted_panel_shot<WarpPanel>("warp");
      hosted_panel_shot<MaskGeneratorPanel>("maskgenerator");
    });
    steps.push_back([this] {
      tab("Properties");
      if (auto *fill = find_panel<FillPanel>())
        show_shot(fill, "props-fill", "the fill page is empty without a fill layer");
      else
        panel_missing("props-fill", "FillPanel not found");
      // Layer settings is the layerSettingsTabs widget as the user sees it.
      save_quiet(get<QWidget>("layerSettingsTabs"), "layer-settings");
    });
    steps.push_back([this] {
      tab("Properties");
      settle(150);
      combo_shots(first_visible_combo(get<QScrollArea>("propertiesScroll")->widget()), "combo-properties");
      tab("Texture Sets");
      settle(150);
      combo_shots(first_visible_combo(tab_page("Texture Sets")), "combo-texturesets");
      tab("Layers");
      settle(150);
      combo_shots(first_visible_combo(tab_page("Layers")), "combo-layers");
    });
    // Close-ups for C-P2-52 / C-P3-44: the Divisions spin box, the menu buttons of Layers and
    // Assets, and a disabled combo, each as its row at the current inspector width.
    steps.push_back([this] {
      const auto close_up = [this](QWidget *widget, const QString &name) {
        if (!widget || !widget->isVisible()) {
          panel_missing(name, "control not visible");
          return;
        }
        settle(60);
        save_quiet(widget, name);
      };
      tab("Texture Sets");
      settle(200);
      QWidget *sets = tab_page("Texture Sets");
      auto *divisions = w->findChild<QSpinBox *>("displacementSubdivisionCount");
      close_up(divisions ? divisions->parentWidget() : nullptr, "spin-divisions");
      QComboBox *disabled = nullptr;
      if (sets)
        for (auto *combo : sets->findChildren<QComboBox *>())
          if (!disabled && !combo->isEnabled() && combo->isVisible() && combo->width() > 40)
            disabled = combo;
      close_up(disabled ? disabled->parentWidget() : nullptr, "combo-disabled");
      tab("Layers");
      settle(200);
      auto *paint = w->findChild<QToolButton *>("addPaintLayer");
      close_up(paint ? paint->parentWidget() : nullptr, "menubutton-layers");
      tab("Properties");
      settle(100);
      auto *import_button = w->findChild<QToolButton *>("importResources");
      close_up(import_button ? import_button->parentWidget() : nullptr, "menubutton-assets");
    });
    steps.push_back([this] {
      tab("Texture Sets");
      settle(200);
      if (auto *channels = w->findChild<QScrollArea *>("textureChannelsScroll"))
        save_quiet("channels-rows", [channels] { return grab_inner(channels); });
      else
        panel_missing("channels-rows", "textureChannelsScroll not found");
      // The tab's page grown by what its settings scroll cannot show, so all rows are in it.
      QWidget *page = tab_page("Texture Sets");
      auto *settings = w->findChild<QScrollArea *>("textureSetSettingsScroll");
      if (page && settings && settings->widget()) {
        const QSize old = page->size();
        auto *splitter = qobject_cast<QSplitter *>(page);
        auto *list_panel = w->findChild<QWidget *>("textureSetPanel");
        int need = 0;
        if (QLayout *layout = settings->widget()->layout()) {
          layout->activate();
          need = std::max(layout->hasHeightForWidth() ?
                              layout->totalHeightForWidth(settings->viewport()->width()) :
                              layout->sizeHint().height(),
                          layout->minimumSize().height());
        }
        // The scroll area's own frame and scrollbar chrome around its viewport.
        const int chrome = std::max(0, settings->height() - settings->viewport()->height());
        const int list_height = list_panel ? std::max(list_panel->minimumHeight(), list_panel->height()) : 0;
        const QList<int> old_sizes = splitter ? splitter->sizes() : QList<int>();
        save_quiet("texture-sets-full", [page, splitter, list_height, need, chrome, old, old_sizes] {
          int target = old.height();
          if (splitter && splitter->count() >= 2 && need > 0) {
            // Pane 0 stays at the fitted list height; pane 1 holds all settings content.
            target = list_height + splitter->handleWidth() + need + chrome;
            page->resize(old.width(), std::max(old.height(), target));
            if (page->layout())
              page->layout()->activate();
            QList<int> sizes = splitter->sizes();
            sizes[0] = list_height;
            sizes[1] = need + chrome;
            for (int i = 2; i < sizes.size(); ++i)
              sizes[i] = 0;
            splitter->setSizes(sizes);
            page->resize(old.width(), list_height + splitter->handleWidth() + need + chrome);
          }
          else {
            page->resize(old.width(), old.height() + need);
          }
          if (page->layout())
            page->layout()->activate();
          const QPixmap picture = page->grab();
          page->resize(old);
          if (splitter && !old_sizes.isEmpty())
            splitter->setSizes(old_sizes);
          return picture;
        });
        settle(50);
      }
      else
        panel_missing("texture-sets-full", "Texture Sets page not found");
    });
    steps.push_back([this] {
      tab("Layers");
      settle(200);
      if (QWidget *page = tab_page("Layers"))
        save_quiet(page, "layers-full");
      else
        panel_missing("layers-full", "Layers page not found");
      tab("Properties");
      if (auto *shelf = w->findChild<QWidget *>("assetShelf")) {
        // A hidden or collapsed shelf gets a pane height for the picture only.
        auto *splitter = qobject_cast<QSplitter *>(shelf->parentWidget());
        QList<int> before;
        if (splitter && splitter->indexOf(shelf) >= 0 && shelf->height() < 120) {
          before = splitter->sizes();
          QList<int> sizes = before;
          const int index = splitter->indexOf(shelf);
          sizes[index] = 220;
          splitter->setSizes(sizes);
        }
        show_shot(shelf, "assets-shelf", "the shelf has no size");
        if (!before.isEmpty())
          splitter->setSizes(before);
      }
      else
        panel_missing("assets-shelf", "assetShelf not found");
    });
  }
  void dialog_tour()
  {
    // Let a project that was just created finish opening; Preferences shows
    // its project-only hint then.
    steps.push_back([] {
      QElapsedTimer clock;
      clock.start();
      while (clock.elapsed() < 2000)
        QApplication::processEvents(QEventLoop::AllEvents, 10);
    });
    dialog_set("installningar", [this] { get<QAction>("shelfPreferencesAction")->trigger(); });
    dialog_set("reassign", [this] { get<QAction>("reassignTextureSets")->trigger(); });
    dialog_set("recover", [this] { get<QAction>("recoverProject")->trigger(); });
  }
  void plan()
  {
    if (qEnvironmentVariableIsSet("BTS_UI_TOUR_DIALOGS") ||
        qEnvironmentVariableIsSet("BTS_UI_TOUR_PANELS")) {
      // Only the three dialogs, so an older build can be photographed too.
      open(
          "nytt-projekt-dialogtur",
          [this] {
            w->resize(1440, 932);
            get<QAction>("newProject")->trigger();
          },
          [this](QWidget *d) { get<QLineEdit>("meshPath", d)->setText(mesh); },
          [this](QWidget *d) { get<QPushButton>("createProject", d)->click(); });
      // The workspace first, once the project exists and has rendered with
      // its environment. Project creation is queued behind library loading,
      // which takes much longer on a cold Linux start, so wait for the
      // document itself; the empty steps then wait for fresh frames.
      steps.push_back([this] {
        gate = [this] {
          const auto s = state();
          return s["has_document"].toBool() && !s["texture_loading"].toBool();
        };
      });
      for (int i = 0; i < 4; ++i)
        steps.push_back([] {});
      steps.push_back([this] {
        std::printf("BTS_UI_TOUR_TITLE %s\n", qPrintable(w->windowTitle()));
        std::printf("BTS_UI_TOUR_ENVIRONMENT %s\n",
                    QJsonDocument(state()["environment"].toObject()).toJson(QJsonDocument::Compact).constData());
        save(w, "arbetsyta-dialogtur");
        // The Material rows are below the fold at 1440 x 932; scroll the
        // Properties column to them for a second shot, then back.
        if (auto *section = w->findChild<QWidget *>("propertySectionMaterial")) {
          auto *scroll = get<QScrollArea>("propertiesScroll");
          if (scroll->widget() && section->isVisible())
            scroll->verticalScrollBar()->setValue(
                section->mapTo(scroll->widget(), QPoint(0, 0)).y() - 8);
        }
      });
      steps.push_back([] {});
      steps.push_back([this] {
        save(w, "arbetsyta-material-dialogtur");
        get<QScrollArea>("propertiesScroll")->verticalScrollBar()->setValue(0);
      });
      // BTS_UI_TOUR_PANELS=1 photographs the panels instead of touring the dialogs.
      if (qEnvironmentVariableIsSet("BTS_UI_TOUR_PANELS"))
        panel_tour();
      else
        dialog_tour();
      steps.push_back([this] { finish(); });
      return;
    }
    open(
        "nytt-projekt-1440x932-fysisk",
        [this] {
          w->resize(1440, 932);
          get<QAction>("newProject")->trigger();
        },
        [this](QWidget *d) {
          get<QComboBox>("projectTemplate", d)->setCurrentIndex(0);
          get<QLineEdit>("meshPath", d)->setText(mesh);
          auto *resolution = get<QComboBox>("documentResolution", d);
          resolution->setCurrentIndex(resolution->findData(1024));
          get<QToolButton>("physicalUnitsDisclosure", d)->setChecked(true);
        },
        [this](QWidget *d) { get<QPushButton>("createProject", d)->click(); });
    views("1440");
    time_fold();
    // A menu: paper, a hairline, 10 px corners on a translucent window.
    steps.push_back([this] {
      tab("Layers");
      auto *menu = get<QToolButton>("addLayerMask")->menu();
      menu->popup(w->mapToGlobal(QPoint(w->width() / 2, w->height() / 3)));
      QElapsedTimer clock;
      clock.start();
      while (clock.elapsed() < 300)
        QApplication::processEvents(QEventLoop::AllEvents, 5);
      save(menu, "meny-mask");
      menu->hide();
    });
    // Where a tool rail tooltip lands: beside the rail, not over the next tool.
    steps.push_back([this] {
      auto *rail = get<QWidget>("toolRail");
      QToolButton *paint = nullptr;
      for (auto *button : rail->findChildren<QToolButton *>())
        if (button->toolTip().startsWith("Paint")) {
          paint = button;
          break;
        }
      if (!paint)
        return;
      const QPoint inside(paint->width() / 2, paint->height() / 2);
      QHelpEvent help(QEvent::ToolTip, inside, paint->mapToGlobal(inside));
      QApplication::sendEvent(paint, &help);
      QApplication::processEvents();
      for (auto *top : QApplication::topLevelWidgets())
        if (top->inherits("QTipLabel") && top->isVisible()) {
          const QRect tip = top->geometry();
          const QRect button(paint->mapToGlobal(QPoint(0, 0)), paint->size());
          const int rail_right = rail->mapToGlobal(QPoint(rail->width(), 0)).x();
          motion.append(QJsonObject{{"tooltip", top->property("text").toString()},
                                    {"tip_left", tip.left()},
                                    {"rail_right", rail_right},
                                    {"tip_top", tip.top()},
                                    {"tip_bottom", tip.bottom()},
                                    {"button_top", button.top()},
                                    {"button_bottom", button.bottom()},
                                    {"beside_rail", tip.left() > rail_right}});
          save(top, "verktygstips-paint");
        }
      QToolTip::hideText();
    });
    open("projektinstallningar-1440", [this] { get<QAction>("projectConfiguration")->trigger(); });
    open("bakning-dialog-1440", [this] { get<QAction>("bakeMeshMapsAction")->trigger(); });
    open(
        "bakning-dialog-minsta",
        [this] { get<QAction>("bakeMeshMapsAction")->trigger(); },
        [this, calls = std::make_shared<int>(0)](QWidget *d) {
          get<QToolButton>("bakeHelpDisclosure", d)->setChecked(true);
          d->resize(d->minimumSize());
          if (++*calls != 2)
            return;
          // Once the Details fold has settled, show the end of the form too.
          QElapsedTimer clock;
          clock.start();
          while (clock.elapsed() < 400)
            QApplication::processEvents(QEventLoop::AllEvents, 5);
          if (auto *scroll = d->findChild<QScrollArea *>())
            if (auto *bar = scroll->verticalScrollBar())
              bar->setValue(bar->maximum());
          QApplication::processEvents();
          save(d, "bakning-dialog-minsta-slut");
        });
    steps.push_back([this] { get<QAction>("enterBakingMode")->trigger(); });
    steps.push_back([this] {
      window("bakningslage-1440");
      save(get<QWidget>("bakingDock"), "bakningslage-panel-1440");
      get<QPushButton>("leaveBakingMode")->click();
    });
    open("oppna-1440", [this] { get<QAction>("openProject")->trigger(); });
    // The list mode with every file shown, so long names are on screen.
    open(
        "oppna-lista-1440",
        [this] { get<QAction>("openProject")->trigger(); },
        [this](QWidget *d) {
          if (auto *files = qobject_cast<QFileDialog *>(d))
            files->setNameFilter("All files (*)");
          get<QToolButton>("fileBrowserMode1", d)->click();
        },
        [this](QWidget *d) {
          get<QToolButton>("fileBrowserMode0", d)->click();
          qobject_cast<QDialog *>(d)->reject();
        });
    open("spara-som-1440", [this] { get<QAction>("saveProjectAs")->trigger(); });
    open("exportera-1440", [this] { get<QAction>("exportTextures")->trigger(); });
    dialog_tour();
    steps.push_back([this] { w->resize(1000, 712); });
    views("1000x712");
    steps.push_back([this] {
      auto *more = get<QToolButton>("contextToolbarMore");
      if (!more->isVisible())
        return;
      more->click();
    });
    steps.push_back([this] {
      window("overflodesmeny-1000x712");
      for (auto *top : QApplication::topLevelWidgets())
        if (top != w && top->isVisible() && top->windowFlags().testFlag(Qt::Popup)) {
          save(top, "overflodesmeny-popover-1000x712");
          top->close();
        }
    });
    steps.push_back([this] { get<QAction>("enterBakingMode")->trigger(); });
    steps.push_back([this] {
      window("bakningslage-1000x712");
      get<QPushButton>("leaveBakingMode")->click();
    });
    open(
        "nytt-projekt-1000x712-fysisk",
        [this] { get<QAction>("newProject")->trigger(); },
        [this](QWidget *d) {
          get<QToolButton>("physicalUnitsDisclosure", d)->setChecked(true);
          if (auto *scroll = d->findChild<QScrollArea *>("newProjectScroll"))
            scroll->ensureWidgetVisible(get<QWidget>("physicalUnitsDetails", d));
        });
    // File > Close back to the empty state (the unsaved prompt is answered by
    // the message box watcher).
    steps.push_back([this] {
      // Let the New project window finish fading out first.
      QElapsedTimer clock;
      clock.start();
      while (QApplication::activeModalWidget() && clock.elapsed() < 2000)
        QApplication::processEvents(QEventLoop::AllEvents, 10);
      if (auto *modal = QApplication::activeModalWidget())
        std::printf("BTS_UI_TOUR_MODAL %s\n", modal->metaObject()->className());
      get<QAction>("closeProject")->trigger();
    });
    steps.push_back([this] { window("tomt-lage-1000x712"); });
    steps.push_back([this] { finish(); });
  }
  void finish()
  {
    timer.stop();
    watch.stop();
    QFile file(output + "/ui-tour.json");
    if (!file.open(QIODevice::WriteOnly))
      qFatal("UI tour cannot write its proof");
    file.write(QJsonDocument(QJsonObject{{"captures", captures},
                                         {"motion", motion},
                                         {"reduce_motion", theme::reduce_motion()}})
                   .toJson());
    file.close();
    QTimer::singleShot(100, qApp, &QCoreApplication::quit);
  }
  // Qt never re-enters a timer from its own handler, and a modal dialog runs
  // inside a step, so the dialog is watched from a second timer.
  void watch_dialog()
  {
    if (expect) {
      auto *d = dialog();
      if (!d) {
        if (++waited > 100) {  // 10 s: the window never appeared; note it and go on
          std::printf("BTS_UI_TOUR_MISSING %s\n", qPrintable(expect->name));
          std::fflush(stdout);
          captures.append(QJsonObject{{"name", expect->name}, {"missing", true}});
          expect.reset();
        }
        return;
      }
      waited = 0;
      if (expect->phase == 0) {
        if (expect->setup)
          expect->setup(d);
        expect->phase = 1;
        return;
      }
      if (expect->phase < 4) {  // let fades and layouts settle
        // Again once the window has sized itself, so a resize in setup sticks.
        if (++expect->phase == 3 && expect->setup)
          expect->setup(d);
        return;
      }
      auto current = *expect;
      expect.reset();
      save(d, current.name);
      current.close(d);
    }
  }
  void tick()
  {
    if (++ticks > 2500)
      qFatal("UI tour timeout at step %d", int(next));
    if (expect || in_step || next >= steps.size())
      return;
    const auto data = state();
    if (next > 0 && (data["composite_pending"].toBool() || data["render_frames"].toInt() < frame))
      return;
    if (gate) {
      if (!gate())
        return;
      gate = nullptr;
    }
    in_step = true;
    std::printf("BTS_UI_TOUR step=%d\n", int(next));
    std::fflush(stdout);
    steps[next++]();
    in_step = false;
    frame = state()["render_frames"].toInt() + 2;
  }

 public:
  UiTourDemo(QWidget *window,
             QWidget *viewport,
             QString directory,
             QString source,
             std::function<QJsonObject()> snapshot)
      : QObject(window),
        w(window),
        v(viewport),
        output(std::move(directory)),
        mesh(std::move(source)),
        state(std::move(snapshot))
  {
    plan();
    connect(&timer, &QTimer::timeout, this, [this] { tick(); });
    timer.start(100);
    connect(&watch, &QTimer::timeout, this, [this] { watch_dialog(); });
    watch.start(100);
    connect(&boxes, &QTimer::timeout, this, [] {
      for (auto *widget : QApplication::topLevelWidgets())
        if (auto *box = qobject_cast<QMessageBox *>(widget); box && box->isVisible()) {
          if (auto *discard = box->button(QMessageBox::Discard))
            discard->click();
          else if (auto *no = box->button(QMessageBox::No))
            no->click();
          else
            box->reject();
        }
    });
    boxes.start(40);
  }
};
}  // namespace bts
