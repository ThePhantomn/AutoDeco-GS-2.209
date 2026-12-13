#include "Undo.hpp"

#include <Geode/modify/LevelEditorLayer.hpp>
#include <algorithm>
#include <vector>

using namespace geode::prelude;

namespace {

using Actions = std::vector<Ref<UndoObject>>;

UndoObject* lastOf(CCArray* array) {
    if (!array || array->count() == 0) return nullptr;
    return static_cast<UndoObject*>(array->lastObject());
}

bool has(Actions const& actions, UndoObject* object) {
    return object && std::any_of(actions.begin(), actions.end(), [object](auto const& r) {
        return r.data() == object;
    });
}

} // namespace

class $modify(ADUndoLayer, LevelEditorLayer) {
    struct Fields {
        Actions ours;   // entradas creadas por AutoDeco (en cualquiera de las dos pilas)
        Actions linked; // entradas que arrastran a la siguiente
    };

    // Suelta las referencias a entradas que GD ya descartó.
    void prune() {
        auto gone = [this](auto const& r) {
            return !m_undoObjects->containsObject(r.data()) && !m_redoObjects->containsObject(r.data());
        };
        std::erase_if(m_fields->ours, gone);
        std::erase_if(m_fields->linked, gone);
    }

    // Deshace o rehace un paso (o el par enlazado) conservando las marcas.
    void step(bool isUndo) {
        auto from = isUndo ? m_undoObjects : m_redoObjects;
        auto to = isUndo ? m_redoObjects : m_undoObjects;
        auto run = [this, isUndo] {
            if (isUndo) LevelEditorLayer::undoLastAction();
            else LevelEditorLayer::redoLastAction();
        };

        auto top = lastOf(from);
        bool mine = has(m_fields->ours, top);
        bool linked = has(m_fields->linked, top);

        auto before = Ref<UndoObject>(lastOf(to));
        run();
        if (!mine) return;

        auto produced = lastOf(to);
        if (produced && produced != before.data()) m_fields->ours.push_back(produced);
        if (!linked) return;

        // Si GD ya descartó la pareja (límite de undo), no deshacer otra cosa
        if (!has(m_fields->ours, lastOf(from))) return;
        before = produced;
        run();
        produced = lastOf(to);
        if (produced && produced != before.data()) {
            m_fields->ours.push_back(produced);
            m_fields->linked.push_back(produced);
        }
    }

    void undoLastAction() {
        this->step(true);
        this->prune();
    }

    void redoLastAction() {
        this->step(false);
        this->prune();
    }
};

namespace ad::undo {

void push(LevelEditorLayer* layer, UndoObject* action, bool linked) {
    auto self = static_cast<ADUndoLayer*>(layer);
    layer->addToUndoList(action, false);
    self->m_fields->ours.push_back(action);
    if (linked) self->m_fields->linked.push_back(action);
    self->prune();
}

bool canUndo(LevelEditorLayer* layer) {
    auto self = static_cast<ADUndoLayer*>(layer);
    return has(self->m_fields->ours, lastOf(layer->m_undoObjects));
}

} // namespace ad::undo
