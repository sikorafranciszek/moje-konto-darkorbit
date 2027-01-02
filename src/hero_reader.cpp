// The part of WorldReader for the ship itself: the CPU that makes it invisible, and what's shown after it was destroyed.
#include "world.h"
#include "search.h"
#include <algorithm>
#include <mutex>

namespace at {
    constexpr int VECTOR_LIST = 0x30, VECTOR_SIZE = 0x38, FIRST_ITEM = 0x10, ARRAY_ITEMS = 0x20, ARRAY_LENGTH = 0x28;
    // ItemsControlMenuProxy: all items by category, and the two bars with keys
    constexpr int CATEGORIES = 88, STANDARD_BAR = 96, PREMIUM_BAR = 104, CATEGORY_LIST = 56, CATEGORY_NAME = 32, CATEGORY_ITEMS = 40, BAR_SLOTS = 64;
    constexpr int SLOT_NUMBER = 32, SLOT_ITEM = 40, ITEM_ID = 64, ITEM_READY = 40, ITEM_AVAILABLE = 48, ITEM_LEFT = 128;
    // Killscreen and KillscreenOptionVO
    constexpr int CHOSEN = 0x20, SHOWN = 0x28, WINDOW = 0x30, KINDS = 0x58, OPTIONS = 0x60, KILLER = 0x68, COST = 0x28, AFFORDABLE = 0x2C, WAIT = 0x30;
    constexpr int WINDOW_PLACE = 72, PLACE_X = 88, PLACE_Y = 92; // Places in 1/20 of a pixel
}

static bool valid(uint64_t p) { return p > 0x10000 && p < 0x7fffffffffff; }

std::vector<uint64_t> WorldReader::vector(uint64_t v) const { // With 0 for what's empty
    std::vector<uint64_t> out;
    int32_t size = 0;
    uint64_t list = pointer(v + at::VECTOR_LIST);
    if (!valid(v) || !list || !get(v + at::VECTOR_SIZE, size)) return out;
    for (int i = 0; i < std::min(size, 500); i++) out.push_back(pointer(list + at::FIRST_ITEM + i * 8ULL));
    return out;
}

void WorldReader::read(Cloak& out) {
    static const char* PROXY = "ItemsControlMenuProxy";
    out = {};
    if (!bars || kind(bars) != PROXY) {
        bars = 0;
        if (GetTickCount64() - barsLooked < 8000) return;
        bars = findParts({PROXY})[PROXY];
        barsLooked = GetTickCount64();
        if (!bars) return;
    }
    auto isCloak = [&](uint64_t item) { return item && string(pointer(item + at::ITEM_ID)).rfind("equipment_extra_cpu_cl04k", 0) == 0; };
    for (uint64_t category : vector(pointer(pointer(bars + at::CATEGORIES) + at::CATEGORY_LIST))) {
        if (string(pointer(category + at::CATEGORY_NAME)) != "cpus") continue;
        out.known = true;
        for (uint64_t item : vector(pointer(category + at::CATEGORY_ITEMS))) {
            if (!isCloak(item)) continue;
            int32_t ready = 0, available = 0;
            double left = 0;
            get(item + at::ITEM_READY, ready);
            get(item + at::ITEM_AVAILABLE, available);
            if (get(item + at::ITEM_LEFT, left) && left > 0 && left < 1e6) out.left += left;
            out.ready = out.ready || (ready == 1 && available == 1);
        }
    }
    for (int bar : {at::STANDARD_BAR, at::PREMIUM_BAR})
        for (uint64_t slot : vector(pointer(pointer(bars + bar) + at::BAR_SLOTS))) {
            int32_t number = 0;
            if (out.key || !isCloak(pointer(slot + at::SLOT_ITEM)) || !get(slot + at::SLOT_NUMBER, number) || number < 1 || number > 10) continue;
            out.key = bar == at::PREMIUM_BAR ? VK_F1 + number - 1 : '0' + number % 10; // The game's usual keys
        }
}

// There's only one of it, kept by its class, right after the numbers 0 to 4 for who can destroy a ship
uint64_t WorldReader::findWreck() {
    std::mutex lock;
    std::vector<uint64_t> candidates;
    searchMemory(process, [&](uint64_t, const uint64_t* d, size_t n) {
        for (size_t k = 0; k + 4 < n; k++)
            if (d[k] == 0x100000000ULL && d[k + 1] == 0x300000002ULL && (int32_t) d[k + 2] == 4 && valid(d[k + 3] & ~7ULL)) {
                std::lock_guard<std::mutex> g(lock);
                candidates.push_back(d[k + 3] & ~7ULL);
            }
    });
    uint64_t found = 0;
    for (uint64_t c : candidates) if (kind(c) == "Killscreen" && !isLeft(c)) found = c;
    return found;
}

void WorldReader::read(Wreck& out) {
    out = {};
    if (!wreckScreen || kind(wreckScreen) != "Killscreen") {
        wreckScreen = 0;
        if (GetTickCount64() - wreckLooked < 4000) return;
        wreckScreen = findWreck();
        wreckLooked = GetTickCount64();
        if (!wreckScreen) return;
    }
    int32_t shown = 0, x = 0, y = 0, length = 0;
    uint64_t place = pointer(pointer(wreckScreen + at::WINDOW) + at::WINDOW_PLACE);
    if (!get(wreckScreen + at::SHOWN, shown) || shown != 1 || !place) return;
    get(wreckScreen + at::CHOSEN, out.chosen);
    get(place + at::PLACE_X, x);
    get(place + at::PLACE_Y, y);
    out.x = x / 20.0;
    out.y = y / 20.0;
    out.by = string(pointer(wreckScreen + at::KILLER));
    uint64_t kinds = pointer(wreckScreen + at::KINDS), list = pointer(kinds + at::ARRAY_ITEMS);
    auto options = vector(pointer(wreckScreen + at::OPTIONS));
    get(kinds + at::ARRAY_LENGTH, length);
    for (int i = 0; list && i < std::min(length, 10); i++) {
        uint64_t number = 0;
        if (!get(list + at::FIRST_ITEM + i * 8ULL, number) || (number & 7) != 6 || (number >> 3) >= options.size()) return;
        Wreck::Repair r;
        int32_t cost = 0, affordable = 0;
        r.kind = (int) (number >> 3);
        uint64_t option = options[r.kind];
        get(option + at::COST, cost);
        get(option + at::AFFORDABLE, affordable);
        get(option + at::WAIT, r.wait);
        r.cost = cost;
        r.affordable = affordable == 1;
        out.repairs.push_back(r);
    }
    out.open = !out.repairs.empty();
}
