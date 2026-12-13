#include "DecoPopup.hpp"
#include "PresetPopup.hpp"
#include "Widgets.hpp"
#include "../Engine.hpp"
#include "../Undo.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Notification.hpp>

using namespace geode::prelude;

namespace ad {
namespace {

void notify(Result<std::string> const& result) {
    if (result.isOk()) {
        Notification::create(result.unwrap(), NotificationIcon::Success, 2.5f)->show();
    } else {
        Notification::create(result.unwrapErr(), NotificationIcon::Error, 3.f)->show();
    }
}

} // namespace

DecoPopup* DecoPopup::create(EditorUI* editor) {
    auto ret = new DecoPopup();
    if (ret->init(editor)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool DecoPopup::init(EditorUI* editor) {
    if (!Popup::init(420.f, 285.f)) return false;
    m_editor = editor;
    m_state = loadUiState();
    this->setTitle("AutoDeco");

    m_menu = CCMenu::create();
    m_menu->setPosition({0.f, 0.f});
    m_menu->setContentSize(m_mainLayer->getContentSize());
    m_mainLayer->addChild(m_menu, 2);

    auto root = m_mainLayer;
    auto& o = m_state.options;

    // Estilo
    ui::arrow(m_menu, false, 30, 232, [this] { this->cyclePreset(-1); });
    m_presetLabel = ui::label(root, "", 115, 232, 0.55f, "goldFont.fnt");
    ui::arrow(m_menu, true, 200, 232, [this] { this->cyclePreset(1); });
    ui::button(m_menu, "Nuevo", 252, 232, 0.55f, [this] { this->openPresetEditor(true); });
    ui::button(m_menu, "Editar", 314, 232, 0.55f, [this] { this->openPresetEditor(false); });
    ui::button(m_menu, "Borrar", 378, 232, 0.55f, [this] { this->deletePreset(); }, "GJ_button_06.png");

    // Color channels y capa de editor
    ui::label(root, "Base", 60, 204);
    ui::label(root, "Detalle", 155, 204);
    ui::label(root, "Glow", 250, 204);
    ui::label(root, "Capa editor", 350, 204);
    m_base = ui::input(root, 60, 183, 70, std::to_string(o.baseChannel), "0123456789", 3);
    m_detail = ui::input(root, 155, 183, 70, std::to_string(o.detailChannel), "0123456789", 3);
    m_glow = ui::input(root, 250, 183, 70, std::to_string(o.glowChannel), "0123456789", 3);
    m_layer = ui::input(root, 350, 183, 80, std::to_string(o.editorLayer), "0123456789", 4);

    // Capas
    this->addToggle("Bordes", 38, 143, &o.outline);
    this->addToggle("Relleno", 138, 143, &o.fill);
    this->addToggle("Glow", 243, 143, &o.glow);
    this->addToggle("Detalles", 325, 143, &o.detail);

    // Variación
    this->addToggle("Optimizar", 38, 108, &o.merge);
    ui::label(root, "Densidad", 185, 108);
    ui::arrow(m_menu, false, 232, 108, [this] { this->changeDensity(-10); });
    m_densityLabel = ui::label(root, "", 265, 108, 0.4f);
    ui::arrow(m_menu, true, 298, 108, [this] { this->changeDensity(10); });
    ui::button(m_menu, "Variar", 365, 108, 0.55f, [this] {
        m_state.options.seed = (m_state.options.seed + 1) % 1000000;
        Notification::create(
            fmt::format("Variacion #{} (pulsa Aplicar)", m_state.options.seed), NotificationIcon::Info, 1.5f
        )->show();
    });

    auto info = fmt::format("Objetos seleccionados: {}", selectionCount(editor->m_editorLayer));
    ui::label(root, info.c_str(), 210, 75, 0.45f, "chatFont.fnt")->setScale(0.7f);

    ui::button(m_menu, "Aplicar", 70, 38, 0.8f, [this] { this->apply(); });
    ui::button(m_menu, "Deshacer", 172, 38, 0.65f, [this] { this->undo(); }, "GJ_button_02.png");
    ui::button(m_menu, "Limpiar", 270, 38, 0.65f, [this] { this->clear(); }, "GJ_button_06.png");
    ui::button(m_menu, "Limpiar todo", 363, 38, 0.5f, [this] {
        createQuickPopup(
            "Limpiar todo", "Borrar <cr>toda</c> la deco de AutoDeco del nivel?", "No", "Si",
            [popup = Ref<DecoPopup>(this)](FLAlertLayer*, bool yes) {
                if (!yes) return;
                notify(clearAllDeco(popup->m_editor->m_editorLayer));
                popup->onClose(nullptr);
            }
        );
    }, "GJ_button_06.png");

    this->reloadPresets();
    return true;
}

void DecoPopup::addToggle(char const* name, float x, float y, bool* value) {
    auto toggle = CCMenuItemExt::createTogglerWithStandardSprites(0.65f, [value](CCMenuItemToggler* t) {
        *value = !t->isToggled(); // el estado visual cambia después del callback
    });
    toggle->toggle(*value);
    toggle->setPosition({x, y});
    m_menu->addChild(toggle);
    auto text = ui::label(m_mainLayer, name, x + 16, y, 0.4f);
    text->setAnchorPoint({0.f, 0.5f});
}

void DecoPopup::reloadPresets() {
    m_presets = allPresets();
    m_index = 0;
    for (size_t i = 0; i < m_presets.size(); ++i) {
        if (m_presets[i].name == m_state.presetName) m_index = i;
    }
    m_state.presetName = m_presets[m_index].name;
    this->refresh();
}

int DecoPopup::currentDensity() const {
    return m_state.density >= 0 ? m_state.density : m_presets[m_index].density;
}

void DecoPopup::refresh() {
    m_presetLabel->setString(m_presets[m_index].name.c_str());
    m_presetLabel->limitLabelWidth(140.f, 0.55f, 0.2f);
    m_densityLabel->setString(fmt::format("{}%", this->currentDensity()).c_str());
}

void DecoPopup::cyclePreset(int delta) {
    int count = static_cast<int>(m_presets.size());
    m_index = static_cast<size_t>((static_cast<int>(m_index) + delta + count) % count);
    m_state.presetName = m_presets[m_index].name;
    m_state.density = -1;
    this->refresh();
}

void DecoPopup::changeDensity(int delta) {
    m_state.density = std::clamp(this->currentDensity() + delta, 0, 100);
    this->refresh();
}

void DecoPopup::readInputs() {
    auto& o = m_state.options;
    o.baseChannel = ui::intValue(m_base, o.baseChannel, 1, 999);
    o.detailChannel = ui::intValue(m_detail, o.detailChannel, 1, 999);
    o.glowChannel = ui::intValue(m_glow, o.glowChannel, 1, 999);
    o.editorLayer = ui::intValue(m_layer, o.editorLayer, 0, 9999);
}

void DecoPopup::openPresetEditor(bool createNew) {
    auto preset = m_presets[m_index];
    // Los estilos incorporados no se sobrescriben: se edita una copia
    bool copy = createNew || isBuiltinPreset(preset.name);
    auto previous = copy ? std::string() : preset.name;
    if (copy) preset.name += " 2";
    PresetPopup::create(m_editor, preset, previous, [popup = Ref<DecoPopup>(this)](std::string const& name) {
        popup->m_state.presetName = name;
        popup->m_state.density = -1;
        popup->reloadPresets();
    })->show();
}

void DecoPopup::deletePreset() {
    auto name = m_presets[m_index].name;
    if (isBuiltinPreset(name)) {
        Notification::create("Los estilos incorporados no se borran", NotificationIcon::Error)->show();
        return;
    }
    createQuickPopup(
        "Borrar estilo", fmt::format("Borrar el estilo <cy>{}</c>?", name), "No", "Si",
        [popup = Ref<DecoPopup>(this), name](FLAlertLayer*, bool yes) {
            if (!yes) return;
            deleteCustomPreset(name);
            popup->m_state.presetName = "Modern";
            popup->m_state.density = -1;
            popup->reloadPresets();
        }
    );
}

void DecoPopup::apply() {
    this->readInputs();
    auto preset = m_presets[m_index];
    preset.density = this->currentDensity();
    auto result = applyDeco(m_editor->m_editorLayer, preset, m_state.options);
    notify(result);
    if (result.isOk()) this->onClose(nullptr);
}

void DecoPopup::undo() {
    if (!undo::canUndo(m_editor->m_editorLayer)) {
        Notification::create("Lo ultimo que hiciste no fue de AutoDeco (usa Ctrl+Z)", NotificationIcon::Info)->show();
        return;
    }
    m_editor->undoLastAction(nullptr);
    Notification::create("Deshecho", NotificationIcon::Success, 1.f)->show();
}

void DecoPopup::clear() {
    auto result = clearSelectedDeco(m_editor->m_editorLayer);
    notify(result);
    if (result.isOk()) this->onClose(nullptr);
}

void DecoPopup::onClose(CCObject* sender) {
    this->readInputs();
    saveUiState(m_state);
    Popup::onClose(sender);
}

} // namespace ad
