// SPDX-License-Identifier: GPL-3.0-or-later
#include "MeshMapsPanel.hh"
#include "Glyph.hh"
#include "OverlayScroll.hh"
#include "SettingsColumns.hh"
#include "Theme.hh"
#include <QEvent>
#include <QFontMetrics>
#include <QHeaderView>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
namespace bts {
// One source for the thumbnail: the icon size the view reserves and the image
// that is built for it must agree, or the view rescales and blurs the result.
namespace {
constexpr int thumbnail_side = 36;
}
MeshMapsPanel::MeshMapsPanel(QWidget *parent) : QWidget(parent)
{
  setObjectName("meshMapsPanel");
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 4, 0, 0);
  layout->addWidget(bts::texture_set_heading("Mesh maps", this));
  bake_ = new QPushButton("Bake mesh maps…", this);
  bake_->setObjectName("bakeMeshMaps");
  layout->addWidget(bake_);
  connect(bake_, &QPushButton::clicked, this, [this] {
    if (bake)
      bake();
  });
  maps_ = new QTreeWidget(this);
  maps_->setObjectName("meshMapResources");
  maps_->setColumnCount(3);
  maps_->setHeaderHidden(true);
  maps_->setRootIsDecorated(false);
  maps_->setIconSize({thumbnail_side, thumbnail_side});
  maps_->setMinimumHeight(160);
  // No frame, so the viewport's edges are the panel's (label_left and line_right), and
  // fit_columns() sets every column: ResizeToContents measured the 36 px thumbnail and
  // cut every name to "Nor...", and the remove column followed the view's own width
  // instead of the button column.
  maps_->setStyleSheet("QTreeWidget { border: none; }");
  maps_->header()->setStretchLastSection(false);
  maps_->header()->setSectionResizeMode(QHeaderView::Fixed);
  maps_->setColumnWidth(2, bts::theme::grid::kButtonSize);
  maps_->viewport()->installEventFilter(this);
  // The columns always add up to the viewport; a sideways scrollbar only ate rows (C-P3-41).
  maps_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  // The tree's own scrollbar took 8 px of the viewport and moved the × off the button
  // column's centre (C-P3-38); the overlay bar floats over the rows instead.
  bts::overlay_scrollbar(maps_);
  layout->addWidget(maps_);
  connect(maps_, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item, int) {
    if (item->data(0, Qt::UserRole + 1).toBool() && inspect)
      inspect(item->data(0, Qt::UserRole).toInt());
  });
}
bool MeshMapsPanel::eventFilter(QObject *watched, QEvent *event)
{
  if (watched == maps_->viewport() && event->type() == QEvent::Resize)
    fit_columns();
  return QWidget::eventFilter(watched, event);
}
void MeshMapsPanel::fit_columns()
{
  namespace g = bts::theme::grid;
  const int width = maps_->viewport()->width();
  if (width <= 0)
    return;
  // Thumbnail, 4 px, the name, and the view's 3 px margin on both sides.
  int names = 0;
  const QFontMetrics metrics(maps_->font());
  for (int i = 0; i < maps_->topLevelItemCount(); ++i)
    names = std::max(names, metrics.horizontalAdvance(maps_->topLevelItem(i)->text(0)));
  const int first = std::min(thumbnail_side + g::kButtonGap + names + 6 + g::kButtonGap,
                             std::max(0, width - g::kButtonSize));
  maps_->setColumnWidth(0, first);
  maps_->setColumnWidth(2, g::kButtonSize);
  maps_->setColumnWidth(1, std::max(0, width - first - g::kButtonSize));
}
void MeshMapsPanel::synchronize(const TextureSet *set)
{
  bake_->setEnabled(set && set->uniform_editable);
  QString key = set ? set->id.toString() : QString("none");
  if (set)
    for (const auto &map : set->mesh_maps) {
      if (map)
        for (const auto &[tile, plane] : map->tiles)
          key += QString::number(tile) + QString::fromStdString(plane.hash);
    }
  if (key == signature_)
    return;
  signature_ = key;
  maps_->clear();
  for (int role = 0; role < 7; ++role) {
    const auto *map = set && set->mesh_maps[role] ? &*set->mesh_maps[role] : nullptr;
    auto *item = new QTreeWidgetItem(maps_,
                                     {QString::fromLatin1(mesh_map_names[role]),
                                      map ? QString::fromStdString(map->name) : "None"});
    item->setData(0, Qt::UserRole, role);
    item->setData(0, Qt::UserRole + 1, bool(map));
    item->setToolTip(1,
                     map ? QString("%1 — %2/%3 UV tiles")
                               .arg(item->text(1))
                               .arg(map->tiles.size())
                               .arg(set->tiles.size()) :
                           QString("Not assigned"));
    item->setSizeHint(0, {0, 42});
    if (map && !map->tiles.empty() && map->tiles.begin()->second.pixels) {
      const auto &data = *map->tiles.begin()->second.pixels;
      // Sample into the map's own proportions and letterbox the rest, so a map that
      // is not square is no longer stretched to fill the icon. The image is built at
      // the screen's pixel ratio so the thumbnail stays sharp on a Retina display.
      const qreal ratio = std::max(qreal(1), devicePixelRatioF());
      const int side = int(std::lround(thumbnail_side * ratio));
      const int source_w = std::max(1, int(data.resolution)),
                source_h = std::max(1, int(data.height));
      int w = side, h = side;
      if (source_w > source_h)
        h = std::max(1, int(std::lround(double(side) * source_h / source_w)));
      else if (source_h > source_w)
        w = std::max(1, int(std::lround(double(side) * source_w / source_h)));
      const int ox = (side - w) / 2, oy = (side - h) / 2;
      QImage image(side, side, QImage::Format_RGB32);
      image.fill(QColor(bts::theme::Surface));
      for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
          const auto sx = std::size_t(std::int64_t(x) * source_w / w),
                     sy = std::size_t(std::int64_t(h - 1 - y) * source_h / h);
          const auto i = (sy * std::size_t(source_w) + sx) * 4;
          image.setPixel(ox + x,
                         oy + y,
                         qRgb(qRound(255 * std::clamp(data.rgba[i], 0.f, 1.f)),
                              qRound(255 * std::clamp(data.rgba[i + 1], 0.f, 1.f)),
                              qRound(255 * std::clamp(data.rgba[i + 2], 0.f, 1.f))));
        }
      image.setDevicePixelRatio(ratio);
      item->setIcon(0, QPixmap::fromImage(image));
    }
    auto *button = new QToolButton(maps_);
    button->setObjectName("meshMapRemove");
    button->setIcon(icon(Glyph::Close));
    button->setIconSize(QSize(bts::theme::RowIconPx, bts::theme::RowIconPx));
    button->setEnabled(map);
    button->setToolTip("Remove mesh map");
    // Without a fixed size the themed padding made this button as wide as the name
    // beside it. Keep it a small square that matches the row.
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus);
    button->setFixedSize(bts::theme::grid::kButtonSize, bts::theme::grid::kButtonSize);
    maps_->setItemWidget(item, 2, button);
    connect(button, &QToolButton::clicked, this, [this, role] {
      if (remove)
        remove(role);
    });
  }
  fit_columns();
}
}  // namespace bts
