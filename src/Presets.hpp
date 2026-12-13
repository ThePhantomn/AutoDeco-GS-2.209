#pragma once
#include "core/Planner.hpp"

#include <string>
#include <vector>

// Persistencia de estilos y de lo último elegido en el popup.
namespace ad {

struct UiState {
    std::string presetName = "Modern";
    Options options;
    int density = -1; // -1 = usar la del estilo
};

std::vector<Preset> allPresets();          // incorporados + propios
bool isBuiltinPreset(std::string const& name);
// `previousName` permite renombrar un estilo propio. Devuelve false si el nombre ya existe.
bool saveCustomPreset(Preset preset, std::string const& previousName);
void deleteCustomPreset(std::string const& name);

UiState loadUiState();
void saveUiState(UiState const& state);

} // namespace ad
