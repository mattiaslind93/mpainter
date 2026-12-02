// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The pieces of the Layers tab that sit between the actions and the layer list and
// have to start on label_left and end on line_right at every width (C-P2-33): the
// Base Color combo row and the Main / Blend materials bar. Both use
// follow_page_columns(), so there is one mechanism and one set of edges.
#include "Theme.hh"
#include <QBoxLayout>
#include <QComboBox>
#include <QEvent>
#include <QLabel>
#include <QLayout>
#include <QObject>
#include <QPointer>
#include <QToolButton>
#include <QWidget>
#include <algorithm>
namespace bts {
// Sets the side margins of `layout` (the layout of `host`) so that its content spans
// label_left .. line_right of theme::grid::responsive(page width), measured on `page`
// from where `host` really sits. Whatever margins, SidePadding and cap sit between the
// page and `host`, the content lands on the same two edges as the rows of Properties
// and the layer list. The margins depend on the host's position and width only, never
// on the layout's own margins, so applying them does not move the host.
class PageColumnsFollower final : public QObject {
 public:
  PageColumnsFollower(QWidget *page, QWidget *host, QLayout *layout)
      : QObject(host), page_(page), host_(host), layout_(layout)
  {
    host->installEventFilter(this);
    apply();
  }
  void apply()
  {
    if (!page_ || !host_ || !layout_ || !host_->isVisibleTo(page_))
      return;
    const auto m = theme::grid::responsive(page_->width());
    const int x0 = host_->mapTo(page_, QPoint(0, 0)).x();
    const int left = std::max(0, m.label_left - x0);
    const int right = std::max(0, x0 + host_->width() - m.line_right);
    auto margins = layout_->contentsMargins();
    if (margins.left() == left && margins.right() == right)
      return;
    margins.setLeft(left);
    margins.setRight(right);
    layout_->setContentsMargins(margins);
  }

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (watched == host_ && (event->type() == QEvent::Resize || event->type() == QEvent::Move ||
                             event->type() == QEvent::Show))
      apply();
    return QObject::eventFilter(watched, event);
  }

 private:
  QPointer<QWidget> page_, host_;
  QPointer<QLayout> layout_;
};
inline void follow_page_columns(QWidget *page, QWidget *host, QLayout *layout)
{
  new PageColumnsFollower(page, host, layout);
}
struct LayeringBar {
  QWidget *bar = nullptr;
  QComboBox *stack = nullptr;
  QToolButton *settings = nullptr, *export_button = nullptr, *import_button = nullptr;
  QLabel *note = nullptr;
};
// The Main / Blend materials / Parameters bar, inserted at index 1 of `layers`, the
// layout of the Layers page.
inline LayeringBar make_layering_bar(QBoxLayout &layers)
{
  LayeringBar out;
  auto *page = layers.parentWidget();
  out.bar = new QWidget(page);
  out.bar->setObjectName("materialLayeringControls");
  auto *layout = new QVBoxLayout(out.bar);
  layout->setContentsMargins(0, 2, 0, 2);
  auto *line = new QHBoxLayout;
  out.stack = new QComboBox(out.bar);
  theme::grid::flat_field(out.stack);
  out.stack->setObjectName("materialOpacitySubstack");
  out.stack->addItem("Main", -1);
  for (int i = 0; i < 3; ++i)
    out.stack->addItem(QString("Opacity %1").arg(i + 1), i);
  line->addWidget(out.stack, 1);
  out.settings = new QToolButton(out.bar);
  out.settings->setObjectName("editUniformMaterialLayering");
  out.settings->setText("Blend materials…");
  theme::grid::flat_field(out.settings);
  line->addWidget(out.settings);
  layout->addLayout(line);
  out.export_button = new QToolButton(out.bar);
  out.export_button->setObjectName("exportMaterialLayerParameters");
  out.export_button->setText("Export…");
  out.import_button = new QToolButton(out.bar);
  out.import_button->setObjectName("importMaterialLayerParameters");
  out.import_button->setText("Import…");
  // "Parameters" starts on the label line and Import… ends on the button line
  // (C-P3-27); Export and Import keep their own width, 28 px high like the rest.
  auto *transfer = new QHBoxLayout;
  transfer->setSpacing(4);
  auto *transfer_label = new QLabel("Parameters", out.bar);
  transfer_label->setProperty("help", true);
  transfer->addWidget(transfer_label);
  transfer->addStretch(1);
  for (auto *button : {out.export_button, out.import_button}) {
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setProperty("plain", true);
    button->setFixedHeight(theme::grid::kControlH);
    transfer->addWidget(button);
  }
  layout->addLayout(transfer);
  out.note = new QLabel(out.bar);
  out.note->setWordWrap(true);
  out.note->setObjectName("materialLayeringScope");
  layout->addWidget(out.note);
  layers.insertWidget(1, out.bar);
  follow_page_columns(page, out.bar, layout);
  return out;
}
}  // namespace bts
