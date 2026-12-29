// How often Flash goes through the screen for screen readers: reader_test <ocx> <movie>. Counted without and with an outside request, and with our guard.
#include "../src/flash_host.h"
#include "../src/frame_rate.h"
#include <oleacc.h>
#include <cstdio>
#include <thread>
#pragma comment(lib, "oleacc.lib")
static int* walks;
// Counts and goes on to where the call went
static void countCalls(BYTE* lib, std::initializer_list<DWORD> places) {
    BYTE* p = nullptr;
    for (LONGLONG d = 0x2000000; !p; d += 0x100000) p = (BYTE*) VirtualAlloc((void*) ((ULONGLONG) lib + 0xE00000 + d & ~0xFFFFULL), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    walks = (int*) p;
    BYTE* at = p + 64;
    for (DWORD place : places) {
        BYTE* call = lib + place; int rel; memcpy(&rel, call + 1, 4); BYTE* target = call + 5 + rel;
        BYTE code[19] = {0xF0, 0xFF, 0x05}; int d = (int) (p - (at + 7)); memcpy(code + 3, &d, 4); code[7] = 0x48; code[8] = 0xB8; memcpy(code + 9, &target, 8); code[17] = 0xFF; code[18] = 0xE0;
        memcpy(at, code, 19); rel = (int) (at - (call + 5)); DWORD old; VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old); memcpy(call + 1, &rel, 4); at += 32;
    }
}
static void wait(int ms) {
    MSG m;
    for (ULONGLONG e = GetTickCount64() + ms; GetTickCount64() < e;) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
    }
}
int wmain(int, wchar_t** a) {
    OleInitialize(nullptr);
    auto lib = (BYTE*) LoadLibraryW(a[1]);
    frameRate::prepare((HMODULE) lib);
    countCalls(lib, {0x32adfd, 0x32b0eb});
    int result[3] = {};
    for (int mode = 0; mode < 3; mode++) {
        HWND top = CreateWindowExW(0, L"STATIC", L"Test", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 50, 50, 700, 500, nullptr, nullptr, nullptr, nullptr);
        HWND w = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 680, 460, top, nullptr, nullptr, nullptr);
        frameRate::follow(w);
        FlashHost f(w, a[1]);
        HWND flash = GetWindow(w, GW_CHILD);
        if (mode == 2) frameRate::watch(flash, [](MSG& m) { TranslateMessage(&m); DispatchMessageW(&m); });
        f.load(a[2], L"https://gbl6.darkorbit.com/", L"lang=pl");
        wait(2500);
        if (mode) std::thread([flash] { CoInitialize(nullptr); IAccessible* x = nullptr; long n = 0; AccessibleObjectFromWindow(flash, OBJID_CLIENT, IID_PPV_ARGS(&x)); if (x) { x->get_accChildCount(&n); x->Release(); } }).detach();
        wait(1500);
        *walks = 0;
        wait(3000);
        result[mode] = *walks;
        frameRate::follow(nullptr);
        f.close();
        DestroyWindow(top);
    }
    printf("calls in 3 s: not asked %d, asked %d, asked with our guard %d\n", result[0], result[1], result[2]);
    fflush(stdout); _exit(0);
}
