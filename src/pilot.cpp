#include "pilot.h"
#include <algorithm>
#include <cmath>
#include <cwchar>

static bool isBase(const Thing& t) { return t.look.rfind("refinery", 0) == 0 || t.look.rfind("station", 0) == 0; }

Pilot::Point Pilot::size() const {
    RECT r{};
    GetClientRect(flash, &r);
    return {(double) r.right, (double) r.bottom};
}

void Pilot::click(Point p) {
    LPARAM at = MAKELPARAM((int) p.x, (int) p.y);
    PostMessageW(flash, WM_MOUSEMOVE, 0, at);
    PostMessageW(flash, WM_LBUTTONDOWN, MK_LBUTTON, at);
    Sleep(30);
    PostMessageW(flash, WM_LBUTTONUP, 0, at);
}

// Rough, from test flights in a window 1009 pixels high. A lower window shows the same, just smaller.
Pilot::Point Pilot::guess(const Thing& ship, const Thing& o) const {
    double dx = o.x - ship.x, dy = o.y - ship.y, scale = size().y / 1009;
    double down = dy / std::max(0.2, 1.41 - 0.00024 * dy);
    return {size().x / 2 + dx * (1 + 0.00024 * down) / 1.05 * scale, size().y / 2 + (down + (o.kind == "Box" ? 65 : 15)) * scale};
}

bool Pilot::inTheOpen(Point p) const {
    return std::fabs(p.x - size().x / 2) < size().x * 0.18 && std::fabs(p.y - size().y / 2) < size().y * 0.27;
}

bool Pilot::uncovered(const World& world, Point p) const {
    if (inTheOpen(p)) return true;
    if (std::fabs(p.x - size().x / 2) > size().x * 0.32 || p.y < 110 || p.y > size().y - 185) return false;
    return std::none_of(world.windows.begin(), world.windows.end(), [&](auto& w) {
        // The size is the one it was made with, the list of missions gets wider when there are some
        double width = std::max(w.second.width, w.first == "quests" ? 430.0 : 0.0), height = w.second.height + 40;
        return w.second.open && p.x > w.second.x - 12 && p.x < w.second.x + width + 12 && p.y > w.second.y - 12 && p.y < w.second.y + height;
    });
}

// The game gives a click to the first thing closer than its click radius, so stay out of all of them
bool Pilot::isFree(const World& world, const Thing& ship, Point p, int except, const Thing* like) const {
    return std::none_of(world.things.begin(), world.things.end(), [&](const Thing& o) {
        bool player = (o.kind == "Ship" || o.kind == "Pet") && !(o.info.size() > 2 && o.info[2] == 0);
        int radius = player ? std::max(o.clickRadius, 60) : o.clickRadius; // It isn't known at first
        // The base of 5-2 takes clicks around it without saying where. That's only in the way of something else, not of a click on a base.
        if (isBase(o) && !radius && (like || !except)) { Point at = guess(ship, o); return std::hypot(p.x - at.x, p.y - at.y) < 170 * size().y / 1009; }
        if (o.id == ship.id || o.id == except || !radius) return false;
        if (like && o.kind == like->kind && o.look == like->look) return false;
        // Two quick clicks on another player would be an attack. Where things are drawn is only known from the last move of the mouse,
        // the ship has flown on since then, so what's worked out from the map counts too.
        bool known = o.screenX != 0 || o.screenY != 0;
        Point at = guess(ship, o);
        if (std::hypot(p.x - at.x, p.y - at.y) < radius + (player ? 95 : except && known ? 0 : 40)) return true;
        return known && std::hypot(p.x - o.screenX, p.y - o.screenY) < radius + (player ? 45 : 9);
    });
}

void Pilot::flyTo(World& world, double x, double y) {
    const Thing* me = world.find(pilot);
    if (!me) return;
    x = std::clamp(x, 200.0, world.width - 200.0);
    y = std::clamp(y, 200.0, world.height - 200.0);
    double length = std::hypot(x - me->x, y - me->y);
    if (length < 30) return;
    Thing there;
    there.x = x;
    there.y = y;
    // Near the ship a click in space is more exact, a pixel of the minimap is over 100 units
    if (length < 420) for (double part : {1.0, 0.85, 1.2, 0.7, 1.4}) { // The direction matters more than how far it is
        there.x = me->x + (x - me->x) * part;
        there.y = me->y + (y - me->y) * part;
        if (inTheOpen(guess(*me, there)) && isFree(world, *me, guess(*me, there), 0)) return click(guess(*me, there));
        if (length < 120) break;
    }
    if (world.minimap.open) {
        Point p = {world.minimap.x + x / world.width * world.minimap.width, world.minimap.y + y / world.height * world.minimap.height};
        if (p.x > 0 && p.y > 0 && p.x < size().x - 2 && p.y < size().y - 2) return click(p);
    }
    // Without it, or where it's outside of the window: an empty place in space in that direction
    double angle = std::atan2(y - me->y, x - me->x);
    for (double turn : {0.0, 0.2, -0.2, 0.4, -0.4, 0.7, -0.7, 1.0, -1.0}) {
        double part = length;
        do {
            there.x = me->x + std::cos(angle + turn) * part;
            there.y = me->y + std::sin(angle + turn) * part;
            part *= 0.9;
        } while (!inTheOpen(guess(*me, there)) && part > 20);
        if (isFree(world, *me, guess(*me, there), 0)) return click(guess(*me, there));
    }
}

// It's large, but not exactly known where it's drawn. So each time a bit away from the last one, first above.
Touch Pilot::searchBase(const World& world, const Thing& ship, const Thing& base) {
    static const Point AWAY[] = {{0, 0}, {0, -60}, {0, -115}, {0, 60}, {-80, -30}, {80, -30}, {0, -170}, {-80, -110}, {80, -110}, {0, 115}, {-150, 0}, {150, 0}, {0, -225}};
    const size_t MANY = sizeof AWAY / sizeof *AWAY;
    if (baseTried == base.id && now() - baseClicked < 15000) baseSpot++; // The last one did nothing
    baseTried = base.id;
    for (size_t i = 0; i < MANY; i++, baseSpot++) {
        Point away = AWAY[baseSpot % MANY], p = guess(ship, base), scaled = {p.x + away.x * size().y / 1009, p.y + away.y * size().y / 1009};
        if (!inTheOpen(scaled) || !isFree(world, ship, scaled, base.id)) continue;
        baseClicked = now();
        click(scaled);
        return CLICKED;
    }
    return COVERED;
}

Touch Pilot::touch(World& world, int id) {
    const Thing *me = world.find(pilot), *what = world.find(id);
    if (!me || !what) return FAR_AWAY;
    if (!uncovered(world, guess(*me, *what))) return FAR_AWAY;
    bool base = isBase(*what);
    if (base && !what->clickRadius) return searchBase(world, *me, *what);
    bool seen = look(world, id);
    me = world.find(pilot);
    what = world.find(id);
    if (!me || !what) return FAR_AWAY;
    Touch done = seen ? clickOn(world, *me, *what) : COVERED;
    return base && done != CLICKED ? searchBase(world, *me, *what) : done;
}

bool Pilot::look(World& world, int what) {
    // The game goes through the things until it finds one under the mouse, so point at nothing
    Point middle = {size().x / 2, size().y / 2};
    int moves = 0;
    for (Point p : {Point{0, -0.24}, Point{-0.1, 0.25}, Point{-0.17, -0.1}, Point{0.03, 0.25}, Point{-0.17, 0.12}, Point{-0.08, -0.22}, Point{0.17, 0.2}, Point{0.17, -0.2}, Point{0.1, -0.1}, Point{-0.1, 0.1}, Point{0.1, 0.1}, Point{-0.1, -0.1}, Point{0.17, 0}, Point{-0.17, 0}, Point{0.06, 0.17}, Point{-0.06, -0.16}, Point{0.06, -0.17}, Point{-0.06, 0.16}, Point{0.13, 0.26}, Point{-0.13, -0.26}}) {
        if (moves >= 6) return false;
        const Thing* me = world.find(pilot);
        if (!me) return false;
        Point at = {middle.x + p.x * size().x, middle.y + p.y * size().y};
        bool nearSomething = std::any_of(world.things.begin(), world.things.end(), [&](const Thing& o) {
            Point g = guess(*me, o);
            return o.clickRadius && o.id != pilot && std::hypot(at.x - g.x, at.y - g.y) < o.clickRadius + 20;
        });
        if (nearSomething) continue;
        moves++;
        PostMessageW(flash, WM_MOUSEMOVE, 0, MAKELPARAM((int) at.x, (int) at.y));
        Sleep(45);
        if (!reader.read(world)) return false;
        // One of the game's windows may be there and take the mouse, then the places are old ones
        const Thing* o = world.find(what);
        me = world.find(pilot);
        if (!o || !me) return false;
        Point g = guess(*me, *o);
        if (std::hypot(o->screenX - g.x, o->screenY - g.y) < (isBase(*o) ? 260 : 90 + 0.1 * std::hypot(g.x - middle.x, g.y - middle.y))) return true; // Bases are drawn higher or lower than where they are
    }
    return false;
}

Touch Pilot::clickOn(const World& world, const Thing& ship, const Thing& what) {
    if (!what.clickRadius || (what.screenX == 0 && what.screenY == 0)) return FAR_AWAY;
    if (!uncovered(world, {what.screenX, what.screenY})) return FAR_AWAY;
    for (double part : {0.0, 0.45, 0.75})
        for (int i = 0; i < (part == 0 ? 1 : 12); i++) {
            Point p = {what.screenX + std::cos(i * 0.5236) * part * what.clickRadius, what.screenY + std::sin(i * 0.5236) * part * what.clickRadius};
            // Where pieces of ore lie on each other it's all the same which one is taken
            if (!isFree(world, ship, p, what.id, what.kind == "Ore" || what.kind == "Box" ? &what : nullptr)) continue;
            click(p);
            return CLICKED;
        }
    return COVERED;
}

void Pilot::reconnect() {
    // In the middle, or in the corner when the window was minimized
    if (reconnects++ % 2 == 0) click({size().x / 2 - 91, size().y / 2 + 53});
    else click({53, size().y / 2 + 53});
}

void Pilot::scroll(double x, double y, int down) {
    POINT p = {(LONG) x, (LONG) y};
    PostMessageW(flash, WM_MOUSEMOVE, 0, MAKELPARAM(p.x, p.y));
    ClientToScreen(flash, &p); // Only the wheel wants it so
    PostMessageW(flash, WM_MOUSEWHEEL, MAKEWPARAM(0, (short) -down), MAKELPARAM(p.x, p.y));
}

void Pilot::key(int code) {
    LPARAM scan = (LPARAM) MapVirtualKeyW(code, MAPVK_VK_TO_VSC) << 16 | 1;
    PostMessageW(flash, WM_KEYDOWN, code, scan);
    Sleep(50);
    PostMessageW(flash, WM_KEYUP, code, scan | 0xC0000000);
}
