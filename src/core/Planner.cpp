#include "Planner.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <deque>
#include <limits>

namespace ad {
namespace {

// 0 = arriba, 1 = derecha, 2 = abajo, 3 = izquierda (rotación = 90 * índice)
constexpr int kSideDx[4] = {0, 1, 0, -1};
constexpr int kSideDy[4] = {1, 0, -1, 0};
// 0 = arriba-izq, 1 = arriba-der, 2 = abajo-der, 3 = abajo-izq
constexpr int kCornerDx[4] = {-1, 1, 1, -1};
constexpr int kCornerDy[4] = {1, 1, -1, -1};

constexpr int kMaxRun = 8;         // piezas unidas de hasta 240 unidades
constexpr size_t kMaxHole = 64;

double center(int c) { return c * kCell + kCell / 2; }

Cell cellAt(double x, double y) {
    return {static_cast<int>(std::floor(x / kCell)), static_cast<int>(std::floor(y / kCell))};
}

uint32_t mix(int x, int y, uint32_t seed, uint32_t salt) {
    uint32_t h = seed * 0x9E3779B1u + salt * 0x85EBCA6Bu;
    h ^= static_cast<uint32_t>(x) * 0xC2B2AE35u;
    h = (h << 13) | (h >> 19);
    h ^= static_cast<uint32_t>(y) * 0x27D4EB2Fu;
    h *= 0x165667B1u;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 16;
    return h;
}

// Devuelve las celdas vacías que forman huecos encerrados junto al objetivo.
// Cada hueco se mapea a su tamaño en celdas.
std::map<Cell, size_t> findHoles(CellSet const& solid, CellSet const& target, int& count) {
    std::map<Cell, size_t> holes;
    CellSet visited;
    for (auto const& t : target) {
        for (int s = 0; s < 4; ++s) {
            Cell start{t.x + kSideDx[s], t.y + kSideDy[s]};
            if (solid.contains(start) || visited.contains(start)) continue;

            CellSet region{start};
            std::deque<Cell> queue{start};
            bool open = false;
            while (!queue.empty() && !open) {
                Cell c = queue.front();
                queue.pop_front();
                for (int d = 0; d < 4; ++d) {
                    Cell n{c.x + kSideDx[d], c.y + kSideDy[d]};
                    if (solid.contains(n) || !region.insert(n).second) continue;
                    if (region.size() > kMaxHole) { open = true; break; }
                    queue.push_back(n);
                }
            }
            visited.insert(region.begin(), region.end());
            if (open) continue;
            ++count;
            for (auto const& c : region) holes[c] = region.size();
        }
    }
    return holes;
}

// Agrupa celdas contiguas en tramos a lo largo de un eje.
struct Run { Cell first; int length; };

std::vector<Run> makeRuns(CellSet const& cells, bool horizontal, bool merge) {
    // (línea, posición): así los vecinos a lo largo del eje quedan consecutivos
    std::set<std::pair<int, int>> ordered;
    for (auto const& c : cells) {
        ordered.insert(horizontal ? std::pair{c.y, c.x} : std::pair{c.x, c.y});
    }
    std::vector<Run> runs;
    int line = 0, last = 0;
    for (auto const& [l, p] : ordered) {
        if (merge && !runs.empty() && l == line && p == last + 1 && runs.back().length < kMaxRun) {
            ++runs.back().length;
        } else {
            runs.push_back({horizontal ? Cell{p, l} : Cell{l, p}, 1});
        }
        line = l;
        last = p;
    }
    return runs;
}

void addFill(Plan& plan, CellSet const& target, Preset const& p, Options const& o) {
    CellSet pending = target;
    while (!pending.empty()) {
        // La celda pendiente de más abajo y más a la izquierda
        Cell start = *std::min_element(pending.begin(), pending.end(), [](Cell a, Cell b) {
            return std::pair{a.y, a.x} < std::pair{b.y, b.x};
        });
        int w = 1, h = 1;
        if (o.merge) {
            while (w < kMaxRun && pending.contains({start.x + w, start.y})) ++w;
            auto rowFits = [&](int y) {
                for (int i = 0; i < w; ++i) {
                    if (!pending.contains({start.x + i, y})) return false;
                }
                return true;
            };
            while (h < kMaxRun && rowFits(start.y + h)) ++h;
        }
        for (int j = 0; j < h; ++j) {
            for (int i = 0; i < w; ++i) pending.erase({start.x + i, start.y + j});
        }
        plan.items.push_back({
            p.fillId, start.x * kCell + w * kCell / 2, start.y * kCell + h * kCell / 2, 0,
            p.fillScale * w, p.fillScale * h, o.baseChannel, p.fill, Layer::Fill,
        });
    }
}

} // namespace

Occupancy rasterize(std::vector<Rect> const& rects) {
    std::map<Cell, uint16_t> masks;
    constexpr double step = kCell / 4;
    for (auto const& r : rects) {
        if (r.w <= 0 || r.h <= 0) continue;
        if ((r.w / kCell) * (r.h / kCell) > 10000) continue; // objeto absurdo
        Cell lo = cellAt(r.x, r.y);
        Cell hi = cellAt(r.x + r.w, r.y + r.h);
        for (int cx = lo.x; cx <= hi.x; ++cx) {
            for (int cy = lo.y; cy <= hi.y; ++cy) {
                uint16_t mask = 0;
                for (int i = 0; i < 4; ++i) {
                    for (int j = 0; j < 4; ++j) {
                        double px = cx * kCell + step * (i + 0.5);
                        double py = cy * kCell + step * (j + 0.5);
                        if (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h) {
                            mask |= static_cast<uint16_t>(1u << (i * 4 + j));
                        }
                    }
                }
                if (mask) masks[{cx, cy}] |= mask;
            }
        }
    }
    Occupancy out;
    for (auto const& [cell, mask] : masks) {
        if (std::popcount(mask) >= 14) out.full.insert(cell);
        else ++out.partial;
    }
    return out;
}

Plan makePlan(CellSet const& solid, CellSet const& target, Preset const& p, Options const& o) {
    Plan plan;
    auto& st = plan.stats;
    st.cells = static_cast<int>(target.size());
    auto holes = findHoles(solid, target, st.holes);

    auto isSolid = [&](int x, int y) { return solid.contains({x, y}); };
    // Hueco de 1 sola celda: los glows de los 4 lados se pisarían
    auto isTinyHole = [&](int x, int y) {
        auto it = holes.find({x, y});
        return it != holes.end() && it->second == 1;
    };

    CellSet freeSide[4];
    CellSet glowSide[4];
    CellSet cornerCells;

    for (auto const& c : target) {
        bool open[4];
        for (int s = 0; s < 4; ++s) {
            int nx = c.x + kSideDx[s], ny = c.y + kSideDy[s];
            open[s] = !isSolid(nx, ny);
            if (open[s]) {
                ++st.freeSides;
                freeSide[s].insert(c);
                if (!isTinyHole(nx, ny)) glowSide[s].insert(c);
            }
        }
        bool surrounded = !open[0] && !open[1] && !open[2] && !open[3];
        for (int k = 0; k < 4; ++k) {
            // lados verticales y horizontales que forman la esquina k
            int vertical = (k == 0 || k == 1) ? 0 : 2;
            int horizontal = (k == 1 || k == 2) ? 1 : 3;
            int dx = c.x + kCornerDx[k], dy = c.y + kCornerDy[k];
            bool diagonal = isSolid(dx, dy);

            if (open[vertical] && open[horizontal]) {
                ++st.outerCorners;
                cornerCells.insert(c);
                if (o.glow && !diagonal) {
                    double off = kCell / 2 + 10 * p.glowScale;
                    plan.items.push_back({
                        p.glowCornerId,
                        center(c.x) + kCornerDx[k] * off, center(c.y) + kCornerDy[k] * off,
                        (90 * k + p.glowRotation) % 360, p.glowScale, p.glowScale,
                        o.glowChannel, p.glow, Layer::Glow,
                    });
                }
            } else if (!open[vertical] && !open[horizontal] && !diagonal) {
                ++st.innerCorners;
                if (o.outline) {
                    double side = 1.5 * p.lineScale;
                    double off = kCell / 2 - side / 2;
                    plan.items.push_back({
                        p.innerCornerId,
                        center(c.x) + kCornerDx[k] * off, center(c.y) + kCornerDy[k] * off,
                        0, side / 7.5, side / 7.5, o.detailChannel, p.outline, Layer::Outline,
                    });
                }
            } else if (surrounded && k == 3) {
                bool all = isSolid(c.x - 1, c.y + 1) && isSolid(c.x + 1, c.y + 1)
                    && isSolid(c.x + 1, c.y - 1) && diagonal;
                if (all) ++st.interior;
            }
        }
    }

    if (o.fill) addFill(plan, target, p, o);

    for (int s = 0; s < 4; ++s) {
        bool horizontal = (s == 0 || s == 2);
        auto emit = [&](CellSet const& cells, int id, double offset, double sy, int rot,
                        int channel, ZStyle z, Layer layer) {
            for (auto const& run : makeRuns(cells, horizontal, o.merge)) {
                double x = center(run.first.x), y = center(run.first.y);
                if (horizontal) x += (run.length - 1) * kCell / 2;
                else y += (run.length - 1) * kCell / 2;
                x += kSideDx[s] * offset;
                y += kSideDy[s] * offset;
                plan.items.push_back({id, x, y, rot, double(run.length), sy, channel, z, layer});
            }
        };
        if (o.outline) {
            emit(freeSide[s], p.lineId, kCell / 2 - 0.75 * p.lineScale, p.lineScale, 90 * s,
                 o.detailChannel, p.outline, Layer::Outline);
        }
        if (o.glow) {
            emit(glowSide[s], p.glowEdgeId, kCell / 2 + 10 * p.glowScale, p.glowScale,
                 (90 * s + p.glowRotation) % 360, o.glowChannel, p.glow, Layer::Glow);
        }
    }

    if (o.detail && !p.detailIds.empty()) {
        auto pick = [&](Cell c) {
            return p.detailIds[mix(c.x, c.y, o.seed, 2) % p.detailIds.size()];
        };
        auto place = [&](Cell c) {
            double jitter = 0.85 + 0.05 * (mix(c.x, c.y, o.seed, 4) % 7); // 0.85 .. 1.15
            double scale = p.detailScale * jitter;
            int rotation = static_cast<int>(mix(c.x, c.y, o.seed, 3) % 4) * 90;
            plan.items.push_back({
                pick(c), center(c.x), center(c.y), rotation, scale, scale,
                o.detailChannel, p.detail, Layer::Detail,
            });
        };
        // Sin detalles pegados entre sí, para que la variación se vea controlada
        CellSet used;
        for (auto const& c : target) {
            if (cornerCells.contains(c)) continue;
            if (static_cast<int>(mix(c.x, c.y, o.seed, 1) % 100) >= p.density) continue;
            bool crowded = false;
            for (int s = 0; s < 4; ++s) {
                crowded |= used.contains({c.x + kSideDx[s], c.y + kSideDy[s]});
            }
            if (crowded) continue;
            used.insert(c);
            place(c);
        }
        // Huecos de una celda: un detalle en el medio
        for (auto const& [cell, size] : holes) {
            if (size == 1) place(cell);
        }
    }
    return plan;
}

CellSet ownersOf(Rect const& r, int rotation, CellSet const& solid) {
    CellSet owners;
    bool wide = r.w >= r.h;
    double length = wide ? r.w : r.h;
    int samples = std::max(1, static_cast<int>(std::lround(length / kCell)) * 2);
    if (length < kCell) samples = 1;

    int turns = ((rotation % 360 + 360) % 360 + 45) / 90 % 4;
    auto rotateCw = [turns](double& x, double& y) {
        for (int i = 0; i < turns; ++i) {
            double t = x;
            x = y;
            y = -t;
        }
    };
    double edgeX = 0, edgeY = -1;   // hacia adentro para una pieza de borde
    double cornerX = 1, cornerY = -1; // hacia adentro para una pieza de esquina
    rotateCw(edgeX, edgeY);
    rotateCw(cornerX, cornerY);

    // Piezas 2D grandes (relleno unido): muestrear también el eje corto
    double shortSide = wide ? r.h : r.w;
    int rows = shortSide > kCell * 1.5 ? static_cast<int>(std::lround(shortSide / kCell)) : 1;

    for (int i = 0; i < samples; ++i) {
        for (int j = 0; j < rows; ++j) {
            double along = (i + 0.5) / samples;
            double across = (j + 0.5) / rows;
            double px = r.x + r.w * (wide ? along : across);
            double py = r.y + r.h * (wide ? across : along);

            Cell here = cellAt(px, py);
            if (solid.contains(here)) { owners.insert(here); continue; }

            bool found = false;
            for (auto [dx, dy] : {std::pair{edgeX, edgeY}, std::pair{cornerX, cornerY}}) {
                for (double d = 5; d <= 40 && !found; d += 5) {
                    Cell c = cellAt(px + dx * d, py + dy * d);
                    if (solid.contains(c)) { owners.insert(c); found = true; }
                }
                if (found) break;
            }
            if (found) continue;

            double best = std::numeric_limits<double>::max();
            Cell bestCell;
            for (int ox = -1; ox <= 1; ++ox) {
                for (int oy = -1; oy <= 1; ++oy) {
                    Cell c{here.x + ox, here.y + oy};
                    if (!solid.contains(c)) continue;
                    double d = std::hypot(center(c.x) - px, center(c.y) - py);
                    if (d < best) { best = d; bestCell = c; }
                }
            }
            if (best <= 45) owners.insert(bestCell);
        }
    }
    return owners;
}

std::vector<int> parseIdList(std::string const& text) {
    std::vector<int> out;
    int value = 0;
    bool any = false;
    auto flush = [&] {
        if (any && value > 0 && out.size() < 16) out.push_back(value);
        value = 0;
        any = false;
    };
    for (char ch : text) {
        if (std::isdigit(static_cast<unsigned char>(ch))) {
            if (value < 100000) value = value * 10 + (ch - '0');
            any = true;
        } else {
            flush();
        }
    }
    flush();
    return out;
}

std::string joinIdList(std::vector<int> const& ids) {
    std::string out;
    for (int id : ids) {
        if (!out.empty()) out += ",";
        out += std::to_string(id);
    }
    return out;
}

int snapZLayer(int value) {
    constexpr int valid[] = {-5, -3, -1, 1, 3, 5, 7, 9, 11};
    int best = valid[0];
    for (int v : valid) {
        if (std::abs(v - value) < std::abs(best - value)) best = v;
    }
    return best;
}

std::vector<Preset> builtinPresets() {
    Preset modern;
    modern.name = "Modern";
    modern.detailIds = {279, 280, 281, 282}; // cuadrados con diseño
    modern.detailScale = 0.6;
    modern.density = 35;

    Preset glow;
    glow.name = "Glow";
    glow.lineScale = 1.4;
    glow.glowScale = 1.5;
    glow.detailIds = {1764, 1765, 1766};     // bolitas / cruces chicas
    glow.detailScale = 1.1;
    glow.density = 45;

    Preset tech;
    tech.name = "Tech";
    tech.lineScale = 1.2;
    tech.glowScale = 0.75;
    tech.detailIds = {395, 396, 229, 238};   // hexágonos, barras, conectores
    tech.detailScale = 0.55;
    tech.density = 50;

    return {modern, glow, tech};
}

} // namespace ad
