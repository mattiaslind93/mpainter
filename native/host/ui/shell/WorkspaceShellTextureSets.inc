// SPDX-License-Identifier: GPL-3.0-or-later
// The inspector splitter and the Texture Sets panel. Part of the WorkspaceShell constructor
// (WorkspaceShell.cc), included in order inside its body; it shares that function's locals and is
// not a standalone file.
inspector_splitter_ = splitter(Qt::Vertical, workspace_splitter_, "inspectorSplitter");
workspace_splitter_->addWidget(inspector_splitter_);
inspector_splitter_->setMinimumWidth(280);
workspace_splitter_->setStretchFactor(0, 1);
workspace_splitter_->setStretchFactor(1, 0);
auto *texture_panel = new QWidget;
texture_panel->setObjectName("textureSetPanel");
auto *texture_layout = column(texture_panel);
auto *set_header = header(texture_panel, "Texture sets");
auto *set_settings = new QToolButton(set_header);
set_settings->setObjectName("textureSetListSettings");
set_settings->setText("Settings");
bts::theme::grid::flat_field(set_settings);
set_settings->setToolTip("Texture Sets settings");
set_header->layout()->addWidget(set_settings);
texture_layout->addWidget(set_header);
texture_sets_ = new EmptyList("No texture sets", texture_panel);
texture_sets_->setObjectName("textureSets");
texture_sets_->setToolTip("Uncheck a Texture Set to hide and unload it; check to reload");
connect(texture_sets_, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
  if (item->data(Qt::CheckStateRole).isValid() && callbacks_.residency_changed)
    callbacks_.residency_changed(
        item->data(Qt::UserRole).toUInt(), 0, item->checkState() == Qt::Checked);
});
auto *rename_set = new QAction(this);
rename_set->setObjectName("renameTextureSet");
connect(rename_set, &QAction::triggered, this, [this, rename_set] {
  const auto values = rename_set->data().toMap();
  if (callbacks_.texture_set_renamed)
    callbacks_.texture_set_renamed(values["uid"].toUInt(), values["name"].toString());
});
new NameListShortcuts(texture_sets_);
auto *set_names = new TextureSetNameDelegate(texture_sets_);
texture_sets_->setItemDelegate(set_names);
texture_sets_->setEditTriggers(QAbstractItemView::DoubleClicked |
                               QAbstractItemView::EditKeyPressed);
set_names->renamed = [this](const QModelIndex &index, const QString &name) {
  const auto uid = index.data(Qt::UserRole).toUInt();
  QTimer::singleShot(0, this, [this, uid, name] {
    if (callbacks_.texture_set_renamed)
      callbacks_.texture_set_renamed(uid, name);
  });
};
texture_sets_->setSelectionMode(QAbstractItemView::SingleSelection);
texture_sets_->setAccessibleName("Texture set selection");
texture_sets_->setEnabled(bool(callbacks_.texture_set_selected));
if (!callbacks_.texture_set_selected) {
  texture_sets_->setToolTip("Texture set selection is unavailable.");
}
texture_layout->addWidget(texture_sets_, 1);
uv_tiles_ = new QTreeWidget(texture_panel);
uv_tiles_->setObjectName("uvTiles");
uv_tiles_->setHeaderHidden(true);
connect(uv_tiles_, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int) {
  const int tile = item->data(0, Qt::UserRole).toInt();
  if (tile && texture_sets_->currentItem() && callbacks_.residency_changed)
    callbacks_.residency_changed(texture_sets_->currentItem()->data(Qt::UserRole).toUInt(),
                                 tile,
                                 item->checkState(0) == Qt::Checked);
});
uv_tiles_->setMaximumHeight(100);
uv_tiles_->hide();
texture_layout->addWidget(uv_tiles_);
// The list is as tall as its whole rows (36 px each: the 28 px shader button and 4 px
// above and below), at most six, then it scrolls. So no row is ever cut by the
// list's edge, and the settings under it get the rest of the column (C-P2-35).
const auto fit_set_list = [this, texture_panel, set_header] {
  QTimer::singleShot(0, texture_panel, [this, texture_panel, set_header] {
    const int rows = std::clamp(texture_sets_->count(), 1, 6);
    const int list =
        rows * bts::theme::grid::kListRowH + 2 * texture_sets_->frameWidth();
    texture_sets_->setFixedHeight(list);
    int panel = set_header->sizeHint().height() + list;
    if (!uv_tiles_->isHidden())
      panel += uv_tiles_->maximumHeight() + texture_panel->layout()->spacing();
    const QMargins margins = texture_panel->layout()->contentsMargins();
    // Fixed, not just capped: the splitter under it (textureSetsPage) otherwise gives the
    // panel less than its whole rows (it ended 6 px short, so the second shader button lost
    // its bottom edge and corner radius, C-P2-35).
    texture_panel->setFixedHeight(panel + texture_panel->layout()->spacing() + margins.top() +
                                  margins.bottom());
  });
};
for (QAbstractItemModel *model : {texture_sets_->model(), uv_tiles_->model()}) {
  connect(model, &QAbstractItemModel::rowsInserted, texture_panel, fit_set_list);
  connect(model, &QAbstractItemModel::rowsRemoved, texture_panel, fit_set_list);
  connect(model, &QAbstractItemModel::modelReset, texture_panel, fit_set_list);
}
fit_set_list();
// Heading and rows on the panel's columns, from the pane width (and the list's own
// viewport, which shrinks when its scrollbar appears). No timers.
new bts::ResizeHook(texture_panel, [this] { apply_texture_set_columns(); });
new bts::ResizeHook(texture_sets_->viewport(), [this] { apply_texture_set_columns(); });
