// SPDX-License-Identifier: GPL-3.0-or-later
#include "Theme.hh"
#include "DialogSizing.hh"
#include "ProjectConfiguration.hh"
#include "AutoUnwrap.hh"
#include "UsdScenePanel.hh"
#include "BlendLibraryPanel.hh"
#include "UnitsPanel.hh"
#include "Disclosure.hh"
#include "DialogFade.hh"
#include "Glyph.hh"
#include <QToolButton>
#include <QScrollArea>
#include "TextureDocument.hh"
#include <QDialog>
#include <QComboBox>
#include <QCheckBox>
#include <QDialogButtonBox>
#include "FileDialogs.hh"
#include <QFormLayout>
#include <QLabel>
#include <QFileInfo>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
namespace bts {
bool configure_project_mesh(QWidget *parent,
                            const TextureDocument &document,
                            const std::function<void(const QString &,
                                                     bool,
                                                     NormalMapFormat,
                                                     bool,
                                                     bool,
                                                     const AutoUnwrapOptions &,
                                                     const UsdImportOptions &,
                                                     const UnitSettings &,
                                                     const BlendMeshSelection &)> &replace)
{
  QDialog dialog(parent);
  dialog.setObjectName("projectConfigurationDialog");
  dialog.setWindowTitle("Project settings");  // Same name as the menu command.
  auto *outer = new QVBoxLayout(&dialog);
  auto *scroll = new QScrollArea(&dialog);
  scroll->setObjectName("projectConfigurationScroll");
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  auto *body = new QWidget(scroll);
  scroll->setWidget(body);
  outer->addWidget(scroll, 1);
  auto *layout = new QVBoxLayout(body);
  auto *form = new QFormLayout;
  layout->addLayout(form);
  // The mesh in use, by name, with the full path on hover (C-P2-11). The field
  // below stays empty unless the mesh is being replaced.
  const QString current_mesh = QString::fromStdString(document.settings().absolute_mesh_path);
  auto *current = new QLabel(QFileInfo(current_mesh).fileName(), &dialog);
  current->setObjectName("currentProjectMesh");
  current->setToolTip(current_mesh);
  form->addRow("Mesh", current);
  auto *file = new QLineEdit(&dialog);
  file->setObjectName("replacementMeshPath");
  file->setPlaceholderText("Keep " + QFileInfo(current_mesh).fileName());
  auto *select = new QPushButton("Select…", &dialog);
  select->setObjectName("selectReplacementMesh");
  auto *row = new QHBoxLayout;
  row->addWidget(file, 1);
  row->addWidget(select);
  form->addRow("Replace with", row);
  QObject::connect(select, &QPushButton::clicked, &dialog, [&] {
    const auto path = bts::FileDialog::getOpenFileName(
        &dialog,
        "Select replacement mesh",
        QString::fromStdString(document.settings().absolute_mesh_path),
        "Mesh scenes (*.obj *.blend *.BLEND *.abc *.ABC *.dae *.fbx *.FBX *.gltf *.GLTF *.glb *.GLB *.usd *.usda *.usdc *.usdz)");
    if (!path.isEmpty())
      file->setText(path);
  });
  auto *usd = new UsdScenePanel(
      file, document.settings().usd, &dialog, document.settings().absolute_mesh_path);
  layout->addWidget(usd);
  auto *blend = new BlendLibraryPanel(
      file, document.settings().blend, &dialog, document.settings().absolute_mesh_path);
  layout->addWidget(blend);
  auto *units = new UnitsPanel(file,
                               document.settings().units,
                               document.settings().source_units,
                               &dialog,
                               document.settings().absolute_mesh_path);
  layout->addWidget(units);
  auto *normal = new QComboBox(&dialog);
  normal->setObjectName("projectNormalFormat");
  normal->addItem("DirectX", int(NormalMapFormat::DirectX));
  normal->addItem("OpenGL", int(NormalMapFormat::OpenGL));
  normal->setCurrentIndex(normal->findData(int(document.settings().normal_map_format)));
  form->addRow("Normal map format", normal);
  auto *tangent = new QCheckBox("Compute tangent space per fragment", &dialog);
  tangent->setObjectName("projectTangentPerFragment");
  tangent->setChecked(document.settings().tangent_per_fragment);
  form->addRow(tangent);
  form->addRow("UV tiles",
               new QLabel(document.settings().uv_workflow == UvWorkflow::PreserveTiles ?
                              "UV Tile workflow retained" :
                              "Single-tile workflow retained",
                          &dialog));
  auto *cameras = new QCheckBox("Import cameras", &dialog);
  cameras->setObjectName("projectImportCameras");
  cameras->setChecked(document.settings().import_cameras);
  cameras->setEnabled(false);
  form->addRow(cameras);
  auto unwrap_options = document.settings().auto_unwrap;
  auto *unwrap = new QCheckBox("Auto-unwrap", &dialog);
  unwrap->setObjectName("projectAutoUnwrap");
  unwrap->setChecked(unwrap_options.enabled);
  auto *unwrap_button = new QPushButton("Options…", &dialog);
  unwrap_button->setObjectName("projectAutoUnwrapOptions");
  auto *unwrap_row = new QHBoxLayout;
  unwrap_row->addWidget(unwrap);
  unwrap_row->addWidget(unwrap_button);
  // The options only matter when unwrapping is on.
  unwrap_button->setEnabled(unwrap->isChecked());
  QObject::connect(unwrap, &QCheckBox::toggled, unwrap_button, &QPushButton::setEnabled);
  form->addRow(unwrap_row);
  QObject::connect(unwrap_button, &QPushButton::clicked, &dialog, [&] {
    edit_auto_unwrap_options(&dialog, unwrap_options);
  });
  auto *preserve = new QCheckBox("Preserve strokes positions on mesh", &dialog);
  preserve->setObjectName("preserveStrokePositions");
  preserve->setChecked(true);
  preserve->setEnabled(false);
  form->addRow(preserve);
  QObject::connect(file, &QLineEdit::textChanged, &dialog, [&](const QString &path) {
    preserve->setEnabled(!path.isEmpty());
    cameras->setEnabled(!path.isEmpty());
  });
  preserve->setToolTip(
      "Keep spatial strokes in world space. Unchecked normalizes the old surface to the replacement bounds. Both reproject after UV edits.");
  // One line says what replacing does; the rest waits behind Details, which
  // folds like a Properties section (C-P2-11).
  layout->addSpacing(theme::SpaceSection);
  auto *summary = new QLabel(
      "Replacing the mesh keeps Texture Sets, layers and masks and reprojects 3D strokes.",
      &dialog);
  summary->setObjectName("replacementSummary");
  summary->setWordWrap(true);
  summary->setProperty("help", true);
  layout->addWidget(summary);
  auto *details_heading = new QToolButton(&dialog);
  details_heading->setObjectName("replacementDetailsDisclosure");
  details_heading->setText("Details");
  auto *details = new QWidget(&dialog);
  details->setObjectName("replacementDetails");
  auto *details_layout = new QVBoxLayout(details);
  details_layout->setContentsMargins(0, theme::Space, 0, 0);
  for (const char *text :
       {"UV-authored and legacy raster marks keep their texture coordinates. Resources "
        "remain. Existing mesh maps are kept; rebake them for the replacement.",
        "Renamed materials create empty Texture Sets and keep unmatched stacks as disabled. "
        "Use Texture Sets Settings to reassign them. Valid UV maps and matching tile numbers "
        "are required. Replacing the geometry clears the Undo history."})
  {
    auto *paragraph = new QLabel(QString::fromLatin1(text), details);
    paragraph->setWordWrap(true);
    paragraph->setProperty("help", true);
    details_layout->addWidget(paragraph);
  }
  layout->addWidget(details_heading);
  layout->addWidget(make_disclosure(details_heading, details, body));
  // A warning carries an icon as well as its colour, so colour is not the
  // only cue.
  auto *notice_row = new QHBoxLayout;
  notice_row->setSpacing(theme::SpaceLoose);
  auto *notice_icon = new QLabel(&dialog);
  notice_icon->setObjectName("normalConventionWarningIcon");
  notice_icon->setPixmap(icon(Glyph::Warning).pixmap(16, 16));
  notice_icon->setFixedSize(16, 16);
  notice_row->addWidget(notice_icon, 0, Qt::AlignTop);
  auto *notice = new QLabel(
      "Changing the normal convention or tangent basis recomputes material channels. "
      "Rebake mesh maps before comparing shading.",
      &dialog);
  notice->setWordWrap(true);
  notice->setProperty("warning", true);
  notice_row->addWidget(notice, 1);
  layout->addSpacing(theme::SpaceLoose);
  layout->addLayout(notice_row);
  auto *error = new QLabel(&dialog);
  error->setObjectName("replacementMeshError");
  error->setWordWrap(true);
  layout->addWidget(error);
  layout->addStretch();
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setObjectName("commitReplacementMesh");
  buttons->button(QDialogButtonBox::Ok)->setText("Apply");
  outer->addWidget(buttons);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    try {
      const auto format = NormalMapFormat(normal->currentData().toInt());
      auto replacement_path = file->text();
      if (replacement_path.isEmpty() && !document.settings().source_units.exact &&
          !units->options().internal)
        replacement_path = QString::fromStdString(document.settings().absolute_mesh_path);
      if (replacement_path.isEmpty() && is_usd_scene(document.settings().absolute_mesh_path) &&
          usd->options() != document.settings().usd)
        replacement_path = QString::fromStdString(document.settings().absolute_mesh_path);
      if (replacement_path.isEmpty() && is_blend_library(document.settings().absolute_mesh_path) &&
          blend->options() != document.settings().blend)
        replacement_path = QString::fromStdString(document.settings().absolute_mesh_path);
      if (!replacement_path.isEmpty() || format != document.settings().normal_map_format ||
          tangent->isChecked() != document.settings().tangent_per_fragment ||
          unwrap->isChecked() != document.settings().auto_unwrap.enabled ||
          unwrap_options != document.settings().auto_unwrap ||
          units->options() != document.settings().units)
        replace(
            replacement_path,
            preserve->isChecked(),
            format,
            tangent->isChecked(),
            cameras->isChecked(),
            [&] {
              auto result = unwrap_options;
              result.enabled = unwrap->isChecked();
              return result;
            }(),
            usd->options(),
            units->options(),
            blend->options());
      if (auto *fade = DialogFade::of(&dialog))
        fade->finish(QDialog::Accepted);
      else
        dialog.accept();
    }
    catch (const std::exception &failure) {
      error->setText(QString::fromUtf8(failure.what()));
    }
  });
  bts::fit_dialog_to_scroll_content(dialog, *scroll, QSize(540, 650));
  DialogFade::attach(&dialog);
  return dialog.exec() == QDialog::Accepted;
}
}  // namespace bts
