// SPDX-License-Identifier: GPL-3.0-or-later
namespace {
int verify_shelf_navigation(WorkspaceShell &shell,
                            const TextureSet &set,
                            const QString &directory,
                            const int &applications)
{
  AssetCatalog catalog(directory + "/library");
  QImage image(8, 8, QImage::Format_RGB32);
  image.fill(QColor("#668899"));
  QByteArray png;
  QBuffer buffer(&png);
  buffer.open(QIODevice::WriteOnly);
  if (!image.save(&buffer, "PNG"))
    qFatal("Shelf fixture encoding failed");
  const auto add = [&](QString name, QString usage, AssetScope scope) {
    StudioAsset asset;
    asset.name = name;
    asset.filename = name + ".png";
    asset.usages = {usage};
    asset.bytes = png;
    asset.scope = scope;
    catalog.add(std::move(asset));
  };
  const QStringList usages{"alpha",
                           "grunge",
                           "procedural",
                           "texture",
                           "hardsurface",
                           "skin",
                           "filter",
                           "brush",
                           "particle",
                           "tool",
                           "material",
                           "smartmaterial",
                           "smartmask",
                           "environment",
                           "colorprofile"};
  for (int i = usages.size() - 1; i >= 0; --i)
    if (i != 11 && i != 12)
      add(QString("Fixture %1").arg(i, 2, 10, QChar('0')), usages[i], AssetScope::Session);
  {
    const auto source = std::find_if(
        catalog.assets().begin(), catalog.assets().end(), [](const auto &asset) {
          return asset.usages.contains("material");
        });
    auto themed = *source;
    themed.id = QUuid::createUuid();
    themed.name = "Thematic Skin material";
    themed.search_terms.append("skin");
    catalog.add(std::move(themed));
  }
  {
    TextureSet preset;
    TextureLayer child, folder;
    child.kind = LayerKind::Fill;
    child.depth = 1;
    folder.kind = LayerKind::Folder;
    child.parent = folder.id;
    preset.layers = {child, folder};
    StudioAsset themed;
    themed.name = "Thematic Skin smartmaterial";
    themed.filename = "thematic.btsmaterial";
    themed.usages = {"smartmaterial"};
    themed.search_terms = {"skin"};
    themed.bytes = write_material_preset(capture_material_folder(preset, folder.id));
    catalog.add(std::move(themed));
  }
  add("Project fixture", "texture", AssetScope::Project);
  add("User fixture", "texture", AssetScope::User);
  shell.set_asset_catalog(&catalog);
  auto *categories = shell.findChild<QListWidget *>("shelfCategories"),
       *assets = shell.findChild<QListWidget *>("shelfAssets");
  auto *query = shell.findChild<QLineEdit *>("shelfSearch");
  auto *chip = shell.findChild<QToolButton *>("shelfCategoryChip"),
       *reset = shell.findChild<QToolButton *>("resetShelfFilters");
  auto *scope = shell.findChild<QComboBox *>("shelfLibraryScope");
  if (!categories || !assets || !query || !chip || !reset || !scope)
    qFatal("Shelf navigation controls missing");
  auto *layers = shell.findChild<QListWidget *>("layerStack");
  const auto selection = layers->currentItem() ? layers->currentItem()->data(Qt::UserRole) :
                                                 QVariant{};
  const auto selected_layer = set.selected_layer;
  QJsonArray results;
  for (int row = 0; row < categories->count(); ++row) {
    // Categories with no resource kind behind them are greyed out and cannot be
    // selected: unsupported_shelf_categories().
    if (!categories->item(row)->flags().testFlag(Qt::ItemIsEnabled)) {
      if (shelf_category_supported(categories->item(row)->text()))
        qFatal("Supported shelf category is disabled");
      results.append(
          QJsonObject{{"category", categories->item(row)->text()}, {"unsupported", true}});
      continue;
    }
    query->setText("unmatched query");
    categories->setCurrentRow(row == 0 ? 1 : 0);
    categories->setCurrentRow(row);
    QApplication::processEvents();
    const auto category = categories->currentItem()->text();
    if (!query->text().isEmpty() || reset->isEnabled() || chip->isHidden() != (category == "All"))
      qFatal("Shelf category filter state differs");
    if (category == "Project" &&
        chip->width() < chip->fontMetrics().horizontalAdvance(chip->text()) + 4)
      qFatal("Shelf Project chip unnecessarily truncates text");
    if (category != "All" && !chip->accessibleName().endsWith(category))
      qFatal("Shelf filter chip label differs");
    if (scope->currentIndex() != (category == "Project" ? 3 : 0))
      qFatal("Shelf category scope differs");
    QString previous;
    bool fixture = false;
    for (int i = 0; i < assets->count(); ++i) {
      const auto name = assets->item(i)->text();
      if (!previous.isEmpty() && QString::compare(previous, name, Qt::CaseInsensitive) > 0)
        qFatal("Shelf grid is not alphabetically sorted");
      previous = name;
      fixture |= name.startsWith("Fixture ");
    }
    if (row >= 2 && row < 17 && row != 13 && row != 14 && !fixture)
      qFatal("Shelf resource role missing from category");
    if ((row == 13 || row == 14) && !assets->count())
      qFatal("Shelf builtin preset category empty");
    if (category == "Skin" &&
        assets->findItems("Thematic Skin material", Qt::MatchExactly).size() != 1)
      qFatal("Shelf Skin lost material theme");
    if (category == "Skin" &&
        assets->findItems("Thematic Skin smartmaterial", Qt::MatchExactly).size() != 1)
      qFatal("Shelf Skin lost smart-material theme");
    if (category == "Project" &&
        (assets->count() != 2 ||
         assets->findItems("Project fixture", Qt::MatchExactly).size() != 1 ||
         assets->findItems("A Fixture baked AO", Qt::MatchExactly).size() != 1))
      qFatal("Shelf project scope leaked other resources");
    if (applications || set.selected_layer != selected_layer ||
        (layers->currentItem() ? layers->currentItem()->data(Qt::UserRole) : QVariant{}) !=
            selection)
      qFatal("Shelf browsing changed layer selection");
    results.append(QJsonObject{{"category", category},
                               {"resources", assets->count()},
                               {"query_cleared", true},
                               {"reset_disabled", true}});
  }
  const auto choose = [&](QString name) {
    const auto items = categories->findItems(name, Qt::MatchExactly);
    if (items.size() != 1)
      qFatal("Shelf category missing");
    categories->setCurrentItem(items.front());
  };
  choose("Textures");
  query->setText("Fixture");
  if (!reset->isEnabled())
    qFatal("Shelf reset did not enable for query");
  reset->click();
  if (categories->currentRow() != 0 || !query->text().isEmpty() || reset->isEnabled() ||
      !chip->isHidden())
    qFatal("Shelf reset failed");
  choose("Project");
  assets->setCurrentItem(assets->findItems("Project fixture", Qt::MatchExactly).front());
  const auto chosen_asset = assets->currentItem()->data(Qt::UserRole);
  if (!shell.findChild<QWidget *>("assetShelf")->grab().save(directory + "/shelf-project.png"))
    qFatal("Shelf capture failed");
  chip->click();
  if (!assets->currentItem() || assets->currentItem()->data(Qt::UserRole) != chosen_asset)
    qFatal("Shelf forgot selected resource while browsing");
  if (categories->currentRow() != 0 || !chip->isHidden())
    qFatal("Shelf chip removal failed");
  scope->setCurrentIndex(4);
  if (assets->count() != 1 || assets->item(0)->text() != "User fixture")
    qFatal("Shelf user scope differs");
  scope->setCurrentIndex(2);
  if (assets->count() != 14)
    qFatal("Shelf session resource count differs");
  for (int i = 0; i < assets->count(); ++i)
    if (!assets->item(i)->text().startsWith("Fixture ") &&
        assets->item(i)->text() != "Thematic Skin smartmaterial")
      qFatal("Shelf session scope leaked resources");
  AssetCatalog reopened(directory + "/library");
  reopened.load_user_library();
  int persistent = 0;
  for (const auto &asset : reopened.assets())
    if (asset.scope == AssetScope::User)
      ++persistent;
  if (persistent != 1)
    qFatal("Shelf user import did not persist");
  bool locations_checked = false;
  QTimer::singleShot(0, &shell, [&] {
    auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
    if (!dialog || dialog->objectName() != "shelfPreferencesDialog")
      qFatal("Shelf Preferences did not open");
    auto *tabs = dialog->findChild<QTabWidget *>("preferencesSections");
    if (!tabs || tabs->tabText(0) != "Assets")
      qFatal("Shelf Preferences section missing");
    auto *user_path = dialog->findChild<QLineEdit *>("userAssetsDirectory");
    auto *browse = dialog->findChild<QPushButton *>("browseUserAssetsDirectory");
    auto *applies = dialog->findChild<QLabel *>("userAssetsAppliesToNewProjects");
    if (!user_path || user_path->isReadOnly() || user_path->text().isEmpty())
      qFatal("User assets path is not editable");
    if (!browse || !browse->isEnabled())
      qFatal("User assets Browse is missing");
    if (!applies || applies->text() != "Applies to new projects.")
      qFatal("Applies to new projects hint missing");
    auto *builtin = dialog->findChild<QLabel *>("builtinAssetsLocation");
    if (!builtin || builtin->text().isEmpty())
      qFatal("Built-in assets location should be plain text");
    for (auto *field : tabs->widget(0)->findChildren<QLineEdit *>())
      if (field != user_path)
        qFatal("Built-in assets path must not be a field");
    locations_checked = true;
    dialog->reject();
  });
  show_preferences(
      &shell, directory + "/library", true, ViewportClipping{}, [](ViewportClipping) {});
  if (!locations_checked)
    qFatal("Shelf location check did not execute");
  QFile proof(directory + "/shelf-navigation.json");
  if (!proof.open(QIODevice::WriteOnly))
    qFatal("Shelf proof cannot be saved");
  proof.write(QJsonDocument(QJsonObject{{"categories", results},
                                        {"project_scope", true},
                                        {"user_assets_applies_to_new_projects", true},
                                        {"baked_project_scope_and_sort", true},
                                        {"user_scope_and_reload", true},
                                        {"session_scope", true},
                                        {"chip_removal", true},
                                        {"layer_selection_unchanged", true},
                                        {"resource_selection_remembered", true},
                                        {"skin_thematic_across_types", true},
                                        {"no_resource_applied_by_browsing", applications == 0},
                                        {"locale", QLocale().name()}})
                  .toJson());
  shell.set_asset_catalog(nullptr);
  return 0;
}
}  // namespace
