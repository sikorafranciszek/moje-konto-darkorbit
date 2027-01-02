// The bot that only collects boxes, on made-up maps: which ones it takes, hiding, fleeing from players, and the repair after it was destroyed.
#include "../src/collector.h"
#include "walls_53.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
static int bad;
static void check(const std::string& what, bool ok) { printf("%s%s\n", ok ? "ok    " : "FAIL  ", what.c_str()); bad += !ok; }

class MadeUp : public Ship {
public:
    ULONGLONG time = 1000, loadedAt = 0, openAt = 0, hunterSince = 0;
    int map = 21, id = 500, company = 1, nextId = 1000, jumps = 0, attacks = 0, selections = 0, captchaClicks = 0;
    double x = 10000, y = 7000, goalX = 0, goalY = 0, hp = 1000, speed = 480;
    std::vector<int> visited;
    std::vector<Thing> boxes, others;
    std::map<std::string, int> taken;
    bool refills = true;
    std::vector<Wall> walls; // No ship gets through them, it stands there
    int field = 21;          // Where the boxes are
    double stood = 0, stoodAtOnce = 0, standsFor = 0; // Seconds without moving
    bool base = false, trade = false; // In the middle of 5-2: a click there opens its trade
    int trades = 0;
    std::mt19937 random{7};
    // Hiding
    bool hidden = false, works = true;
    int slot = '4', cloaks = 9, pressed = 0;
    // A player that hunts whoever it sees
    bool hunter = false, campsAtGate = false;
    double hunterX = 0, hunterY = 0, hits = 120; // Health a second
    bool rockets = false; // Nobody says who shoots them
    // Destroyed
    bool dead = false;
    int chosen = 1, repairs = 0, repairedAt = 0, wrongClicks = 0;
    std::vector<Wreck::Repair> ways = {{1, 0, true, 0}, {2, 500, true, 0}, {3, 2500, true, 0}};

    MadeUp() { visited.push_back(map); }
    double width() const { return map == 16 || map == 29 || map == 93 || map == 91 ? 42000 : 21000; }
    double height() const { return map == 16 || map == 29 || map == 93 || map == 91 ? 26200 : 13500; }
    bool inWall(double atX, double atY, double by) const { return std::any_of(walls.begin(), walls.end(), [&](const Wall& w) { return atX > w.left - by && atX < w.right + by && atY > w.top - by && atY < w.bottom + by; }); }
    void add(const char* look, double atX, double atY) { Thing t; t.id = -nextId++; t.kind = "Box"; t.look = look; t.x = atX; t.y = atY; t.clickRadius = 25; boxes.push_back(t); }
    void anywhere(const char* look) { double atX, atY; do { atX = 1000 + random() % (int) (width() - 2000); atY = 1000 + random() % (int) (height() - 2000); } while (inWall(atX, atY, 40)); add(look, atX, atY); }
    void fill(int bonus = 25, int sun = 8) { for (int i = 0; i < bonus; i++) anywhere("BONUS_BOX"); for (int i = 0; i < sun; i++) anywhere("SOLAR_CLASH"); }
    void go(int to) { int from = map; map = to; jumps++; visited.push_back(to); for (auto& g : starMap::gates(to)) if (g.to == from) { x = g.x; y = g.y; } goalX = goalY = 0; loadedAt = time + 2500; }
    double toGate() const { double d = 1e9; for (auto& g : starMap::gates(map)) d = std::min(d, std::hypot(g.x - x, g.y - y)); return d; }
    bool shoots() const { return hunter && map == field && !dead && !hidden && std::hypot(hunterX - x, hunterY - y) < 700 && (campsAtGate || toGate() > 300) && time >= loadedAt; } // Nobody is shot next to a gate, usually
    void pass(int ms) {
        time += ms;
        if (dead) return;
        double wasX = x, wasY = y;
        if (goalX || goalY) { double d = std::hypot(goalX - x, goalY - y), step = speed * ms / 1000; if (d <= step) { x = goalX; y = goalY; goalX = goalY = 0; } else { x += (goalX - x) / d * step; y += (goalY - y) / d * step; } }
        if (!walls.empty() && map == field && inWall(x, y, 0)) { x = wasX; y = wasY; goalX = goalY = 0; }
        if (std::hypot(x - wasX, y - wasY) < 1) { stood += ms / 1000.0; standsFor += ms / 1000.0; stoodAtOnce = std::max(stoodAtOnce, standsFor); } else standsFor = 0;
        if (hunter && map == field && !hidden) { double d = std::hypot(hunterX - x, hunterY - y); if (d > 400) { hunterX += (x - hunterX) / d * 520 * ms / 1000; hunterY += (y - hunterY) / d * 520 * ms / 1000; } }
        bool shot = shoots();
        if (shot) hidden = false;
        double loses = shot ? hits : 0;
        for (auto& o : others) if (o.attacks == id && std::hypot(o.x - x, o.y - y) < 700) loses += 15;
        hp = loses ? hp - loses * ms / 1000 : std::min(1000.0, hp + 50.0 * ms / 1000);
        if (hp <= 0) { hp = 0; dead = true; openAt = time + 5000; chosen = 1; goalX = goalY = 0; }
        for (size_t i = 0; i < boxes.size(); i++) if (boxes[i].taken && std::hypot(boxes[i].x - x, boxes[i].y - y) < 30 && boxes[i].look != "LOCKED_BOX") { std::string look = boxes[i].look; taken[look]++; boxes.erase(boxes.begin() + i); if (refills) anywhere(look.c_str()); break; }
    }
    bool read(World& w) override {
        w = {};
        w.windows["minimap"] = {true, 1000, 600, 238, 180};
        w.windows["ore_trade"] = {trade, 100, 80, 725, 240};
        if (time < loadedAt || (dead && time > openAt - 3000)) return false; // The map goes before the message comes
        w.map = map; w.width = (int) width(); w.height = (int) height();
        Thing me; me.id = id; me.kind = "Ship"; me.x = x; me.y = y; me.hp = hp; me.maxHp = 1000; me.goalX = goalX; me.goalY = goalY; me.speed = speed; me.info = {0, 0, (double) company, 5}; me.hidden = hidden;
        w.things.push_back(me);
        if (map == field) w.walls = walls;
        if (base) { Thing r; r.id = 77; r.kind = "Refinery"; r.look = "refinery_invisible_0"; r.x = 9990; r.y = 6622; w.things.push_back(r); r.id = 78; r.kind = "Station"; r.look = "station_6"; r.x = 10500; r.y = 6750; w.things.push_back(r); }
        if (map == field) for (auto& b : boxes) if (std::hypot(b.x - x, b.y - y) < 2000) { w.things.push_back(b); w.things.back().taken = false; }
        for (auto& o : others) w.things.push_back(o);
        if (hunter && map == field) { Thing h; h.id = 900; h.kind = "Ship"; h.x = hunterX; h.y = hunterY; h.clickRadius = 90; h.info = {3, 0, 3, 9}; h.attacks = shoots() && !rockets ? id : 0; w.things.push_back(h); }
        return true;
    }
    void read(Cloak& c) override { c.known = true; c.key = slot; c.left = cloaks; c.ready = cloaks > 0; }
    void read(Wreck& w) override { w = {}; if (!dead || time < openAt) return; w.open = true; w.x = 500; w.y = 200; w.repairs = ways; w.chosen = chosen; w.by = "Wróg"; for (auto& r : w.repairs) r.wait = std::max(0, r.wait - (int) ((time - openAt) / 1000)); }
    void flyTo(World&, double tx, double ty) override { if (dead) return; goalX = tx; goalY = ty; }
    Touch touch(World& w, int what) override {
        auto t = w.find(what);
        if (!t || trade || std::hypot(t->x - x, t->y - y) > 500) return FAR_AWAY; // The window of the trade is over everything
        if (base && std::hypot(t->x - 9990, t->y - 6622) < 700) { trade = true; trades++; return CLICKED; }
        if (t->kind == "Ship") { selections++; return CLICKED; }
        if (t->look == "BONUS_BOX_RED") captchaClicks++;
        for (auto& b : boxes) { b.taken = b.id == what; if (b.taken) { goalX = b.x; goalY = b.y; } }
        return CLICKED;
    }
    void key(int code) override { if (code == VK_CONTROL) attacks++; if (code == slot && !dead) { pressed++; if (works && cloaks > 0 && !hidden) { cloaks--; hidden = true; } } if (code == 'J' && !dead) for (auto& g : starMap::gates(map)) if (std::hypot(g.x - x, g.y - y) < 300) return go(g.to); }
    void clickAt(double px, double py) override {
        if (trade && std::fabs(px - 108) < 8 && std::fabs(py - 88) < 8) trade = false;
        if (!dead || time < openAt) return;
        double inX = px - 500, inY = py - 200, first = (524 - (150.0 * (ways.size() - 1) + 116)) / 2;
        for (size_t i = 0; i < ways.size(); i++) if (inX > first + 150 * i && inX < first + 150 * i + 116 && inY > 150 && inY < 300 && ways[i].affordable && time >= openAt + ways[i].wait * 1000) chosen = ways[i].kind;
        if (std::fabs(inX - 262) < 114 && std::fabs(inY - 426) < 16) { if (chosen == 0 || chosen == 3) wrongClicks++; repairs++; repairedAt = chosen; dead = false; hp = 100; hidden = false; loadedAt = time + 3000; auto& g = starMap::gates(map)[0]; if (chosen == 2) { x = g.x; y = g.y; } else { map = 1; visited.push_back(1); x = 2000; y = 2000; } }
    }
    void reconnect() override {}
    ULONGLONG now() override { return time; }
    void play(Collector& bot, double seconds) { for (ULONGLONG end = time + (ULONGLONG) (seconds * 1000); time < end && bot.finished.empty();) { bot.tick(); pass(200); } }
    int all() const { int n = 0; for (auto& t : taken) n += t.second; return n; }
};

static Thing ship(int id, const char* name, double x, double y, int company, int attacks) { Thing t; t.id = id; t.kind = "Ship"; t.name = name; t.x = x; t.y = y; t.clickRadius = 50; t.info = {0, 0, (double) company, 0}; t.attacks = attacks; return t; }
static CollectorSettings at(int map) { CollectorSettings s; s.map = map; return s; }

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    SetConsoleOutputCP(CP_UTF8);
    char t[240];
    auto looks = [](const char* look) { Thing b; b.kind = "Box"; b.look = look; return Collector::which(b); };
    check("knows the two kinds of boxes", looks("BONUS_BOX") == Collector::BONUS && looks("SOLAR_CLASH") == Collector::SUN && looks("GIANT_PUMPKIN") == Collector::OTHER);
    bool none = true; for (auto n : {"BONUS_BOX_RED", "POISON_PUSAT_BOX_BLACK", "PIRATE_BOOTY", "ASTRAL_BOOTY_BOX", "FROM_SHIP", "PROSPEROUS_CARGO", "MIRE_CRATE", "PET_ONLY_BOX", "ore_8", ""}) none = none && looks(n) == Collector::NONE;
    check("leaves those with a captcha, a key or an owner", none);
    {
        MadeUp g; g.fill(); for (int i = 0; i < 10; i++) g.anywhere("PIRATE_BOOTY"); Collector b(g, g.id, at(21)); g.play(b, 600);
        sprintf_s(t, "10 minutes on 2-5: %d bonus and %d sun boxes, it counted %d", g.taken["BONUS_BOX"], g.taken["SOLAR_CLASH"], b.collected); check(t, g.all() > 50 && g.taken["SOLAR_CLASH"] > 8 && g.taken.size() == 2 && std::abs(b.collected - g.all()) <= 2 && g.map == 21);
        check("hides once with the key of its place, and stays so", g.hidden && g.pressed == 1 && g.cloaks == 8 && b.cloaks == 8);
    }
    {
        MadeUp g; g.fill(); CollectorSettings s = at(21); s.bonus = false; s.hide = false; Collector b(g, g.id, s); g.play(b, 300);
        sprintf_s(t, "only the chosen kind: %d sun, %d bonus, no hiding when that is off", g.taken["SOLAR_CLASH"], g.taken["BONUS_BOX"]); check(t, g.taken["SOLAR_CLASH"] > 5 && !g.taken["BONUS_BOX"] && !g.pressed);
    }
    {
        MadeUp g; g.map = 29; g.x = 20000; g.y = 15000; g.visited = {29}; g.fill(); Collector b(g, g.id, at(21)); g.play(b, 400);
        check("flies to the chosen map first, and hides there", g.visited == std::vector<int>{29, 21} && g.all() > 10 && g.pressed == 1);
        MadeUp h; h.fill(); Collector c(h, h.id, at(0)); h.play(c, 100); check("without a chosen one it stays where it is", !h.jumps && h.all() > 4);
    }
    {
        MadeUp g; g.fill(); Collector b(g, g.id, at(21)); g.play(b, 20); int before = g.all();
        g.others = {ship(700, "-=[ Lordakia ]=-", g.x + 300, g.y, 0, g.id)}; double ran = 0; for (int i = 0; i < 300 && !ran; i++) { g.others[0].x = g.x + 300; g.others[0].y = g.y; g.play(b, 0.2); if (b.status.rfind("Uciekam", 0) == 0) ran = g.hp; }
        sprintf_s(t, "npcs that shoot are never shot at, it goes on down to %.0f of 1000: %d boxes, %d attacks", ran, g.all() - before, g.attacks + g.selections); check(t, !g.attacks && !g.selections && g.all() > before + 2 && ran > 400 && ran < 620);
        g.hp = 480; g.play(b, 1); check("but it goes to repair when they have beaten it: " + b.status, b.status.rfind("Uciekam", 0) == 0);
    }
    for (bool rockets : {false, true}) {
        MadeUp g; g.fill(); g.cloaks = 0; g.rockets = rockets; Collector b(g, g.id, at(21)); g.play(b, 20); g.hunter = true; g.hunterX = g.x + 900; g.hunterY = g.y; g.hits = 25; double ranAt = 0, least = 1e9;
        for (int i = 0; i < 400; i++) { g.play(b, 0.2); if (!ranAt && b.status.rfind("Uciekam", 0) == 0) ranAt = g.hp; if (ranAt) least = std::min(least, g.toGate()); if (least < 200) break; }
        sprintf_s(t, "runs to a gate as soon as a player shoots%s, with %.0f of 1000 left, and gets there", rockets ? " rockets" : "", ranAt); check(t, ranAt > 950 && least < 200 && !g.attacks);
        g.play(b, 8); bool waited = g.toGate() < 250; g.hunter = false; int before = g.all(); g.play(b, 90);
        check("waits there until it's quiet, then goes on", waited && g.all() > before && g.map == 21);
    }
    {
        MadeUp g; g.fill(); g.cloaks = 0; Collector b(g, g.id, at(21)); g.play(b, 10); g.hunter = g.campsAtGate = true; g.hunterX = g.x + 900; g.hunterY = g.y; g.hits = 20; g.play(b, 60);
        check("followed to the gate it leaves through it", g.jumps >= 1 && !g.dead); g.hunter = false; int before = g.all(); g.play(b, 200); check("and comes back later", g.map == 21 && g.all() > before);
    }
    {
        MadeUp g; g.fill(); g.cloaks = 0; g.hits = 2000; Collector b(g, g.id, at(21)); g.play(b, 20); g.hunter = true; g.hunterX = g.x + 500; g.hunterY = g.y; g.play(b, 3); g.hunter = false; bool was = g.dead; g.play(b, 20);
        check("destroyed it has the ship repaired at a gate", was && g.repairs == 1 && g.repairedAt == 2 && b.deaths == 1 && !g.wrongClicks); int before = g.all(); g.play(b, 120); check("and goes on when it's healthy: " + b.status, g.all() > before && b.finished.empty());
    }
    auto destroyed = [&](std::vector<Wreck::Repair> ways, double seconds, MadeUp& g) { g.fill(); g.ways = ways; Collector b(g, g.id, at(21)); g.play(b, 5); g.hp = 0; g.dead = true; g.openAt = g.time + 5000; g.play(b, seconds); return b.finished; };
    { MadeUp g; destroyed({{1, 0, true, 0}, {2, 500, false, 0}}, 25, g); check("at the base when the other can't be paid, and flies back", g.repairs == 1 && g.repairedAt == 1); }
    { MadeUp g; destroyed({{2, 0, true, 12}, {1, 0, true, 0}}, 12, g); bool waits = !g.repairs; MadeUp h; destroyed({{2, 0, true, 12}, {1, 0, true, 0}}, 30, h); check("waits for the gate when it has to", waits && h.repairs == 1 && h.repairedAt == 2); }
    { MadeUp g; std::string why = destroyed({{0, 0, true, 0}, {3, 2500, true, 0}}, 30, g); check("never takes another ship or the expensive repair: " + why, !g.repairs && !why.empty()); }
    {
        MadeUp g; g.fill(); Collector b(g, g.id, at(21)); for (int i = 0; i < 400 && b.finished.empty(); i++) { g.play(b, 1); if (!g.dead && g.hp > 950 && g.time > g.loadedAt + 4000) { g.hp = 0; g.dead = true; g.openAt = g.time + 5000; } }
        sprintf_s(t, "not for ever, after %d repairs: ", g.repairs); check(t + b.finished, g.repairs == 5 && !b.finished.empty());
    }
    {
        MadeUp g; g.fill(); g.slot = 0; Collector b(g, g.id, at(21)); g.play(b, 100); check("without the CPU on a bar it collects as it is", !g.hidden && g.all() > 4 && b.finished.empty());
        MadeUp h; h.fill(); h.works = false; std::vector<std::string> news; Collector c(h, h.id, at(21), [&](const std::string& n) { news.push_back(n); }); h.play(c, 200); sprintf_s(t, "where hiding doesn't work it stops trying: %d times in 200 s, %zu news", h.pressed, news.size()); check(t, h.pressed == 3 && news.size() <= 4);
        MadeUp k; k.fill(); Collector d(k, k.id, at(21)); for (int i = 0; i < 600; i++) { k.play(d, 0.2); if (i % 25 == 24) k.hidden = false; } sprintf_s(t, "uncovered again and again it uses at most one a minute: %d in 2 minutes", k.pressed); check(t, k.pressed <= 3);
    }
    {
        MadeUp g; g.refills = false; g.add("BONUS_BOX", g.x + 800, g.y); g.others = {ship(701, "other", g.x + 1100, g.y, 1, 0)}; g.others[0].goalX = g.x + 800; g.others[0].goalY = g.y; Collector b(g, g.id, at(21)); g.play(b, 6); double d = std::hypot(g.x - g.boxes[0].x, g.y - g.boxes[0].y); check("leaves a box to somebody who is there first", !g.all() && d > 200);
        MadeUp h; h.refills = false; h.add("LOCKED_BOX", h.x + 300, h.y); h.add("PUMPKIN", h.x + 1700, h.y); CollectorSettings s = at(21); s.others = true; Collector c(h, h.id, s); h.play(c, 60); check("gives up one that can't be taken and goes on", h.taken["PUMPKIN"] == 1);
    }
    { MadeUp g; g.fill(); Collector b(g, g.id, at(21)); g.play(b, 10); g.add("BONUS_BOX_RED", g.x + 200, g.y); g.play(b, 10); check("a box with a captcha stops it: " + b.finished, !b.finished.empty() && !g.captchaClicks); }
    // 5-2 has 47 walls and a base in the middle. Where exactly isn't known, so these are made up, and the real ones of 5-3.
    std::vector<Wall> walls52 = {{8600, 5200, 12400, 5900}, {8600, 7500, 12400, 8300}, {11300, 5900, 12400, 7500}, {8600, 5900, 9100, 6300}, {8600, 6950, 9100, 7500}, {9800, 6900, 11300, 7500}, {10600, 5900, 11300, 6900}};
    { std::mt19937 r{11}; while (walls52.size() < 47) { double x = 1500 + r() % 17500, y = 800 + r() % 11200, w = 300 + r() % 900, h = 300 + r() % 900; if (x > 7200 && x < 13200 && y > 3800 && y < 9400) continue; bool gate = false; for (auto& e : starMap::gates(92)) gate = gate || (std::fabs(e.x - x - w / 2) < w / 2 + 600 && std::fabs(e.y - y - h / 2) < h / 2 + 600); if (!gate) walls52.push_back({x, y, x + w, y + h}); } }
    for (int field : {92, 93}) {
        int all = 0; double stood = 0, longest = 0; std::string ended; int trades = 0;
        for (int seed = 1; seed <= 6; seed++) {
            MadeUp g; g.map = g.field = field; g.visited = {field}; g.x = field == 92 ? 15500 : 20000; g.y = field == 92 ? 10800 : 21000; g.walls = field == 92 ? walls52 : WALLS_53; g.base = field == 92; g.random.seed(seed); g.fill(field == 92 ? 30 : 90, 10); g.works = false;
            while (g.inWall(g.x, g.y, 100)) g.x += 150;
            // And some that nobody can get
            for (int i = 0; i < 6; i++) { auto& w = g.walls[i * 5]; g.add("BONUS_BOX", (w.left + w.right) / 2, (w.top + w.bottom) / 2); }
            Collector b(g, g.id, at(field)); g.play(b, 900); all += g.all(); stood += g.stood; longest = std::max(longest, g.stoodAtOnce); trades += g.trades; if (!b.finished.empty()) ended = b.finished;
        }
        sprintf_s(t, "among the walls of %s: %d boxes in 6 times 15 minutes, %.0f%% of the time it stood, at most %.0f s, %d times the trade came up%s", starMap::name(field).c_str(), all, stood / 54, longest, trades, ended.c_str()); check(t, all > 350 && stood / 54 < 6 && longest < 9 && ended.empty());
    }
    { // From 5-2 no gate leads back, so leaving means a long way around
        MadeUp g; g.map = g.field = 92; g.visited = {92}; g.x = 6000; g.y = 10000; g.fill(); g.cloaks = 0; g.hunter = g.campsAtGate = true; g.hunterX = g.x + 900; g.hunterY = g.y; g.hits = 25; Collector b(g, g.id, at(92)); double left = 0;
        for (int i = 0; i < 600 && !g.jumps && !g.dead; i++) { g.play(b, 0.2); if (!g.jumps) left = g.hp; }
        sprintf_s(t, "on 5-2 it only leaves through the gate when it has to, with %.0f of 1000 left", left); check(t, g.jumps == 1 && left < 510 && left > 200);
    }
    { MadeUp g; g.fill(); Collector b(g, g.id, at(94)); g.play(b, 30); check("a map without a way: " + b.finished, !b.finished.empty()); }
    printf(bad ? "collector: FAILED\n" : "collector: ALL PASSED\n");
    return bad != 0;
}
