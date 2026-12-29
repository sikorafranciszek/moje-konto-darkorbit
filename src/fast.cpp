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

// In each frame Flash moves all movie clips to their next frame. The game has about 20 thousand of them, and nearly all have just one frame.
// This leaves out those for which the original (21C300, called with 1 and 0) returns without doing anything, in the same order otherwise.
CODE void** fastNextClip(void** walk, void** out) {
    BYTE** clips = **(BYTE****) walk + 1;
    int i = *(int*) (walk + 1);
    for (; i >= 0; i--) {
        if (i >= 12) if (BYTE* later = clips[i - 12]) { _mm_prefetch((char*) later + 0x38, _MM_HINT_T0); _mm_prefetch((char*) later + 0x70, _MM_HINT_T0); _mm_prefetch((char*) later + 0xD0, _MM_HINT_T0); }
        BYTE* clip = clips[i];
        if (!clip) continue;
        unsigned short flags = *(unsigned short*) (clip + 0x38);
        if (!*(void**) (clip + 0xD0) && !(flags & 0x20)) {
            if (flags & 0x200) continue;
            BYTE* movie = *(BYTE**) (clip + 0x70);
            if (movie && movie[0x8F2] && !(flags & 2)) continue;
        }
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
// of the frames: never two frames with the layer in a row, and about 60 a second, as in the usual game. When frames get
// heavy, in a big fight, it's 45 a second. What changed waits for the next one.
static volatile long long layerDrawn = 1;
static volatile int layerSkipped = 1;
static volatile long long frameSeen = 1, frameTime = 1; // The usual time of a frame without the layer, in 1/16 of a tick

CODE int fastFlatLayer(void* renderer, void* areas) {
    if (!fastTools.flatLayerLess || *(void**) ((BYTE*) renderer + 0x390) != fastTools.game) return ((int(*)(void*, void*)) (fastTools.flash + 0x1C2AD0))(renderer, areas);
    LARGE_INTEGER now;
    fastTools.counter(&now);
    long long took = now.QuadPart - frameSeen;
    frameSeen = now.QuadPart;
    if (layerSkipped > 1 && took * 30 < fastTools.perSecond) frameTime = frameTime + took - frameTime / 16; // Not after the layer, nor a hitch
    bool heavy = frameTime / 16 * 200 > fastTools.perSecond; // Over 5 ms
    if (!layerSkipped || (now.QuadPart - layerDrawn) * 1000 < fastTools.perSecond * (heavy ? 22 : 15)) { layerSkipped++; return 0; }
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
static BYTE* volatile drawing = (BYTE*) 1;                   // The last one used, only that one can have something it wasn't told about

CODE static void wakeUp(BYTE* queue) { // Things waiting, the lock around the numbers was already left
    _mm_mfence();
    if (*(int volatile*) (queue + WRITTEN) != *(int volatile*) (queue + DONE)) fastTools.signal(*(HANDLE*) (*(BYTE**) (queue + FILLED) + 8));
}

CODE bool fastQueue(BYTE* queue) {
    BYTE* before = drawing;
    if (before != queue && before != (BYTE*) 1) wakeUp(before);
    drawing = queue;
    return ((bool(*)(BYTE*)) (fastTools.flash + 0x2A75F0))(queue);
}

CODE void fastSignal(void* event) {
    BYTE* queue = drawing;
    if (queue != (BYTE*) 1 && *(void**) (queue + FILLED) == event) {
        _mm_mfence();
        int waiting = (*(int volatile*) (queue + WRITTEN) - *(int volatile*) (queue + DONE)) & 63;
        if (waiting % 8) return; // Asleep it gets to 8, busy it finds them itself
    }
    fastTools.signal(*(HANDLE*) ((BYTE*) event + 8));
}

CODE bool fastWait(void* event, DWORD ms) {
    if (drawing != (BYTE*) 1) wakeUp(drawing);
    return ((bool(*)(void*, DWORD)) (fastTools.flash + 0x399B20))(event, ms);
}
