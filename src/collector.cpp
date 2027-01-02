#include "collector.h"
#include <algorithm>
#include <cmath>

static bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

Collector::Box Collector::which(const Thing& t) {
    if (t.kind != "Box") return NONE;
    if (t.look == "BONUS_BOX" || t.look == "BONUS_BOX_HOME") return BONUS;
    if (t.look == "SOLAR_CLASH") return SUN;
    // The red and the black one ask whether a human is playing, the others want a key, belong to somebody, are only for a P.E.T. or are traps
    static const char* NOT[] = {"BONUS_BOX_RED", "PUSAT_BOX_BLACK", "BOOTY", "FROM_", "CARGO", "CRATE", "PET", "ore_", "captcha", "CAPTCHA"};
    if (t.look.empty() || std::any_of(std::begin(NOT), std::end(NOT), [&](const char* n) { return has(t.look, n); })) return NONE;
    return OTHER;
}

bool Collector::takes(const Thing& t) const {
    Box b = which(t);
    return (b == BONUS && settings.bonus) || (b == SUN && settings.sun) || (b == OTHER && settings.others);
}

bool Collector::isLost(const Thing& box) const {
    double ours = away(box.x, box.y);
    return std::any_of(world.things.begin(), world.things.end(), [&](const Thing& t) {
        if (t.kind != "Ship" || t.id == pilot || isNpc(t) || std::hypot(t.goalX - box.x, t.goalY - box.y) > 60) return false;
        return std::hypot(t.x - box.x, t.y - box.y) < ours;
    });
}

void Collector::uncover() {
    if (box) { ignored[box] = now + 300000; box = 0; } // It would open again
    if (now - closed < 2000) return;
    closed = now;
    const GameWindow& w = world.windows["ore_trade"];
    ship.clickAt(w.x + 8, w.y + 8);
}

void Collector::work() {
    if (covered()) return uncover();
    int chosen = settings.map ? settings.map : field ? field : map;
    field = chosen;
    if (map != field) return travel(field);
    hide();
    if (take([&](const Thing& t) { return takes(t) && (t.id == box || !isLost(t)); })) return say("Zbieram skrzynki");
    say("Szukam skrzynek");
    const double EDGE = 1400; // What lies closer to the edge is seen from there
    roam({EDGE, EDGE, world.width - EDGE, world.height - EDGE});
}

// ---- Invisible

void Collector::look() {
    if (me.hidden && !wasHidden) {
        hiddenSince = now;
        presses = 0;
        cloakRead = 0;
        told.clear();
        note("Statek jest niewidzialny");
    }
    wasHidden = me.hidden;
    if (cloakRead && now - cloakRead < 10000) return;
    cloakRead = now;
    Cloak cloak;
    ship.read(cloak);
    if (cloak.known) cloaks = cloak.left;
}

void Collector::tellOnce(const std::string& text) {
    if (text != told) note(text);
    told = text;
}

// Each use costs one, so not more often than once a minute, and not again and again where it doesn't work
void Collector::hide() {
    if (!settings.hide || me.hidden || now < nextHide || (hiddenSince && now - hiddenSince < 60000)) return;
    nextHide = now + 5000;
    Cloak cloak;
    ship.read(cloak);
    if (!cloak.known) return;
    cloaks = cloak.left;
    if (cloak.left < 1) return tellOnce("Nie masz już maskowania, zbieram jako widoczny statek");
    if (!cloak.key) return tellOnce("Połóż CPU maskujące na pasku szybkiego wyboru w grze, wtedy sam włączę niewidzialność");
    if (!cloak.ready) return;
    if (presses >= 3) {
        presses = 0;
        nextHide = now + 300000;
        return tellOnce("Maskowanie się tu nie włącza");
    }
    presses++;
    ship.key(cloak.key);
}
