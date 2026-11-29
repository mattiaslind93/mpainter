// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "EffectPaint.hh"
#include "PaintPixels.hh"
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
};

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
  stamp.alpha.kind = AlphaKind::Shape;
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
