#include "Presets.hpp"

#include <Geode/loader/Mod.hpp>
#include <algorithm>

using namespace geode::prelude;

namespace ad {
namespace {

int readInt(matjson::Value const& v, char const* key, int fallback, int lo, int hi) {
    auto value = v[key].asInt().unwrapOr(fallback);
    return static_cast<int>(std::clamp<int64_t>(value, lo, hi));
}

double readNumber(matjson::Value const& v, char const* key, double fallback, double lo, double hi) {
    return std::clamp(v[key].asDouble().unwrapOr(fallback), lo, hi);
}

matjson::Value zToJson(ZStyle const& z) {
    return matjson::makeObject({{"layer", z.zLayer}, {"order", z.zOrder}});
}

ZStyle zFromJson(matjson::Value const& v, ZStyle fallback) {
    return {
        snapZLayer(readInt(v, "layer", fallback.zLayer, -5, 11)),
        readInt(v, "order", fallback.zOrder, -999, 999),
    };
}

matjson::Value toJson(Preset const& p) {
    return matjson::makeObject({
        {"name", p.name},
        {"fill-id", p.fillId},
        {"fill-scale", p.fillScale},
        {"line-id", p.lineId},
        {"line-scale", p.lineScale},
        {"inner-corner-id", p.innerCornerId},
        {"glow-edge-id", p.glowEdgeId},
        {"glow-corner-id", p.glowCornerId},
        {"glow-scale", p.glowScale},
        {"glow-rotation", p.glowRotation},
        {"detail-ids", joinIdList(p.detailIds)},
        {"detail-scale", p.detailScale},
        {"density", p.density},
        {"z-fill", zToJson(p.fill)},
        {"z-detail", zToJson(p.detail)},
        {"z-outline", zToJson(p.outline)},
        {"z-glow", zToJson(p.glow)},
    });
}

Preset fromJson(matjson::Value const& v) {
    Preset p;
    p.name = v["name"].asString().unwrapOr("custom");
    p.fillId = readInt(v, "fill-id", p.fillId, 1, 99999);
    p.fillScale = readNumber(v, "fill-scale", p.fillScale, 0.1, 40);
    p.lineId = readInt(v, "line-id", p.lineId, 1, 99999);
    p.lineScale = readNumber(v, "line-scale", p.lineScale, 0.2, 10);
    p.innerCornerId = readInt(v, "inner-corner-id", p.innerCornerId, 1, 99999);
    p.glowEdgeId = readInt(v, "glow-edge-id", p.glowEdgeId, 1, 99999);
    p.glowCornerId = readInt(v, "glow-corner-id", p.glowCornerId, 1, 99999);
    p.glowScale = readNumber(v, "glow-scale", p.glowScale, 0.1, 6);
    p.glowRotation = readInt(v, "glow-rotation", 0, 0, 270);
    p.detailIds = parseIdList(v["detail-ids"].asString().unwrapOr(""));
    p.detailScale = readNumber(v, "detail-scale", p.detailScale, 0.05, 10);
    p.density = readInt(v, "density", p.density, 0, 100);
    p.fill = zFromJson(v["z-fill"], p.fill);
    p.detail = zFromJson(v["z-detail"], p.detail);
    p.outline = zFromJson(v["z-outline"], p.outline);
    p.glow = zFromJson(v["z-glow"], p.glow);
    return p;
}

std::vector<Preset> customPresets() {
    std::vector<Preset> out;
    auto saved = Mod::get()->getSavedValue<matjson::Value>("custom-presets", matjson::Value::array());
    if (!saved.isArray()) return out;
    for (auto const& entry : saved) out.push_back(fromJson(entry));
    return out;
}

void storeCustomPresets(std::vector<Preset> const& presets) {
    auto array = matjson::Value::array();
    for (auto const& p : presets) array.push(toJson(p));
    Mod::get()->setSavedValue<matjson::Value>("custom-presets", array);
}

} // namespace

std::vector<Preset> allPresets() {
    auto presets = builtinPresets();
    for (auto& p : customPresets()) presets.push_back(std::move(p));
    return presets;
}

bool isBuiltinPreset(std::string const& name) {
    auto builtins = builtinPresets();
    return std::any_of(builtins.begin(), builtins.end(), [&](Preset const& p) { return p.name == name; });
}

bool saveCustomPreset(Preset preset, std::string const& previousName) {
    if (preset.name.empty() || isBuiltinPreset(preset.name)) return false;
    auto custom = customPresets();
    for (auto const& p : custom) {
        if (p.name == preset.name && p.name != previousName) return false;
    }
    auto it = std::find_if(custom.begin(), custom.end(), [&](Preset const& p) { return p.name == previousName; });
    if (it != custom.end()) *it = std::move(preset);
    else custom.push_back(std::move(preset));
    storeCustomPresets(custom);
    return true;
}

void deleteCustomPreset(std::string const& name) {
    auto custom = customPresets();
    std::erase_if(custom, [&](Preset const& p) { return p.name == name; });
    storeCustomPresets(custom);
}

UiState loadUiState() {
    UiState s;
    auto v = Mod::get()->getSavedValue<matjson::Value>("ui-state", matjson::Value::object());
    auto& o = s.options;
    s.presetName = v["preset"].asString().unwrapOr(s.presetName);
    s.density = readInt(v, "density", -1, -1, 100);
    o.outline = v["outline"].asBool().unwrapOr(true);
    o.fill = v["fill"].asBool().unwrapOr(true);
    o.glow = v["glow"].asBool().unwrapOr(true);
    o.detail = v["detail"].asBool().unwrapOr(true);
    o.merge = v["merge"].asBool().unwrapOr(true);
    o.baseChannel = readInt(v, "base", 1, 1, 999);
    o.detailChannel = readInt(v, "detail-channel", 2, 1, 999);
    o.glowChannel = readInt(v, "glow-channel", 3, 1, 999);
    o.editorLayer = readInt(v, "editor-layer", 10, 0, 32000);
    o.seed = static_cast<uint32_t>(readInt(v, "seed", 1, 0, 1000000));
    return s;
}

void saveUiState(UiState const& s) {
    auto const& o = s.options;
    Mod::get()->setSavedValue<matjson::Value>("ui-state", matjson::makeObject({
        {"preset", s.presetName},
        {"density", s.density},
        {"outline", o.outline},
        {"fill", o.fill},
        {"glow", o.glow},
        {"detail", o.detail},
        {"merge", o.merge},
        {"base", o.baseChannel},
        {"detail-channel", o.detailChannel},
        {"glow-channel", o.glowChannel},
        {"editor-layer", o.editorLayer},
        {"seed", static_cast<int>(o.seed)},
    }));
}

} // namespace ad
