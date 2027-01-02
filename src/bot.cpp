#include "bot.h"
#include "pilot.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <thread>

struct Bot::Shared {
    explicit Shared(int pilot) : reader(pilot) {}
    std::atomic<bool> end{false}, on{false}, fresh{false};
    SharedReader reader;
    std::mutex lock; // For what's below
    BotSettings settings;
    bool changed = false;
    int loads = 0;
    std::string why;
    // What the bot does, for the screen
    bool started = false;
    std::string status, finished;
    BotSettings::Job job = BotSettings::PALLADIUM;
    double counts[3] = {}; // Palladium: collected, sold, trips. Missions: done, taken, ships destroyed. Boxes: collected, how often it can still hide, destroyed.
    std::vector<MissionBot::Card> cards;
    int target = 0;
    ULONGLONG seconds = 0;
    std::vector<Spot> way;
    std::deque<std::string> news;
};

static std::string text(const std::string& s) { // For json. Bytes of utf-8 stay as they are.
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (c >= 32) out += (char) c;
    }
    return out + "\"";
}

static std::string number(double v) { char t[40]; snprintf(t, sizeof t, "%.0f", std::isfinite(v) ? v : 0.0); return t; }

enum Mark { GATE, NPC, FRIEND, ENEMY, PALLADIUM, BOX, STATION, STRANGER, MINE, CONTROL, BONUS, SUN }; // An enemy shoots at us, a stranger is only of another company

static std::string describe(const World& w, int pilot, Bot::Shared& s, bool walls) {
    std::lock_guard<std::mutex> g(s.lock);
    std::string out = "{\"t\":\"bot\",\"on\":" + std::string(s.on ? "true" : "false");
    out += ",\"map\":" + text(w.map ? starMap::name(w.map) : "") + ",\"w\":" + number(w.width) + ",\"h\":" + number(w.height);
    const Thing* me = w.find(pilot);
    if (me) {
        out += ",\"me\":[" + number(me->x) + "," + number(me->y) + "," + number(me->hp) + "," + number(me->maxHp) + "," + number(me->shield) + "," + number(me->maxShield) + "],\"speed\":" + number(me->speed) + ",\"name\":" + text(me->name);
        if (me->hidden) out += ",\"hidden\":true";
        if (me->goalX || me->goalY) out += ",\"goal\":[" + number(me->goalX) + "," + number(me->goalY) + "]";
    }
    out += ",\"things\":[";
    bool first = true;
    for (auto& t : w.things) {
        if (t.id == pilot) continue;
        int mark = -1;
        std::string name;
        if (t.kind == "Portal") {
            mark = GATE;
            for (auto& gate : starMap::gates(w.map)) if (std::hypot(gate.x - t.x, gate.y - t.y) < 500) name = starMap::name(gate.to);
        } else if (t.kind == "Ship") mark = Palladium::isNpc(t) ? NPC : t.attacks == pilot ? ENEMY : me && Palladium::isEnemy(t, *me) ? STRANGER : FRIEND;
        else if (Palladium::isMine(t)) mark = MINE;
        else if (MissionBot::isMissionControl(t)) mark = CONTROL;
        else if (Palladium::isPalladium(t)) mark = PALLADIUM;
        else if (t.kind == "Box") {
            const CollectorSettings& b = s.settings.boxes;
            auto which = s.settings.job == BotSettings::BOXES ? Collector::which(t) : Collector::NONE;
            mark = (which == Collector::BONUS && b.bonus) || (which == Collector::OTHER && b.others) ? BONUS : which == Collector::SUN && b.sun ? SUN : BOX;
        }
        else if (t.look.rfind("refinery", 0) == 0 || t.look.rfind("station_", 0) == 0 || t.look.rfind("headquarters", 0) == 0) mark = STATION;
        if (mark < 0) continue;
        out += (first ? "[" : ",[") + std::to_string(mark) + "," + number(t.x) + "," + number(t.y) + "," + std::to_string(t.id) + (name.empty() ? "" : "," + text(name)) + "]";
        first = false;
    }
    out += "],\"cargo\":[" + number(w.cargo) + "," + number(w.maxCargo) + "],\"seconds\":" + std::to_string(s.seconds);
    if (walls) {
        out += ",\"walls\":[";
        for (size_t i = 0; i < w.walls.size(); i++) out += (i ? ",[" : "[") + number(w.walls[i].left) + "," + number(w.walls[i].top) + "," + number(w.walls[i].right) + "," + number(w.walls[i].bottom) + "]";
        out += "]";
    }
    if (s.on && !s.way.empty()) {
        out += ",\"way\":[";
        for (size_t i = 0; i < s.way.size(); i++) out += (i ? ",[" : "[") + number(s.way[i].x) + "," + number(s.way[i].y) + "]";
        out += "]";
    }
    if (s.started) {
        out += ",\"finished\":" + text(s.finished) + ",\"status\":" + text(s.status) + ",\"job\":" + std::to_string(s.job) + ",\"counts\":[" + number(s.counts[0]) + "," + number(s.counts[1]) + "," + number(s.counts[2]) + "]";
        if (s.on && s.target) out += ",\"target\":" + std::to_string(s.target);
        out += ",\"cards\":[";
        for (size_t i = 0; i < s.cards.size(); i++) {
            auto& c = s.cards[i];
            out += (i ? ",[" : "[") + text(c.title) + "," + text(c.state) + "," + (c.active ? "1" : "0") + ",[";
            for (size_t k = 0; k < c.rows.size(); k++) out += (k ? ",[" : "[") + text(c.rows[k].text) + "," + number(c.rows[k].done) + "," + number(c.rows[k].goal) + "]";
            out += "]]";
        }
        out += "]";
    }
    out += ",\"news\":[";
    for (size_t i = 0; i < s.news.size(); i++) out += (i ? "," : "") + text(s.news[i]);
    return out + "]}";
}

// The bot itself. A click or a look around takes it a moment, so what's on the screen comes from the other thread.
static void fly(std::shared_ptr<Bot::Shared> s, HWND flash, int pilot, Bot::Stopped stopped) {
    Pilot ship(flash, pilot, s->reader);
    std::unique_ptr<Autopilot> bot;
    Palladium* palladium = nullptr;
    MissionBot* missions = nullptr;
    Collector* boxes = nullptr;
    ULONGLONG worked = 0, last = 0;
    for (; !s->end && IsWindow(flash); Sleep(!s->on ? 100 : bot && bot->hurries() ? 40 : 150)) {
        ULONGLONG now = GetTickCount64();
        if (s->fresh.exchange(false)) {
            std::lock_guard<std::mutex> g(s->lock);
            auto add = [s](const std::string& line) {
                SYSTEMTIME t;
                GetLocalTime(&t);
                char time[16];
                snprintf(time, sizeof time, "%02d:%02d ", t.wHour, t.wMinute);
                s->news.push_front(time + line);
                if (s->news.size() > 40) s->news.pop_back();
            };
            auto log = [s, add](const std::string& line) { std::lock_guard<std::mutex> g(s->lock); add(line); };
            palladium = nullptr;
            missions = nullptr;
            boxes = nullptr;
            s->job = s->settings.job;
            if (s->job == BotSettings::BOXES) bot.reset(boxes = new Collector(ship, pilot, s->settings.forBoxes(), log));
            else if (s->job == BotSettings::MISSIONS) bot.reset(missions = new MissionBot(ship, pilot, s->settings.forMissions(), log));
            else bot.reset(palladium = new Palladium(ship, pilot, s->settings.palladium, log));
            s->cards.clear();
            s->news.clear();
            bot->loads = s->loads;
            if (s->loads) add("Gra wczytana od nowa. " + s->why);
            s->started = true;
            worked = 0;
            last = now;
        }
        if (s->on && bot) {
            {
                std::lock_guard<std::mutex> g(s->lock);
                if (s->changed && palladium) palladium->settings = s->settings.palladium;
                if (s->changed && missions) missions->settings = s->settings.forMissions();
                if (s->changed && boxes) boxes->settings = s->settings.forBoxes();
                s->changed = false;
            }
            bot->tick();
            worked += now - last;
            bool ended = !bot->finished.empty();
            {
                std::lock_guard<std::mutex> g(s->lock);
                s->status = bot->status;
                s->finished = bot->finished;
                s->target = bot->target;
                if (palladium) { s->counts[0] = palladium->collected; s->counts[1] = palladium->sold; s->counts[2] = palladium->trips; }
                if (missions) { s->counts[0] = missions->completed; s->counts[1] = missions->accepted; s->counts[2] = missions->kills; s->cards = missions->cards; }
                if (boxes) { s->counts[0] = boxes->collected; s->counts[1] = boxes->cloaks; s->counts[2] = boxes->deaths; }
                s->seconds = worked / 1000;
                s->way = bot->way;
            }
            if (ended && s->on.exchange(false)) stopped(bot->finished, bot->again);
        }
        last = now;
    }
}

static void show(std::shared_ptr<Bot::Shared> s, HWND flash, int pilot, std::function<void(BotNews)> tell) {
    World world;
    int wallsOf = 0;
    size_t walls = 0;
    for (ULONGLONG told = 0; !s->end && IsWindow(flash); Sleep(80)) {
        s->reader.read(world);
        ULONGLONG now = GetTickCount64();
        bool send = wallsOf != world.map || walls != world.walls.size() || now - told > 5000; // They don't move
        if (send) { wallsOf = world.map; walls = world.walls.size(); told = now; }
        BotNews news;
        news.json = describe(world, pilot, *s, send);
        news.map = world.map ? starMap::name(world.map) : "";
        news.cargo = world.cargo;
        news.maxCargo = world.maxCargo;
        news.on = s->on;
        { std::lock_guard<std::mutex> g(s->lock); news.status = s->status; }
        tell(std::move(news));
    }
}

Bot::Bot(HWND flash, int pilot, std::function<void(BotNews)> tell, Stopped stopped)
        : shared(std::make_shared<Shared>(pilot)), on(shared->on) {
    for (auto* work : {new std::function<void()>([s = shared, flash, pilot, stopped] { fly(s, flash, pilot, stopped); }), new std::function<void()>([s = shared, flash, pilot, tell] { show(s, flash, pilot, tell); })})
        std::thread([work] {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            (*work)();
            delete work;
        }).detach();
}

Bot::~Bot() { shared->end = true; }

void Bot::start(const BotSettings& settings, int loads, const std::string& why) {
    std::lock_guard<std::mutex> g(shared->lock);
    shared->settings = settings;
    shared->loads = loads;
    shared->why = why;
    shared->status = "Zaczynam";
    shared->finished.clear();
    shared->fresh = true;
    shared->on = true;
}

void Bot::stop() { shared->on = false; }

void Bot::change(const BotSettings& settings) {
    std::lock_guard<std::mutex> g(shared->lock);
    shared->settings = settings;
    shared->changed = true;
}

BotSettings readBotSettings(const std::string& text) {
    BotSettings all;
    PalladiumSettings &s = all.palladium, usual;
    int job = 0, take = 1, foreign = 0, extra = 0, map = 0, bonus = 1, sun = 1, others = 0, hide = 1;
    if (sscanf_s(text.c_str(), "%lf %lf %lf %lf %lf %d %d %d %d %d %d %d %d %d", &s.left, &s.top, &s.right, &s.bottom, &s.runBelow, &job, &take, &foreign, &extra, &map, &bonus, &sun, &others, &hide) < 4) return {};
    bool good = s.left >= 0 && s.top >= 0 && s.right <= 1 && s.bottom <= 1 && s.right - s.left >= 0.03 && s.bottom - s.top >= 0.03;
    if (!good) { s.left = usual.left; s.top = usual.top; s.right = usual.right; s.bottom = usual.bottom; }
    if (!(s.runBelow >= 0.1 && s.runBelow <= 0.85)) s.runBelow = usual.runBelow;
    all.extra = extra == 1;
    all.job = job == 2 ? BotSettings::BOXES : job == 1 && all.extra ? BotSettings::MISSIONS : BotSettings::PALLADIUM;
    if (map > 0 && !starMap::gates(map).empty()) all.boxes.map = map;
    all.boxes.bonus = bonus != 0;
    all.boxes.sun = sun != 0;
    all.boxes.others = others == 1;
    all.boxes.hide = hide != 0;
    all.take = take != 0;
    all.foreign = foreign == 1;
    return all;
}

std::string write(const BotSettings& all) {
    const PalladiumSettings& s = all.palladium;
    char t[200];
    snprintf(t, sizeof t, "%.4f %.4f %.4f %.4f %.2f %d %d %d %d %d %d %d %d %d", s.left, s.top, s.right, s.bottom, s.runBelow, all.job, all.take, all.foreign, all.extra, all.boxes.map, all.boxes.bonus, all.boxes.sun, all.boxes.others, all.boxes.hide);
    return t;
}
