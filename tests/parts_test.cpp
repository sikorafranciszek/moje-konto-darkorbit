// Earnings, the remembered login and signed updates, without windows: parts_test <folder with signed_sample.txt> [pid and pilot id of a running game]
#include "../src/earnings.h"
#include "../src/remember.h"
#include "../src/update.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
static int bad;
static void check(const char* what, bool ok) { printf("%s%s\n", ok ? "ok    " : "FAIL  ", what); bad += !ok; }
static std::string file(const std::wstring& path) { std::ifstream f(path, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
static bool refused(const std::string& text) { try { update::readSigned(text); return false; } catch (const std::runtime_error&) { return true; } }
static bool near_(double a, double b) { return std::fabs(a - b) < 0.5; }

int wmain(int n, wchar_t** a) {
    SetConsoleOutputCP(CP_UTF8);
    if (n == 3 && !wcscmp(a[1], L"remember")) return !remember::save(a[2], "gbl6", "0123456789abcdef0123456789abcdef"); // Made up, for tests/start.js
    if (n > 3) { // Reads a real game
        BelongingsReader r(_wtoi(a[3]), OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, _wtoi(a[2])));
        Belongings b;
        ULONGLONG t = GetTickCount64();
        bool found = r.find(), read = r.read(b);
        printf("found %d in %llu ms, read %d: credits %.0f uridium %.0f experience %.0f honor %.0f\n", found, GetTickCount64() - t, read, b.of[0], b.of[1], b.of[2], b.of[3]);
        return !found;
    }
    {
        Earnings e;
        Belongings b{{1000000, 5000, 100, -7}};
        e.add(b, 100);
        check("nothing is earned at first", e.row(0).earned == 0 && e.row(0).has == 1000000 && e.row(3).has == -7 && e.row(0).perHour < 0);
        for (int s = 1; s <= 1800; s++) { b.of[0] += 100; if (s % 60 == 0) b.of[1] += 10; e.add(b, 100 + s); }
        check("half an hour", near_(e.time(), 1800) && near_(e.row(0).earned, 180000) && near_(e.row(0).perHour, 360000) && near_(e.row(1).perHour, 600) && near_(e.row(0).perHourLately, 360000));
        b.of[0] -= 5000000 - 3000000; // An offer of 2 millions
        e.add(b, 1901);
        check("spending isn't a loss of earnings", near_(e.row(0).earned, 180000) && near_(e.row(0).spent, 2000000));
        b.of[0] += 2000000; // Somebody bid more
        e.add(b, 1902);
        check("money back isn't earned", near_(e.row(0).earned, 180000) && near_(e.row(0).spent, 0));
        double before = e.time();
        e.add(b, 9000); // The game was off for two hours
        check("time without the game doesn't count", e.time() - before <= 5);
        for (int s = 1; s <= 700; s++) { b.of[0] += 1000; e.add(b, 9000 + s); }
        check("the last 10 minutes on their own", near_(e.row(0).perHourLately / 1000, 3600) && e.row(0).perHour < 2000000);
        e.reset();
        check("from the start again", e.time() == 0 && e.row(0).earned == 0);
        e.add(b, 1); e.add(b, 30);
        check("too early to tell", e.row(0).perHour < 0);
    }
    {
        wchar_t temp[MAX_PATH];
        GetTempPathW(MAX_PATH, temp);
        std::wstring path = std::wstring(temp) + L"parts_test_login.dat";
        std::string server, sid, made = "0123456789abcdef0123456789abcdef"; // Made up
        remember::forget(path);
        check("nothing remembered", !remember::load(path, server, sid));
        check("remembers", remember::save(path, "gbl6", made) && remember::load(path, server, sid) && server == "gbl6" && sid == made);
        std::string raw = file(path);
        check("can't be read in the file", !raw.empty() && raw.find(made) == std::string::npos && raw.find("gbl6") == std::string::npos);
        raw[raw.size() / 2] ^= 1;
        std::ofstream(path, std::ios::binary) << raw;
        check("a damaged one is refused", !remember::load(path, server, sid));
        remember::forget(path);
        check("forgets", !remember::load(path, server, sid) && file(path).empty());
    }
    {
        check("versions", update::newer("1.10.0", "1.9.2") && update::newer("2", "1.99.99") && update::newer("1.1.1", "1.1") && !update::newer("1.1.0", "1.1.0") && !update::newer("1.1", "1.1.0") && !update::newer("1.0.9", "1.1.0") && !update::newer("x", "1") && !update::newer("", "1"));
        std::string good = file(std::wstring(a[1]) + L"\\signed_sample.txt");
        try {
            auto r = update::readSigned(good);
            check("our signature", r.version == "0.0.1" && r.size == file(std::wstring(a[1]) + L"\\signed_sample.bin").size());
        } catch (const std::exception& e) { check(e.what(), false); }
        std::string other = good; other.replace(other.find("0.0.1"), 5, "9.0.1");
        check("another version with the same signature", refused(other));
        other = good; size_t sum = other.find('\n', other.find("0.0.1")) + 1; other[sum] = other[sum] == '0' ? '1' : '0';
        check("another program with the same signature", refused(other));
        other = good; other[other.size() - 20] = other[other.size() - 20] == 'A' ? 'B' : 'A';
        check("another signature", refused(other));
        check("rubbish", refused("") && refused("<html>") && refused("\n\n\n\n\n\n") && refused(good.substr(0, good.size() / 2)));
    }
    printf(bad ? "%d FAILED\n" : "parts: ALL PASSED\n", bad);
    return bad;
}
