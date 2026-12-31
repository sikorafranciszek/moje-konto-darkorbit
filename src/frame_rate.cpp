#include "frame_rate.h"
#include "fast.h"
#include <d3d9.h>
#include <atomic>
#include <cstring>
#include <initializer_list>

namespace frameRate {

// Places in DarkFlash.ocx, checked before anything is changed
static const DWORD SWITCH_WRITE = 0x234FA7; // Turns on the limit of 60 in a new player
static const DWORD SETTER_CALL = 0x43477D;  // The only call of the setter behind stage.frameRate
static const DWORD SETTER = 0x4CAFDC, PLAYER_OF_STAGE = 0x4AECFC, WINDOW_OF_PLAYER = 0x343108;
static const DWORD MOVIE = 0x120, RATE = 0x2D8, INTERVAL = 0x2E0; // Fields: movie of a player, and its frames a second and milliseconds a frame

static const DWORD MADE = 0x62E01D0F, SIZE = 0xE2C000; // Exactly this file

static const BYTE switchCode[] = {0x88, 0x8E, 0x93, 0x11, 0x00, 0x00};
static const BYTE setterCode[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10};
static const BYTE stageCode[] = {0x48, 0x8B, 0x41, 0x10, 0x48, 0x8B, 0x48, 0x28, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B, 0x80, 0x38, 0x0A, 0x00, 0x00, 0xC3};
static const BYTE windowCode[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x39, 0x49, 0x70};


static BYTE* base;
static HWND game;
static BYTE* player;
static double chosen = 60, asked = 60; // By the user, by the game

// A frame that took too long isn't made up for, so to get 240 a second a bit more are asked for
static double rate() { return asked != 60 ? asked : chosen == 240 ? 280 : chosen == 160 ? 170 : chosen; } // Something other than its usual 60 is left alone

static void setRate(void* stage, double value) { // Called by Flash instead of its setter, in the thread of the windows
    auto p = ((BYTE*(*)(void*)) (base + PLAYER_OF_STAGE))(stage);
    HWND window = game && p ? ((HWND(*)(void*)) (base + WINDOW_OF_PLAYER))(p) : nullptr;
    if (window && (window == game || IsChild(game, window))) {
        player = p;
        fastTools.game = p;
        asked = value;
        value = rate();
    }
    ((void(*)(void*, double)) (base + SETTER))(stage, value);
}

static bool write(BYTE* at, const void* what, size_t size) {
    DWORD old;
    if (!VirtualProtect(at, size, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(at, what, size);
    VirtualProtect(at, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, size);
    return true;
}

// A call only reaches 2 GB away, so the jump to our function has to be near
static BYTE* jumpsNear(BYTE* place, void* const* to, int count) { // 16 bytes each, null if there's no place
    for (LONGLONG distance = 0x1000000; distance < 0x70000000; distance += 0x100000) for (int sign : {1, -1}) {
        auto p = (BYTE*) VirtualAlloc((void*) (((ULONGLONG) place + sign * distance) & ~0xFFFFULL), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!p) continue;
        const BYTE jump[] = {0x48, 0xB8}, rax[] = {0xFF, 0xE0}; // mov rax, address; jmp rax
        for (int i = 0; i < count; i++) {
            memcpy(p + i * 16, jump, 2);
            memcpy(p + i * 16 + 2, to + i, 8);
            memcpy(p + i * 16 + 10, rax, 2);
        }
        DWORD old;
        if (!VirtualProtect(p, 4096, PAGE_EXECUTE_READ, &old)) { VirtualFree(p, 0, MEM_RELEASE); return nullptr; }
        FlushInstructionCache(GetCurrentProcess(), p, count * 16);
        return p;
    }
    return nullptr;
}

// Flash's own clock is too coarse for more than about 180 frames, so its window is also woken up by this one.
// It draws only when a frame is due, so waking it up more often doesn't make it draw more.
static const UINT TICK = WM_USER + 1; // The message its own clock sends, with 1
static std::atomic<HWND> ticked{nullptr};
static std::atomic<bool> waiting{false}, fast{false};
static WNDPROC flashProc;
static void (*handleMessage)(MSG&);

static DWORD WINAPI clockThread(void*) {
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS); // Windows 10 before 1803, about 1 ms
    if (!timer) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); // Only sleeps and posts
    for (;;) {
        LARGE_INTEGER t;
        t.QuadPart = fast && ticked ? -5000 : -500000; // 0.5 ms or 50 ms
        SetWaitableTimer(timer, &t, 0, nullptr, nullptr, FALSE);
        WaitForSingleObject(timer, INFINITE);
        HWND h = ticked;
        if (h && fast && !waiting.exchange(true)) PostMessageW(h, TICK, 1, 0);
    }
}

// Frames come as posted messages, and Windows gives those before the mouse, keyboard, painting and timers. With a processor that can't keep up
// there'd always be a next frame, so what waits is done before each one.
static void doWhatWaits() {
    MSG m;
    // Only one move of the mouse: each can take a millisecond or two, and until it's done there's always a new one, so 16 made a frame of 30 ms
    bool moved = false;
    for (int i = 0; i < 16 && PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE | PM_QS_INPUT); i++) {
        if (m.message == WM_MOUSEMOVE && moved) break; // The next frame gets the newest place
        if (!PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE | PM_QS_INPUT)) break;
        moved = moved || m.message == WM_MOUSEMOVE;
        handleMessage(m);
    }
    if (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE | PM_QS_PAINT)) handleMessage(m);
    if (PeekMessageW(&m, nullptr, WM_TIMER, WM_TIMER, PM_REMOVE)) handleMessage(m);
}

static LRESULT CALLBACK flashWindow(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == TICK) { // The next one comes only after this frame, otherwise the mouse and keyboard would have to wait
        static bool inside = false;
        if (!inside) {
            inside = true;
            doWhatWaits();
            inside = false;
            if (!IsWindow(h)) return 0; // The game was closed by one of these
        }
        LRESULT r = CallWindowProcW(flashProc, h, msg, w, l);
        waiting = false;
        return r;
    }
    // Some program asking for a description for screen readers makes Flash go through everything on the screen in each frame
    if (msg == WM_GETOBJECT) return 0;
    if (msg == WM_NCDESTROY) { ticked = nullptr; SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR) flashProc); }
    return CallWindowProcW(flashProc, h, msg, w, l);
}

void watch(HWND flash, void (*handle)(MSG&)) {
    static bool started = false;
    if (!flash || !base) return;
    flashProc = (WNDPROC) SetWindowLongPtrW(flash, GWLP_WNDPROC, (LONG_PTR) flashWindow);
    handleMessage = handle;
    waiting = false;
    ticked = flash;
    if (!started) { started = true; CloseHandle(CreateThread(nullptr, 0, clockThread, nullptr, 0, nullptr)); }
}

// Calls in Flash that are led to our replacements, see fast.cpp
struct Call { DWORD from, original; void* to; };
static const Call calls[] = {
    {0x466E47, 0x4B222C, (void*) &fastTimer},
    {0x2491E6, 0x1C3BA0, (void*) &fastFirstClip},
    {0x2492D0, 0x1C3BA0, (void*) &fastNextClip},
    {0x2490F5, 0x1B758C, (void*) &fastPurge},
    {0x2995BD, 0x1C2AD0, (void*) &fastFlatLayer},
    {0x049099, 0x1C3BA0, (void*) &fastNextForMouse},
    {0x29594D, 0x048FB8, (void*) &fastMouse},
    {0x295D80, 0x048FB8, (void*) &fastMouse},
    {0x2964C4, 0x048FB8, (void*) &fastMouse},
    {0x29675B, 0x048FB8, (void*) &fastMouse},
    {0x296CC9, 0x048FB8, (void*) &fastMouse},
    {0x2A74CA, 0x2A75F0, (void*) &fastQueue},
    {0x2A77BE, 0x3997CC, (void*) &fastSignal},
    {0x2A769A, 0x399B20, (void*) &fastWait},
    {0x2A916C, 0x399B20, (void*) &fastWait},
    {0x2A8F23, 0x2A90D8, (void*) &fastLastWait},
    {0x6F0465, 0x6F2DB0, (void*) &fastNoPause},
    {0x6F04FC, 0x6F2DB0, (void*) &fastNoPause},
    {0x6F058D, 0x6F2DB0, (void*) &fastNoPause},
    {0x4AE984, 0x3718E0, (void*) &fastStack},
};

// Flash cleans up unused memory after it grew by a part that depends on how much is used: with over 300 MB, as in this game, by 12.5%, so every
// 2 or 3 seconds. Each time the picture stops for a moment. The table in the player's data is changed for large sizes.
static void cleanUpLessOften(BYTE* b) {
    static const double usual[7] = {2.5, 2, 1.75, 1.5, 1.25, 1.2, 1.125}; // Up to 10, 25, 50, 75, 150, 300 MB and more
    auto table = (double*) (b + 0xC1D528);
    if (!memcmp(table, usual, sizeof usual)) table[4] = table[5] = table[6] = 1.6;
}

static void lead(BYTE* b, const Call& c, BYTE* to) {
    int distance = (int) (to - (b + c.from + 5));
    write(b + c.from + 1, &distance, 4);
}

// All or none: some work only together, without fastWait a queue could wait for ever
static void replaceCalls(BYTE* b) {
    static const int COUNT = sizeof calls / sizeof *calls;
    for (auto& c : calls) {
        int distance = (int) c.original - (int) (c.from + 5);
        if (b[c.from] != 0xE8 || memcmp(b + c.from + 1, &distance, 4)) return;
    }
    LARGE_INTEGER f, now;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&now);
    fastTools.flash = b;
    fastTools.milliseconds = timeGetTime;
    fastTools.counter = QueryPerformanceCounter;
    fastTools.perSecond = f.QuadPart;
    fastTools.signal = SetEvent;
    fastTools.secret = (now.QuadPart ^ (long long) GetCurrentProcessId() << 32) * 0x5851F42D4C957F2Dll;
    MEMORY_BASIC_INFORMATION stack; // Always the same so far, but it's the system's own data
    if (!VirtualQuery(&stack, &stack, sizeof stack) || stack.AllocationBase != fastStack()) return;
    void* to[COUNT];
    for (int i = 0; i < COUNT; i++) to[i] = calls[i].to;
    if (!fastTools.seen) fastTools.seen = (unsigned long long*) VirtualAlloc(nullptr, FastTools::SEEN * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    BYTE* jumps = fastTools.seen ? jumpsNear(b, to, COUNT) : nullptr;
    if (!jumps) return;
    for (int i = 0; i < COUNT; i++) lead(b, calls[i], jumps + i * 16);
    for (auto& c : calls) { // Nothing runs in Flash yet
        int distance = (int) c.original - (int) (c.from + 5);
        if (memcmp(b + c.from + 1, &distance, 4)) continue;
        for (auto& all : calls) lead(b, all, b + all.original);
        return;
    }
}

// Every Direct3D object of a kind shares its functions, only devices have their own copy
static bool replaceFunction(void* object, int index, void* with, void*& old) {
    auto functions = *(void***) object;
    if (functions[index] == with) return true;
    DWORD protection;
    if (!VirtualProtect(functions + index, 8, PAGE_READWRITE, &protection)) return false;
    old = functions[index];
    functions[index] = with;
    VirtualProtect(functions + index, 8, protection, &protection);
    return true;
}

static void* createDevice;
static HRESULT WINAPI newDevice(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags, D3DPRESENT_PARAMETERS* settings, IDirect3DDevice9** device) {
    HRESULT hr = ((decltype(&newDevice)) createDevice)(d3d, adapter, type, window, flags, settings, device);
    void* old = nullptr;
    if (SUCCEEDED(hr) && device && *device && replaceFunction(*device, 13 /* CreateAdditionalSwapChain */, (void*) &fastCreatePicture, old) && old) fastTools.createPicture = old;
    return hr;
}

static void dontWaitForMonitor() {
    HMODULE lib = LoadLibraryExW(L"d3d9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto create = lib ? (decltype(&Direct3DCreate9)) GetProcAddress(lib, "Direct3DCreate9") : nullptr;
    IDirect3D9* d3d = create ? create(D3D_SDK_VERSION) : nullptr;
    if (!d3d) return;
    replaceFunction(d3d, 16 /* CreateDevice */, (void*) &newDevice, createDevice);
    d3d->Release();
}

bool prepare(HMODULE flash) {
    if (base) return true;
    auto b = (BYTE*) flash;
    if (!b) return false;
    auto nt = (IMAGE_NT_HEADERS*) (b + ((IMAGE_DOS_HEADER*) b)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != MADE || nt->OptionalHeader.SizeOfImage != SIZE) return false;
    BYTE call[5] = {0xE8};
    int distance = (int) SETTER - (int) (SETTER_CALL + 5);
    memcpy(call + 1, &distance, 4);
    auto same = [b](DWORD at, const BYTE* code, size_t size) { return memcmp(b + at, code, size) == 0; };
    if (!same(SWITCH_WRITE, switchCode, sizeof switchCode) || !same(SETTER_CALL, call, 5) || !same(SETTER, setterCode, sizeof setterCode)
            || !same(PLAYER_OF_STAGE, stageCode, sizeof stageCode) || !same(WINDOW_OF_PLAYER, windowCode, sizeof windowCode)) return false;

    void* setter = (void*) &setRate;
    BYTE* jump = jumpsNear(b + SETTER_CALL, &setter, 1);
    if (!jump) return false;
    base = b;
    BYTE nothing[sizeof switchCode];
    memset(nothing, 0x90, sizeof nothing);
    distance = (int) (jump - (b + SETTER_CALL + 5));
    if (!write(b + SWITCH_WRITE, nothing, sizeof nothing) || !write(b + SETTER_CALL + 1, &distance, 4)) return false;
    replaceCalls(b);
    cleanUpLessOften(b);
    dontWaitForMonitor();
    return true;
}

void follow(HWND gameWindow) {
    game = gameWindow;
    ticked = nullptr;
    player = nullptr;
    fastTools.game = nullptr;
    asked = 60;
}

void choose(int value) {
    chosen = value;
    fast = value > 120;
    fastTools.flatLayerLess = value > 60;
    if (!player) return;
    auto movie = *(BYTE**) (player + MOVIE);
    if (!movie) return;
    *(double*) (movie + RATE) = rate();
    *(double*) (movie + INTERVAL) = 1000 / rate();
}

}
