// What the pilot has, read from the running game, and what's earned from it in an hour.
#pragma once
#include <windows.h>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

struct Belongings {
    static const int COUNT = 4; // Credits, uridium, experience, honor
    double of[COUNT] = {};
};

// Only reads the memory of the game. It runs in this program, another process is just for tests. Use it from one thread.
class BelongingsReader {
public:
    explicit BelongingsReader(int pilot, HANDLE process = GetCurrentProcess()) : pilot(pilot), process(process) {}
    bool read(Belongings& out); // Quick, false until find() gave true or when the game moved it
    bool find(std::vector<uint64_t>* all = nullptr); // Goes through all the memory, takes a second or two. With a list it only fills that.
    bool cargo(double& has, double& most); // The same as with read()
private:
    template <class T> bool get(uint64_t at, T& out) const;
    uint64_t pointer(uint64_t at) const;
    bool isIt(uint64_t object, Belongings& out) const;
    int pilot;
    HANDLE process;
    uint64_t object = 0;
};

class Earnings {
public:
    struct Row { double has, earned, spent, perHour, perHourLately; }; // Below 0: too early to tell
    void add(const Belongings& now, double seconds); // At any moment that only goes up
    void reset();
    Row row(int which) const;
    double time() const { return active; } // Seconds with the game on
private:
    struct Payment { double amount, at; };
    struct Moment { double at, earned[Belongings::COUNT]; };
    bool any = false;
    Belongings last;
    double lastSeconds = 0, active = 0;
    double earned[Belongings::COUNT] = {}, spent[Belongings::COUNT] = {};
    std::vector<Payment> payments[Belongings::COUNT];
    std::deque<Moment> moments; // Of the last 10 minutes
};
