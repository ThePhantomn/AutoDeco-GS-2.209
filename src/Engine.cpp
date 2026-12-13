#include "Engine.hpp"
#include "Undo.hpp"

#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/GameObject.hpp>
#include <Geode/binding/ObjectToolbox.hpp>
#include <Geode/binding/UndoObject.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/cocos.hpp>
#include <Geode/utils/string.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_set>

using namespace geode::prelude;

namespace ad {
namespace {

constexpr size_t kMaxPieces = 10000;

using Objects = std::vector<GameObject*>;

int markerGroup() {
    return static_cast<int>(Mod::get()->getSettingValue<int64_t>("marker-group"));
}

// La deco de AutoDeco se reconoce por un grupo reservado, que se guarda con el nivel.
bool isDeco(GameObject* object, int marker) {
    if (!object->m_groups) return false;
    int count = std::min<int>(object->m_groupCount, 10);
    for (int i = 0; i < count; ++i) {
        if ((*object->m_groups)[i] == marker) return true;
    }
    return false;
}

bool isSolidType(GameObject* object) {
    return object->m_objectType == GameObjectType::Solid || object->m_objectType == GameObjectType::Breakable;
}

bool isStraight(GameObject* object) {
    float rest = std::fmod(std::abs(object->getRotation()), 90.f);
    return rest < 0.5f || rest > 89.5f;
}

Rect hitRect(GameObject* object) {
    auto const& r = object->getObjectRect();
    return {r.origin.x, r.origin.y, r.size.width, r.size.height};
}

// Rectángulo visible de una pieza de deco (textura * escala)
Rect visualRect(GameObject* object) {
    auto size = object->getContentSize();
    double w = (size.width > 0 ? size.width : 30.f) * std::abs(object->m_scaleX);
    double h = (size.height > 0 ? size.height : 30.f) * std::abs(object->m_scaleY);
    int turns = static_cast<int>(std::lround(object->getRotation() / 90.f));
    if (turns % 2 != 0) std::swap(w, h);
    auto pos = object->getPosition();
    return {pos.x - w / 2, pos.y - h / 2, w, h};
}

CellSet ownersOfObject(GameObject* object, CellSet const& solid) {
    return ownersOf(visualRect(object), static_cast<int>(std::lround(object->getRotation())), solid);
}

bool intersects(CellSet const& a, CellSet const& b) {
    return std::any_of(a.begin(), a.end(), [&](Cell const& c) { return b.contains(c); });
}

Objects toVector(CCArray* array) {
    Objects out;
    if (!array) return out;
    out.reserve(array->count());
    for (auto object : CCArrayExt<GameObject*>(array)) out.push_back(object);
    return out;
}

struct Scene {
    Objects selected;
    Objects deco;          // toda la deco de AutoDeco del nivel
    Objects structure;     // bloques seleccionados que se van a decorar
    CellSet solid;         // celdas de estructura de todo el nivel
    CellSet target;        // celdas seleccionadas
    int slopes = 0;
    int rotated = 0;
    int partial = 0;
};

Scene scan(LevelEditorLayer* layer) {
    Scene s;
    int marker = markerGroup();
    bool anyBlock = Mod::get()->getSettingValue<bool>("include-decoration-blocks");

    s.selected = toVector(layer->m_editorUI->getSelectedObjects());
    std::unordered_set<GameObject*> selected(s.selected.begin(), s.selected.end());

    std::vector<Rect> levelRects;
    std::vector<Rect> selectedRects;
    for (auto object : toVector(layer->m_objects)) {
        if (isDeco(object, marker)) {
            s.deco.push_back(object);
            continue;
        }
        bool isSelected = selected.contains(object);
        bool solid = isSolidType(object);
        // Opcional: tratar como estructura los bloques decorativos grandes seleccionados
        if (!solid && anyBlock && isSelected && object->m_objectType == GameObjectType::Decoration) {
            auto r = hitRect(object);
            solid = r.w >= 27 && r.h >= 27;
        }
        if (isSelected && object->m_objectType == GameObjectType::Slope) ++s.slopes;
        if (!solid) continue;
        if (!isStraight(object)) {
            if (isSelected) ++s.rotated;
            continue;
        }
        auto rect = hitRect(object);
        levelRects.push_back(rect);
        if (isSelected) {
            selectedRects.push_back(rect);
            s.structure.push_back(object);
        }
    }

    s.solid = rasterize(levelRects).full;
    auto picked = rasterize(selectedRects);
    s.partial = picked.partial;
    for (auto const& cell : picked.full) {
        if (s.solid.contains(cell)) s.target.insert(cell);
    }
    return s;
}

Result<> checkEditor(LevelEditorLayer* layer) {
    if (!layer || !layer->m_editorUI) return Err("No hay editor abierto");
    if (layer->m_playbackMode != PlaybackMode::Not) return Err("Deten el playtest primero");
    return Ok();
}

// Borra objetos y deja un paso de undo que los restaura.
void removeWithUndo(LevelEditorLayer* layer, Objects const& objects) {
    if (objects.empty()) return;
    auto array = CCArray::create();
    for (auto object : objects) array->addObject(object);
    undo::push(layer, UndoObject::createWithArray(array, UndoCommand::DeleteMulti), false);
    for (auto object : objects) layer->removeObject(object, true);
}

void reselect(LevelEditorLayer* layer, Objects const& objects) {
    if (!objects.empty()) {
        auto array = CCArray::create();
        for (auto object : objects) array->addObject(object);
        layer->m_editorUI->selectObjects(array, true);
    }
    layer->m_editorUI->updateButtons();
    layer->m_editorUI->updateObjectInfoLabel();
}

// El formato de nivel guarda las posiciones con un desfase respecto al editor.
// Se mide con un objeto real para no depender de un número fijo.
CCPoint saveOffset(LevelEditorLayer* layer, GameObject* sample) {
    std::string data = sample->getSaveString(layer);
    auto parts = utils::string::split(data, ",");
    auto pos = sample->getRealPosition();
    float x = pos.x, y = pos.y - 90.f;
    for (size_t i = 0; i + 1 < parts.size(); i += 2) {
        if (parts[i] == "2") x = utils::numFromString<float>(parts[i + 1]).unwrapOr(x);
        if (parts[i] == "3") y = utils::numFromString<float>(parts[i + 1]).unwrapOr(y);
    }
    return {pos.x - x, pos.y - y};
}

bool objectExists(int id) {
    auto frame = ObjectToolbox::sharedState()->intKeyToFrame(id);
    return frame && frame[0] != '\0';
}

Result<> checkPreset(Preset const& p, Options const& o) {
    std::vector<int> ids;
    if (o.fill) ids.push_back(p.fillId);
    if (o.outline) ids.insert(ids.end(), {p.lineId, p.innerCornerId});
    if (o.glow) ids.insert(ids.end(), {p.glowEdgeId, p.glowCornerId});
    if (o.detail) ids.insert(ids.end(), p.detailIds.begin(), p.detailIds.end());
    for (int id : ids) {
        if (!objectExists(id)) return Err(fmt::format("El estilo usa un ID que no existe: {}", id));
    }
    return Ok();
}

std::string serialize(Plan const& plan, Options const& o, CCPoint offset) {
    int marker = markerGroup();
    std::string out;
    out.reserve(plan.items.size() * 110);
    for (auto const& it : plan.items) {
        int editorLayer = it.layer == Layer::Glow ? o.editorLayer + 1 : o.editorLayer;
        // 1 id, 2/3 posición, 6 rotación, 20 capa de editor, 21/22 canales,
        // 24 zLayer, 25 zOrder, 57 grupo, 96 sin glow propio, 121 sin colisión,
        // 128/129 escala
        out += fmt::format(
            "1,{},2,{:.3f},3,{:.3f},6,{},20,{},21,{},22,{},24,{},25,{},57,{},96,1,121,1,128,{:.4f},129,{:.4f};",
            it.id, it.x - offset.x, it.y - offset.y, it.rotation, editorLayer, it.channel, it.channel,
            it.z.zLayer, it.z.zOrder, marker, it.scaleX, it.scaleY
        );
    }
    return out;
}

} // namespace

Result<std::string> applyDeco(LevelEditorLayer* layer, Preset const& preset, Options const& options) {
    GEODE_UNWRAP(checkEditor(layer));
    GEODE_UNWRAP(checkPreset(preset, options));
    if (!options.fill && !options.outline && !options.glow && !options.detail) {
        return Err("Activa al menos una capa");
    }

    auto scene = scan(layer);
    if (scene.selected.empty()) return Err("Primero selecciona los bloques a decorar");

    // Quitar la deco anterior de estas celdas. Si una pieza unida abarca también
    // celdas vecinas, esas celdas se vuelven a decorar para no dejar agujeros.
    std::unordered_set<GameObject*> selected(scene.selected.begin(), scene.selected.end());
    std::unordered_set<GameObject*> dropped;
    std::vector<std::pair<GameObject*, CellSet>> owned;
    for (auto object : scene.deco) owned.emplace_back(object, ownersOfObject(object, scene.solid));
    for (bool changed = true; changed;) {
        changed = false;
        for (auto const& [object, owners] : owned) {
            if (dropped.contains(object)) continue;
            if (!selected.contains(object) && !intersects(owners, scene.target)) continue;
            dropped.insert(object);
            scene.target.insert(owners.begin(), owners.end());
            changed = true;
        }
    }

    if (scene.target.empty()) {
        return Err("No hay bloques solidos de 30x30 en la seleccion (slopes y spikes no cuentan)");
    }

    auto plan = makePlan(scene.solid, scene.target, preset, options);
    if (plan.items.empty()) return Err("Con esas capas no hay nada que colocar");
    if (plan.items.size() > kMaxPieces) {
        return Err(fmt::format("Serian {} objetos; selecciona una zona mas chica", plan.items.size()));
    }

    auto offset = saveOffset(layer, scene.selected.front());
    auto data = serialize(plan, options, offset);

    Objects old;
    for (auto object : scene.deco) {
        if (dropped.contains(object)) old.push_back(object);
    }

    layer->m_editorUI->deselectAll();
    removeWithUndo(layer, old);

    auto created = layer->createObjectsFromString(data, true, false);
    int rejected = 0;
    auto kept = CCArray::create();
    for (auto object : toVector(created)) {
        // Un ID propio que sea portal, trigger, spike, etc. no sirve como deco
        if (object->m_objectType != GameObjectType::Decoration && !isSolidType(object)) {
            layer->removeObject(object, true);
            ++rejected;
            continue;
        }
        kept->addObject(object);
    }

    if (kept->count() > 0) {
        undo::push(layer, UndoObject::createWithArray(kept, UndoCommand::Paste), !old.empty());
        layer->updateObjectColors(kept);
    }
    reselect(layer, scene.structure);

    if (kept->count() == 0) return Err("GD no pudo crear la deco (revisa los IDs del estilo)");

    auto const& st = plan.stats;
    auto message = fmt::format(
        "{} objetos | {} celdas, {} esquinas, {} huecos",
        kept->count(), st.cells, st.outerCorners + st.innerCorners, st.holes
    );
    if (scene.slopes) message += fmt::format(" | {} slopes ignorados", scene.slopes);
    if (scene.rotated) message += fmt::format(" | {} rotados ignorados", scene.rotated);
    if (scene.partial) message += fmt::format(" | {} celdas incompletas", scene.partial);
    if (rejected) message += fmt::format(" | {} piezas rechazadas", rejected);
    return Ok(message);
}

Result<std::string> clearSelectedDeco(LevelEditorLayer* layer) {
    GEODE_UNWRAP(checkEditor(layer));
    auto scene = scan(layer);
    if (scene.selected.empty()) return Err("No hay nada seleccionado");

    std::unordered_set<GameObject*> selected(scene.selected.begin(), scene.selected.end());
    Objects doomed;
    for (auto object : scene.deco) {
        if (selected.contains(object) || intersects(ownersOfObject(object, scene.solid), scene.target)) {
            doomed.push_back(object);
        }
    }
    if (doomed.empty()) return Err("La seleccion no tiene deco de AutoDeco");

    layer->m_editorUI->deselectAll();
    removeWithUndo(layer, doomed);
    reselect(layer, scene.structure);
    return Ok(fmt::format("{} objetos de deco eliminados", doomed.size()));
}

Result<std::string> clearAllDeco(LevelEditorLayer* layer) {
    GEODE_UNWRAP(checkEditor(layer));
    int marker = markerGroup();
    Objects doomed;
    for (auto object : toVector(layer->m_objects)) {
        if (isDeco(object, marker)) doomed.push_back(object);
    }
    if (doomed.empty()) return Err("El nivel no tiene deco de AutoDeco");

    layer->m_editorUI->deselectAll();
    removeWithUndo(layer, doomed);
    reselect(layer, {});
    return Ok(fmt::format("{} objetos de deco eliminados", doomed.size()));
}

int selectionCount(LevelEditorLayer* layer) {
    auto selected = layer->m_editorUI->getSelectedObjects();
    return selected ? static_cast<int>(selected->count()) : 0;
}

std::vector<int> selectedObjectIds(LevelEditorLayer* layer) {
    std::vector<int> ids;
    for (auto object : toVector(layer->m_editorUI->getSelectedObjects())) {
        if (std::find(ids.begin(), ids.end(), object->m_objectID) == ids.end() && ids.size() < 16) {
            ids.push_back(object->m_objectID);
        }
    }
    return ids;
}

} // namespace ad
