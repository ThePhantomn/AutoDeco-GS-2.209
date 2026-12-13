#pragma once
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/UndoObject.hpp>

// Integración con el undo/redo del editor.
namespace ad::undo {

// Registra una acción de AutoDeco. Si `linked` es true, un solo Ctrl+Z
// deshace esta acción junto con la anterior (quitar deco vieja + poner nueva).
void push(LevelEditorLayer* layer, UndoObject* action, bool linked);

// ¿La próxima acción a deshacer es de AutoDeco?
bool canUndo(LevelEditorLayer* layer);

} // namespace ad::undo
