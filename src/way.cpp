#include "way.h"
#include <algorithm>
#include <cmath>
#include <limits>

static Wall larger(const Wall& w, double by) { return {w.left - by, w.top - by, w.right + by, w.bottom + by}; }
static bool inside(const Wall& w, Spot p) { return p.x > w.left && p.x < w.right && p.y > w.top && p.y < w.bottom; }

static bool crosses(const Wall& w, Spot a, Spot b) { // The line is cut by each side in turn, what's left is inside
    double from = 0, to = 1, dx = b.x - a.x, dy = b.y - a.y;
    auto cut = [&](double p, double q) {
        if (std::fabs(p) < 1e-9) return q > 1e-6;
        double t = q / p;
        if (p < 0) from = std::max(from, t); else to = std::min(to, t);
        return from < to - 1e-9;
    };
    return cut(-dx, a.x - w.left) && cut(dx, w.right - a.x) && cut(-dy, a.y - w.top) && cut(dy, w.bottom - a.y);
}

bool isClear(const std::vector<Wall>& walls, Spot a, Spot b, double distance) {
    return std::none_of(walls.begin(), walls.end(), [&](const Wall& w) { return crosses(larger(w, distance), a, b); });
}

// The nearest place that isn't too close to a wall, and not the one behind it
static bool leave(const std::vector<Wall>& walls, const std::vector<Wall>& wide, double width, double height, Spot& p) {
    auto good = [&](Spot q) { return q.x >= 0 && q.y >= 0 && q.x <= width && q.y <= height && std::none_of(wide.begin(), wide.end(), [&](const Wall& w) { return inside(w, q); }); };
    if (good(p)) return true;
    Spot was = p;
    bool within = std::any_of(walls.begin(), walls.end(), [&](const Wall& w) { return inside(w, was); }); // Then any side will do
    for (double r = 40; r < 1600; r += 40) for (int i = 0; i < 24; i++) {
        Spot q = {p.x + std::cos(i * 0.2618) * r, p.y + std::sin(i * 0.2618) * r};
        if (good(q) && (within || isClear(walls, was, q, 0))) { p = q; return true; }
    }
    return false;
}

static std::vector<Spot> find(const std::vector<Wall>& walls, double width, double height, Spot from, Spot to, double distance, const std::vector<Wall>& mines) {
    std::vector<Wall> wide = mines;
    for (auto& w : walls) wide.push_back(larger(w, distance));
    Spot start = from, end = to;
    if (!leave(walls, wide, width, height, start) || !leave(walls, wide, width, height, end)) return {};
    auto clear = [&](Spot a, Spot b) { return std::none_of(wide.begin(), wide.end(), [&](const Wall& w) { return crosses(w, a, b); }); };
    // The shortest way always turns at corners
    std::vector<Spot> spots = {start, end};
    for (auto& w : wide) for (Spot c : {Spot{w.left - 5, w.top - 5}, Spot{w.right + 5, w.top - 5}, Spot{w.left - 5, w.bottom + 5}, Spot{w.right + 5, w.bottom + 5}})
        if (c.x > 0 && c.y > 0 && c.x < width && c.y < height && std::none_of(wide.begin(), wide.end(), [&](const Wall& o) { return inside(o, c); })) spots.push_back(c);
    const double FAR = std::numeric_limits<double>::max();
    std::vector<double> length(spots.size(), FAR);
    std::vector<int> before(spots.size(), -1);
    std::vector<char> done(spots.size());
    auto away = [](Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); };
    length[0] = 0;
    for (;;) {
        int best = -1;
        for (size_t i = 0; i < spots.size(); i++) if (!done[i] && length[i] < FAR && (best < 0 || length[i] + away(spots[i], end) < length[best] + away(spots[best], end))) best = (int) i;
        if (best < 0) return {};
        if (best == 1) break;
        done[best] = 1;
        for (size_t i = 0; i < spots.size(); i++) {
            double l = length[best] + away(spots[best], spots[i]);
            if (!done[i] && l < length[i] && clear(spots[best], spots[i])) { length[i] = l; before[i] = best; }
        }
    }
    std::vector<Spot> way;
    for (int i = 1; i > 0; i = before[i]) way.insert(way.begin(), spots[i]);
    if (away(start, from) > 1) way.insert(way.begin(), start); // First away from the wall
    return way;
}

std::vector<Spot> findWay(const std::vector<Wall>& walls, double width, double height, Spot from, Spot to, double distance, const std::vector<Wall>& mines) {
    if (isClear(walls, from, to, distance) && isClear(mines, from, to, 0)) return {to};
    for (double d : {distance, distance * 0.65, distance * 0.4, 70.0, 20.0}) {
        if (d > distance) continue;
        auto way = find(walls, width, height, from, to, d, mines);
        if (!way.empty()) return way;
    }
    return mines.empty() ? std::vector<Spot>{} : findWay(walls, width, height, from, to, distance);
}
