#pragma once
// Lógica pura de AutoDeco (sin Geode ni GD): grilla, análisis de vecinos y
// generación de la lista de objetos a colocar. Se puede testear en cualquier PC.
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ad {

constexpr double kCell = 30.0;

struct Cell {
    int x = 0;
    int y = 0;
    auto operator<=>(Cell const&) const = default;
};
using CellSet = std::set<Cell>;

struct Rect {
    double x = 0, y = 0, w = 0, h = 0; // esquina inferior izquierda + tamaño
};

enum class Layer { Fill, Outline, Glow, Detail };

struct ZStyle {
    int zLayer = 5;
    int zOrder = 0;
};

struct Preset {
    std::string name = "custom";

    int fillId = 917;          // cuadrado blanco de 7.5 x 7.5
    double fillScale = 4.0;    // 4 * 7.5 = 30
    int lineId = 468;          // línea de 30 x 1.5
    double lineScale = 1.0;    // multiplicador de grosor
    int innerCornerId = 917;
    int glowEdgeId = 503;      // gradiente 30 x 20, brillante abajo
    int glowCornerId = 504;    // gradiente 20 x 20, brillante abajo a la derecha
    double glowScale = 1.0;
    int glowRotation = 0;      // corrección para IDs de glow propios

    std::vector<int> detailIds{279};
    double detailScale = 0.6;
    int density = 40;          // % de celdas con detalle

    ZStyle fill{7, -10};
    ZStyle detail{7, 0};
    ZStyle outline{7, 10};
    ZStyle glow{3, 0};
};

struct Options {
    bool outline = true;
    bool fill = true;
    bool glow = true;
    bool detail = true;
    bool merge = true;         // une piezas contiguas para gastar menos objetos
    int baseChannel = 1;
    int detailChannel = 2;
    int glowChannel = 3;
    int editorLayer = 10;      // el glow va en editorLayer + 1
    uint32_t seed = 1;
};

struct Placement {
    int id = 0;
    double x = 0, y = 0;       // centro, coordenadas del editor
    int rotation = 0;          // horario, en grados
    double scaleX = 1, scaleY = 1;
    int channel = 1;
    ZStyle z;
    Layer layer = Layer::Fill;
};

struct Stats {
    int cells = 0;
    int freeSides = 0;
    int outerCorners = 0;
    int innerCorners = 0;
    int interior = 0;
    int holes = 0;             // huecos encerrados (<= 64 celdas) que tocan el objetivo
};

struct Plan {
    std::vector<Placement> items;
    Stats stats;
};

struct Occupancy {
    CellSet full;              // celdas cubiertas casi por completo
    int partial = 0;           // celdas tocadas pero no llenas (se ignoran)
};

Occupancy rasterize(std::vector<Rect> const& rects);

// `solid`: toda la estructura del nivel (para detectar vecinos).
// `target`: celdas a decorar (subconjunto de `solid`).
Plan makePlan(CellSet const& solid, CellSet const& target, Preset const& preset, Options const& options);

// Celdas de estructura a las que "pertenece" una pieza de deco ya colocada.
CellSet ownersOf(Rect const& footprint, int rotation, CellSet const& solid);

std::vector<int> parseIdList(std::string const& text);
std::string joinIdList(std::vector<int> const& ids);
int snapZLayer(int value);

std::vector<Preset> builtinPresets();

} // namespace ad
