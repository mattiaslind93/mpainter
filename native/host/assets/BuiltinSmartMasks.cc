// SPDX-License-Identifier: GPL-3.0-or-later
#include "BuiltinSmartMasks.hh"
#include "BuiltinMaskNames.hh"
#include "FillTexturePool.hh"
#include <QFile>
#include <QImage>
#include <QResource>
#include <algorithm>
#include <array>
#include <map>
#include <atomic>
#include <stdexcept>
#include <string_view>

// Keep this outside namespace bts: Qt's generated initializer is global.
static void initialize_builtin_grunges()
{
  Q_INIT_RESOURCE(builtin_grunges);
}
namespace bts {
namespace {
std::atomic_uint64_t rcc_decodes = 0;
struct Recipe {
  const char *name, *image;
  int generator;
  float contrast, bias, opacity, scale, gamma;
};
constexpr std::array recipes{
    Recipe{"Rust", "rust_spots", 9, 1.8f, -.05f, .72f, .28f, .85f},
    Recipe{"Edge Wear", "edge_wear", 8, 2.f, .20f, .65f, .34f, .9f},
    Recipe{"Crease Dirt", "crease_dirt", 9, 2.f, .3f, .8f, .32f, .82f},
    Recipe{"Moss", "moss_organic", 9, 1.4f, -.12f, .78f, .42f, 1.15f},
    Recipe{"Ground Dirt", "ground_mud", 1, 2.f, -.1f, .8f, .38f, .95f},
    Recipe{"Scratches", "scratches", 8, 2.f, .15f, .9f, .2f, .85f},
    Recipe{"Leaks & Stains", "leaks_streaks", 9, 2.8f, -.05f, .92f, .42f, .88f},
    Recipe{"Surface Dust", "fine_dust", 6, 1.2f, .02f, .55f, .24f, 1.15f}};
QUuid builtin_id(const QString &name)
{
  return QUuid::createUuidV5(QUuid("{954c6511-3b9d-4f1f-bbdd-173dfbb99b69}"), name.toUtf8());
}
MaskEffect generator(int kind,
                     const char *name,
                     LayerBlend blend = LayerBlend::Normal,
                     float opacity = 1)
{
  MaskEffect e;
  e.kind = MaskEffectKind::Generator;
  e.generator = kind;
  e.name = name;
  e.blending = blend;
  e.opacity = opacity;
  e.response = 1;
  e.optional_inputs = true;
  e.map_filter = 1;
  e.ao_influence = .8f;
  e.curvature_influence = .8f;
  e.triplanar_grunge = true;
  e.surface_fallback = true;
  e.position_influence = .15f;
  e.normal_influence = .15f;
  e.thickness_influence = .15f;
  return e;
}
struct Grunge {
  StudioAsset image;
  std::shared_ptr<FillTexture> texture;
};
// Decodes one bundled grunge once; masks that share a grunge share its pixels.
const Grunge &bundled_grunge(std::map<QString, Grunge> &cache, const char *image_name)
{
  const auto filename = QString("grunge_%1.png").arg(image_name);
  if (const auto found = cache.find(filename); found != cache.end())
    return found->second;
  QFile source(":/builtin-grunges/" + filename);
  if (!source.open(QIODevice::ReadOnly))
    throw std::runtime_error("Bundled grunge input is missing");
  StudioAsset image;
  image.id = builtin_id(filename);
  image.filename = filename;
  auto label = QString::fromLatin1(image_name);
  label.replace('_', ' ');
  for (int i = 0; i < label.size(); ++i)
    if (i == 0 || label[i - 1] == ' ')
      label[i] = label[i].toUpper();
  image.name = "Grunge " + label;
  image.usages = {"texture", "procedural", "grunge"};
  image.scope = AssetScope::Builtin;
  image.search_terms = {"builtin:grunge", "user-supplied", "tileable", "non-color"};
  image.bytes = source.readAll();
  const auto decoded = QImage::fromData(image.bytes, "PNG");
  ++rcc_decodes;
  if (decoded.isNull() || decoded.size() != QSize(512, 512) || !decoded.isGrayscale())
    throw std::runtime_error("Invalid bundled grayscale grunge");
  auto texture = std::make_shared<FillTexture>();
  texture->asset = image.id.toString(QUuid::WithoutBraces).toStdString();
  texture->hash = image.hash().toStdString();
  texture->name = image.name.toStdString();
  texture->raw = true;
  texture->input_space = "Non-Color/raw";
  texture->width = decoded.width();
  texture->height = decoded.height();
  auto pixels = std::make_shared<std::vector<FillTexture::Pixel>>(std::size_t(texture->width) *
                                                                  texture->height);
  for (int y = 0; y < texture->height; ++y)
    for (int x = 0; x < texture->width; ++x) {
      const float v = qRed(decoded.pixel(x, texture->height - 1 - y)) / 255.f;
      (*pixels)[std::size_t(y) * texture->width + x] = {v, v, v, 1};
    }
  texture->pixels = intern_fill_texture_pixels(*texture, std::move(pixels));
  texture->validate();
  return cache.emplace(filename, Grunge{std::move(image), std::move(texture)}).first->second;
}
MaskEffect triplanar_grunge(const Grunge &grunge,
                            std::string name,
                            LayerBlend blend,
                            float opacity,
                            std::array<double, 3> scale)
{
  MaskEffect fill;
  fill.kind = MaskEffectKind::Fill;
  fill.name = std::move(name);
  fill.blending = blend;
  fill.opacity = opacity;
  fill.mapping.projection.mode = 1;
  fill.mapping.projection.texture = grunge.texture;
  fill.mapping.projection.scale3 = scale;
  fill.mapping.projection.hardness = .35;
  fill.mapping.projection.alpha_mask[0] = false;
  return fill;
}
// Coverage and Softness from the node groups: smoothstep(1 - softness, 1 + softness,
// terms + coverage), written as the input range of a Levels effect.
MaskEffect coverage_levels(float coverage, float softness)
{
  MaskEffect levels;
  levels.kind = MaskEffectKind::Levels;
  levels.name = "Coverage & Softness";
  levels.levels.input_low = std::clamp(1 - coverage - softness, 0.f, .98f);
  levels.levels.input_high = std::clamp(1 - coverage + softness, levels.levels.input_low + .02f, 1.f);
  levels.levels.gamma = 1;
  levels.levels.clamp = true;
  return levels;
}
StudioAsset publish(LayerMask mask, const BuiltinMaskName &entry, QStringList search_terms)
{
  StudioAsset preset;
  preset.name = QString::fromUtf8(entry.name.data(), entry.name.size());
  preset.filename = QString::fromUtf8(entry.slug.data(), entry.slug.size()) + ".btsmask";
  preset.id = builtin_id(preset.filename);
  preset.scope = AssetScope::Builtin;
  preset.usages = {"smartmask"};
  preset.search_terms = std::move(search_terms);
  preset.smart_mask = std::make_shared<const LayerMask>(std::move(mask));
  preset.bytes = write_mask_preset(*preset.smart_mask);
  hydrate_asset_presets(preset);
  return preset;
}
// Mattias Lind's NG_RustMask Blender node group: edges + cavities + top/bottom facing
// + deposits + scratches + specks + noise, summed and cut by Coverage and Softness.
// Each term is one effect whose opacity is the node group's Amount input.
LayerMask rust_mask(std::map<QString, Grunge> &grunges)
{
  LayerMask mask;
  mask.background = 0;
  auto edges = generator(8, "Edges");
  edges.contrast = 1.6f;
  edges.bias = .1f;
  mask.effects.push_back(edges);
  auto cavities = generator(3, "Cavities", LayerBlend::LinearDodge, .7f);
  cavities.invert = true;
  mask.effects.push_back(cavities);
  auto top = generator(6, "Top Facing", LayerBlend::LinearDodge, .15f);
  top.light_direction = {0, 0, 1};
  top.curve = 1;
  mask.effects.push_back(top);
  auto bottom = generator(6, "Bottom Facing", LayerBlend::LinearDodge, .35f);
  bottom.light_direction = {0, 0, -1};
  bottom.curve = 1;
  mask.effects.push_back(bottom);
  mask.effects.push_back(triplanar_grunge(bundled_grunge(grunges, "crease_dirt"),
                                          "Deposits",
                                          LayerBlend::LinearDodge,
                                          .45f,
                                          {.3, .3, .3}));
  mask.effects.push_back(triplanar_grunge(bundled_grunge(grunges, "scratches"),
                                          "Scratches",
                                          LayerBlend::LinearDodge,
                                          .25f,
                                          {.7, .7, .7}));
  mask.effects.push_back(triplanar_grunge(bundled_grunge(grunges, "rust_spots"),
                                          "Specks",
                                          LayerBlend::LinearDodge,
                                          .25f,
                                          {.9, .9, .9}));
  auto noise = generator(7, "Noise", LayerBlend::Overlay, .5f);
  noise.grunge_scale = 3;
  noise.grunge_seed = 17;
  mask.effects.push_back(noise);
  mask.effects.push_back(coverage_levels(.3f, .12f));
  return mask;
}
// Mattias Lind's NG_DripGrime Blender node group: runoff under overhangs and rain from
// above through vertical streaks, plus cavity grime, pooling on upward faces and noise,
// cut by Coverage and Softness.
LayerMask drip_grime(std::map<QString, Grunge> &grunges)
{
  LayerMask mask;
  mask.background = 0;
  auto runoff = generator(3, "Runoff");
  runoff.invert = true;
  runoff.contrast = 1.4f;
  mask.effects.push_back(runoff);
  auto rain = generator(6, "Rain From Above", LayerBlend::LinearDodge, .3f);
  rain.light_direction = {0, 0, 1};
  rain.curve = 1;
  mask.effects.push_back(rain);
  // Runoff and rain both follow the streaks, as in the node group. Streaks stretch
  // along world Z like its Streak Length Scale (0.6); opacity 0.75 keeps its
  // Runoff Haze (0.25) between streaks.
  mask.effects.push_back(triplanar_grunge(bundled_grunge(grunges, "leaks_streaks"),
                                          "Streaks",
                                          LayerBlend::Multiply,
                                          .75f,
                                          {.45, .45, .27}));
  mask.effects.push_back(generator(9, "Cavity", LayerBlend::LinearDodge, .35f));
  auto pooling = generator(6, "Pooling", LayerBlend::LinearDodge, .25f);
  pooling.light_direction = {0, 0, 1};
  pooling.curve = 1;
  pooling.contrast = 2;
  pooling.bias = -.3f;
  mask.effects.push_back(pooling);
  auto noise = generator(7, "Noise", LayerBlend::Overlay, .3f);
  noise.grunge_scale = 4;
  noise.grunge_seed = 29;
  mask.effects.push_back(noise);
  mask.effects.push_back(coverage_levels(.4f, .25f));
  return mask;
}
std::vector<StudioAsset> make_assets()
{
  initialize_builtin_grunges();
  std::vector<StudioAsset> result;
  result.reserve(builtin_mask_names.size());
  std::map<QString, Grunge> grunges;
  std::size_t index = 0;
  for (const auto &recipe : recipes) {
    const auto name = std::string_view(recipe.name);
    const auto &grunge = bundled_grunge(grunges, recipe.image);
    const auto &image = grunge.image;
    const auto &texture = grunge.texture;
    LayerMask mask;
    mask.background = 0;
    auto base = generator(recipe.generator, "Mesh Maps");
    base.contrast = recipe.contrast;
    base.bias = recipe.bias;
    if (recipe.generator == 6) {
      base.name = "Upward World Normal";
      base.light_direction = {0, .35f, .93675f};
      base.curve = 1;
    }
    if (recipe.generator == 1) {
      base.name = "Bottom Position Falloff";
      base.axis = 2;
      base.invert = true;
      base.curve = 1;
    }
    // Keep exposed, unbaked surfaces useful without replacing the mesh-map response.
    if (name == "Leaks & Stains") {
      base.response = 2;
      base.axis = 1;
      base.grunge_pattern = 3;
      base.grunge_scale = 2;
      base.grunge_amount = .3f;
      base.ao_influence = .6f;
      base.curvature_influence = 1;
    }
    if (name == "Crease Dirt") {
      base.thickness_influence = .65f;
      base.curvature_influence = 1;
    }
    mask.effects.push_back(base);
    if (name == "Rust" || name == "Edge Wear" || name == "Leaks & Stains") {
      auto height = generator(1, "Position Height Gradient", LayerBlend::Multiply, .25f);
      height.axis = name == "Leaks & Stains" ? 1 : 2;
      height.invert = name != "Edge Wear" && name != "Leaks & Stains";
      height.curve = 1;
      mask.effects.push_back(height);
    }
    if (recipe.generator == 6 || recipe.generator == 1) {
      auto cavities = generator(3, "Ambient Occlusion Cavities", LayerBlend::LinearDodge, .25f);
      cavities.invert = true;
      mask.effects.push_back(cavities);
    }
    if (name == "Ground Dirt") {
      auto upward = generator(6, "World Normal Exposure", LayerBlend::Multiply, .25f);
      upward.light_direction = {0, 0, 1};
      mask.effects.push_back(upward);
    }
    MaskEffect fill;
    fill.kind = MaskEffectKind::Fill;
    fill.name = "Tri-planar " + image.name.toStdString();
    fill.blending = LayerBlend::Multiply;
    fill.opacity = recipe.opacity;
    fill.mapping.projection.mode = 1;
    fill.mapping.projection.texture = texture;
    fill.mapping.projection.scale3 = {recipe.scale, recipe.scale, recipe.scale};
    fill.mapping.projection.hardness = .35;
    fill.mapping.projection.alpha_mask[0] = false;
    mask.effects.push_back(fill);
    MaskEffect levels;
    levels.kind = MaskEffectKind::Levels;
    levels.name = "Balance & Contrast";
    levels.levels.input_low = .06f;
    levels.levels.input_high = .94f;
    levels.levels.gamma = recipe.gamma;
    levels.levels.clamp = true;
    mask.effects.push_back(levels);
    StudioAsset preset;
    preset.name = recipe.name;
    preset.filename = QString::fromUtf8(builtin_mask_names[index].slug.data(),
                                        builtin_mask_names[index].slug.size()) +
                      ".btsmask";
    preset.id = builtin_id(preset.filename);
    preset.scope = AssetScope::Builtin;
    preset.usages = {"smartmask"};
    preset.search_terms = {"builtin:native-smart-mask", "mesh-maps", "triplanar", "editable"};
    preset.smart_mask = std::make_shared<const LayerMask>(std::move(mask));
    preset.bytes = write_mask_preset(*preset.smart_mask);
    hydrate_asset_presets(
        preset);  // Validate/cache once before publication; never decode per apply.
    result.push_back(std::move(preset));
    ++index;
  }
  // The two simple built-ins live in AssetCatalog in the reference. Keep all
  // ten masks together here, with the already shipped mPainter identities.
  for (int kind : {1, 2}) {
    LayerMask mask;
    mask.background = 0;
    MaskEffect effect;
    effect.kind = MaskEffectKind::Generator;
    effect.generator = kind;
    if (kind == 2) {
      effect.contrast = 4;
      effect.bias = -.5f;
    }
    mask.effects.push_back(effect);
    const auto &entry = builtin_mask_names[index++];
    StudioAsset preset;
    preset.name = QString::fromUtf8(entry.name.data(), entry.name.size());
    preset.filename = QString::fromUtf8(entry.slug.data(), entry.slug.size()) + ".btsmask";
    preset.id = builtin_id(preset.filename);
    preset.scope = AssetScope::Builtin;
    preset.usages = {"smartmask"};
    preset.search_terms = {"builtin:native-smart-mask", "mesh-maps", "editable"};
    preset.smart_mask = std::make_shared<const LayerMask>(std::move(mask));
    preset.bytes = write_mask_preset(*preset.smart_mask);
    hydrate_asset_presets(preset);
    result.push_back(std::move(preset));
  }
  result.push_back(publish(rust_mask(grunges),
                           builtin_mask_names[index++],
                           {"builtin:native-smart-mask", "mesh-maps", "triplanar", "editable", "rust"}));
  result.push_back(publish(drip_grime(grunges),
                           builtin_mask_names[index++],
                           {"builtin:native-smart-mask", "mesh-maps", "triplanar", "editable", "grime", "leaks"}));
  return result;
}
}  // namespace
std::uint64_t builtin_smart_mask_rcc_decodes()
{
  return rcc_decodes.load(std::memory_order_relaxed);
}
const std::vector<StudioAsset> &builtin_smart_mask_assets()
{
  static const auto assets = make_assets();
  return assets;
}
}  // namespace bts
