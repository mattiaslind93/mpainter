// SPDX-License-Identifier: GPL-3.0-or-later
#include "Theme.hh"
#pragma once
#include <QFrame>
#include <QKeySequence>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <functional>
namespace bts {
class EmptyProjectView final : public QFrame {
 public:
  std::function<void()> new_requested, open_requested;
  explicit EmptyProjectView(QWidget *parent) : QFrame(parent)
  {
    setObjectName("emptyProjectView");
    setStyleSheet(
        bts::theme::qss("#emptyProjectView{background:@Surface@;border:1px solid @Border@}"));
    auto *layout = new QVBoxLayout(this);
    const QString new_shortcut = QKeySequence(QKeySequence::New).toString(QKeySequence::NativeText);
    auto *label = new QLabel(
        QStringLiteral("No project – File → New (%1) / File → Open").arg(new_shortcut), this);
    label->setObjectName("emptyProjectMessage");
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);
    auto *buttons = new QHBoxLayout;
    auto *create = new QPushButton("New project…", this),
         *open = new QPushButton("Open project…", this);
    create->setObjectName("emptyProjectNew");
    open->setObjectName("emptyProjectOpen");
    buttons->addWidget(create);
    buttons->addWidget(open);
    layout->addLayout(buttons);
    connect(create, &QPushButton::clicked, this, [this] {
      if (new_requested)
        new_requested();
    });
    connect(open, &QPushButton::clicked, this, [this] {
      if (open_requested)
        open_requested();
    });
  }
};
}  // namespace bts
