// The game closed and started again, with the real Flash and movies drawn by the graphics card: reopen_test <ocx> <movies...>
#include "../src/flash_host.h"
#include "../src/frame_rate.h"
#include <cstdio>
#include <memory>
static HWND mouseOver;
static void wait(int ms) { // The mouse moves all the time and clicks
    MSG m;
    int at = 0;
    for (ULONGLONG e = GetTickCount64() + ms; GetTickCount64() < e;) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
        if (IsWindow(mouseOver)) {
            at++;
            LPARAM place = MAKELPARAM(20 + at * 7 % 400, 20 + at * 3 % 300);
            PostMessageW(mouseOver, WM_MOUSEMOVE, 0, place);
            if (at % 20 == 0) { PostMessageW(mouseOver, WM_LBUTTONDOWN, MK_LBUTTON, place); PostMessageW(mouseOver, WM_LBUTTONUP, 0, place); }
        }
        for (int i = 0; i < 50 && PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE); i++) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
}
static LONG WINAPI crashed(EXCEPTION_POINTERS* e) { printf("FAIL  crash %08lx\nreopen: FAILED\n", e->ExceptionRecord->ExceptionCode); fflush(stdout); TerminateProcess(GetCurrentProcess(), 1); return 0; }
int wmain(int n, wchar_t** a) {
    SetUnhandledExceptionFilter(crashed);
    OleInitialize(nullptr);
    bool ok = frameRate::prepare(LoadLibraryW(a[1]));
    HWND top = CreateWindowExW(0, L"STATIC", L"Test", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 50, 50, 500, 400, nullptr, nullptr, nullptr, nullptr);
    frameRate::choose(240);
    for (int movie = 2; movie < n; movie++) for (int i = 0; i < 5; i++) {
        HWND w = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 0, 0, 480, 360, top, nullptr, nullptr, nullptr);
        frameRate::follow(w);
        int frames = 0;
        {
            FlashHost f(w, a[1]);
            frameRate::watch(GetWindow(w, GW_CHILD), [](MSG& m) { TranslateMessage(&m); DispatchMessageW(&m); });
            f.onCommand = [&](auto&, auto&) { frames++; };
            f.load(a[movie], L"", L"");
            mouseOver = GetWindow(w, GW_CHILD);
            wait(1000);
        }
        frameRate::follow(nullptr);
        DestroyWindow(w);
        wait(150);
        int least = 20; // That it goes on at all. How fast is for the other tests, and they may run at the same time.
        printf("%s%ls, time %d: %d frames\n", frames > least ? "ok    " : "FAIL  ", wcsrchr(a[movie], L'\\') + 1, i + 1, frames);
        ok = ok && frames > least; // It should go on without a crash, other tests started at the same time slow it down
    }
    printf(ok ? "reopen: ALL PASSED\n" : "reopen: FAILED\n");
    fflush(stdout);
    _exit(!ok);
}
