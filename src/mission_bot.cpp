#include "mission_bot.h"
#include <algorithm>
#include <cctype>
#include <cmath>

static const int TABS[] = {0}; // Only the normal ones, as the user wants. Then there are challenges, daily, weekly and those of events.

static std::string number(double v) { return std::to_string((long long) std::floor(v + 0.0001)); }

static bool isOre(const std::string& look, const std::string& ore) { return look.rfind(ore, 0) == 0 && (look.size() == ore.size() || !std::isdigit((unsigned char) look[ore.size()])); }

bool MissionBot::isNormal(int id) { // By the numbers that the game gives them. Challenges are below 1000, daily 3xxxxx, events 501xxx, weekly 6xxxxx.
    return (id >= 10000 && id < 300000) || (id >= 400000 && id < 500000) || (id >= 502000 && id < 503000);
}

bool MissionBot::isAllowed(int map) const {
    int owner = starMap::name(map)[0] - '0';
    return settings.foreign || owner == company() || owner > 3;
}

bool MissionBot::isHopeless(const Goal& g) const {
    return g.kind == Goal::KILL && !g.npcs.empty() && std::all_of(g.npcs.begin(), g.npcs.end(), [&](const std::string& n) { return tooHard.count(n) > 0; });
}

// ---- What there is to do

void MissionBot::readMissions() {
    if (missionsRead && now - missionsRead < (atDesk || (lastTouch && now - lastTouch < 6000) ? 0u : 700u)) return;
    missionsRead = now;
    ship.read(missions);
    if (!missions.known) return;
    if (!known) known = now;
    for (auto& m : missions.accepted) {
        auto& a = mine[m.id];
        a.mission = m;
        if (a.mission.title.empty()) a.mission.title = m.tasks.empty() ? "Misja" : m.tasks[0].text; // The game only knows the name once it was shown
        a.missing = 0;
        if (!a.since) a.since = now;
        if (!m.completed) a.counted = false; // Taken once more
    }
    for (auto it = mine.begin(); it != mine.end();) {
        auto& a = it->second;
        bool there = std::any_of(missions.accepted.begin(), missions.accepted.end(), [&](const Mission& m) { return m.id == it->first; });
        if (!there && !a.missing) a.missing = now;
        bool gone = !there && now - a.missing > 3000; // Around a jump the list may be empty for a moment
        if (a.counted || (!a.mission.completed && !gone)) { if (gone) it = mine.erase(it); else ++it; continue; }
        // The last step isn't always seen before it's gone
        double left = 0, last = now - lastTaken < 12000 ? 45 : 0; // One box may have had all that was missing
        for (auto& g : a.plan.goals) if (g.kind == Goal::KILL || g.goal - g.done > last) left += std::max(0.0, g.goal - g.done); // More ore than one piece comes at once
        if (a.mission.completed || (a.hadGoals && left <= 1 && a.plan.later.empty() && a.plan.manual.empty())) { completed++; note("Ukończona misja: " + a.mission.title); }
        else note("Misja przerwana: " + a.mission.title);
        newPlaces = true;
        if (freePlaces >= 0) freePlaces++;
        putAside.erase(it->first);
        if (gone) { it = mine.erase(it); continue; }
        a.counted = true; // It may stay in the list for a while
        ++it;
    }
}

void MissionBot::plan() {
    for (auto& entry : mine) {
        auto& a = entry.second;
        a.plan = planMission(a.mission, company());
        a.hadGoals = a.hadGoals || !a.plan.goals.empty();
        a.aside.clear();
        auto put = putAside.find(entry.first);
        if (a.counted) a.aside = "zrobiona";
        else if (put != putAside.end()) a.aside = put->second;
        else if (!isNormal(entry.first)) a.aside = "do zrobienia ręcznie, bot robi tylko normalne misje";
        else if (!a.plan.blockers.empty()) a.aside = "bot nie dopilnuje warunku: " + a.plan.blockers[0];
        else if (a.plan.goals.empty()) a.aside = a.plan.manual.empty() ? "nie wiem, co w niej zrobić" : "do zrobienia ręcznie: " + a.plan.manual[0];
        else if (isFull() && std::all_of(a.plan.goals.begin(), a.plan.goals.end(), [](const Goal& g) { return !g.drops.empty(); })) a.aside = "do zrobienia ręcznie: ładownia jest pełna, sprzedaj rudę";
        else {
            bool hard = false, foreign = false, can = false;
            for (auto& g : a.plan.goals) {
                bool h = isHopeless(g), f = !g.maps.empty() && std::none_of(g.maps.begin(), g.maps.end(), [&](int m) { return isAllowed(m); });
                hard = hard || h;
                foreign = foreign || f;
                can = can || (!h && !f);
            }
            if (!can) a.aside = hard ? "za silny przeciwnik" : foreign ? "tylko na mapach innych firm" : "";
        }
    }
}

std::vector<const Goal*> MissionBot::goals(bool passive) const {
    std::vector<const Goal*> out;
    for (auto& a : mine) if (a.second.aside.empty() && !a.second.missing)
        for (auto& g : a.second.plan.goals) {
            bool possible = g.maps.empty() || std::any_of(g.maps.begin(), g.maps.end(), [&](int m) { return isAllowed(m); });
            if (possible && !isHopeless(g) && isPassive(g) == passive) out.push_back(&g);
        }
    return out;
}

void MissionBot::describe() {
    cards.clear();
    for (auto& entry : mine) {
        auto& a = entry.second;
        Card c{entry.first, a.mission.title, a.aside, false, {}};
        std::string where;
        for (auto& g : a.plan.goals) {
            c.rows.push_back({g.text, std::min(g.done, g.goal), g.goal, false});
            if (a.aside.empty() && goalMap && g.isOn(goalMap)) c.active = true;
            if (g.maps.empty() || !where.empty()) continue;
            for (int m : g.maps) if (isAllowed(m) && where.find(starMap::name(m)) == std::string::npos) where += (where.empty() ? "" : ", ") + starMap::name(m);
        }
        for (auto& g : a.plan.later) c.rows.push_back({g.text, g.done, g.goal, false});
        for (auto& t : a.plan.manual) c.rows.push_back({t + " (ręcznie)", 0, 0, false});
        if (c.state.empty()) c.state = c.active ? "teraz, " + starMap::name(goalMap) : where.empty() ? "przy okazji" : where;
        cards.push_back(std::move(c));
    }
    std::stable_sort(cards.begin(), cards.end(), [](const Card& a, const Card& b) { return a.active > b.active; });
}

void MissionBot::look() {
    if (hurting()) usefulUntil = now + USEFUL;
    readMissions();
    plan();
    describe();
}

void MissionBot::entered() {
    usefulUntil = now + USEFUL;
    giverSince = lastTouch = visitSince = visitBegan = 0;
    touches = 0;
    atDesk = leaving = false;
}

void MissionBot::work() {
    if (!missions.known) {
        say("Czytam misje z gry");
        if (now - arrived > 60000 && !known) finish("Nie mogę odczytać misji z gry.");
        return;
    }
    if (missions.desk.open) deskSeen = now;
    if (deskSince && !missions.desk.open) { // It was open, and now it's closed. Or it's only being drawn again.
        if (now - deskSeen < 700) return;
        deskSince = 0;
        deskVisited = now;
        newPlaces = cutShort;
        atDesk = leaving = cutShort = false;
    }
    if (!missions.desk.open && std::any_of(mine.begin(), mine.end(), [](auto& a) { return a.second.missing > 0; })) return say("Sprawdzam misje"); // Whether it's done, in a moment
    auto todo = goals(false);
    auto returning = std::find_if(todo.begin(), todo.end(), [](const Goal* g) { return g->kind == Goal::RETURN; });
    bool back = returning != todo.end();
    todo.erase(std::remove_if(todo.begin(), todo.end(), [](const Goal* g) { return g->kind == Goal::RETURN; }), todo.end());

    // When there's nothing else to do, but also when it's on the way and something may be free
    bool rested = !deskVisited || now - deskVisited > 180000;
    bool passing = settings.take && newPlaces && freePlaces != 0 && desk() && !isBad(map) && rested;
    if (missions.desk.open || passing) return visitDesk();
    if (todo.empty() && back) {
        if (!backSince) backSince = now;
        if (deskVisited <= backSince) return visitDesk();
        if (now - deskVisited < 5000) return say("Sprawdzam misje");
        putAside[(*returning)->mission] = "gra nie zalicza powrotu do Kontroli misji"; // It was there for it
        backSince = 0;
        return;
    }
    if (todo.empty() && settings.take) {
        // When there was nothing more to take, there won't be until something is done
        if (!deskVisited || newPlaces || now - deskVisited > 15 * 60000) return visitDesk();
        todo = goals(true);
        if (todo.empty()) return finish(mine.empty() ? "Nie ma już misji, które umiem zrobić." : "Zostały tylko misje, których nie umiem zrobić.");
    }
    if (todo.empty()) todo = goals(true);
    if (todo.empty()) return finish(mine.empty() ? "Nie ma przyjętych misji." : "Zostały tylko misje, których nie umiem zrobić.");
    atDesk = false;

    // Those that have to be done in time go first
    std::vector<const Goal*> urgent;
    for (auto* g : todo) {
        auto& a = mine[g->mission];
        bool possible = a.plan.hurry > 0 && now - a.since < a.plan.hurry * 1000;
        if (possible && (g->maps.empty() || std::any_of(g->maps.begin(), g->maps.end(), [&](int m) { return isAllowed(m) && !looksEmpty(m); }))) urgent.push_back(g);
    }
    int to = chooseMap(urgent.empty() ? todo : urgent);
    if (to != goalMap) {
        goalMap = to;
        usefulUntil = now + USEFUL;
        visitSince = visitBegan = 0;
        note("Mapa do misji: " + starMap::name(to));
        describe();
    }
    if (map != goalMap) return travel(goalMap);
    doHere(todo);
}

// ---- Where to go

int MissionBot::chooseMap(const std::vector<const Goal*>& todo) {
    double progress = 0;
    for (auto* g : todo) progress += g->done;
    if (progress != lastProgress) usefulUntil = now + USEFUL;
    lastProgress = progress;
    if (map != goalMap) usefulUntil = now + USEFUL;
    auto somethingAt = [&](int m) { return std::any_of(todo.begin(), todo.end(), [&](const Goal* g) { return !g->maps.empty() && g->isOn(m); }); };
    if (goalMap && map == goalMap && now > usefulUntil && somethingAt(goalMap)) {
        note("Na " + starMap::name(goalMap) + " nic nie znalazłem, szukam dalej");
        emptyMaps[goalMap] = now + 15 * 60000;
        usefulUntil = now + USEFUL;
    }
    for (int round = 0; round < 2; round++) {
        if (goalMap && somethingAt(goalMap) && isAllowed(goalMap) && !looksEmpty(goalMap)) return goalMap; // What's begun first
        int best = 0;
        double least = 0;
        for (auto* g : todo) for (int m : g->maps) {
            if (!isAllowed(m) || looksEmpty(m)) continue;
            double length = starMap::distance(map, me.x, me.y, m, company());
            if (length < 0) continue;
            auto together = std::count_if(todo.begin(), todo.end(), [&](const Goal* o) { return !o->maps.empty() && o->isOn(m); });
            length = (length + 1000) / (1 + 0.15 * (together - 1)); // The nearest, unless there's much more to do on another one
            if (!best || length < least) { best = m; least = length; }
        }
        if (best) return best;
        if (std::all_of(todo.begin(), todo.end(), [](const Goal* g) { return g->maps.empty(); })) break;
        emptyMaps.clear(); // Looked everywhere, so once again
    }
    // Only what can be done anywhere: where there's enough to shoot at
    int home = starMap::id(std::to_string(company()) + "-3");
    return goalMap && goalMap == map ? goalMap : home ? home : map;
}

// ---- Doing it

bool MissionBot::needsBox(const Thing& t) const {
    if ((t.kind != "Box" && t.kind != "Ore") || t.taken) return false; // The game keeps ores apart from boxes
    if (t.look == "FROM_SHIP" && std::none_of(wrecks.begin(), wrecks.end(), [&](auto& w) { return now - w.second < 180000 && std::hypot(w.first.x - t.x, w.first.y - t.y) < 500; })) return false;
    bool full = isFull();
    for (auto& a : mine) if (a.second.aside.empty()) for (auto& g : a.second.plan.goals)
        if (!g.boxes.empty() && g.isOn(map)) for (auto& b : g.boxes) if (isOre(t.look, b) && (b == "BONUS_BOX" ? t.look == b : !full)) return true;
    return false;
}

void MissionBot::doHere(const std::vector<const Goal*>& todo) {
    std::vector<const Goal*> here;
    for (auto* g : todo) if (g->isOn(map)) here.push_back(g);

    if (take([&](const Thing& t) { return needsBox(t); })) return say("Zbieram do misji");

    // The nearest one that's wanted, and that nobody else shoots at
    const Thing* prey = nullptr;
    for (auto& t : world.things) {
        if (!isNpc(t) || isSpared(t.id) || someoneElses(t) || tooStrong(t.name)) continue;
        if (std::none_of(here.begin(), here.end(), [&](const Goal* g) { return g->wants(t.name) || (!isFull() && g->hunts(t.name)); })) continue;
        if (!prey || away(t.x, t.y) < away(prey->x, prey->y)) prey = &t;
    }
    if (prey) return aim(*prey);

    for (auto* g : here) if (g->kind == Goal::VISIT) {
        bool there = g->x < 0 || away(g->x, g->y) <= 80;
        if (!visitBegan) visitBegan = now;
        if (there && !visitSince) visitSince = now;
        if ((visitSince && now - visitSince > 120000) || now - visitBegan > 15 * 60000) { // It should have counted
            note("Gra nie zalicza misji: " + g->title);
            putAside[g->mission] = "do zrobienia ręcznie: " + g->text;
            visitSince = visitBegan = 0;
            return;
        }
        if (!there) {
            say("Lecę w miejsce z misji");
            return fly(g->x, g->y, true);
        }
        say("Jestem w miejscu z misji");
        if (here.size() == 1) return;
    }
    const Goal* first = here.empty() ? nullptr : here.front();
    say(first && first->kind == Goal::STAY ? "Latam do misji: " + first->text : first ? "Szukam: " + first->text : "Szukam");
    roam({800, 800, world.width - 800.0, world.height - 800.0});
}

bool MissionBot::isWanted(const std::string& name) const {
    for (auto& a : mine) if (a.second.aside.empty()) for (auto& g : a.second.plan.goals) if (!isPassive(g) && g.wants(name)) return true;
    return false;
}

bool MissionBot::tooStrong(const std::string& name) const {
    std::string key = npcKey(name);
    if (tooHard.count(key)) return true;
    for (auto& a : mine) if (!a.second.counted && a.second.plan.forbidden.count(key)) return true; // Whatever the others want
    for (auto& a : mine) if (a.second.aside.empty()) {
        for (auto& g : a.second.plan.goals) if (!isPassive(g) && g.hunts(name)) return false;
    }
    return Autopilot::tooStrong(name);
}

void MissionBot::destroyed(const std::string& name) {
    defeats[npcKey(name)] = 0;
    wrecks.push_back({targetPlace(), now});
    if (wrecks.size() > 12) wrecks.erase(wrecks.begin());
    for (auto& a : mine) for (auto& g : a.second.plan.goals) if (g.hunts(name)) usefulUntil = now + USEFUL; // Others that only attacked don't count
}

void MissionBot::beaten(const std::string& name) {
    if (name.empty()) return;
    std::string key = npcKey(name);
    if (++defeats[key] < 3 || tooHard.count(key)) return;
    tooHard.insert(key);
    note(name + " jest za silny, odpuszczam misje z nim");
}

// ---- Mission control

const Thing* MissionBot::desk() const {
    for (auto& t : world.things) if (isMissionControl(t)) return &t;
    return nullptr;
}

int MissionBot::nearestDesk() const {
    int best = 0;
    double least = 0;
    for (const char* sector : {"-1", "-4", "-5", "-8"}) { // The maps that have one
        int m = starMap::id(std::to_string(company()) + sector);
        if (!m || isBad(m)) continue;
        double length = starMap::distance(map, me.x, me.y, m, company());
        if (length >= 0 && (!best || length < least)) { best = m; least = length; }
    }
    return best;
}

void MissionBot::giveUpDesk() {
    badDesks[map] = now + 60 * 60000;
    deskMap = touches = 0;
    giverSince = 0;
}

void MissionBot::visitDesk() {
    if (missions.desk.open) {
        touches = 0;
        if (!deskSince) { deskSince = now; looked.clear(); for (auto& o : offers) o.second.there = false; shownTab = -1; accepting = 0; leaving = false; picks = 0; }
        atDesk = true;
        return review();
    }
    const Thing* giver = desk();
    if (giver) giverSince = 0;
    if (!giver || isBad(map)) {
        if (!deskMap || isBad(deskMap)) deskMap = nearestDesk();
        if (!deskMap) return finish("Nie mogę otworzyć okna Kontroli misji.");
        if (map != deskMap) {
            return travel(deskMap);
        }
        say("Szukam Kontroli misji");
        if (!giverSince) giverSince = now;
        if (now - giverSince < 4000) return;
        if (now - giverSince > 180000) return giveUpDesk();
        return roam({800, 800, world.width - 800.0, world.height - 800.0});
    }
    double distance = away(giver->x, giver->y);
    if (distance > 400) {
        say("Lecę do Kontroli misji");
        double part = 250 / distance;
        return fly(giver->x + (me.x - giver->x) * part, giver->y + (me.y - giver->y) * part, true);
    }
    say("Otwieram okno misji");
    if (lastTouch && now - lastTouch < 3500) return; // The ship flies up to it, and then it opens
    if (++touches > 12) return giveUpDesk();
    lastTouch = now;
    Spot at = {giver->x, giver->y}; // The touch looks at everything again
    if (ship.touch(world, giver->id) == CLICKED) return;
    double angle = touches * 1.3; // From another side it may be free
    fly(at.x + std::cos(angle) * 260, at.y + std::sin(angle) * 260);
}

void MissionBot::leaveDesk() {
    say("Zamykam okno misji");
    leaving = true;
    if (now - lastPick < 1200) return;
    lastPick = now;
    if (++picks > 60) return finish("Okno misji nie chce się zamknąć. Zamknij je w zakładce Gra i kliknij Start.");
    if (missions.desk.close.shown) ship.clickAt(missions.desk.close.midX(), missions.desk.close.midY());
}

bool MissionBot::showTab(int tab) {
    MissionDesk& d = missions.desk;
    if (d.tab == tab) { tabTries = 0; return true; }
    if (tab >= (int) d.tabs.size() || now - lastPick < 900) return false;
    lastPick = now;
    tabTries++;
    ship.clickAt(d.tabs[tab].midX(), d.tabs[tab].midY());
    return false;
}

bool MissionBot::select(int id) {
    MissionDesk& d = missions.desk;
    if (d.selected == id && d.details.id == id && !d.details.tasks.empty()) { picks = 0; return true; }
    auto at = std::find_if(d.offers.begin(), d.offers.end(), [&](const MissionOffer& o) { return o.id == id; });
    if (at == d.offers.end()) return false;
    auto row = d.rows.find(id);
    if (row != d.rows.end() && row->second.midY() > d.list.y + 8 && row->second.midY() < d.list.y + d.list.height - 8) {
        if (pickedOne == id && now - lastPick < 1500) return false; // The details come a moment later
        pickedOne = id;
        lastPick = now;
        picks++;
        ship.clickAt(d.list.x + d.list.width * 0.4, row->second.midY());
        return false;
    }
    if (now - lastPick < 130) return false;
    lastPick = now;
    picks++;
    double height = d.rows.empty() ? 35 : std::max(20.0, d.rows.begin()->second.height);
    double length = (at - d.offers.begin() + 0.5) * height - d.list.height / 2 - d.scrolled;
    if (row != d.rows.end()) length = row->second.midY() - d.list.midY();
    int steps = std::clamp((int) std::lround(std::fabs(length) / 100), 1, 12);
    ship.scroll(d.list.midX(), d.list.midY(), length > 0 ? steps * 120 : -steps * 120);
    return false;
}

// Minutes it takes, roughly. Flying to a map counts less when there's something to do anyway.
double MissionBot::cost(const MissionPlan& p) const {
    double minutes = 0;
    std::set<int> been;
    for (auto& a : mine) if (a.second.aside.empty()) for (auto& g : a.second.plan.goals) for (int m : g.maps) been.insert(m);
    for (auto* list : {&p.goals, &p.later}) for (auto& g : *list) {
        minutes += effortOf(g);
        double least = -1;
        for (int m : g.maps) {
            if (!isAllowed(m)) continue;
            double length = starMap::distance(map, me.x, me.y, m, company()) / 24000;
            if (been.count(m)) length *= 0.2;
            if (length >= 0 && (least < 0 || length < least)) least = length;
        }
        if (least > 0) minutes += least;
        for (int m : g.maps) if (isAllowed(m)) been.insert(m);
    }
    return minutes;
}

int MissionBot::bestOffer() const {
    int best = 0;
    double least = 0, place = world.maxCargo - world.cargo;
    for (auto& a : mine) if (a.second.aside.empty()) for (auto& g : a.second.plan.goals) place -= cargoFor(g);
    for (auto& entry : offers) {
        auto& o = entry.second;
        if (!o.can || !o.there || refused.count(entry.first) || mine.count(entry.first)) continue;
        bool possible = true;
        for (auto* list : {&o.plan.goals, &o.plan.later}) for (auto& g : *list)
            if (isHopeless(g) || (!g.maps.empty() && std::none_of(g.maps.begin(), g.maps.end(), [&](int m) { return isAllowed(m); }))) possible = false;
        double needs = 0;
        for (auto* list : {&o.plan.goals, &o.plan.later}) for (auto& g : *list) needs += cargoFor(g);
        if (!possible || (needs > 0 && world.maxCargo > 0 && needs > place)) continue;
        double minutes = cost(o.plan);
        if (o.plan.hurry > 0 && minutes * 60 * 1.5 > o.plan.hurry) continue; // It would run out of time
        if (o.plan.hurry > 0) minutes += 30;
        if (!best || minutes < least) { best = entry.first; least = minutes; }
    }
    return best;
}

void MissionBot::review() {
    MissionDesk& d = missions.desk;
    if (now - deskSince > 6 * 60000) { // Something is wrong, but maybe not the next time
        if (!leaving && ++longReviews < 3) cutShort = true;
        return leaveDesk();
    }
    if (leaving) return leaveDesk();
    // Nothing on the map can be clicked now, not even who shoots at us
    if (std::any_of(world.things.begin(), world.things.end(), [&](const Thing& t) { return defends() && isToFight(t); })) return uncover();
    if (now - deskSince < 700) return say("Otwieram okno misji"); // It opens with an animation
    if (d.freePlaces >= 0 && std::count(std::begin(TABS), std::end(TABS), d.tab)) freePlaces = d.freePlaces; // The others have places of their own
    if (!settings.take) return leaveDesk();
    if (freePlaces == 0 && !accepting) {
        note("Nie ma wolnych miejsc na misje");
        return leaveDesk();
    }

    // First what they all want
    for (int tab : TABS) if (!looked.count(tab)) {
        if (tabTries > 4 || (tab >= (int) d.tabs.size() && now - deskSince > 3000)) { looked.insert(tab); tabTries = 0; return; }
        if (!showTab(tab)) return say("Przeglądam misje");
        if (shownTab != tab) { shownTab = tab; tabSince = now; }
        if (now - tabSince < 700) return; // The list comes a moment after the tab
        // The one that's shown is read, and the next one clicked right away
        bool listed = std::any_of(d.offers.begin(), d.offers.end(), [&](const MissionOffer& o) { return o.id == d.selected; });
        if (listed && d.details.id == d.selected && !d.details.tasks.empty() && !offers.count(d.selected)) {
            MissionPlan p = planMission(d.details, company());
            offers[d.selected] = {d.details.title, p, tab, p.whole && !p.goals.empty(), false};
            picks = 0;
        }
        int all = 0, known = 0, next = 0;
        for (auto& o : d.offers) if (o.available) {
            auto it = offers.find(o.id);
            all++;
            if (it != offers.end()) { known++; it->second.there = true; }
            else if (!next) next = o.id;
        }
        if (d.offers.empty() && now - tabSince < 2500) return say("Przeglądam misje"); // Not there yet, or there are none
        if (!next) { looked.insert(tab); return; }
        status = "Czytam misje: " + number(known + 1) + " z " + number(all);
        if (picks > 40) { offers[next] = {"", {}, tab, false, false}; picks = 0; return; }
        select(next);
        return;
    }

    if (accepting) {
        if (mine.count(accepting)) {
            accepted++;
            note("Przyjęta misja: " + offers[accepting].title);
            if (freePlaces > 0) freePlaces--;
            accepting = 0;
            plan();
        } else if (now - acceptedAt > 4000) {
            note("Gra nie dała przyjąć misji: " + offers[accepting].title);
            refused.insert(accepting);
            accepting = 0;
        }
        return;
    }
    int id = bestOffer();
    if (!id) return leaveDesk();
    auto& offer = offers[id];
    say("Biorę misję: " + offer.title);
    if (tabTries > 4 || picks > 40) { refused.insert(id); tabTries = picks = 0; return; }
    if (!showTab(offer.tab)) return;
    auto there = std::find_if(d.offers.begin(), d.offers.end(), [&](const MissionOffer& o) { return o.id == id; });
    if (there == d.offers.end() || !there->available) {
        if (now - lastPick > 1500) refused.insert(id); // Not any more
        return;
    }
    if (!select(id)) return;
    if (!d.accept.shown || now - lastPick < 250) { if (now - lastPick > 3000) refused.insert(id); return; }
    accepting = id;
    acceptedAt = lastPick = now;
    ship.clickAt(d.accept.midX(), d.accept.midY());
}
