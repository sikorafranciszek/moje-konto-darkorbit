#include "star_map.h"
#include <cmath>
#include <algorithm>

namespace starMap {

struct Map { int id; const char* name; std::vector<Gate> gates; };
static const std::vector<Map> maps = {
    {1, "1-1", {{18500, 11500, 2}}},
    {2, "1-2", {{2000, 2000, 1}, {18500, 2000, 3}, {18500, 11500, 4}}},
    {3, "1-3", {{2000, 11500, 2}, {18500, 11500, 4}, {18500, 2000, 7}}},
    {4, "1-4", {{2000, 2000, 2}, {18500, 2000, 3}, {19000, 6000, 13}, {18500, 11500, 12}}},
    {5, "2-1", {{2000, 11500, 6}}},
    {6, "2-2", {{2000, 11500, 7}, {18500, 11500, 8}, {18500, 2000, 5}}},
    {7, "2-3", {{2000, 11500, 3}, {18500, 11500, 8}, {18500, 2000, 6}}},
    {8, "2-4", {{2000, 2000, 6}, {18500, 2000, 7}, {2000, 11500, 11}, {10000, 12000, 14}}},
    {9, "3-1", {{2000, 2000, 10}}},
    {10, "3-2", {{18500, 2000, 11}, {2000, 2000, 12}, {18500, 11500, 9}}},
    {11, "3-3", {{2000, 2000, 8}, {2000, 11500, 12}, {18500, 11500, 10}}},
    {12, "3-4", {{2000, 2000, 4}, {10000, 1500, 15}, {18500, 2000, 11}, {18500, 11500, 10}}},
    {13, "4-1", {{1500, 6000, 4}, {18500, 2000, 14}, {18500, 11500, 15}, {10500, 6750, 16}}},
    {14, "4-2", {{10000, 1500, 8}, {2000, 11500, 13}, {18500, 11500, 15}, {10500, 6750, 16}}},
    {15, "4-3", {{19000, 6000, 12}, {2000, 2000, 14}, {2000, 11500, 13}, {10500, 6750, 16}}},
    {16, "4-4", {{7000, 13500, 17}, {28000, 1376, 21}, {28000, 25124, 25}, {19200, 13500, 13}, {21900, 11941, 14}, {21900, 14559, 15}}},
    {17, "1-5", {{19000, 6000, 16}, {10000, 12000, 29}, {2000, 2000, 18}, {2000, 11500, 19}}},
    {18, "1-6", {{18500, 11500, 17}, {2000, 11500, 20}}},
    {19, "1-7", {{2000, 2000, 20}, {18500, 2000, 17}}},
    {20, "1-8", {{18500, 2000, 18}, {18500, 11500, 19}}},
    {21, "2-5", {{2000, 11500, 16}, {18500, 11500, 29}, {2000, 2000, 22}, {18500, 2000, 23}}},
    {22, "2-6", {{2000, 11500, 21}, {18500, 2000, 24}}},
    {23, "2-7", {{2000, 11500, 21}, {18500, 2000, 24}}},
    {24, "2-8", {{2000, 11500, 22}, {18500, 11500, 23}}},
    {25, "3-5", {{2000, 2000, 16}, {16500, 1500, 29}, {2000, 11500, 26}, {18500, 11500, 27}}},
    {26, "3-6", {{2000, 2000, 25}, {18500, 11500, 28}}},
    {27, "3-7", {{2000, 11500, 25}, {18500, 11500, 28}}},
    {28, "3-8", {{2000, 2000, 27}, {2000, 11500, 26}}},
    {29, "4-5", {{7000, 13500, 17}, {28000, 1376, 21}, {28000, 25624, 25}, {12200, 13300, 91}, {25000, 6300, 91}, {25000, 20700, 91}}},
    {91, "5-1", {{5200, 6800, 92}, {2900, 13500, 92}, {5200, 20600, 92}}},
    {92, "5-2", {{2800, 3600, 93}, {1300, 6750, 93}, {2800, 10900, 93}}},
    {93, "5-3", {{2000, 9500, 16}, {2000, 13500, 16}, {2000, 17500, 16}}},
    {94, "5-4", {{3000, 2000, 92}, {3000, 3500, 92}, {3000, 5000, 92}}},
};

static const Map* find(int id) {
    for (auto& m : maps) if (m.id == id) return &m;
    return nullptr;
}

std::string name(int map) { auto m = find(map); return m ? m->name : std::to_string(map); }

int id(const std::string& name) {
    for (auto& m : maps) if (name == m.name) return m.id;
    return 0;
}

const std::vector<Gate>& gates(int map) {
    static const std::vector<Gate> none;
    auto m = find(map);
    return m ? m->gates : none;
}

const Gate* next(int from, double x, double y, int to, int company, const std::vector<const Gate*>& bad, double* length) {
    // The shortest way through all the gates. A place is where one comes out: the gate that leads back.
    struct Way { const Gate* gate; const Gate* first; int map; double length; bool done; };
    std::vector<Way> ways;
    auto cost = [&](int map, double x, double y, const Gate& g) {
        int owner = name(map)[0] - '0'; // 1 to 3 are the companies
        return (std::hypot(g.x - x, g.y - y) + 1500) * (owner >= 1 && owner <= 3 && owner != company ? 3 : 1);
    };
    auto reach = [&](const Gate& g, const Gate* first, int map, double length) {
        for (auto& w : ways) if (w.gate == &g) { if (length < w.length) { w.length = length; w.first = first; } return; }
        ways.push_back({&g, first, map, length, false});
    };
    for (auto& g : gates(from)) if (std::find(bad.begin(), bad.end(), &g) == bad.end()) reach(g, &g, from, cost(from, x, y, g));
    for (;;) {
        size_t best = ways.size();
        for (size_t i = 0; i < ways.size(); i++) if (!ways[i].done && (best == ways.size() || ways[i].length < ways[best].length)) best = i;
        if (best == ways.size()) return nullptr;
        ways[best].done = true;
        Way w = ways[best];
        if (w.gate->to == to) { if (length) *length = w.length; return w.first; }
        double outX = 10500, outY = 6750;
        int number = 0, which = 0; // With several gates between two maps the first leads to the first
        for (auto& g : gates(w.map)) { if (&g == w.gate) break; if (g.to == w.gate->to) which++; }
        for (auto& g : gates(w.gate->to)) if (g.to == w.map) { if (number <= which) { outX = g.x; outY = g.y; } number++; }
        for (auto& g : gates(w.gate->to)) reach(g, w.first, w.gate->to, w.length + cost(w.gate->to, outX, outY, g));
    }
}

double distance(int from, double x, double y, int to, int company) {
    double length = -1;
    if (from == to) return 0;
    next(from, x, y, to, company, {}, &length);
    return length;
}

}
