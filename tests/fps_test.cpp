// Counts the frames our player really runs: fps_test <ocx> <movie> [plain]. The second player stands for Flash in a page.
#include "../src/flash_host.h"
#include "../src/frame_rate.h"
#include <cmath>
#include <cstdio>
#include <stdexcept>
static HWND frame(int x) { // A window inside another one, like in the program
    HWND top = CreateWindowExW(0, L"STATIC", L"Test klatek", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, x, 50, 500, 400, nullptr, nullptr, nullptr, nullptr);
    return CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 480, 360, top, nullptr, nullptr, nullptr);
}
static void wait(int ms) {
    MSG m;
    for (ULONGLONG e = GetTickCount64() + ms; GetTickCount64() < e;) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
    }
}
int wmain(int n, wchar_t** a) {
    OleInitialize(nullptr);
    int bad = 0;
    try {
        { bool ok = frameRate::prepare(LoadLibraryW(a[1])); printf("%s Flash is the known version\n", ok ? "ok   " : "FAIL "); bad += !ok; }
        HWND w1 = frame(50), w2 = frame(600);
        int frames[2] = {};
        frameRate::choose(120);
        frameRate::follow(w1);
        FlashHost game(w1, a[1]), other(w2, a[1]);
        if (n < 4 || wcscmp(a[3], L"nowatch")) frameRate::watch(GetWindow(w1, GW_CHILD), [](MSG& m) { TranslateMessage(&m); DispatchMessageW(&m); });
        game.onCommand = [&](auto&, auto&) { frames[0]++; };
        other.onCommand = [&](auto&, auto&) { frames[1]++; };
        game.load(a[2], L"", L"");
        other.load(a[2], L"", L"");
        for (int want : {120, 160, 180, 200, 240, 60}) {
            frameRate::choose(want);
            wait(1200);
            frames[0] = frames[1] = 0;
            ULONGLONG t = GetTickCount64();
            wait(2500);
            double s = (GetTickCount64() - t) / 1000.0, g = frames[0] / s, o = frames[1] / s;
            bool ok = std::abs(g - (want == 240 ? 280 : want == 160 ? 170 : want)) < want * 0.05 && std::abs(o - 60) < 3;
            printf("%s chosen %d: game %.1f, page %.1f\n", ok ? "ok   " : "FAIL ", want, g, o);
            bad += !ok;
        }
        frameRate::follow(nullptr);
        game.close();
        other.close();
    } catch (const std::exception& e) { printf("ERROR %s\n", e.what()); bad++; }
    printf(bad ? "%d FAILED\n" : "frame rate: ALL PASSED\n", bad);
    fflush(stdout);
    _exit(bad);
}
