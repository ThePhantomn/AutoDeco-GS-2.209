// AutoDeco: botón en el editor (usa los IDs de geode.node-ids).
#include "ui/DecoPopup.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/utils/cocos.hpp>

using namespace geode::prelude;

class $modify(ADEditorUI, EditorUI) {
    static void onModify(auto& self) {
        // Ejecutar después de node-ids para que "undo-menu" ya exista
        if (!self.setHookPriorityAfterPost("EditorUI::init", "geode.node-ids")) {
            log::warn("No se pudo ajustar la prioridad de EditorUI::init");
        }
    }

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto menu = this->getChildByID("undo-menu");
        if (!menu) {
            log::error("No se encontro undo-menu; el boton de AutoDeco no se agrego");
            return true;
        }

        auto text = CCLabelBMFont::create("AD", "bigFont.fnt");
        auto sprite = EditorButtonSprite::create(text, EditorBaseColor::Cyan);
        auto button = CCMenuItemExt::createSpriteExtra(sprite, [this](CCMenuItemSpriteExtra*) {
            if (m_editorLayer->m_playbackMode != PlaybackMode::Not) return;
            ad::DecoPopup::create(this)->show();
        });
        button->setID("open-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
        return true;
    }
};
