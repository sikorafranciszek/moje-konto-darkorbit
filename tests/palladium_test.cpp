// The palladium loop on made-up maps: gates, ore, a full cargo, the refinery, enemies, a broken connection. No game and no account needed.
#include "../src/palladium.h"
#include "walls_51.h"
#include "walls_53.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
static int bad;
static void check(const std::string& what, bool ok) { printf("%s%s\n", ok ? "ok    " : "FAIL  ", what.c_str()); bad += !ok; }

class MadeUp : public Ship {
public:
    ULONGLONG time = 1000;
    int map = 29, id = 500;
    double x = 20000, y = 20000, goalX = 0, goalY = 0, hp = 1000, cargo = 0, other = 0, speed = 500;
    bool trade = false, disconnected = false, loading = false, captcha = false, wrongGates = true;
    std::vector<Thing> ore, players, npcs, mines;
    int blasts = 0, unhurt = 0; // Mines that went off, and an npc that can't be hurt
    double seesMines = 1800, least = 1e9; // How near a mine the ship came
    int selected = 0, shooting = 0, killed = 0, wrongShots = 0, stops = 0;
    bool walls = true;
    int bumps = 0; // Into walls
    int nextId = 1000, keys = 0, reconnects = 0, sales = 0, jumps = 0, clicksOnPlayers = 0;
    std::vector<int> visited;
    double hitting = 0; // Health lost in a second
    double bite = 0;    // And by each npc that shoots at it and is near
    std::mt19937 random{5};
    ULONGLONG loadedAt = 0;
    // The connection is gone, but the map stays on the screen and the ship stands. The message only shows up in the memory after looking for it again.
    bool silent = false, message = true, looked = false, deadGates = false, deadButton = false;
    int looks = 0;

    MadeUp() { visited.push_back(map); }
    void fill() { ore.clear(); if (map == 93) for (int i = 0; i < 40; i++) add(); }
    void add() { Thing t; t.id = nextId++; t.kind = "Box"; t.look = "ore_8"; t.x = 13000 + random() % 18500; t.y = 18100 + random() % 7000; t.clickRadius = 25; ore.push_back(t); }
    double healthThen = 0; // When it jumped
    void go(int to) { int from = map; if (hitting) healthThen = hp; map = to; jumps++; visited.push_back(to); x = to == 91 ? 36800 : to == 93 ? 33900 : 10000; y = to == 91 ? 20600 : to == 93 ? 2500 : 7000; for (auto& g : starMap::gates(to)) if (g.to == from) { x = g.x; y = g.y; } goalX = goalY = 0; loadedAt = time + 2500; players.clear(); npcs.clear(); mines.clear(); selected = shooting = 0; hitting = 0; fill(); }
    void pass(int ms) {
        time += ms;
        if (silent) return;
        double wasX = x, wasY = y;
        if (goalX || goalY) { double d = std::hypot(goalX - x, goalY - y), step = speed * ms / 1000; if (d <= step) { x = goalX; y = goalY; goalX = goalY = 0; } else { x += (goalX - x) / d * step; y += (goalY - y) / d * step; } }
        if (map == 91 && walls) for (auto& w : WALLS_51) if (x > w.left - 10 && x < w.right + 10 && y > w.top - 10 && y < w.bottom + 10) { x = wasX; y = wasY; goalX = goalY = 0; bumps++; break; }
        for (size_t i = 0; i < npcs.size(); i++) { // They follow the ship and hit it, and it hits the one it shoots at
            Thing& n = npcs[i]; double d = std::hypot(n.x - x, n.y - y); if (n.attacks == id && d > 200) { n.x += (x - n.x) / d * 700 * ms / 1000; n.y += (y - n.y) / d * 700 * ms / 1000; }
            if (shooting == n.id && d < 700 && n.id != unhurt) { n.hp -= 9000.0 * ms / 1000; if (n.attacks != id && n.attacks) wrongShots++; if (n.hp <= 0) { killed++; selected = shooting = 0; npcs.erase(npcs.begin() + i); break; } }
        }
        if (map == 93 && walls) for (auto& w : WALLS_53) if (x > w.left - 10 && x < w.right + 10 && y > w.top - 10 && y < w.bottom + 10) { x = wasX; y = wasY; goalX = goalY = 0; bumps++; break; }
        for (size_t i = 0; i < mines.size(); i++) { double d = std::hypot(mines[i].x - x, mines[i].y - y); least = std::min(least, d); if (d < 200) { blasts++; hp -= 200; mines.erase(mines.begin() + i); break; } }
        double loses = hitting; for (auto& n : npcs) if (n.attacks == id && std::hypot(n.x - x, n.y - y) < 700) loses += bite;
        hp = loses ? std::max(0.0, hp - loses * ms / 1000) : std::min(1000.0, hp + 60.0 * ms / 1000);
        for (size_t i = 0; i < ore.size(); i++) if (ore[i].taken && std::hypot(ore[i].x - x, ore[i].y - y) < 40 && cargo + 15 <= 300) { cargo += 15; ore.erase(ore.begin() + i); add(); break; }
    }
    bool read(World& w) override {
        w = {};
        w.windows["ore_trade"] = {trade, 100, 80, 725, 240};
        w.windows["lost_connection"] = {disconnected || (silent && message && looked), 300, 300, 300, 200};
        w.windows["minimap"] = {true, 1000, 600, 238, 180};
        if (disconnected || time < loadedAt) return false;
        if (map == 91 && walls) w.walls = WALLS_51;
        w.map = map; w.width = map == 93 || map == 91 || map == 16 || map == 29 ? 42000 : 21000; w.height = w.width == 42000 ? 26200 : 13500;
        Thing me; me.id = id; me.kind = "Ship"; me.x = x; me.y = y; me.hp = hp; me.maxHp = 1000; me.goalX = goalX; me.goalY = goalY; me.speed = speed; me.info = {0, 0, 1, 5}; me.clickRadius = 70;
        w.things.push_back(me);
        for (auto& o : ore) if (std::hypot(o.x - x, o.y - y) < 2000) w.things.push_back(o);
        for (auto& m : mines) if (std::hypot(m.x - x, m.y - y) < seesMines) w.things.push_back(m);
        for (auto& p : players) w.things.push_back(p);
        for (auto& n : npcs) if (std::hypot(n.x - x, n.y - y) < 2500) { w.things.push_back(n); if (n.id != selected) w.things.back().hp = w.things.back().maxHp = 0; } // The health is known of the selected one
        w.selected = selected; w.things[0].attacks = shooting;
        if (map == 93 && walls) w.walls = WALLS_53;
        if (map == 92) { Thing r; r.id = 77; r.kind = "Station"; r.look = "refinery_1"; r.x = 15000; r.y = 6000; r.clickRadius = 90; w.things.push_back(r); }
        if (captcha) { Thing c; c.id = 88; c.kind = "Box"; c.look = "BONUS_BOX_RED"; c.x = x; c.y = y; w.things.push_back(c); }
        w.cargo = cargo + other; w.maxCargo = 300;
        return true;
    }
    void flyTo(World&, double tx, double ty) override { if (map == 91 || !mines.empty()) { int off = map == 91 ? 90 : 60; tx += (int) (random() % (off * 2)) - off; ty += (int) (random() % (off * 2)) - off; } goalX = tx; goalY = ty; } // A pixel of the minimap is that large
    Touch touch(World& w, int what) override {
        auto t = w.find(what);
        if (!t || std::hypot(t->x - x, t->y - y) > 280) return FAR_AWAY;
        for (auto& p : players) if (std::hypot(p.x - t->x, p.y - t->y) < 60) return COVERED;
        if (what == 77) trade = true;
        for (auto& n : npcs) if (n.id == what) { selected = what; return CLICKED; }
        for (auto& o : ore) { o.taken = o.id == what; if (o.taken) { goalX = o.x; goalY = o.y; } }
        return CLICKED;
    }
    void key(int code) override {
        keys++;
        if (code == VK_CONTROL) { if (shooting) stops++; shooting = shooting ? 0 : selected; return; }
        if (code != 'J' || deadGates || silent) return;
        int n = 0;
        for (auto& g : starMap::gates(map)) { n++; if (std::hypot(g.x - x, g.y - y) < 300 && !(wrongGates && map == 93 && n != 1)) return go(g.to); } // Only one of the three is for us
    }
    void clickAt(double px, double py) override {
        if (!trade) return;
        if (std::fabs(px - 705) < 30 && std::fabs(py - 255) < 20) { if (cargo > 0) sales++; cargo = 0; }
        if (std::fabs(px - 108) < 8 && std::fabs(py - 88) < 8) trade = false;
    }
    void lookAgain() override { looks++; looked = true; }
    void reconnect() override { reconnects++; if (deadButton) return; disconnected = silent = looked = false; loadedAt = time + 4000; }
    ULONGLONG now() override { return time; }
    void play(Palladium& bot, double seconds) { for (ULONGLONG end = time + (ULONGLONG) (seconds * 1000); time < end;) { if (!bot.finished.empty()) { time = end; break; } bot.tick(); pass(200); } } // The time goes on, or a test that waits would never end
};

static Thing player(int id, double x, double y, int company, int stands = 0) { Thing t; t.id = id; t.kind = "Ship"; t.x = x; t.y = y; t.clickRadius = 100; t.info = {4, (double) stands, (double) company, 5}; return t; }

static void ways() {
    int good = 0, all = 0;
    double longest = 0, worst = 0;
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    for (Spot from : {Spot{36800, 6800}, Spot{39100, 13700}, Spot{36800, 20600}, Spot{26444, 18828}, Spot{20000, 14800}}) for (Spot to : {Spot{5200, 20600}, Spot{2900, 13500}, Spot{5200, 6800}, Spot{23900, 16050}}) {
        QueryPerformanceCounter(&a);
        auto way = findWay(WALLS_51, 42000, 26200, from, to);
        QueryPerformanceCounter(&b);
        worst = std::max(worst, (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart);
        Spot at = from; bool clear = !way.empty(); double length = 0;
        for (Spot s : way) { clear = clear && isClear(WALLS_51, at, s, 15); length += std::hypot(s.x - at.x, s.y - at.y); at = s; }
        clear = clear && std::hypot(at.x - to.x, at.y - to.y) < 400;
        all++; good += clear; longest = std::max(longest, length / std::hypot(from.x - to.x, from.y - to.y));
    }
    char t[160]; sprintf_s(t, "ways through the maze on 5-1: %d of %d, at most %.2f times the straight line, found in %.1f ms", good, all, longest, worst);
    check(t, good == all && longest < 3.2);
    check("no way out of a closed box", findWay({{0, 900, 2000, 1000}, {0, 0, 100, 1000}, {1900, 0, 2000, 1000}, {0, 0, 2000, 100}}, 5000, 5000, {1000, 500}, {4000, 4000}).empty());
}

static Thing npc(int id, const char* name, double x, double y, int attacks) { Thing t; t.id = id; t.kind = "Ship"; t.name = name; t.x = x; t.y = y; t.hp = t.maxHp = 60000; t.clickRadius = 50; t.info = {0, 0, 0, 0}; t.attacks = attacks; return t; }

static Thing mine(int id, double x, double y) { Thing t; t.id = id; t.kind = "MineCommon"; t.look = "mine_5"; t.x = x; t.y = y; return t; }

static std::vector<Thing> flock(const MadeUp& g, int id) { return {npc(id, "-=[ Lordakia ]=-", g.x + 500, g.y, g.id), npc(id + 1, "-=[ Saimon ]=-", g.x - 500, g.y, g.id)}; }

// Flying to another map it leaves those that shoot alone: it's there to get somewhere, not to fight
static void passesBy() {
    Spot gate{0, 0};
    for (auto& e : starMap::gates(29)) if (e.to == 91) gate = {e.x, e.y};
    {
        MadeUp g; g.x = 20000; g.y = 16000; g.npcs = flock(g, 801); Palladium b(g, g.id, {});
        double straight = std::hypot(gate.x - g.x, gate.y - g.y) / g.speed; ULONGLONG from = g.time; bool fought = false;
        while (g.map == 29 && g.time - from < 200000) { b.tick(); fought = fought || b.target || g.selected || g.shooting; g.pass(200); }
        double took = (g.time - from) / 1000.0;
        char t[160]; sprintf_s(t, "flies past npcs that shoot: %.0f s to the gate, %.0f s without them, %d destroyed", took, straight, g.killed); check(t, g.map == 91 && !fought && !g.killed && took < straight + 6);
    }
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 21000; g.visited = {93}; g.fill(); Palladium b(g, g.id, {}); g.play(b, 5);
        g.npcs = {npc(810, "-=[ Interceptor ]=-", g.x + 500, g.y, g.id)}; g.npcs[0].hp = g.npcs[0].maxHp = 200000; g.play(b, 8); bool fought = g.shooting == 810;
        g.cargo = 300; g.play(b, 1); bool leaves = !b.target; g.npcs.push_back(npc(811, "-=[ Barracuda ]=-", g.x + 300, g.y, g.id)); bool again = false;
        for (int i = 0; i < 600 && g.map == 93; i++) { b.tick(); again = again || b.target || g.selected == 811; g.pass(200); }
        check("with a full cargo it leaves a fight and flies off to sell", fought && leaves && !again && g.map == 16);
    }
    {
        double flight = std::hypot(gate.x - 20000, gate.y - 16000) / 500; MadeUp g; g.x = 20000; g.y = 16000; g.npcs = flock(g, 820); g.bite = 1000 * 0.7 / flight / 2; Palladium b(g, g.id, {});
        bool fought = false; double least = 1000, gone = 0;
        for (int i = 0; i < 6000 && g.map != 93 && b.finished.empty(); i++) { b.tick(); fought = fought || b.target || g.shooting; least = std::min(least, g.hp); g.pass(200); if (g.map == 91) gone = g.hp; }
        char t[200]; sprintf_s(t, "beaten on its way it still goes to the gate it wants and repairs on the next map: least %.0f of 1000, leaves that with %.0f, %d jumps", least, gone, g.jumps); check(t, !fought && least > 100 && least < 500 && gone > 850 && g.visited == std::vector<int>{29, 91, 92, 93});
    }
    {
        MadeUp g; g.map = 17; g.x = 19000; g.y = 6000; g.visited = {17}; g.bite = 30; Palladium b(g, g.id, {}); int seen = -1; ULONGLONG from = g.time;
        while (g.map != 93 && g.time - from < 1500000 && b.finished.empty()) { if (g.map == 17 && seen != g.jumps && g.time > g.loadedAt + 3000) { seen = g.jumps; g.npcs = flock(g, 830 + g.jumps * 2); for (auto& n : g.npcs) n.hp = n.maxHp = 20000; } g.play(b, 0.2); }
        int back = (int) std::count(g.visited.begin(), g.visited.end(), 16);
        char t[200]; sprintf_s(t, "those that beat it back again and again are fought in the end: %d times back, %d destroyed, there after %.0f s", back, g.killed, (g.time - from) / 1000.0); check(t, g.map == 93 && back >= 1 && back <= 2 && g.killed == 2);
    }
}

static void mines() {
    {
        auto way = findWay({}, 42000, 26200, {10000, 10000}, {20000, 10000}, 260, {{14700, 9700, 15300, 10300}});
        Spot at = {10000, 10000}; bool clear = way.size() > 1; for (Spot s : way) { clear = clear && isClear({{14720, 9720, 15280, 10280}}, at, s, 0); at = s; }
        check("the way goes around a mine", clear && at.x == 20000);
    }
    int blasts = 0, collected = 0; double least = 1e9;
    for (int seed = 1; seed <= 8; seed++) { // A mine for each 7 square units of 1000, more than there'll ever be
        MadeUp g; g.map = 93; g.x = 20000; g.y = 20500; g.random.seed(seed); g.fill(); g.speed = 640;
        for (int i = 0; i < 22; i++) { Thing m = mine(5000 + i, 12000 + g.random() % 20000, 18000 + g.random() % 7500); if (std::hypot(m.x - g.x, m.y - g.y) > 600) g.mines.push_back(m); }
        Palladium b(g, g.id, {}); ULONGLONG from = g.time; while (g.cargo < 285 && g.time - from < 300000 && g.map == 93) g.play(b, 1);
        blasts += g.blasts; collected += b.collected; least = std::min(least, g.least);
    }
    char t[160]; sprintf_s(t, "among 22 mines, 8 times: %d ore collected, %d mines went off, the nearest was %.0f away", collected, blasts, least); check(t, collected > 120 && !blasts);
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 20000; g.fill(); Palladium b(g, g.id, {}); g.play(b, 10); g.hp = 1000;
        g.mines = {mine(5000, g.x, g.y)}; double ran = 0; int before = b.collected; for (int i = 0; i < 150; i++) { g.play(b, 0.2); if (b.status.rfind("Uciekam", 0) == 0) ran = g.hp; }
        check("one that goes off anyway isn't a reason to run", g.blasts == 1 && !ran && b.collected > before);
    }
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 20000; g.walls = false; g.cargo = 300; auto& gate = starMap::gates(93)[0]; g.mines = {mine(5000, gate.x + 60, gate.y + 60), mine(5001, gate.x + 350, gate.y)};
        Palladium b(g, g.id, {}); ULONGLONG from = g.time; while (!g.jumps && g.time - from < 200000) g.play(b, 1); check("one at a gate doesn't keep it from there", g.jumps == 1);
    }
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 20000; g.fill(); Palladium b(g, g.id, {}); g.play(b, 5);
        g.npcs = {npc(701, "-=[ Interceptor ]=-", g.x + 200, g.y, g.id), npc(702, "-=[ Barracuda ]=-", g.x + 500, g.y, g.id)}; g.unhurt = 701; g.play(b, 30);
        check("when one can't be hurt it shoots at another", g.killed == 1 && g.npcs.size() == 1);
    }
}

// As on 31 December 2026: the ship stood at a gate on 4-4 with a full cargo for half an hour, and the bot went on as if it was flying
static void lostSilently() {
    char t[200];
    auto until = [](MadeUp& g, Palladium& b, double seconds, auto done) { ULONGLONG from = g.time; while (!done() && g.time - from < seconds * 1000) { b.tick(); g.pass(200); } return (g.time - from) / 1000.0; };
    {
        MadeUp g; g.map = 16; g.x = 26000; g.y = 5000; g.cargo = 300; Palladium b(g, g.id, {}); g.play(b, 3); g.silent = true;
        double after = until(g, b, 300, [&] { return g.reconnects > 0; });
        sprintf_s(t, "notices a lost connection when the ship doesn't move any more, connects again after %.0f s", after); check(t, g.reconnects == 1 && after < 30);
        g.play(b, 200); check("and then sells: " + b.status, b.finished.empty() && b.trips == 1);
    }
    {
        MadeUp g; g.map = 16; g.x = 26000; g.y = 5000; g.cargo = 300; Palladium b(g, g.id, {}); g.play(b, 3); g.silent = g.deadButton = true; double after = until(g, b, 300, [&] { return !b.finished.empty(); });
        sprintf_s(t, "when the button doesn't help the game is loaded again, after %.0f s: ", after); check(t + b.finished, b.again && after < 90 && g.reconnects >= 2);
    }
    {
        MadeUp g; g.map = 16; g.x = 26000; g.y = 5000; g.cargo = 300; g.message = false; Palladium b(g, g.id, {}); g.play(b, 3); g.silent = true; double after = until(g, b, 300, [&] { return !b.finished.empty(); });
        sprintf_s(t, "also when the game says nothing, after %.0f s: ", after); check(t + b.finished, b.again && after < 90 && !g.reconnects);
    }
    {
        MadeUp g; g.map = 16; g.x = 27300; g.y = 1900; g.cargo = 300; g.deadGates = true; Palladium b(g, g.id, {}); double after = until(g, b, 600, [&] { return !b.finished.empty(); });
        sprintf_s(t, "when two gates don't answer the game is loaded again, after %.0f s: ", after); check(t + b.finished, b.again && after < 120);
        Palladium c(g, g.id, {}); c.loads = 1; after = until(g, c, 900, [&] { return !c.finished.empty(); });
        sprintf_s(t, "when that didn't help it tries all of them and stops, after %.0f s: ", after); check(t + c.finished, !c.again && after > 150 && after < 600);
    }
    {
        MadeUp g; g.map = 16; g.x = 26000; g.y = 5000; g.cargo = 300; g.message = false; Palladium b(g, g.id, {}); b.loads = 3; g.play(b, 3); g.silent = true; double after = until(g, b, 900, [&] { return !b.finished.empty(); });
        sprintf_s(t, "not for ever: "); check(t + b.finished, !b.again && !b.finished.empty() && after < 300);
    }
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetConsoleOutputCP(CP_UTF8);
    ways();
    mines();
    for (Spot from : {Spot{36800, 20600}, Spot{39100, 13700}, Spot{26444, 18828}}) {
        MadeUp g; g.map = 91; g.x = from.x; g.y = from.y; g.visited = {91}; Palladium b(g, g.id, {});
        ULONGLONG start = g.time; while (g.map == 91 && g.time - start < 400000) { b.tick(); g.pass(200); }
        char t[160]; sprintf_s(t, "flies through 5-1 from %.0f %.0f in %.0f s, %d times into a wall", from.x, from.y, (g.time - start) / 1000.0, g.bumps); check(t, g.map == 92 && g.bumps <= 1 && g.time - start < 130000);
    }
    {
        MadeUp g; Palladium b(g, g.id, {});
        g.play(b, 3 * 3600);
        std::string way; for (size_t i = 0; i < std::min<size_t>(g.visited.size(), 9); i++) way += starMap::name(g.visited[i]) + " ";
        check("from 4-5 the way is " + way, way == "4-5 5-1 5-2 5-3 4-4 1-5 4-5 5-1 5-2 ");
        char t[200]; sprintf_s(t, "three hours: %d collected, %d sales of %.0f, still working: %s", b.collected, b.trips, b.sold, b.status.c_str());
        check(t, b.finished.empty() && b.trips >= 5 && b.trips == g.sales && b.sold == b.trips * 300 && b.collected >= b.trips * 20);
        check("the window of the trade is closed again", !g.trade || g.map == 92);
    }
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 20000; g.fill(); PalladiumSettings s; s.left = 0.4; s.right = 0.6; s.top = 0.75; s.bottom = 0.9; Palladium b(g, g.id, s);
        double out = 0; for (int i = 0; i < 1200 && g.map == 93 && g.cargo < 290; i++) { b.tick(); g.pass(200); out = std::max({out, 0.4 * 42000 - g.x, g.x - 0.6 * 42000, 0.75 * 26200 - g.y, g.y - 0.9 * 26200}); }
        char t[120]; sprintf_s(t, "stays in the chosen place, at most %.0f away, %d collected", out, b.collected); check(t, out < 1700 && b.collected > 5);
    }
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 20000; g.fill(); Palladium b(g, g.id, {}); g.play(b, 20);
        g.players = {player(900, g.x + 900, g.y, 1), player(901, g.x + 500, g.y, 2, 1)}; int before = b.collected; g.cargo = 0; g.play(b, 30); g.cargo = 0; // Never full, or it flies off to sell
        check("doesn't mind its own company and allies", b.collected > before);
        g.players = {player(902, g.x + 900, g.y, 3)}; before = b.collected; g.play(b, 40); g.cargo = 0;
        check("goes on next to a player of another company who does nothing", b.collected > before && g.map == 93);
        g.players = {player(902, g.x + 900, g.y, 3)}; g.players[0].attacks = g.id; g.play(b, 6);
        check("goes on also when that one shoots, while there's health: " + b.status, b.status.rfind("Uciekam", 0) != 0 && g.map == 93);
        g.hitting = 30; before = g.jumps; double ran = 0; while (g.hp > 60 && !ran && g.jumps == before) { g.cargo = std::min(g.cargo, 100.0); g.play(b, 0.2); if (b.status.rfind("Uciekam", 0) == 0 || b.status.rfind("Lecę dalej", 0) == 0) ran = g.hp; }
        check("runs only when it's been beaten, at " + std::to_string((int) ran) + " of 1000", ran > 300 && ran < 800);
        g.players.clear(); g.hitting = 0; g.play(b, 80); before = b.collected; g.play(b, 240); check("then goes on", b.collected > before);
    }
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 20000; g.fill(); g.wrongGates = false; Palladium b(g, g.id, {}); g.play(b, 10); g.hitting = 8; int jumps = g.jumps;
        g.play(b, 125); check("under fire leaves through the gate, health then " + std::to_string((int) g.healthThen), g.jumps > jumps && g.healthThen > 60 && g.healthThen < 260);
        g.play(b, 40); check("and repairs before it goes on: " + b.status, b.finished.empty() && g.hp > 900);
    }
    {
        MadeUp g; g.map = 93; g.x = 20000; g.y = 21000; g.fill(); Palladium b(g, g.id, {}); g.play(b, 10); int before = b.collected;
        g.npcs = {npc(700, "-=[ Interceptor ]=-", g.x + 600, g.y, g.id), npc(701, "-=[ Barracuda ]=-", g.x - 700, g.y, g.id)}; g.play(b, 45);
        char t[160]; sprintf_s(t, "npcs that shoot are destroyed one after another: %d of 2, and %d ore meanwhile", b.kills, b.collected - before); check(t, b.kills == 2 && g.killed == 2 && g.map == 93 && b.collected > before && !g.stops);
        g.npcs = {npc(702, "-=[ Interceptor ]=-", g.x + 500, g.y, 0), npc(703, "-=[ Interceptor ]=-", g.x + 300, g.y + 300, 950)}; int keys = g.keys; g.play(b, 20);
        check("those that leave it alone are left alone", g.keys == keys && !g.selected);
        g.npcs = {npc(704, "-=[ Interceptor ]=-", g.x + 400, g.y, g.id)}; g.npcs[0].taken = true; g.play(b, 20);
        check("one that belongs to another player isn't touched", g.keys == keys && !g.selected);
        g.npcs = {npc(705, "-=[ Battleray ]=-", g.x + 400, g.y, g.id)}; g.play(b, 20); check("and a Battleray isn't fought", g.keys == keys);
        g.npcs = {npc(706, "-=[ Annihilator ]=-", g.x + 400, g.y, g.id)}; g.npcs[0].hp = g.npcs[0].maxHp = 400000; g.hitting = 12; g.play(b, 90);
        check("npcs that are too strong don't destroy it on its way to the gate: " + b.status, b.finished.empty() && g.hp > 100);
    }
    { // Started on 5-3 it stays there
        MadeUp g; g.map = 93; g.x = 17000; g.y = 18500; g.visited = {93}; g.fill(); g.players = {player(903, 18000, 18500, 1), player(904, 21000, 19000, 2)}; Palladium b(g, g.id, {}); ULONGLONG from = g.time; while (g.cargo < 285 && g.time - from < 600000) g.play(b, 1);
        char t[160]; sprintf_s(t, "started on 5-3 between other players it stays there until the cargo is full: %d jumps, %d ore in %.0f s, %d times into a wall", g.jumps, b.collected, (g.time - from) / 1000.0, g.bumps); check(t, !g.jumps && b.collected > 15 && g.bumps <= 1);
    }
    { MadeUp g; g.map = 93; g.fill(); Palladium b(g, g.id, {}); g.play(b, 10); g.captcha = true; g.play(b, 5); int k = g.keys; double x = g.goalX; g.play(b, 5); check("a captcha stops it: " + b.finished, !b.finished.empty() && g.keys == k && g.goalX == x); }
    { MadeUp g; g.map = 93; g.fill(); Palladium b(g, g.id, {}); g.play(b, 10); g.disconnected = true; g.play(b, 60); check("connects again once", b.finished.empty() && g.reconnects == 1); for (int i = 0; i < 12 && b.finished.empty(); i++) { g.disconnected = true; g.play(b, 20); } check("but not for ever: " + b.finished, !b.finished.empty() && g.reconnects == 5); }
    lostSilently();
    passesBy();
    { MadeUp g; g.map = 92; g.other = 300; Palladium b(g, g.id, {}); g.play(b, 200); check("full of another ore: " + b.finished, !b.finished.empty() && b.trips == 0); }
    { MadeUp g; g.map = 93; g.fill(); Palladium b(g, g.id, {}); g.play(b, 5); g.hp = 0; g.hitting = 1; g.play(b, 5); check("destroyed: " + b.finished, !b.finished.empty()); }
    { MadeUp g; g.map = 1; Palladium b(g, g.id, {}); g.play(b, 900); check("finds the way from 1-1", std::count(g.visited.begin(), g.visited.end(), 93) > 0); }
    { MadeUp g; g.map = 200; Palladium b(g, g.id, {}); g.play(b, 20); check("an unknown map: " + b.finished, !b.finished.empty()); }
    printf(bad ? "palladium: FAILED\n" : "palladium: ALL PASSED\n");
    return bad != 0;
}
