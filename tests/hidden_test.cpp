// The game has to go on and take clicks while its window can't be seen: hidden_test <ocx> <movie>
#include "../src/flash_host.h"
#include "../src/frame_rate.h"
#include <cstdio>
#include <string>
static int bad, asIfUser;
static HWND top, flash;
static void check(const char* what, bool ok) { printf("%s%s\n", ok ? "ok    " : "FAIL  ", what); bad += !ok; }
static void wait(int ms) {
    MSG m;
    for (ULONGLONG e = GetTickCount64() + ms; GetTickCount64() < e;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        for (int i = 0; i < 50 && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); i++) {
            INPUT_MESSAGE_SOURCE from = {};
            if (m.message == WM_LBUTTONDOWN && (!GetCurrentInputMessageSource(&from) || from.originId != IMO_UNAVAILABLE)) asIfUser++;
            TranslateMessage(&m); DispatchMessageW(&m); }
    }
}
int wmain(int, wchar_t** a) {
    OleInitialize(nullptr);
    frameRate::prepare(LoadLibraryW(a[1]));
    top = CreateWindowExW(0, L"STATIC", L"Test", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 50, 50, 900, 700, nullptr, nullptr, nullptr, nullptr);
    HWND w = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 0, 0, 800, 600, top, nullptr, nullptr, nullptr);
    frameRate::choose(240);
    frameRate::follow(w);
    FlashHost f(w, a[1]);
    flash = GetWindow(w, GW_CHILD);
    frameRate::watch(flash, [](MSG& m) { TranslateMessage(&m); DispatchMessageW(&m); });
    int frames = 0, clicks = 0;
    std::wstring place;
    f.onCommand = [&](auto& what, auto& more) { if (what == L"c") { clicks++; place = more; } else frames++; };
    f.load(a[2], L"", L"");
    wait(1500);
    auto look = [&](const char* how) {
        frames = clicks = 0;
        for (int i = 0; i < 5; i++) {
            LPARAM at = MAKELPARAM(100 + i * 50, 200 + i * 10);
            PostMessageW(flash, WM_MOUSEMOVE, 0, at);
            PostMessageW(flash, WM_LBUTTONDOWN, MK_LBUTTON, at);
            wait(30);
            PostMessageW(flash, WM_LBUTTONUP, 0, at);
            wait(270);
        }
        char t[200];
        sprintf_s(t, "%s: %.0f frames a second, %d of 5 clicks, the last at %ls", how, frames / 1.5, clicks, place.c_str());
        check(t, frames > 20 && clicks == 5 && place == L"300 240");
    };
    look("seen");
    ShowWindow(w, SW_HIDE); wait(200); look("another view in front");
    ShowWindow(top, SW_HIDE); wait(200); look("the whole program hidden");
    frameRate::choose(30); wait(200); look("hidden, 30 wanted");
    frameRate::choose(240);
    ShowWindow(w, SW_SHOWNA); ShowWindow(top, SW_SHOWNA); wait(200); look("seen again");
    ShowWindow(top, SW_SHOWMINNOACTIVE); wait(200); look("minimized");
    check("the program's own clicks can be told from the user's", !asIfUser);
    printf(bad ? "hidden: FAILED\n" : "hidden: ALL PASSED\n");
    fflush(stdout);
    _exit(bad != 0);
}
