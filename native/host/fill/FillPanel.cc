// SPDX-License-Identifier: GPL-3.0-or-later
#include "Theme.hh"
#include "NumericLocale.hh"
#include "NativeMaterialPanel.hh"
#include "NativeMaterialImagePanel.hh"
#include "FillPanel.hh"
#include "TextureDocument.hh"
#include <QPainter>
#include "ImageDropFilter.hh"
#include <QProgressBar>
#include <QPushButton>
#include "WarpPanel.hh"
#include "FillSymmetryPanel.hh"
#include "PropertyLatency.hh"
#include <QAbstractSpinBox>
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QSignalBlocker>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVector3D>
#include <algorithm>
#include <cmath>
#include <vector>
namespace bts {
namespace {
class FillChannelRow final : public QWidget {
  bool error_ = false;

 public:
  using QWidget::QWidget;
  void set_error(bool error)
  {
    if (error_ != error) {
      error_ = error;
      update();
    }
  }

 protected:
  void paintEvent(QPaintEvent *event) override
  {
    QWidget::paintEvent(event);
    if (error_) {
      QPainter painter(this);
      painter.setPen(QColor(bts::theme::ErrorSurface));
      painter.drawRect(rect().adjusted(0, 0, -1, -1));
    }
  }
};
QDoubleSpinBox *number_field(
    QWidget *parent, const QString &name, double low, double high, int decimals = 3)
{
  auto *n = new bts::NumericSpinBox(parent);
  n->setObjectName(name);
  n->setLocale(QLocale::c());
  n->setRange(low, high);
  n->setDecimals(decimals);
  n->setSingleStep(.1);
  n->setKeyboardTracking(false);
  return n;
}
void place_value(QDoubleSpinBox *spin)
{
  spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
  spin->setAlignment(Qt::AlignRight);
  spin->setLocale(QLocale::c());
  // The inner line edit would otherwise keep the theme's field border and
  // padding: ten invisible pixels that clip the value.
  spin->setStyleSheet(
      "QDoubleSpinBox{background:transparent;border:none;padding:0;min-height:14px;}"
      "QDoubleSpinBox QLineEdit{border:none;padding:0;}");
  // A fixed 52 px cut "-1000.000" short. Size the value from the widest text
  // its range can show, plus the line edit's 2 px margin on each side; the
  // slider under it takes the rest of the column.
  spin->ensurePolished();
  const QFontMetrics metrics(spin->font());
  const int widest = std::max(metrics.horizontalAdvance(spin->textFromValue(spin->minimum())),
                              metrics.horizontalAdvance(spin->textFromValue(spin->maximum())));
  spin->setFixedWidth(widest + bts::theme::Space);
}
// A combo sized to its longest item pushes the whole Properties column past
// the panel. Let it follow the field column instead; the open list still
// shows every item in full.
void follow_column(QComboBox *combo)
{
  combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  combo->setMinimumContentsLength(1);
}
class MaterialSphere final : public QWidget {
  std::array<float, 3> color_{.75f, .75f, .75f};
  float metal_ = 0, rough_ = .8f;
  std::array<float, 3> normal_{0, 0, 1};
  QImage image_;
  static int encode(float v)
  {
    return std::clamp(
        int(std::lround(std::pow(std::clamp(v, 0.f, 1.f), 1.f / 2.2f) * 255)), 0, 255);
  }

 public:
  explicit MaterialSphere(QWidget *parent) : QWidget(parent)
  {
    setObjectName("fillMaterialSphere");
    setFixedSize(168, 168);
    rebuild();
  }
  void set_values(const std::array<float, 4> &color,
                  float metallic,
                  float roughness,
                  const std::array<float, 3> &normal)
  {
    if (color_[0] == color[0] && color_[1] == color[1] && color_[2] == color[2] &&
        metal_ == metallic && rough_ == roughness && normal_ == normal)
      return;
    color_ = {color[0], color[1], color[2]};
    metal_ = metallic;
    rough_ = roughness;
    normal_ = normal;
    rebuild();
  }

 protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter painter(this);
    painter.drawImage(rect(), image_);
  }

 private:
  void rebuild()
  {
    const int n = 168;
    image_ = QImage(n, n, QImage::Format_RGB32);
    image_.fill(QColor(bts::theme::Surface));
    const QVector3D light = QVector3D(-.32f, .62f, .72f).normalized(), view(0, 0, 1);
    QVector3D tangent(normal_[0], normal_[1], std::max(.05f, normal_[2]));
    tangent.normalize();
    const float shine = std::pow(2.f, (1.f - std::clamp(rough_, 0.f, 1.f)) * 9.f);
    const QVector3D base(std::clamp(color_[0], 0.f, 1.f),
                         std::clamp(color_[1], 0.f, 1.f),
                         std::clamp(color_[2], 0.f, 1.f));
    const float metal = std::clamp(metal_, 0.f, 1.f);
    for (int y = 0; y < n; ++y)
      for (int x = 0; x < n; ++x) {
        const float u = (x + .5f) / n * 2.f - 1.f, v = 1.f - (y + .5f) / n * 2.f,
                    r2 = u * u + v * v;
        if (r2 > 1.f)
          continue;
        const float z = std::sqrt(1.f - r2);
        QVector3D N(u, v, z);
        QVector3D T(z, 0, -u);
        if (T.lengthSquared() < 1e-6f)
          T = QVector3D(0, 1, 0);
        T.normalize();
        const QVector3D B = QVector3D::crossProduct(N, T);
        N = (T * tangent.x() + B * tangent.y() + N * tangent.z()).normalized();
        const float ndotl = std::max(0.f, QVector3D::dotProduct(N, light));
        const QVector3D H = (light + view).normalized();
        const float spec = std::pow(std::max(0.f, QVector3D::dotProduct(N, H)), shine);
        const QVector3D f0 = QVector3D(.04f, .04f, .04f) * (1.f - metal) + base * metal;
        const QVector3D rgb = base * (1.f - metal) * (0.16f + 0.84f * ndotl) + f0 * spec +
                              QVector3D(.03f, .03f, .035f);
        image_.setPixel(x, y, qRgb(encode(rgb.x()), encode(rgb.y()), encode(rgb.z())));
      }
    update();
  }
};
}  // namespace

FillPanel::FillPanel(QWidget *parent) : QWidget(parent)
{
  setObjectName("fillProjectionPanel");
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(4);
  tabs_ = new QWidget(this);
  tabs_->setObjectName("fillPropertyTabs");
  auto *tab_row = new QHBoxLayout(tabs_);
  tab_row->setContentsMargins(0, 0, 0, 0);
  tab_row->setSpacing(2);
  settings_tab_ = new QToolButton(tabs_);
  settings_tab_->setObjectName("fillSettingsTab");
  settings_tab_->setText(QString::fromUtf8("▦"));
  settings_tab_->setToolTip("Fill settings");
  settings_tab_->setCheckable(true);
  settings_tab_->setChecked(true);
  settings_tab_->setAutoExclusive(true);
  settings_tab_->setFixedSize(28, 24);
  material_tab_ = new QToolButton(tabs_);
  material_tab_->setObjectName("fillMaterialTab");
  material_tab_->setText(QString::fromUtf8("●"));
  material_tab_->setToolTip("Material");
  material_tab_->setCheckable(true);
  material_tab_->setAutoExclusive(true);
  material_tab_->setFixedSize(28, 24);
  tab_row->addWidget(settings_tab_);
  tab_row->addWidget(material_tab_);
  tab_row->addStretch();
  layout->addWidget(tabs_);
  auto *settings = settings_page_ = new QWidget(this);
  settings->setObjectName("fillSettingsPage");
  auto *settings_layout = new QVBoxLayout(settings);
  settings_layout->setContentsMargins(0, 4, 0, 0);
  settings_layout->setSpacing(4);
  layout->addWidget(settings);
  auto *form = new QFormLayout;
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  form->setHorizontalSpacing(8);
  form->setVerticalSpacing(3);
  form->setContentsMargins(0, 0, 0, 0);
  settings_layout->addLayout(form);
  projection_ = new QComboBox(settings);
  projection_->setObjectName("fillProjectionMode");
  projection_->addItems({"UV projection",
                         "Tri-planar projection",
                         "Planar projection",
                         "Spherical projection",
                         "Cylindrical projection",
                         "Warp projection",
                         "Fill (Match per UV Tile)"});
  follow_column(projection_);
  form->addRow("Projection", projection_);
  connect(projection_, &QComboBox::currentIndexChanged, this, [this](int mode) {
    auto p = state_;
    p.mode = mode;
    if (mode == 5 && !p.warp)
      p.warp = std::make_shared<const WarpGrid>();
    emit_change(p);
  });
  filtering_ = new QComboBox(settings);
  filtering_->setObjectName("fillFiltering");
  filtering_->addItems({"Bilinear | HQ", "Bilinear | Sharp", "Nearest"});
  follow_column(filtering_);
  form->addRow("Filtering", filtering_);
  filtering_label_ = form->labelForField(filtering_);
  connect(filtering_, &QComboBox::currentIndexChanged, this, [this](int value) {
    auto p = state_;
    p.filtering = value;
    emit_change(p);
  });
  wrap_ = new QComboBox(settings);
  wrap_->setObjectName("fillWrap");
  wrap_->addItems({"Repeat", "None", "Repeat horizontally", "Repeat vertically"});
  follow_column(wrap_);
  wrap_label_ = new QLabel("UV Wrap", settings);
  form->addRow(wrap_label_, wrap_);
  connect(wrap_, &QComboBox::currentIndexChanged, this, [this](int v) {
    if (v < 0 || v > 3)
      return;
    if (wrap_edited)
      wrap_edited(v);
    auto p = state_;
    p.wrap = v;
    emit_change(p);
  });
  planar_controls_ = new QWidget(settings);
  auto *planar = new QFormLayout(planar_controls_);
  planar->setContentsMargins(0, 0, 0, 0);
  planar->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  settings_layout->addWidget(planar_controls_);
  crop_ = new QComboBox(planar_controls_);
  crop_->setObjectName("fillShapeCrop");
  crop_->addItems({"Projection extends outside shape", "Project cropped to shape"});
  follow_column(crop_);
  planar->addRow("Shape Crop", crop_);
  depth_culling_ = new QCheckBox("Depth Culling", planar_controls_);
  depth_culling_->setObjectName("fillDepthCulling");
  planar->addRow(depth_culling_);
  backface_culling_ = new QCheckBox("Backface Culling", planar_controls_);
  backface_culling_->setObjectName("fillBackfaceCulling");
  const auto culling_number = [&](const char *name, const char *label, double high) {
    auto *n = new bts::NumericSpinBox(planar_controls_);
    n->setObjectName(name);
    n->setLocale(QLocale::c());
    n->setRange(0, high);
    n->setDecimals(3);
    n->setSingleStep(high > 1 ? 1 : .05);
    n->setKeyboardTracking(false);
    planar->addRow(label, n);
    return n;
  };
  cylinder_angle_ = culling_number("fillCylinderAngle", "Angle", 360);
  cylinder_angle_->setMinimum(1);
  connect(cylinder_angle_, &QDoubleSpinBox::valueChanged, this, [this](double v) {
    auto p = state_;
    p.cylinder_angle = v;
    emit_change(p);
  });
  depth_hardness_ = culling_number("fillDepthHardness", "Depth Hardness", 1);
  planar->addRow(backface_culling_);
  backface_angle_ = culling_number("fillBackfaceAngle", "Backface Angle", 180);
  backface_hardness_ = culling_number("fillBackfaceHardness", "Backface Hardness", 1);
  connect(crop_, &QComboBox::currentIndexChanged, this, [this](int v) {
    auto p = state_;
    p.shape_crop = v == 1;
    emit_change(p);
  });
  connect(depth_culling_, &QCheckBox::toggled, this, [this](bool v) {
    auto p = state_;
    p.depth_culling = v;
    emit_change(p);
  });
  connect(backface_culling_, &QCheckBox::toggled, this, [this](bool v) {
    auto p = state_;
    p.backface_culling = v;
    emit_change(p);
  });
  connect(depth_hardness_, &QDoubleSpinBox::valueChanged, this, [this](double v) {
    auto p = state_;
    p.depth_hardness = v;
    emit_change(p);
  });
  connect(backface_angle_, &QDoubleSpinBox::valueChanged, this, [this](double v) {
    auto p = state_;
    p.backface_angle = v;
    emit_change(p);
  });
  connect(backface_hardness_, &QDoubleSpinBox::valueChanged, this, [this](double v) {
    auto p = state_;
    p.backface_hardness = v;
    emit_change(p);
  });
  hardness_row_ = new QWidget(settings);
  auto *hardness_layout = new QHBoxLayout(hardness_row_);
  hardness_layout->setContentsMargins(0, 0, 0, 0);
  hardness_layout->addWidget(new QLabel("Hardness", hardness_row_));
  hardness_ = number_field(hardness_row_, "fillTriplanarHardness", 0, 1);
  hardness_layout->addWidget(hardness_);
  auto *hardness_slider = hardness_slider_ = new QSlider(Qt::Horizontal, hardness_row_);
  hardness_slider->setRange(0, 1000);
  hardness_layout->addWidget(hardness_slider);
  settings_layout->addWidget(hardness_row_);
  connect(hardness_slider, &QSlider::valueChanged, hardness_, [this](int v) {
    hardness_->setValue(v / 1000.);
  });
  connect(hardness_, &QDoubleSpinBox::valueChanged, this, [this, hardness_slider](double v) {
    const QSignalBlocker blocker(hardness_slider);
    hardness_slider->setValue(qRound(v * 1000));
    auto p = state_;
    p.hardness = v;
    emit_change(p);
  });
  warp_ = new WarpPanel(settings);
  settings_layout->addWidget(warp_);
  warp_->changed = [this](const FillProjection &p) { emit_change(p); };
  warp_->edit_started = [this] {
    if (edit_started)
      edit_started();
  };
  warp_->edit_finished = [this] {
    if (edit_finished)
      edit_finished();
  };
  auto *disclosure = uv_disclosure_ = new QToolButton(settings);
  disclosure->setText(QString::fromUtf8("▾ UV transformations"));
  disclosure->setCheckable(true);
  disclosure->setChecked(true);
  disclosure->setObjectName("fillTransformDisclosure");
  disclosure->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  disclosure->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  disclosure->setStyleSheet("QToolButton{text-align:left;padding:2px 0;border:none;}");
  settings_layout->addWidget(disclosure);
  auto *transforms = transforms_ = new QWidget(settings);
  transforms->setObjectName("fillTransforms");
  auto *rows = new QVBoxLayout(transforms);
  rows->setContentsMargins(0, 0, 0, 0);
  rows->setSpacing(4);
  settings_layout->addWidget(transforms);
  connect(disclosure, &QToolButton::toggled, transforms, &QWidget::setVisible);
  const auto axis_column = [&](QWidget *parent, QDoubleSpinBox *spin, QSlider *slider) {
    auto *column = new QWidget(parent);
    auto *box = new QVBoxLayout(column);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(0);
    place_value(spin);
    auto *spin_line = new QHBoxLayout;
    spin_line->setContentsMargins(0, 0, 0, 0);
    spin_line->addStretch();
    spin_line->addWidget(spin);
    box->addLayout(spin_line);
    box->addWidget(slider);
    return column;
  };
  auto *scale_line = new QWidget(transforms);
  auto *scale_row = new QHBoxLayout(scale_line);
  scale_row->setContentsMargins(0, 0, 0, 0);
  scale_row->setSpacing(6);
  auto *scale_caption = new QLabel("Scale", scale_line);
  scale_caption->setMinimumWidth(70);
  scale_row->addWidget(scale_caption, 0, Qt::AlignTop);
  for (int i = 0; i < 2; ++i) {
    scale_[i] = number_field(scale_line, i ? "fillScaleV" : "fillScaleU", -1000, 1000);
    auto *slider = scale_sliders_[i] = new QSlider(Qt::Horizontal, scale_line);
    slider->setObjectName(QString("fillScaleSlider%1").arg(i));
    slider->setRange(1, 1000);
    slider->setValue(100);
    if (i == 1) {
      linked_ = new QCheckBox(scale_line);
      linked_->setObjectName("fillScaleLock");
      linked_->setText(QString::fromUtf8("🔒"));
      linked_->setToolTip("Link scale");
      linked_->setStyleSheet(bts::theme::qss(
          "QCheckBox{spacing:5px;border:1px solid @Border@;background:@Raised@;padding:1px 3px;} QCheckBox::indicator{width:16px;height:16px;} QCheckBox:checked{border-color:@Accent@;}"));
      scale_row->addWidget(linked_, 0, Qt::AlignBottom);
    }
    scale_row->addWidget(axis_column(scale_line, scale_[i], slider), 1);
    connect(slider, &QSlider::valueChanged, scale_[i], [this, i](int v) {
      scale_[i]->setValue(v / 100.);
    });
  }
  rows->addWidget(scale_line);
  for (int i = 0; i < 2; ++i)
    connect(scale_[i], &QDoubleSpinBox::valueChanged, this, [this, i](double v) {
      auto p = state_;
      p.scale[i] = std::abs(v) < .001 ? .001 : v;
      if (p.linked)
        p.scale[1 - i] = p.scale[i];
      emit_change(p);
    });
  connect(linked_, &QCheckBox::toggled, this, [this](bool v) {
    auto p = state_;
    p.linked = v;
    if (v)
      p.scale[1] = p.scale[0];
    emit_change(p);
  });
  const auto slider_row =
      [&](const QString &label, QDoubleSpinBox *spin, int low, int high, double multiplier) {
        auto *line = new QWidget(transforms);
        auto *row = new QHBoxLayout(line);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);
        auto *caption = new QLabel(label, line);
        caption->setMinimumWidth(70);
        row->addWidget(caption, 0, Qt::AlignTop);
        place_value(spin);
        auto *slider = new QSlider(Qt::Horizontal, line);
        slider->setRange(low, high);
        row->addWidget(axis_column(line, spin, slider), 1);
        rows->addWidget(line);
        connect(slider, &QSlider::valueChanged, spin, [spin, multiplier](int value) {
          spin->setValue(value / multiplier);
        });
        connect(spin, &QDoubleSpinBox::valueChanged, slider, [slider, multiplier](double v) {
          const QSignalBlocker blocker(slider);
          slider->setValue(qRound(v * multiplier));
        });
        return line;
      };
  rotation_ = number_field(transforms, "fillUvRotation", -360000, 360000, 1);
  slider_row("Rotation", rotation_, -1800, 1800, 10);
  connect(rotation_, &QDoubleSpinBox::valueChanged, this, [this](double v) {
    auto p = state_;
    p.rotation = v;
    emit_change(p);
  });
  auto *offset_line = new QWidget(transforms);
  auto *offset_row = new QHBoxLayout(offset_line);
  offset_row->setContentsMargins(0, 0, 0, 0);
  offset_row->setSpacing(6);
  auto *offset_caption = new QLabel("Offset", offset_line);
  offset_caption->setMinimumWidth(70);
  offset_row->addWidget(offset_caption, 0, Qt::AlignTop);
  for (int i = 0; i < 2; ++i) {
    offset_[i] = number_field(transforms, QString("fillOffset%1").arg(i), -1000, 1000);
    auto *slider = new QSlider(Qt::Horizontal, offset_line);
    slider->setRange(-1000, 1000);
    offset_row->addWidget(axis_column(offset_line, offset_[i], slider), 1);
    connect(slider, &QSlider::valueChanged, offset_[i], [offset = offset_[i]](int value) {
      offset->setValue(value / 1000.);
    });
    connect(offset_[i], &QDoubleSpinBox::valueChanged, slider, [slider](double v) {
      const QSignalBlocker blocker(slider);
      slider->setValue(qRound(v * 1000));
    });
    connect(offset_[i], &QDoubleSpinBox::valueChanged, this, [this, i](double v) {
      auto p = state_;
      p.offset[i] = v;
      emit_change(p);
    });
  }
  offset_rows_[0] = offset_rows_[1] = offset_line;
  rows->addWidget(offset_line);
  auto *reset_uv = new QPushButton("Reset UV transforms", transforms);
  reset_uv->setObjectName("fillResetUvTransforms");
  rows->addWidget(reset_uv);
  connect(reset_uv, &QPushButton::clicked, this, [this] {
    if (edit_started)
      edit_started();
    auto p = state_;
    p.scale = {1, 1};
    p.offset = {0, 0};
    p.rotation = 0;
    p.linked = true;
    emit_change(p);
    if (edit_finished)
      edit_finished();
  });
  auto *mode_form = new QFormLayout;
  mode_form->setContentsMargins(0, 4, 0, 0);
  mode_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  rows->addLayout(mode_form);
  scale_mode_ = new QComboBox(transforms);
  scale_mode_->setObjectName("fillScaleMode");
  scale_mode_->addItems({"Tiling", "Physical size"});
  follow_column(scale_mode_);
  mode_form->addRow("Scale mode", scale_mode_);
  physical_size_ = new QWidget(transforms);
  auto *physical_form = new QFormLayout(physical_size_);
  physical_form->setContentsMargins(0, 0, 0, 0);
  physical_form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  custom_size_ = new QCheckBox("Custom size", physical_size_);
  custom_size_->setObjectName("fillCustomSize");
  physical_form->addRow(custom_size_);
  asset_size_ = new QLabel(physical_size_);
  asset_size_->setObjectName("fillEmbeddedSize");
  // "No embedded size. Using the custom dimensions below." is wider than the
  // panel; wrap it rather than widen the column.
  asset_size_->setWordWrap(true);
  asset_size_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  physical_form->addRow(asset_size_);
  for (int axis = 0; axis < 3; ++axis) {
    auto *size = size_cm_[axis] = number_field(
        physical_size_,
        QString("fillPhysicalSize%1").arg(QChar::fromLatin1("XYZ"[axis])),
        .000001,
        1000000000,
        6);
    size->setSuffix(" cm");
    physical_form->addRow(QStringList{"Width", "Height", "Depth"}[axis], size);
    connect(size, &QDoubleSpinBox::valueChanged, this, [this, axis](double value) {
      auto p = state_;
      p.custom_size_cm[axis] = value;
      emit_change(p);
    });
  }
  rows->addWidget(physical_size_);
  connect(scale_mode_, &QComboBox::currentIndexChanged, this, [this](int value) {
    auto p = state_;
    p.physical = value == 1;
    if (p.physical && std::any_of(p.asset_size_cm.begin(), p.asset_size_cm.end(), [](double v) {
          return v <= 0;
        }))
      p.custom_size = true;
    emit_change(p);
  });
  connect(custom_size_, &QCheckBox::toggled, this, [this](bool value) {
    auto p = state_;
    p.custom_size = value;
    emit_change(p);
  });
  spatial_disclosure_ = new QToolButton(settings);
  spatial_disclosure_->setText(QString::fromUtf8("▸ 3D projection settings"));
  spatial_disclosure_->setCheckable(true);
  spatial_disclosure_->setObjectName("fill3dDisclosure");
  spatial_disclosure_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  spatial_disclosure_->setStyleSheet("QToolButton{text-align:left;padding:2px 0;border:none;}");
  settings_layout->addWidget(spatial_disclosure_);
  spatial_controls_ = new QWidget(settings);
  auto *spatial_layout = new QVBoxLayout(spatial_controls_);
  spatial_layout->setContentsMargins(0, 0, 0, 0);
  settings_layout->addWidget(spatial_controls_);
  connect(spatial_disclosure_, &QToolButton::toggled, spatial_controls_, &QWidget::setVisible);
  for (int type = 0; type < 3; ++type)
    for (int axis = 0; axis < 3; ++axis) {
      auto *line = new QWidget(spatial_controls_);
      auto *row = new QHBoxLayout(line);
      row->setContentsMargins(0, 0, 0, 0);
      row->addWidget(new QLabel(QStringList{"Offset ", "Rotation ", "Scale "}[type] +
                                    QChar::fromLatin1("XYZ"[axis]),
                                line));
      auto *n = number_field(line,
                             QString("fill3d%1_%2").arg(type).arg(axis),
                             type == 2 ? -1000 :
                             type == 0 ? -1e6 :
                                         -360000,
                             type == 2 ? 1000 :
                             type == 0 ? 1e6 :
                                         360000,
                             type == 1 ? 1 : 3);
      spatial_[type][axis] = n;
      row->addWidget(n);
      auto *slider = new QSlider(Qt::Horizontal, line);
      slider->setRange(type == 2 ? 1 :
                       type == 0 ? -1000 :
                                   -1800,
                       type == 2 ? 1000 :
                       type == 0 ? 1000 :
                                   1800);
      spatial_sliders_[type][axis] = slider;
      row->addWidget(slider);
      spatial_layout->addWidget(line);
      const double multiplier = type == 1 ? 10 : 100;
      connect(slider, &QSlider::valueChanged, n, [n, multiplier](int v) {
        n->setValue(v / multiplier);
      });
      connect(n, &QDoubleSpinBox::valueChanged, this, [this, type, axis](double v) {
        auto p = state_;
        auto &values = type == 0 ? p.offset3 : type == 1 ? p.rotation3 : p.scale3;
        const double actual = type == 2 && std::abs(v) < .001 ? .001 : v;
        values[axis] = actual;
        if (type == 2 && p.linked3)
          p.scale3 = {actual, actual, actual};
        emit_change(p);
      });
    }
  linked3_ = new QCheckBox("Link 3D scale", spatial_controls_);
  linked3_->setObjectName("fill3dScaleLock");
  spatial_layout->addWidget(linked3_);
  connect(linked3_, &QCheckBox::toggled, this, [this](bool v) {
    auto p = state_;
    p.linked3 = v;
    if (v)
      p.scale3 = {p.scale3[0], p.scale3[0], p.scale3[0]};
    emit_change(p);
  });
  auto *manip_line = new QWidget(settings);
  manip_line->setObjectName("fillFrameControls");
  auto *manip_row = new QHBoxLayout(manip_line);
  manip_row->setContentsMargins(0, 0, 0, 0);
  settings_layout->addWidget(manip_line);
  manipulator_ = new QToolButton(manip_line);
  manipulator_->setText("UV frame");
  manipulator_->setCheckable(true);
  manipulator_->setObjectName("fillShowManipulator");
  manip_row->addWidget(manipulator_);
  connect(manipulator_, &QToolButton::toggled, this, [this](bool v) {
    auto p = state_;
    p.manipulator = v;
    emit_change(p);
  });
  for (int action = 0; action < 3; ++action) {
    auto *button = new QToolButton(manip_line);
    button->setText(QStringList{"↔", "↕", "↺"}[action]);
    button->setToolTip(
        QStringList{"Flip horizontally", "Flip vertically", "Reset UV transform"}[action]);
    manip_row->addWidget(button);
    connect(button, &QToolButton::clicked, this, [this, action] {
      auto p = state_;
      if (action < 2) {
        p.linked = false;
        p.scale[action] *= -1;
      }
      else {
        p.scale = {1, 1};
        p.offset = {0, 0};
        p.rotation = 0;
        p.linked = true;
      }
      emit_change(p);
    });
  }
  symmetry_ = new FillSymmetryPanel(settings);
  settings_layout->addWidget(symmetry_);
  symmetry_->changed = [this](std::shared_ptr<const FillSymmetry> value) {
    auto p = state_;
    p.symmetry = std::move(value);
    emit_change(p);
  };
  warp_disclosure_ = new QToolButton(transforms);
  warp_disclosure_->setText(QString::fromUtf8("▸ Warp"));
  warp_disclosure_->setCheckable(true);
  warp_disclosure_->setObjectName("fillWarpDisclosure");
  warp_disclosure_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  warp_disclosure_->setStyleSheet("QToolButton{text-align:left;padding:2px 0;border:none;}");
  warp_disclosure_->setToolTip("Warp projection grid");
  connect(warp_disclosure_, &QToolButton::toggled, this, [this](bool open) {
    warp_disclosure_->setText(QString::fromUtf8(open ? "▾ Warp" : "▸ Warp"));
    if (state_.mode != 5)
      warp_->setVisible(open);
  });
  auto *transform_rows = static_cast<QVBoxLayout *>(transforms_->layout());
  spatial_disclosure_->setParent(transforms_);
  spatial_controls_->setParent(transforms_);
  warp_->setParent(transforms_);
  symmetry_->setParent(transforms_);
  manipulator_->parentWidget()->setParent(transforms_);
  transform_rows->addWidget(spatial_disclosure_);
  transform_rows->addWidget(spatial_controls_);
  transform_rows->addWidget(warp_disclosure_);
  transform_rows->addWidget(warp_);
  transform_rows->addWidget(symmetry_);
  transform_rows->addWidget(manipulator_->parentWidget());
  connect(settings_tab_, &QToolButton::toggled, this, [this](bool on) {
    if (settings_page_)
      settings_page_->setVisible(!embedded_ && on);
    if (on && sphere_)
      sphere_->hide();
  });
  connect(material_tab_, &QToolButton::toggled, this, [this](bool on) {
    if (sphere_)
      sphere_->setVisible(!embedded_ && on);
  });
  channel_panel_ = new QWidget(this);
  channel_panel_->setObjectName("fillChannelsPanel");
  auto *channels_layout = new QVBoxLayout(channel_panel_);
  channels_layout->setContentsMargins(0, 8, 0, 0);
  channels_layout->setSpacing(6);
  layout->addWidget(channel_panel_);
  sphere_ = new MaterialSphere(channel_panel_);
  channels_layout->addWidget(sphere_, 0, Qt::AlignHCenter);
  sphere_->hide();
  material_heading_ = new QWidget(channel_panel_);
  material_heading_->setObjectName("fillMaterialHeading");
  auto *heading_layout = new QVBoxLayout(material_heading_);
  heading_layout->setContentsMargins(0, 2, 0, 0);
  heading_layout->setSpacing(4);
  auto *rule = new QWidget(material_heading_);
  rule->setFixedHeight(1);
  rule->setStyleSheet(bts::theme::qss("background:@Canvas@;"));
  heading_layout->addWidget(rule);
  auto *heading = new QLabel("MATERIAL", material_heading_);
  heading->setStyleSheet(bts::theme::qss("color:@Text@;font-weight:600;"));
  heading_layout->addWidget(heading);
  channels_layout->addWidget(material_heading_);
  channel_toggles_ = new QWidget(channel_panel_);
  channel_toggles_->setObjectName("fillChannelToggles");
  auto *toggle_grid = new QGridLayout(channel_toggles_);
  toggle_grid->setContentsMargins(0, 0, 0, 0);
  toggle_grid->setHorizontalSpacing(4);
  toggle_grid->setVerticalSpacing(4);
  channels_layout->addWidget(channel_toggles_);
  material_mode_ = new QToolButton(channel_panel_);
  material_mode_->setObjectName("fillMaterialMode");
  material_mode_->setText("Material mode\nNo Resource Selected");
  material_mode_->setToolButtonStyle(Qt::ToolButtonTextOnly);
  // A long resource name must not widen the column: the button takes the
  // column's width, and the full name is in the tooltip.
  material_mode_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  material_mode_->setMinimumHeight(44);
  material_mode_->setStyleSheet(bts::theme::qss(
      "QToolButton{background:@Raised@;border:1px solid @Border@;padding:6px 8px;text-align:left;color:@Text@;} QToolButton:hover{background:@Hover@;}"));
  channels_layout->addWidget(material_mode_);
  connect(material_mode_, &QToolButton::clicked, this, [this] {
    if (material_requested)
      material_requested();
  });
  native_panel_ = new NativeMaterialPanel(channel_panel_);
  native_panel_->setObjectName("fillNativeMaterialInputs");
  native_panel_->set_resource_inputs_enabled(false);
  native_panel_->hide();
  channels_layout->addWidget(native_panel_);
  native_panel_->edit_started = [this] {
    if (edit_started)
      edit_started();
  };
  native_panel_->edit_finished = [this] {
    if (edit_finished)
      edit_finished();
  };
  native_panel_->changed = [this](const NativeMaterialDescription &description) {
    auto p = state_;
    p.native_material = std::make_shared<const NativeMaterialDescription>(description);
    emit_change(std::move(p));
  };
  auto *native_images = new NativeMaterialImagePanel(channel_panel_);
  channel_panel_->setProperty("btsNativeImagePanel",
                              QVariant::fromValue(static_cast<QObject *>(native_images)));
  native_images->hide();
  channels_layout->addWidget(native_images);
  or_label_ = new QLabel("Or", channel_panel_);
  or_label_->setObjectName("fillMaterialOr");
  or_label_->setAlignment(Qt::AlignCenter);
  channels_layout->addWidget(or_label_);
  for (int channel = 0; channel < 15; ++channel) {
    auto *line = channel_rows_[channel] = new FillChannelRow(channel_panel_);
    line->setObjectName(QString("fillChannelRow%1").arg(channel));
    line->setProperty("fillChannel", channel);
    auto *column = new QVBoxLayout(line);
    column->setContentsMargins(0, 2, 0, 2);
    column->setSpacing(2);
    auto *header = new QHBoxLayout;
    header->setSpacing(4);
    column->addLayout(header);
    auto *enabled = channel_enabled_[channel] = new QCheckBox(channel_toggles_);
    enabled->setObjectName(QString("fillChannelEnabled%1").arg(channel));
    enabled->setToolTip("Layer channel. Turning off clears its authored data; Undo restores it.");
    enabled->setProperty("fillChannelToggle", true);
    enabled->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    enabled->setStyleSheet(bts::theme::qss(
        "QCheckBox::indicator{width:16px;height:16px;}"));
    enabled->hide();
    auto *label = new QLabel(channel ? QString("Channel %1").arg(channel) : QString("Base Color"),
                             line);
    label->hide();
    auto *choice = new QComboBox(line);
    choice->setMinimumContentsLength(1);
    choice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    choice->hide();
    if (channel == 0) {
      resource_ = choice;
      color_resource_label_ = label;
      choice->setObjectName("fillBaseColorResource");
      choice->addItems({"Uniform color", "Atom", "Load image…", "From Assets…", "Texture"});
    }
    else {
      channel_resources_[channel - 1] = choice;
      resource_rows_[channel - 1] = line;
      resource_labels_[channel - 1] = label;
      choice->setObjectName(QString("fillChannelResource%1").arg(channel));
      choice->addItems({"Uniform value", "Load image…", "From Assets…", "Texture"});
    }
    auto *header_button = channel_headers_[channel] = new QToolButton(line);
    header_button->setObjectName(channel ? QString("fillChannelHeader%1").arg(channel) :
                                           QString("fillBaseColorHeader"));
    header_button->setProperty("fillChannelHeader", true);
    header_button->setPopupMode(QToolButton::InstantPopup);
    header_button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    header_button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    header_button->setMinimumHeight(36);
    header_button->setStyleSheet(bts::theme::qss(
        "QToolButton{background:@Raised@;border:1px solid @Border@;padding:3px 8px;text-align:left;color:@Text@;} QToolButton:hover{background:@Hover@;} QToolButton::menu-indicator{image:none;width:0;}"));
    header->addWidget(header_button, 1);
    auto *menu = new QMenu(header_button);
    header_button->setMenu(menu);
    connect(menu, &QMenu::aboutToShow, this, [choice, menu] {
      menu->clear();
      for (int i = 0; i < choice->count(); ++i) {
        auto *action = menu->addAction(choice->itemText(i));
        action->setEnabled(!choice->itemData(i, Qt::UserRole + 1).toBool());
        connect(action, &QAction::triggered, choice, [choice, i] { choice->setCurrentIndex(i); });
      }
    });
    auto *invert = channel_invert_[channel] = new QToolButton(line);
    invert->setObjectName(QString("fillChannelInvert%1").arg(channel));
    invert->setText(QString::fromUtf8("○"));
    invert->setToolTip(channel == 0 || channel == 3 ? "Choose resource" : "Invert value");
    invert->setFixedSize(18, 18);
    invert->setStyleSheet(bts::theme::qss(
        "QToolButton{background:@Raised@;border:1px solid @Border@;border-radius:9px;padding:0;color:@Text@;}"));
    connect(invert, &QToolButton::clicked, this, [this, channel, choice, header_button] {
      if ((channel == 0 && !mask_mode_) || channel == 3) {
        header_button->showMenu();
        return;
      }
      if (auto *spin = uniform_rows_[channel] ?
                           uniform_rows_[channel]->findChild<QDoubleSpinBox *>() :
                           nullptr)
        spin->setValue(spin->maximum() + spin->minimum() - spin->value());
    });
    auto *uniform = uniform_rows_[channel] = new QWidget(line);
    auto *values = new QVBoxLayout(uniform);
    values->setContentsMargins(0, 0, 0, 0);
    values->setSpacing(0);
    auto *value_line = new QHBoxLayout;
    value_line->setContentsMargins(0, 0, 0, 0);
    value_line->setSpacing(4);
    value_line->addWidget(uniform, 1);
    value_line->addWidget(invert, 0, Qt::AlignVCenter);
    column->addLayout(value_line);
    auto *info = channel_info_[channel] = new QLabel(line);
    info->setObjectName(QString("fillChannelInfo%1").arg(channel));
    info->setWordWrap(true);
    column->addWidget(info);
    auto *alpha = channel_alpha_[channel] = new QCheckBox("Use alpha as mask", line);
    alpha->setObjectName(QString("fillChannelAlphaMask%1").arg(channel));
    alpha->setToolTip(
        "Data channels ignore file alpha by default, preserving signed height and bake margins. Enable to multiply coverage by the file alpha.");
    column->addWidget(alpha);
    connect(alpha, &QCheckBox::toggled, this, [this, channel](bool on) {
      auto p = state_;
      p.alpha_mask[channel] = on;
      emit_change(p);
    });
    auto *status = channel_status_[channel] = new QLabel(line);
    status->setObjectName(QString("fillChannelStatus%1").arg(channel));
    status->setWordWrap(true);
    column->addWidget(status);
    auto *loading = new QHBoxLayout;
    column->addLayout(loading);
    auto *progress = channel_progress_[channel] = new QProgressBar(line);
    progress->setObjectName(QString("fillChannelProgress%1").arg(channel));
    loading->addWidget(progress, 1);
    auto *cancel = channel_cancel_[channel] = new QPushButton("Cancel", line);
    cancel->setObjectName(QString("fillTextureCancel%1").arg(channel));
    loading->addWidget(cancel);
    info->hide();
    status->hide();
    progress->hide();
    cancel->hide();
    channels_layout->addWidget(line);
    connect(cancel, &QPushButton::clicked, this, [this, channel] {
      if (texture_cancelled)
        texture_cancelled(channel);
    });
    connect(enabled, &QCheckBox::toggled, this, [this, channel](bool value) {
      if (channel_enabled)
        channel_enabled(channel, value);
      refresh_channel_visibility();
    });
    connect(choice, &QComboBox::activated, this, [this, channel](int) {
      resource_channel_ = channel;
    });
    connect(choice, &QComboBox::currentIndexChanged, this, [this, channel](int index) {
      resource_channel_ = channel;
      const int file = channel ? 1 : 2, shelf = channel ? 2 : 3, texture = channel ? 3 : 4;
      if (index == file || index == shelf) {
        synchronize(state_);
        if (texture_requested)
          texture_requested(index == file, channel);
        return;
      }
      if (index == texture)
        return;
      if (texture_cancelled)
        texture_cancelled(channel);
      auto p = state_;
      fill_channel_texture(p, channel).reset();
      p.anchors[channel] = {};
      const auto id = QUuid(
          (channel ? channel_resources_[channel - 1] : resource_)->itemData(index).toString());
      if (!id.isNull()) {
        p.anchors[channel] = {
            id, anchor_channels_[channel] ? channel : 0, channel == 0 ? 0 : 1, true};
        if (!anchor_channels_[p.anchors[channel].channel])
          for (int c = 0; c < 15; ++c)
            if (anchor_channels_[c]) {
              p.anchors[channel].channel = c;
              break;
            }
      }
      if (channel == 0)
        p.atom = index == 1 && id.isNull();
      emit_change(p);
    });
    auto *options = anchor_options_[channel] = new QWidget(line);
    options->setObjectName(QString("fillAnchorOptions%1").arg(channel));
    auto *form = new QFormLayout(options);
    form->setContentsMargins(0, 0, 0, 0);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *source = anchor_source_channels_[channel] = new QComboBox(options);
    source->setObjectName(QString("fillAnchorChannel%1").arg(channel));
    auto *component = anchor_components_[channel] = new QComboBox(options);
    component->setObjectName(QString("fillAnchorComponent%1").arg(channel));
    component->addItems({"RGB", "R", "G", "B", "Coverage"});
    for (auto *field : {source, component}) {
      field->setMinimumWidth(0);
      field->setMinimumContentsLength(1);
      field->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
      field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }
    auto *coverage = anchor_coverage_[channel] = new QCheckBox("Use source coverage", options);
    coverage->setObjectName(QString("fillAnchorCoverage%1").arg(channel));
    form->addRow("Source channel", source);
    form->addRow("Extract", component);
    form->addRow(coverage);
    column->addWidget(options);
    options->hide();
    auto *jump = anchor_jump_[channel] = new QPushButton("Go to anchor", line);
    jump->setObjectName(QString("fillGoToAnchor%1").arg(channel));
    column->addWidget(jump);
    jump->hide();
    auto *warning = anchor_warning_[channel] = new QLabel(line);
    warning->setObjectName(QString("fillAnchorWarning%1").arg(channel));
    warning->setWordWrap(true);
    warning->setStyleSheet(bts::theme::qss("color:@Warning@"));
    column->addWidget(warning);
    warning->hide();
    connect(source, &QComboBox::currentIndexChanged, this, [this, channel](int i) {
      if (i < 0)
        return;
      auto p = state_;
      p.anchors[channel].channel = anchor_source_channels_[channel]->itemData(i).toInt();
      emit_change(p);
    });
    connect(component, &QComboBox::currentIndexChanged, this, [this, channel](int i) {
      if (i < 0)
        return;
      auto p = state_;
      p.anchors[channel].component = i;
      emit_change(p);
    });
    connect(coverage, &QCheckBox::toggled, this, [this, channel](bool on) {
      auto p = state_;
      p.anchors[channel].coverage = on;
      emit_change(p);
    });
    connect(jump, &QPushButton::clicked, this, [this, channel] {
      if (anchor_requested)
        anchor_requested(state_.anchors[channel].source);
    });
    new ImageDropFilter(
        line,
        [this, channel](const QStringList &paths) {
          resource_channel_ = channel;
          if (files_dropped)
            files_dropped(channel, paths);
        },
        [this, channel](const QString &asset) {
          resource_channel_ = channel;
          if (asset_dropped)
            asset_dropped(channel, asset);
        });
  }
  color_space_header_ = new QWidget(this);
  auto *color_header = new QHBoxLayout(color_space_header_);
  color_header->setContentsMargins(0, 0, 0, 0);
  auto *color_expand = color_space_disclosure_ = new QToolButton(color_space_header_);
  color_expand->setObjectName("fillColorSpaceDisclosure");
  color_expand->setCheckable(true);
  color_expand->setArrowType(Qt::RightArrow);
  color_header->addWidget(color_expand);
  color_header->addWidget(new QLabel("Color space", color_space_header_), 1);
  static_cast<QVBoxLayout *>(channel_rows_[0]->layout())->addWidget(color_space_header_);
  color_space_group_ = new QWidget(this);
  auto *color_form = new QFormLayout(color_space_group_);
  color_space_ = new QComboBox(color_space_group_);
  color_space_->setObjectName("fillTextureColorSpace");
  color_space_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  color_space_->setMinimumContentsLength(12);
  color_space_->addItem("Automatic (image metadata)", QString());
  color_space_->setToolTip(
      "Input interpretation for this layer usage. Stored pixels are converted to ACEScg; the original resource and other layers are unchanged.");
  color_form->addRow("Input color space", color_space_);
  auto *reset_space = new QToolButton(color_space_group_);
  reset_space->setObjectName("fillTextureColorSpaceReset");
  reset_space->setText("Restore automatic");
  color_form->addRow(reset_space);
  static_cast<QVBoxLayout *>(channel_rows_[0]->layout())->addWidget(color_space_group_);
  color_space_group_->hide();
  connect(color_expand, &QToolButton::toggled, this, [this, color_expand](bool open) {
    color_space_group_->setVisible(open && color_channel_visible_ && bool(state_.texture) &&
                                   !state_.atom);
    color_expand->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
  });
  connect(color_space_, &QComboBox::currentIndexChanged, this, [this] {
    if (state_.texture && color_space_changed) {
      color_space_changed(color_space_->currentData().toString());
      synchronize(state_);
    }
  });
  connect(reset_space, &QToolButton::clicked, this, [this] {
    if (state_.texture && color_space_changed)
      color_space_changed({});
  });
  connect(resource_, &QComboBox::activated, this, [this](int) { resource_channel_ = 0; });
  parameters_ = new QWidget(this);
  auto *params = new QFormLayout(parameters_);
  params->setContentsMargins(0, 0, 0, 0);
  static_cast<QVBoxLayout *>(channel_rows_[0]->layout())->addWidget(parameters_);
  invert_ = new QCheckBox(parameters_);
  border_ = new QCheckBox(parameters_);
  middle_ = new QCheckBox(parameters_);
  invert_->setObjectName("fillAtomInvert");
  border_->setObjectName("fillAtomBorderDots");
  middle_->setObjectName("fillAtomMiddleDot");
  width_ = number_field(parameters_, "fillAtomBorderWidth", 0, 1);
  params->addRow("Invert", invert_);
  params->addRow("Border Dots", border_);
  params->addRow("Middle Dot", middle_);
  params->addRow("Border Width", width_);
  connect(invert_, &QCheckBox::toggled, this, [this](bool v) {
    auto p = state_;
    p.invert = v;
    emit_change(p);
  });
  connect(border_, &QCheckBox::toggled, this, [this](bool v) {
    auto p = state_;
    p.border_dots = v;
    emit_change(p);
  });
  connect(middle_, &QCheckBox::toggled, this, [this](bool v) {
    auto p = state_;
    p.middle_dot = v;
    emit_change(p);
  });
  connect(width_, &QDoubleSpinBox::valueChanged, this, [this](double v) {
    auto p = state_;
    p.border_width = v;
    emit_change(p);
  });
  for (auto *slider : findChildren<QSlider *>()) {
    connect(slider, &QSlider::sliderPressed, this, [this] {
      if (edit_started)
        edit_started();
    });
    connect(slider, &QSlider::sliderReleased, this, [this] {
      if (edit_finished)
        edit_finished();
    });
  }
  for (auto *spin : findChildren<QDoubleSpinBox *>())
    if (!warp_->isAncestorOf(spin))
      connect(spin, &QDoubleSpinBox::editingFinished, this, [this] {
        for (auto *slider : findChildren<QSlider *>())
          if (slider->isSliderDown())
            return;
        if (edit_finished)
          edit_finished();
      });
  synchronize({});
}
void FillPanel::emit_change(FillProjection p)
{
  property_event("mapping");
  validate_fill_projection(p);
  synchronize(p);
  if (changed)
    changed(p);
}
QString FillPanel::anchor_name(const QUuid &id) const
{
  for (const auto &choice : anchor_choices_)
    if (choice.id == id)
      return choice.name;
  return "Missing anchor";
}
// The mask editor renames all child object names, and WorkspaceShell reparents
// channel_panel_. Retain the exact owned object independently of either change.
NativeMaterialImagePanel *FillPanel::native_image_panel() const
{
  auto *owned = channel_panel_->property("btsNativeImagePanel").value<QObject *>();
  if (!owned || owned->parent() != channel_panel_)
    throw std::logic_error("Native image panel ownership is missing");
  return static_cast<NativeMaterialImagePanel *>(owned);
}
void FillPanel::set_anchor_context(const TextureSet *set, const QUuid &consumer)
{
  native_image_panel()->target_context(
      set ? set->id.toString() + consumer.toString() + QString::number(set->selected_mask) +
                QString::number(set->selected_geometry) + set->selected_effect.toString() :
            QString());
  anchor_choices_.clear();
  anchor_channels_ = {};
  anchor_channel_names_.clear();
  if (!set)
    return;
  for (const auto &point : TextureDocument::mask_anchors(*set)) {
    AnchorReference ref;
    ref.source = point.id;
    const auto reason = set->selected_mask && !set->selected_effect.isNull() ?
                            TextureDocument::mask_effect_anchor_reference_problem(
                                *set, consumer, set->selected_effect, ref) :
                            TextureDocument::mask_anchor_problem(*set, consumer, point.id);
    anchor_choices_.push_back({point.id, point.name, reason, point.mask});
  }
  for (int c = 0; c < 15; ++c) {
    anchor_channels_[c] = c < 5   ? set->channels[c] :
                          c == 5  ? set->ao_channel :
                          c == 14 ? set->displacement.channel :
                                    set->users[c - 6].present;
    anchor_channel_names_.append(c < 5   ? QString(channel_names[c]) :
                                 c == 5  ? QString("Ambient occlusion") :
                                 c == 14 ? QString("Displacement") :
                                           QString::fromStdString(set->users[c - 6].name));
  }
}
void FillPanel::refresh_anchor_controls()
{
  for (int c = 0; c < 15; ++c) {
    auto *choice = c ? channel_resources_[c - 1] : resource_;
    const QSignalBlocker a(choice), b(anchor_source_channels_[c]), d(anchor_components_[c]),
        e(anchor_coverage_[c]);
    const int fixed = c ? 4 : 5;
    while (choice->count() > fixed)
      choice->removeItem(choice->count() - 1);
    for (const auto &source : anchor_choices_)
      if (source.problem.isEmpty())
        choice->addItem("Anchor: " + source.name, source.id.toString());
    const auto &ref = state_.anchors[c];
    const bool anchored = !ref.source.isNull();
    if (!anchored) {
      anchor_options_[c]->hide();
      anchor_jump_[c]->hide();
      anchor_warning_[c]->hide();
      continue;
    }
    const auto source = std::find_if(anchor_choices_.begin(),
                                     anchor_choices_.end(),
                                     [&](const auto &point) { return point.id == ref.source; });
    QString problem;
    if (anchored) {
      problem = source == anchor_choices_.end() ?
                    QString("The anchor is missing from this Texture Set.") :
                    source->problem;
      if (problem.isEmpty() && !source->mask && !anchor_channels_[ref.channel])
        problem = "The referenced channel is unavailable in this Texture Set.";
      int index = choice->findData(ref.source.toString());
      if (index < 0) {
        choice->addItem("Unavailable: " + anchor_name(ref.source), ref.source.toString());
        index = choice->count() - 1;
        choice->setItemData(index, true, Qt::UserRole + 1);
      }
      choice->setCurrentIndex(index);
    }
    auto *channels = anchor_source_channels_[c];
    channels->clear();
    for (int input = 0; input < 15; ++input)
      if (input != 3 && (anchor_channels_[input] || input == ref.channel))
        channels->addItem(anchor_channel_names_.value(input, QString("Channel %1").arg(input)),
                          input);
    channels->setCurrentIndex(channels->findData(ref.channel));
    anchor_components_[c]->setCurrentIndex(ref.component);
    anchor_coverage_[c]->setChecked(ref.coverage);
    anchor_options_[c]->setVisible(fill_context_ && anchored && source != anchor_choices_.end() &&
                                   !source->mask);
    anchor_jump_[c]->setVisible(fill_context_ && anchored && source != anchor_choices_.end());
    anchor_warning_[c]->setText(problem.isEmpty() ? QString{} :
                                                    problem + " Missing input is black.");
    anchor_warning_[c]->setVisible(fill_context_ && !problem.isEmpty());
    if (anchored) {
      channel_info_[c]->setText("Anchor: " + anchor_name(ref.source) +
                                " — matching Texture Set UVs");
      channel_info_[c]->setVisible(fill_context_);
    }
  }
}
void FillPanel::set_color_spaces(const QStringList &names)
{
  native_image_panel()->set_color_spaces(names);
  const QSignalBlocker block(color_space_);
  color_space_->clear();
  color_space_->addItem("Automatic (image metadata)", QString());
  for (const auto &name : names)
    color_space_->addItem(name, name);
  synchronize(state_);
}
void FillPanel::synchronize(const FillProjection &p)
{
  symmetry_->synchronize(p.symmetry, fill_surface_projection(p));
  state_ = p;
  if (p.native_material)
    native_panel_->synchronize(*p.native_material);
  {
    const QSignalBlocker guard(color_space_);
    color_space_->setCurrentIndex(
        std::max(0,
                 color_space_->findData(
                     p.texture ? QString::fromStdString(p.texture->source_space) : QString())));
    update_color_space_visibility();
  }
  const bool match = p.mode == 6;
  manipulator_->parentWidget()->setVisible(!match);
  uv_disclosure_->setVisible(!match);
  transforms_->setVisible(!match && uv_disclosure_->isChecked());
  filtering_->setVisible(!match);
  filtering_label_->setVisible(!match);
  warp_->synchronize(p);
  warp_->setVisible(p.mode == 5);
  for (int channel = 1; channel < 15; ++channel) {
    auto *choice = channel_resources_[channel - 1];
    const QSignalBlocker blocker(choice);
    const auto &texture = fill_channel_texture(p, channel);
    choice->setItemText(3, texture ? QString::fromStdString(texture->name) : QString("Texture"));
    choice->setCurrentIndex(texture ? 3 : 0);
    choice->setToolTip(texture ? QString::fromStdString(texture->name) +
                                     (channel == 3 ? " — Non-Color RGB normal map" :
                                                     " — Non-Color/raw, Red channel") :
                                 QString("Uniform value"));
  }
  {
    const QSignalBlocker cylinder(cylinder_angle_);
    cylinder_angle_->setValue(p.cylinder_angle);
    const QSignalBlocker f(filtering_), w(wrap_), c(crop_), d(depth_culling_),
        b(backface_culling_), dh(depth_hardness_), ba(backface_angle_), bh(backface_hardness_);
    filtering_->setCurrentIndex(p.mode >= 2 ? p.filtering : 0);
    filtering_->setEnabled(p.mode >= 2);
    wrap_->setCurrentIndex(p.wrap);
    crop_->setCurrentIndex(p.shape_crop ? 1 : 0);
    depth_culling_->setChecked(p.depth_culling);
    depth_hardness_->setValue(p.depth_hardness);
    depth_hardness_->setEnabled(p.depth_culling);
    backface_culling_->setChecked(p.backface_culling);
    backface_angle_->setValue(p.backface_angle);
    backface_hardness_->setValue(p.backface_hardness);
    backface_angle_->setEnabled(p.backface_culling);
    backface_hardness_->setEnabled(p.backface_culling);
    planar_controls_->setVisible(fill_spatial_projection(p));
    auto *form = qobject_cast<QFormLayout *>(planar_controls_->layout());
    for (QWidget *field : std::initializer_list<QWidget *>{cylinder_angle_,
                                                           depth_culling_,
                                                           depth_hardness_,
                                                           backface_culling_,
                                                           backface_angle_,
                                                           backface_hardness_})
    {
      const bool visible = field == cylinder_angle_ ? p.mode == 4 :
                           (field == depth_culling_ || field == depth_hardness_) ?
                                                      (p.mode == 2 || p.mode == 5) :
                                                      (p.mode == 2 || p.mode == 4 || p.mode == 5);
      field->setVisible(visible);
      if (auto *label = form->labelForField(field))
        label->setVisible(visible);
    }
    const bool show_wrap = !match;
    wrap_->setVisible(show_wrap);
    if (wrap_label_)
      wrap_label_->setVisible(show_wrap);
  }

  {
    const QSignalBlocker mode(scale_mode_), custom(custom_size_);
    scale_mode_->setCurrentIndex(p.physical ? 1 : 0);
    custom_size_->setChecked(p.custom_size);
    const bool embedded = std::all_of(
        p.asset_size_cm.begin(), p.asset_size_cm.end(), [](double v) { return v > 0; });
    custom_size_->setEnabled(p.physical && embedded);
    asset_size_->setText(embedded ? QString("Embedded size: %1 × %2 × %3 cm")
                                        .arg(p.asset_size_cm[0])
                                        .arg(p.asset_size_cm[1])
                                        .arg(p.asset_size_cm[2]) :
                                    p.custom_size ?
                                    "No embedded size. Using the custom dimensions below." :
                                    "No embedded size. Turn on Custom size to set dimensions.");
    physical_size_->setVisible(!match);
    for (int axis = 0; axis < 3; ++axis) {
      const QSignalBlocker size(size_cm_[axis]);
      size_cm_[axis]->setValue(p.custom_size ? p.custom_size_cm[axis] : p.asset_size_cm[axis]);
      size_cm_[axis]->setEnabled(p.physical && p.custom_size);
      size_cm_[axis]->setToolTip(p.custom_size ? QString() :
                                                 QString("Turn on Custom size to set dimensions."));
    }
  }
  const QSignalBlocker projection_block(projection_), hardness_block(hardness_),
      hardness_slider_block(hardness_slider_), linked3_block(linked3_);
  hardness_slider_->setValue(qRound(p.hardness * 1000));
  projection_->setCurrentIndex(p.mode);
  hardness_->setValue(p.hardness);
  hardness_row_->setVisible(p.mode == 1);
  for (auto *row : offset_rows_)
    if (row)
      row->setVisible(p.mode != 1);
  spatial_disclosure_->setVisible(!match);
  spatial_controls_->setVisible(!match && spatial_disclosure_->isChecked());
  warp_disclosure_->setVisible(!match);
  warp_->setVisible(!match && (p.mode == 5 || warp_disclosure_->isChecked()));
  symmetry_->setVisible(!match);
  linked3_->setChecked(p.linked3);
  for (int type = 0; type < 3; ++type)
    for (int axis = 0; axis < 3; ++axis) {
      const QSignalBlocker n(spatial_[type][axis]), s(spatial_sliders_[type][axis]);
      const auto &values = type == 0 ? p.offset3 : type == 1 ? p.rotation3 : p.scale3;
      spatial_[type][axis]->setValue(values[axis]);
      spatial_sliders_[type][axis]->setValue(qRound(values[axis] * (type == 1 ? 10 : 100)));
      spatial_[type][axis]->setEnabled(type != 2 || !p.linked3 || axis == 0);
      spatial_sliders_[type][axis]->setEnabled(type != 2 || !p.linked3 || axis == 0);
    }

  const QSignalBlocker sa(scale_sliders_[0]), sb(scale_sliders_[1]);
  const QSignalBlocker a(scale_[0]), b(scale_[1]), c(offset_[0]), d(offset_[1]), e(rotation_),
      f(linked_), g(resource_), h(invert_), i(border_), j(middle_), k(width_), l(manipulator_);
  for (int i = 0; i < 2; ++i) {
    scale_[i]->setValue(p.scale[i]);
    scale_sliders_[i]->setValue(qRound(p.scale[i] * 100));
    offset_[i]->setValue(p.offset[i]);
  }
  scale_[1]->setEnabled(!p.linked);
  scale_sliders_[1]->setEnabled(!p.linked);
  linked_->setChecked(p.linked);
  rotation_->setValue(p.rotation);
  resource_->setItemText(4,
                         p.texture ? QString::fromStdString(p.texture->name) : QString("Texture"));
  resource_->setCurrentIndex(p.texture ? 4 : p.atom ? 1 : 0);
  resource_->setToolTip(p.texture ?
                            QString::fromStdString(p.texture->name) + " — packed texture, ACEScg" :
                            QString{});
  invert_->setChecked(p.invert);
  border_->setChecked(p.border_dots);
  middle_->setChecked(p.middle_dot);
  width_->setValue(p.border_width);
  manipulator_->setChecked(p.manipulator);
  parameters_->setVisible(fill_context_ && p.atom);
  refresh_anchor_controls();
  update_channel_headers();
  refresh_channel_visibility();
}
void FillPanel::update_color_space_visibility()
{
  const bool show = fill_context_ && color_channel_visible_ && bool(state_.texture) &&
                    !state_.atom;
  color_space_header_->setVisible(show);
  color_space_group_->setVisible(show && color_space_disclosure_->isChecked());
}
void FillPanel::set_channels(const std::array<bool, 15> &active, const QStringList &names)
{
  active_channels_ = active;
  color_channel_visible_ = active[0];
  update_color_space_visibility();
  for (int c = 0; c < 15; ++c) {
    QString name = names.value(c, c ? QString("Channel %1").arg(c) : QString("Base Color"));
    if (c == 3)
      name = "Normal";
    else if (c == 4)
      name = "Bump";
    else if (c == 14 && name.compare("Height", Qt::CaseInsensitive) == 0)
      name = "Displacement";
    channel_titles_[c] = name;
    channel_shorts_[c] = c == 0  ? QString("color") :
                         c == 1  ? QString("metal") :
                         c == 2  ? QString("rough") :
                         c == 3  ? QString("nrm") :
                         c == 4  ? QString("bump") :
                         c == 5  ? QString("ao") :
                         c == 14 ? QString("disp") :
                         name.compare("Scattering", Qt::CaseInsensitive) == 0 ?
                                   QString("scatt") :
                                   name.toLower().left(6);
    if (c == 0)
      color_resource_label_->setText(name);
    else
      resource_labels_[c - 1]->setText(name);
    channel_enabled_[c]->setText(channel_shorts_[c]);
    channel_enabled_[c]->setToolTip(
        c == 3 ?
            QString("Normal. Three-component tangent normal map. Not grayscale Bump.") :
        c == 4 ?
            QString(
                "Bump. One grayscale channel. Affects shading through bump-to-normal and does not move the surface.") :
        c == 14 ? QString("Displacement. Moves the surface. Separate from grayscale Bump.") :
                  QString("Enable this layer channel"));
    if (channel_headers_[c])
      channel_headers_[c]->setToolTip(channel_enabled_[c]->toolTip());
  }
  layout_channel_toggles();
  update_channel_headers();
  refresh_channel_visibility();
}
void FillPanel::layout_channel_toggles()
{
  if (!channel_toggles_)
    return;
  auto *grid = static_cast<QGridLayout *>(channel_toggles_->layout());
  while (auto *item = grid->takeAt(0))
    delete item;
  for (int column = 0; column < 3; ++column)
    grid->setColumnStretch(column, 1);
  std::vector<int> order{0, 1, 2, 3, 4, 14};
  for (int c = 6; c < 14; ++c)
    if (channel_titles_[c].compare("Scattering", Qt::CaseInsensitive) == 0)
      order.push_back(c);
  order.push_back(5);
  for (int c = 6; c < 14; ++c)
    if (std::find(order.begin(), order.end(), c) == order.end())
      order.push_back(c);
  int slot = 0;
  for (int c : order) {
    auto *box = channel_enabled_[c];
    if (!box)
      continue;
    if (embedded_ ||
        (!active_channels_[c] && c != 0 && c != 1 && c != 2 && c != 3 && c != 4 && c != 14))
    {
      box->hide();
      continue;
    }
    box->setText(channel_shorts_[c]);
    box->setVisible(fill_context_);
    grid->addWidget(box, slot / 3, slot % 3);
    ++slot;
  }
}
void FillPanel::update_channel_headers()
{
  for (int c = 0; c < 15; ++c) {
    if (!channel_headers_[c])
      continue;
    const QString title = channel_titles_[c].isEmpty() ?
                              c == 0 ? QString("Base Color") : QString("Channel %1").arg(c) :
                              channel_titles_[c];
    QString subtitle = mask_mode_ ? "uniform value" : "uniform color";
    if (!state_.anchors[c].source.isNull())
      subtitle = "Anchor: " + anchor_name(state_.anchors[c].source);
    else if (c == 0 && state_.atom)
      subtitle = "Atom";
    else if (const auto &texture = fill_channel_texture(state_, c))
      subtitle = QString::fromStdString(texture->name);
    channel_headers_[c]->setText(title + "\n" + subtitle);
  }
  if (!material_mode_)
    return;
  if (state_.material_resource.empty())
    material_mode_->setText("Material mode\nNo Resource Selected");
  else
    material_mode_->setText("Material mode\n" + (material_mode_text_.isEmpty() ?
                                                     QString("Resource") :
                                                     material_mode_text_));
  material_mode_->setToolTip(material_mode_->text());
}
void FillPanel::set_material_mode_text(const QString &text)
{
  material_mode_text_ = text;
  update_channel_headers();
}
void FillPanel::set_embedded(bool value)
{
  embedded_ = value;
  layout_channel_toggles();
  refresh_channel_visibility();
}
void FillPanel::set_mask_mode()
{
  mask_mode_ = true;
  embedded_ = true;
  resource_->setItemText(0, "Uniform value");
  channel_invert_[0]->setToolTip("Invert grayscale");
  layout_channel_toggles();
  refresh_channel_visibility();
}
void FillPanel::set_legacy_clamp(bool value)
{
  const QSignalBlocker block(wrap_);
  if (value) {
    if (wrap_->count() == 4) {
      wrap_->addItem("Clamp (legacy)");
      wrap_->setItemData(4, 0, Qt::UserRole - 1);
    }
    wrap_->setCurrentIndex(4);
  }
  else {
    if (wrap_->count() > 4)
      wrap_->removeItem(4);
    wrap_->setCurrentIndex(state_.wrap);
  }
}
void FillPanel::register_uniform_controls(int channel, const std::vector<QWidget *> &controls)
{
  uniform_controls_[channel] = controls;
  auto *layout = static_cast<QVBoxLayout *>(uniform_rows_[channel]->layout());
  for (auto *control : controls) {
    layout->addWidget(control);
    new ImageDropFilter(
        control,
        [this, channel](const QStringList &paths) {
          resource_channel_ = channel;
          if (files_dropped)
            files_dropped(channel, paths);
        },
        [this, channel](const QString &asset) {
          resource_channel_ = channel;
          if (asset_dropped)
            asset_dropped(channel, asset);
        });
  }
}
void FillPanel::set_fill_context(bool value)
{
  fill_context_ = value;
  update_color_space_visibility();
  refresh_channel_visibility();
}
void FillPanel::set_enabled_channels(const std::array<bool, 15> &values)
{
  for (int c = 0; c < 15; ++c) {
    const QSignalBlocker blocker(channel_enabled_[c]);
    channel_enabled_[c]->setChecked(values[c]);
  }
}
void FillPanel::refresh_channel_visibility()
{
  bool any = false;
  for (int c = 0; c < 15; ++c) {
    const auto &texture = fill_channel_texture(state_, c);
    const bool textured = fill_context_ && fill_channel_bound(state_, c);
    if (!fill_context_) {
      anchor_options_[c]->hide();
      anchor_jump_[c]->hide();
      anchor_warning_[c]->hide();
    }
    bool uniform_visible = false;
    for (auto *widget : uniform_controls_[c]) {
      if (fill_context_ && textured)
        widget->hide();
      const auto caption = [&](QLabel *label) {
        if (!label || !label->property("fillCaption").toBool())
          return;
        if (fill_context_)
          label->hide();
        else if (!widget->isHidden())
          label->show();
      };
      caption(qobject_cast<QLabel *>(widget));
      for (auto *label : widget->findChildren<QLabel *>())
        caption(label);
      const auto hide_in_fill = [&](QWidget *target) {
        if (!target || !target->property("fillHideInFill").toBool())
          return;
        if (fill_context_)
          target->hide();
        else if (!widget->isHidden())
          target->show();
      };
      const auto fill_only = [&](QWidget *target) {
        if (!target || !target->property("fillOnly").toBool())
          return;
        target->setVisible(fill_context_ && !textured);
      };
      hide_in_fill(widget);
      fill_only(widget);
      for (auto *child : widget->findChildren<QWidget *>()) {
        hide_in_fill(child);
        fill_only(child);
      }
      uniform_visible |= !widget->isHidden();
    }
    auto *choice = c ? channel_resources_[c - 1] : resource_;
    auto *label = c ? resource_labels_[c - 1] : color_resource_label_;
    choice->hide();
    label->hide();
    if (channel_headers_[c])
      channel_headers_[c]->setVisible(fill_context_);
    if (channel_invert_[c])
      channel_invert_[c]->setVisible(fill_context_ && !textured);
    if (channel_enabled_[c])
      channel_enabled_[c]->setVisible(
          fill_context_ && !embedded_ &&
          (active_channels_[c] || c == 0 || c == 1 || c == 2 || c == 3 || c == 4 || c == 14));
    channel_info_[c]->setVisible(fill_context_ &&
                                 (bool(texture) || !state_.anchors[c].source.isNull()));
    channel_alpha_[c]->setVisible(fill_context_ && bool(texture));
    {
      const QSignalBlocker block(channel_alpha_[c]);
      channel_alpha_[c]->setChecked(state_.alpha_mask[c]);
    }
    if (texture) {
      const int tiles = texture->tiles ? int(texture->tiles->size()) : 1;
      const auto space = texture->input_space.empty() ?
                             (texture->raw ? QString("Non-Color/raw, Red") :
                                             QString::fromStdString(texture->source_space.empty() ?
                                                                        "Automatic → ACEScg" :
                                                                        texture->source_space)) :
                             QString::fromStdString(texture->input_space);
      channel_info_[c]->setText(
          QString::fromStdString(texture->name) +
          QString(" — %1×%2, %3 tile(s) — ").arg(texture->width).arg(texture->height).arg(tiles) +
          space +
          (texture->range_valid && c != 0 ? QString(" — R min %1, max %2")
                                                .arg(texture->minimum, 0, 'g', 8)
                                                .arg(texture->maximum, 0, 'g', 8) :
                                            QString{}) +
          (c == 14 ? QString(" — Midlevel %1").arg(displacement_midlevel_, 0, 'g', 8) :
                     QString{}));
    }
    const bool visible = (fill_context_ ? active_channels_[c] &&
                                              (embedded_ || channel_enabled_[c]->isChecked()) :
                                          uniform_visible);
    channel_rows_[c]->setVisible(visible);
    any |= visible;
  }
  const bool chrome = fill_context_ && !embedded_;
  if (material_heading_)
    material_heading_->setVisible(chrome);
  if (channel_toggles_)
    channel_toggles_->setVisible(chrome);
  if (material_mode_)
    material_mode_->setVisible(chrome);
  if (or_label_)
    or_label_->setVisible(chrome);
  if (sphere_)
    sphere_->setVisible(!embedded_ && material_tab_ && material_tab_->isChecked());
  if (tabs_)
    tabs_->setVisible(!embedded_);
  if (settings_page_)
    settings_page_->setVisible(mask_mode_ ||
                               (!embedded_ && settings_tab_ && settings_tab_->isChecked()));
  channel_panel_->setVisible(any || chrome || (sphere_ && sphere_->isVisible()));
  parameters_->setVisible(fill_context_ && state_.atom);
  const bool native = fill_context_ && !mask_mode_ && bool(state_.native_material);
  native_panel_->setVisible(native);
  native_image_panel()->source_context(QString::fromStdString(state_.material_resource),
                                       native,
                                       native ? state_.native_material->height_policy :
                                                NativeHeightPolicy::None);
  for (int c = 0; c < 15; ++c) {
    const bool supported = c == 4 || !native || state_.native_material->channels.empty() ||
                           std::find(state_.native_material->channels.begin(),
                                     state_.native_material->channels.end(),
                                     c) != state_.native_material->channels.end();
    channel_enabled_[c]->setEnabled(supported);
    channel_enabled_[c]->setToolTip(
        native && c == 4 ?
            QString(
                "Native Bump gate. With Authored Height Off, controls supported source Normal/Bump shading; it does not create scalar H or add a Bump export. Raw authored Height uses its separate scalar policy. Turning off clears authored layer data; Undo restores it.") :
        supported ?
            QString("Layer channel. Turning off clears its authored data; Undo restores it.") :
            QString("This native shader does not provide this channel"));
  }
  const bool source_normal = native &&
                             state_.native_material->height_policy == NativeHeightPolicy::None;
  channel_enabled_[4]->setText(source_normal ? QString("normal") : QString("bump"));
  channel_enabled_[4]->setAccessibleName(source_normal ? QString("Normal / Bump") :
                                                         QString("Bump"));
  if (source_normal)
    channel_enabled_[4]->setToolTip(
        "Normal / Bump. Enables the Blender material's Normal Map and Bump shading. Height export requires a separate Authored Height setting. Turning off clears authored layer data; Undo restores it.");
  if (native) {
    for (auto *row : channel_rows_)
      if (row)
        row->hide();
    if (or_label_)
      or_label_->hide();
  }
}
void FillPanel::set_material_preview(const std::array<float, 4> &color,
                                     float metallic,
                                     float roughness,
                                     const std::array<float, 3> &normal)
{
  if (sphere_)
    static_cast<MaterialSphere *>(sphere_)->set_values(color, metallic, roughness, normal);
}
void FillPanel::set_load_status(
    int channel, const QString &text, int completed, int total, bool loading, bool error)
{
  if (channel < 0 || channel >= 15)
    return;
  auto *label = channel_status_[channel];
  label->setText(text);
  label->setStyleSheet(bts::theme::qss(error ? "color:@Error@" : "color:@Text@"));
  label->setVisible(fill_context_ && (loading || error));
  channel_progress_[channel]->setUpdatesEnabled(false);
  channel_progress_[channel]->setVisible(fill_context_ && loading);
  channel_progress_[channel]->setRange(0, total);
  channel_progress_[channel]->setValue(completed);
  channel_progress_[channel]->setUpdatesEnabled(true);
  channel_cancel_[channel]->setVisible(fill_context_ && loading);
  channel_rows_[channel]->setProperty("textureLoadError", error);
  static_cast<FillChannelRow *>(channel_rows_[channel])->set_error(error);
}
}  // namespace bts
