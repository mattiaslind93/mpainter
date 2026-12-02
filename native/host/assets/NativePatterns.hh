// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "NativeGrunge.hh"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace bts {
// Original pattern generators, evaluated in UV. The GLSL in GpuLayerPreviewInternals.inc
// mirrors these exactly; keep both in step.

// A square grid of round dots: `tiles` dots per UV unit, dot radius in cell units
// (0.5 touches the neighbours), a soft edge of `softness` cell units, the grid
// turned by `rotation` radians around the UV centre.
inline float native_circles(
    float u, float v, float tiles, float radius, float softness, float rotation)
{
  const float c = std::cos(rotation), s = std::sin(rotation);
  const float du = u - .5f, dv = v - .5f;
  const float x = (du * c - dv * s + .5f) * tiles, y = (du * s + dv * c + .5f) * tiles;
  const float fx = x - std::floor(x) - .5f, fy = y - std::floor(y) - .5f;
  const float distance = std::sqrt(fx * fx + fy * fy);
  return std::clamp((radius - distance) / std::max(softness, 1e-4f) + .5f, 0.f, 1.f);
}

// A square grid of square tiles: `tiles` per UV unit, tile half-size in cell units
// (0.5 closes the joints), a soft edge of `softness` cell units, turned like circles.
inline float native_squares(
    float u, float v, float tiles, float half_size, float softness, float rotation)
{
  const float c = std::cos(rotation), s = std::sin(rotation);
  const float du = u - .5f, dv = v - .5f;
  const float x = (du * c - dv * s + .5f) * tiles, y = (du * s + dv * c + .5f) * tiles;
  const float fx = x - std::floor(x) - .5f, fy = y - std::floor(y) - .5f;
  const float distance = std::max(std::abs(fx), std::abs(fy));
  return std::clamp((half_size - distance) / std::max(softness, 1e-4f) + .5f, 0.f, 1.f);
}

// Pixelated digital camouflage: square cells, `cells` per UV unit. Each cell gets
// one of `tones` tones from three hashed scales (cell, 2x2 block, 4x4 block), so
// tones clump into blocky patches. Pure integer arithmetic: the GPU and the CPU
// pick the same tone for every cell.
inline int native_camo_tone(float u, float v, float cells, int seed, int tones)
{
  const int x = int(std::floor(u * cells)), y = int(std::floor(v * cells));
  const auto s = std::uint32_t(seed);
  const auto h = [&](int px, int py, std::uint32_t salt) {
    return grunge_hash(std::uint32_t(px), std::uint32_t(py), s + salt) & 65535u;
  };
  const auto floor_div = [](int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); };
  const std::uint32_t weighted = 2u * h(x, y, 101u) +
                                 3u * h(floor_div(x, 2), floor_div(y, 2), 211u) +
                                 5u * h(floor_div(x, 4), floor_div(y, 4), 307u);
  const auto count = std::uint32_t(std::clamp(tones, 1, 8));
  // weighted < 655360 and count <= 8, so the product fits in 32 bits as in GLSL.
  return int(std::min(count - 1u, weighted * count / 655360u));
}

// band >= 0: 1 inside cells of that tone, else 0 (a disjoint mask per tone, so the
// tones can be tinted and summed). band < 0: the tone index scaled to [0, 1].
inline float native_camo(float u, float v, float cells, int seed, int tones, int band)
{
  const int tone = native_camo_tone(u, v, cells, seed, tones);
  if (band >= 0)
    return tone == band ? 1.f : 0.f;
  const int count = std::clamp(tones, 1, 8);
  return count > 1 ? float(tone) / float(count - 1) : 0.f;
}
}  // namespace bts
