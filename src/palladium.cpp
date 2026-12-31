#include "palladium.h"
#include <algorithm>
#include <cctype>
#include <cmath>

static std::string lower(std::string s) { for (char& c : s) c = (char) std::tolower((unsigned char) c); return s; }
static bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

bool Palladium::isPalladium(const Thing& t) { // The game calls it ore 8
    std::string look = lower(t.look);
    size_t at = look.find("ore_8");
    return t.kind != "Ship" && (has(look, "palladium") || (at != std::string::npos && !std::isdigit((unsigned char) (at + 5 < look.size() ? look[at + 5] : ' '))));
}

void Palladium::entered() {
    onBase = opened = lastClick = 0;
    openTries = sellTries = 0;
}

void Palladium::work() {
    if (world.maxCargo > 0 && world.cargo >= world.maxCargo - 0.5) selling = true;
    if (selling) return sell();
    if (covered()) return uncover(); // Left open
    if (map != FIELD) return travel(FIELD);
    collect();
}

// ---- Selling

void Palladium::sell() {
    if (map != BASE) return travel(BASE);
    const Thing* refinery = nullptr;
    for (auto& t : world.things) if (lower(t.look).rfind("refinery", 0) == 0) refinery = &t;
    if (!onBase) onBase = now;
    if (!refinery) {
        say("Szukam rafinerii");
        if (now - onBase > 20000) finish("Nie widzę rafinerii na 5-2.");
        return;
    }
    const Thing* station = nullptr;
    for (auto& t : world.things) if (lower(t.look).rfind("station", 0) == 0) station = &t;
    double distance = away(refinery->x, refinery->y);
    if (distance > 260) {
        say("Lecę do rafinerii");
        double part = 150 / distance; // Not over it, so it can be clicked
        return fly(refinery->x + (me.x - refinery->x) * part, refinery->y + (me.y - refinery->y) * part, true);
    }
    if (!world.open("ore_trade")) {
        say("Otwieram handel");
        opened = 0;
        if (now - lastClick < 2500) return;
        if (++openTries > 18) return finish("Nie udało się otworzyć handlu w rafinerii.");
        lastClick = now;
        ship.touch(world, station && openTries % 6 == 0 ? station->id : refinery->id); // The refinery itself can't be seen there
        return;
    }
    if (world.cargo < 0) return; // Not known at the moment
    if (!opened) { opened = now; before = atClick = world.cargo; lastClick = 0; sellTries = 0; }
    const GameWindow& trade = world.windows["ore_trade"];
    // It's sold in packs of 15. One click may sell all or only one, so go on for as long as the cargo gets smaller.
    bool less = sellTries && world.cargo < atClick - 0.5, some = world.cargo < before - 0.5;
    if (some && (world.cargo < 0.5 || (!less && now - lastClick > 2000))) {
        double gone = before - world.cargo;
        sold += gone;
        trips++;
        sellTries = openTries = 0;
        failed = 0;
        ship.clickAt(trade.x + 8, trade.y + 8); // Closes it
        if (world.maxCargo > 0 && world.cargo > world.maxCargo * 0.8) return finish("Sprzedane, ale ładownia jest nadal prawie pełna innej rudy. Opróżnij ją.");
        selling = false;
        note("Sprzedane: " + std::to_string((long long) gone));
        return;
    }
    say("Sprzedaję palladium");
    if (now - opened < 1200 || now - lastClick < (less ? 700u : 2500u)) return; // It opens with an animation
    if (less) sellTries = 0;
    if (sellTries >= 4) return finish("Ładownia się nie opróżnia. Pewnie jest w niej inna ruda niż palladium.");
    sellTries++;
    atClick = world.cargo;
    lastClick = now;
    ship.clickAt(trade.x + 45 + 7 * 80, trade.y + 175); // The eighth of the ores, 80 pixels each
}

// ---- Collecting

void Palladium::uncover() {
    if (now - lastClick < 2000) return;
    lastClick = now;
    const GameWindow& w = world.windows["ore_trade"];
    ship.clickAt(w.x + 8, w.y + 8);
}

void Palladium::collect() {
    if (takeOre()) return;
    say("Szukam palladium");
    roam({settings.left * world.width, settings.top * world.height, settings.right * world.width, settings.bottom * world.height});
}

bool Palladium::takeOre(const Thing* around) {
    double l = settings.left * world.width - 1500, r = settings.right * world.width + 1500, t = settings.top * world.height - 1500, b = settings.bottom * world.height + 1500;
    bool takes = take([&](const Thing& o) { return isPalladium(o) && o.x > l && o.x < r && o.y > t && o.y < b; }, around);
    if (takes && !around) say("Zbieram palladium");
    return takes;
}

void Palladium::cantTake() {
    if (++failed >= 3 && world.maxCargo > 0 && world.cargo > world.maxCargo * 0.9) selling = true; // The next one wouldn't fit
}
