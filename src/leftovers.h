// A game that was closed isn't always gone from the memory, and what's left looks just like the one that runs. Nothing changes in it any more, that's how it's known.
#pragma once
#include <windows.h>
#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

namespace leftovers {

inline std::mutex lock;
inline std::map<uint64_t, uint64_t> known; // Address and a sum of what was there. Only of this program.

inline uint64_t sum(HANDLE process, uint64_t at) {
    BYTE bytes[0x1B0];
    SIZE_T got = 0;
    size_t length = sizeof bytes;
    if (!ReadProcessMemory(process, (void*) at, bytes, length, &got) && !ReadProcessMemory(process, (void*) at, bytes, length = 0x58, &got)) return 0;
    uint64_t s = 14695981039346656037ull;
    for (size_t i = 0; i < length; i++) s = (s ^ bytes[i]) * 1099511628211ull;
    return s | 1;
}

inline void set(const std::vector<uint64_t>& all) { // With no game running
    std::map<uint64_t, uint64_t> now;
    for (uint64_t a : all) now[a] = sum(GetCurrentProcess(), a);
    std::lock_guard<std::mutex> g(lock);
    known = std::move(now);
}

inline bool is(HANDLE process, uint64_t at) {
    if (process != GetCurrentProcess()) return false;
    std::lock_guard<std::mutex> g(lock);
    auto k = known.find(at);
    return k != known.end() && k->second == sum(process, at);
}

}
