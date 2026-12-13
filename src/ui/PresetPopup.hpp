#pragma once
#include "../core/Planner.hpp"

#include <Geode/binding/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <string>

namespace ad {

// Crear o editar un estilo propio.
class PresetPopup : public geode::Popup {
public:
    using Saved = geode::Function<void(std::string const&)>;

    static PresetPopup* create(EditorUI* editor, Preset preset, std::string previousName, Saved onSaved);

private:
    EditorUI* m_editor = nullptr;
    Preset m_preset;
    std::string m_previousName;
    Saved m_onSaved;

    geode::TextInput* m_name = nullptr;
    geode::TextInput* m_detailIds = nullptr;
    geode::TextInput* m_density = nullptr;
    geode::TextInput* m_detailScale = nullptr;
    geode::TextInput* m_lineScale = nullptr;
    geode::TextInput* m_glowScale = nullptr;
    geode::TextInput* m_fillId = nullptr;
    geode::TextInput* m_fillScale = nullptr;
    geode::TextInput* m_lineId = nullptr;
    geode::TextInput* m_cornerId = nullptr;
    geode::TextInput* m_glowEdgeId = nullptr;
    geode::TextInput* m_glowCornerId = nullptr;
    geode::TextInput* m_glowRotation = nullptr;
    geode::TextInput* m_zLayer[4] = {};
    geode::TextInput* m_zOrder[4] = {};

    bool init(EditorUI* editor, Preset preset, std::string previousName, Saved onSaved);
    void save();
};

} // namespace ad
