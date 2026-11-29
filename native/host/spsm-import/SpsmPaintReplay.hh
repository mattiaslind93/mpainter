// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "EffectPaint.hh"
#include "PaintPixels.hh"
#include "NativeGrunge.hh"
#include <memory>
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>
namespace bts {
// Replays a recorded 2D (UV view) stroke with mPainter's own round brush. The file
// stores the stroke path in UV, a brush diameter in UV units and the stamp spacing
// as a fraction of the diameter; no pressure is recorded.
struct SpsmPaintBrush {
  float diameter = .1f;  // UV units.
  float spacing = .2f;   // Fraction of the diameter between stamps.
  float flow = 1;
  float hardness = 0;
  float value = 1;  // Scalar painted into a mask.
  std::shared_ptr<const AlphaBitmap> alpha;  // Procedural tip; null draws the round shape.
};

// mPainter's own tip for a procedural brush alpha: a round dab with the stored
// hardness, broken up by the native spot grunge. `breakup` 0 is the plain dab, 1 the
// full spot pattern. The source graph is not read; only its stored controls are used.
inline std::shared_ptr<const AlphaBitmap> spsm_procedural_alpha(float hardness,
                                                                float breakup,
                                                                int seed,
                                                                bool invert)
{
  auto bitmap = std::make_shared<AlphaBitmap>();
  bitmap->width = bitmap->height = 64;
  bitmap->name = "SPSM procedural tip";
  bitmap->pixels.resize(64 * 64);
  BrushAlpha disk;
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      const double u = (x + .5) / 64, v = (y + .5) / 64;
      const float shape = disk.sample(u * 2 - 1, v * 2 - 1, std::clamp(hardness, 0.f, 1.f));
      const float spots = native_grunge(float(u), float(v), 4, seed, 1);
      float value = shape * std::lerp(1.f, spots, std::clamp(breakup, 0.f, 1.f));
      if (invert)
        value = shape * (1 - value);
      bitmap->pixels[std::size_t(y) * 64 + x] = value;
    }
  return bitmap;
}

// Stamp centres along a polyline, `step` apart, starting at the first point. A single
// point is one stamp. Distances are measured along the path, across segments.
inline std::vector<std::array<double, 2>> spsm_stroke_stamps(
    const std::vector<std::array<double, 2>> &points, double step)
{
  std::vector<std::array<double, 2>> result;
  if (points.empty())
    return result;
  if (!(step > 0) || !std::isfinite(step))
    throw std::invalid_argument("SPSM stroke spacing must be positive");
  result.push_back(points.front());
  double carried = 0;  // Path length since the last stamp.
  for (std::size_t i = 1; i < points.size(); ++i) {
    const auto &a = points[i - 1], &b = points[i];
    const double length = std::hypot(b[0] - a[0], b[1] - a[1]);
    if (length <= 0)
      continue;
    double position = step - carried;
    while (position <= length) {
      const double t = position / length;
      result.push_back({a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t});
      position += step;
    }
    carried = length - (position - step);
    if (result.size() > 4000000)
      throw std::invalid_argument("SPSM stroke produces too many stamps");
  }
  return result;
}

// Rasterizes strokes into the mask plane (channel 2) of tile 1001 at `resolution`.
// Stamps outside tile 1001 are clipped by the stamp itself.
inline std::size_t spsm_replay_mask_strokes(
    EffectPaint &paint,
    const std::vector<std::vector<std::array<double, 2>>> &strokes,
    const SpsmPaintBrush &brush,
    int resolution)
{
  if (!(brush.diameter > 0) || !std::isfinite(brush.diameter))
    throw std::invalid_argument("SPSM brush diameter must be positive");
  PaintPixels pixels = paint.pixels.tile(1001);
  PaintPixels::Stamp stamp;
  const double radius = brush.diameter / 2;
  stamp.axis_x = {radius, 0};
  stamp.axis_y = {0, radius};
  stamp.channels = {false, false, true, false, false};
  stamp.values.roughness = std::clamp(brush.value, 0.f, 1.f);
  stamp.flow = std::clamp(brush.flow, 0.f, 1.f);
  stamp.hardness = std::clamp(brush.hardness, 0.f, 1.f);
  stamp.alpha.kind = brush.alpha ? AlphaKind::Bitmap : AlphaKind::Shape;
  stamp.alpha.bitmap = brush.alpha;
  std::size_t count = 0;
  const double step = std::max(1e-5, double(brush.spacing) * brush.diameter);
  for (const auto &stroke : strokes)
    for (const auto &center : spsm_stroke_stamps(stroke, step)) {
      stamp.center = center;
      pixels.stamp(resolution, stamp);
      ++count;
    }
  if (count && !pixels.empty()) {
    paint.pixels.assign_tile(std::move(pixels), 1001);
    paint.resolution = resolution;
  }
  return count;
}

// Content strokes: one dab per position writes the given material values into the
// enabled channels (0 color, 1 metallic, 2 roughness, 4 bump) of the paint planes.
inline std::size_t spsm_replay_content_strokes(
    EffectPaint &paint,
    const std::vector<std::vector<std::array<double, 2>>> &strokes,
    const SpsmPaintBrush &brush,
    const MaterialValues &values,
    const std::array<bool, 5> &channels,
    int resolution)
{
  if (!(brush.diameter > 0) || !std::isfinite(brush.diameter))
    throw std::invalid_argument("SPSM brush diameter must be positive");
  PaintPixels pixels = paint.pixels.tile(1001);
  PaintPixels::Stamp stamp;
  const double radius = brush.diameter / 2;
  stamp.axis_x = {radius, 0};
  stamp.axis_y = {0, radius};
  stamp.channels = channels;
  stamp.values = values;
  stamp.flow = std::clamp(brush.flow, 0.f, 1.f);
  stamp.hardness = std::clamp(brush.hardness, 0.f, 1.f);
  stamp.alpha.kind = brush.alpha ? AlphaKind::Bitmap : AlphaKind::Shape;
  stamp.alpha.bitmap = brush.alpha;
  std::size_t count = 0;
  const double step = std::max(1e-5, double(brush.spacing) * brush.diameter);
  for (const auto &stroke : strokes)
    for (const auto &center : spsm_stroke_stamps(stroke, step)) {
      stamp.center = center;
      pixels.stamp(resolution, stamp);
      ++count;
    }
  if (count && !pixels.empty()) {
    paint.pixels.assign_tile(std::move(pixels), 1001);
    paint.resolution = resolution;
  }
  return count;
}
}  // namespace bts
