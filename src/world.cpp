#include "world.h"
#include "leftovers.h"
#include "search.h"
#include <algorithm>
#include <mutex>

// Where things are inside the game's objects, found by comparing the memory with what the screen shows
namespace at {
    constexpr int VTABLE = 0x10, TRAITS = 0x28, CLASS_NAME = 0x90;
    constexpr int STRING_BUFFER = 0x10, VALUE = 0x28, INT_VALUE = 0x38;
    constexpr int VECTOR_LIST = 0x30, VECTOR_SIZE = 0x38, LIST_ITEMS = 0x10;
    constexpr int MAP_OBJECTS = 0x28, MAP_WIDTH = 0x4C, MAP_HEIGHT = 0x50, MAP_ID = 0x54, MAP_LOCKS = 0x80, LOCKED = 0x28;
    constexpr int ID = 0x38, POSITION = 0x40, X = 0x20, Y = 0x28;
    constexpr int SHIP_HEALTH = 0xC0, SHIP_MOVE = 0xF0, SHIP_LABEL = 0x100;
    constexpr int MOVE_GOAL = 0x68, CLICK_RADIUS = 0x28, CLICK_SCREEN = 0x78, CLICK_ENABLED = 0x40, ATTACKER_VICTIM = 0x48, TARGET_LOCK = 0x30;
    constexpr int MOVE_SPEED = 0x50, LABEL_NAME = 0x40, SHIP_HIDDEN = 0xA8, BOOLEAN = 0x20;
    constexpr int PARTS = 0x30, PATTERN = 0x40; // The first part is how it's drawn
    constexpr int WINDOW_INFO = 496, WINDOW_PLACE = 72, PLACE_X = 88, PLACE_Y = 92, INFO_OPEN = 32, INFO_SIZE = 80; // Places in 1/20 of a pixel
    // Flash's own record of something displayed: its first child, the next one beside it, whose it is, and the place as above
    constexpr int SHOWN_CHILD = 0x20, SHOWN_NEXT = 0x18, SHOWN_OWNER = 0xD8, MINIMAP_WIDTH = 0xA8, MINIMAP_HEIGHT = 0xAC;
    constexpr int ZONE_KIND = 0x88, ZONE_POINTS = 0xD8;
    constexpr int XML_NODE = 0x20, NODE_ATTRIBUTES = 0x18, NODE_VALUE = 0x18, NODE_LIST = 0x08;
}

static bool valid(uint64_t p) { return p > 0x10000 && p < 0x7fffffffffff; }

uint64_t WorldReader::pointer(uint64_t from) const {
    uint64_t p = 0;
    if (!valid(from) || !get(from, p)) return 0;
    p &= ~7ULL; // The low bits say the type
    return valid(p) ? p : 0;
}

std::string WorldReader::string(uint64_t s, int longest) const {
    struct { uint64_t vtable, refs, buffer, master; int32_t length; uint32_t flags; } h{};
    if (!valid(s) || !get(s, h) || h.length <= 0 || h.length > longest) return "";
    uint64_t from = h.buffer;
    if ((h.flags & 6) == 4) from += pointer(h.master + at::STRING_BUFFER); // Part of another string
    bool wide = h.flags & 1;
    std::vector<unsigned char> d(h.length * (wide ? 2 : 1));
    if (!valid(from) || !ReadProcessMemory(process, (void*) from, d.data(), d.size(), nullptr)) return "";
    std::string out;
    for (int i = 0; i < h.length; i++) {
        unsigned c = wide ? d[i * 2] | d[i * 2 + 1] << 8 : d[i];
        if (c < 0x80) out += (char) c;
        else if (c < 0x800) { out += (char) (0xC0 | c >> 6); out += (char) (0x80 | (c & 63)); }
        else { out += (char) (0xE0 | c >> 12); out += (char) (0x80 | (c >> 6 & 63)); out += (char) (0x80 | (c & 63)); }
    }
    return out;
}

const std::string& WorldReader::kind(uint64_t object) {
    static const std::string none;
    uint64_t vtable = pointer(object + at::VTABLE);
    if (!vtable) return none;
    auto [it, fresh] = kinds.try_emplace(vtable);
    if (fresh) it->second = string(pointer(pointer(vtable + at::TRAITS) + at::CLASS_NAME));
    return it->second;
}

double WorldReader::number(uint64_t bindable) const {
    double v = 0;
    return valid(bindable) && get(bindable + at::INT_VALUE, v) && v > -1e13 && v < 1e13 ? v : 0;
}

std::string WorldReader::label(uint64_t bindable) const { return bindable ? string(pointer(bindable + at::VALUE)) : ""; }

// The id of the xml element: <asset id="box_BONUS_BOX">
std::string WorldReader::pattern(uint64_t drawing) const {
    uint64_t node = pointer(pointer(drawing + at::PATTERN) + at::XML_NODE);
    uint64_t list = pointer(pointer(node + at::NODE_ATTRIBUTES) + at::NODE_LIST);
    std::string id = string(pointer(pointer(list + at::LIST_ITEMS) + at::NODE_VALUE));
    id = id.substr(0, id.find(',')); // Some patterns are for many types, the first is the usual one
    return id.rfind("box_", 0) == 0 ? id.substr(4) : id;
}

bool WorldReader::isMap(uint64_t object) {
    if (kind(object) != "Map") return false;
    int32_t width = 0, height = 0, id = 0;
    get(object + at::MAP_WIDTH, width); get(object + at::MAP_HEIGHT, height); get(object + at::MAP_ID, id);
    return width >= 1000 && width <= 100000 && height >= 1000 && height <= 100000 && id > 0 && id < 5000
            && kind(pointer(object + at::MAP_OBJECTS)).rfind("Vector.<", 0) == 0;
}

uint64_t WorldReader::findMap() {
    // Width, height and id together are rare enough to check the rest just for those
    std::mutex lock;
    std::vector<uint64_t> candidates;
    searchMemory(process, [&](uint64_t base, const uint64_t* d, size_t n) {
        for (size_t k = 0; k + 11 <= n; k++) {
            auto width = (int32_t) (d[k + 9] >> 32), height = (int32_t) d[k + 10], id = (int32_t) (d[k + 10] >> 32);
            if (width < 1000 || width > 100000 || height < 1000 || height > 100000 || id <= 0 || id >= 5000) continue;
            if (!valid(d[k + 2]) || (d[k + 2] & 7) || !valid(d[k + 5]) || (d[k + 5] & 7)) continue;
            std::lock_guard<std::mutex> g(lock);
            candidates.push_back(base + k * 8);
        }
    });
    uint64_t best = 0;
    int32_t most = -1;
    for (uint64_t c : candidates) {
        if (!isMap(c) || isLeft(c)) continue;
        int32_t count = 0; // An old map may still be around, but it's empty
        get(pointer(c + at::MAP_OBJECTS) + at::VECTOR_SIZE, count);
        if (count > most) { most = count; best = c; }
    }
    return best;
}

// ---- What a closed game left

bool WorldReader::isLeft(uint64_t address) {
    if (all) { all->push_back(address); return true; }
    return leftovers::is(process, address);
}

void WorldReader::collect(std::vector<uint64_t>& found) {
    all = &found;
    findMap();
    findWindows();
    findParts({"QuestProxy", "ItemsControlMenuProxy"});
    findWreck();
    belongings.find(&found);
    all = nullptr;
}

void rememberClosedGame(int pilot) {
    std::vector<uint64_t> all;
    WorldReader(pilot).collect(all);
    leftovers::set(all);
}

// ---- The game's windows

bool WorldReader::isWindow(uint64_t object) {
    const std::string& k = kind(object);
    return (k == "SimpleWindow" || k == "ZoomableWindow") && kind(pointer(object + at::WINDOW_INFO)) == "FeatureWindowVO";
}

// The game keeps them in a table by name. One of the names is found first, then where it's used as a key, and the others are around it.
void WorldReader::findWindows() {
    windows.clear();
    windowKey = 0;
    std::mutex lock;
    std::vector<uint64_t> names, keys;
    searchMemory(process, [&](uint64_t base, const uint64_t* d, size_t n) {
        for (size_t k = 0; k + 5 < n; k++)
            if ((int32_t) d[k + 4] == 9 && valid(d[k + 2]) && string(base + k * 8) == "ore_trade") {
                std::lock_guard<std::mutex> g(lock);
                names.push_back(base + k * 8 | 2); // As it's written in the table, the low bits say it's a text
            }
    });
    if (names.empty()) return;
    searchMemory(process, [&](uint64_t base, const uint64_t* d, size_t n) {
        for (size_t k = 0; k + 1 < n; k++)
            if ((d[k] & 7) == 2 && (d[k + 1] & 7) == 1 && std::find(names.begin(), names.end(), d[k]) != names.end()) {
                std::lock_guard<std::mutex> g(lock);
                keys.push_back(base + k * 8);
            }
    });
    // When the game made a larger table a smaller one may still be there
    for (uint64_t key : keys) {
        auto found = readWindowTable(key);
        if (found.empty() || isLeft(key)) continue;
        if (found.size() > windows.size()) { windows = std::move(found); windowKey = key; }
    }
    tableRead = GetTickCount64();
}

std::map<std::string, uint64_t> WorldReader::readWindowTable(uint64_t key) {
    std::map<std::string, uint64_t> found;
    if (!key || !isWindow(pointer(key + 8))) return found;
    for (int i = -256; i <= 256; i++) {
        uint64_t name = 0, value = 0;
        if (!get(key + i * 16LL, name) || !get(key + i * 16LL + 8, value) || (name & 7) != 2 || (value & 7) != 1 || !isWindow(value & ~7ULL)) continue;
        std::string text = string(name & ~7ULL);
        if (!text.empty()) found[text] = value & ~7ULL;
    }
    return found;
}

bool WorldReader::readMinimap(uint64_t shown, double x, double y, int depth, GameWindow& out) {
    int count = 0;
    for (uint64_t child = pointer(shown + at::SHOWN_CHILD); child && count < 60; child = pointer(child + at::SHOWN_NEXT), count++) {
        int32_t left = 0, top = 0;
        get(child + at::PLACE_X, left);
        get(child + at::PLACE_Y, top);
        uint64_t owner = pointer(child + at::SHOWN_OWNER);
        const std::string& k = kind(owner);
        double cx = x + left / 20.0, cy = y + top / 20.0;
        if (k == "MiniMap") {
            int32_t width = 0, height = 0;
            get(owner + at::MINIMAP_WIDTH, width);
            get(owner + at::MINIMAP_HEIGHT, height);
            out = {width > 40 && width < 3000 && height > 20 && height < 3000, cx, cy, (double) width, (double) height};
            for (uint64_t c = pointer(child + at::SHOWN_CHILD); c; c = pointer(c + at::SHOWN_NEXT)) // The map is lower than its buttons
                if (kind(pointer(c + at::SHOWN_OWNER)) == "LayeredSprite") { get(c + at::PLACE_X, left); get(c + at::PLACE_Y, top); out.x += left / 20.0; out.y += top / 20.0; return out.open; }
            return out.open = false;
        }
        if (depth < 4 && readMinimap(child, cx, cy, depth + 1, out)) return true;
    }
    return false;
}

void WorldReader::readWindows(World& world) {
    auto trade = windows.find("ore_trade");
    ULONGLONG now = GetTickCount64();
    bool missing = trade == windows.end() || !isWindow(trade->second);
    if ((missing && now - windowsLooked > 15000) || (windowsDoubted && now - windowsLooked > 5000)) {
        findWindows();
        windowsLooked = GetTickCount64();
        windowsDoubted = false;
    } else if (now - tableRead > 2000) { // The game makes some windows only when it shows them for the first time, like the one about a lost connection
        tableRead = now;
        for (auto& [name, object] : readWindowTable(windowKey)) windows[name] = object;
    }
    for (auto& [name, object] : windows) {
        if (!isWindow(object)) continue;
        uint64_t info = pointer(object + at::WINDOW_INFO), place = pointer(object + at::WINDOW_PLACE), size = pointer(info + at::INFO_SIZE);
        int32_t open = 0, x = 0, y = 0;
        GameWindow w;
        get(info + at::INFO_OPEN, open);
        get(place + at::PLACE_X, x);
        get(place + at::PLACE_Y, y);
        get(size + at::X, w.width);
        get(size + at::Y, w.height);
        w.open = open == 1;
        w.x = x / 20.0;
        w.y = y / 20.0;
        world.windows[name] = w;
        if (name == "minimap" && w.open) readMinimap(place, w.x, w.y, 0, world.minimap);
    }
}

void WorldReader::readParts(uint64_t address, Thing& o) {
    uint64_t parts = pointer(address + at::PARTS), list = pointer(parts + at::VECTOR_LIST);
    int32_t count = 0;
    get(parts + at::VECTOR_SIZE, count);
    for (int i = 0; i < std::min(count, 40); i++) {
        uint64_t part = pointer(list + at::LIST_ITEMS + i * 8ULL);
        const std::string& name = kind(part);
        uint64_t screen = pointer(part + at::CLICK_SCREEN);
        if (name == "MouseHitAreaTrait" || (kind(screen) == "PointLite" && kind(pointer(part + at::CLICK_ENABLED)) == "BindableBoolean")) { // Bases have another kind of it
            if (kind(screen) != "PointLite") continue;
            get(part + at::CLICK_RADIUS, o.clickRadius);
            get(screen + at::X, o.screenX);
            get(screen + at::Y, o.screenY);
        } else if (name == "AttackerTrait") {
            if (uint64_t victim = pointer(part + at::ATTACKER_VICTIM)) get(victim + at::ID, o.attacks);
        } else if (name == "AttackTargetTrait") {
            o.taken = number(pointer(part + at::TARGET_LOCK)) == 2;
        }
    }
}

Thing WorldReader::object(uint64_t address) {
    Thing o;
    o.address = address;
    o.kind = kind(address);
    get(address + at::ID, o.id);
    uint64_t position = pointer(address + at::POSITION);
    get(position + at::X, o.x);
    get(position + at::Y, o.y);

    uint64_t drawing = pointer(pointer(pointer(address + at::PARTS) + at::VECTOR_LIST) + at::LIST_ITEMS);
    if (kind(drawing) == "UberDisplayTrait") o.look = pattern(drawing);
    readParts(address, o);
    if (o.kind == "Box") return o;
    if (kind(pointer(address + at::SHIP_LABEL)) == "MapObjectInfoTrait") {
        uint64_t text = pointer(address + at::SHIP_LABEL);
        o.name = label(pointer(text + at::LABEL_NAME));
        for (int slot = 0x28; slot <= 0x78; slot += 8) {
            uint64_t value = pointer(text + slot);
            if (kind(value) == "BindableInt") o.info.push_back(number(value));
        }
    }
    if (uint64_t hidden = pointer(address + at::SHIP_HIDDEN); o.kind == "Ship" && kind(hidden) == "BindableBoolean") {
        int32_t value = 0;
        get(hidden + at::BOOLEAN, value);
        o.hidden = value == 1;
    }
    if (kind(pointer(address + at::SHIP_HEALTH)) == "HPTrait") {
        uint64_t health = pointer(address + at::SHIP_HEALTH);
        double v[6];
        for (int i = 0; i < 6; i++) v[i] = number(pointer(health + 0x30 + i * 8));
        o.hp = v[0]; o.maxHp = v[1]; o.shield = v[4]; o.maxShield = v[5];
    }
    if (kind(pointer(address + at::SHIP_MOVE)) == "MoveTrait") {
        uint64_t move = pointer(address + at::SHIP_MOVE);
        o.speed = number(pointer(move + at::MOVE_SPEED));
        uint64_t goal = pointer(move + at::MOVE_GOAL);
        if (kind(goal).rfind("PointLite", 0) == 0) {
            get(goal + at::X, o.goalX);
            get(goal + at::Y, o.goalY);
        }
    }
    return o;
}

// Zones have a short name of what they do. NOA is a wall.
Wall WorldReader::wall(uint64_t zone) const {
    Wall w{1e9, 1e9, -1e9, -1e9};
    if (string(pointer(zone + at::ZONE_KIND)) != "NOA") return {};
    uint64_t points = pointer(zone + at::ZONE_POINTS), list = pointer(points + at::VECTOR_LIST);
    int32_t count = 0;
    get(points + at::VECTOR_SIZE, count);
    if (count < 3) return {};
    for (int i = 0; i < std::min(count, 60); i++) {
        uint64_t p = pointer(list + at::LIST_ITEMS + i * 8ULL);
        double x = 0, y = 0;
        if (!get(p + at::X, x) || !get(p + at::Y, y)) return {};
        w = {std::min(w.left, x), std::min(w.top, y), std::max(w.right, x), std::max(w.bottom, y)};
    }
    return w;
}

bool WorldReader::read(World& world) {
    world = {};
    readWindows(world);
    if (!map || !isMap(map)) {
        map = 0;
        if (GetTickCount64() - mapLooked < 2500) return false; // Not all the time while the game is loading
        map = findMap();
        mapLooked = GetTickCount64();
    }
    if (!map) return false;

    if (!belongings.cargo(world.cargo, world.maxCargo) && GetTickCount64() - belongingsLooked > 10000) {
        belongings.find();
        belongingsLooked = GetTickCount64();
        belongings.cargo(world.cargo, world.maxCargo);
    }
    get(map + at::MAP_ID, world.map);
    get(map + at::MAP_WIDTH, world.width);
    get(map + at::MAP_HEIGHT, world.height);
    uint64_t vector = pointer(map + at::MAP_OBJECTS), list = pointer(vector + at::VECTOR_LIST);
    uint64_t locks = pointer(map + at::MAP_LOCKS);
    if (kind(locks) == "LockManager")
        if (uint64_t locked = pointer(locks + at::LOCKED)) get(locked + at::ID, world.selected);
    if (wallsOf != world.map) { walls.clear(); wallsOf = world.map; }
    int32_t count = 0;
    get(vector + at::VECTOR_SIZE, count);
    if (count <= 0) { map = 0; return false; } // Left this map, look for the new one next time
    for (int i = 0; i < std::min(count, 2000); i++)
        if (uint64_t o = pointer(list + at::LIST_ITEMS + i * 8ULL)) {
            if (kind(o).find("Zone") == std::string::npos) { world.things.push_back(object(o)); continue; }
            auto known = walls.find(o);
            if (known == walls.end()) known = walls.emplace(o, wall(o)).first;
            if (known->second.right > known->second.left) world.walls.push_back(known->second);
        }
    return true;
}
