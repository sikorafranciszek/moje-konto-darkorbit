#include "earnings.h"
#include "leftovers.h"
#include <algorithm>
#include <cmath>

// ---- Reading the game

template <class T> bool BelongingsReader::get(uint64_t at, T& out) const { // Doesn't crash when the game just freed it
    SIZE_T read = 0;
    return ReadProcessMemory(process, (void*) at, &out, sizeof out, &read) && read == sizeof out;
}

static bool valid(uint64_t p) { return p > 0x10000 && p < 0x7fffffffffff; }

uint64_t BelongingsReader::pointer(uint64_t at) const {
    uint64_t p = 0;
    if (!valid(at) || !get(at, p)) return 0;
    p &= ~7ULL; // The low bits say the type
    return valid(p) ? p : 0;
}

static const int PILOT = 0x30, CREDITS = 0x188, URIDIUM = 0x190, EXPERIENCE = 0x1A0, HONOR = 0x1A8, LENGTH = 0x1B0;

static bool sensible(const BYTE* object, int pilot, Belongings& out) {
    if (*(int*) (object + PILOT) != pilot) return false;
    int i = 0;
    for (int at : {CREDITS, URIDIUM, EXPERIENCE, HONOR}) {
        double v = *(double*) (object + at);
        if (!(v > -1e12 && v < 1e14) || v != std::floor(v) || (v != 0 && std::fabs(v) < 1)) return false;
        out.of[i++] = v;
    }
    return out.of[0] > 0 || out.of[2] > 0;
}

// It's the game's class Hero itself, with the values of the user's own pilot. The names of classes end with $.
bool BelongingsReader::isIt(uint64_t at, Belongings& out) const {
    BYTE bytes[LENGTH];
    if (!get(at, bytes) || !sensible(bytes, pilot, out)) return false;
    struct { uint64_t functions, references, buffer, master; int32_t length; uint32_t flags; } name{};
    uint64_t text = pointer(pointer(pointer(at + 0x10) + 0x28) + 0x90);
    if (!text || !get(text, name) || name.length < 2 || name.length > 200 || name.flags & 1 /* two bytes a letter */) return false;
    if ((name.flags & 6) == 4) name.buffer += pointer(name.master + 0x10); // Part of another text
    char last = 0;
    return get(name.buffer + name.length - 1, last) && last == '$';
}

bool BelongingsReader::read(Belongings& out) {
    if (object && isIt(object, out)) return true;
    object = 0;
    return false;
}

bool BelongingsReader::cargo(double& has, double& most) {
    Belongings b;
    double c = 0, m = 0;
    const int NUMBER = 0x38; // Of the objects that hold these two
    if (!read(b) || !get(pointer(object + 0x150) + NUMBER, c) || !get(pointer(object + 0x158) + NUMBER, m)) return false;
    if (!(c >= 0 && c < 1e6 && m > 0 && m < 1e6)) return false;
    has = c;
    most = m;
    return true;
}

bool BelongingsReader::find(std::vector<uint64_t>* all) {
    const size_t CHUNK = 4 << 20;
    auto copy = (BYTE*) VirtualAlloc(nullptr, CHUNK, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!copy) return false;
    bool ours = GetProcessId(process) == GetCurrentProcessId();
    MEMORY_BASIC_INFORMATION m;
    for (BYTE* at = nullptr; !object && VirtualQueryEx(process, at, &m, sizeof m); at = (BYTE*) m.BaseAddress + m.RegionSize) {
        if (m.State != MEM_COMMIT || m.Type != MEM_PRIVATE || m.Protect != PAGE_READWRITE || (ours && m.AllocationBase == copy)) continue;
        for (size_t from = 0; !object && from < m.RegionSize; from += CHUNK - LENGTH) { // Overlap, so nothing is missed at the edges
            SIZE_T got = 0;
            ReadProcessMemory(process, (BYTE*) m.BaseAddress + from, copy, std::min(CHUNK, m.RegionSize - from), &got);
            Belongings b;
            for (size_t i = 0; i + LENGTH <= got; i += 8)
                if (*(int*) (copy + i + PILOT) == pilot && sensible(copy + i, pilot, b) && isIt((uint64_t) m.BaseAddress + from + i, b)) {
                    uint64_t found = (uint64_t) m.BaseAddress + from + i;
                    if (all) { all->push_back(found); continue; }
                    if (leftovers::is(process, found)) continue;
                    object = found;
                    break;
                }
            if (got < CHUNK) break;
        }
    }
    VirtualFree(copy, 0, MEM_RELEASE);
    return object != 0;
}

// ---- Counting

void Earnings::reset() { *this = Earnings(); }

void Earnings::add(const Belongings& now, double seconds) {
    if (!any) {
        any = true;
        last = now;
        lastSeconds = seconds;
        return;
    }
    active += std::min(seconds - lastSeconds, 5.0); // Loading and time without the game don't count
    lastSeconds = seconds;
    for (int i = 0; i < Belongings::COUNT; i++) {
        double change = now.of[i] - last.of[i];
        auto& paid = payments[i];
        paid.erase(std::remove_if(paid.begin(), paid.end(), [&](const Payment& p) { return seconds - p.at > 7200; }), paid.end());
        if (change < 0) {
            spent[i] -= change;
            paid.push_back({-change, seconds});
        } else if (change > 0) {
            // Exactly what was paid not long ago comes back when somebody bids more in an auction. That isn't earned.
            auto back = std::find_if(paid.begin(), paid.end(), [&](const Payment& p) { return p.amount == change; });
            if (back != paid.end()) { spent[i] -= change; paid.erase(back); }
            else earned[i] += change;
        }
    }
    last = now;
    if (moments.empty() || active - moments.back().at >= 5) {
        Moment m{active};
        std::copy(earned, earned + Belongings::COUNT, m.earned);
        moments.push_back(m);
        while (active - moments.front().at > 600) moments.pop_front();
    }
}

Earnings::Row Earnings::row(int i) const {
    Row r{last.of[i], earned[i], spent[i], -1, -1};
    if (active >= 60) {
        r.perHour = earned[i] / active * 3600;
        double lately = active - moments.front().at;
        r.perHourLately = lately >= 60 ? (earned[i] - moments.front().earned[i]) / lately * 3600 : r.perHour;
    }
    return r;
}
