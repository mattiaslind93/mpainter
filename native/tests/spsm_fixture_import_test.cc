// SPDX-License-Identifier: GPL-3.0-or-later
// Imports every local .spsm smart material end to end on the CPU: reader, semantic
// inspection, native layer preparation and native action lowering. The fixture folder is
// searched recursively. The fixtures are third-party files that never enter git, so an empty
// or missing folder is a skip.
#include "SpsmMaterialImport.hh"
#include "SpsmNativeSemantics.hh"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using namespace bts;
namespace fs = std::filesystem;

namespace {
void require(bool yes, const std::string &message)
{
  if (!yes)
    throw std::runtime_error(message);
}

std::vector<fs::path> fixtures(const std::vector<fs::path> &folders)
{
  std::vector<fs::path> files;
  for (const auto &folder : folders) {
    std::error_code error;
    if (!fs::is_directory(folder, error))
      continue;
    for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end;
         it.increment(error))
      if (it->is_regular_file() && it->path().extension() == ".spsm")
        files.push_back(it->path());
  }
  std::sort(files.begin(), files.end());
  return files;
}

std::string json_text(std::string_view text)
{
  std::string out;
  for (char c : text) {
    if (c == '"' || c == '\\')
      out += '\\';
    if (static_cast<unsigned char>(c) >= 0x20)
      out += c;
  }
  return out;
}

void import_one(const fs::path &path)
{
  SpsmImportOptions options;
  options.native_actions = true;
  options.uniform_rgb_to_scene_linear = [](std::array<float, 3> rgb) { return rgb; };
  const auto prepared = prepare_spsm_material(path, options);
  const auto &layers = prepared.material.set.layers;
  require(!layers.empty() && layers.back().kind == LayerKind::Folder,
          path.filename().string() + ": import yields a root folder");
  require(prepared.layers.size() == layers.size(),
          path.filename().string() + ": every source layer has a native layer");
  std::set<QUuid> ids;
  for (const auto &layer : layers)
    ids.insert(layer.id);
  for (const auto &layer : layers)
    require(layer.parent.isNull() || ids.contains(layer.parent),
            path.filename().string() + ": every parent folder is imported");

  std::size_t folders = 0, fills = 0, effects = 0, generators = 0, filters = 0, mask_effects = 0;
  for (const auto &layer : layers) {
    folders += layer.kind == LayerKind::Folder;
    fills += layer.kind == LayerKind::Fill;
    effects += layer.effects.size();
    for (const auto &effect : layer.effects) {
      generators += effect.kind == ContentEffectKind::Generator;
      filters += effect.kind == ContentEffectKind::Filter;
    }
    if (layer.mask)
      for (const auto &effect : mask_effects_recursive(layer.mask->effects)) {
        ++mask_effects;
        generators += effect.kind == MaskEffectKind::Generator;
        filters += effect.kind == MaskEffectKind::Filter;
      }
  }
  std::map<std::string, std::size_t> omissions, skipped;
  std::set<std::string> unmapped;
  for (const auto &d : prepared.diagnostics) {
    if (d.kind != SpsmDiagnosticKind::Omission)
      continue;
    ++omissions[std::string(d.code)];
    if (d.code == "native-subaction-omitted") {
      const auto &nodes = prepared.source->source().presets.at(d.preset).nodes;
      const auto *object = d.source < nodes.size() ?
                               std::get_if<spsm::Object>(&nodes[d.source].value) :
                               nullptr;
      ++skipped[object ? object->class_name : std::string("?")];
    }
    if (d.code == "native-procedural-unmapped") {
      const auto open = d.detail.find('\''), close = d.detail.rfind('\'');
      require(open != std::string::npos && close > open,
              path.filename().string() + ": an unmapped procedural is named in the report");
      unmapped.insert(d.detail.substr(open + 1, close - open - 1));
    }
  }
  std::cout << "{\"file\":\"" << json_text(path.filename().string()) << "\",\"layers\":"
            << layers.size() << ",\"folders\":" << folders << ",\"fills\":" << fills
            << ",\"content_effects\":" << effects << ",\"mask_effects\":" << mask_effects
            << ",\"native_generators\":" << generators << ",\"native_filters\":" << filters
            << ",\"partial\":" << (prepared.partial ? "true" : "false") << ",\"unmapped\":[";
  bool first = true;
  for (const auto &name : unmapped) {
    std::cout << (first ? "" : ",") << '"' << json_text(name) << '"';
    first = false;
  }
  std::cout << "],\"omissions\":{";
  first = true;
  for (const auto &[code, count] : omissions) {
    std::cout << (first ? "" : ",") << '"' << code << "\":" << count;
    first = false;
  }
  std::cout << "},\"skipped_actions\":{";
  first = true;
  for (const auto &[name, count] : skipped) {
    std::cout << (first ? "" : ",") << '"' << json_text(name) << "\":" << count;
    first = false;
  }
  std::cout << "}}\n";
}
}  // namespace

int main(int argc, char **argv)
{
  std::vector<fs::path> folders;
  for (int i = 1; i < argc; ++i)
    folders.emplace_back(argv[i]);
#ifdef BTS_SPSM_LOCAL_FIXTURES
  if (folders.empty())
    folders.emplace_back(BTS_SPSM_LOCAL_FIXTURES);
#endif
  const auto files = fixtures(folders);
  if (files.empty()) {
    std::cout << "SKIP spsm fixture import: no local .spsm files\n";
    return 0;
  }
  int failed = 0;
  for (const auto &file : files)
    try {
      import_one(file);
    }
    catch (const std::exception &error) {
      ++failed;
      std::cerr << "FAIL " << file.filename().string() << ": " << error.what() << '\n';
    }
  std::cout << (failed ? "FAIL" : "PASS") << " spsm fixture import: " << files.size() - failed
            << "/" << files.size() << " files\n";
  return failed ? 1 : 0;
}
