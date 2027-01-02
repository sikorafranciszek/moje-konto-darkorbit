// The clicks for flying in a crowd: other players stand all around, and two quick clicks on one of them would start an attack. A made-up game, laid out
// in memory like the real one, takes the real clicks. As there, it only works out where things are drawn when the mouse moves.
#include "../src/pilot.h"
#include "game_memory.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <random>
#include <thread>
static const int PILOT = 174000003, W = 1920, H = 976, PLAYERS = 9;
static HWND flash;
static BYTE *shipAt, *goalAt, *hits[PLAYERS];
static double x = 10000, y = 6000, goalX = 0, goalY = 0, px[PLAYERS], py[PLAYERS];
static std::atomic<int> ticks{0}, clicks{0}, onPlayers{0}, onMinimap{0};
static double nearest = 1e9;
static POINT at(double ox, double oy) { double dx = ox - x, dy = oy - y, down = dy / std::max(0.2, 1.41 - 0.00024 * dy), s = H / 1009.0; return {(LONG) (W / 2 + dx * (1 + 0.00024 * down) / 1.05 * s + 12), (LONG) (H / 2 + (down + 15) * s - 9)}; } // Not exactly where the pilot thinks
static LRESULT CALLBACK game(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    double mx = (short) LOWORD(lp), my = (short) HIWORD(lp);
    if (m == WM_MOUSEMOVE) for (int i = 0; i < PLAYERS; i++) { POINT p = at(px[i], py[i]); put(hits[i], 0x20, (double) p.x); put(hits[i], 0x28, (double) p.y); }
    if (m == WM_LBUTTONDOWN) {
        clicks++;
        if (mx >= 1573 && my >= 749) { onMinimap++; goalX = (mx - 1573) / 238 * 21000; goalY = (my - 749) / 148 * 13100; }
        else { for (int i = 0; i < PLAYERS; i++) { POINT p = at(px[i], py[i]); double d = std::hypot(p.x - mx, p.y - my); nearest = std::min(nearest, d); if (d < 70) onPlayers++; } goalX = x + (mx - W / 2) * 1.08; goalY = y + (my - H / 2 - 15) * 1.45; }
        put(goalAt, 0x20, goalX); put(goalAt, 0x28, goalY);
    }
    if (m == WM_TIMER) ticks++;
    if (m == WM_TIMER && (goalX || goalY)) { double d = std::hypot(goalX - x, goalY - y); if (d < 9) goalX = goalY = 0; else { x += (goalX - x) / d * 9; y += (goalY - y) / d * 9; } put(shipAt, 0x20, x); put(shipAt, 0x28, y); }
    return DefWindowProcW(w, m, wp, lp);
}
int main() {
    SetConsoleOutputCP(CP_UTF8); place = (BYTE*) VirtualAlloc(nullptr, 1 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    BYTE* ship = thing("Ship", PILOT, x, y, "ship_1"); shipAt = *(BYTE**) (ship + 0x40); BYTE* move = object("MoveTrait", 0x80); goalAt = point(0, 0); put(move, 0x50, value(450)); put(move, 0x68, goalAt); put(ship, 0xF0, move);
    std::vector<BYTE*> things = {ship}; std::mt19937 random{3};
    for (int i = 0; i < PLAYERS; i++) { // Around the circle that the ship flies, some inside of it
        double a = i * 6.283 / PLAYERS, r = i % 3 == 0 ? 300 : i % 3 == 1 ? 560 : 800; px[i] = 10600 + std::cos(a) * r; py[i] = 6000 + std::sin(a) * r;
        BYTE* p = thing("Ship", 500 + i, px[i], py[i], "ship_1"); BYTE* items = *(BYTE**) (*(BYTE**) (p + 0x30) + 0x30); BYTE* hit = (BYTE*) (*(uint64_t*) (items + 0x18) & ~7ull); put(hit, 0x28, 70); hits[i] = *(BYTE**) (hit + 0x78);
        BYTE* label = object("MapObjectInfoTrait", 0x80); int k = 0; for (double v : {4.0, 0.0}) put(label, 0x28 + 8 * k++, value(v)); BYTE* name = object("BindableString", 0x40); put(name, 0x28, text("Ktos")); put(label, 0x40, name); put(label, 0x48, value(1)); put(label, 0x50, value(5)); put(p, 0x100, label);
        things.push_back(p);
    }
    BYTE* map = object("Map", 0x100); put(map, 0x28, list("Vector.<MapObject>", things)); put(map, 0x4C, 21000); put(map, 0x50, 13100); put(map, 0x54, 8);
    BYTE *minimap = window(1573, 722, 238, 180, true), *mini = object("MiniMap", 0xC0), *trade = window(597, 368, 725, 240, false), *names = make(64 * 16); put(mini, 0xA8, 238); put(mini, 0xAC, 148); put(minimap, 72, shown(minimap, 1573, 722, {shown(object("MovieClip", 0x40), 0, 0, {shown(mini, 0, 0, {shown(object("LayeredSprite", 0x40), 0, 27)})})}));
    put(names, 5 * 16, tagged(text("minimap"), 2)); put(names, 5 * 16 + 8, tagged(minimap, 1)); put(names, 9 * 16, tagged(text("ore_trade"), 2)); put(names, 9 * 16 + 8, tagged(trade, 1));
    WNDCLASSW c{}; c.lpfnWndProc = game; c.lpszClassName = L"MadeUpCrowd"; c.hInstance = GetModuleHandleW(nullptr); RegisterClassW(&c);
    flash = CreateWindowExW(0, L"MadeUpCrowd", L"", WS_POPUP, 60, 40, W, H, nullptr, nullptr, c.hInstance, nullptr); SetTimer(flash, 1, 20, nullptr);
    DWORD thread = GetCurrentThreadId(); double flown = 0;
    std::thread bot([&] {
        SharedReader reader(PILOT); Pilot pilot(flash, PILOT, reader); World w; double lx = x, ly = y;
        for (ULONGLONG start = GetTickCount64(); GetTickCount64() - start < 14000;) { // Like the bot in a fight, around 10600 6000
            if (pilot.read(w)) if (auto me = w.find(PILOT)) { double a = std::atan2(me->y - 6000, me->x - 10600) + 0.5; flown += std::hypot(me->x - lx, me->y - ly); lx = me->x; ly = me->y; pilot.flyTo(w, 10600 + std::cos(a) * 570, 6000 + std::sin(a) * 570); }
            Sleep(150);
        }
        PostThreadMessageW(thread, WM_QUIT, 0, 0);
    });
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    bot.join();
    bool ok = !onPlayers && clicks > 30 && flown > ticks * 9 * 0.85; // Hardly ever without somewhere to fly, however fast this computer is
    printf("%s%d clicks between %d players, %d of them on the minimap, %d on a player, the nearest %.0f pixels away, %.0f flown of %d possible\nclicks: %s\n", ok ? "ok    " : "FAIL  ", (int) clicks, PLAYERS, (int) onMinimap, (int) onPlayers, nearest, flown, (int) ticks * 9, ok ? "ALL PASSED" : "FAILED");
    return !ok;
}
