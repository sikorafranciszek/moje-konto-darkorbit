// A movie that reads the clock a lot in each frame: busy_test <ocx> <movie>. Shows what exact readings give, and that a full processor doesn't block the window.
#include "../src/flash_host.h"
#include "../src/frame_rate.h"
#include "../src/fast.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
static int timers;
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_TIMER) timers++; return DefWindowProcW(h, m, w, l); }
static void wait(int ms) {
    MSG m;
    for (ULONGLONG e = GetTickCount64() + ms; GetTickCount64() < e;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        for (int i = 0; i < 50 && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); i++) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
}
int wmain(int, wchar_t** a) {
    OleInitialize(nullptr);
    bool known = frameRate::prepare(LoadLibraryW(a[1]));
    WNDCLASSW wc = {}; wc.lpfnWndProc = proc; wc.lpszClassName = L"Busy"; RegisterClassW(&wc);
    HWND top = CreateWindowExW(0, L"Busy", L"Test", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 50, 50, 500, 400, nullptr, nullptr, nullptr, nullptr);
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 0, 0, 480, 360, top, nullptr, nullptr, nullptr);
    frameRate::choose(240);
    frameRate::follow(w);
    FlashHost f(w, a[1]);
    frameRate::watch(GetWindow(w, GW_CHILD), [](MSG& m) { TranslateMessage(&m); DispatchMessageW(&m); });
    int frames = 0;
    f.onCommand = [&](auto&, auto&) { frames++; };
    f.load(a[2], L"", L"");
    SetTimer(top, 1, 50, nullptr); // Timers come after everything else, the mouse and keyboard before them
    double least = 1000;
    int fewest = 60;
    for (int i = 0; i < 2; i++) {
        wait(1000);
        frames = timers = 0;
        wait(3000);
        least = std::min(least, frames / 3.0);
        fewest = std::min(fewest, timers);
        printf("%.1f frames, %d timers of 60\n", frames / 3.0, timers);
    }
    // The clock itself: right, never back, quick, and its steps come at moments that can't be told ahead
    long long start = timeGetTime();
    BYTE inner[0x100] = {}; *(long long*) (inner + 0xF0) = start;
    BYTE* middle[2] = {nullptr, inner}; void* object[3] = {nullptr, nullptr, middle};
    int last = fastTimer(object), worst = 0, back = 0; double spread = 0, sum = 0; int steps = 0;
    LARGE_INTEGER f0, a0, b0; QueryPerformanceFrequency(&f0); QueryPerformanceCounter(&a0);
    for (long long k = 0;; k++) {
        // Windows can stop this for a while at any place, so the right time is between the one before and the one after
        long long before = timeGetTime() - start; int t = fastTimer(object); long long after = timeGetTime() - start;
        worst = std::max(worst, (int) std::max(before - t, t - after)); back += t < last;
        QueryPerformanceCounter(&b0);
        if (t > last) { double ms = (b0.QuadPart - a0.QuadPart) * 1000.0 / f0.QuadPart, part = ms - (long long) ms; sum += part; spread += part * part; steps++; }
        last = t;
        if ((b0.QuadPart - a0.QuadPart) > 2 * f0.QuadPart) { printf("clock: %lld readings in 2 s, at most %d ms off, %d times back, steps spread %.2f ms (0.29 is fully random)\n", k, worst, back, std::sqrt(spread / steps - sum / steps * sum / steps)); break; }
    }
    bool ok = known && least > 235 && fewest > 25 && worst <= 4 /* other programs can stop it between two readings */ && !back && std::sqrt(spread / steps - sum / steps * sum / steps) > 0.2;
    printf(ok ? "busy: ALL PASSED\n" : "busy: FAILED\n");
    fflush(stdout); _exit(!ok);
}
