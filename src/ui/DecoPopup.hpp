#pragma once
#include "../Presets.hpp"

#include <Geode/binding/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <vector>

namespace ad {

// Popup principal de AutoDeco.
class DecoPopup : public geode::Popup {
public:
    static DecoPopup* create(EditorUI* editor);

private:
    EditorUI* m_editor = nullptr;
    UiState m_state;
    std::vector<Preset> m_presets;
    size_t m_index = 0;

    cocos2d::CCMenu* m_menu = nullptr;
    cocos2d::CCLabelBMFont* m_presetLabel = nullptr;
    cocos2d::CCLabelBMFont* m_densityLabel = nullptr;
    geode::TextInput* m_base = nullptr;
    geode::TextInput* m_detail = nullptr;
    geode::TextInput* m_glow = nullptr;
    geode::TextInput* m_layer = nullptr;

    bool init(EditorUI* editor);
    void onClose(cocos2d::CCObject* sender) override;

    void addToggle(char const* name, float x, float y, bool* value);
    void reloadPresets();
    void refresh();
    void readInputs();
    void cyclePreset(int delta);
    void changeDensity(int delta);
    int currentDensity() const;
    void openPresetEditor(bool createNew);
    void deletePreset();

    void apply();
    void undo();
    void clear();
};

} // namespace ad
