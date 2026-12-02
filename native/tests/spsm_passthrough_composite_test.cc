// SPDX-License-Identifier: GPL-3.0-or-later
// Imported SPSM layers through the document compositor: a Passthrough filter layer
// reads the composite below. Synthetic presets only.
#include "SpsmMaterialImport.hh"
#include "SpsmNativeSemantics.hh"
#include "TextureDocument.hh"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace bts;
namespace s = bts::spsm;
namespace sem = bts::spsm::semantic;
namespace {
void require(bool yes, const char *message)
{
  if (!yes)
    throw std::runtime_error(message);
}
struct Builder {
  s::Preset p;
  template<class T> s::NodeId add(T value)
  {
    auto n = p.nodes.size();
    p.nodes.push_back({18, 0, 1, std::move(value)});
    return n;
  }
  s::NodeId integer(std::uint64_t n)
  {
    return add(n);
  }
  s::NodeId scalar(float n)
  {
    s::FloatValues v;
    v.count = 1;
    v.values[0] = n;
    return add(v);
  }
  s::NodeId rgb(std::array<float, 3> n)
  {
    s::FloatValues v;
    v.count = 3;
    std::copy(n.begin(), n.end(), v.values.begin());
    return add(v);
  }
  s::NodeId boolean(bool b)
  {
    return add(b);
  }
  s::NodeId text(std::string v)
  {
    return add(std::move(v));
  }
  s::NodeId object(std::string name, std::initializer_list<s::Field> fields)
  {
    return add(s::Object{std::move(name), fields});
  }
  s::NodeId array(std::vector<s::NodeId> items)
  {
    return add(s::Array{std::move(items)});
  }
  s::NodeId stack(std::string name, std::vector<s::NodeId> items)
  {
    return object(std::move(name), {{"items", array(std::move(items))}});
  }
  s::NodeId blend(std::uint64_t bit, std::uint64_t mode = 2, float opacity = 1)
  {
    return object("DataBlending",
                  {{"channelTypes", integer(bit)},
                   {"blendingMode", integer(mode)},
                   {"opacity", scalar(opacity)}});
  }
  s::NodeId uniform(std::uint64_t bit, std::array<float, 3> color, float opacity = 1)
  {
    return object(
        "DataSourceUniform",
        {{"channelTypes", integer(bit)}, {"color", rgb(color)}, {"opacity", scalar(opacity)}});
  }
  s::NodeId fill(std::vector<s::NodeId> sources, std::vector<s::NodeId> blends = {})
  {
    return object("DataActionFill",
                  {{"channelTypes", integer(UINT64_MAX)},
                   {"enabled", boolean(true)},
                   {"sources", array(std::move(sources))},
                   {"perChannelBlending", array(std::move(blends))},
                   {"projection", integer(9001)}});
  }
  s::NodeId layer(std::string name,
                  std::vector<s::NodeId> actions,
                  std::vector<s::NodeId> masks = {},
                  float background = 1,
                  std::vector<s::NodeId> blends = {})
  {
    return object("DataLayerColor",
                  {{"label", text(std::move(name))},
                   {"enabled", boolean(true)},
                   {"actions", stack("DataStackActions", std::move(actions))},
                   {"maskActions", stack("DataStackActions", std::move(masks))},
                   {"maskEnabled", boolean(true)},
                   {"maskInitial", scalar(background)},
                   {"perChannelBlending", array(std::move(blends))}});
  }
  s::NodeId folder(std::string name, std::vector<s::NodeId> children)
  {
    return object("DataLayerGroup",
                  {{"label", text(std::move(name))},
                   {"subStack", stack("DataStackLayers", std::move(children))},
                   {"maskInitial", scalar(1)}});
  }
  s::Archive archive(s::NodeId root)
  {
    p.root = object("DataLayersPreset", {{"layerGroup", root}});
    p.dataset = "/preset.bin";
    p.encoded = {17, 42};
    s::Archive a;
    a.source = "synthetic.spsm";
    a.presets.push_back(std::move(p));
    return a;
  }
};
}  // namespace

int main()
{
  try {
    Builder f;
    const auto proc = f.object(
        "DataProcedural", {{"urlToSbsRes", f.text("/invert/invert")}, {"tweaks", f.array({})}});
    const auto invert = f.object("DataActionFilterProcedural",
                                 {{"channelTypes", f.integer(128)},
                                  {"enabled", f.boolean(true)},
                                  {"procedural", proc}});
    const auto base = f.layer("base", {f.fill({f.uniform(128, {.2f, .2f, .2f})})}, {}, 1);
    const auto adjust = f.layer("adjust", {invert}, {}, 1, {f.blend(128, 25, 1)});
    SpsmImportOptions options;
    options.native_actions = true;
    options.uniform_rgb_to_scene_linear = [](std::array<float, 3> rgb) { return rgb; };
    const auto prepared = prepare_spsm_material(
        sem::inspect_archive(f.archive(f.folder("root", {base, adjust}))), options);
    const auto composite = TextureDocument::composite(prepared.material.set, 3, 3);
    require(std::abs(composite.material.roughness - .8f) < 1e-3f,
            "a filter on a Passthrough layer applies to the stack below");
    std::cout << "PASS spsm passthrough composite: filter layer reads the stack below\n";
    return 0;
  }
  catch (const std::exception &e) {
    std::cerr << "FAIL " << e.what() << '\n';
    return 1;
  }
}
