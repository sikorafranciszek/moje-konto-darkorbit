#include "fast.h"
#include <intrin.h>
#define CODE __declspec(safebuffers) __declspec(noinline)

volatile FastTools fastTools = {(BYTE*) 1};

// Flash makes its clock useless for side-channel attacks by waiting a random moment (about 0.1 ms) around each reading. Browsers get the same
// by moving the moment at which each millisecond is shown by a random part of it, which costs nothing. This does it like browsers.
static volatile long long zero = -1, shownLast = 1;

CODE int fastTimer(void* object) {
    LARGE_INTEGER c;
    fastTools.counter(&c);
    long long now = fastTools.milliseconds(), perSecond = fastTools.perSecond;
    // The same clock as the rest of Flash uses, but with parts of milliseconds
    long long parts = c.QuadPart / perSecond * 1000000 + c.QuadPart % perSecond * 1000000 / perSecond;
    long long off = zero + parts - now * 1000;
    if (zero == -1 || off < -3000 || off > 3000) zero = now * 1000 - parts;
    long long time = zero + parts, whole = time / 1000;
    unsigned long long h = (unsigned long long) (whole ^ fastTools.secret) * 0x9E3779B97F4A7C15ull;
    h ^= h >> 29; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 32;
    long long shown = whole + (time % 1000 >= (long long) (h % 1000));
    if (shown < shownLast && shownLast - shown < 1000) shown = shownLast;
    shownLast = shown;
    BYTE* start = *(BYTE**) (*(BYTE**) ((BYTE*) object + 0x10) + 8);
    return (int) (shown - *(long long*) (start + 0xF0));
}

// In each frame Flash moves all movie clips to their next frame. The game has 20 to 60 thousand of them, and nearly all have just one frame.
// This leaves out those for which the original (21C300, called with 1 and 0) returns without doing anything, in the same order otherwise.
// Even looking at them takes long, as they're all over the memory. So it's remembered which ones were quiet and when that was, and those are looked
// at again only after a while, so that none waits longer than about 20 ms. The game itself expects 17. One that isn't quiet is never left out.
static const int LIST = 0xDD0;                       // Field of a player: its clips
// What's remembered: the address, in its free bits these two, and on top the time in 1/8 ms. Modern: made for ActionScript 3.
static const unsigned long long QUIET = 1, MODERN = 2, ADDRESS = 0xFFFFFFFFFFFCull;
static volatile int turn = 1, patience = 1;
static volatile unsigned walkClock = 1;
static volatile long long walked = 1, walkTime = 1;  // The usual time between two frames, in 1/16 of a tick

CODE void** fastFirstClip(void** walk, void** out) { // The first call in each frame
    if (*walk == (BYTE*) fastTools.game + LIST) {
        LARGE_INTEGER now;
        fastTools.counter(&now);
        long long took = now.QuadPart - walked, second = fastTools.perSecond;
        walked = now.QuadPart;
        if (took * 30 < second) walkTime = walkTime + took - walkTime / 16;
        walkClock = (unsigned) (now.QuadPart / second * 8000 + now.QuadPart % second * 8000 / second) & 0xFFFF;
        int spare = 160 - (int) (walkTime / 16 * 8000 / second); // The next chance comes a frame later
        patience = fastTools.flatLayerLess && spare > 0 ? spare : 0;
        turn = turn + 1 & 0xFFFFF;
    }
    return fastNextClip(walk, out);
}

CODE void** fastNextClip(void** walk, void** out) {
    BYTE** clips = **(BYTE****) walk + 1;
    int i = *(int*) (walk + 1);
    unsigned long long* seen = *walk == (BYTE*) fastTools.game + LIST && i < FastTools::SEEN ? fastTools.seen : nullptr;
    unsigned time = walkClock, wait = patience;
    const int AHEAD = 32;
    for (; i >= 0; i--) {
        if (i >= AHEAD) if (BYTE* later = clips[i - AHEAD]) {
            unsigned long long known = seen ? seen[i - AHEAD] : 0;
            bool same = (known & ADDRESS) == (unsigned long long) later;
            if (!same || !(known & QUIET) || (time - (unsigned) (known >> 48) & 0xFFFF) >= wait) {
                _mm_prefetch((char*) later + 0x38, _MM_HINT_T0);
                _mm_prefetch((char*) later + 0xD0, _MM_HINT_T0);
                if (!same || !(known & MODERN)) _mm_prefetch((char*) later + 0x70, _MM_HINT_T0);
            }
        }
        BYTE* clip = clips[i];
        if (!clip) {
            if (seen) seen[i] = 0;
            continue;
        }
        unsigned long long known = seen ? seen[i] : 0;
        bool same = (known & ADDRESS) == (unsigned long long) clip;
        if (same && known & QUIET && (time - (unsigned) (known >> 48) & 0xFFFF) < wait) continue;
        bool modern = same && known & MODERN;
        if (!modern || !((i ^ turn) & 63)) { // It never changes, but another clip could have got the same place and address
            BYTE* movie = *(BYTE**) (clip + 0x70);
            modern = movie && movie[0x8F2];
        }
        unsigned short flags = *(unsigned short*) (clip + 0x38);
        bool quiet = !*(void**) (clip + 0xD0) && !(flags & 0x20) && (flags & 0x200 || (modern && !(flags & 2)));
        // The first time as if it was a bit earlier, so later they don't all come in the same frame
        if (seen) seen[i] = (unsigned long long) clip | (quiet ? QUIET : 0) | (modern ? MODERN : 0) | (unsigned long long) (time - (same ? 0 : (i & 3) * wait / 4) & 0xFFFF) << 48;
        if (quiet) continue;
        *(int*) (walk + 1) = i - 1;
        *out = clip;
        return out;
    }
    *(int*) (walk + 1) = -1;
    *out = nullptr;
    return out;
}

// With each move of the mouse Flash asks all the clips whether they want to know, but only old ones can, from before ActionScript 3. The game has one.
static volatile bool onlyOld = false; // In the walk that's going on

CODE bool fastMouse(BYTE* player, int what, bool drawNow) {
    bool before = onlyOld;
    BYTE* limits = *(BYTE**) (player + 0x988);
    onlyOld = player == fastTools.game && !(what & 0x101) && limits && !*(void**) (limits + 0x40); // Otherwise modern ones are asked too
    bool r = ((bool(*)(BYTE*, int, bool)) (fastTools.flash + 0x48FB8))(player, what, drawNow);
    onlyOld = before; // One can lead to another
    return r;
}

CODE void** fastNextForMouse(void** walk, void** out) {
    if (!onlyOld || *walk != (BYTE*) fastTools.game + LIST) return ((void**(*)(void**, void**)) (fastTools.flash + 0x1C3BA0))(walk, out);
    BYTE** clips = **(BYTE****) walk + 1;
    int i = *(int*) (walk + 1);
    for (; i >= 0; i--) {
        BYTE* clip = clips[i];
        if (!clip) continue;
        if (i < FastTools::SEEN && (fastTools.seen[i] & (ADDRESS | MODERN)) == ((unsigned long long) clip | MODERN)) continue;
        BYTE* movie = *(BYTE**) (clip + 0x70);
        if (movie && movie[0x8F2]) continue;
        *(int*) (walk + 1) = i - 1;
        *out = clip;
        return out;
    }
    *(int*) (walk + 1) = -1;
    *out = nullptr;
    return out;
}

// Goes through thousands of pictures that are too old but still used, so can't be thrown away. Once in 64 frames is enough.
CODE void fastPurge(unsigned* pool) {
    if ((pool[0] + 1) & 63) { pool[0]++; return; }
    ((void(*)(unsigned*)) (fastTools.flash + 0x1B758C))(pool);
}

// The space is drawn by the graphics card, and over it there's a flat layer with the windows, texts and bars. Finding what changed in it and
// drawing that takes a third of a frame. When nothing changed Flash shows the new space with the old layer, so that's what it's told in some
// of the frames: never two frames with the layer in a row, and about 60 a second, as in the usual game. When frames without it take over 5 ms,
// in a fight, it's 45 a second, and over 7 ms, in the biggest ones, 33. What changed waits for the next one.
static volatile long long layerDrawn = 1;
static volatile int layerSkipped = 1;
static volatile long long frameSeen = 1, frameTime = 1; // The usual time of a frame without the layer, in 1/16 of a tick

CODE int fastFlatLayer(void* renderer, void* areas) {
    if (!fastTools.flatLayerLess || *(void**) ((BYTE*) renderer + 0x390) != fastTools.game) return ((int(*)(void*, void*)) (fastTools.flash + 0x1C2AD0))(renderer, areas);
    LARGE_INTEGER now;
    fastTools.counter(&now);
    long long took = now.QuadPart - frameSeen;
    frameSeen = now.QuadPart;
    if (layerSkipped && took * 30 < fastTools.perSecond) frameTime = frameTime + took - frameTime / 16; // Not after the layer, nor a hitch
    long long usual = frameTime / 16 * 1000;
    int wait = usual > fastTools.perSecond * 7 ? 30 : usual > fastTools.perSecond * 5 ? 22 : 15; // Milliseconds
    if (!layerSkipped || (now.QuadPart - layerDrawn) * 1000 < fastTools.perSecond * wait) { layerSkipped++; return 0; }
    layerSkipped = 0;
    layerDrawn = now.QuadPart;
    return ((int(*)(void*, void*)) (fastTools.flash + 0x1C2AD0))(renderer, areas);
}

// Flash leaves waiting for the monitor on, so a frame that's a bit late waits for the next refresh. In a window that gives nothing, as Windows
// puts whole frames on the screen anyway.
CODE long fastCreatePicture(void* device, unsigned* settings, void** out) {
    if (settings && settings[10] && settings[15] == 0) settings[15] = 0x80000000; // Windowed, PresentationInterval from default to immediate
    return ((long(__stdcall*)(void*, unsigned*, void**)) fastTools.createPicture)(device, settings, out);
}

// Everything drawn by the graphics card is put in a queue of 64 places for another thread, and Flash woke that thread up for each thing, hundreds
// of times in a frame. Now it's woken up for 8 at a time, and always before Flash waits for it. While it's busy it doesn't need waking up, as it
// looks at the queue again after each thing.
static const int WRITTEN = 0x2308, DONE = 0x230C, FILLED = 0x2318; // Fields of the queue
#define NONE ((BYTE*) 1)
static BYTE* volatile current = NONE;                         // Something is being put in this one, by this thread
static volatile DWORD currentThread = 1;
static BYTE* volatile pending = NONE;                         // The only one that can have something it wasn't told about

CODE static void wakePending(BYTE* next) { // Whoever takes a queue out of there wakes it up, so none is forgotten also with more threads
    BYTE* before = (BYTE*) _InterlockedExchangePointer((void* volatile*) &pending, next);
    if (before == NONE || before == next) return;
    if (*(int volatile*) (before + WRITTEN) != *(int volatile*) (before + DONE)) fastTools.signal(*(HANDLE*) (*(BYTE**) (before + FILLED) + 8));
}

CODE bool fastQueue(BYTE* queue) {
    if (pending != NONE && pending != queue) wakePending(NONE);
    current = queue;
    currentThread = __readgsdword(0x48); // GetCurrentThreadId
    return ((bool(*)(BYTE*)) (fastTools.flash + 0x2A75F0))(queue);
}

CODE void fastSignal(void* event) { // The lock around the numbers was already left
    BYTE* queue = current;
    if (queue != NONE && currentThread == __readgsdword(0x48) && *(void**) (queue + FILLED) == event) {
        _mm_mfence();
        int waiting = (*(int volatile*) (queue + WRITTEN) - *(int volatile*) (queue + DONE)) & 63;
        if (waiting % 8) { // Asleep it gets to 8, busy it finds them itself
            if (pending != queue) wakePending(queue);
            return;
        }
    }
    fastTools.signal(*(HANDLE*) ((BYTE*) event + 8));
}

CODE bool fastWait(void* event, DWORD ms) {
    if (pending != NONE) wakePending(NONE);
    return ((bool(*)(void*, DWORD)) (fastTools.flash + 0x399B20))(event, ms);
}

// The first thing Flash does when it's about to delete a queue: waits until everything in it is drawn
CODE void fastLastWait(BYTE* queue) {
    ((void(*)(BYTE*)) (fastTools.flash + 0x2A90D8))(queue);
    _InterlockedCompareExchangePointer((void* volatile*) &pending, NONE, queue);
    _InterlockedCompareExchangePointer((void* volatile*) &current, NONE, queue);
}

// Each time Flash calls the game's code it first waited a random moment, as with the clock above, against programs that measure time to guess what's
// in the memory. The clock still can't be read exactly, and the only program here is the game.
CODE void fastNoPause(unsigned) {}

// Where this thread's stack begins. Flash asked Windows about the memory each time, but it's also written in the thread's own data.
CODE void* fastStack() { return (void*) __readgsqword(0x1478); }
