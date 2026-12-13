#pragma once
#include "core/Planner.hpp"

#include <Geode/Result.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <string>
#include <vector>

// Puente entre la lógica de la grilla y los objetos reales del editor.
namespace ad {

// Cada función devuelve un mensaje para mostrar al usuario.
geode::Result<std::string> applyDeco(LevelEditorLayer* layer, Preset const& preset, Options const& options);
geode::Result<std::string> clearSelectedDeco(LevelEditorLayer* layer);
geode::Result<std::string> clearAllDeco(LevelEditorLayer* layer);

int selectionCount(LevelEditorLayer* layer);
std::vector<int> selectedObjectIds(LevelEditorLayer* layer);

} // namespace ad
