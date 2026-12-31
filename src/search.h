// Searches the memory of the game.
#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

// Goes through all the memory with 4 threads: look(address of the first number, numbers, how many). The buffers are made after the list of
// regions, so they aren't gone through themselves.
template <class F> static void searchMemory(HANDLE process, F look) {
    std::vector<MEMORY_BASIC_INFORMATION> regions;
    MEMORY_BASIC_INFORMATION m;
    for (char* p = nullptr; VirtualQueryEx(process, p, &m, sizeof m); p = (char*) m.BaseAddress + m.RegionSize)
        if (m.State == MEM_COMMIT && m.Type == MEM_PRIVATE && m.Protect == PAGE_READWRITE) regions.push_back(m);
    std::atomic<size_t> next{0};
    auto work = [&] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
        const size_t CHUNK = 4 << 20, OVERLAP = 512; // So nothing is missed at the edges
        auto d = (uint64_t*) VirtualAlloc(nullptr, CHUNK, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!d) return;
        for (size_t i; (i = next++) < regions.size();)
            for (size_t off = 0; off < regions[i].RegionSize; off += CHUNK - OVERLAP) {
                SIZE_T got = 0;
                ReadProcessMemory(process, (char*) regions[i].BaseAddress + off, d, std::min(CHUNK, regions[i].RegionSize - off), &got);
                if (got) look((uint64_t) regions[i].BaseAddress + off, d, got / 8);
                if (off + CHUNK >= regions[i].RegionSize) break;
            }
        VirtualFree(d, 0, MEM_RELEASE);
    };
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; i++) threads.emplace_back(work);
    for (auto& t : threads) t.join();
}
