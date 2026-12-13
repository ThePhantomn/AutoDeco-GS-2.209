#include "PresetPopup.hpp"
#include "Widgets.hpp"
#include "../Engine.hpp"
#include "../Presets.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <cmath>

using namespace geode::prelude;

namespace ad {
namespace {

std::string percent(double value) {
    return std::to_string(static_cast<int>(std::lround(value * 100)));
}

double fromPercent(TextInput* input, double current, int lo, int hi) {
    return ui::intValue(input, static_cast<int>(std::lround(current * 100)), lo, hi) / 100.0;
}

} // namespace

PresetPopup* PresetPopup::create(EditorUI* editor, Preset preset, std::string previousName, Saved onSaved) {
    auto ret = new PresetPopup();
    if (ret->init(editor, std::move(preset), std::move(previousName), std::move(onSaved))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool PresetPopup::init(EditorUI* editor, Preset preset, std::string previousName, Saved onSaved) {
    if (!Popup::init(460.f, 300.f)) return false;
    m_editor = editor;
    m_preset = std::move(preset);
    m_previousName = std::move(previousName);
    m_onSaved = std::move(onSaved);
    this->setTitle(m_previousName.empty() ? "Nuevo estilo" : "Editar estilo");

    auto root = m_mainLayer;
    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    menu->setContentSize(root->getContentSize());
    root->addChild(menu, 2);

    auto const& p = m_preset;
    auto field = [&](char const* name, float x, float y, float width, std::string const& value,
                     char const* filter = "0123456789", size_t max = 5) {
        ui::label(root, name, x, y + 16, 0.3f);
        return ui::input(root, x, y, width, value, filter, max);
    };

    m_name = field("Nombre", 90, 237, 190, p.name,
                   "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_", 20);
    m_detailIds = field("IDs de detalle (separados por coma)", 285, 237, 200, joinIdList(p.detailIds),
                        "0123456789, ", 90);
    ui::button(menu, "De seleccion", 410, 237, 0.4f, [this] {
        auto ids = selectedObjectIds(m_editor->m_editorLayer);
        if (ids.empty()) {
            Notification::create("Selecciona objetos de deco en el editor primero", NotificationIcon::Error)->show();
            return;
        }
        m_detailIds->setString(joinIdList(ids));
    }, "GJ_button_02.png");

    m_density = field("Densidad %", 50, 195, 65, std::to_string(p.density));
    m_detailScale = field("Detalle %", 125, 195, 65, percent(p.detailScale));
    m_lineScale = field("Grosor borde %", 210, 195, 65, percent(p.lineScale));
    m_glowScale = field("Glow %", 300, 195, 65, percent(p.glowScale));
    m_glowRotation = field("Giro glow", 390, 195, 65, std::to_string(p.glowRotation));

    m_fillId = field("ID relleno", 50, 153, 65, std::to_string(p.fillId));
    m_fillScale = field("Escala rell. %", 125, 153, 65, percent(p.fillScale));
    m_lineId = field("ID borde", 210, 153, 65, std::to_string(p.lineId));
    m_cornerId = field("ID esq. int.", 285, 153, 65, std::to_string(p.innerCornerId));
    m_glowEdgeId = field("ID glow", 355, 153, 65, std::to_string(p.glowEdgeId));
    m_glowCornerId = field("ID glow esq.", 420, 153, 60, std::to_string(p.glowCornerId));

    // zLayer: -5 -3 -1 1 3 (detrás) / 5 7 9 11 (delante)
    ZStyle const* styles[4] = {&p.fill, &p.outline, &p.glow, &p.detail};
    char const* names[4] = {"Relleno", "Bordes", "Glow", "Detalles"};
    ui::label(root, "Z Layer", 40, 93, 0.32f);
    ui::label(root, "Z Order", 40, 68, 0.32f);
    for (int i = 0; i < 4; ++i) {
        float x = 125.f + i * 88.f;
        ui::label(root, names[i], x, 116, 0.35f);
        m_zLayer[i] = ui::input(root, x, 93, 60, std::to_string(styles[i]->zLayer), "-0123456789", 3);
        m_zOrder[i] = ui::input(root, x, 68, 60, std::to_string(styles[i]->zOrder), "-0123456789", 4);
    }

    ui::button(menu, "Guardar", 230, 28, 0.75f, [this] { this->save(); });
    return true;
}

void PresetPopup::save() {
    auto p = m_preset;
    p.name = geode::utils::string::trim(m_name->getString());
    p.detailIds = parseIdList(m_detailIds->getString());
    p.density = ui::intValue(m_density, p.density, 0, 100);
    p.detailScale = fromPercent(m_detailScale, p.detailScale, 5, 1000);
    p.lineScale = fromPercent(m_lineScale, p.lineScale, 20, 1000);
    p.glowScale = fromPercent(m_glowScale, p.glowScale, 10, 600);
    p.glowRotation = (ui::intValue(m_glowRotation, p.glowRotation, 0, 270) / 90) * 90;
    p.fillId = ui::intValue(m_fillId, p.fillId, 1, 99999);
    p.fillScale = fromPercent(m_fillScale, p.fillScale, 10, 4000);
    p.lineId = ui::intValue(m_lineId, p.lineId, 1, 99999);
    p.innerCornerId = ui::intValue(m_cornerId, p.innerCornerId, 1, 99999);
    p.glowEdgeId = ui::intValue(m_glowEdgeId, p.glowEdgeId, 1, 99999);
    p.glowCornerId = ui::intValue(m_glowCornerId, p.glowCornerId, 1, 99999);

    ZStyle* styles[4] = {&p.fill, &p.outline, &p.glow, &p.detail};
    for (int i = 0; i < 4; ++i) {
        styles[i]->zLayer = snapZLayer(ui::intValue(m_zLayer[i], styles[i]->zLayer, -5, 11));
        styles[i]->zOrder = ui::intValue(m_zOrder[i], styles[i]->zOrder, -999, 999);
    }

    auto name = p.name;
    if (!saveCustomPreset(std::move(p), m_previousName)) {
        Notification::create("Ese nombre esta vacio o ya existe", NotificationIcon::Error)->show();
        return;
    }
    if (m_onSaved) m_onSaved(name);
    this->onClose(nullptr);
}

} // namespace ad
