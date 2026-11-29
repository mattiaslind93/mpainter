// SPDX-License-Identifier: GPL-3.0-or-later
#include "MeshGenerator.hh"
#include "FilterEffect.hh"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <vector>

using namespace bts;

int main()
{
  // Circles: inside a dot at its centre, outside at the cell corner, symmetric.
  assert(native_circles(.5f / 12, .5f / 12, 12, .3f, .01f, 0) == 1 && "dot centre is inside");
  assert(native_circles(0.001f, 0.001f, 12, .3f, .01f, 0) == 0 && "cell corner is outside");
  const float edge = native_circles((.5f + .3f) / 4, .5f / 4, 4, .3f, .1f, 0);
  assert(std::abs(edge - .5f) < 1e-3f && "the soft edge is centred on the radius");
  assert(native_circles(.2f, .7f, 8, .45f, .02f, 0) ==
             native_circles(.2f + 1.f / 8, .7f, 8, .45f, .02f, 0) &&
         "the dot grid repeats every cell");
  const float turned = native_circles(.5f, .5f, 10, .3f, .02f, 1.5707963f);
  assert(std::abs(turned - native_circles(.5f, .5f, 10, .3f, .02f, 0)) < 1e-5f &&
         "rotation turns the grid around the UV centre");

  // Squares: a tile at the cell centre, a joint at the cell edge, square corners.
  assert(native_squares(.5f / 8, .5f / 8, 8, .45f, .01f, 0) == 1 && "tile centre is inside");
  assert(native_squares(.001f, .5f / 8, 8, .45f, .01f, 0) == 0 && "joint is outside");
  assert(native_squares((.5f + .4f) / 8, (.5f + .4f) / 8, 8, .45f, .01f, 0) == 1 &&
         "the tile reaches into its corners");
  assert(native_circles((.5f + .4f) / 8, (.5f + .4f) / 8, 8, .45f, .01f, 0) == 0 &&
         "a circle of the same size does not");

  // Digital camo: integer tones, cells, clumping, disjoint bands that cover the plane.
  std::set<int> seen;
  int same_as_right = 0, total = 0;
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      const float u = (x + .5f) / 64, v = (y + .5f) / 64;
      const int tone = native_camo_tone(u, v, 64, 7, 3);
      assert(tone >= 0 && tone < 3 && "a tone index is in range");
      seen.insert(tone);
      int bands = 0;
      for (int band = 0; band < 3; ++band)
        bands += native_camo(u, v, 64, 7, 3, band) == 1.f;
      assert(bands == 1 && "exactly one tone band covers every cell");
      assert(native_camo(u, v, 64, 7, 3, -1) == float(tone) / 2 &&
             "the tone index scales to [0, 1]");
      if (x < 63) {
        same_as_right += tone == native_camo_tone((x + 1.5f) / 64, v, 64, 7, 3);
        ++total;
      }
    }
  assert(seen.size() == 3 && "all three tones appear");
  assert(same_as_right * 10 > total * 4 && "tones clump into blocky patches");
  assert(native_camo_tone(.1f, .1f, 64, 7, 3) == native_camo_tone(.1f + .2f / 64, .1f, 64, 7, 3) &&
         "a cell is one flat tone");
  assert(native_camo_tone(.3f, .6f, 64, 7, 3) == native_camo_tone(.3f, .6f, 64, 7, 3) &&
         "the pattern is deterministic");
  int differs = 0;
  for (int i = 0; i < 64; ++i)
    differs += native_camo_tone((i + .5f) / 64, .5f, 64, 7, 3) !=
               native_camo_tone((i + .5f) / 64, .5f, 64, 8, 3);
  assert(differs > 0 && "the seed changes the layout");

  // Generators 10 and 11 need no mesh maps and evaluate through the shared shaping.
  MeshGeneratorSettings circles;
  circles.generator = 10;
  circles.grunge_scale = 6;
  circles.pattern_radius = .35f;
  circles.pattern_softness = .05f;
  MeshMaps none{};
  assert(generator_input_count(10) == 0 && generator_input_count(11) == 0 &&
         "pattern generators read no mesh map");
  assert(mask_generator_maps_present(none, 10) && mask_generator_maps_present(none, 11) &&
         "pattern generators are available before baking");
  assert(generated_mask(circles, &none, .5 / 6, .5 / 6, 1001).value() == 1 &&
         "Circles generator returns the dot");
  circles.invert = true;
  assert(generated_mask(circles, &none, .5 / 6, .5 / 6, 1001).value() == 0 &&
         "invert applies to the pattern");
  MeshGeneratorSettings camo;
  camo.generator = 11;
  camo.grunge_scale = 32;
  camo.grunge_seed = 3;
  camo.pattern_tones = 4;
  camo.pattern_band = 2;
  const float u = .37f, v = .81f;
  assert(generated_mask(camo, &none, u, v, 1001).value() ==
             native_camo(u, v, 32, 3, 4, 2) &&
         "Digital Camo generator returns the requested band");
  assert(generator_input_count(12) == 0 && mask_generator_maps_present(none, 12) &&
         std::string(mask_generator_names[12]) == "Squares" && "Squares needs no mesh map");
  MeshGeneratorSettings squares;
  squares.generator = 12;
  squares.grunge_scale = 8;
  squares.pattern_radius = .45f;
  squares.pattern_softness = .01f;
  assert(generated_mask(squares, &none, .5 / 8, .5 / 8, 1001).value() == 1 &&
         read_mesh_generator(mesh_generator_json(squares)).generator == 12 &&
         "Squares generator evaluates and saves");
  assert(std::string(mask_generator_names[10]) == "Circles" &&
         std::string(mask_generator_names[11]) == "Digital Camo" &&
         "both generators have names in the generator menu");

  // Project files keep the pattern settings.
  const auto saved = read_mesh_generator(mesh_generator_json(camo));
  assert(saved.generator == 11 && saved.pattern_band == 2 && saved.pattern_tones == 4 &&
         saved.grunge_scale == 32 && saved.grunge_seed == 3 && "camo settings survive save");
  circles.pattern_rotation = .5f;
  const auto ring = read_mesh_generator(mesh_generator_json(circles));
  assert(ring.generator == 10 && ring.pattern_radius == .35f && ring.pattern_softness == .05f &&
         ring.pattern_rotation == .5f && ring.invert && "circles settings survive save");
  auto bad = mesh_generator_json(camo);
  bad["pattern"] = QJsonArray{.4, .02, 0, 9, 3};
  bool rejected = false;
  try {
    read_mesh_generator(bad);
  }
  catch (const std::invalid_argument &) {
    rejected = true;
  }
  assert(rejected && "an out-of-range band is rejected");
  // UV Border Distance: a covered square island in a 16x16 Position map.
  MeshMap position;
  std::vector<float> island(128 * 128 * 4, 0.f);
  for (int y = 32; y < 96; ++y)
    for (int x = 32; x < 96; ++x)
      island[(y * 128 + x) * 4 + 3] = 1;
  position.tiles[1001].resolution = 128;
  position.tiles[1001].pixels = std::make_shared<const MeshMapPixels>(128, std::move(island));
  const float centre = native_uv_border(&position, .5, .5, 1001, .25f);
  const float near_edge = native_uv_border(&position, 33.5 / 128, .5, 1001, .25f);
  assert(native_uv_border(&position, .1, .1, 1001, .25f) == 0 && "outside the island is 0");
  assert(centre > near_edge && near_edge > 0 && "distance grows towards the island centre");
  assert(native_uv_border(&position, .5, .5, 1001, .05f) == 1 &&
         "far from the edge the scaled distance saturates");
  MeshMaps with_position{};
  with_position[5] = position;
  MeshGeneratorSettings border;
  border.generator = 13;
  border.pattern_radius = .25f;
  assert(mask_generator_maps_present(with_position, 13) && !mask_generator_maps_present(none, 13) &&
         "UV Border Distance needs the baked Position map");
  assert(generated_mask(border, &with_position, .5, .5, 1001).value() == centre &&
         read_mesh_generator(mesh_generator_json(border)).generator == 13 &&
         "UV Border Distance evaluates and saves");

  // Outline filter offsets: two rings, symmetric, at the requested width.
  const auto offsets = outline_offsets(.25f, 16);
  assert(offsets[0][0] == 4 && offsets[0][1] == 0 && offsets[4][0] == -4 && "outer ring at width");
  assert(std::abs(offsets[8][0]) <= 2 && std::abs(offsets[8][1]) <= 2 && "inner ring at half width");
  std::cout << "PASS native pattern generators: circles, digital camo, bands, codec\n";
  return 0;
}
