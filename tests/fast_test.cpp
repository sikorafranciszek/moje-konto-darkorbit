// The replacements in fast.cpp with a made-up Flash: how often the flat layer is drawn, and the drawing thread's queue with two players at once, whose
// queues come and go. A queue that's gone can't be touched any more, and nobody may wait for ever.
#include "../src/fast.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
#include <thread>
static int bad;
static void check(const char* what, bool ok) { printf("%s%s\n", ok ? "ok    " : "FAIL  ", what); bad += !ok; }

static long long now = 1000000; // Ticks of 0.1 us, for the layer
static BOOL WINAPI madeUpCounter(LARGE_INTEGER* c) { c->QuadPart = now; return TRUE; }
static int drawn, layerCost;
static int drawLayer(void*, void*) { drawn++; now += layerCost; return 1; }

struct Event { void* a; HANDLE handle; };
static const int WRITTEN = 0x2308, DONE = 0x230C, FILLED = 0x2318, EMPTIED = 0x2320, STOP = 0x2338;
static int volatile& field(BYTE* q, int at) { return *(int volatile*) (q + at); }
static bool waitFor(Event* e, DWORD ms) { return WaitForSingleObject(e->handle, ms) == WAIT_OBJECT_0; }
static bool place(BYTE* q) { // Like 2A75F0: waits until there's a free place
    while (((field(q, WRITTEN) + 1) & 63) == field(q, DONE)) fastWait(*(Event**) (q + EMPTIED), INFINITE);
    return true;
}
static void untilEmpty(BYTE* q) { while (field(q, WRITTEN) != field(q, DONE)) fastWait(*(Event**) (q + EMPTIED), INFINITE); } // Like 2A90D8

// ---- The game's clips
struct Clip { BYTE bytes[0x100]; unsigned short& flags() { return *(unsigned short*) (bytes + 0x38); } BYTE*& movie() { return *(BYTE**) (bytes + 0x70); } void*& waiting() { return *(void**) (bytes + 0xD0); } };
static BYTE playerOfGame[0x1200], modernMovie[0x900], oldMovie[0x900], limits[0x80];
static std::vector<Clip*> slots; // The first one isn't a clip
static void setList() { *(Clip***) (playerOfGame + 0xDD0) = slots.data(); *(int*) (playerOfGame + 0xDE0) = (int) slots.size() - 1; }
static bool quiet(Clip* c) { return !c->waiting() && !(c->flags() & 0x20) && (c->flags() & 0x200 || (c->movie() && c->movie()[0x8F2] && !(c->flags() & 2))); } // Read from 21C300
static void** usualNext(void** walk, void** out) { // Like 1C3BA0
    auto clips = **(BYTE****) walk + 1;
    int& i = *(int*) (walk + 1);
    for (*out = nullptr; i >= 0 && !*out;) *out = clips[i--];
    return out;
}
static std::vector<void*> asked;
static bool mouseWalk(BYTE* player, int what, bool) { // Like 48FB8
    void* walk[2] = {player + 0xDD0, nullptr}; *(int*) (walk + 1) = *(int*) (player + 0xDE0) - 1;
    for (void* c; *fastNextForMouse(walk, &c);) if ((*(BYTE**) ((BYTE*) c + 0x70))[0x8F2] == 0 || what & 0x101) asked.push_back(c);
    return !asked.empty();
}
static std::vector<Clip*> frameWalk() {
    std::vector<Clip*> all;
    void* walk[2] = {playerOfGame + 0xDD0, nullptr}; *(int*) (walk + 1) = *(int*) (playerOfGame + 0xDE0) - 1;
    void* c = nullptr;
    for (fastFirstClip(walk, &c); c; fastNextClip(walk, &c)) all.push_back((Clip*) c);
    return all;
}

static void clips() {
    std::mt19937 random(7);
    const int MANY = 75000;
    auto place = (Clip*) VirtualAlloc(nullptr, sizeof(Clip) * MANY * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    std::vector<Clip*> unused;
    for (int i = 0; i < MANY * 2; i++) unused.push_back(place + i);
    std::shuffle(unused.begin(), unused.end(), random);
    modernMovie[0x8F2] = 1;
    auto fresh = [&] { Clip* c = unused.back(); unused.pop_back(); memset(c, 0, sizeof *c); c->movie() = random() % 2000 ? modernMovie : oldMovie; c->flags() = random() % 10 ? 0x200 : 0; return c; };
    slots = {nullptr};
    for (int i = 0; i < MANY; i++) slots.push_back(random() % 4 ? fresh() : nullptr);
    setList();
    *(BYTE**) (playerOfGame + 0x988) = limits;
    fastTools.game = playerOfGame;
    fastTools.seen = (unsigned long long*) VirtualAlloc(nullptr, FastTools::SEEN * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

    struct Woken { Clip* clip; long long since; };
    std::vector<Woken> woken;
    std::vector<char> found(MANY * 2);
    double worst = 0;
    bool order = true, active = true, mouse = true;
    for (int frame = 0; frame < 1200; frame++) {
        now += frame < 400 ? 35000 : frame < 800 ? 75000 : 140000; // 3.5, 7.5 and 14 ms
        for (int k = 0; k < 20; k++) { // Some wake up, some fall asleep, go away or are made
            int at = 1 + random() % (int) (slots.size() - 1);
            Clip*& c = slots[at];
            if (!c) { if (k < 4) c = fresh(); continue; }
            bool was = quiet(c);
            switch (random() % 6) {
                case 0: c->waiting() = c; break;
                case 1: c->flags() |= 0x20; break;
                case 2: c->flags() = 2; break;
                case 3: case 4: c->waiting() = nullptr; c->flags() = 0x200; break;
                case 5: for (auto& w : woken) if (w.clip == c) w.clip = nullptr; unused.insert(unused.begin() + random() % unused.size(), c); c = nullptr; continue;
            }
            if (was && !quiet(c)) woken.push_back({c, now});
        }
        if (frame % 97 == 96) { // The list is made shorter, and grows
            size_t to = 1;
            for (size_t i = 1; i < slots.size(); i++) if (slots[i]) slots[to++] = slots[i];
            slots.resize(to);
            for (int i = 0; i < 9000; i++) slots.push_back(random() % 3 ? fresh() : nullptr);
        }
        setList();
        auto got = frameWalk();
        size_t at = slots.size();
        for (Clip* c : got) { while (at > 1 && slots[at - 1] != c) at--; order = order && at > 1; at--; found[c - place] = 1; }
        for (auto& w : woken) if (w.clip) {
            if (quiet(w.clip)) w.clip = nullptr;
            else if (found[w.clip - place]) { worst = std::max(worst, (now - w.since) / 1e4); w.clip = nullptr; }
            else active = active && now - w.since < 400000;
        }
        // Whoever isn't quiet and was already found once has to be there in each frame
        static std::vector<Clip*> before;
        for (Clip* c : before) if (!quiet(c) && !found[c - place]) for (size_t i = 1; i < slots.size(); i++) if (slots[i] == c) active = false;
        before.clear();
        for (Clip* c : got) { if (!quiet(c)) before.push_back(c); found[c - place] = 0; }
        if (frame % 10 == 0) for (int what : {8, 0x80, 1}) {
            asked.clear();
            fastMouse(playerOfGame, what, true);
            size_t k = 0;
            for (size_t i = slots.size(); --i;) if (slots[i] && (what & 1 || !slots[i]->movie()[0x8F2])) mouse = mouse && k < asked.size() && asked[k++] == slots[i];
            mouse = mouse && k == asked.size();
        }
    }
    check("clips come in the usual order", order);
    char t[160];
    sprintf_s(t, "one that wakes up is found after at most %.1f ms, then in each frame", worst);
    check(t, active && worst > 5 && worst < 29);
    check("the mouse reaches those that want to know, and only them", mouse);

    slots = {nullptr};
    for (int i = 0; i < MANY; i++) { Clip* c = i % 4 ? unused[i] : nullptr; if (c) { memset(c, 0, sizeof *c); c->movie() = modernMovie; c->flags() = 0x200; } slots.push_back(c); }
    setList();
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    auto time = [&](auto what) { double best = 1e9; for (int i = 0; i < 60; i++) { now += 35000; QueryPerformanceCounter(&a); what(); QueryPerformanceCounter(&b); best = std::min(best, (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart); } return best; };
    fastTools.flatLayerLess = false;
    frameWalk();
    double all = time([] { frameWalk(); });
    fastTools.flatLayerLess = true;
    frameWalk();
    double turns = time([] { frameWalk(); });
    double mouseUsual = time([] { void* walk[2] = {playerOfGame + 0xDD0, nullptr}; *(int*) (walk + 1) = *(int*) (playerOfGame + 0xDE0) - 1; volatile int n = 0; for (void* c; *usualNext(walk, &c);) if (!(*(BYTE**) ((BYTE*) c + 0x70))[0x8F2]) n = n + 1; });
    double mouseNow = time([] { fastMouse(playerOfGame, 8, true); });
    sprintf_s(t, "75 thousand clips: a frame's walk %.2f ms instead of %.2f, a move of the mouse %.2f instead of %.2f", turns, all, mouseNow, mouseUsual);
    check(t, turns < all * 0.7 && mouseNow < mouseUsual * 0.5);
}

static BYTE* fakeFlash() {
    auto b = (BYTE*) VirtualAlloc(nullptr, 0x400000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    struct { int at; void* to; } all[] = {{0x1C2AD0, (void*) &drawLayer}, {0x2A75F0, (void*) &place}, {0x399B20, (void*) &waitFor}, {0x2A90D8, (void*) &untilEmpty}, {0x1C3BA0, (void*) &usualNext}, {0x048FB8, (void*) &mouseWalk}};
    for (auto& x : all) { BYTE* p = b + x.at; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &x.to, 8); p[10] = 0xFF; p[11] = 0xE0; }
    return b;
}

static double layers(double ms, double cost) { // A second, when a frame takes ms without the layer and cost more with it
    static BYTE renderer[0x400];
    *(void**) (renderer + 0x390) = fastTools.game;
    layerCost = (int) (cost * 10000);
    long long start = 0;
    for (int i = 0; i < 1500; i++) {
        if (i == 500) { drawn = 0; start = now; } // Got used to it
        fastFlatLayer(renderer, nullptr);
        now += (long long) (ms * 10000);
    }
    return drawn * 1e7 / (now - start);
}

static std::atomic<int> things, rounds;
static void player(int seed, std::atomic<bool>& stop) { // Makes a queue, puts things there, deletes it, and again
    srand(seed);
    while (!stop) {
        auto q = (BYTE*) VirtualAlloc(nullptr, 0x3000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        Event filled{nullptr, CreateEventW(nullptr, FALSE, FALSE, nullptr)}, emptied{nullptr, CreateEventW(nullptr, FALSE, FALSE, nullptr)};
        *(Event**) (q + FILLED) = &filled;
        *(Event**) (q + EMPTIED) = &emptied;
        std::thread drawer([&] {
            for (;;) {
                while (field(q, DONE) != field(q, WRITTEN)) {
                    for (int i = rand() % 200; i > 0; i--) YieldProcessor();
                    _InterlockedExchange((long volatile*) (q + DONE), (field(q, DONE) + 1) & 63);
                    SetEvent(emptied.handle);
                }
                if (field(q, STOP)) return;
                WaitForSingleObject(filled.handle, INFINITE);
            }
        });
        for (int n = rand() % 400; n > 0; n--) {
            fastQueue(q);
            _InterlockedExchange((long volatile*) (q + WRITTEN), (field(q, WRITTEN) + 1) & 63);
            fastSignal(&filled);
            things++;
            if (rand() % 90 == 0) untilEmpty(q);
        }
        fastLastWait(q);
        field(q, STOP) = 1;
        SetEvent(filled.handle);
        drawer.join();
        CloseHandle(filled.handle);
        CloseHandle(emptied.handle);
        VirtualFree(q, 0, MEM_RELEASE);
        rounds++;
    }
}

static LONG WINAPI crashed(EXCEPTION_POINTERS* e) { printf("FAIL  crash %08lx after %d queues\nfast: FAILED\n", e->ExceptionRecord->ExceptionCode, rounds.load()); fflush(stdout); TerminateProcess(GetCurrentProcess(), 1); return 0; }

int main() {
    SetUnhandledExceptionFilter(crashed);
    static int someGame;
    fastTools.flash = fakeFlash();
    fastTools.counter = madeUpCounter;
    fastTools.perSecond = 10000000;
    fastTools.game = &someGame;
    fastTools.flatLayerLess = true;
    fastTools.signal = SetEvent;
    struct { double ms, least, most; } cases[] = {{3.3, 48, 68}, {5.6, 34, 47}, {6.5, 34, 47}, {7.6, 25, 35}, {9, 25, 35}, {3.3, 48, 68}}; // The last: back to calm
    for (auto& c : cases) {
        double a = layers(c.ms, 5);
        char t[120];
        sprintf_s(t, "frames of %.1f ms: the flat layer %.0f times a second", c.ms, a);
        check(t, a >= c.least && a <= c.most);
    }
    MEMORY_BASIC_INFORMATION m;
    VirtualQuery(&m, &m, sizeof m);
    check("the stack's beginning", fastStack() == m.AllocationBase);
    std::thread([] { MEMORY_BASIC_INFORMATION o; VirtualQuery(&o, &o, sizeof o); check("the same in another thread", fastStack() == o.AllocationBase); }).join();
    clips();
    std::atomic<bool> stop{false};
    std::thread a(player, 1, std::ref(stop)), b(player, 2, std::ref(stop));
    int stuck = 0, seen = -1;
    for (int i = 0; i < 80 && stuck < 20; i++) { Sleep(100); int t = things + rounds; stuck = t == seen ? stuck + 1 : 0; seen = t; }
    char t[120];
    sprintf_s(t, "two players at once: %d things in %d queues, nobody waits for ever", things.load(), rounds.load());
    check(t, stuck < 20 && rounds > 50);
    if (stuck < 20) { stop = true; a.join(); b.join(); }
    printf(bad ? "fast: FAILED\n" : "fast: ALL PASSED\n");
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), bad != 0);
}
