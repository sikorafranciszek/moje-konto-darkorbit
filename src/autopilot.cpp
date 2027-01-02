#include "autopilot.h"
#include <algorithm>
#include <cctype>
#include <cmath>

static std::string lower(std::string s) { for (char& c : s) c = (char) std::tolower((unsigned char) c); return s; }
static bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

static std::string letters(const std::string& name) {
    std::string out;
    for (unsigned char c : name) if (std::isalnum(c)) out += (char) std::tolower(c);
    return out;
}

static const int FIELD_53 = 93;

// What the game knows about a ship: clan, how it stands to ours, company, rank...
bool Autopilot::isNpc(const Thing& t) { return t.kind == "Ship" && t.info.size() > 2 && t.info[2] == 0; }

bool Autopilot::isMine(const Thing& t) { return t.kind.rfind("Mine", 0) == 0 || t.look.rfind("mine_", 0) == 0; }

bool Autopilot::isEnemy(const Thing& t, const Thing& me) {
    if (t.kind != "Ship" || t.info.size() < 3 || me.info.size() < 3 || t.info[2] == 0) return false;
    const int ALLIED = 1, PEACE = 2, WAR = 3;
    if (t.info[1] == WAR) return true;
    return t.info[1] != ALLIED && t.info[1] != PEACE && t.info[2] != me.info[2];
}

void Autopilot::say(const std::string& text) {
    if (text != status && tellsAll) note(text);
    status = text;
}

void Autopilot::finish(const std::string& why) {
    status = finished = why;
    note(why);
}

void Autopilot::loadAgain(const std::string& why) {
    again = loads < 3;
    finish(why);
}

double Autopilot::away(double x, double y) const { return std::hypot(x - me.x, y - me.y); }
double Autopilot::reach(Spot to) const {
    Spot from = {me.x, me.y};
    if (isClear(world.walls, from, to, 60)) return away(to.x, to.y);
    if (!isClear(world.walls, to, {to.x + 0.01, to.y}, -20)) return -1; // In the middle of one
    auto around = findWay(world.walls, world.width, world.height, from, to, 120);
    if (around.empty()) return -1;
    around.push_back(to);
    double length = 0;
    for (Spot s : around) { length += std::hypot(s.x - from.x, s.y - from.y); from = s; }
    return length;
}

int Autopilot::company() const { return me.info.size() > 2 ? (int) me.info[2] : 0; }

const Gate* Autopilot::nearestGate() const {
    auto& gates = starMap::gates(map);
    if (map == FIELD_53 && company() >= 1 && company() <= 3 && gates.size() == 3) return &gates[company() - 1]; // Each company has its own way out of 5-3
    const Gate *nearest = nullptr, *back = nullptr; // One that also leads back is better, from 5-1 it's a long way around
    for (auto& g : gates) {
        if (!nearest || away(g.x, g.y) < away(nearest->x, nearest->y)) nearest = &g;
        auto& there = starMap::gates(g.to);
        if (std::any_of(there.begin(), there.end(), [&](const Gate& o) { return o.to == map; }) && (!back || away(g.x, g.y) < away(back->x, back->y))) back = &g;
    }
    return back ? back : nearest;
}

std::vector<Wall> Autopilot::mines(Spot to, bool exactly) const {
    std::vector<Wall> out;
    for (auto& t : world.things) if (isMine(t)) {
        double half = 280, reach = std::max(std::fabs(t.x - to.x), std::fabs(t.y - to.y)); // They go off within about 200, and a click on the minimap is up to 60 off
        if (exactly && reach < half + 20) half = reach - 20;
        if (half >= 120) out.push_back({t.x - half, t.y - half, t.x + half, t.y + half});
    }
    return out;
}

bool Autopilot::nearMine(Spot from, Spot to, double distance) const {
    double dx = to.x - from.x, dy = to.y - from.y, length = dx * dx + dy * dy;
    return std::any_of(world.things.begin(), world.things.end(), [&](const Thing& t) {
        if (!isMine(t)) return false;
        double part = length > 0 ? std::clamp(((t.x - from.x) * dx + (t.y - from.y) * dy) / length, 0.0, 1.0) : 0;
        return std::hypot(from.x + dx * part - t.x, from.y + dy * part - t.y) < distance;
    });
}

void Autopilot::fly(double x, double y, bool exactly) {
    // Standing for long though it should fly: something is in the way. Then a wider or a narrower way is tried.
    if (away(stillAt.x, stillAt.y) > 120) { stillAt = {me.x, me.y}; stillSince = now; stuck = std::max(0, stuck - 1); still = 0; }
    bool stands = now - stillSince > 5000;
    if (stands) {
        stuck++;
        stoodAt = now;
        stillSince = now;
        way.clear();
        // No wall holds it for that long, whichever way it tries. The connection is gone, and maybe the game even says so.
        if (++still >= 2) ship.lookAgain();
        if (still >= 10) return loadAgain("Statek nie reaguje na polecenia.");
    }

    // Mines are only seen from near, so a way that was free may not be any more
    auto around = mines({x, y}, exactly);
    long long seenNow = 0;
    for (auto& t : world.things) if (isMine(t)) seenNow += t.id * 31LL + 7;
    if (seenNow != minesSeen) {
        minesSeen = seenNow;
        Spot at = {me.x, me.y};
        for (Spot s : way) { if (!isClear(around, at, s, 0)) { way.clear(); break; } at = s; }
    }

    if (way.empty() || std::hypot(wayTo.x - x, wayTo.y - y) > 250 || now - wayFound > 20000) {
        static const double DISTANCES[] = {260, 120, 420, 70};
        way = findWay(world.walls, world.width, world.height, {me.x, me.y}, {x, y}, DISTANCES[stuck % 4], around);
        if (way.empty()) way = {{x, y}};
        wayTo = {x, y};
        wayFound = now;
        lastFlight = 0;
    }
    // On to the next one a bit before a corner, but not so early that it cuts through it
    while (way.size() > 1 && (away(way[0].x, way[0].y) < (isClear(world.walls, {me.x, me.y}, way[1], 20) ? 160 : 100) || (isClear(world.walls, {me.x, me.y}, way[1], 130) && isClear(around, {me.x, me.y}, way[1], 0)))) { way.erase(way.begin()); lastFlight = 0; }

    Spot next = way[0];
    bool onTheWay = std::hypot(me.goalX - next.x, me.goalY - next.y) < 300 && (me.goalX != 0 || me.goalY != 0);
    if (now - lastFlight < (onTheWay ? 4000u : 500u)) return;
    lastFlight = now;
    ship.flyTo(world, next.x, next.y);
}

void Autopilot::tick() {
    now = ship.now();
    if (!finished.empty()) return;
    if (!started) started = seen = now;
    bool there = ship.read(world);

    // The game asks whether a human is playing. That's for the human.
    bool asks = std::any_of(world.things.begin(), world.things.end(), [](const Thing& t) {
        std::string look = lower(t.look), kind = lower(t.kind);
        return has(look, "bonus_box_red") || has(look, "poison_pusat_box_black") || has(look, "captcha") || has(kind, "captcha");
    });
    for (auto& w : world.windows) asks = asks || (w.second.open && has(lower(w.first), "captcha"));
    if (asks) return finish("Gra pokazała captchę. Rozwiąż ją w zakładce Gra i kliknij Start.");

    if (lost()) return;
    const Thing* ours = there ? world.find(pilot) : nullptr;
    bool dead = ours && ours->maxHp > 0 && ours->hp <= 0;
    if (revives() && (dead || !ours)) {
        if ((dead || now - seen > 1500) && revive(dead)) return; // Without a ship it may only be a jump
    } else if (wreckSince) {
        note("Statek naprawiony");
        wreckSince = hurt = shotByPlayer = 0;
        arrived = now;
        lastHealth = ours->hp;
        hits.clear();
    }
    if (!ours) {
        if (now - seen > (map ? 120000u : 300000u)) return finish("Nie widzę statku. Mógł zostać zniszczony, sprawdź w zakładce Gra.");
        if (now - seen > 4000) say(there ? "Czekam na statek" : "Czekam na mapę");
        return;
    }
    me = *ours;
    seen = now;
    if (world.map != map) {
        if (map) say("Jestem na " + starMap::name(world.map));
        if (gate && gate->to == world.map) turnedBack.erase(map); // It got through
        onward = turned = false;
        reached = true;
        map = world.map;
        arrived = now;
        gate = nullptr;
        atGate = roamSince = 0;
        box = 0;
        hidden.clear();
        badGates.clear();
        way.clear();
        target = 0;
        stuck = 0;
        stillSince = now;
        lastHealth = me.hp;
        hurt = 0; // Whoever was shooting stayed there
        hits.clear();
        entered();
    }
    if (now - arrived < 1500) return; // Everything on the map comes a moment later
    if (me.maxHp > 0 && me.hp <= 0) return finish("Statek został zniszczony. Napraw go w zakładce Gra i kliknij Start.");

    follow();
    for (int x = (int) (me.x / 1000) - 1; x <= (int) (me.x / 1000) + 1; x++) for (int y = (int) (me.y / 1000) - 1; y <= (int) (me.y / 1000) + 1; y++) squares[map].visited[{x, y}] = now;
    bool holds = holdFire();
    look();
    bool away = danger();
    if (covered()) return away ? uncover() : work();
    if (away) return run();
    if (holds) return;
    if (defend()) return;
    work();
}

bool Autopilot::lost() {
    if (!world.open("lost_connection")) { lostSince = clicked = 0; return false; }
    if (!lostSince) lostSince = now;
    say("Gra straciła połączenie");
    if (now - lostSince < 3000 || now - lastReconnect < 10000) return true;
    if (clicked >= 3 && loads < 3) return loadAgain("Gra straciła połączenie i nie łączy się ponownie."), true;
    reconnects.erase(std::remove_if(reconnects.begin(), reconnects.end(), [&](ULONGLONG t) { return now - t > 600000; }), reconnects.end());
    if (reconnects.size() >= 5) { // Most likely another program is on the same account, and they'd throw each other out for ever
        finish("Gra ciągle traci połączenie. Sprawdź, czy na tym koncie nie działa drugi klient albo bot.");
        return true;
    }
    reconnects.push_back(now);
    clicked++;
    lastReconnect = now;
    seen = now;
    ship.reconnect();
    return true;
}

// ---- Destroyed

// Chooses the repair at the next gate, and at the base when that one can't be had. True while there's something to do about it.
bool Autopilot::revive(bool dead) {
    Wreck wreck;
    ship.read(wreck);
    if (!wreck.open) { // It comes up a few seconds later, and it's gone again while the repaired ship is loading
        if (!dead || now - seen > 60000) return false;
        say("Statek zniszczony");
        return true;
    }
    seen = now;
    if (!wreckSince) {
        wreckSince = now;
        wreckClicked = wreckReady = 0;
        wreckClicks = 0;
        repairing = false;
        deaths++;
        wrecks.erase(std::remove_if(wrecks.begin(), wrecks.end(), [&](ULONGLONG t) { return now - t > 3600000; }), wrecks.end());
        wrecks.push_back(now);
        note("Statek zniszczony" + (wreck.by.empty() ? "" : " przez: " + wreck.by));
        target = box = 0;
        way.clear();
        running = onward = false;
    }
    if (wrecks.size() > 5) return finish("Statek został zniszczony 6 razy w ciągu godziny. Wybierz spokojniejszą mapę, napraw go w zakładce Gra i kliknij Start."), true;
    const Wreck::Repair* best = nullptr;
    size_t place = 0;
    for (int kind : {Wreck::GATE, Wreck::BASE_FULL, Wreck::BASE})
        for (size_t i = 0; i < wreck.repairs.size(); i++) {
            auto& r = wreck.repairs[i];
            if (!best && r.kind == kind && r.affordable && r.wait < 180) { best = &r; place = i; }
        }
    if (!best) return finish("Nie ma jak naprawić statku. Zrób to w zakładce Gra i kliknij Start."), true;
    std::string where = best->kind == Wreck::GATE ? "przy portalu" : "w bazie";
    if (best->wait > 0) { wreckReady = 0; return say("Naprawa " + where + " za " + std::to_string(best->wait) + " s"), true; }
    if (!wreckReady) wreckReady = now;
    say("Naprawiam statek " + where);
    if (now - wreckSince < 2000 || now - wreckReady < 1000) return true; // The window comes up slowly
    bool chosen = wreck.chosen == best->kind;
    if (wreckClicked && now - wreckClicked < (repairing ? 6000u : 1000u)) return true;
    // Where they are drawn: 116 wide with 34 between them, in the middle of a window of 524. The button is below them.
    const double WIDTH = 524, EACH = 150, LARGE = 116;
    if (wreckClicks > 12) return finish("Nie udało się naprawić statku. Zrób to w zakładce Gra i kliknij Start."), true;
    wreckClicks++;
    wreckClicked = now;
    repairing = chosen; // Only when the game says that it's the right one, others cost more or take the ship away
    if (!chosen) {
        ship.clickAt(wreck.x + (WIDTH - EACH * (wreck.repairs.size() - 1.0) - LARGE) / 2 + EACH * place + LARGE / 2, wreck.y + 208);
    } else {
        note("Naprawa " + where + (best->cost > 0 ? ", koszt: " + std::to_string((long long) best->cost) : ", za darmo"));
        ship.clickAt(wreck.x + WIDTH / 2, wreck.y + 426);
    }
    return true;
}

// ---- Running away

// Only when it's really been beaten, whoever did it. Others are around the palladium all the time, and going away each time somebody comes near or
// shoots means there's more flying than collecting.
// On its way to another map it's still best to go on, when it gets there. Those that shoot stay behind at the gate.
bool Autopilot::danger() {
    double part = me.maxHp > 0 ? me.hp / me.maxHp : 1;
    bool struck = me.hp < lastHealth - 1;
    if (struck) {
        hurt = now;
        hits.push_back({now, lastHealth - me.hp});
    }
    lastHealth = me.hp;
    hits.erase(std::remove_if(hits.begin(), hits.end(), [&](auto& h) { return now - h.first > 8000; }), hits.end());
    double sum = 0, most = 0;
    for (auto& h : hits) { sum += h.second; most = std::max(most, h.second); }
    losing = (sum - most) / 8; // One blow, like from a mine, doesn't mean that it goes on
    // Whether it would still get to the gate, with something to spare
    const Gate* out = nearestGate();
    double toGate = out ? away(out->x, out->y) : 0;
    bool late = out && me.hp < losing * (toGate / (me.speed > 100 ? me.speed : 400) * 1.5 + 8);
    bool shot = std::any_of(world.things.begin(), world.things.end(), [&](const Thing& t) { return t.kind == "Ship" && t.id != pilot && t.attacks == pilot && t.info.size() > 2 && t.info[2] != 0; });
    if (!shot && struck && fleesPlayers()) { // Rockets don't show who shoots. Then it's the enemy nearby, when there's no npc or mine that it could be.
        auto around = [&](auto which, double distance) { return std::any_of(world.things.begin(), world.things.end(), [&](const Thing& t) { return t.id != pilot && away(t.x, t.y) < distance && which(t); }); };
        shot = around([&](const Thing& t) { return isEnemy(t, me); }, 1000) && !around([&](const Thing& t) { return isNpc(t) && t.attacks == pilot; }, 1500) && !around([](const Thing& t) { return isMine(t); }, 400);
    }
    if (shot) shotByPlayer = now;
    bool chased = fleesPlayers() && shotByPlayer && now - shotByPlayer < 15000;
    if (!running && (part < runBelow() || (late && part < runBelow() + 0.1) || (chased && shot))) {
        running = true;
        reached = false;
        onward = goesOn();
        if (passes() && !onward) turnBack();
        if (log) log(chased && shot ? "Uciekam, strzela do mnie gracz" : (onward ? "Lecę dalej do portalu, zostało " : "Uciekam, zostało ") + std::to_string((int) (part * 100)) + "% życia");
        beaten(target ? targetName : "");
        target = box = 0;
    } else if (running && part >= goOnAbove() && !chased && (reached || !fleesPlayers())) {
        running = onward = turned = false;
        atGate = 0;
        if (log) log("Naprawiony, wracam");
    }
    return running;
}

// Where it's beaten back each time it has to fight after all, or it would never get through
bool Autopilot::passes() const {
    auto t = turnedBack.find(map);
    return !fights() || (!defends() && (t == turnedBack.end() || t->second < 2));
}

void Autopilot::turnBack() {
    if (!turned) turnedBack[map]++;
    turned = true;
}

bool Autopilot::goesOn() const {
    if (!gate || !passes()) return false;
    const Gate& g = *gate;
    const Gate* nearest = nearestGate();
    if (!nearest || away(g.x, g.y) <= away(nearest->x, nearest->y)) return true;
    double length = 0;
    Spot at = {me.x, me.y};
    if (std::hypot(wayTo.x - g.x, wayTo.y - g.y) < 1) for (Spot s : way) { length += std::hypot(s.x - at.x, s.y - at.y); at = s; } // Around the walls
    return me.hp > losing * (std::max(length, away(g.x, g.y)) / (me.speed > 100 ? me.speed : 400) * 1.2 + 4);
}

void Autopilot::run() {
    if (onward && !goesOn()) { onward = false; turnBack(); }
    const Gate* to = onward ? gate : nearestGate();
    if (!to) return say("Uciekam, ale nie znam tu portalu");
    if (away(to->x, to->y) > 200) {
        say(onward ? "Lecę dalej do portalu na " + starMap::name(to->to) : "Uciekam do portalu");
        return fly(to->x, to->y, true);
    }
    // From 5-3 it's a long way back around, so it only jumps when it would be destroyed here: a player followed it, or there's hardly any health left
    reached = true;
    bool hit = hurt && now - hurt < 4000, player = shotByPlayer && now - shotByPlayer < 4000;
    // On its way it jumps at once instead of fighting here. When nothing happens the gate doesn't work.
    // A gate that doesn't lead back means a long way around, so there it's only the last resort.
    auto& there = starMap::gates(to->to);
    bool leaves = hit && passes() && (onward || std::any_of(there.begin(), there.end(), [&](const Gate& g) { return g.to == map; }));
    if (leaves && !atGate) atGate = now;
    if (hit && ((leaves && now - atGate < 12000) || me.hp < me.maxHp * 0.25 || (player && me.hp < me.maxHp * runBelow()))) {
        if (leaves && !onward) turnBack();
        say("Uciekam przez portal");
        return jump();
    }
    if (defend()) return;
    say(me.hp < me.maxHp * goOnAbove() ? "Naprawiam się przy portalu" : "Czekam przy portalu, aż będzie spokojnie"); // The ship repairs itself when nobody shoots
}

// ---- Fighting back

bool Autopilot::attackKey(int on) {
    World fresh; // What's selected may have changed since the last look
    if (!ship.read(fresh) || fresh.selected != on) return false;
    ship.key(VK_CONTROL);
    return true;
}

// A click that went wrong could start an attack on another player, and that one shoots back. True while nothing on the map may be clicked because of it:
// a quick second click is an attack again. The key would also start the attack again, and the game may say for a while that we still shoot. So once
// more only when the other one really loses health.
bool Autopilot::holdFire() {
    const Thing* other = me.attacks && me.attacks != target ? world.find(me.attacks) : nullptr;
    if (!other || (other->kind != "Ship" && other->kind != "Pet") || isNpc(*other)) { heldFrom = 0; return false; }
    double health = other->hp + other->shield;
    bool loses = heldFrom == other->id && health < heldHealth - 1 && now - lastHold > 500;
    if (heldFrom != other->id || loses) {
        heldFrom = other->id;
        lastHold = now;
        note("Przerywam ogień: to gracz");
        attackKey(other->id);
    }
    heldHealth = health;
    return now - lastHold < 1200;
}

// Another player got it first: the game says so, or somebody is shooting at it
bool Autopilot::someoneElses(const Thing& npc) const {
    return npc.taken || std::any_of(world.things.begin(), world.things.end(), [&](const Thing& t) { return t.id != pilot && t.attacks == npc.id && !isNpc(t); });
}

bool Autopilot::isToFight(const Thing& t) const {
    auto s = slow.find(letters(t.name));
    if (s != slow.end() && now < s->second && !isWanted(t.name)) return false;
    return isNpc(t) && t.attacks == pilot && away(t.x, t.y) <= 900 && !isSpared(t.id) && !someoneElses(t) && !tooStrong(t.name);
}

void Autopilot::spare(int seconds, const std::string& why) {
    if (tellsAll) note(targetName + ": " + why);
    spared[target] = now + seconds * 1000ULL;
    target = 0;
}

bool Autopilot::tooStrong(const std::string& name) const { // For one ship on its way
    static const char* STRONG[] = {"battleray", "cubikon", "protegit", "emperor", "boss", "uber"};
    std::string n = letters(name);
    return std::any_of(std::begin(STRONG), std::end(STRONG), [&](const char* s) { return has(n, s); });
}

void Autopilot::aim(const Thing& npc) {
    target = npc.id;
    targetName.clear();
    for (char c : npc.name) if (std::isalnum((unsigned char) c) || c == ' ' || (unsigned char) c >= 128) targetName += c;
    targetName.erase(0, targetName.find_first_not_of(' '));
    targetName.erase(targetName.find_last_not_of(' ') + 1);
    targetSince = lastDamage = now;
    lowest = 1;
    lastSelect = lastShot = inRange = lastSeen = lastTurn = 0;
    velocity = {0, 0};
    lastValue = -1;
    approach = 550;
    dealt = 0;
    firstHit = 0;
    hitsDone = 0;
    hitting = 0;
    hunted = npc.attacks != pilot;
    lastPlace = {npc.x, npc.y};
    box = 0;
}

// Kills npcs that shoot at us, one after another, and the one it aims at. True while there's one. On its way to another map it lets them shoot.
bool Autopilot::defend() {
    if (!fights()) return false;
    const Thing* npc = target ? world.find(target) : nullptr;
    if (target && !npc) { // It's gone when it's destroyed, but also when it gets too far away. A weak one doesn't live until its health is seen.
        if (lowest < 0.4 || (lastShot && now - lastDamage < 5000 && away(lastPlace.x, lastPlace.y) < 700)) {
            kills++;
            if (tellsAll) note("Zniszczony " + targetName);
            destroyed(targetName);
        }
        target = 0;
    }
    if (npc && away(npc->x, npc->y) > (hunted ? 2600 : 1500)) { target = 0; npc = nullptr; }
    if (!running && passes()) {
        if (npc && !hunted) { target = 0; npc = nullptr; }
        if (!npc) return false;
    }
    if (!npc) {
        for (auto& t : world.things) if (isToFight(t) && (!npc || away(t.x, t.y) < away(npc->x, npc->y))) npc = &t;
        if (!npc) return false;
        aim(*npc);
    }
    fight();
    return true;
}

void Autopilot::fight() {
    const Thing* npc = world.find(target);
    double passed = lastSeen ? (now - lastSeen) / 1000.0 : 0;
    if (passed > 0.05) {
        Spot v = {(npc->x - lastPlace.x) / passed, (npc->y - lastPlace.y) / passed};
        if (std::hypot(v.x, v.y) < 1500) velocity = {velocity.x + (v.x - velocity.x) * 0.5, velocity.y + (v.y - velocity.y) * 0.5};
    }
    lastPlace = {npc->x, npc->y};
    lastSeen = now;
    say("Walczę: " + targetName);
    if (someoneElses(*npc) && lowest >= 1) return spare(30, "zajął go inny gracz");
    double distance = away(npc->x, npc->y);

    if (world.selected != target) {
        if (now - targetSince > 15000) return spare(20, "nie da się zaznaczyć");
        if (distance < 800 && now - lastSelect > 500) {
            Touch touched = ship.touch(world, target);
            if (touched != FAR_AWAY) lastSelect = now; // The server needs a moment to answer
            // Only what's drawn in the open can be clicked. On its way around it the npc comes there by itself, nearer is only for when it doesn't.
            else if (distance < approach + 40 && now - targetSince > 3000) approach = std::max(420.0, approach - 10);
            npc = world.find(target); // The touch looks at everything again
            if (!npc || !world.find(pilot)) return;
            me = *world.find(pilot);
        }
        return circle(*npc, std::min(approach, range));
    }

    bool hurt = false;
    if (npc->maxHp + npc->maxShield > 0) { // Known a moment after it's selected
        double value = npc->hp + npc->shield;
        hurt = lastValue >= 0 && value < lastValue - 1;
        if (hurt) {
            dealt += lastValue - value;
            hitsDone++;
            if (!firstHit) firstHit = now;
            else hitting += std::min((now - lastDamage) / 1000.0, 1.5); // Out of range it says nothing about the weapons
        }
        lastValue = value;
        lowest = std::min(lowest, value / (npc->maxHp + npc->maxShield));
        // One that only shoots at us isn't worth an hour. The first time it has to find out how strong the weapons are.
        double shooting = firstHit ? (now - firstHit) / 1000.0 : 0;
        double here = hitting >= 2 ? dealt / (hitting + hitting / (hitsDone - 1)) : 0;
        if (here > 0) power = power > 0 ? power * 0.97 + here * 0.03 : here;
        double strength = std::max(power, here);
        if (!isWanted(npc->name) && strength > 0 && (value / strength > patience() || shooting > patience() * 3)) {
            slow[letters(npc->name)] = now + 15 * 60000;
            note(targetName + ": za mocny, szkoda czasu");
            if (me.attacks == target && now - lastDamage < 1500) attackKey(target); // That stops it. When nothing is hurt it may have stopped already.
            return spare(600, "trwałoby za długo");
        }
    }
    if (hurt) lastDamage = now;
    if (distance < 650 && !inRange) inRange = lastDamage = now;
    // As far away as the weapons reach: a bit nearer when nothing is hurt, a bit further when it is also at the edge
    if (hurt && distance > range - 20) range = std::min(630.0, range + 4);
    if (me.attacks == target && now - lastDamage > 1800 && now - lastShot > 2000 && now - lastRange > 900 && distance > range - 60 && distance < range + 20 && range > 480) { range -= 25; lastRange = now; }

    // The key also stops the attack, so only when the game says we don't shoot. It may keep saying we do after a break, then nothing is hurt.
    bool broken = now - lastDamage > 3500 && now - lastShot > 3500 && distance < range + 20;
    if (distance < 650 && ((me.attacks != target && now - lastShot > 1500) || broken)) {
        if (attackKey(target)) lastShot = now;
    }
    if (now - lastDamage > (inRange ? 8000u : 15000u)) return spare(10, "nie traci życia"); // Then another one that shoots at us
    if (!running && pickUpNear(*npc)) return;
    circle(*npc, range);
}

bool Autopilot::canFly(Spot s) const {
    if (s.x < 250 || s.y < 250 || s.x > world.width - 250 || s.y > world.height - 250) return false;
    return !nearMine({me.x, me.y}, s, 230) && !nearMine(s, s, 280) && isClear(world.walls, {me.x, me.y}, s, 60);
}

// Always on the move along a circle: aims at a place that it would reach in about 0.6 seconds, a few times a second. From DarkBot (moveToAnSafePosition).
void Autopilot::circle(const Thing& npc, double radius) {
    if (now - lastTurn < 180) return;
    lastTurn = now;
    double distance = away(npc.x, npc.y), speed = me.speed > 100 ? me.speed : 400;
    if (distance > radius + 700) return fly(npc.x, npc.y); // Still on its way there
    Spot center = {npc.x + velocity.x * 0.4, npc.y + velocity.y * 0.4};
    double angle = std::atan2(me.y - center.y, me.x - center.x);
    double wide = radius + std::clamp(radius - distance, -radius / 2, radius / 2); // Too near: further out than the circle, and the other way around
    auto at = [&](double a, double r) { return Spot{center.x + std::cos(a) * r, center.y + std::sin(a) * r}; };
    Spot out = at(angle, wide);
    double turn = std::max(speed * 0.625 + std::min(200.0, std::hypot(velocity.x, velocity.y)) * 0.625 - away(out.x, out.y), 0.0) / wide;
    // The way around that leads away from the other npcs, and not into a wall
    auto score = [&](Spot s) {
        double sum = canFly(s) ? 0 : -1000;
        for (auto& t : world.things) if (isNpc(t) && t.id != npc.id) sum -= std::max(0.0, radius - std::hypot(t.x - s.x, t.y - s.y));
        return sum;
    };
    double forward = 0, back = 0;
    for (int i = 1; i <= 5; i++) {
        forward += score(at(angle + turn * i, wide));
        back += score(at(angle - turn * i, wide));
        if ((forward < 0) == (back < 0) && std::fabs(forward - back) <= 300) continue;
        // Not to and fro: the other way only after a while, or when it can't go on
        if (backwards != (back > forward) && (now - turnedAt > 2000 || !canFly(at(angle + turn * (backwards ? -1 : 1), wide)))) { backwards = back > forward; turnedAt = now; }
        break;
    }
    double side = backwards ? -1 : 1, first = angle + turn * side;
    Spot to = at(first, wide);
    for (int i = 1; i <= 8 && !canFly(to); i++) to = at(first + 0.25 * ((i + 1) / 2) * (i % 2 ? side : -side), wide); // A bit further or less far around
    if (!canFly(to)) return fly(out.x, out.y); // Something is in the way: around that
    way = {to};
    wayTo = {-10000, -10000}; // It's only for now, what comes after the fight finds its own way at once
    lastFlight = 0;
    ship.flyTo(world, to.x, to.y);
}

// ---- Between the maps

void Autopilot::jump() {
    if (now - lastKey < 3000) return;
    lastKey = now;
    ship.key('J');
}

void Autopilot::travel(int to) {
    if (!gate || gateTo != to) {
        gateTo = to;
        gate = map == FIELD_53 ? nearestGate() : nullptr;
        if (!gate || std::find(badGates.begin(), badGates.end(), gate) != badGates.end()) gate = starMap::next(map, me.x, me.y, to, company(), badGates);
        atGate = 0;
        if (!gate) return finish(badGates.empty() ? "Nie znam drogi z mapy " + starMap::name(map) + " na " + starMap::name(to) + "." : "Portale na mapie " + starMap::name(map) + " nie działają.");
    }
    say("Lecę na " + starMap::name(to) + ", teraz portal na " + starMap::name(gate->to));
    if (away(gate->x, gate->y) > 200) return fly(gate->x, gate->y, true);
    if (!atGate) atGate = now;
    if (now - atGate > 15000) { // The other company's gate, for example
        badGates.push_back(gate);
        gate = nullptr;
        ship.lookAgain();
        // Two of them: more likely the game doesn't answer any more. When it was just loaded, then it isn't that.
        if (badGates.size() >= 2 && !loads) return loadAgain("Portale na mapie " + starMap::name(map) + " nie odpowiadają.");
        return;
    }
    jump();
}

// ---- Collecting

void Autopilot::follow() { // What it went for is gone. Taken by us if we were there.
    if (!box || world.find(box)) return;
    if (boxClicked && away(boxAt.x, boxAt.y) < 500) {
        squares[map].finds[{(int) (boxAt.x / 1000), (int) (boxAt.y / 1000)}]++;
        taken();
    }
    box = 0;
}

bool Autopilot::take(const std::function<bool(const Thing&)>& wanted, const Thing* around) {
    const Thing* it = box ? world.find(box) : nullptr;
    auto close = [&](const Thing& o) { return !around || std::hypot(o.x - around->x, o.y - around->y) < 560; }; // So the weapons still reach
    if (it && (!close(*it) || !wanted(*it))) { it = nullptr; box = 0; }
    const double TOO_NEAR = 300; // To a mine, there's enough of others
    bool dangerous = it && nearMine(boxAt, boxAt, TOO_NEAR), useless = it && ((boxClicks >= tries() && now - boxClicked > 1800) || stoodAt > boxSince);
    bool late = it && (useless || now - boxSince > 25000); // Can't be reached or taken
    if (dangerous || late) {
        ignored[box] = now + (useless ? 300000 : 60000);
        box = 0;
        it = nullptr;
        if (late) cantTake();
    }
    if (!it) {
        bool waits = false;
        std::vector<const Thing*> all;
        for (auto& o : world.things) {
            if (!wanted(o) || !close(o)) continue;
            auto i = ignored.find(o.id);
            if ((i != ignored.end() && now < i->second) || nearMine({o.x, o.y}, {o.x, o.y}, TOO_NEAR)) continue;
            auto h = hidden.find(o.id);
            if (h != hidden.end() && now < h->second.first) { waits = true; continue; }
            all.push_back(&o);
        }
        // The nearest one, but around the walls. Behind one it may be a long way, or there's none at all.
        std::sort(all.begin(), all.end(), [&](const Thing* a, const Thing* b) { return away(a->x, a->y) < away(b->x, b->y); });
        double shortest = 0;
        for (size_t i = 0; i < all.size() && i < 8; i++) {
            if (it && away(all[i]->x, all[i]->y) >= shortest) break;
            double length = reach({all[i]->x, all[i]->y});
            if (length < 0) ignored[all[i]->id] = now + 300000;
            else if (!it || length < shortest) { it = all[i]; shortest = length; }
        }
        if (!it) return waits && !around; // It stays there for that moment
        box = it->id;
        boxAt = {it->x, it->y};
        boxSince = now;
        boxClicked = 0;
        boxClicks = 0;
    }
    if (boxClicked && now - boxClicked < 1800) return true; // Flies there by itself and takes it
    // After the click it flies there straight, so first to where no mine and no wall is between
    Spot here = {me.x, me.y};
    bool open = isClear(world.walls, here, boxAt, 20) || ((atEnd() || away(boxAt.x, boxAt.y) < 250) && isClear(world.walls, here, boxAt, 0));
    if (!open || nearMine(here, boxAt, 230)) return fly(boxAt.x, boxAt.y, true), true;
    switch (ship.touch(world, box)) {
        case CLICKED: boxClicked = now; boxClicks++; break;
        case FAR_AWAY:
            if (atEnd() && !world.walls.empty()) { way = {boxAt}; wayTo = boxAt; wayFound = now; lastFlight = 0; } // The last bit, next to a wall
            fly(boxAt.x, boxAt.y, true);
            break;
        case COVERED: { // By a ship passing by, or by something that lies on it. Another one first, then this one again.
            auto& c = hidden[box];
            c.first = now + 1500;
            bool patient = tries() >= 1000; // What lies under a base stays covered
            if (++c.second > (patient ? 8 : 3)) ignored[box] = now + (patient ? 20000 : 300000);
            box = 0;
            break;
        }
    }
    return true;
}

// ---- Looking around

void Autopilot::roam(const Wall& area) {
    auto& seen = squares[map];
    auto inside = [&](Spot s) { return s.x >= area.left - 1 && s.x <= area.right + 1 && s.y >= area.top - 1 && s.y <= area.bottom + 1; };
    auto square = [](Spot s) { return std::pair<int, int>{(int) (s.x / 1000), (int) (s.y / 1000)}; };
    if (roamSince && stoodAt > roamSince) { seen.blocked[square(roamTo)] = now + 15 * 60000; roamSince = 0; } // Something was in the way
    if (roamSince && inside(roamTo) && away(roamTo.x, roamTo.y) > 300 && !atEnd() && now - roamSince < 40000 && !nearMine(roamTo, roamTo, 420)) return fly(roamTo.x, roamTo.y);
    // Where it wasn't for the longest time, rather near, and rather where there was something before. Not into walls, or where no way leads to.
    auto open = [&](Spot s) { return inside(s) && isClear(world.walls, s, {s.x + 0.01, s.y}, 150) && !nearMine(s, s, 420); };
    for (int tries = 0; tries < 20; tries++) {
        double best = -1;
        for (int x = (int) (area.left / 1000); x <= (int) (area.right / 1000); x++)
            for (int y = (int) (area.top / 1000); y <= (int) (area.bottom / 1000); y++) {
                auto b = seen.blocked.find({x, y});
                if (b != seen.blocked.end() && now < b->second) continue;
                Spot middle = {std::clamp(x * 1000.0 + 500, area.left, area.right), std::clamp(y * 1000.0 + 500, area.top, area.bottom)}, s = middle;
                for (int i = 0; i < 8 && !open(s); i++) s = {middle.x + std::cos(i * 0.7854) * 350, middle.y + std::sin(i * 0.7854) * 350};
                if (!open(s)) continue;
                auto v = seen.visited.find({x, y});
                double age = v == seen.visited.end() ? 300 : std::min(300.0, (now - v->second) / 1000.0);
                auto f = seen.finds.find({x, y});
                double value = age * (1 + std::min(f == seen.finds.end() ? 0 : f->second, 5) * 0.4) / (away(s.x, s.y) + 2500);
                if (value > best) { best = value; roamTo = s; }
            }
        if (best < 0) break;
        if (reach(roamTo) >= 0) break;
        seen.blocked[square(roamTo)] = now + 15 * 60000;
    }
    roamSince = now;
    fly(roamTo.x, roamTo.y);
}
