// Tests de la lógica pura. Compilar:
//   g++ -std=c++20 -Wall -Wextra tests/core_tests.cpp src/core/Planner.cpp -o core_tests
#include "../src/core/Planner.hpp"

#include <cstdio>
#include <cstdlib>

using namespace ad;

#define CHECK(x) do { if (!(x)) { std::printf("FALLO linea %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static CellSet box(int x0, int y0, int w, int h) {
    CellSet s;
    for (int x = x0; x < x0 + w; ++x)
        for (int y = y0; y < y0 + h; ++y) s.insert({x, y});
    return s;
}

static int countLayer(Plan const& p, Layer l) {
    int n = 0;
    for (auto const& i : p.items) n += i.layer == l;
    return n;
}

static Rect footprint(Placement const& it, Preset const& p) {
    double w = 30, h = 30;
    if (it.layer == Layer::Fill || it.id == p.innerCornerId) w = h = 7.5;
    else if (it.id == p.lineId) h = 1.5;
    else if (it.id == p.glowEdgeId) h = 20;
    else if (it.id == p.glowCornerId) w = h = 20;
    w *= it.scaleX;
    h *= it.scaleY;
    if (it.rotation == 90 || it.rotation == 270) std::swap(w, h);
    return {it.x - w / 2, it.y - h / 2, w, h};
}

int main() {
    auto presets = builtinPresets();
    Preset p = presets[0];
    Options o;

    { // una celda: 4 bordes, 4 esquinas, 4 glows de borde + 4 de esquina
        auto s = box(0, 0, 1, 1);
        auto plan = makePlan(s, s, p, o);
        CHECK(plan.stats.freeSides == 4);
        CHECK(plan.stats.outerCorners == 4);
        CHECK(countLayer(plan, Layer::Outline) == 4);
        CHECK(countLayer(plan, Layer::Glow) == 8);
        CHECK(countLayer(plan, Layer::Fill) == 1);
    }
    { // 3x3: unido gasta menos, hay 1 celda interior
        auto s = box(0, 0, 3, 3);
        auto merged = makePlan(s, s, p, o);
        CHECK(merged.stats.interior == 1);
        CHECK(countLayer(merged, Layer::Outline) == 4);
        CHECK(countLayer(merged, Layer::Fill) == 1);
        Options loose = o;
        loose.merge = false;
        auto plain = makePlan(s, s, p, loose);
        CHECK(countLayer(plain, Layer::Outline) == 12);
        CHECK(countLayer(plain, Layer::Fill) == 9);
    }
    { // anillo 3x3: un hueco, sin glow hacia adentro
        auto s = box(0, 0, 3, 3);
        s.erase({1, 1});
        Options only = o;
        only.fill = only.detail = only.outline = false;
        auto plan = makePlan(s, s, p, only);
        CHECK(plan.stats.holes == 1);
        for (auto const& i : plan.items) CHECK(!(i.x > 30 && i.x < 60 && i.y > 30 && i.y < 60));
        Options details = o;
        details.outline = details.fill = details.glow = false;
        Preset none = p;
        none.density = 0;
        auto d = makePlan(s, s, none, details);
        CHECK(d.items.size() == 1 && d.items[0].x == 45 && d.items[0].y == 45);
    }
    { // forma de L: una esquina interior
        CellSet s{{0, 0}, {1, 0}, {0, 1}};
        auto plan = makePlan(s, s, p, o);
        CHECK(plan.stats.innerCorners == 1);
    }
    { // los vecinos no seleccionados evitan bordes en el medio
        auto solid = box(0, 0, 4, 1);
        auto plan = makePlan(solid, box(0, 0, 2, 1), p, o);
        CHECK(plan.stats.freeSides == 5);
    }
    { // grilla: bloque 30x30, dos medios bloques, bloque 60x60 y un medio suelto
        auto occ = rasterize({{0, 0, 30, 30}, {30, 0, 30, 15}, {30, 15, 30, 15}, {60, 0, 60, 60}, {150, 0, 30, 15}});
        CHECK(occ.full.size() == 6);
        CHECK(occ.partial == 1);
        auto neg = rasterize({{-30, -30, 30, 30}});
        CHECK(neg.full.size() == 1 && neg.full.contains({-1, -1}));
    }
    { // variación determinista y sin detalles pegados
        auto s = box(0, 0, 12, 12);
        Preset dense = p;
        dense.density = 100;
        Options d = o;
        d.outline = d.fill = d.glow = false;
        auto a = makePlan(s, s, dense, d);
        auto b = makePlan(s, s, dense, d);
        CHECK(a.items.size() == b.items.size() && !a.items.empty());
        for (size_t i = 0; i < a.items.size(); ++i) {
            CHECK(a.items[i].id == b.items[i].id && a.items[i].rotation == b.items[i].rotation);
            for (size_t j = i + 1; j < a.items.size(); ++j) {
                double dx = std::abs(a.items[i].x - a.items[j].x), dy = std::abs(a.items[i].y - a.items[j].y);
                CHECK(dx + dy > 30);
            }
        }
    }
    // cada pieza generada vuelve a su dueño: limpiar una estructura no toca la vecina
    for (bool merge : {false, true}) {
        for (auto const& preset : presets) {
            auto a = box(0, 0, 5, 3);
            a.erase({4, 2});
            a.erase({2, 1});
            auto b = box(7, 0, 3, 3); // separada por 2 celdas
            CellSet solid = a;
            solid.insert(b.begin(), b.end());
            Options all = o;
            all.merge = merge;
            for (auto const& item : makePlan(solid, a, preset, all).items) {
                auto owners = ownersOf(footprint(item, preset), item.rotation, solid);
                CHECK(!owners.empty());
                for (auto c : owners) CHECK(a.contains(c));
            }
        }
    }
    CHECK(parseIdList(" 279, 280;281 x0") == (std::vector<int>{279, 280, 281}));
    CHECK(joinIdList({1, 2}) == "1,2");
    CHECK(snapZLayer(6) == 5 || snapZLayer(6) == 7);
    CHECK(snapZLayer(100) == 11);
    std::puts("OK: todos los tests pasaron");
}
