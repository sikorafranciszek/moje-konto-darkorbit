// Finds and reads a made-up game in the memory of this very program, laid out as the real one is: world_test [megabytes of other things]
#include "../src/world.h"
#include "game_memory.h"
#include <cstdio>
#include <cstdlib>
static int bad;
static void check(const char* what, bool ok) { printf("%s%s\n", ok ? "ok    " : "FAIL  ", what); bad += !ok; }

int main(int n, char** a) {
    size_t others = n > 1 ? atoi(a[1]) : 0;
    for (size_t i = 0; i < others / 64; i++) { auto p = (uint64_t*) VirtualAlloc(nullptr, 64 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); if (p) for (size_t k = 0; k < (64 << 20) / 8; k++) p[k] = k * 0x9E3779B97F4A7C15ull; }
    place = (BYTE*) VirtualAlloc(nullptr, 1 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    const int PILOT = 174000001;
    BYTE* ship = thing("Ship", PILOT, 21000, 20500, "ship_1");
    BYTE* health = object("HPTrait", 0x80); int i = 0;
    for (double v : {250000.0, 371000.0, 0.0, 0.0, 90000.0, 250000.0}) put(health, 0x30 + 8 * i++, value(v));
    put(ship, 0xC0, health);
    BYTE* move = object("MoveTrait", 0x80); put(move, 0x50, value(480)); put(move, 0x68, point(24000, 22100)); put(ship, 0xF0, move);
    BYTE* label = object("MapObjectInfoTrait", 0x80); i = 0;
    for (double v : {7.0, 0.0}) put(label, 0x28 + 8 * i++, value(v));
    BYTE* name = object("BindableString", 0x40); put(name, 0x28, text("Pilot")); put(label, 0x40, name); put(label, 0x48, value(2)); put(label, 0x50, value(21)); put(ship, 0x100, label);
    BYTE* ore = thing("Box", 5001, 24000, 22100, "box_ore_8");
    std::vector<BYTE*> things = {ship, ore, thing("Station", 77, 5000, 5000, "refinery_1")};
    BYTE* map = object("Map", 0x100);
    put(map, 0x28, list("Vector.<MapObject>", things)); put(map, 0x4C, 42000); put(map, 0x50, 26200); put(map, 0x54, 93);
    BYTE* old = object("Map", 0x100); // One that was left
    put(old, 0x28, list("Vector.<MapObject>", {})); put(old, 0x4C, 21000); put(old, 0x50, 13500); put(old, 0x54, 92);
    BYTE *minimap = window(1530, 661, 238, 180, true), *mapPart = object("MiniMap", 0xC0);
    put(mapPart, 0xA8, 350); put(mapPart, 0xAC, 218);
    put(minimap, 72, shown(minimap, 1530, 661, {shown(nullptr, 0, 0), shown(object("MovieClip", 0x40), 0, 0, {shown(object("backgroundWithBottomControls", 0x40), 0, 0), shown(object("Sprite", 0x40), 6, 25), shown(mapPart, 30, 20, {shown(object("LayeredSprite", 0x40), 0, 27), shown(object("TextField", 0x40), 0, 9)})})}));
    BYTE *trade = window(120.5, 80, 725, 240, true), *table = make(64 * 16), *key = text("ore_trade");
    put(table, 5 * 16, tagged(text("minimap"), 2)); put(table, 5 * 16 + 8, tagged(minimap, 1));
    put(table, 9 * 16, tagged(key, 2)); put(table, 9 * 16 + 8, tagged(trade, 1));
    put(table, 30 * 16, tagged(text("lost_connection"), 2)); put(table, 30 * 16 + 8, tagged(window(300, 300, 300, 200, false), 1));
    BYTE* hero = object("Hero$", 0x1C0); put(hero, 0x30, PILOT); put(hero, 0x150, value(1035)); put(hero, 0x158, value(2100)); put(hero, 0x188, 42156122.0); put(hero, 0x190, 640707.0); put(hero, 0x1A0, 67795001.0); put(hero, 0x1A8, 72185.0);

    BYTE* hidden = object("BindableBoolean", 0x30); put(hidden, 0x20, 1); put(ship, 0xA8, hidden);
    // The items: 9 uses of the cloaking CPU, which is the fourth on the second bar
    auto item = [](const char* id, double left, int ready) { BYTE* o = object("CategoryBarItemVO", 0x90); put(o, 64, text(id)); put(o, 40, ready); put(o, 48, 1); put(o, 128, left); return o; };
    auto bar = [&](const char* only, int at) { std::vector<BYTE*> slots; for (int i = 1; i <= 10; i++) { BYTE* s = object("SlotVO", 0x40); put(s, 32, i); if (i == at) put(s, 40, item(only, 9, 1)); slots.push_back(s); } BYTE* b = object("SlotBarVO", 0x50); put(b, 64, list("Vector.<SlotVO>", slots)); return b; };
    BYTE *cpus = object("CategoryVO", 0x40), *categories = object("CategoryBarVO", 0x50), *proxy = object("ItemsControlMenuProxy", 0x80);
    put(cpus, 32, text("cpus")); put(cpus, 40, list("Vector.<CategoryBarItemVO>", {item("equipment_extra_cpu_aim", 1050, 1), item("equipment_extra_cpu_cl04k", 9, 1)})); put(categories, 56, list("Vector.<CategoryVO>", {cpus}));
    put(proxy, 88, categories); put(proxy, 96, bar("ammunition_laser_lcb-10", 4)); put(proxy, 104, bar("equipment_extra_cpu_cl04k", 4));
    BYTE* parts = make(0x40); put(parts, 0, tagged(text("ItemsControlMenuProxy"), 2)); put(parts, 8, tagged(proxy, 1));
    // The repair screen with three ways, the one at the gate not yet ready
    BYTE *screen = object("Killscreen", 0x90), *numbers = object("Array", 0x40), *atoms = make(0x40), *wreckPlace = make(0x60), *wreckWindow = object("KillScreenWindow", 0x60); std::vector<BYTE*> options;
    for (int i = 0; i < 14; i++) { BYTE* o = object("KillscreenOptionVO", 0x60); put(o, 0x28, i == 2 ? 500 : 0); put(o, 0x2C, 1); put(o, 0x30, i == 2 ? 7 : 0); options.push_back(o); }
    for (int i = 0; i < 3; i++) put(atoms, 0x10 + i * 8, (uint64_t) (i + 1) << 3 | 6);
    put(numbers, 0x20, atoms); put(numbers, 0x28, 3); put(wreckPlace, 88, 697 * 20); put(wreckPlace, 92, 270 * 20); put(wreckWindow, 72, wreckPlace);
    put(screen, 0x20, 1); put(screen, 0x28, 1); put(screen, 0x30, wreckWindow); put(screen, 0x58, numbers); put(screen, 0x60, list("Vector.<KillscreenOptionVO>", options)); put(screen, 0x68, text("Somebody"));
    BYTE* closure = make(0x40); for (int i = 0; i < 5; i++) put(closure, i * 4, i); put(closure, 24, screen); put(closure, 32, object("Dictionary", 0x40));

    WorldReader reader(PILOT);
    World w;
    ULONGLONG t = GetTickCount64();
    bool found = reader.read(w);
    ULONGLONG first = GetTickCount64() - t;
    check("finds the map, not the one that was left", found && w.map == 93 && w.width == 42000 && w.height == 26200 && w.things.size() == 3);
    const Thing* me = w.find(PILOT);
    check("the ship", me && me->x == 21000 && me->hp == 250000 && me->maxHp == 371000 && me->shield == 90000 && me->speed == 480 && me->goalX == 24000 && me->name == "Pilot" && me->info.size() >= 3 && me->info[2] == 2);
    const Thing* box = w.find(5001);
    check("that the ship is invisible", me && me->hidden && !w.find(5001)->hidden);
    Cloak cloak; reader.read(cloak);
    check("the cloaking CPU and its key", cloak.known && cloak.left == 9 && cloak.ready && cloak.key == VK_F4);
    Wreck wreck; reader.read(wreck);
    check("the repair screen", wreck.open && wreck.x == 697 && wreck.y == 270 && wreck.chosen == 1 && wreck.by == "Somebody" && wreck.repairs.size() == 3 && wreck.repairs[1].kind == Wreck::GATE && wreck.repairs[1].cost == 500 && wreck.repairs[1].affordable && wreck.repairs[1].wait == 7 && !wreck.repairs[0].cost);
    put(screen, 0x28, 0); reader.read(wreck); check("and that it's closed", !wreck.open);
    check("the ore and where to click it", box && box->look == "ore_8" && box->clickRadius == 25 && box->screenX == 640 && box->screenY == 360);
    check("the cargo", w.cargo == 1035 && w.maxCargo == 2100);
    auto o = w.windows["ore_trade"];
    check("the game's windows", w.windows.size() == 3 && o.open && o.x == 120.5 && o.y == 80 && o.width == 725 && o.height == 240 && !w.open("lost_connection") && w.open("minimap"));
    check("where the map is drawn in the minimap", w.minimap.open && w.minimap.x == 1560 && w.minimap.y == 708 && w.minimap.width == 350 && w.minimap.height == 218);
    LARGE_INTEGER f, x, y; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&x);
    for (int k = 0; k < 100; k++) found = found && reader.read(w);
    QueryPerformanceCounter(&y);
    printf("      found in %llu ms, later %.2f ms each time\n", first, (y.QuadPart - x.QuadPart) * 10.0 / f.QuadPart);
    // The game only makes some windows when it shows them for the first time
    BYTE* captcha = window(400, 300, 300, 200, true);
    put(table, 41 * 16, tagged(text("captcha"), 2)); put(table, 41 * 16 + 8, tagged(captcha, 1));
    Sleep(2100);
    check("a window that was made later", reader.read(w) && w.open("captcha") && w.windows.size() == 4);
    // With many of them the table moves
    BYTE* larger = make(128 * 16); BYTE* logout = window(500, 300, 200, 200, true);
    memcpy(larger + 20 * 16, table, 64 * 16); put(larger, 100 * 16, tagged(text("logout"), 2)); put(larger, 100 * 16 + 8, tagged(logout, 1));
    memset(table, 0, 64 * 16);
    reader.lookAgain();
    Sleep(3000);
    check("and one in a table that was moved", reader.read(w) && w.open("logout") && w.open("captcha") && w.windows.size() == 5);
    // A jump: this map is left, another one comes
    put(*(BYTE**) (map + 0x28), 0x38, 0);
    check("nothing on a map that was left", !reader.read(w) && w.things.empty());
    put(*(BYTE**) (old + 0x28), 0x38, 1); put(*(BYTE**) (*(BYTE**) (old + 0x28) + 0x30), 0x10, tagged(ship, 1));
    Sleep(2600);
    check("then the next one", reader.read(w) && w.map == 92 && w.find(PILOT));
    memset(trade + 0x10, 0, 8); // Freed by the game
    check("a window that's gone isn't touched", reader.read(w) && !w.open("ore_trade"));
    // The game is closed and stays in the memory, then it's started again
    put(trade, 0x10, *(uint64_t*) (captcha + 0x10));
    {
        WorldReader before(PILOT);
        check("(what's left could be read)", before.read(w) && w.map == 92 && w.open("captcha") && w.cargo == 1035);
        rememberClosedGame(PILOT);
        WorldReader next(PILOT);
        check("a closed game isn't taken for the new one", !next.read(w) && w.windows.empty() && w.things.empty());
        BYTE* now = object("Map", 0x100);
        put(now, 0x28, list("Vector.<MapObject>", {thing("Ship", PILOT, 700, 800, "ship_1")})); put(now, 0x4C, 42000); put(now, 0x50, 26200); put(now, 0x54, 16);
        make(8192); // The tables aren't side by side
        BYTE *shop = window(10, 20, 725, 240, false), *names = make(64 * 16);
        put(names, 9 * 16, tagged(text("ore_trade"), 2)); put(names, 9 * 16 + 8, tagged(shop, 1));
        BYTE* pilot = object("Hero$", 0x1C0); put(pilot, 0x30, PILOT); put(pilot, 0x150, value(2100)); put(pilot, 0x158, value(2100)); put(pilot, 0x188, 5.0); put(pilot, 0x190, 6.0); put(pilot, 0x1A0, 7.0); put(pilot, 0x1A8, 8.0);
        WorldReader fresh(PILOT);
        bool there = fresh.read(w);
        me = w.find(PILOT);
        if (w.windows.size() != 1 || w.cargo != 2100) printf("      %zu windows, cargo %.0f\n", w.windows.size(), w.cargo);
        check("and the new one is found", there && w.map == 16 && me && me->x == 700 && w.cargo == 2100 && w.windows.size() == 1 && !w.open("captcha"));
        put(*(BYTE**) (old + 0x28), 0x38, 1); put(old, 0x54, 91);
        WorldReader reused(PILOT); put(now, 0x4C, 0);
        check("something new in the same place counts", reused.read(w) && w.map == 91);
    }
    printf(bad ? "world: FAILED\n" : "world: ALL PASSED\n");
    return bad != 0;
}
