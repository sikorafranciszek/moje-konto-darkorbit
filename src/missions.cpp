#include "missions.h"
#include "star_map.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

static bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }
static bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }
static std::string lower(std::string s) { for (char& c : s) c = (char) std::tolower((unsigned char) c); return s; } // Only English letters, that's enough for names

std::string cleanText(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '<') { size_t end = text.find('>', i); if (end != std::string::npos) { i = end; continue; } }
        out += (unsigned char) text[i] < 32 ? ' ' : text[i];
    }
    size_t from = out.find_first_not_of(' '), to = out.find_last_not_of(' ');
    return from == std::string::npos ? "" : out.substr(from, to - from + 1);
}

// ---- Names of npcs. Missions have them in the language of the game: "Zniszcz Boss-Mordonowie.", ships are like "..::{ Boss Mordon }::..".

static std::vector<std::string> words(const std::string& text) {
    std::vector<std::string> out;
    std::string word;
    for (size_t i = 0; i <= text.size(); i++) {
        unsigned char c = i < text.size() ? text[i] : ' ';
        if (std::isalnum(c) || c >= 128) { word += (char) c; continue; }
        if (word.size() > 5 && starts(lower(word), "uber")) { out.push_back("uber"); word = word.substr(4); } // UberStreuner
        if (!word.empty()) out.push_back(word);
        word.clear();
    }
    return out;
}

static std::string species(const std::string& word) {
    if (starts(word, "StreuneR")) return "streuneR"; // The only two that differ just by the size of a letter
    std::string w = lower(word);
    for (char& c : w) c = c == 'y' ? 'i' : c == 'c' ? 'k' : c;
    static const std::pair<const char*, const char*> KNOWN[] = {
        {"streuner", "streuner"}, {"lordakiu", "lordakium"}, {"lordaki", "lordakia"}, {"devolari", "devolarium"}, {"mordon", "mordon"},
        {"saimon", "saimon"}, {"siamon", "saimon"} /* The game has it wrong in one place */, {"sibelonit", "sibelonit"}, {"sibelonik", "sibelonit"}, {"sibelon", "sibelon"},
        {"kristallin", "kristallin"}, {"kristallon", "kristallon"}, {"protegit", "protegit"}, {"protegik", "protegit"}, {"kubikon", "cubikon"},
        {"interkeptor", "interceptor"}, {"barrakud", "barracuda"}, {"saboteur", "saboteur"}, {"annihilator", "annihilator"}, {"battlerai", "battleray"},
    };
    for (auto& k : KNOWN) if (starts(w, k.first)) return k.second;
    return "";
}

static bool isVariant(const std::string& word) {
    static const std::set<std::string> VARIANTS = {"boss", "uber", "aggro", "aider", "recruit", "blighted", "plagued", "emperor", "chaos", "deadly"};
    return VARIANTS.count(lower(word)) > 0;
}

static std::string letters(const std::string& text) {
    std::string out;
    for (unsigned char c : text) if (std::isalnum(c) || c >= 128) out += (char) std::tolower(c);
    return out;
}

std::string npcKey(const std::string& name) {
    std::string variants, found;
    bool plain = true;
    for (auto& w : words(name)) {
        std::string s = species(w);
        if (!s.empty() && found.empty()) found = s;
        else if (isVariant(w)) variants += lower(w) + " ";
        else if (w.size() > 4 || std::none_of(w.begin(), w.end(), [](unsigned char c) { return std::isdigit(c); })) plain = false; // Those in the galaxy gates end with the number of the wave
    }
    return found.empty() || !plain ? letters(name) : variants + found;
}

std::set<std::string> npcKeys(const std::string& text) {
    std::set<std::string> out;
    std::string variants;
    for (auto& w : words(text)) {
        std::string s = species(w);
        if (!s.empty()) out.insert(variants + s);
        if (s.empty() && isVariant(w)) variants += lower(w) + " ";
        else variants.clear();
    }
    return out;
}

// Seen by the bots, and known by players. Of the company's own maps the usual ones first.
std::vector<int> npcMaps(const std::string& key, int company) {
    std::string kind = key, variant;
    size_t space = key.rfind(' ');
    if (space != std::string::npos) { variant = key.substr(0, space); kind = key.substr(space + 1); }
    std::vector<int> out;
    auto own = [&](std::initializer_list<int> sectors) { for (int s : sectors) if (int m = starMap::id(std::to_string(company) + "-" + std::to_string(s))) out.push_back(m); };
    const int BATTLE = starMap::id("4-5"); // All of them are there except for cubikons and protegits, also as bosses and ubers
    if (variant == "uber") return kind == "protegit" ? out : std::vector<int>{BATTLE};
    if (kind == "battleray") return {BATTLE, starMap::id("4-4")};
    if (kind == "interceptor" || kind == "barracuda" || kind == "saboteur" || kind == "annihilator") return {starMap::id("5-3"), starMap::id("5-2"), starMap::id("5-1")};
    bool boss = variant == "boss";
    if (kind == "streuner") { if (boss) own({2}); else own({1, 2}); }
    else if (kind == "lordakia") own({2, 3, 4});
    else if (kind == "devolarium") own({3});
    else if (kind == "mordon" || kind == "saimon") own({3, 4});
    else if (kind == "sibelon") own({4});
    else if (kind == "sibelonit" || kind == "lordakium") own({5});
    else if (kind == "kristallin" || kind == "kristallon") { if (variant == "blighted") own({7}); else if (variant == "plagued") own({6}); else own({6, 7}); }
    else if (kind == "protegit" || kind == "cubikon") own({6});
    else if (kind == "streuneR") own({8});
    if (boss && !out.empty()) out.push_back(BATTLE);
    return out;
}

// ---- What a mission wants

bool Goal::isOn(int map) const { return maps.empty() || std::find(maps.begin(), maps.end(), map) != maps.end(); }

bool Goal::wants(const std::string& npc) const {
    if (kind != KILL) return false;
    if (npcs.empty() && unknown.empty()) return true;
    if (npcs.count(npcKey(npc))) return true;
    std::string name = letters(npc);
    return !unknown.empty() && name.size() >= 4 && unknown.find(name) != std::string::npos;
}

struct Area { bool known = true; std::vector<int> maps; }; // Not known: a place the bot can't get to, like a galaxy gate

static bool isPlace(const std::string& type) { return type == "MAP" || type == "MAP_DIVERSE" || type == "MISCELLANEOUS"; }

static std::vector<int> company(int which) {
    std::vector<int> out;
    for (int s = 1; s <= 8; s++) out.push_back(starMap::id(std::to_string(which) + "-" + std::to_string(s)));
    return out;
}

static std::vector<int> namedMaps(const std::string& text) { // Like "na mapie 1-5, 2-5, 3-5"
    std::vector<int> out;
    for (size_t i = 0; i + 2 < text.size(); i++) {
        auto part = [&](size_t at) { return at < text.size() && (std::isalnum((unsigned char) text[at]) || text[at] == '-' || (unsigned char) text[at] >= 128); };
        if ((i && part(i - 1)) || text[i + 1] != '-' || part(i + 3)) continue;
        if (int m = starMap::id(text.substr(i, 3))) out.push_back(m);
    }
    return out;
}

static Area areaOf(const Task& t, int own) {
    Area a;
    std::string text = lower(t.text);
    a.maps = namedMaps(t.text);
    if (!a.maps.empty()) return a;
    for (int s = 1; s <= 8; s++) if (has(text, ("x-" + std::to_string(s)).c_str())) {
        if (has(text, "wrogiej")) return {false, {}};
        for (int c : {own, own % 3 + 1, (own + 1) % 3 + 1}) a.maps.push_back(starMap::id(std::to_string(c) + "-" + std::to_string(s)));
        return a;
    }
    for (int c = 1; c <= 3; c++) if (has(text, (std::to_string(c) + "-x").c_str())) return {true, company(c)};
    if (has(text, "mapie rodzimej")) return {true, {starMap::id(std::to_string(own) + "-1")}};
    if (has(text, "map twojej firmy")) return {true, company(own)};
    return {false, {}};
}

namespace {
struct Planner {
    int own;
    const Mission& mission;
    MissionPlan plan;
    std::vector<Goal> later;

    void add(Goal::Kind kind, const Task& t, const Area& area, bool open) {
        Goal g;
        g.kind = kind;
        g.mission = mission.id;
        g.title = mission.title;
        g.text = t.text;
        g.done = t.done;
        g.goal = t.goal;
        g.maps = area.maps;
        fill(g, t);
        if (!area.known || (g.kind == Goal::KILL && g.maps.empty() && (!g.npcs.empty() || !g.unknown.empty())) || (g.kind == Goal::VISIT && g.maps.empty())) return manual(t);
        (open ? plan.goals : later).push_back(std::move(g));
    }

    void fill(Goal& g, const Task& t) {
        if (g.kind == Goal::KILL && t.type != "KILL_ANY") {
            g.npcs = npcKeys(t.text);
            if (g.npcs.empty() && starts(t.type, "KILL")) g.unknown = letters(t.text);
            if (g.maps.empty()) for (auto& n : g.npcs) for (int m : npcMaps(n, own)) if (std::find(g.maps.begin(), g.maps.end(), m) == g.maps.end()) g.maps.push_back(m);
        }
        for (auto& p : t.parts) if (p.type == "COORDINATES") { // "na współrzędnych 34/67.5", as the game shows them
            size_t digit = p.text.find_first_of("0123456789"), slash = p.text.find('/');
            if (digit == std::string::npos || slash == std::string::npos) continue;
            g.x = std::atof(p.text.c_str() + digit) * 100;
            g.y = std::atof(p.text.c_str() + slash + 1) * 100;
        }
    }

    void manual(const Task& t) {
        plan.manual.push_back(t.text.empty() ? t.type : t.text);
        plan.whole = false;
    }

    // Where they are and who has them is from the game's own guide. A Saimon leaves 40 of each of the first three and 2 of the others.
    void ore(const Task& t, const Area& area, bool open) {
        std::string text = lower(t.text);
        static const struct { const char* name; const char* box; std::initializer_list<int> sectors; std::set<std::string> drops; } ORES[] = {
            {"prometium", "ore_0", {1, 2, 3, 4}, {"streuner", "lordakia", "saimon"}},
            {"endurium", "ore_1", {1, 2, 3, 4}, {"streuner", "lordakia", "saimon"}},
            {"terbium", "ore_2", {2, 3, 4}, {"lordakia", "saimon"}},
            {"prometid", nullptr, {3, 4}, {"saimon"}},
            {"duranium", nullptr, {3, 4}, {"saimon"}},
        };
        for (auto& o : ORES) if (has(text, o.name)) {
            Area where = area;
            if (where.known && where.maps.empty()) for (int s : o.sectors) where.maps.push_back(starMap::id(std::to_string(own) + "-" + std::to_string(s)));
            size_t before = plan.goals.size() + later.size();
            add(Goal::COLLECT, t, where, open);
            if (plan.goals.size() + later.size() == before) return;
            Goal& g = (open ? plan.goals : later).back();
            g.boxes = {"FROM_SHIP"};
            if (o.box) g.boxes.insert(o.box);
            g.drops = o.drops;
            return;
        }
        manual(t);
    }

    void one(const Task& t, const Area& area, bool open) {
        const std::string& type = t.type;
        std::string text = lower(t.text);
        static const std::set<std::string> RULES = {"SAVE_AMMUNITION", "AVOID_DAMAGE", "AVOID_DAMAGE_NPCS", "AVOID_JUMP", "STEADINESS", "FUEL_SHORTAGE", "STAY_AWAY", "PREVENT", "IN_GROUP", "HONOR_NEGATIVE", "RESTRICT_AMMUNITION_KILL_NPC", "RESTRICT_AMMUNITION_KILL_PLAYER", "EXCLUDE_AMMUNITION_KILL_NPC"};
        static const std::set<std::string> NOTHING = {"TIMER", "REAL_TIME_DATE_HASTE", "AVOID_DEATH", "AVOID_KILL_PLAYERS", "AVOID_DAMAGE_PLAYERS", "EMPTY", "MULTIPLIER", "DURING_EVENT", "AMMUNITION", "DISTANCE", "COORDINATES", "HONOR_REDEMPTION"};
        if (RULES.count(type)) { plan.blockers.push_back(t.text); plan.whole = false; return; }
        if (type == "AVOID_KILL_NPC" || type == "AVOID_KILL_NPCS") {
            auto keys = npcKeys(t.text);
            if (keys.empty()) { plan.blockers.push_back(t.text); plan.whole = false; }
            plan.forbidden.insert(keys.begin(), keys.end());
            return;
        }
        if (t.finished() || NOTHING.count(type)) return;
        if (type == "HASTE" || type == "REAL_TIME_HASTE") { if (t.goal > 0) plan.hurry = plan.hurry > 0 ? std::min(plan.hurry, t.goal) : t.goal; return; }

        if (type == "KILL_NPC" || type == "KILL_NPCS") return add(Goal::KILL, t, area, open);
        if (type == "KILL_ANY") return add(Goal::KILL, t, area, open);
        if (type == "DAMAGE_NPCS") return has(text, "rakiet") && !has(text, "laser") ? manual(t) : add(Goal::KILL, t, area, open);
        if (type == "COLLECT" || type == "COLLECT_LOOT") return ore(t, area, open);
        if (type == "CARGO" || (type == "SALVAGE" && (!npcKeys(t.text).empty() || has(text, "zniszczonych statk")) && !has(text, "firmy"))) {
            size_t before = plan.goals.size() + later.size();
            add(Goal::KILL, t, area, open);
            if (plan.goals.size() + later.size() > before) (open ? plan.goals : later).back().boxes = {"FROM_SHIP"};
            return;
        }
        if (type == "COLLECT_BONUS_BOX") {
            add(Goal::COLLECT, t, area, open);
            auto& last = open ? plan.goals : later;
            if (area.known) last.back().boxes = {"BONUS_BOX"};
            return;
        }
        if (type == "VISIT_MAP" || type == "VISIT_MULTIPLE_MAPS") return add(Goal::VISIT, t, {true, namedMaps(t.text)}, open);
        if (type == "TRAVEL" || type == "ENDURANCE" || type == "COUNTDOWN") return add(Goal::STAY, t, area, open);
        if (type == "VISIT_QUEST_GIVER") return add(Goal::RETURN, t, {}, open);
        bool steps = type.rfind("KILL", 0) && type.rfind("DAMAGE", 0) && std::any_of(t.parts.begin(), t.parts.end(), [](const Task& p) { return !isPlace(p.type) && p.type != "COORDINATES" && p.type != "HASTE" && p.type != "TIMER"; });
        if (!steps) return manual(t);
        visit(t.parts, area, open); // Some of these, or one after another
    }

    void visit(const std::vector<Task>& tasks, const Area& above, bool open) {
        // The game lists the places twice: inside of what has to be done there, and again right after it
        auto repeated = [&](const Task& t) {
            for (auto& o : tasks) if (&o != &t) for (auto& p : o.parts) if (p.type == t.type && p.text == t.text) return true;
            return false;
        };
        Area area = above;
        const Task* place = nullptr;
        bool anything = false;
        for (auto& t : tasks) {
            if (repeated(t)) continue;
            if (!isPlace(t.type)) { anything = anything || (t.type != "TIMER" && t.type != "HASTE"); continue; }
            if (starts(lower(t.text), "nie maskuj")) continue;
            place = &t;
            area = areaOf(t, own);
        }
        if (place && !anything && !place->finished()) return add(Goal::VISIT, *place, area, open && place->open); // Only to be somewhere
        for (auto& t : tasks) {
            if (repeated(t) || isPlace(t.type)) continue;
            Area here = area;
            for (auto& p : t.parts) if (isPlace(p.type) && !starts(lower(p.text), "nie maskuj")) here = areaOf(p, own);
            one(t, here, open && t.open);
        }
    }
};
}

MissionPlan planMission(const Mission& mission, int company) {
    Planner p{company, mission};
    p.visit(mission.tasks, {}, true);
    // Later steps are closed until the ones before are done. When all are, that can't be right.
    if (p.plan.goals.empty()) p.plan.goals = p.later;
    else p.plan.later = p.later;
    if (!p.plan.blockers.empty()) p.plan.goals.clear();
    return p.plan;
}

// ---- Which one to take

double effortOf(const Goal& g) {
    if (g.kind == Goal::VISIT || g.kind == Goal::RETURN) return 0.3;
    double left = std::max(1.0, g.goal - g.done);
    if (g.kind == Goal::STAY) return g.goal > 0 ? left / 60 : 5; // Metres or seconds, it takes long either way
    if (g.kind == Goal::COLLECT) return g.boxes.count("BONUS_BOX") ? left * 0.15 : left / (g.boxes.size() > 1 ? 40 : 2) * 0.8; // What one ship leaves
    if (g.goal > 10000) return left / 1e6; // Damage, not ships
    static const std::map<std::string, double> SHIPS = {{"streuner", 0.4}, {"lordakia", 0.5}, {"saimon", 0.6}, {"mordon", 0.9}, {"devolarium", 2.5}, {"sibelon", 3}, {"sibelonit", 1}, {"lordakium", 4}, {"kristallin", 1},
        {"kristallon", 4}, {"streuneR", 0.7}, {"protegit", 1}, {"cubikon", 30}, {"battleray", 20}, {"interceptor", 0.7}, {"barracuda", 1}, {"saboteur", 1}, {"annihilator", 3}};
    double most = 0; // Minutes with flying around for the next one
    for (auto& n : g.npcs) {
        size_t space = n.rfind(' ');
        auto s = SHIPS.find(space == std::string::npos ? n : n.substr(space + 1));
        double each = s == SHIPS.end() ? 2 : s->second;
        if (starts(n, "boss")) each = each * 3 + 1; // Also rare
        if (starts(n, "uber")) each = each * 6 + 2;
        most = std::max(most, each);
    }
    return left * (most > 0 ? most : 0.5);
}

double cargoFor(const Goal& g) {
    if (g.drops.empty()) return 0;
    return std::max(0.0, g.goal - g.done) * (g.boxes.size() > 1 ? 2 : 62); // Some are found alone. With 2 of the rare ones come 120 of the others.
}
