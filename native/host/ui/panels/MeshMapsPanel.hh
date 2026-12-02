// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "TextureDocument.hh"
#include <QWidget>
#include <functional>
class QTreeWidget;
class QPushButton;
namespace bts {
class MeshMapsPanel final : public QWidget {
 public:
  explicit MeshMapsPanel(QWidget *parent = nullptr);
  void synchronize(const TextureSet *);
  std::function<void()> bake;
  std::function<void(int)> remove, inspect;

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

 private:
  // The name column is as wide as its longest name, the remove column is the 28 px
  // button column, and the map name takes the rest (C-P2-40).
  void fit_columns();
  QTreeWidget *maps_ = nullptr;
  QPushButton *bake_ = nullptr;
  QString signature_;
};
}  // namespace bts
