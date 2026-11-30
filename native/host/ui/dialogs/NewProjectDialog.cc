// SPDX-License-Identifier: GPL-3.0-or-later
#include "TextureExtentChoices.hh"
#include "NewProjectDialog.hh"
#include "ProjectTemplate.hh"
#include "AutoUnwrap.hh"
#include "UsdScenePanel.hh"
#include "BlendLibraryPanel.hh"
#include "UnitsPanel.hh"
#include "DialogSizing.hh"
#include <QScrollArea>
#include <QEasingCurve>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QStyle>

#include <array>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include "FileDialogs.hh"
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPalette>
#include <QPushButton>
#include <QCoreApplication>
#include <QShowEvent>
#include <QVBoxLayout>
#include <QPointer>
#include <QTimer>
#include "Theme.hh"
#if defined(Q_OS_MAC) && defined(WITH_BTS_HOST)
#include "MacAppearance.hh"
#endif

namespace bts {
namespace {
#if defined(Q_OS_MAC) && defined(WITH_BTS_HOST)
// Escape pressed right after Cmd+N, while the window is still being built or
// before macOS has made it key, goes to the main window, which the modal
// dialog blocks, and is lost. From construction until the dialog has been
// active for a moment, every Escape cancels it; one pressed during the build
// itself is caught by its time stamp when the dialog shows.
class EarlyEscape final : public QObject {
 public:
  explicit EarlyEscape(QDialog *dialog) : QObject(dialog), dialog_(dialog)
  {
    const double now = theme::macos_now(), command_n = theme::macos_last_command_n();
    started_ = command_n >= 0 && now - command_n < 1.0 ? command_n : now;
    dialog->installEventFilter(this);
    theme::macos_set_escape_hook(&EarlyEscape::escape, this);
  }
  ~EarlyEscape() override
  {
    release();
  }

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (watched != dialog_)
      return false;
    switch (event->type()) {
      case QEvent::Show:
        if (theme::macos_last_escape() > started_)
          cancel();
        break;
      case QEvent::WindowActivate:
        // Long enough for keys typed before the window became key to arrive;
        // after that Escape belongs to whatever has focus (a combo, a popup).
        QTimer::singleShot(ActiveGraceMilliseconds, this, [this] { release(); });
        break;
      case QEvent::Hide:
        release();
        break;
      default:
        break;
    }
    return false;
  }

 private:
  static constexpr int ActiveGraceMilliseconds = 300;
  static void escape(void *context)
  {
    static_cast<EarlyEscape *>(context)->cancel();
  }
  void cancel()
  {
    if (dialog_)
      QMetaObject::invokeMethod(dialog_, &QDialog::reject, Qt::QueuedConnection);
  }
  void release()
  {
    if (hooked_) {
      theme::macos_set_escape_hook(nullptr, nullptr);
      hooked_ = false;
    }
  }
  QPointer<QDialog> dialog_;
  double started_ = 0;
  bool hooked_ = true;
};
#endif

constexpr std::array normal_formats = {NormalMapFormat::OpenGL, NormalMapFormat::DirectX};

// Shows a long path in the space it has by cutting the middle, so both the
// folder it starts in and the file name stay readable. The full path is in the tooltip.
class ElidedPathField final : public QLineEdit {
 public:
  explicit ElidedPathField(QWidget *parent) : QLineEdit(parent)
  {
    setReadOnly(true);
  }
  void set_path(const QString &path)
  {
    path_ = path;
    setToolTip(path);
    refresh();
  }

 protected:
  void resizeEvent(QResizeEvent *event) override
  {
    QLineEdit::resizeEvent(event);
    refresh();
  }

 private:
  void refresh()
  {
    // Padding and frame of the themed field on both sides.
    const int room = std::max(0, contentsRect().width() - 12);
    setText(fontMetrics().elidedText(path_, Qt::ElideMiddle, room));
    setCursorPosition(0);
  }
  QString path_;
};

// Open and close times for the window (clean-design: enter 150 ms, exit 120 ms).
constexpr int FadeInMilliseconds = 150;
constexpr int FadeOutMilliseconds = 120;

QLabel *section(const QString &text, QWidget *parent)
{
  auto *label = new QLabel(text, parent);
  label->setObjectName("projectSection");
  return label;
}

QString builtin_mesh_path(const QString &filename)
{
  const QString app_dir = QCoreApplication::applicationDirPath();
  const QStringList candidates = {
      QDir(app_dir).filePath("assets/meshes/" + filename),
      QDir(app_dir).filePath("../share/mpainter/assets/meshes/" + filename),
      QDir(app_dir).filePath("../../mpainter/assets/meshes/" + filename),
      QDir(app_dir).filePath("../../../mpainter/assets/meshes/" + filename),
      QDir::current().filePath("assets/meshes/" + filename),
  };
  for (const QString &candidate : candidates) {
    const QFileInfo info(candidate);
    if (info.exists() && info.isFile()) {
      return QDir::cleanPath(info.absoluteFilePath());
    }
  }
  return {};
}

}  // namespace

NewProjectDialog::NewProjectDialog(QWidget *parent) : QDialog(parent)
{
  setObjectName("newProjectDialog");
  setWindowTitle(tr("New project"));
  // A normal titled window that can be moved and resized, modal the way the
  // Export and Settings windows are, instead of a sheet fixed to the main window.
  setWindowModality(Qt::ApplicationModal);
  setSizeGripEnabled(true);

  QFont body_font = font();
  body_font.setPixelSize(11);
  setFont(body_font);

  auto *outer = new QVBoxLayout(this);
  auto *scroll = new QScrollArea(this);
  scroll->setObjectName("newProjectScroll");
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  auto *body = new QWidget(scroll);
  body->setObjectName("newProjectBody");
  scroll->setWidget(body);
  outer->addWidget(scroll, 1);
  auto *layout = new QVBoxLayout(body);
  layout->setContentsMargins(16, 16, 16, 16);
  layout->setSpacing(14);
  auto *file_row = new QHBoxLayout;
  file_row->setSpacing(8);
  template_ = new QComboBox(this);
  template_->setObjectName("projectTemplate");
  template_->addItem("Select template…", "");
  template_->addItem("PBR - Metallic Roughness (BTS)", ":pbr");
  template_->addItem("OpenPBR 1.1 — Principled compatibility (BTS)", ":openpbr-compatibility");
  auto *template_row = new QHBoxLayout;
  template_row->addWidget(new QLabel("Template", this));
  template_row->addWidget(template_, 1);
  auto *load_template = new QPushButton("Browse…", this);
  load_template->setObjectName("browseProjectTemplate");
  template_row->addWidget(load_template);
  for (const auto &name :
       QDir(project_template_directory()).entryList({"*.btst"}, QDir::Files, QDir::Name))
  {
    const auto path = QDir(project_template_directory()).absoluteFilePath(name);
    try {
      read_project_template(path);
      template_->addItem(QFileInfo(name).completeBaseName() + " (user)", path);
    }
    catch (const std::exception &) {
    }
  }
  auto *file_label = new QLabel(tr("File"), this);
  // The full path lives in a hidden field that the panels and tests read; the
  // visible field shows it shortened in the middle.
  mesh_path_ = new QLineEdit(this);
  mesh_path_->setObjectName("meshPath");
  mesh_path_->setReadOnly(true);
  mesh_path_->hide();
  auto *path_display = new ElidedPathField(this);
  path_display->setObjectName("meshPathDisplay");
  path_display->setPlaceholderText(tr("Select a mesh scene or Blender library"));
  path_display->setAccessibleName(tr("Mesh file path"));
  path_display->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  // Wide enough to read a typical mesh path instead of only its last characters.
  path_display->setMinimumWidth(path_display->fontMetrics().averageCharWidth() * 44);
  connect(mesh_path_, &QLineEdit::textChanged, path_display, &ElidedPathField::set_path);
  file_label->setBuddy(path_display);
  select_mesh_ = new QPushButton(tr("Select…"), this);
  select_mesh_->setObjectName("selectMesh");
  select_mesh_->setAutoDefault(false);
  file_row->addWidget(file_label);
  file_row->addWidget(path_display, 1);
  const auto add_builtin =
      [&](const QString &label, const char *name, const QString &filename, const QString &tip) {
        auto *button = new QPushButton(label, this);
        button->setObjectName(name);
        button->setAutoDefault(false);
        button->setToolTip(tip);
        const QString path = builtin_mesh_path(filename);
        button->setEnabled(!path.isEmpty());
        if (path.isEmpty())
          button->setToolTip(tr("Bundled mesh is missing: %1").arg(filename));
        connect(button, &QPushButton::clicked, this, [this, path] {
          mesh_path_->setText(path);
          mesh_path_->setToolTip(path);
          mesh_path_->setCursorPosition(path.size());
        });
        file_row->addWidget(button);
      };
  add_builtin(tr("Sphere"), "useSphereMesh", "sphere.obj", tr("Use the generated UV sphere"));
  add_builtin(tr("Shaderball"),
              "useShaderballMesh",
              "Shader_Ball_JL_01.obj",
              tr("Use Shader_Ball_JL_01 by JLRIN / Craneo (CC BY 4.0)"));
  file_row->addWidget(select_mesh_);
  layout->addLayout(file_row);
  layout->addLayout(template_row);
  blend_ = new BlendLibraryPanel(mesh_path_, {}, this);
  layout->addWidget(blend_);
  blend_->changed = [this] {
    if (ok_)
      validate_options();
  };

  layout->addWidget(section(tr("Project settings"), this));
  auto *settings = new QFormLayout;
  settings->setContentsMargins(16, 0, 0, 0);
  settings->setHorizontalSpacing(14);
  settings->setVerticalSpacing(10);
  settings->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
  resolution_ = new TextureExtentComboBox(128, this);
  resolution_->setObjectName("documentResolution");
  resolution_->setAccessibleName(tr("Document resolution"));
  resolution_->setCurrentIndex(resolution_->findData(int(DocumentResolution::Pixels1024)));
  resolution_->setMinimumWidth(92);
  settings->addRow(tr("Document resolution"), resolution_);
  normal_format_ = new QComboBox(this);
  normal_format_->setObjectName("normalMapFormat");
  normal_format_->setAccessibleName(tr("Normal map format"));
  normal_format_->addItems({QStringLiteral("OpenGL"), QStringLiteral("DirectX")});
  normal_format_->setMinimumWidth(92);
  settings->addRow(tr("Normal map format"), normal_format_);
  tangent_per_fragment_ = new QCheckBox("Compute tangent space per fragment", this);
  tangent_per_fragment_->setObjectName("newTangentPerFragment");
  settings->addRow(tangent_per_fragment_);
  layout->addLayout(settings);

  import_cameras_ = new QCheckBox("Import Cameras", this);
  import_cameras_->setObjectName("newImportCameras");
  import_cameras_->setChecked(true);
  settings->addRow(import_cameras_);
  auto_unwrap_ = new QCheckBox("Auto-unwrap", this);
  auto_unwrap_->setObjectName("newAutoUnwrap");
  auto *unwrap_row = new QHBoxLayout;
  unwrap_row->addWidget(auto_unwrap_);
  auto *unwrap_options = new QPushButton("Options…", this);
  unwrap_options->setObjectName("newAutoUnwrapOptions");
  unwrap_options->setAutoDefault(false);
  unwrap_row->addWidget(unwrap_options);
  settings->addRow(unwrap_row);
  // The options only matter when unwrapping is on.
  unwrap_options->setEnabled(auto_unwrap_->isChecked());
  connect(auto_unwrap_, &QCheckBox::toggled, unwrap_options, &QPushButton::setEnabled);
  connect(unwrap_options, &QPushButton::clicked, this, [this] {
    edit_auto_unwrap_options(this, unwrap_options_);
  });
  usd_ = new UsdScenePanel(mesh_path_, {}, this);
  layout->addWidget(usd_);
  units_ = new UnitsPanel(mesh_path_, {}, {}, this);
  layout->addWidget(units_);
  layout->addWidget(section(tr("UV tile settings (UDIMs)"), this));
  auto *uv_settings = new QVBoxLayout;
  uv_settings->setContentsMargins(16, 0, 0, 0);
  uv_settings->setSpacing(8);
  preserve_tiles_ = new QCheckBox(tr("Use UV tile workflow"), this);
  preserve_tiles_->setObjectName("preserveUvTiles");
  uv_description_ = new QLabel(this);
  uv_description_->setObjectName("uvWorkflowDescription");
  uv_description_->setWordWrap(true);
  uv_description_->setIndent(22);
  uv_settings->addWidget(preserve_tiles_);
  uv_settings->addWidget(uv_description_);
  layout->addLayout(uv_settings);
  update_uv_description();

  auto *map_header = new QHBoxLayout;
  auto *map_label = new QLabel(tr("Import mesh normal maps and baked maps"), this);
  map_label->setWordWrap(true);
  map_header->addWidget(map_label, 1);
  auto *add_maps = new QPushButton(tr("Add…"), this);
  add_maps->setObjectName("addUtilityMaps");
  add_maps->setAutoDefault(false);
  auto *clear_maps = new QPushButton(tr("Clear"), this);
  clear_maps->setObjectName("clearUtilityMaps");
  clear_maps->setAutoDefault(false);
  map_header->addWidget(add_maps);
  map_header->addWidget(clear_maps);
  layout->addLayout(map_header);
  utility_maps_ = new QListWidget(this);
  utility_maps_->setObjectName("projectUtilityMaps");
  utility_maps_->setMinimumHeight(100);
  utility_maps_->setTextElideMode(Qt::ElideNone);
  utility_maps_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  layout->addWidget(utility_maps_);
  auto *utility_maps_empty = new QLabel(tr("No utility maps selected"), this);
  utility_maps_empty->setObjectName("projectUtilityMapsEmpty");
  utility_maps_empty->setWordWrap(true);
  layout->addWidget(utility_maps_empty);
  const auto update_utility_maps = [this, utility_maps_empty] {
    const bool empty = utility_maps_->count() == 0;
    utility_maps_->setVisible(!empty);
    utility_maps_empty->setVisible(empty);
  };
  update_utility_maps();
  auto *naming = new QLabel(tr("Naming: TextureSet_normal_base, TextureSet_ambient_occlusion"),
                            this);
  naming->setWordWrap(true);
  naming->setToolTip(tr(
      "Mesh-map suffixes: normal_base, world_space_normals, id, ambient_occlusion, curvature, position, thickness. Optional .1001 or _1001 tile number."));
  layout->addWidget(naming);
  connect(template_, &QComboBox::currentIndexChanged, this, [this] {
    try {
      const auto value = template_->currentData().toString();
      if (value.isEmpty())
        return;
      if (builtin_project_template(value.toStdString())) {
        resolution_->setCurrentIndex(resolution_->findData(1024));
        normal_format_->setCurrentIndex(1);
        preserve_tiles_->setChecked(false);
        tangent_per_fragment_->setChecked(false);
        import_cameras_->setChecked(true);
        unwrap_options_ = {};
        auto_unwrap_->setChecked(false);
        units_->set_options({});
      }
      else {
        const auto options = project_template_options(read_project_template(value));
        resolution_->setCurrentIndex(resolution_->findData(int(options.resolution)));
        normal_format_->setCurrentIndex(options.normal_map_format == NormalMapFormat::DirectX ? 1 :
                                                                                                0);
        preserve_tiles_->setChecked(options.uv_workflow == UvWorkflow::PreserveTiles);
        tangent_per_fragment_->setChecked(options.tangent_per_fragment);
        import_cameras_->setChecked(options.import_cameras);
        unwrap_options_ = options.auto_unwrap;
        auto_unwrap_->setChecked(unwrap_options_.enabled);
        units_->set_options(options.units);
      }
      validate_options();
    }
    catch (const std::exception &error) {
      validation_error_->setText(QString::fromUtf8(error.what()));
      validation_error_->show();
      ok_->setEnabled(false);
    }
  });
  connect(load_template, &QPushButton::clicked, this, [this] {
    auto *picker = new bts::FileDialog(this,
                                       "Select project template",
                                       project_template_directory(),
                                       "BTS project templates (*.btst)");
    picker->setObjectName("projectTemplatePicker");
    picker->setOption(QFileDialog::DontUseNativeDialog);
    picker->setFileMode(QFileDialog::ExistingFile);
    picker->setAttribute(Qt::WA_DeleteOnClose);
    connect(picker, &QFileDialog::fileSelected, this, [this](const QString &path) {
      try {
        read_project_template(path);
        const auto absolute = QFileInfo(path).absoluteFilePath();
        int index = template_->findData(absolute);
        if (index < 0) {
          template_->addItem(QFileInfo(path).completeBaseName() + " (user)", absolute);
          index = template_->count() - 1;
        }
        template_->setCurrentIndex(index);
      }
      catch (const std::exception &error) {
        validation_error_->setText(QString::fromUtf8(error.what()));
        validation_error_->show();
      }
    });
    picker->open();
  });
  connect(add_maps, &QPushButton::clicked, this, [this, update_utility_maps] {
    auto *picker = new bts::FileDialog(this,
                                       tr("Import images"),
                                       QDir::homePath(),
                                       tr("Images (*.png *.exr *.tif *.tiff *.tga *.bmp)"));
    picker->setObjectName("utilityMapPicker");
    picker->setFileMode(QFileDialog::ExistingFiles);
    picker->setOption(QFileDialog::DontUseNativeDialog);
    picker->setAttribute(Qt::WA_DeleteOnClose);
    connect(picker,
            &QFileDialog::filesSelected,
            this,
            [this, update_utility_maps](const QStringList &files) {
      for (const auto &path : files) {
        const auto absolute = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
        if (utility_maps_->findItems(absolute, Qt::MatchExactly).isEmpty()) {
          auto *item = new QListWidgetItem(absolute, utility_maps_);
          item->setToolTip(absolute);
        }
      }
      update_utility_maps();
      validate_options();
    });
    picker->open();
  });
  connect(clear_maps, &QPushButton::clicked, this, [this, update_utility_maps] {
    utility_maps_->clear();
    update_utility_maps();
    validate_options();
  });

  validation_error_ = new QLabel(this);
  validation_error_->setObjectName("projectValidationError");
  validation_error_->setWordWrap(true);
  validation_error_->setTextFormat(Qt::PlainText);
  validation_error_->setText(tr("Choose a mesh file to start."));
  validation_error_->setProperty("hint", true);
  validation_error_->setVisible(true);
  layout->addWidget(validation_error_);
  layout->addStretch();
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  buttons->setObjectName("projectButtons");
  ok_ = buttons->button(QDialogButtonBox::Ok);
  ok_->setObjectName("createProject");
  ok_->setText(tr("Create project"));
  ok_->setIcon(QIcon());
  ok_->setDefault(true);
  ok_->setEnabled(false);
  buttons->button(QDialogButtonBox::Cancel)->setObjectName("cancelProject");
  buttons->button(QDialogButtonBox::Cancel)->setIcon(QIcon());
  outer->addWidget(buttons);

  connect(select_mesh_, &QPushButton::clicked, this, &NewProjectDialog::choose_mesh);
  connect(mesh_path_, &QLineEdit::textChanged, this, [this] { validate_options(); });
  connect(resolution_, &QComboBox::currentIndexChanged, this, [this] {
    if (!mesh_path_->text().isEmpty()) {
      validate_options();
    }
  });
  connect(normal_format_, &QComboBox::currentIndexChanged, this, [this] {
    if (!mesh_path_->text().isEmpty()) {
      validate_options();
    }
  });
  connect(preserve_tiles_, &QCheckBox::toggled, this, &NewProjectDialog::update_uv_description);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  select_mesh_->setFocus();
  fit_dialog_to_scroll_content(*this, *scroll, QSize(600, 700), FormMinimum::WholeForm);

  fade_ = new QPropertyAnimation(this, "windowOpacity", this);
#if defined(Q_OS_MAC) && defined(WITH_BTS_HOST)
  new EarlyEscape(this);
#endif
}

void NewProjectDialog::choose_mesh()
{
  const QString directory = mesh_path_->text().isEmpty() ?
                                QDir::homePath() :
                                QFileInfo(mesh_path_->text()).absolutePath();
  auto *picker = new bts::FileDialog(
      this,
      tr("Select mesh"),
      directory,
      tr("Mesh scenes (*.obj *.OBJ *.blend *.BLEND *.abc *.ABC *.dae *.DAE *.fbx *.FBX *.gltf *.GLTF *.glb *.GLB *.usd *.usda *.usdc *.usdz)"));
  picker->setObjectName("meshFilePicker");
  picker->setFileMode(QFileDialog::ExistingFile);
  picker->setAcceptMode(QFileDialog::AcceptOpen);
  picker->setOption(QFileDialog::ReadOnly);
  picker->setAttribute(Qt::WA_DeleteOnClose);
  select_mesh_->setEnabled(false);
  connect(picker, &QFileDialog::fileSelected, this, [this](const QString &path) {
    const QString absolute_path = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    mesh_path_->setText(absolute_path);
    mesh_path_->setToolTip(absolute_path);
    mesh_path_->setCursorPosition(absolute_path.size());
  });
  connect(picker, &QDialog::finished, this, [this] { select_mesh_->setEnabled(true); });
  picker->open();
}

std::optional<NewProjectOptions> NewProjectDialog::validate_options()
{
  const QString path = mesh_path_->text();
  const QFileInfo file_info(path);
  QString error;
  if (path.isEmpty()) {
    error = tr("Select an OBJ, Blender, Alembic, FBX, glTF, Collada or USD mesh file.");
  }
  else if (!file_info.isAbsolute() || path.contains(QChar::Null)) {
    error = tr("Select a mesh file with a valid absolute path.");
  }
  else if (!QStringList{"obj", "fbx", "gltf", "glb"}.contains(file_info.suffix(),
                                                              Qt::CaseInsensitive) &&
           file_info.suffix().compare(QStringLiteral("dae"), Qt::CaseInsensitive) != 0 &&
           file_info.suffix().compare(QStringLiteral("abc"), Qt::CaseInsensitive) != 0 &&
           !is_usd_scene(path.toStdString()) && !is_blend_library(path.toStdString()))
  {
    error = tr(
        "This project importer supports OBJ, Blender libraries, Alembic, FBX, glTF, Collada and USD scenes.");
  }
  else if (!file_info.exists()) {
    error = tr("The selected mesh file no longer exists.");
  }
  else if (!file_info.isFile()) {
    error = tr("The selected path is not a regular file.");
  }
  else if (!file_info.isReadable()) {
    error = tr("The selected mesh file cannot be read.");
  }
  else {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
      error = tr("Cannot read the selected mesh: %1").arg(file.errorString());
    }
  }
  const int resolution_value = resolution_->currentData().toInt();
  const int normal_index = normal_format_->currentIndex();
  if (error.isEmpty() && (resolution_value > max_texture_resolution ||
                          !valid_sparse_texture_extent(resolution_value, 128, true)))
  {
    error = tr("Select a power-of-two document resolution from 128 to 8192 (8K).");
  }
  if (error.isEmpty() && (normal_index < 0 || normal_index >= int(normal_formats.size()))) {
    error = tr("Select a normal map format.");
  }
  for (int i = 0; i < utility_maps_->count() && error.isEmpty(); ++i) {
    const auto path = utility_maps_->item(i)->text();
    const QFileInfo map(path);
    if (!map.isAbsolute() || path.contains(QChar::Null) || !map.isFile() || !map.isReadable())
      error = tr("A selected utility map is unavailable. Clear the list or select it again.");
  }
  validation_error_->setText(error);
  validation_error_->setVisible(!error.isEmpty());
  // Nothing chosen yet is a starting hint, not an error, so it is not red.
  if (validation_error_->property("hint").toBool() != path.isEmpty()) {
    validation_error_->setProperty("hint", path.isEmpty());
    validation_error_->style()->unpolish(validation_error_);
    validation_error_->style()->polish(validation_error_);
  }
  ok_->setEnabled(error.isEmpty());
  if (!error.isEmpty()) {
    return std::nullopt;
  }
  NewProjectOptions result{QDir::cleanPath(file_info.absoluteFilePath()).toUtf8().toStdString(),
                           static_cast<DocumentResolution>(resolution_value),
                           normal_formats[normal_index],
                           preserve_tiles_->isChecked() ? UvWorkflow::PreserveTiles :
                                                          UvWorkflow::SingleTile};
  for (int i = 0; i < utility_maps_->count(); ++i)
    result.utility_maps.push_back(utility_maps_->item(i)->text().toUtf8().toStdString());
  try {
    result.blend = blend_->options();
  }
  catch (const std::exception &failure) {
    validation_error_->setText(QString::fromUtf8(failure.what()));
    validation_error_->show();
    ok_->setEnabled(false);
    return {};
  }
  result.usd = usd_->options();
  result.units = units_->options();
  result.auto_unwrap = unwrap_options_;
  result.auto_unwrap.enabled = auto_unwrap_->isChecked();
  result.import_cameras = import_cameras_->isChecked();
  result.tangent_per_fragment = tangent_per_fragment_->isChecked();
  result.template_path = template_->currentData().toString().toStdString();
  if (!result.template_path.empty() && !builtin_project_template(result.template_path)) {
    try {
      read_project_template(QString::fromStdString(result.template_path));
    }
    catch (const std::exception &failure) {
      validation_error_->setText(QString::fromUtf8(failure.what()));
      validation_error_->show();
      ok_->setEnabled(false);
      return {};
    }
  }
  return result;
}

void NewProjectDialog::update_uv_description()
{
  uv_description_->setText(preserve_tiles_->isChecked() ?
                               tr("Preserve the original UV tile layout per material.") :
                               tr("Single tile project (1001)."));
}

std::optional<NewProjectOptions> NewProjectDialog::options() const
{
  return result() == QDialog::Accepted ? accepted_options_ : std::nullopt;
}

void NewProjectDialog::done(const int result)
{
  accepted_options_.reset();
  if (result == QDialog::Accepted) {
    accepted_options_ = validate_options();
    if (!accepted_options_) {
      select_mesh_->setFocus();
      return;
    }
  }
  if (!isVisible() || !fade_ || theme::reduce_motion()) {
    if (fade_) {
      fade_->stop();
      disconnect(fade_, &QPropertyAnimation::finished, this, nullptr);
    }
    closing_ = false;
    setWindowOpacity(1.0);
    QDialog::done(result);
    return;
  }
  if (closing_)
    return;
  // Fade out from wherever the window is now, so Escape during the opening
  // fade turns it around at once instead of waiting for it to finish.
  closing_ = true;
  const double from = windowOpacity();
  fade_->stop();
  fade_->setDuration(std::max(1, int(FadeOutMilliseconds * from)));
  fade_->setEasingCurve(QEasingCurve::InCubic);
  fade_->setStartValue(from);
  fade_->setEndValue(0.0);
  connect(
      fade_,
      &QPropertyAnimation::finished,
      this,
      [this, result] {
        closing_ = false;
        QDialog::done(result);
        setWindowOpacity(1.0);
      },
      Qt::SingleShotConnection);
  fade_->start();
}

void NewProjectDialog::showEvent(QShowEvent *event)
{
  accepted_options_.reset();
  setResult(QDialog::Rejected);
  if (!mesh_path_->text().isEmpty()) {
    validate_options();
  }
  QDialog::showEvent(event);
  // Take the keyboard at once, so an Escape pressed while the window fades in
  // reaches it instead of the main window.
  activateWindow();
  raise();
  if (theme::reduce_motion()) {
    fade_->stop();
    setWindowOpacity(1.0);
  }
  else if (fade_ && !closing_) {
    fade_->stop();
    fade_->setDuration(FadeInMilliseconds);
    fade_->setEasingCurve(QEasingCurve::OutCubic);
    fade_->setStartValue(0.0);
    fade_->setEndValue(1.0);
    setWindowOpacity(0.0);
    fade_->start();
  }
}

}  // namespace bts
