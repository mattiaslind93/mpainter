// SPDX-License-Identifier: GPL-3.0-or-later
#include "DialogFade.hh"
#include "Theme.hh"
#include "NumericLocale.hh"
#include "Preferences.hh"
#include "BlendLibraryPreferences.hh"
#include "HostSettings.hh"
#include <QFileDialog>
#include <QListWidget>
#include <QHBoxLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QDir>
#include <QFileInfo>
#include <QFocusEvent>
#include <QResizeEvent>
#include <QStandardPaths>
#include <atomic>
#include <algorithm>
#include <stdexcept>
#include <limits>
namespace bts {
bool load_trackball_navigation()
{
  auto settings = bts::host_settings("Preferences");
  return settings->value("Viewport/trackball", false).toBool();
}
void save_trackball_navigation(bool enabled)
{
  auto settings = bts::host_settings("Preferences");
  settings->setValue("Viewport/trackball", enabled);
  settings->sync();
}
ReferenceImagePreferences load_reference_image_preferences()
{
  auto settings = bts::host_settings("Preferences");
  ReferenceImagePreferences result;
  result.enabled = settings->value("Viewport/referenceImageEnabled", false).toBool();
  result.path = settings->value("Viewport/referenceImagePath").toString();
  result.center_x = settings->value("Viewport/referenceImageCenterX", 0.5).toDouble();
  result.center_y = settings->value("Viewport/referenceImageCenterY", 0.5).toDouble();
  result.vertical_extent = std::clamp(
      settings->value("Viewport/referenceImageVerticalExtent", 1.15).toDouble(), 0.01, 10000.0);
  return result;
}
void save_reference_image_preferences(const ReferenceImagePreferences &preferences)
{
  auto settings = bts::host_settings("Preferences");
  settings->setValue("Viewport/referenceImageEnabled", preferences.enabled);
  settings->setValue("Viewport/referenceImagePath", preferences.path);
  settings->setValue("Viewport/referenceImageCenterX", preferences.center_x);
  settings->setValue("Viewport/referenceImageCenterY", preferences.center_y);
  settings->setValue("Viewport/referenceImageVerticalExtent", preferences.vertical_extent);
  settings->sync();
}
ViewportClipping load_viewport_clipping()
{
  auto settings = bts::host_settings("Preferences");
  ViewportClipping value{settings->value("Viewport/clipStart", .01).toDouble(),
                         settings->value("Viewport/clipEnd", 1000.).toDouble()};
  return value.valid() ? value : ViewportClipping{};
}
QString default_user_assets_directory()
{
  auto root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
  if (root.isEmpty())
    root = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
  return QDir(root).absoluteFilePath("shelf");
}

QString user_assets_directory()
{
  auto settings = bts::host_settings("Preferences");
  const auto saved = settings->value("Assets/userDirectory").toString();
  const QFileInfo info(saved);
  if (info.isAbsolute() && info.isDir())
    return info.canonicalFilePath();
  return default_user_assets_directory();
}

void save_user_assets_directory(const QString &path)
{
  QString chosen = path.trimmed();
  if (chosen.isEmpty())
    chosen = default_user_assets_directory();
  const QString fallback = QDir(default_user_assets_directory()).absolutePath();
  QFileInfo info(chosen);
  if (!info.isAbsolute())
    throw std::invalid_argument("Choose an absolute, existing folder for user assets");
  if (!info.exists() && QDir(info.absoluteFilePath()).absolutePath() == fallback) {
    if (!QDir().mkpath(info.absoluteFilePath()))
      throw std::runtime_error("Could not create the default user assets folder");
    info = QFileInfo(info.absoluteFilePath());
  }
  if (!info.isDir())
    throw std::invalid_argument("Choose an absolute, existing folder for user assets");
  auto settings = bts::host_settings("Preferences");
  settings->setValue("Assets/userDirectory", info.canonicalFilePath());
  settings->sync();
  if (settings->status() != QSettings::NoError)
    throw std::runtime_error("Could not save the user assets directory");
}


class ElidedPathEdit final : public QLineEdit {
 public:
  explicit ElidedPathEdit(const QString &path, QWidget *parent) : QLineEdit(parent)
  {
    set_path(path);
  }
  QString path() const
  {
    return path_;
  }
  void set_path(const QString &path)
  {
    path_ = path;
    setToolTip(path_);
    apply_elide();
  }

 protected:
  void resizeEvent(QResizeEvent *event) override
  {
    QLineEdit::resizeEvent(event);
    if (!hasFocus())
      apply_elide();
  }
  void focusInEvent(QFocusEvent *event) override
  {
    QLineEdit::focusInEvent(event);
    QLineEdit::setText(path_);
    end(false);
  }
  void focusOutEvent(QFocusEvent *event) override
  {
    const auto typed = text().trimmed();
    if (!typed.isEmpty())
      path_ = typed;
    setToolTip(path_);
    QLineEdit::focusOutEvent(event);
    apply_elide();
  }

 private:
  QString path_;
  void apply_elide()
  {
    // The home folder reads as ~ and the middle is elided, so both the start
    // and the folder name stay visible (C-P3-7). The tooltip has the full path.
    const int width = std::max(0, contentsRect().width() - 4);
    QString display = QDir::toNativeSeparators(path_);
    const QString home = QDir::toNativeSeparators(QDir::homePath());
    if (!home.isEmpty() && display.startsWith(home) &&
        (display.size() == home.size() || display[home.size()] == QDir::separator()))
      display = "~" + display.mid(home.size());
    const auto shown = fontMetrics().elidedText(display, Qt::ElideMiddle, width);
    if (QLineEdit::text() != shown)
      QLineEdit::setText(shown);
  }
};

void show_preferences(QWidget *parent,
                      const QString &shelf,
                      bool project_open,
                      ViewportClipping current,
                      std::function<void(ViewportClipping)> preview)
{
  QDialog dialog(parent);
  (void)shelf;
  dialog.setObjectName("shelfPreferencesDialog");
  dialog.setWindowTitle("Preferences");
  dialog.resize(600, 340);
  // Wrapped help text reports a tiny minimum, so the layout alone let the
  // Material libraries and Viewport help be cut. Every tab fits at this size.
  dialog.setMinimumSize(560, 340);
  auto *layout = new QVBoxLayout(&dialog);
  auto *tabs = new QTabWidget(&dialog);
  tabs->setObjectName("preferencesSections");
  layout->addWidget(tabs);
  auto *shelf_page = new QWidget(tabs);
  auto *shelf_layout = new QFormLayout(shelf_page);
  tabs->addTab(shelf_page, "Assets");
  shelf_layout->addRow(new QLabel("Asset locations", shelf_page));
  auto *user_field = new QWidget(shelf_page);
  auto *user_field_layout = new QVBoxLayout(user_field);
  user_field_layout->setContentsMargins(0, 0, 0, 0);
  user_field_layout->setSpacing(2);
  auto *user_row = new QWidget(user_field);
  auto *user_layout = new QHBoxLayout(user_row);
  user_layout->setContentsMargins(0, 0, 0, 0);
  auto *user_path = new ElidedPathEdit(user_assets_directory(), user_row);
  user_path->setObjectName("userAssetsDirectory");
  auto *user_browse = new QPushButton("Browse…", user_row);
  user_browse->setObjectName("browseUserAssetsDirectory");
  user_layout->addWidget(user_path, 1);
  user_layout->addWidget(user_browse);
  user_field_layout->addWidget(user_row);
  if (project_open) {
    auto *applies = new QLabel("Applies to new projects.", user_field);
    applies->setObjectName("userAssetsAppliesToNewProjects");
    applies->setStyleSheet(bts::theme::qss("color:@Muted@; font-size: 11px;"));
    user_field_layout->addWidget(applies);
  }
  shelf_layout->addRow("User assets", user_field);
  auto *builtin_path = new QLabel("Application generators and material presets", shelf_page);
  builtin_path->setObjectName("builtinAssetsLocation");
  builtin_path->setWordWrap(true);
  builtin_path->setTextInteractionFlags(Qt::TextSelectableByMouse);
  shelf_layout->addRow("Built-in", builtin_path);
  QObject::connect(user_browse, &QPushButton::clicked, &dialog, [user_path, &dialog] {
    const auto selected = QFileDialog::getExistingDirectory(
        &dialog, "User assets", user_path->path());
    if (!selected.isEmpty())
      user_path->set_path(selected);
  });
  auto *library_page = new QWidget(tabs);
  auto *library_layout = new QVBoxLayout(library_page);
  tabs->addTab(library_page, "Material libraries");
  auto *help = new QLabel(
      "Only paths you add here are indexed. Your Blender default Asset Library is never changed. Open them with File → Import → Browse Blender Asset Library…",
      library_page);
  help->setWordWrap(true);
  library_layout->addWidget(help);
  auto *libraries = new QListWidget(library_page);
  libraries->setObjectName("materialLibraryPaths");
  libraries->addItems(material_library_paths());
  library_layout->addWidget(libraries);
  for (int row = 0; row < libraries->count(); ++row) {
    auto *item = libraries->item(row);
    item->setToolTip(item->text());
    if (!QFileInfo(item->text()).exists()) {
      item->setForeground(QColor(bts::theme::Muted));
      item->setToolTip("Library is offline or missing: " + item->text());
    }
  }
  auto *library_row = new QHBoxLayout;
  auto *library_path = new QLineEdit(library_page);
  library_path->setObjectName("materialLibraryPath");
  library_path->setPlaceholderText("Absolute folder or .blend path");
  auto *library_browse = new QPushButton("Browse…", library_page);
  library_browse->setObjectName("browseMaterialLibrary");
  auto *library_add = new QPushButton("Add", library_page);
  library_add->setObjectName("addMaterialLibrary");
  auto *library_remove = new QPushButton("Remove", library_page);
  library_remove->setObjectName("removeMaterialLibrary");
  library_row->addWidget(library_path, 1);
  library_row->addWidget(library_browse);
  library_row->addWidget(library_add);
  library_row->addWidget(library_remove);
  library_layout->addLayout(library_row);
  auto *library_error = new QLabel(library_page);
  library_error->setObjectName("materialLibraryError");
  library_error->setStyleSheet(bts::theme::qss("color: @Error@"));
  library_error->setWordWrap(true);
  library_layout->addWidget(library_error);
  QObject::connect(library_browse, &QPushButton::clicked, &dialog, [&] {
    const auto selected = QFileDialog::getExistingDirectory(
        &dialog, "Material library", library_path->text());
    if (!selected.isEmpty())
      library_path->setText(selected);
  });
  QObject::connect(library_add, &QPushButton::clicked, &dialog, [&] {
    try {
      const auto path = validated_material_library_path(library_path->text());
      if (libraries->findItems(path, Qt::MatchExactly).isEmpty()) {
        libraries->addItem(path);
      }
      library_path->clear();
      library_error->clear();
    }
    catch (const std::exception &error) {
      library_error->setText(QString::fromUtf8(error.what()));
    }
  });
  QObject::connect(library_remove, &QPushButton::clicked, &dialog, [&] {
    delete libraries->takeItem(libraries->currentRow());
  });
  auto *viewport_page = new QWidget(tabs);
  auto *form = new QFormLayout(viewport_page);
  tabs->addTab(viewport_page, "Viewport");
  const auto number = [&](const char *name, double value) {
    auto *spin = new bts::NumericSpinBox(viewport_page);
    spin->setObjectName(name);
    spin->setLocale(QLocale::c());
    spin->setDecimals(3);
    spin->setSuffix(" m");
    spin->setRange(ViewportClipping::minimum_near, ViewportClipping::maximum_plane);
    spin->setValue(value);
    spin->setKeyboardTracking(false);
    return spin;
  };
  auto *clip_start = number("viewportClipStart", current.near_plane),
       *clip_end = number("viewportClipEnd", current.far_plane);
  clip_start->setSingleStep(.01);
  clip_end->setSingleStep(100);
  form->addRow("Clip start", clip_start);
  form->addRow("Clip end", clip_end);
  auto *hint = new QLabel(
      "Free orbit view only. Imported cameras retain their own clipping until you navigate.\nOrthographic depth spans ±Clip end around the view.",
      viewport_page);
  hint->setWordWrap(true);
  form->addRow(hint);
  auto *error = new QLabel(viewport_page);
  error->setObjectName("viewportClipError");
  error->setStyleSheet(bts::theme::qss("color:@Error@"));
  error->setWordWrap(true);
  form->addRow(error);
  auto *restore = new QPushButton("Restore viewport defaults", viewport_page);
  restore->setObjectName("restoreViewportClipping");
  form->addRow(restore);
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  layout->addWidget(buttons);
  const auto update = [&] {
    ViewportClipping value{clip_start->value(), clip_end->value()};
    const bool valid = value.valid();
    buttons->button(QDialogButtonBox::Ok)->setEnabled(valid);
    error->setText(valid ? QString{} : "Clip start must be positive and smaller than Clip end.");
    if (valid)
      preview(value);
  };
  QObject::connect(clip_start, &QDoubleSpinBox::valueChanged, &dialog, update);
  QObject::connect(clip_end, &QDoubleSpinBox::valueChanged, &dialog, update);
  QObject::connect(restore, &QPushButton::clicked, &dialog, [&] {
    clip_end->setValue(1000);
    clip_start->setValue(.01);
  });
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  DialogFade::attach(&dialog);
  if (dialog.exec() == QDialog::Accepted) {
    QStringList paths;
    for (int row = 0; row < libraries->count(); ++row)
      paths.append(libraries->item(row)->text());
    save_material_library_paths(paths);
    try {
      save_user_assets_directory(user_path->path());
    }
    catch (const std::exception &error) {
      library_error->setText(QString::fromUtf8(error.what()));
    }
    auto settings = bts::host_settings("Preferences");
    settings->setValue("Viewport/clipStart", clip_start->value());
    settings->setValue("Viewport/clipEnd", clip_end->value());
    settings->sync();
  }
  else {
    preview(current);
  }
}
}  // namespace bts
