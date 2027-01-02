// The part of WorldReader for missions: the game's list of them, and the window of mission control as Flash displays it.
#include "world.h"
#include "search.h"
#include <algorithm>
#include <cstdlib>
#include <mutex>

namespace at {
    constexpr int VTABLE = 0x10, TRAITS = 0x28, TABLE_PLACE = 236;
    constexpr int ARRAY_ITEMS = 0x20, ARRAY_LENGTH = 0x28, FIRST_ITEM = 0x10;
    // QuestProxy
    constexpr int DESK_OPEN = 0x40, DESK_TAB = 0x50, ACCEPTED = 0xA0, ACCEPTED_LIST = 0x28, SELECTED = 0xA8, DETAILS = 0xB0;
    // An offer in the list
    constexpr int OFFER_ID = 0x24, OFFER_DONE = 0x38, OFFER_AVAILABLE = 0x3C, OFFER_TITLE = 0x58;
    // A mission and its conditions
    constexpr int QUEST_ID = 0x20, QUEST_ACTIVE = 0x24, QUEST_CASE = 0x38, CASE_DONE = 0x38, QUEST_TASKS = 0x40, QUEST_TITLE = 0x68;
    constexpr int TASK_OPEN = 0x24, TASK_DONE = 0x34, TASK_PARTS = 0x48, TASK_TYPE = 0x58, TYPE_NAME = 0x28, TASK_TEXT = 0x60, TASK_HAS = 0x78, TASK_GOAL = 0x80;
    // Flash's own record of something displayed, and the object it belongs to
    constexpr int SHOWN_PARENT = 0x10, SHOWN_NEXT = 0x18, SHOWN_CHILD = 0x20, SHOWN_FLAGS = 0x3C, VISIBLE = 0x10, SHOWN_X = 88, SHOWN_Y = 92, SHOWN_OWNER = 0xD8;
    constexpr int PART_NAME = 0x1F8, PART_WIDTH = 0x308, PART_HEIGHT = 0x310, LABEL_TEXT = 0x420;
    constexpr int ROW_OFFER = 0x4C8, GROUP_LAYOUT = 0x428, LAYOUT_SCROLLED = 0x78, GROUP_SOURCE = 0x4E0, SOURCE_ITEMS = 0x50;
    constexpr int WINDOW_PLACE = 72;
}

static bool valid(uint64_t p) { return p > 0x10000 && p < 0x7fffffffffff; }

// Of an Array. What's far apart it keeps in a table instead, with numbers as keys.
std::vector<uint64_t> WorldReader::items(uint64_t array) const {
    std::vector<uint64_t> out;
    if (!valid(array)) return out;
    int32_t length = 0, place = 0;
    get(array + at::ARRAY_LENGTH, length);
    uint64_t list = pointer(array + at::ARRAY_ITEMS);
    for (int i = 0; list && i < std::min(length, 5000); i++)
        if (uint64_t o = pointer(list + at::FIRST_ITEM + i * 8ULL)) out.push_back(o);
    get(pointer(pointer(array + at::VTABLE) + at::TRAITS) + at::TABLE_PLACE, place);
    if (place < 0x20 || place > 0x400) return out;
    int32_t size = 0, power = 0;
    uint64_t pairs = pointer(array + place);
    get(array + place + 8, size);
    get(array + place + 12, power);
    if (!pairs || size <= 0 || size > 2000 || power <= 0 || power > 12) return out;
    for (int i = 0; i < 1 << (power - 1); i += 2) {
        uint64_t key = 0, value = 0;
        if (!get(pairs + 8 + i * 8ULL, key) || !get(pairs + 16 + i * 8ULL, value)) break;
        if ((key & 7) == 6 && (value & 7) == 1 && valid(value & ~7ULL)) out.push_back(value & ~7ULL);
    }
    return out;
}

Task WorldReader::task(uint64_t condition, int depth) {
    Task t;
    int32_t open = 0, done = 0;
    get(condition + at::TASK_OPEN, open);
    get(condition + at::TASK_DONE, done);
    get(condition + at::TASK_HAS, t.done);
    get(condition + at::TASK_GOAL, t.goal);
    t.open = open == 1;
    t.completed = done == 1;
    t.type = string(pointer(pointer(condition + at::TASK_TYPE) + at::TYPE_NAME));
    t.text = cleanText(string(pointer(condition + at::TASK_TEXT), 2000));
    if (depth < 6) for (uint64_t part : items(pointer(condition + at::TASK_PARTS))) t.parts.push_back(task(part, depth + 1));
    return t;
}

Mission WorldReader::mission(uint64_t quest) {
    Mission m;
    int32_t done = 0;
    get(quest + at::QUEST_ID, m.id);
    get(pointer(quest + at::QUEST_CASE) + at::CASE_DONE, done);
    m.completed = done == 1;
    m.title = cleanText(string(pointer(quest + at::QUEST_TITLE)));
    for (uint64_t t : items(pointer(quest + at::QUEST_TASKS))) m.tasks.push_back(task(t, 1));
    return m;
}

// The game keeps its parts in a table by name, like the windows. Their classes have the same names.
std::map<std::string, uint64_t> WorldReader::findParts(const std::vector<std::string>& wanted) {
    std::mutex lock;
    std::vector<uint64_t> names, values;
    searchMemory(process, [&](uint64_t base, const uint64_t* d, size_t n) {
        for (size_t k = 0; k + 5 < n; k++)
            if (valid(d[k + 2]) && std::any_of(wanted.begin(), wanted.end(), [&](const std::string& w) { return (int32_t) d[k + 4] == (int32_t) w.size() && string(base + k * 8) == w; })) {
                std::lock_guard<std::mutex> g(lock);
                names.push_back(base + k * 8 | 2);
            }
    });
    std::map<std::string, uint64_t> found;
    if (names.empty()) return found;
    searchMemory(process, [&](uint64_t, const uint64_t* d, size_t n) {
        for (size_t k = 0; k + 1 < n; k++)
            if ((d[k] & 7) == 2 && (d[k + 1] & 7) == 1 && std::find(names.begin(), names.end(), d[k]) != names.end()) {
                std::lock_guard<std::mutex> g(lock);
                values.push_back(d[k + 1] & ~7ULL);
            }
    });
    for (uint64_t v : values) for (auto& w : wanted) if (kind(v) == w && !isLeft(v)) found[w] = v;
    return found;
}

// From any of the game's windows up to where everything is, then down to the one of mission control
uint64_t WorldReader::findDeskWindow(double& x, double& y) {
    uint64_t top = 0;
    for (auto& w : windows) if ((top = pointer(w.second + at::WINDOW_PLACE))) break;
    for (int i = 0; i < 20; i++) { uint64_t up = pointer(top + at::SHOWN_PARENT); if (!up) break; top = up; }
    struct Step { uint64_t shown; double x, y; int depth; };
    std::vector<Step> steps = {{top, 0, 0, 0}};
    for (size_t i = 0; top && i < steps.size() && i < 3000; i++) {
        Step s = steps[i];
        int count = 0;
        for (uint64_t c = pointer(s.shown + at::SHOWN_CHILD); c && count < 300; c = pointer(c + at::SHOWN_NEXT), count++) {
            int32_t left = 0, up = 0;
            get(c + at::SHOWN_X, left);
            get(c + at::SHOWN_Y, up);
            const std::string& k = kind(pointer(c + at::SHOWN_OWNER));
            if (k == "QuestGiverWindowView") { x = s.x + left / 20.0; y = s.y + up / 20.0; return c; }
            if (s.depth < 12 && k != "Main") steps.push_back({c, s.x + left / 20.0, s.y + up / 20.0, s.depth + 1}); // Main has the map and the other windows
        }
    }
    return 0;
}

void WorldReader::readDesk(uint64_t shown, double x, double y, int depth, bool visible, MissionDesk& desk, uint64_t& list) {
    int count = 0;
    for (uint64_t c = pointer(shown + at::SHOWN_CHILD); c && count < 300; c = pointer(c + at::SHOWN_NEXT), count++) {
        int32_t left = 0, top = 0, flags = 0;
        if (++partsSeen > 8000) return; // There are about a thousand
        get(c + at::SHOWN_X, left);
        get(c + at::SHOWN_Y, top);
        get(c + at::SHOWN_FLAGS, flags);
        uint64_t owner = pointer(c + at::SHOWN_OWNER);
        const std::string& k = kind(owner);
        Place p{x + left / 20.0, y + top / 20.0};
        p.shown = visible && (flags & at::VISIBLE);
        if (k.size() < 4 || k == "Shape" || k == "TextLine" || k == "Image" || k == "Scale9GridImage") continue;
        get(owner + at::PART_WIDTH, p.width);
        get(owner + at::PART_HEIGHT, p.height);
        if (!(p.width >= 0 && p.width < 4000 && p.height >= 0 && p.height < 4000)) p.width = p.height = 0;
        if (k.rfind("QuestGiverTabBarSkinInnerClass", 0) == 0) { desk.tabs.push_back(p); continue; }
        if (k == "QuestListItemRenderer") {
            int32_t id = 0;
            get(pointer(owner + at::ROW_OFFER) + at::OFFER_ID, id);
            if (id && p.shown) desk.rows[id] = p;
            list = pointer(shown + at::SHOWN_OWNER);
            continue;
        }
        if (k == "DOListSkin" && !desk.list.width) desk.list = p; // The first one is of the missions, the other of the rewards
        if (k == "DOButtonBase") {
            std::string name = string(pointer(owner + at::PART_NAME));
            if (name == "acceptButton" && p.shown) desk.accept = p;
            else if (name == "closeButton" && p.shown) desk.close = p;
        }
        if (k == "Label" && p.shown && string(pointer(owner + at::PART_NAME)) == "questsLeft") { // "Pozostało: 5 sloty/slotów misji"
            std::string text = string(pointer(owner + at::LABEL_TEXT));
            size_t digit = text.find_first_of("0123456789");
            if (digit != std::string::npos) desk.freePlaces = std::atoi(text.c_str() + digit);
        }
        if (depth < 40) readDesk(c, p.x, p.y, depth + 1, p.shown, desk, list);
    }
}

void WorldReader::read(Missions& out) {
    out = {};
    if (!quests || kind(quests) != "QuestProxy") {
        quests = 0;
        if (GetTickCount64() - questsLooked < 4000) return;
        quests = findParts({"QuestProxy"})["QuestProxy"];
        questsLooked = GetTickCount64();
        if (!quests) return;
    }
    out.known = true;
    for (uint64_t q : items(pointer(pointer(quests + at::ACCEPTED) + at::ACCEPTED_LIST))) {
        int32_t active = 0;
        if (!get(q + at::QUEST_ACTIVE, active) || active != 1) continue; // Only looked at
        Mission m = mission(q);
        if (m.id > 0) out.accepted.push_back(std::move(m));
    }
    int32_t open = 0;
    get(quests + at::DESK_OPEN, open);
    MissionDesk& desk = out.desk;
    if (open != 1) return;
    get(quests + at::DESK_TAB, desk.tab);
    get(pointer(quests + at::SELECTED) + at::OFFER_ID, desk.selected);
    if (uint64_t q = pointer(quests + at::DETAILS)) desk.details = mission(q);
    double x = 0, y = 0;
    uint64_t list = 0, window = findDeskWindow(x, y);
    if (!window) return;
    partsSeen = 0;
    readDesk(window, x, y, 0, true, desk, list);
    std::sort(desk.tabs.begin(), desk.tabs.end(), [](const Place& a, const Place& b) { return a.x < b.x; });
    get(pointer(list + at::GROUP_LAYOUT) + at::LAYOUT_SCROLLED, desk.scrolled);
    for (auto& r : desk.rows) r.second.y -= desk.scrolled;
    for (uint64_t o : items(pointer(pointer(list + at::GROUP_SOURCE) + at::SOURCE_ITEMS))) {
        MissionOffer offer;
        int32_t done = 0, available = 0;
        get(o + at::OFFER_ID, offer.id);
        get(o + at::OFFER_DONE, done);
        get(o + at::OFFER_AVAILABLE, available);
        offer.done = done == 1;
        offer.available = available == 1;
        offer.title = cleanText(string(pointer(o + at::OFFER_TITLE)));
        desk.offers.push_back(offer);
    }
    desk.open = !desk.tabs.empty();
}
