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

    WorldReader reader(PILOT);
    World w;
    ULONGLONG t = GetTickCount64();
    bool found = reader.read(w);
    ULONGLONG first = GetTickCount64() - t;
    check("finds the map, not the one that was left", found && w.map == 93 && w.width == 42000 && w.height == 26200 && w.things.size() == 3);
    const Thing* me = w.find(PILOT);
    check("the ship", me && me->x == 21000 && me->hp == 250000 && me->maxHp == 371000 && me->shield == 90000 && me->speed == 480 && me->goalX == 24000 && me->name == "Pilot" && me->info.size() >= 3 && me->info[2] == 2);
    const Thing* box = w.find(5001);
    check("the ore and where to click it", box && box->look == "ore_8" && box->clickRadius == 25 && box->screenX == 640 && box->screenY == 360);
    check("the cargo", w.cargo == 1035 && w.maxCargo == 2100);
    auto o = w.windows["ore_trade"];
    check("the game's windows", w.windows.size() == 3 && o.open && o.x == 120.5 && o.y == 80 && o.width == 725 && o.height == 240 && !w.open("lost_connection") && w.open("minimap"));
    check("where the map is drawn in the minimap", w.minimap.open && w.minimap.x == 1560 && w.minimap.y == 708 && w.minimap.width == 350 && w.minimap.height == 218);
    LARGE_INTEGER f, x, y; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&x);
    for (int k = 0; k < 100; k++) found = found && reader.read(w);
    QueryPerformanceCounter(&y);
    printf("      found in %llu ms, later %.2f ms each time\n", first, (y.QuadPart - x.QuadPart) * 10.0 / f.QuadPart);
    // A jump: this map is left, another one comes
    put(*(BYTE**) (map + 0x28), 0x38, 0);
    check("nothing on a map that was left", !reader.read(w) && w.things.empty());
    put(*(BYTE**) (old + 0x28), 0x38, 1); put(*(BYTE**) (*(BYTE**) (old + 0x28) + 0x30), 0x10, tagged(ship, 1));
    Sleep(2600);
    check("then the next one", reader.read(w) && w.map == 92 && w.find(PILOT));
    memset(trade + 0x10, 0, 8); // Freed by the game
    check("a window that's gone isn't touched", reader.read(w) && !w.open("ore_trade"));
    printf(bad ? "world: FAILED\n" : "world: ALL PASSED\n");
    return bad != 0;
}
