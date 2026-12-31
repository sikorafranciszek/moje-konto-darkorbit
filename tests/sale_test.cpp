// The whole sale on 5-2 in a made-up game: its memory is laid out as the real one's, and a window that's never shown takes the clicks of the bot.
// The places of the refinery, the station, the gates and the healing pod are those of the real map. How exactly the refinery takes clicks isn't
// known, so there are several games that differ in that. sale_test runs all at once, sale_test <name> [film] only one.
#include "../src/palladium.h"
#include "../src/pilot.h"
#include "game_memory.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
static int bad;
static void check(const std::string& what, bool ok) { printf("%s%s\n", ok ? "ok    " : "FAIL  ", what.c_str()); bad += !ok; }

struct Kind {
    const char *name, *what;
    double palladium, other;
    bool tells;          // Whether the refinery says where it takes clicks
    double offX, offY;   // Where that is, away from where it's expected
    int radius, stack;   // Sold with one click, 0 all
    int delay, deaf;     // Milliseconds until the window opens, and clicks on the refinery that do nothing
};
static const Kind KINDS[] = {
    {"usual", "the refinery says where to click", 3000, 0, true, 0, 0, 70, 0, 600, 0},
    {"silent", "it says nothing, as seen from afar", 3000, 0, false, 0, 0, 70, 0, 600, 0},
    {"beside", "it says nothing and is drawn 95 pixels higher", 3000, 0, false, 20, -95, 50, 0, 600, 0},
    {"higher", "it says so, but is drawn 150 pixels higher", 3000, 0, true, 0, -150, 50, 0, 600, 0},
    {"stacks", "one click sells 15", 150, 0, true, 0, 0, 70, 15, 600, 0},
    {"mixed", "other ore in the cargo, and 7 palladium that can't be sold", 2107, 893, true, 0, 0, 70, 0, 600, 0},
    {"left", "it says nothing and is drawn to the left and higher", 3000, 0, false, -85, -100, 45, 0, 600, 0},
    {"slow", "the window opens after 3 seconds, the first click does nothing", 3000, 0, true, 0, 0, 70, 0, 3000, 1},
};

static const int PILOT = 174000001, W = 1920, H = 1009;
static const Kind* kindOf;
static HWND flash;
static BYTE *ship, *shipAt, *goalAt, *refineryHit, *stationHit, *base, *field, *hero, *tradeInfo, *lostInfo;
static double x = 17625, y = 10769, goalX = 0, goalY = 0, palladium, other, speed = 1700;
static std::atomic<int> mapNow{92};
static int refineryClicks = 0, saleClicks = 0, strayClicks = 0, otherOre = 0, flights = 0, tradeOpened = 0;
static bool trade = false;
static ULONGLONG opensAt = 0;
static const double TRADE_X = 597.5, TRADE_Y = 180, MINI_X = 1560, MINI_Y = 747, MINI_W = 350, MINI_H = 218;
struct Spot2 { double x, y; };
static const Spot2 REFINERY = {9990, 6622}, STATION = {10500, 6750};
static const Spot2 GATES[] = {{2800, 3600}, {1300, 6750}, {2800, 10900}};

static Spot2 onScreen(Spot2 o) { double dx = o.x - x, dy = o.y - y, down = dy / std::max(0.2, 1.41 - 0.00024 * dy); return {W / 2 + dx * (1 + 0.00024 * down) / 1.05, H / 2 + down + 15}; }
static void setCargo() { put(*(BYTE**) (hero + 0x150), 0x38, palladium + other); }
static void setGoal(double gx, double gy) { goalX = gx; goalY = gy; put(goalAt, 0x20, gx); put(goalAt, 0x28, gy); flights++; }
static void showTrade(bool on) { trade = on; put(tradeInfo, 32, (int) on); tradeOpened += on; }

static void clicked(Spot2 p) {
    if (trade && p.x >= TRADE_X && p.x <= TRADE_X + 725 && p.y >= TRADE_Y && p.y <= TRADE_Y + 240) {
        double rx = p.x - TRADE_X, ry = p.y - TRADE_Y;
        if (rx < 18 && ry < 18) return showTrade(false);
        int ore = (int) std::lround((rx - 45) / 80);
        if (std::fabs(rx - 45 - ore * 80) > 28 || std::fabs(ry - 175) > 14) { strayClicks++; return; }
        if (ore != 7) { otherOre++; return; }
        saleClicks++;
        double most = std::floor(palladium / 15) * 15;
        palladium -= kindOf->stack ? std::min<double>(kindOf->stack, most) : most;
        return setCargo();
    }
    if (p.x >= MINI_X && p.y >= MINI_Y && p.x < MINI_X + MINI_W && p.y < MINI_Y + MINI_H) return setGoal((p.x - MINI_X) / MINI_W * 21000, (p.y - MINI_Y) / MINI_H * 13100);
    Spot2 r = onScreen(REFINERY);
    if (mapNow == 92 && std::hypot(p.x - r.x - kindOf->offX, p.y - r.y - kindOf->offY) < kindOf->radius) {
        if (++refineryClicks > kindOf->deaf && std::hypot(x - REFINERY.x, y - REFINERY.y) < 500 && !trade && !opensAt) opensAt = GetTickCount64() + kindOf->delay;
        return;
    }
    Spot2 s = onScreen(STATION);
    if (mapNow == 92 && std::hypot(p.x - s.x, p.y - s.y) < 60) return; // Takes the click, and has nothing to say
    double down = p.y - H / 2 - 15;
    setGoal(x + (p.x - W / 2) * 1.05, y + down * 1.41);
}

static LRESULT CALLBACK game(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    Spot2 p = {(double) (short) LOWORD(lp), (double) (short) HIWORD(lp)};
    if (m == WM_MOUSEMOVE) { // Then the game works out where everything is on the screen
        Spot2 r = onScreen(REFINERY), s = onScreen(STATION);
        put(refineryHit, 0x20, r.x + kindOf->offX); put(refineryHit, 0x28, r.y + kindOf->offY);
        put(stationHit, 0x20, s.x); put(stationHit, 0x28, s.y);
    }
    if (m == WM_LBUTTONDOWN) clicked(p);
    if (m == WM_KEYDOWN && wp == 'J' && mapNow == 92)
        for (auto& g : GATES) if (std::hypot(g.x - x, g.y - y) < 300) { put(*(BYTE**) (base + 0x28), 0x38, 0); put(*(BYTE**) (field + 0x28), 0x38, 2); x = 33900; y = 2500; put(shipAt, 0x20, x); put(shipAt, 0x28, y); setGoal(0, 0); mapNow = 93; showTrade(false); break; }
    if (m == WM_TIMER) {
        const double step = speed * 0.02;
        if (goalX || goalY) { double d = std::hypot(goalX - x, goalY - y); if (d <= step) { x = goalX; y = goalY; setGoal(0, 0); } else { x += (goalX - x) / d * step; y += (goalY - y) / d * step; } put(shipAt, 0x20, x); put(shipAt, 0x28, y); }
        if (opensAt && GetTickCount64() >= opensAt) { opensAt = 0; showTrade(true); }
        if (trade && std::hypot(x - REFINERY.x, y - REFINERY.y) > 700) showTrade(false);
    }
    return DefWindowProcW(w, m, wp, lp);
}

static BYTE* silent(BYTE* thing) { put(*(BYTE**) (thing + 0x30), 0x38, 1); return thing; } // Only how it's drawn, no place for clicks
static BYTE* hitOf(BYTE* thing, int radius) { BYTE* items = *(BYTE**) (*(BYTE**) (thing + 0x30) + 0x30); BYTE* hit = (BYTE*) (*(uint64_t*) (items + 0x18) & ~7ull); put(hit, 0x28, radius); return *(BYTE**) (hit + 0x78); }

static void makeGame() {
    place = (BYTE*) VirtualAlloc(nullptr, 1 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    palladium = kindOf->palladium; other = kindOf->other;
    ship = thing("Ship", PILOT, x, y, "ship_1"); shipAt = *(BYTE**) (ship + 0x40);
    BYTE* health = object("HPTrait", 0x80); int i = 0;
    for (double v : {494508.0, 494508.0, 0.0, 0.0, 250000.0, 250000.0}) put(health, 0x30 + 8 * i++, value(v));
    put(ship, 0xC0, health);
    BYTE* move = object("MoveTrait", 0x80); goalAt = point(0, 0); put(move, 0x50, value(speed)); put(move, 0x68, goalAt); put(ship, 0xF0, move);
    BYTE* label = object("MapObjectInfoTrait", 0x80); i = 0; BYTE* name = object("BindableString", 0x40); put(name, 0x28, text("Pilot testowy"));
    for (double v : {0.0, -1.0}) put(label, 0x28 + 8 * i++, value(v)); put(label, 0x40, name); put(label, 0x48, value(3)); put(label, 0x50, value(21)); put(ship, 0x100, label);
    BYTE *refinery = thing("Refinery", 9001, REFINERY.x, REFINERY.y, "refinery_invisible_0"), *station = thing("Station", 9002, STATION.x, STATION.y, "station_6");
    refineryHit = hitOf(refinery, kindOf->radius); stationHit = hitOf(station, 60);
    if (!kindOf->tells) { silent(refinery); silent(station); }
    std::vector<BYTE*> things = {ship, refinery, station, silent(thing("HealingPod", 9003, 9875, 4854, "pod_heal")), thing("Box", 9004, 9737, 4780, "box_AURUS_BOX")};
    int id = 9010; for (auto& g : GATES) things.push_back(silent(thing("Portal", id++, g.x, g.y, "52")));
    things.push_back(silent(thing("Portal", id++, 18200, 3600, "52")));
    base = object("Map", 0x100); put(base, 0x28, list("Vector.<MapObject>", things)); put(base, 0x4C, 21000); put(base, 0x50, 13100); put(base, 0x54, 92);
    field = object("Map", 0x100); put(field, 0x28, list("Vector.<MapObject>", {ship, thing("Box", 9100, 20000, 20000, "box_ore_8")})); put(field, 0x4C, 42000); put(field, 0x50, 26200); put(field, 0x54, 93);
    put(*(BYTE**) (field + 0x28), 0x38, 0);
    BYTE *minimap = window(1530, 700, 238, 180, true), *part = object("MiniMap", 0xC0); put(part, 0xA8, (int) MINI_W); put(part, 0xAC, (int) MINI_H);
    put(minimap, 72, shown(minimap, 1530, 700, {shown(object("MovieClip", 0x40), 0, 0, {shown(part, 30, 20, {shown(object("LayeredSprite", 0x40), 0, 27)})})}));
    BYTE *tradeWindow = window(TRADE_X, TRADE_Y, 725, 240, false), *lost = window(300, 300, 300, 200, false), *table = make(64 * 16);
    tradeInfo = *(BYTE**) (tradeWindow + 496);
    put(table, 5 * 16, tagged(text("minimap"), 2)); put(table, 5 * 16 + 8, tagged(minimap, 1)); put(table, 9 * 16, tagged(text("ore_trade"), 2)); put(table, 9 * 16 + 8, tagged(tradeWindow, 1)); put(table, 30 * 16, tagged(text("lost_connection"), 2)); put(table, 30 * 16 + 8, tagged(lost, 1));
    hero = object("Hero$", 0x1C0); put(hero, 0x30, PILOT); put(hero, 0x150, value(palladium + other)); put(hero, 0x158, value(palladium + other)); put(hero, 0x188, 42156122.0); put(hero, 0x190, 640707.0); put(hero, 0x1A0, 67795001.0); put(hero, 0x1A8, 72185.0);
}

static int one(const char* film) {
    makeGame();
    WNDCLASSW c{}; c.lpfnWndProc = game; c.lpszClassName = L"MadeUpGame"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c);
    flash = CreateWindowExW(0, L"MadeUpGame", L"", WS_POPUP, 0, 0, W, H, nullptr, nullptr, c.hInstance, nullptr);
    SetTimer(flash, 1, 20, nullptr);
    DWORD thread = GetCurrentThreadId();
    std::string finished, status; int trips = 0; double sold = 0; ULONGLONG start = GetTickCount64();
    printf("--- %s: %s\n", kindOf->name, kindOf->what);
    std::thread bot([&] {
        SharedReader reader(PILOT); Pilot pilot(flash, PILOT, reader); PalladiumSettings s;
        auto time = [&] { return (GetTickCount64() - start) / 1000.0; };
        Palladium b(pilot, PILOT, s, [&](const std::string& line) { printf("      %5.1f s  %s\n", time(), line.c_str()); });
        FILE* f = film ? fopen(film, "wb") : nullptr; double after = 0;
        while (time() < 75 && b.finished.empty()) {
            b.tick();
            if (f) if (auto me = b.world.find(PILOT)) { fprintf(f, "{\"time\":%.1f,\"map\":%d,\"x\":%.0f,\"y\":%.0f,\"gx\":%.0f,\"gy\":%.0f,\"cargo\":%.0f,\"sold\":%.0f,\"trade\":%d,\"status\":\"%s\",\"way\":[", time(), b.world.map, me->x, me->y, me->goalX, me->goalY, b.world.cargo, b.sold, (int) b.world.open("ore_trade"), b.status.c_str()); for (size_t i = 0; i < b.way.size(); i++) fprintf(f, "%s[%.0f,%.0f]", i ? "," : "", b.way[i].x, b.way[i].y); fprintf(f, "]}\n"); }
            if (mapNow == 93 && b.world.map == 93) { if (!after) after = time(); if (time() - after > 2) break; }
            Sleep(150);
        }
        if (f) fclose(f);
        finished = b.finished; status = b.status; trips = b.trips; sold = b.sold;
        printf("      after %.1f s: map %d, cargo %.0f, %d clicks on the refinery, %d on the palladium, %d on nothing in the trade\n", time(), (int) mapNow, palladium + other, refineryClicks, saleClicks, strayClicks);
        PostThreadMessageW(thread, WM_QUIT, 0, 0);
    });
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    bot.join();
    double left = kindOf->palladium - std::floor(kindOf->palladium / 15) * 15;
    check("everything that can be sold is sold: " + (finished.empty() ? status : finished), palladium == left && sold == kindOf->palladium - left && trips == 1);
    check("the window is closed and it flies back to 5-3", !trade && mapNow == 93 && finished.empty());
    check("no other ore was sold", !otherOre && !strayClicks);
    return bad != 0;
}

int main(int n, char** a) {
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (n > 1) { for (auto& k : KINDS) if (!strcmp(k.name, a[1])) { kindOf = &k; return one(n > 2 ? a[2] : nullptr); } return 2; }
    // Each game in a program of its own
    char self[MAX_PATH]; GetModuleFileNameA(nullptr, self, MAX_PATH);
    std::vector<FILE*> all; for (auto& k : KINDS) all.push_back(_popen(("\"" + std::string(self) + "\" " + k.name).c_str(), "r"));
    for (auto f : all) { char line[600]; while (fgets(line, sizeof line, f)) fputs(line, stdout); bad += _pclose(f) != 0; }
    printf(bad ? "sale: %d games FAILED\n" : "sale: ALL PASSED\n", bad);
    return bad != 0;
}
