// SPDX-License-Identifier: GPL-3.0-or-later
#include "Theme.hh"
#include "TextureSetListFit.hh"
#include "PropertyGrid.hh"
#include "LayersBar.hh"
#include "LayerRowLayout.hh"
#include "MaskGeneratorPanel.hh"
#include "StencilPanel.hh"
#include "ProjectionPanel.hh"
#include "AlphaPanel.hh"
#include "MeshMapsPanel.hh"
#include "DisplacementPanel.hh"
#include "SettingsColumns.hh"
#include <QSplitter>
#include "SliderHitArea.hh"
#include "FillGradient.hh"
#include "LevelsRampEditor.hh"
#include "CompareRampEditor.hh"
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFormLayout>
#include <QFrame>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QScreen>
#include <QWindow>
#include <QStyle>
#include <QImage>
#include <QPropertyAnimation>
#include <QTextStream>
#include <QTimer>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QAbstractItemView>
#include <QDialog>
#include <QEvent>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTreeWidget>
#include <QRadioButton>
#include <QToolButton>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QActionGroup>
#include <QStyleOptionButton>
#include <QPainter>
#include <QStyleOptionMenuItem>
#include <cassert>
#include <cstdio>
static void dropdown_pixels(QApplication &app)
{
  for (int delegate = 0; delegate < 3; ++delegate)
    for (bool rtl : {false, true}) {
      QDialog dialog;
      dialog.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
      QGridLayout layout(&dialog);
      QComboBox combo;
      if (delegate == 1)
        combo.setEditable(true);
      if (delegate == 2)
        combo.setView(new QListView);
      combo.addItems({"128", "256", "512", "1024", "2048", "4096", "8192"});
      layout.addWidget(&combo);
      dialog.resize(320, 100);
      dialog.show();
      app.processEvents();
      combo.showPopup();
      app.processEvents();
      const auto image = combo.view()->viewport()->grab().toImage();
      const auto screenshot = qEnvironmentVariable("BTS_DROPDOWN_SCREENSHOT");
      if (!screenshot.isEmpty() && delegate == 0 && !rtl)
        assert(combo.view()->window()->grab().save(screenshot));
      for (int row = 0; row < combo.count(); ++row) {
        const auto rect =
            combo.view()->visualRect(combo.model()->index(row, 0)).intersected(image.rect());
        int text = 0, inner = 0;
        for (int y = rect.top(); y <= rect.bottom(); ++y)
          for (int x = rect.left(); x <= rect.right(); ++x) {
            const auto color = image.pixelColor(x, y);
            text += color.red() > 140 && color.green() > 140 && color.blue() > 140;
            inner += color == QColor(bts::theme::OptionInner);
          }
        qInfo("Dropdown delegate=%d rtl=%d row=%d: text=%d indicatorFill=%d",
              delegate,
              rtl,
              row,
              text,
              inner);
        assert(text > 10);
        // The list now has the Input fill of a flat field (C-P2-45), the colour the indicator
        // fill used to be told apart by, so the count only means something if they differ.
        if (QColor(bts::theme::OptionInner) != QColor(bts::theme::Input))
          assert(inner < 20);
      }
      combo.hidePopup();
    }
}
static void indicator_pixels(QApplication &app)
{
  for (auto primitive : {QStyle::PE_IndicatorCheckBox,
                         QStyle::PE_IndicatorItemViewItemCheck,
                         QStyle::PE_IndicatorRadioButton})
    for (bool enabled : {false, true})
      for (bool checked : {false, true})
        for (bool hover : {false, true}) {
          QImage image(20, 20, QImage::Format_ARGB32);
          image.fill(QColor(bts::theme::Surface));
          QPainter painter(&image);
          QStyleOptionButton option;
          option.rect = {2, 2, 16, 16};
          option.state = (enabled ? QStyle::State_Enabled : QStyle::State_None) |
                         (checked ? QStyle::State_On : QStyle::State_Off) |
                         (hover ? QStyle::State_MouseOver : QStyle::State_None);
          app.style()->drawPrimitive(primitive, &option, &painter);
          painter.end();
          int changed = 0, accent = 0;
          for (int y = 3; y < 17; ++y)
            for (int x = 3; x < 17; ++x) {
              const auto c = image.pixelColor(x, y);
              changed += c != QColor(bts::theme::Surface);
              if (x >= 6 && x < 14 && y >= 6 && y < 14)
                accent += c.green() > c.red() + 20 && c.blue() > c.red() + 10;
            }
          assert(changed > 50);
          assert(checked ? accent >= 3 : accent == 0);
        }
  for (bool checked : {false, true}) {
    QImage image(160, 26, QImage::Format_ARGB32);
    image.fill(QColor(bts::theme::Menu));
    QPainter painter(&image);
    QStyleOptionMenuItem option;
    option.rect = image.rect();
    option.state = QStyle::State_Enabled;
    option.menuItemType = QStyleOptionMenuItem::Normal;
    option.checkType = QStyleOptionMenuItem::NonExclusive;
    option.checked = checked;
    option.text = "Menu choice";
    option.maxIconWidth = 16;
    app.style()->drawControl(QStyle::CE_MenuItem, &option, &painter);
    painter.end();
    int gray = 0, accent = 0;
    for (int y = 6; y < 19; ++y)
      for (int x = 8; x < 22; ++x) {
        const auto c = image.pixelColor(x, y);
        gray += c == QColor(bts::theme::OptionInner);
        accent += c.green() > c.red() + 20 && c.blue() > c.red() + 10;
      }
    assert(gray > 20);
    assert(checked ? accent > 3 : accent == 0);
  }
}
static void indicator_gallery(QApplication &app)
{
  QDialog gallery;
  gallery.setWindowTitle("Turquoise Dark · Checkbox states");
  auto *layout = new QGridLayout(&gallery);
  const QStringList states{
      "Off", "On", "Mixed", "Disabled off", "Disabled on", "Hover off", "Hover on"};
  for (int column = 0; column < states.size(); ++column) {
    layout->addWidget(new QLabel(states[column], &gallery), 0, column);
    auto *check = new QCheckBox("Checkbox", &gallery);
    check->setCheckState(column == 2                               ? Qt::PartiallyChecked :
                         column == 1 || column == 4 || column == 6 ? Qt::Checked :
                                                                     Qt::Unchecked);
    check->setEnabled(column != 3 && column != 4);
    check->setAttribute(Qt::WA_UnderMouse, column >= 5);
    layout->addWidget(check, 1, column);
    auto *radio = new QRadioButton("Radio", &gallery);
    radio->setAutoExclusive(false);
    radio->setChecked(column == 1 || column == 4 || column == 6);
    radio->setEnabled(check->isEnabled());
    radio->setAttribute(Qt::WA_UnderMouse, column >= 5);
    layout->addWidget(radio, 2, column);
    auto *toggle = new QToolButton(&gallery);
    toggle->setText("Toggle");
    toggle->setCheckable(true);
    toggle->setChecked(radio->isChecked());
    toggle->setEnabled(check->isEnabled());
    toggle->setAttribute(Qt::WA_UnderMouse, column >= 5);
    layout->addWidget(toggle, 3, column);
    auto *channel = new QCheckBox("Channel", &gallery);
    channel->setProperty("fillChannelToggle", true);
    channel->setChecked(radio->isChecked());
    channel->setEnabled(check->isEnabled());
    layout->addWidget(channel, 4, column);
  }
  auto *tree = new QTreeWidget(&gallery);
  tree->setHeaderLabel("Tree / outliner");
  auto *list = new QListWidget(&gallery);
  auto *menu = new QMenu(&gallery);
  menu->setWindowFlags(Qt::Widget);
  auto *radios = new QActionGroup(menu);
  for (int row = 0; row < 5; ++row) {
    auto *item = new QTreeWidgetItem(tree, {states[row]});
    item->setCheckState(0,
                        row == 2             ? Qt::PartiallyChecked :
                        row == 1 || row == 4 ? Qt::Checked :
                                               Qt::Unchecked);
    item->setDisabled(row >= 3);
    auto *entry = new QListWidgetItem(states[row], list);
    entry->setCheckState(item->checkState(0));
    if (row >= 3)
      entry->setFlags(entry->flags() & ~Qt::ItemIsEnabled);
    auto *action = menu->addAction("Menu " + states[row]);
    action->setCheckable(true);
    action->setChecked(row == 1 || row == 4);
    action->setEnabled(row < 3);
  }
  for (bool checked : {false, true}) {
    auto *action = menu->addAction(checked ? "Exclusive on" : "Exclusive off");
    action->setCheckable(true);
    radios->addAction(action);
    action->setChecked(checked);
  }
  layout->addWidget(tree, 5, 0, 1, 3);
  layout->addWidget(list, 5, 3, 1, 2);
  layout->addWidget(menu, 5, 5, 1, 2);
  auto *group = new QGroupBox("Checkable group", &gallery);
  group->setCheckable(true);
  layout->addWidget(group, 6, 0, 1, 3);
  gallery.resize(1120, 440);
  gallery.show();
  menu->show();
  app.processEvents();
  const auto menu_image = menu->grab().toImage();
  for (auto *action : menu->actions())
    if (action->isCheckable()) {
      const auto area = menu->actionGeometry(action);
      int box = 0;
      for (int y = area.center().y() - 5; y <= area.center().y() + 5; ++y)
        for (int x = 8; x < 22; ++x) {
          const auto color = menu_image.pixelColor(x, y);
          box += color == QColor(bts::theme::OptionInner) || color == QColor(bts::theme::Raised);
        }
      assert(box > 12);  // Actual styled QMenu, including unchecked/exclusive/disabled rows.
    }
  const auto screenshot = qEnvironmentVariable("BTS_CHECKBOX_SCREENSHOT");
  if (!screenshot.isEmpty())
    assert(gallery.grab().save(screenshot));
}
// theme::grid::responsive(): today's constants at the minimum, a 4 px grid
// everywhere, never backwards, capped, and the button column fits.
static void responsive_metrics()
{
  namespace g = bts::theme::grid;
  const auto minimum = g::responsive(g::kMinPanelWidth);
  assert(minimum.label_left == 12 && minimum.label_width == 84 && minimum.field_left == 100 &&
         minimum.field_width == 148 && minimum.button_left == 252 && minimum.line_right == 280 &&
         minimum.content_width == g::kContentWidth && minimum.padding == 0);
  // Narrower than the minimum is the minimum.
  assert(g::responsive(200).field_width == 148 && g::responsive(0).label_left == 12);
  g::Responsive before = minimum;
  for (int width = g::kMinPanelWidth; width <= 1400; ++width) {
    const auto m = g::responsive(width);
    for (int value : {m.padding, m.label_left, m.label_width, m.field_left, m.field_width,
                      m.button_left, m.line_right, m.content_width})
      assert(value % g::kGrid == 0);
    assert(m.padding >= before.padding && m.label_left >= before.label_left &&
           m.label_width >= before.label_width && m.field_left >= before.field_left &&
           m.field_width >= before.field_width && m.line_right >= before.line_right);
    assert(m.padding <= g::kPaddingMax && m.field_width <= g::kFieldMax);
    assert(m.line_right >= m.field_left + m.field_width + g::kButtonGap + g::kButtonSize);
    assert(m.trailing >= 0 && m.line_right + m.trailing == width);
    before = m;
  }
  // Padding grows 4 px per 32 px, and stops at the cap.
  assert(g::responsive(g::kMinPanelWidth + 31).padding == 0);
  assert(g::responsive(g::kMinPanelWidth + 32).padding == 4);
  assert(g::responsive(g::kMinPanelWidth + 96).padding == g::kPaddingMax);
  assert(g::responsive(g::kMinPanelWidth + 128).padding == g::kPaddingMax);
  // The cap is +12: label_left runs 12, 16, 20, 24 and no further.
  assert(g::kPaddingMax == 12 && g::responsive(2000).padding == 12);
  // Past the field's maximum the spare width is split between the two sides (C-P3-31):
  // nothing moves while the field still grows (592 and below), and at 720 the left
  // clearance and the right clearance are within 8 px of each other (they were 24 and 80).
  for (int width = g::kMinPanelWidth; width <= 1400; ++width) {
    const auto m = g::responsive(width);
    assert(m.label_left == g::kLabelLeft + m.padding + m.shift && m.shift % g::kGrid == 0);
    if (width <= 592)
      assert(m.shift == 0 && "columns up to 592 px stay where they are");
    if (m.shift > 0) {
      assert(m.field_width == g::kFieldMax);
      assert(m.trailing - m.label_left >= 0 && m.trailing - m.label_left <= 16);
    }
  }
  assert(g::responsive(720).shift > 0 && g::responsive(720).field_width == 480);
  assert(std::abs(g::responsive(720).label_left - (g::responsive(720).trailing - 4)) <= 8);
  assert(g::responsive(g::kMinPanelWidth + 64).label_left == 20);
  assert(g::responsive(2000).padding == g::kPaddingMax);
  assert(g::responsive(2000).label_width == g::kLabelWidth + g::kLabelGrowMax);
  assert(g::responsive(2000).field_width == g::kFieldMax && g::kFieldMax == 480);
  // Symmetric padding: while the field has not reached its maximum, the right
  // clearance is the left padding plus the scrollbar room (label_left + 4), give
  // or take the 0-3 px that make no 4 px step and the 4 px a padding step holds.
  for (int width = g::kMinPanelWidth; width <= 1400; ++width) {
    const auto m = g::responsive(width);
    const int symmetric = m.label_left + 4;
    if (m.field_width < g::kFieldMax)
      assert(m.trailing >= symmetric - 4 && m.trailing <= symmetric + 3);
    else
      assert(m.trailing >= symmetric - 4);
  }
  assert(g::responsive(g::kMinPanelWidth).trailing == 16);
  // The field never shrinks, and while it grows it never sits still for more than
  // 11 px (a padding step holds it for 8 px, the 4 px step quantum adds 3). The
  // check stops where the field reaches kFieldMax; past that it rightly sits still.
  int still = 0;
  for (int width = g::kMinPanelWidth + 1; width <= 1400; ++width) {
    if (g::responsive(width - 1).field_width >= g::kFieldMax) break;
    const int grown = g::responsive(width).field_width - g::responsive(width - 1).field_width;
    assert(grown >= 0);
    still = grown == 0 ? still + 1 : 0;
    assert(still <= 11);
  }
  // A wide label widens the label column for every row.
  assert(g::responsive(g::kMinPanelWidth, 100).field_left == 12 + 100 + 4);
  // Below the minimum the grid does not move (nothing new clips between the
  // splitter's 280 px and 296 px).
  for (int width = 0; width < g::kMinPanelWidth; ++width)
    assert(g::responsive(width).line_right == g::responsive(g::kMinPanelWidth).line_right);
  for (int width : {296, 360, 444, 592, 720})
    std::printf("responsive %d: pad %d label_left %d label %d field_left %d field %d trailing %d\n",
                width, g::responsive(width).padding, g::responsive(width).label_left,
                g::responsive(width).label_width, g::responsive(width).field_left,
                g::responsive(width).field_width, g::responsive(width).trailing);
}

// Two Properties-like rows in a scroll area under PropertyGrid: at 296 px the
// columns are today's, at 592 px the field and the padding have grown, and the
// label edge and the field edge are one line down both rows.
static void responsive_rows(QApplication &app)
{
  namespace g = bts::theme::grid;
  QScrollArea scroll;
  scroll.setFrameShape(QFrame::NoFrame);
  scroll.setWidgetResizable(true);
  scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scroll.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *panel = new QWidget;
  auto *column = new QVBoxLayout(panel);
  column->setContentsMargins(8, 8, bts::theme::OverlayScrollPx, 8);
  column->setSpacing(g::kRowGap);
  QSpinBox *fields[2];
  QLabel *labels[2];
  for (int i = 0; i < 2; ++i) {
    auto *line = new QWidget(panel);
    auto *layout = new QHBoxLayout(line);
    layout->setContentsMargins(g::kRowInset, 0, 0, 0);
    layout->setSpacing(g::kButtonGap);
    labels[i] = new QLabel(i ? "Spacing" : "Size", line);
    labels[i]->setFixedWidth(g::kLabelWidth);
    fields[i] = new QSpinBox(line);
    fields[i]->setFixedWidth(g::kFieldWidth);
    layout->addWidget(labels[i]);
    layout->addWidget(fields[i]);
    layout->addStretch(1);
    line->setProperty("propertyGrid", true);
    column->addWidget(line);
  }
  // A whole panel with its own layout (LevelsPanel and the like), marked so it
  // follows the content block.
  auto *hosted = new QWidget(panel);
  auto *hosted_layout = new QVBoxLayout(hosted);
  hosted_layout->setContentsMargins(0, 0, 0, 0);
  auto *hosted_field = new QSpinBox(hosted);
  hosted_layout->addWidget(hosted_field);
  bts::PropertyGrid::mark_panel(hosted);
  column->addWidget(hosted);
  column->addStretch(1);
  scroll.setWidget(panel);
  bts::PropertyGrid grid(&scroll, panel);
  const auto place = [&](QWidget *widget) { return widget->mapTo(panel, QPoint(0, 0)).x(); };
  scroll.resize(g::kMinPanelWidth, 300);
  scroll.show();
  app.processEvents();
  assert(scroll.viewport()->width() == g::kMinPanelWidth);
  assert(place(labels[0]) == 12 && place(fields[0]) == 100 && fields[0]->width() == 148);
  assert(place(hosted_field) == 12 && place(hosted_field) + hosted_field->width() == 280);
  const int narrow_field = fields[0]->width();
  const int narrow_label = place(labels[0]);
  scroll.resize(592, 300);
  app.processEvents();
  const auto wide = g::responsive(scroll.viewport()->width());
  assert(scroll.viewport()->width() == 592 && wide.padding > 0);
  assert(fields[0]->width() == wide.field_width && fields[0]->width() > narrow_field);
  assert(place(labels[0]) == wide.label_left && place(labels[0]) > narrow_label);
  assert(place(fields[0]) == wide.field_left);
  assert(place(hosted_field) == wide.label_left &&
         place(hosted_field) + hosted_field->width() == wide.line_right);
  for (int i = 1; i < 2; ++i) {
    assert(place(labels[i]) == place(labels[0]));
    assert(place(fields[i]) == place(fields[0]) && fields[i]->width() == fields[0]->width());
  }
  // And back: the grid returns to the minimum, nothing stays stretched.
  scroll.resize(g::kMinPanelWidth, 300);
  app.processEvents();
  assert(place(labels[1]) == 12 && place(fields[1]) == 100 && fields[1]->width() == 148);
}

// A marked panel with wrapping rows gets the width its parent measured its height at, so the
// height it is given always covers its rows. A maximum width on the panel made the column
// measure heightForWidth at the full column width and lay the panel out narrower; rows that
// wrap only at the narrower width then overlapped (Warp at 296 px).
static void hosted_panel_height_for_width(QApplication &app)
{
  namespace g = bts::theme::grid;
  for (const int field_min : {200, 216, 232, 248, 264}) {
    QScrollArea scroll;
    scroll.setFrameShape(QFrame::NoFrame);
    scroll.setWidgetResizable(true);
    scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *panel = new QWidget;
    auto *column = new QVBoxLayout(panel);
    column->setContentsMargins(8, 8, bts::theme::OverlayScrollPx, 8);
    auto *hosted = new QWidget(panel);
    hosted->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto *form = new QFormLayout(hosted);
    form->setContentsMargins(0, 0, 0, 0);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    for (int i = 0; i < 4; ++i) {
      auto *field = new QSpinBox(hosted);
      field->setMinimumWidth(field_min);
      form->addRow(new QLabel("Row", hosted), field);
    }
    bts::PropertyGrid::mark_panel(hosted);
    column->addWidget(hosted);
    column->addStretch(1);
    scroll.setWidget(panel);
    bts::PropertyGrid grid(&scroll, panel);
    scroll.show();
    for (int width = g::kMinPanelWidth - 12; width <= g::kMinPanelWidth + 140; ++width) {
      scroll.resize(width, 600);
      app.processEvents();
      const int needed = hosted->layout()->minimumHeightForWidth(hosted->width());
      assert(hosted->height() >= needed && "hosted panel is tall enough for its wrapped rows");
      assert(hosted->width() == panel->width() - 8 - bts::theme::OverlayScrollPx -
                                    2 * g::responsive(scroll.viewport()->width()).padding &&
             "hosted panel gets the whole column width");
    }
  }
}

// SidePadding: a container keeps its own margins at the minimum width and gains
// the grid padding on both sides when the pane is wider; a right-aligned control
// follows the padded edge.
static void side_padding_rows(QApplication &app)
{
  namespace g = bts::theme::grid;
  QWidget pane;
  auto *outer = new QVBoxLayout(&pane);
  outer->setContentsMargins(0, 0, 0, 0);
  auto *box = new QWidget(&pane);
  auto *layout = new QHBoxLayout(box);
  layout->setContentsMargins(14, 0, 14, 0);
  auto *right = new QPushButton("x", box);
  right->setFixedWidth(40);
  layout->addStretch(1);
  layout->addWidget(right);
  outer->addWidget(box);
  bts::SidePadding padding(&pane);
  padding.add(layout);
  pane.resize(g::kMinPanelWidth, 100);
  pane.show();
  app.processEvents();
  assert(layout->contentsMargins().left() == 14 && layout->contentsMargins().right() == 14);
  assert(right->mapTo(&pane, QPoint(0, 0)).x() + right->width() == g::kMinPanelWidth - 14);
  pane.resize(592, 100);
  app.processEvents();
  const int pad = g::responsive(592).padding;
  assert(pad == g::kPaddingMax);
  assert(layout->contentsMargins().left() == 14 + pad && layout->contentsMargins().right() == 14 + pad);
  assert(layout->contentsMargins().left() == 26);
  assert(right->mapTo(&pane, QPoint(0, 0)).x() + right->width() == 592 - 26);
  pane.resize(g::kMinPanelWidth, 100);
  app.processEvents();
  assert(layout->contentsMargins().left() == 14 && layout->contentsMargins().right() == 14);
}

// Layers rows: the selection bar spans the list, the content sits on the column.
// The list's viewport is 9 px in from the pane (8 px margin, 1 px frame). From
// the minimum width on, the eye moves with label_left and the blend / opacity block
// with line_right, by exactly the amount the columns move; at 296 nothing moves.
static void layer_row_columns()
{
  namespace g = bts::theme::grid;
  constexpr int list_x = 9;
  const auto place = [&](int pane) {
    bts::layer_row_inset() = bts::layer_row_insets(pane);
    const QRect row(0, 0, pane - 2 * list_x, 44);
    return std::pair{list_x + bts::layer_eye_rect(row).left(),
                     list_x + bts::layer_controls_rect(row).right()};
  };
  assert(bts::layer_row_insets(g::kMinPanelWidth).left == 0 &&
         bts::layer_row_insets(g::kMinPanelWidth).right == 0);
  const auto base = place(g::kMinPanelWidth);
  for (int pane : {296, 328, 360, 444, 592, 720}) {
    const auto m = g::responsive(pane);
    const auto at = place(pane);
    assert(at.first - base.first == m.label_left - g::kLabelLeft);
    assert(at.second - base.second == m.line_right - g::responsive(g::kMinPanelWidth).line_right);
    std::printf("layer row %d: eye %d controls right %d (label_left %d line_right %d)\n", pane,
                at.first, at.second, m.label_left, m.line_right);
  }
  bts::layer_row_inset() = {};
}

// Popups open through one fade (PopoverPolish): opacity 0 on the first sample,
// rising without a step back to 1 inside ~110 ms, the popup's geometry the same
// in every sample, Qt's own effects off, one animation object, and the same
// ramp again after a rapid open-close-open. BTS_POPOVER_FRAMES_DIR=<dir> writes
// each sample as a PNG (the popup over the surface colour at its opacity) and
// popover.csv with (t_ms, opacity, x, y, w, h).
struct PopoverSample {
  qint64 t_ms;
  double opacity;
  QRect geometry;
};
static void wait_ms(int ms)
{
  QEventLoop loop;
  QTimer::singleShot(ms, &loop, &QEventLoop::quit);
  loop.exec();
}
// BTS_POPOVER_TRACE=1 prints every Move, Resize, Show, ShowToParent and Polish
// the popup gets, with its geometry and a monotonic time in microseconds (the
// same clock as the "polish" lines from PopoverPolish), plus the
// geometry of the combo's popup container once showPopup() returns.
class PopupTrace final : public QObject {
 public:
  PopupTrace(QWidget *popup, const QElapsedTimer &clock, const char *tag)
      : QObject(popup), popup_(popup), clock_(clock), tag_(tag)
  {
    popup->installEventFilter(this);
  }
  bool eventFilter(QObject *object, QEvent *event) override
  {
    const char *name = nullptr;
    switch (event->type()) {
      case QEvent::Move: name = "Move"; break;
      case QEvent::Resize: name = "Resize"; break;
      case QEvent::Show: name = "Show"; break;
      case QEvent::ShowToParent: name = "ShowToParent"; break;
      case QEvent::Polish: name = "Polish"; break;
      default: break;
    }
    if (name && object == popup_) {
      const QRect g = popup_->geometry();
      const long long us = std::chrono::duration_cast<std::chrono::microseconds>(
                               std::chrono::steady_clock::now().time_since_epoch())
                               .count();
      std::fprintf(stderr, "trace %s %lldus %s geometry x=%d y=%d w=%d h=%d\n", tag_, us, name,
                   g.x(), g.y(), g.width(), g.height());
      if (event->type() == QEvent::Move) {
        const QRect f = popup_->frameGeometry();
        const QWindow *w = popup_->windowHandle();
        const QRect wg = w ? w->geometry() : QRect();
        const QMargins m = w ? w->frameMargins() : QMargins();
        std::fprintf(stderr,
                     "trace %s   Move pos=%d,%d frame=%d,%d %dx%d window=%d,%d %dx%d "
                     "margins l=%d t=%d r=%d b=%d\n",
                     tag_, popup_->pos().x(), popup_->pos().y(), f.x(), f.y(), f.width(),
                     f.height(), wg.x(), wg.y(), wg.width(), wg.height(), m.left(), m.top(),
                     m.right(), m.bottom());
      }
    }
    return false;
  }

 private:
  QWidget *popup_;
  const QElapsedTimer &clock_;
  const char *tag_;
};
static bool popover_trace()
{
  return qEnvironmentVariableIntValue("BTS_POPOVER_TRACE") != 0;
}
static std::vector<PopoverSample> sample_popup(QComboBox &combo, int span_ms, const char *tag)
{
  // Only memory writes while sampling: grabbing or saving here would block the
  // event loop and delay both the samples and the fade's own timer.
  std::vector<PopoverSample> samples;
  samples.reserve(span_ms + 16);
  QElapsedTimer clock;
  clock.start();
  QWidget *popup = combo.view()->window();
  std::unique_ptr<PopupTrace> trace;
  if (popover_trace())
    trace = std::make_unique<PopupTrace>(popup, clock, tag);
  combo.showPopup();
  if (trace) {
    const QRect g = popup->geometry();
    std::fprintf(stderr, "trace %s +%lldms showPopup returned: frame x=%d y=%d w=%d h=%d\n", tag,
                 (long long)clock.elapsed(), g.x(), g.y(), g.width(), g.height());
    if (const QScreen *screen = popup->screen()) {
      const QRect a = screen->availableGeometry();
      std::fprintf(stderr, "trace %s screen available x=%d y=%d w=%d h=%d\n", tag, a.x(), a.y(),
                   a.width(), a.height());
    }
  }
  const auto take = [&] {
    samples.push_back({clock.elapsed(), popup->windowOpacity(), popup->geometry()});
  };
  take();
  QTimer timer;
  QEventLoop loop;
  QObject::connect(&timer, &QTimer::timeout, [&] {
    take();
    if (clock.elapsed() >= span_ms)
      loop.quit();
  });
  timer.setTimerType(Qt::PreciseTimer);
  timer.start(8);
  loop.exec();
  return samples;
}
static void write_frames(QComboBox &combo, const std::vector<PopoverSample> &samples,
                         const QString &dir, const QString &tag, QTextStream &csv)
{
  QWidget *popup = combo.view()->window();
  const QPixmap shot = popup->grab();
  for (size_t i = 0; i < samples.size(); ++i) {
    const auto &sample = samples[i];
    QImage frame(popup->size(), QImage::Format_ARGB32_Premultiplied);
    frame.fill(QColor(bts::theme::Surface));
    QPainter painter(&frame);
    painter.setOpacity(sample.opacity);
    painter.drawPixmap(0, 0, shot);
    painter.end();
    frame.save(QDir(dir).filePath(QString("%1_%2.png").arg(tag).arg(i, 3, 10, QChar('0'))));
    csv << tag << ',' << sample.t_ms << ',' << sample.opacity << ',' << sample.geometry.x() << ','
        << sample.geometry.y() << ',' << sample.geometry.width() << ','
        << sample.geometry.height() << '\n';
  }
  csv.flush();
}
static qint64 check_ramp(const std::vector<PopoverSample> &samples, const char *tag,
                         QRect *visible_geometry = nullptr)
{
  assert(samples.size() > 10);
  assert(samples.front().opacity == 0.0);
  // Qt may still settle the popup (scrollTo, scroller arrows, screen clamping)
  // while it is invisible at opacity 0, so geometry must be stable only from
  // the first sample the user can see.
  const QRect *visible = nullptr;
  qint64 start = -1;
  qint64 reached = -1;
  for (size_t i = 0; i < samples.size(); ++i) {
    if (i > 0)
      assert(samples[i].opacity >= samples[i - 1].opacity);
    if (!visible && samples[i].opacity > 0.0) {
      visible = &samples[i].geometry;
      start = samples[i].t_ms;
    }
    assert(!visible || samples[i].geometry == *visible);
    if (reached < 0 && samples[i].opacity >= 1.0)
      reached = samples[i].t_ms;
  }
  assert(samples.back().opacity == 1.0);
  assert(start >= 0 && reached >= start);
  printf("popover %s: start=%lld ms ramp=%lld ms\n", tag, (long long)start,
         (long long)(reached - start));
  assert(start <= 60);
  assert(reached - start <= 150);
  if (visible_geometry)
    *visible_geometry = *visible;
  return reached - start;
}
struct PopoverOpens {
  QRect first_geometry;
  QRect second_geometry;
  qint64 first_ramp;
  qint64 second_ramp;
};
static PopoverOpens sample_two_opens(QApplication &app, QComboBox &combo, const QString &dir,
                                     const QString &first_tag, const QString &second_tag,
                                     QTextStream &csv)
{
  PopoverOpens result;
  const auto first = sample_popup(combo, 260, qPrintable(first_tag));
  QWidget *popup = combo.view()->window();
  if (!dir.isEmpty())
    write_frames(combo, first, dir, first_tag, csv);
  result.first_ramp = check_ramp(first, qPrintable(first_tag), &result.first_geometry);
  assert(popup->findChildren<QPropertyAnimation *>(QString(), Qt::FindDirectChildrenOnly).size() ==
         1);
  assert(popup->findChild<QPropertyAnimation *>("popoverFade", Qt::FindDirectChildrenOnly));
  // Open, close, open at 20 ms: each open starts from 0, never from where the
  // last one stopped, and the close leaves the window at 0 for the next mapping.
  combo.hidePopup();
  app.processEvents();
  assert(popup->windowOpacity() == 0.0);
  for (int cycle = 0; cycle < 3; ++cycle) {
    combo.showPopup();
    assert(popup->windowOpacity() == 0.0);
    wait_ms(20);
    combo.hidePopup();
    assert(popup->windowOpacity() == 0.0);
    wait_ms(20);
  }
  const auto second = sample_popup(combo, 260, qPrintable(second_tag));
  if (!dir.isEmpty())
    write_frames(combo, second, dir, second_tag, csv);
  result.second_ramp = check_ramp(second, qPrintable(second_tag), &result.second_geometry);
  assert(popup->findChildren<QPropertyAnimation *>(QString(), Qt::FindDirectChildrenOnly).size() ==
         1);
  combo.hidePopup();
  app.processEvents();
  return result;
}
static void popover_fade(QApplication &app)
{
  assert(!QApplication::isEffectEnabled(Qt::UI_AnimateCombo));
  assert(!QApplication::isEffectEnabled(Qt::UI_AnimateMenu));
  assert(!QApplication::isEffectEnabled(Qt::UI_FadeMenu));
  assert(!QApplication::isEffectEnabled(Qt::UI_FadeTooltip));
  QDialog dialog;
  QGridLayout layout(&dialog);
  QComboBox combo;
  for (int i = 0; i < 40; ++i)  // long enough to scroll
    combo.addItem(QString("Item %1").arg(i));
  combo.setCurrentIndex(12);
  layout.addWidget(&combo);
  QComboBox short_combo;
  for (int i = 0; i < 6; ++i)
    short_combo.addItem(QString("Choice %1").arg(i));
  short_combo.setCurrentIndex(2);
  layout.addWidget(&short_combo);
  dialog.resize(320, 100);
  dialog.show();
  app.processEvents();
  const QString dir = qEnvironmentVariable("BTS_POPOVER_FRAMES_DIR");
  QFile csv_file;
  QTextStream csv;
  if (!dir.isEmpty()) {
    QDir().mkpath(dir);
    csv_file.setFileName(QDir(dir).filePath("popover.csv"));
    const bool opened = csv_file.open(QIODevice::WriteOnly | QIODevice::Text);
    assert(opened);
    csv.setDevice(&csv_file);
    csv << "open,t_ms,opacity,x,y,w,h\n";
  }
  if (bts::theme::reduce_motion()) {
    combo.showPopup();
    assert(combo.view()->window()->windowOpacity() == 1.0);
    combo.hidePopup();
    return;
  }
  // The 40-item list is as tall as the screen. Every open must end on the same
  // rectangle: PopoverPolish settles it and keeps it through the fade even when
  // the platform moves the freshly created native window afterwards (C-P3-30).
  // BTS_POPOVER_TRACE=1 prints the events behind it.
  const PopoverOpens tall = sample_two_opens(app, combo, dir, "first", "second", csv);
  assert(tall.first_geometry == tall.second_geometry);
  const PopoverOpens opens = sample_two_opens(app, short_combo, dir, "short_first", "short_second",
                                              csv);
  assert(opens.first_geometry == opens.second_geometry);
  assert(std::llabs(opens.first_ramp - opens.second_ramp) <= 40);
}

// Every QComboBox is the flat field of the clean design: Input fill, a hairline, 28 px, no
// separate arrow cell (the C-P2-45 "Windows 98" button), text 8 px from the left and a thin
// chevron whose right end is 12 px from the right edge. Checked on a combo without
// flat_field() too, because hosted panels never set it.
static void flat_combo_pixels(QApplication &app)
{
  namespace g = bts::theme::grid;
  QWidget page;
  auto *column = new QVBoxLayout(&page);
  auto *plain = new QComboBox(&page);
  auto *flat = new QComboBox(&page);
  for (auto *combo : {plain, flat}) {
    combo->addItems({"Normal", "Overlay"});
    column->addWidget(combo);
  }
  g::flat_field(flat);
  page.resize(240, 200);
  page.show();
  page.activateWindow();
  app.processEvents();
  const QColor input(bts::theme::Input);
  const auto differs = [&](const QColor &c, const QColor &base) {
    return std::abs(c.red() - base.red()) + std::abs(c.green() - base.green()) +
               std::abs(c.blue() - base.blue()) > 60;
  };
  for (auto *combo : {plain, flat}) {
    assert(combo->height() == 28 && "a combo is 28 px high");
    const int w = combo->width();
    const int mid = combo->height() / 2;
    plain->clearFocus();
    flat->clearFocus();
    app.processEvents();
    for (bool enabled : {true, false}) {
      combo->setEnabled(enabled);
      app.processEvents();
      const QImage image = combo->grab().toImage();
      for (int x = 8; x < w - 8; ++x) {
        if (image.pixelColor(x, 4) != input) {
          qInfo("combo fill mismatch enabled=%d flat=%d x=%d/%d got %s want %s", enabled,
                combo == flat, x, w, qPrintable(image.pixelColor(x, 4).name()),
                qPrintable(input.name()));
        }
        assert(image.pixelColor(x, 4) == input && "no arrow cell: fill, divider or edge");
      }
      assert(image.pixelColor(w - 1, mid) == QColor(bts::theme::Border) && "1 px border");
      int text_left = -1, chevron_right = -1;
      for (int x = 2; x < w - 2; ++x)
        for (int y = 7; y < combo->height() - 7; ++y)
          if (differs(image.pixelColor(x, y), input)) {
            if (x < w / 2 && text_left < 0)
              text_left = x;
            if (x > w / 2)
              chevron_right = x;
          }
      assert(text_left >= 8 && text_left <= 12 && "text starts about 8 px from the left");
      assert(chevron_right >= w - 15 && chevron_right <= w - 10 &&
             "chevron ink ends about 12 px from the right");
    }
    combo->setEnabled(true);
    combo->setAttribute(Qt::WA_UnderMouse, true);
    combo->update();
    app.processEvents();
    assert(combo->grab().toImage().pixelColor(w - 9, 4) == QColor(bts::theme::Hover) &&
           "hover lightens the whole field, arrow area included");
    combo->setAttribute(Qt::WA_UnderMouse, false);
    combo->setFocus(Qt::TabFocusReason);
    app.processEvents();
    if (combo->hasFocus())
      assert(combo->grab().toImage().pixelColor(w / 2, 0) == QColor(bts::theme::Accent) &&
             "focus draws the accent border");
    combo->clearFocus();
  }
}

// A plain spin box is the flat field too (C-P2-52a): 28 px, Input fill, 1 px hairline, no
// up/down cell, divider or dark edge on the right, hover lightens it. Typing, the wheel and
// stepBy still change the value without buttons.
static void flat_spin_pixels(QApplication &app)
{
  QWidget page;
  auto *column = new QVBoxLayout(&page);
  auto *whole = new QSpinBox(&page);
  auto *real = new QDoubleSpinBox(&page);
  whole->setRange(0, 11);
  real->setRange(0, 10);
  real->setSingleStep(.5);
  column->addWidget(whole);
  column->addWidget(real);
  page.resize(240, 200);
  page.show();
  page.activateWindow();
  app.processEvents();
  const QColor input(bts::theme::Input);
  for (QAbstractSpinBox *spin : {static_cast<QAbstractSpinBox *>(whole),
                                 static_cast<QAbstractSpinBox *>(real)})
  {
    qInfo("spin height %d hint %d", spin->height(), spin->sizeHint().height());
    assert(spin->height() == 28 && "a spin box is 28 px high");
    assert(spin->buttonSymbols() == QAbstractSpinBox::NoButtons && "no up/down buttons");
    spin->clearFocus();
    app.processEvents();
    const int w = spin->width();
    const int mid = spin->height() / 2;
    const QImage image = spin->grab().toImage();
    for (int x = 8; x < w - 8; ++x)
      assert(image.pixelColor(x, 4) == input && "no cell, divider or edge inside the field");
    assert(image.pixelColor(w - 1, mid) == QColor(bts::theme::Border) && "1 px border");
    assert(image.pixelColor(w - 4, 4) == input && "nothing dark right of the value");
    spin->setAttribute(Qt::WA_UnderMouse, true);
    spin->update();
    app.processEvents();
    assert(spin->grab().toImage().pixelColor(w - 9, 4) == QColor(bts::theme::Hover) &&
           "hover lightens the whole field");
    spin->setAttribute(Qt::WA_UnderMouse, false);
    spin->update();
  }
  whole->setValue(3);
  whole->stepBy(1);
  assert(whole->value() == 4 && "stepBy changes the value");
  real->setValue(2);
  real->stepBy(-2);
  assert(real->value() == 1 && "stepBy changes the real value");
  whole->setValue(5);
  QWheelEvent wheel(QPointF(20, 10), whole->mapToGlobal(QPointF(20, 10)), QPoint(), QPoint(0, 120),
                    Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
  QApplication::sendEvent(whole, &wheel);
  assert(whole->value() == 6 && "the wheel steps the value");
  whole->findChild<QLineEdit *>()->setText("9");
  whole->interpretText();
  assert(whole->value() == 9 && "typing sets the value");
}

// A tool button with a menu draws the combo's chevron and no bevelled cell (C-P2-52b).
static void menu_button_pixels(QApplication &app)
{
  QWidget page;
  auto *row = new QHBoxLayout(&page);
  std::vector<QToolButton *> buttons;
  for (auto mode : {QToolButton::MenuButtonPopup, QToolButton::InstantPopup}) {
    auto *button = new QToolButton(&page);
    button->setText("Add");
    button->setPopupMode(mode);
    button->setMenu(new QMenu(button));
    button->setFixedSize(72, 28);
    row->addWidget(button);
    buttons.push_back(button);
  }
  page.resize(240, 80);
  page.show();
  app.processEvents();
  const auto differs = [](const QColor &c, const QColor &base) {
    return std::abs(c.red() - base.red()) + std::abs(c.green() - base.green()) +
               std::abs(c.blue() - base.blue()) > 60;
  };
  for (auto *button : buttons) {
    const QImage image = button->grab().toImage();
    const QColor base = image.pixelColor(3, 3);
    const int w = image.width(), h = image.height();
    int chevron = 0;
    // Corners stay the plain fill: a cell would show as a divider or a raised edge up there.
    for (int x = w - 16; x < w - 2; ++x) {
      assert(!differs(image.pixelColor(x, 3), base) && "no cell edge along the top");
      assert(!differs(image.pixelColor(x, h - 3), base) && "no cell edge along the bottom");
    }
    for (int y = 3; y < h - 3; ++y)
      for (int x = w - 18; x < w - 2; ++x)
        chevron += differs(image.pixelColor(x, y), base);
    assert(chevron > 6 && "the chevron is drawn at the right end");
    int divider = 0;
    for (int x = w - 22; x < w - 18; ++x)
      for (int y = 6; y < h - 6; ++y)
        divider += differs(image.pixelColor(x, y), base);
    assert(divider == 0 && "no divider left of the chevron");
  }
}

// The popup list: the row under the pointer is the muted panel selection, not the accent.
static void combo_popup_selection(QApplication &app)
{
  QWidget host;
  auto *layout = new QVBoxLayout(&host);
  auto &combo = *new QComboBox(&host);
  combo.addItems({"Normal", "Overlay", "Multiply"});
  layout->addWidget(&combo);
  host.resize(240, 100);
  host.show();
  app.processEvents();
  combo.showPopup();
  app.processEvents();
  combo.view()->setCurrentIndex(combo.model()->index(1, 0));
  app.processEvents();
  const QImage image = combo.view()->viewport()->grab().toImage();
  const QRect row = combo.view()->visualRect(combo.model()->index(1, 0));
  const QColor got = image.pixelColor(row.left() + 3, row.center().y());
  qInfo("popup selected row %s", qPrintable(got.name()));
  assert(got != QColor(bts::theme::Accent) && "the selected row is not the accent");
  assert(got == QColor(bts::theme::SelectionMuted) && "the selected row is the muted tint");
  int first_ink = -1;
  for (int x = row.left() + 3; x < row.right() && first_ink < 0; ++x)
    for (int y = row.top() + 2; y < row.bottom() - 2; ++y)
      if (image.pixelColor(x, y) != QColor(bts::theme::SelectionMuted)) {
        first_ink = x - row.left();
        break;
      }
  qInfo("popup selected row first ink at %d", first_ink);
  assert(first_ink >= 8 && first_ink <= 10 && "popup row text starts at the field's 8 px inset");
  combo.hidePopup();
}

// The combo list is a translucent rounded panel: the four corner pixels of the popup window
// are fully transparent, the body is not.
static QImage render_on(const QImage &argb, const QColor &background)
{
  QImage out(argb.size(), QImage::Format_ARGB32_Premultiplied);
  out.fill(background);
  QPainter painter(&out);
  painter.drawImage(0, 0, argb);
  return out;
}

static void popup_corner_alpha(QApplication &app)
{
  const QString dir = qEnvironmentVariable("BTS_POPUP_CORNER_DIR");
  if (!dir.isEmpty())
    QDir().mkpath(dir);
  for (const int width : {296, 444, 720}) {
    QWidget host;
    auto *layout = new QVBoxLayout(&host);
    auto &combo = *new QComboBox(&host);
    combo.addItems({"Normal", "Overlay", "Multiply", "Screen", "Add", "Subtract"});
    layout->addWidget(&combo);
    host.resize(width, 100);
    host.show();
    app.processEvents();
    combo.showPopup();
    wait_ms(bts::theme::PopoverInMs + 150);
    QWidget *popup = combo.view()->window();
    assert(popup->windowOpacity() == 1.0 && "popup fade has finished");
    QImage image(popup->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    popup->render(&image);
    const int w = image.width(), h = image.height();
    const QPoint corners[4] = {{0, 0}, {w - 1, 0}, {0, h - 1}, {w - 1, h - 1}};
    const char *names[4] = {"TL", "TR", "BL", "BR"};
    for (int i = 0; i < 4; ++i)
      qInfo("popup corner width=%d %s alpha=%d color=%s",
            width, names[i], qAlpha(image.pixel(corners[i])),
            qPrintable(image.pixelColor(corners[i]).name(QColor::HexArgb)));
    for (int i = 0; i < 4; ++i)
      assert(qAlpha(image.pixel(corners[i])) == 0 && "popup corner pixels are transparent");
    assert(qAlpha(image.pixel(w / 2, h / 2)) == 255 && "popup body is opaque");
    assert(qAlpha(image.pixel(w / 2, 0)) == 255 && "popup top edge hairline is opaque");
    if (!dir.isEmpty()) {
      const QString stem = QString("%1/p15w%2-popup").arg(dir).arg(width);
      image.save(stem + "-argb.png");
      render_on(image, QColor("#FBF8E9")).save(stem + "-on-light.png");
      render_on(image, QColor("#1F2124")).save(stem + "-on-dark.png");
    }
    combo.hidePopup();
    app.processEvents();
  }
}

// The compact Import control (WorkspaceShellShelf.inc + WorkspaceMenus.inc) is icon plus chevron:
// after the 90 px label is cleared nothing but the icon and the chevron is painted.
static void menu_button_without_label(QApplication &app)
{
  QToolButton button;
  button.setText("Import");
  button.setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  button.setFixedSize(90, 24);
  auto *menu = new QMenu(&button);
  menu->addAction("One");
  button.setMenu(menu);
  button.setPopupMode(QToolButton::MenuButtonPopup);
  button.setText(QString());
  button.setToolButtonStyle(Qt::ToolButtonIconOnly);
  button.setStyleSheet("QToolButton { padding-left: 4px; padding-right: 16px; }");
  button.setFixedSize(40, 24);
  button.show();
  app.processEvents();
  const QImage image = button.grab().toImage();
  const QColor base = image.pixelColor(6, 12);
  int ink = 0;
  for (int x = 6; x < 40 - 20; ++x)
    for (int y = 4; y < 20; ++y)
      ink += image.pixelColor(x, y) != base;
  qInfo("compact menu button ink %d", ink);
  assert(ink == 0 && "no label remnant between the left edge and the chevron");

  // Same setup with an 18 px solid icon: icon and chevron are two ink runs with a 2 to 4 px
  // clear gap (no overlap). The solid square stands in for the folder glyph.
  QToolButton with_icon;
  QPixmap square(18, 18);
  square.fill(Qt::white);
  with_icon.setIcon(QIcon(square));
  with_icon.setIconSize(QSize(18, 18));
  with_icon.setToolButtonStyle(Qt::ToolButtonIconOnly);
  auto *icon_menu = new QMenu(&with_icon);
  icon_menu->addAction("One");
  with_icon.setMenu(icon_menu);
  with_icon.setPopupMode(QToolButton::MenuButtonPopup);
  with_icon.setStyleSheet("QToolButton { padding-left: 4px; padding-right: 16px; }");
  with_icon.setFixedSize(40, 24);
  with_icon.show();
  app.processEvents();
  const QImage shot = with_icon.grab().toImage();
  const QColor edge = shot.pixelColor(2, 12);
  auto column_has_ink = [&](int x) {
    for (int y = 5; y < 19; ++y)
      if (shot.pixelColor(x, y) != edge)
        return true;
    return false;
  };
  int icon_end = -1, chevron_start = -1;
  for (int x = 3; x < 37; ++x) {
    if (column_has_ink(x)) {
      if (chevron_start < 0 && icon_end >= 0 && x > icon_end + 1)
        chevron_start = x;
      else if (chevron_start < 0)
        icon_end = x;
    }
  }
  const int gap = chevron_start - icon_end - 1;
  qInfo("compact menu button icon ends %d chevron starts %d gap %d", icon_end, chevron_start, gap);
  assert(chevron_start > 0 && gap >= 2 && gap <= 4 &&
         "folder icon and chevron are separate with a 2 to 4 px gap");
}

// A disabled combo reads as the Disabled colour of every other disabled field, not Muted.
static void disabled_combo_text(QApplication &app)
{
  QComboBox combo;
  combo.addItems({"Overlay"});
  combo.setEnabled(false);
  combo.resize(120, 28);
  combo.show();
  app.processEvents();
  const QImage image = combo.grab().toImage();
  int brightest = 0;
  for (int x = 6; x < combo.width() - 30; ++x)
    for (int y = 4; y < combo.height() - 4; ++y)
      brightest = std::max(brightest, image.pixelColor(x, y).red());
  qInfo("disabled combo text brightest red %d", brightest);
  assert(brightest > 100 && brightest <= QColor(bts::theme::Disabled).red() + 4 &&
         "disabled combo text is the Disabled colour");
}

// flat_field() with the real theme: every kind of control in a Layers-top-like row and a
// Texture-Sets-like row is 28 px high. The theme's min-height rules used to replace
// the minimum of setFixedHeight() when the widget was polished, which left combos and
// buttons at their 22 px size hint (C-P2-33, C-P2-34).
static void flat_field_heights(QApplication &app)
{
  namespace g = bts::theme::grid;
  QWidget page;
  auto *column = new QVBoxLayout(&page);
  std::vector<QWidget *> fields;
  const auto add_row = [&](std::initializer_list<QWidget *> widgets) {
    auto *line = new QHBoxLayout;
    for (auto *widget : widgets) {
      g::flat_field(widget);
      line->addWidget(widget);
      fields.push_back(widget);
    }
    column->addLayout(line);
  };
  auto *channel = new QComboBox(&page);
  channel->addItem("Base Color");
  add_row({channel});
  auto *stack = new QComboBox(&page);
  stack->addItem("Main");
  auto *blend = new QToolButton(&page);
  blend->setText("Blend materials…");
  add_row({stack, blend});
  auto *size = new QComboBox(&page);
  size->addItem("1024");
  auto *link = new QToolButton(&page);
  link->setText("Linked");
  auto *height = new QComboBox(&page);
  height->addItem("1024");
  add_row({size, link, height});
  auto *scale = new QDoubleSpinBox(&page);
  auto *count = new QSpinBox(&page);
  auto *name = new QLineEdit(&page);
  add_row({scale, count, name});
  auto *minus = new QToolButton(&page);
  minus->setText("−");
  auto *shader = new QPushButton("Main shader", &page);
  add_row({minus, shader});
  page.resize(400, 400);
  page.show();
  app.processEvents();
  for (auto *widget : fields)
    assert(widget->height() == g::kControlH);
  // A second pass after a style change (polish again) keeps the height.
  for (auto *widget : fields) {
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
  }
  app.processEvents();
  for (auto *widget : fields)
    assert(widget->height() == g::kControlH);
}
// The Layers tab's Base Color combo, Main combo and Blend materials button start on
// label_left and end on line_right at every width, the same edges the layer rows use.
// The page is built as the shell builds it: 8 px page margins, SidePadding on the
// actions column, the Base Color row and the real Main / Blend bar from LayersBar.hh.
// One page is resized up and down, like a splitter drag.
static void layers_bar_edges(QApplication &app)
{
  namespace g = bts::theme::grid;
  QWidget page;
  auto *layers = new QVBoxLayout(&page);
  layers->setContentsMargins(8, 8, 8, 8);
  auto *actions = new QWidget(&page);
  auto *actions_column = new QVBoxLayout(actions);
  actions_column->setContentsMargins(0, 4, 0, 4);
  actions_column->setSpacing(4);
  auto *context_row = new QWidget(actions);
  auto *context_layout = new QHBoxLayout(context_row);
  context_layout->setContentsMargins(0, 0, 0, 0);
  actions_column->addWidget(context_row);
  auto *context = new QComboBox(actions);
  context->addItem("Base Color");
  g::flat_field(context);
  context_layout->addWidget(context, 1);
  layers->addWidget(actions);
  layers->addWidget(new QListWidget(&page), 1);
  bts::SidePadding padding(&page);
  padding.add(actions_column);
  bts::follow_page_columns(&page, context_row, context_layout);
  const auto bar = bts::make_layering_bar(*layers);
  const auto left_of = [&](QWidget *w) { return w->mapTo(&page, QPoint(0, 0)).x(); };
  const auto right_of = [&](QWidget *w) { return left_of(w) + w->width(); };
  page.resize(296, 400);
  page.show();
  app.processEvents();
  for (int width : {296, 328, 360, 392, 424, 444, 592, 720, 592, 392, 328, 296, 720}) {
    page.resize(width, 400);
    app.processEvents();
    const auto m = g::responsive(width);
    std::printf(
        "layers bar %d: Base Color %d..%d, Main %d..%d, Blend right %d (label_left %d line_right %d)\n",
        width, left_of(context), right_of(context), left_of(bar.stack), right_of(bar.stack),
        right_of(bar.settings), m.label_left, m.line_right);
    assert(left_of(context) == m.label_left && left_of(bar.stack) == m.label_left);
    assert(right_of(context) == m.line_right && "Base Color ends on line_right");
    assert(right_of(bar.settings) == m.line_right && "Blend materials ends on line_right");
    assert(right_of(bar.import_button) == m.line_right && "Import ends on line_right");
  }
}

// The panel header uses four anchor queries of TextureDocument; the document is not part of
// this test program, and a set without anchors answers them with nothing.
namespace bts {
std::vector<MaskAnchorInfo> TextureDocument::mask_anchors(const TextureSet &)
{
  return {};
}
std::optional<MaskAnchorInfo> TextureDocument::anchor_point(const TextureSet &, const QUuid &)
{
  return std::nullopt;
}
QString TextureDocument::anchor_reference_problem(const TextureSet &, const QUuid &,
                                                  const AnchorReference &)
{
  return {};
}
QString TextureDocument::mask_effect_anchor_reference_problem(
    const TextureSet &, const QUuid &, const QUuid &, const AnchorReference &)
{
  return {};
}
}  // namespace bts

// The generator panel hosted in Properties fits the narrowest column (296 - 8 - overlay
// scroll bar): a wider minimum clips its right edge under the scroll viewport.
static void mask_generator_min_width(QApplication &app)
{
  namespace g = bts::theme::grid;
  QScrollArea scroll;
  scroll.setFrameShape(QFrame::NoFrame);
  scroll.setWidgetResizable(true);
  scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *content = new QWidget;
  auto *column = new QVBoxLayout(content);
  column->setContentsMargins(8, 8, bts::theme::OverlayScrollPx, 8);
  auto *panel = new bts::MaskGeneratorPanel(content);
  bts::PropertyGrid::mark_panel(panel);
  column->addWidget(panel);
  column->addStretch(1);
  scroll.setWidget(content);
  bts::PropertyGrid grid(&scroll, content);
  scroll.resize(g::kMinPanelWidth, 600);
  scroll.show();
  app.processEvents();
  const int limit = g::kMinPanelWidth - 8 - bts::theme::OverlayScrollPx;
  bts::TextureSet set;
  for (int generator = 1; generator < int(bts::mask_generator_names.size()); ++generator) {
    bts::MaskEffect effect;
    effect.generator = generator;
    panel->synchronize(&set, &effect, 0);
    app.processEvents();
    std::printf("mask generator %d minimum width %d, width %d (limit %d)\n", generator,
                panel->minimumSizeHint().width(), panel->width(), limit);
    std::fflush(stdout);
    assert(panel->minimumSizeHint().width() <= limit && "generator panel fits the narrowest column");
    assert(content->width() == scroll.viewport()->width() && "Properties does not scroll sideways");
  }
}

// The Stencil and Alpha panels (real widgets, hosted as the shell hosts them), a chip row
// and the backface-culling angle row (built with the shell's helpers) sit on the grid at
// every width: 28 px tall, fields on field_left and ending on the field's right edge
// (never past kFieldMax), chips from label_left with a fixed 4 px gap
// (C-P2-36, C-P2-37, C-P2-38, C-P2-39).
static void hosted_rows_on_grid(QApplication &app)
{
  namespace g = bts::theme::grid;
  QScrollArea scroll;
  scroll.setFrameShape(QFrame::NoFrame);
  scroll.setWidgetResizable(true);
  scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *content = new QWidget;
  auto *column = new QVBoxLayout(content);
  column->setContentsMargins(8, 8, bts::theme::OverlayScrollPx, 8);
  column->setSpacing(g::kRowGap);
  auto *chip_line = new QWidget(content);
  auto *chips_layout = bts::chip_row(chip_line);
  std::vector<QToolButton *> chips;
  for (const char *name : {"color", "metal", "rough", "bump", "disp"}) {
    auto *chip = new QToolButton(chip_line);
    chip->setProperty("artistChannelToggle", true);
    chip->setCheckable(true);
    chip->setText(name);
    bts::add_chip(chips_layout, chip);
    chips.push_back(chip);
  }
  column->addWidget(chip_line);
  auto *angle = new QDoubleSpinBox(content);
  angle->setObjectName("brushCullingAngle");
  column->addWidget(bts::grid_row(content, "Max angle", angle, nullptr, g::kRowInset));
  auto *follow = new QToolButton(content);
  follow->setObjectName("brushFollowPath");
  follow->setCheckable(true);
  follow->setText("Off");
  g::flat_field(follow);
  follow->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  column->addWidget(bts::grid_row(content, "Follow Path", follow, nullptr, g::kRowInset));
  auto *stencil = new bts::StencilPanel(content);
  bts::PropertyGrid::mark_panel(stencil);
  column->addWidget(stencil);
  auto *alpha = new bts::AlphaPanel(content);
  bts::PropertyGrid::mark_panel(alpha);
  column->addWidget(alpha);
  column->addStretch(1);
  scroll.setWidget(content);
  bts::PropertyGrid grid(&scroll, content);
  scroll.resize(g::kMinPanelWidth, 1200);
  scroll.show();
  app.processEvents();
  const auto left_of = [&](QWidget *w) { return w->mapTo(content, QPoint(0, 0)).x(); };
  const auto on_field = [&](QWidget *field, const g::Responsive &m, const char *what) {
    std::printf("%s: x %d..%d h %d (field %d..%d)\n", what, left_of(field),
                left_of(field) + field->width(), field->height(), m.field_left,
                m.field_left + m.field_width);
    assert(field->height() == g::kControlH && "field is 28 px tall");
    assert(left_of(field) == m.field_left && "field starts on field_left");
    assert(left_of(field) + field->width() == m.field_left + m.field_width &&
           "field ends on the field's right edge");
    assert(field->width() <= g::kFieldMax);
  };
  bts::BrushSettings brush;
  brush.alpha.kind = bts::AlphaKind::Shape;
  alpha->synchronize(brush);
  for (int width : {296, 328, 360, 392, 424, 444, 592, 720, 592, 296, 720}) {
    scroll.resize(width, 1200);
    app.processEvents();
    const auto m = grid.metrics();
    assert(m.field_left > 0 && "the grid has been applied");
    for (auto *chip : chips) {
      assert(chip->height() == g::kControlH && "chips are 28 px tall");
      assert(chip->width() % g::kGrid == 0 && chip->width() < chip->sizeHint().width() + g::kGrid &&
             "a chip is its text's width rounded up to the 4 px grid");
    }
    assert(left_of(chips.front()) == m.label_left && "chips start on label_left");
    for (std::size_t i = 1; i < chips.size(); ++i) {
      assert(left_of(chips[i]) - (left_of(chips[i - 1]) + chips[i - 1]->width()) == g::kButtonGap &&
             "chips are a fixed 4 px apart, leftover width is not spacing");
      assert((left_of(chips[i]) - m.label_left) % g::kGrid == 0 && "chips start on the 4 px grid");
    }
    on_field(follow, m, "follow path");
    for (QWidget *full : {static_cast<QWidget *>(stencil->findChild<QToolButton *>("stencilResource")),
                          static_cast<QWidget *>(alpha->findChild<QPushButton *>("importBrushAlpha"))}) {
      assert(full->height() == g::kControlH && "a full-width button is 28 px tall");
      assert(left_of(full) == m.label_left && "a full-width button starts on label_left");
      assert(left_of(full) + full->width() == m.field_left + m.field_width &&
             "a full-width button ends on the field's right edge, not on line_right");
    }
    on_field(angle, m, "cull angle");
    on_field(stencil->findChild<QComboBox *>("stencilTiling"), m, "stencil tiling");
    on_field(alpha->findChild<QDoubleSpinBox *>("alphaHardness"), m, "alpha hardness");
    auto *import = alpha->findChild<QPushButton *>("importBrushAlpha");
    assert(import->height() == g::kControlH && "Import alpha is 28 px tall");
  }
  brush.alpha.kind = bts::AlphaKind::Uniform;
  alpha->synchronize(brush);
  app.processEvents();
  on_field(alpha->findChild<QDoubleSpinBox *>("alphaUniform"), grid.metrics(), "alpha grayscale");
  auto *projection = new bts::ProjectionPanel(content);
  bts::PropertyGrid::mark_panel(projection);
  column->insertWidget(column->count() - 1, projection);
  grid.refresh();
  app.processEvents();
  on_field(projection->findChild<QComboBox *>("projectionTiling"), grid.metrics(),
           "projection tiling");
}

// Texture Sets, Mesh maps: every name is whole at every width, and the remove buttons are
// in the 28 px button column, button_left .. line_right (C-P2-40). The panel is laid out
// as the shell lays it out: label_left on the left, line_right on the right.
static void mesh_maps_columns(QApplication &app)
{
  namespace g = bts::theme::grid;
  QWidget holder;
  auto *layout = new QVBoxLayout(&holder);
  layout->setContentsMargins(0, 0, 0, 0);
  auto *panel = new bts::MeshMapsPanel(&holder);
  layout->addWidget(panel);
  panel->synchronize(nullptr);
  holder.resize(g::kMinPanelWidth, 900);
  holder.show();
  app.processEvents();
  for (int width : {296, 328, 360, 392, 424, 444, 592, 720}) {
    const auto m = g::responsive(width);
    layout->setContentsMargins(m.label_left, 0, width - m.line_right, 0);
    holder.resize(width, 900);
    app.processEvents();
    auto *tree = panel->findChild<QTreeWidget *>("meshMapResources");
    assert(tree && tree->topLevelItemCount() == 7);
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
      const QString name = tree->topLevelItem(i)->text(0);
      assert(tree->columnWidth(0) >= tree->fontMetrics().horizontalAdvance(name) + 36 &&
             "the name column holds the whole name beside the thumbnail");
    }
    const auto buttons = panel->findChildren<QToolButton *>("meshMapRemove");
    assert(buttons.size() == 7);
    for (auto *button : buttons) {
      const int left = button->mapTo(&holder, QPoint(0, 0)).x();
      std::printf("mesh maps %d: remove %d..%d (button_left %d line_right %d)\n", width, left,
                  left + button->width(), m.button_left, m.line_right);
      assert(button->width() == g::kButtonSize && left == m.button_left &&
             left + button->width() == m.line_right &&
             "remove buttons sit in the button column");
    }
  }
}

// C-P2-35: two shader rows are at least 72 px plus the frame, and the second row's 28 px button
// (it starts at y 74 in the panel) fits inside the panel height.
static void texture_set_list_fit()
{
  namespace fit = bts::theme::texture_set_fit;
  const int frame = 1;
  assert(fit::list_height({0, 0}, frame) >= 72 + 2 * frame);
  assert(fit::list_height({20, 20}, frame) >= 72 + 2 * frame);
  assert(fit::list_height({50, 10}, frame) == 50 + bts::theme::grid::kListRowH + 2 * frame);
  assert(fit::list_height({}, frame) == bts::theme::grid::kListRowH + 2 * frame);
  assert(fit::list_height(std::vector<int>(9, 0), 0) == 6 * bts::theme::grid::kListRowH);
  const int header = 33;
  const int list = fit::list_height({0, 0}, frame);
  const int panel = fit::panel_height(header, list, 0, 0, 0);
  assert(panel >= 74 + bts::theme::grid::kControlH);
  assert(fit::panel_height(header, list, 4, 2, 2, 100) == 2 + header + 4 + list + 2 + 4 + 100);
}

// C-P2-35, measured on the real viewport: a header and a themed list with two 36 px rows,
// each holding a 28 px button with 4 px above and below, sized by the same fit the shell
// runs. In the panel's coordinates the VIEWPORT must end at least 4 px below button 2's
// bottom edge; the list widget's own height says nothing about that. Rows wider than the
// viewport are what makes a horizontal scrollbar eat the viewport's bottom.
static void texture_set_list_viewport(QApplication &app)
{
  namespace g = bts::theme::grid;
  namespace fit = bts::theme::texture_set_fit;
  QSplitter page(Qt::Vertical);
  auto *panel = new QWidget;
  auto *layout = new QVBoxLayout(panel);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  auto *header = new QWidget(panel);
  header->setFixedHeight(33);
  layout->addWidget(header);
  auto *list = new QListWidget(panel);
  list->setObjectName("textureSets");
  list->setFrameShape(QFrame::NoFrame);
  std::vector<QPushButton *> buttons;
  for (int i = 0; i < 2; ++i) {
    auto *item = new QListWidgetItem(list);
    item->setSizeHint(QSize(600, g::kListRowH));
    auto *row = new QWidget;
    auto *row_layout = new QHBoxLayout(row);
    row_layout->setContentsMargins(0, g::kButtonGap, 0, g::kButtonGap);
    auto *button = new QPushButton("Main shader", row);
    g::flat_field(button);
    row_layout->addWidget(button);
    list->setItemWidget(item, row);
    buttons.push_back(button);
  }
  layout->addWidget(list, 1);
  page.addWidget(panel);
  page.addWidget(new QWidget);
  fit::fit(list, panel, header, nullptr);
  for (int width : {296, 444, 720}) {
    page.resize(width, 700);
    page.show();
    app.processEvents();
    fit::fit(list, panel, header, nullptr);
    app.processEvents();
    auto *viewport = list->viewport();
    const int viewport_bottom = viewport->mapTo(panel, QPoint(0, viewport->height())).y();
    for (auto *button : buttons) {
      const int bottom = button->mapTo(panel, QPoint(0, button->height())).y();
      std::printf("texture sets %d: button bottom %d, viewport bottom %d, panel %d\n", width,
                  bottom, viewport_bottom, panel->height());
      assert(button->height() == g::kControlH);
      assert(viewport_bottom >= bottom + g::kButtonGap &&
             "the list viewport holds the 28 px button and 4 px air below it");
    }
    assert(panel->height() >= viewport_bottom && "the panel is as tall as its list viewport");
  }
}

// C-P2-44: the Texture Sets settings share one label line, one field line and one right edge:
// the real Displacement and Mesh maps panels, a label + combo row (AO mixing), the Size row
// and the full-width buttons, laid out by the shell's own column pass at every width.
static void settings_columns(QApplication &app)
{
  namespace g = bts::theme::grid;
  QScrollArea scroll;
  scroll.setFrameShape(QFrame::NoFrame);
  scroll.setWidgetResizable(true);
  scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *scope_root = new QWidget;
  auto *scope_layout = new QVBoxLayout(scope_root);
  scope_layout->setContentsMargins(0, 0, 0, 0);
  auto *settings = new QWidget(scope_root);
  auto *tile = new QWidget(scope_root);
  auto *tile_layout = new QVBoxLayout(tile);
  tile->hide();
  auto *layout = new QVBoxLayout(settings);
  layout->setContentsMargins(10, 10, 10, 10);
  layout->setSpacing(8);
  auto *heading = bts::texture_set_heading("Size", settings);
  layout->addWidget(heading);
  auto *size_row = new QWidget(settings);
  size_row->setObjectName("textureSetSizeRow");
  auto *size_layout = new QHBoxLayout(size_row);
  size_layout->setContentsMargins(0, 0, 0, 0);
  size_layout->setSpacing(g::kButtonGap);
  auto *width_combo = new QComboBox(size_row);
  width_combo->addItem("1024");
  auto *link = new QToolButton(size_row);
  link->setText("Link");
  auto *height_combo = new QComboBox(size_row);
  height_combo->addItem("1024");
  for (QWidget *w : {static_cast<QWidget *>(width_combo), static_cast<QWidget *>(height_combo),
                     static_cast<QWidget *>(link)})
    g::flat_field(w);
  size_layout->addWidget(width_combo, 1);
  size_layout->addWidget(link);
  size_layout->addWidget(height_combo, 1);
  layout->addWidget(size_row);
  auto *configure = new QToolButton(settings);
  configure->setObjectName("configureChannelsButton");
  configure->setText("Add or remove channels…");
  configure->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  g::flat_field(configure);
  layout->addWidget(configure);
  auto *displacement = new bts::DisplacementPanel(settings);
  layout->addWidget(displacement);
  auto *ao_row = new QWidget(settings);
  auto *ao_layout = new QHBoxLayout(ao_row);
  ao_layout->setContentsMargins(0, 0, 0, 0);
  ao_layout->setSpacing(g::kButtonGap);
  auto *ao_label = new QLabel("AO mixing", ao_row);
  ao_label->setProperty("settingsLabel", true);
  ao_layout->addWidget(ao_label);
  auto *ao_combo = new QComboBox(ao_row);
  ao_combo->addItems({"Replace", "Multiply"});
  g::flat_field(ao_combo);
  ao_combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  ao_layout->addWidget(ao_combo, 1);
  layout->addWidget(ao_row);
  auto *mesh_maps = new bts::MeshMapsPanel(settings);
  layout->addWidget(mesh_maps, 1);
  mesh_maps->synchronize(nullptr);
  scope_layout->addWidget(settings);
  scroll.setWidget(scope_root);
  scroll.resize(g::kMinPanelWidth, 1400);
  scroll.show();
  app.processEvents();
  {
    auto *probe = new QLabel(settings);
    probe->setProperty("settingsLabel", true);
    probe->hide();
    // Use the font of a label the shown panel really has, not the probe's default font.
    for (auto *label : displacement->findChildren<QLabel *>())
      if (label->property("settingsLabel").toBool()) {
        probe->setFont(label->font());
        break;
      }
    for (const char *candidate : {"Bump → normal", "Bump→normal", "Bump map", "To normal", "Bump"}) {
      std::printf("bump candidate '%s': %d px\n", candidate,
                  probe->fontMetrics().horizontalAdvance(QString::fromUtf8(candidate)));
    }
    std::fflush(stdout);
    // The short names the shell ships in its settings rows (WorkspaceShellChannels.inc).
    for (const char *shipped :
         {"Normal mix", "AO mixing", "Bump normal", "UV padding", "Divisions"}) {
      const QString text = QString::fromUtf8(shipped);
      assert(!text.contains(QChar(0x2026)) && "a shell settings label is not elided");
      assert(probe->fontMetrics().horizontalAdvance(text) <= g::kLabelWidth &&
             "a shell settings label fits the 84 px label column");
    }
    std::fflush(stdout);
  }
  const auto left_of = [&](QWidget *w) { return w->mapTo(scope_root, QPoint(0, 0)).x(); };
  for (int width : {296, 328, 360, 392, 424, 444, 592, 720, 296, 1200}) {
    scroll.resize(width, 1400);
    app.processEvents();
    bts::apply_settings_columns(&scroll, scope_root, settings, tile_layout, layout);
    app.processEvents();
    const auto m = g::responsive(scroll.width());
    const int right = m.field_left + m.field_width;
    const auto edge = [&](QWidget *w, const char *what, bool field) {
      const int x = left_of(w);
      std::printf("settings %d: %s x %d..%d (label_left %d field %d..%d)\n", width, what, x,
                  x + w->width(), m.label_left, m.field_left, right);
      std::fflush(stdout);
      assert(x ==(field ? m.field_left : m.label_left) && "starts on its line");
      assert(x + w->width() == right && "ends on the field's right edge");
      assert(w->width() <= (field ? g::kFieldMax : g::kFieldMax + m.label_width + g::kButtonGap));
    };
    assert(heading->indent() == 0 && heading->contentsRect().left() == 0 &&
           left_of(heading) == m.label_left &&
           "a Texture Sets heading's text starts on label_left, not 4 px in");
    edge(size_row, "size row", false);
    {
      const int row_left = left_of(size_row);
      int edge_x = row_left;
      for (QWidget *w : {static_cast<QWidget *>(width_combo), static_cast<QWidget *>(link),
                         static_cast<QWidget *>(height_combo)}) {
        const int x = left_of(w);
        std::printf("settings %d: size row part x %d w %d\n", width, x, w->width());
        assert(x % g::kGrid == 0 && w->width() % g::kGrid == 0 &&
               "size row parts start and end on the 4 px grid");
        assert(x == edge_x && "size row parts follow each other");
        edge_x = x + w->width();
        if (w == static_cast<QWidget *>(link))
          assert(w->width() == 64 && "Linked is 64 px");
        edge_x += g::kButtonGap;
      }
      assert(left_of(height_combo) + height_combo->width() == right &&
             "the size row ends on the field's right edge");
    }
    edge(configure, "add or remove channels", false);
    edge(displacement->findChild<QPushButton *>("displacementRestoreDefaults"),
         "restore defaults", false);
    edge(mesh_maps->findChild<QPushButton *>("bakeMeshMaps"), "bake mesh maps", false);
    edge(ao_combo, "ao mixing", true);
    for (const char *name : {"displacementSource", "displacementStrength", "displacementMidlevel",
                             "displacementSubdivisionMode", "displacementSubdivisionCount",
                             "displacementMaxLength"})
      edge(displacement->findChild<QWidget *>(name), name, true);
    for (auto *label : {ao_label}) {
      assert(left_of(label) == m.label_left && "labels start on label_left");
      assert(label->width() == m.label_width);
    }
    for (auto *label : displacement->findChildren<QLabel *>())
      if (label->property("settingsLabel").toBool()) {
        assert(left_of(label) == m.label_left && "form labels start on label_left");
        assert(label->width() == m.label_width && "a long label is elided, not widened");
        assert(!label->text().contains(QChar(0x2026)) && "a label is not elided");
        assert(label->fontMetrics().horizontalAdvance(label->text()) <= g::kLabelWidth &&
               "a label fits the 84 px label column");
      }
    app.processEvents();
    auto *hint = displacement->findChild<QLabel *>("displacementHint");
    assert(hint && hint->height() >= hint->heightForWidth(hint->width()) &&
           "the displacement hint box is as tall as its wrapped lines");
    std::printf("settings %d: hint %d px tall, %d needed\n", width, hint->height(),
                hint->heightForWidth(hint->width()));
  }
  assert(displacement->findChild<QLabel *>("displacementHint"));
}

// C-P2-49: the Alpha stroke runs from label_left to the field's right edge and is rendered at
// that size, not as a stretched 200x40 image.
static void alpha_stroke_width(QApplication &app)
{
  namespace g = bts::theme::grid;
  QScrollArea scroll;
  scroll.setWidgetResizable(true);
  auto *body = new QWidget;
  auto *body_layout = new QVBoxLayout(body);
  body_layout->setContentsMargins(0, 0, 0, 0);
  auto *panel = new bts::AlphaPanel(body);
  body_layout->addWidget(panel);
  body_layout->addStretch(1);
  scroll.setWidget(body);
  scroll.resize(g::kMinPanelWidth, 800);
  scroll.show();
  bts::PropertyGrid grid(&scroll, body);
  panel->synchronize(bts::BrushSettings{});
  app.processEvents();
  for (int width : {296, 424, 592, 720}) {
    scroll.resize(width, 800);
    app.processEvents();
    grid.apply_width(scroll.viewport()->width());
    app.processEvents();
    auto *stroke = panel->findChild<QLabel *>("alphaStrokePreview");
    assert(stroke);
    const auto m = g::responsive(scroll.viewport()->width());
    std::printf("alpha stroke %d: widget %dx%d, content_width %d\n", width, stroke->width(),
                stroke->height(), m.content_width);
    assert(stroke->width() == m.content_width && "the stroke runs label_left to field right");
    assert(stroke->height() % g::kGrid == 0);
    panel->grab();
    app.processEvents();
    panel->grab();
    const QPixmap pixmap = stroke->pixmap();
    assert(!pixmap.isNull() && pixmap.deviceIndependentSize().toSize() == stroke->size() &&
           "the stroke is rendered at the box's size, not stretched from 200x40");
    const QImage image = pixmap.toImage();
    assert(image.pixelColor(0, 0) == QColor(31, 33, 36) &&
           image.pixelColor(image.width() - 1, image.height() - 1) == QColor(31, 33, 36) &&
           "the stroke box is the canvas colour where no dab reaches");
  }
}

// C-P3-34: a form of label+field rows (the Displacement panel) hangs on the same field
// column as AO mixing. After cap_fields() every growing field is at most kFieldMax wide
// and ends on the field's right edge, not on line_right; a fixed 74 px column is left alone.
static void form_fields_capped(QApplication &app)
{
  namespace g = bts::theme::grid;
  QWidget holder;
  auto *outer = new QVBoxLayout(&holder);
  outer->setContentsMargins(0, 0, 0, 0);
  auto *rows = new QWidget(&holder);
  auto *form = new QFormLayout(rows);
  form->setContentsMargins(0, 0, 0, 0);
  form->setHorizontalSpacing(g::kButtonGap);
  form->setRowWrapPolicy(QFormLayout::DontWrapRows);
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  std::vector<QLabel *> labels;
  const auto add = [&](const QString &text, QWidget *field) {
    auto *label = new QLabel(text, rows);
    labels.push_back(label);
    g::flat_field(field);
    form->addRow(label, field);
  };
  auto *combo = new QComboBox(rows);
  combo->addItem("Displacement");
  add("Source channel", combo);
  auto *spin = new QDoubleSpinBox(rows);
  add("Scale (scene units)", spin);
  auto *count = new QSpinBox(rows);
  add("Subdivision count", count);
  auto *fixed = new QComboBox(rows);
  fixed->setFixedWidth(74);
  add("Precision", fixed);
  outer->addWidget(rows);
  holder.resize(g::kMinPanelWidth, 400);
  holder.show();
  app.processEvents();
  for (int width : {296, 444, 720, 1200}) {
    const auto wide = g::responsive(width, 132);
    holder.resize(width, 400);
    outer->setContentsMargins(wide.label_left, 0, width - wide.line_right, 0);
    for (auto *label : labels)
      label->setFixedWidth(wide.label_width);
    g::cap_fields(rows, wide.field_width);
    app.processEvents();
    for (QWidget *field : {static_cast<QWidget *>(combo), static_cast<QWidget *>(spin),
                           static_cast<QWidget *>(count)}) {
      const int left = field->mapTo(&holder, QPoint(0, 0)).x();
      std::printf("form field %d: x %d..%d (field %d..%d line_right %d)\n", width, left,
                  left + field->width(), wide.field_left, wide.field_left + wide.field_width,
                  wide.line_right);
      assert(field->width() <= g::kFieldMax && "a form field is at most kFieldMax wide");
      assert(left + field->width() <= wide.field_left + wide.field_width &&
             "a form field ends on the field's right edge, not on line_right");
    }
    assert(fixed->width() == 74 && "a fixed column keeps its width");
  }
}

int main(int argc, char **argv)
{
  QApplication app(argc, argv);
  bts::theme::apply(app);
  form_fields_capped(app);
  texture_set_list_fit();
  texture_set_list_viewport(app);
  settings_columns(app);
  alpha_stroke_width(app);
  hosted_rows_on_grid(app);
  mesh_maps_columns(app);
  layers_bar_edges(app);
  mask_generator_min_width(app);
  dropdown_pixels(app);
  indicator_pixels(app);
  indicator_gallery(app);
  responsive_metrics();
  responsive_rows(app);
  hosted_panel_height_for_width(app);
  side_padding_rows(app);
  layer_row_columns();
  flat_field_heights(app);
  flat_combo_pixels(app);
  flat_spin_pixels(app);
  menu_button_pixels(app);
  combo_popup_selection(app);
  popup_corner_alpha(app);
  menu_button_without_label(app);
  disabled_combo_text(app);
  popover_fade(app);
  assert(!app.styleSheet().contains('@'));
  assert(app.palette().color(QPalette::Accent) == QColor(bts::theme::Accent));
  assert(app.palette().color(QPalette::Disabled, QPalette::Text) == QColor(bts::theme::Disabled));
  // Parentless dialogs and scroll contents must inherit the same dark palette.
  QDialog dialog;
  dialog.resize(600, 400);
  QScrollArea scroll(&dialog);
  scroll.setGeometry(10, 10, 200, 100);
  auto *body = new QWidget;
  scroll.setWidget(body);
  scroll.setWidgetResizable(true);
  QPushButton button("Create", &dialog);
  button.move(230, 20);
  QListWidget list(&dialog);
  list.setGeometry(230, 80, 200, 200);
  list.addItems({"Studio Environment", "Sphere"});
  list.setCurrentRow(0);
  dialog.show();
  app.processEvents();
  assert(dialog.palette().color(QPalette::Window) == QColor(bts::theme::Surface));
  assert(body->palette().color(QPalette::Window) == QColor(bts::theme::Surface));
  assert(dialog.grab().toImage().pixelColor(590, 390) == QColor(bts::theme::Surface));
  assert(list.viewport()->grab().toImage().pixelColor(10, 160) == QColor(bts::theme::Canvas));
  QCheckBox check("Import cameras", &dialog);
  check.setGeometry(20, 250, 150, 30);
  check.show();
  app.processEvents();
  const auto unchecked = check.grab().toImage();
  check.setChecked(true);
  app.processEvents();
  assert(check.grab().toImage() != unchecked);  // Native checked mark remains visible.
  QMenu menu;
  menu.addAction("New project");
  menu.ensurePolished();
  assert(menu.palette().color(QPalette::Window) == QColor(bts::theme::Menu));
  // Expanded hit regions work beyond the widget, at endpoints, in RTL and
  // vertically, while preserving native pressed/released/value semantics.
  QWidget handles;
  handles.resize(600, 400);
  QSlider slider(Qt::Horizontal, &handles);
  slider.setGeometry(30, 30, 240, 8);
  slider.setRange(0, 1000);
  slider.setFocusPolicy(Qt::NoFocus);
  handles.show();
  app.processEvents();
  const auto send = [&](QWidget *receiver, QEvent::Type type, QPointF global) {
    QMouseEvent event(type,
                      receiver->mapFromGlobal(global),
                      global,
                      type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                      type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton,
                      Qt::NoModifier);
    QApplication::sendEvent(receiver, &event);
  };
  int pressed = 0, released = 0;
  QObject::connect(&slider, &QSlider::sliderPressed, [&] { ++pressed; });
  QObject::connect(&slider, &QSlider::sliderReleased, [&] { ++released; });
  for (auto orientation : {Qt::Horizontal, Qt::Vertical})
    for (bool rtl : {false, true})
      for (bool inverted : {false, true})
        for (int value : {0, 500, 1000}) {
          slider.setOrientation(orientation);
          slider.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
          slider.setInvertedAppearance(inverted);
          slider.setGeometry(30,
                             30,
                             orientation == Qt::Horizontal ? 240 : 8,
                             orientation == Qt::Horizontal ? 8 : 240);
          slider.setValue(value);
          app.processEvents();
          const auto visual = bts::slider_handles(&slider).front(),
                     hit = bts::doubled_handle(visual);
          assert(hit.width() == 2 * visual.width() && hit.height() == 2 * visual.height());
          // Diagonal corner proves both dimensions, outside the visible handle.
          const QPointF point = visual.center() +
                                QPointF(visual.width() * .75, visual.height() * .75);
          assert(!visual.contains(point) && hit.contains(point));
          const auto outside = slider.mapToGlobal(hit.bottomRight() + QPointF(1, 1));
          const int outsideCount = pressed;
          send(&handles, QEvent::MouseButtonPress, outside);
          assert(!slider.isSliderDown() && pressed == outsideCount);
          const auto global = slider.mapToGlobal(point);
          const auto before = slider.grab().toImage();
          const int previous = pressed;
          send(&handles, QEvent::MouseButtonPress, global);
          assert(slider.isSliderDown() && slider.value() == value && pressed == previous + 1);
          assert(slider.grab().toImage() == before);  // No visual enlargement.
          send(&handles,
               QEvent::MouseMove,
               global + (orientation == Qt::Horizontal ? QPointF(20, 0) : QPointF(0, 20)));
          send(&handles, QEvent::MouseButtonRelease, global);
          assert(!slider.isSliderDown() && released == pressed);
        }
  slider.setEnabled(false);
  auto global = slider.mapToGlobal(bts::slider_handles(&slider).front().center());
  const int previous = pressed;
  send(&handles, QEvent::MouseButtonPress, global);
  assert(pressed == previous);
  slider.hide();
  // Actual custom controls use exactly the same event routing.
  QSlider valueSlider(Qt::Horizontal);
  valueSlider.setRange(0, 1000);
  valueSlider.setValue(500);
  QDoubleSpinBox number;
  number.setRange(0, 1);
  number.setValue(.5);
  bts::FillGradient gradient(&valueSlider, &number, &handles);
  gradient.setGeometry(30, 30, 240, 36);
  gradient.show();
  bts::HandleRamp ramp(&handles);
  ramp.setGeometry(30, 110, 240, 48);
  ramp.positions = {.5f};
  ramp.show();
  bts::CompareRampEditor curve(&handles);
  curve.setGeometry(30, 200, 240, 100);
  curve.show();
  app.processEvents();
  for (QWidget *widget : {static_cast<QWidget *>(&gradient),
                          static_cast<QWidget *>(&ramp),
                          static_cast<QWidget *>(&curve)})
  {
    const auto visual = bts::slider_handles(widget).at(widget == &curve ? 2 : 0);
    const auto global = widget->mapToGlobal(visual.center() +
                                            QPointF(visual.width() * .75, visual.height() * .75));
    const auto before = valueSlider.value();
    const auto rampBefore = ramp.positions;
    const auto curveBefore = curve.points;
    send(&handles, QEvent::MouseButtonPress, global);
    assert(valueSlider.value() == before && ramp.positions == rampBefore &&
           curve.points == curveBefore);
    send(&handles, QEvent::MouseMove, global + QPointF(20, 10));
    if (widget == &gradient)
      assert(valueSlider.value() > before);
    if (widget == &ramp)
      assert(ramp.positions[0] > .5f);
    if (widget == &curve)
      assert(curve.points != curveBefore);
    send(&handles, QEvent::MouseButtonRelease, global + QPointF(20, 10));
  }
}
