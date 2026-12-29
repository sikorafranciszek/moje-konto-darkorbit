// Bids in the auctions for credits near their end. Doesn't know about windows, so it can be tested alone.
#pragma once
#include <windows.h>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace auctions {

using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::seconds;

enum Category { HOUR, DAY, WEEK };
extern const char* const IDS[3];    // As on the page
extern const char* const LABELS[3];

struct Item {
    Category category;
    std::string itemId, lootId, name;
    long long current, own; // -1 when the page didn't show a readable number
    std::string key() const { return std::string(IDS[category]) + "|" + lootId + "|" + name; }
};

// What could be read from one copy of the auction page
struct Page {
    std::vector<Item> items;
    std::map<Category, Seconds> timeLeft;
    long long credits = -1;
    bool captcha = false;
    std::string token, message; // Message after a bid
    bool messageIsError = false;
    bool has(Category c) const;
};

Page parsePage(const std::string& html);
long long parseAmount(const std::string& text);
bool parseDuration(const std::string& text, Seconds& out);
std::string jsonCode(const std::string& json);
std::string money(long long amount);

// Bidding must stop and the player has to do something
struct Stop : std::runtime_error { bool captcha; Stop(const std::string& s, bool captcha = false) : std::runtime_error(s), captcha(captcha) {} };
struct Problem : std::runtime_error { using std::runtime_error::runtime_error; };
struct Interrupted {};

// Lets another thread end a wait
class Signal {
public:
    Signal() : event(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
    ~Signal() { CloseHandle(event); }
    Signal(const Signal&) = delete;
    void set() { SetEvent(event); }
    void reset() { ResetEvent(event); }
    void check() const { wait(0); }
    void wait(long long ms) const { if (WaitForSingleObject(event, ms < 0 ? 0 : (DWORD) ms) == WAIT_OBJECT_0) throw Interrupted(); }
private:
    HANDLE event;
};

// Talks to the auction page of one server. The SID is sent to that server only.
class Client {
public:
    Client(const std::string& base, const std::string& sid); // https://gbl6.darkorbit.com, tests use a local address
    Page load(const std::set<Category>& wanted, const Signal& stop);
    Page bid(const Item& item, long long amount, const std::string& token, const Signal& stop);
private:
    std::string send(const std::string& path, const std::string* form, int redirects, const Signal& stop);
    std::mutex lock;
    std::string host, sid, lastPage;
    int port;
    bool secure;
    ULONGLONG lastRequest = 0;
};

struct Target { std::string key, name; Category category; long long max; };

struct Settings {
    int secondsBefore;
    long long step, reserve;
    int hourEndMinute; // When hourly auctions end, used only if the page shows no clock, -1 is none
    bool dryRun;
    std::vector<Target> targets;
};

using Ends = std::map<Category, Clock::time_point>;

struct Listener {
    std::function<void(const std::string&)> log;
    std::function<void(const Page&, const Ends&)> page;
};

// Works until stopped by the signal (returns an empty text) or by a problem (returns the reason)
class Sniper {
public:
    Sniper(Client& client, const Settings& settings, const Listener& listener, const Signal& stop) : client(client), s(settings), listener(listener), stop(stop) {}
    std::string run();
    bool stoppedByCaptcha = false;
private:
    void loop();
    void fight(Clock::time_point end);
    void refresh();
    std::string refusal(const Target& t, long long amount, long long credits) const;
    Client& client;
    const Settings s;
    const Listener& listener;
    const Signal& stop;
    std::set<Category> wanted, warnedNoClock;
    Ends ends;
};

}
