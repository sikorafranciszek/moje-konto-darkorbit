// What every bot here does the same: flies around walls and mines and between the maps, fights, runs away when beaten, connects again.
#pragma once
#include "ship.h"
#include "star_map.h"
#include <functional>
#include <map>

class Autopilot {
public:
    using Log = std::function<void(const std::string&)>;
    Autopilot(Ship& ship, int pilot, Log log) : ship(ship), pilot(pilot), log(std::move(log)) {}
    virtual ~Autopilot() = default;
    void tick(); // About 5 times a second
    virtual bool hurries() const { return false; } // Then more often

    std::string status = "Zaczynam";
    std::string finished; // Why it stopped by itself, then it does nothing more
    bool again = false;   // It would go on if the game was loaded again
    int loads = 0;        // How often that was done lately, from outside
    int kills = 0;
    int deaths = 0;       // Since it started, only counted when it goes on after them
    World world; // As it was in the last tick
    std::vector<Spot> way; // Where it flies one after another
    int target = 0; // The ship it fights

    static bool isNpc(const Thing& t);
    static bool isMine(const Thing& t);
    static bool isEnemy(const Thing& t, const Thing& me); // A player of another company or at war

protected:
    virtual void work() = 0;                                  // When it isn't running away, fighting or lost
    virtual void entered() {}                                 // On another map
    virtual void look() {}                                    // Each time, before anything is decided
    virtual bool covered() const { return false; }            // One of the game's windows is over the map, so nothing there can be clicked
    virtual void uncover() {}                                 // Closes it
    virtual bool pickUpNear(const Thing&) { return false; }   // Something to do while it fights there. True when it flies to that.
    virtual bool tooStrong(const std::string& name) const;    // Not to be fought off, only left behind
    virtual bool isWanted(const std::string&) const { return false; } // Has to be destroyed, however long it takes
    virtual bool defends() const { return true; }             // Whether it fights off who shoots at it now. Not when it's on its way to another map, then it flies on.
    virtual double patience() const { return 25; }            // Seconds that a fight with one that only shoots at us may take
    virtual bool fights() const { return true; }              // Otherwise it never shoots at anyone, whatever they do
    virtual bool fleesPlayers() const { return false; }       // To a gate as soon as a player shoots at it, however much health there is
    virtual bool revives() const { return false; }            // Has the ship repaired at the next gate after it was destroyed. The game may take uridium for that.
    virtual int tries() const { return 1000; }                // How often it clicks on one thing before it leaves it there
    virtual void destroyed(const std::string&) {}
    virtual void taken() {}                                   // What take() went for
    virtual void cantTake() {}
    virtual void beaten(const std::string&) {}                // It runs away. By whom, if it was fighting
    virtual double runBelow() const { return 0.5; }           // Part of the health
    virtual double goOnAbove() const { return 0.9; }

    void finish(const std::string& why);
    void loadAgain(const std::string& why); // The game doesn't do what it should. Stops for good when that was tried often enough.
    void say(const std::string& text);
    void note(const std::string& text) { if (log) log(text); }
    bool tellsAll = true; // Also each thing it goes for, not only what note() is for
    void fly(double x, double y, bool exactly = false); // Exactly there also if a mine is close to it
    void travel(int to);
    void jump();
    void aim(const Thing& npc); // Then it's fought until it's gone
    Spot targetPlace() const { return lastPlace; } // Where it was last seen
    bool hurting() const { return target && lowest < 0.999; } // The one it aims at
    bool take(const std::function<bool(const Thing&)>& wanted, const Thing* around = nullptr); // The nearest of those things, only next to that ship if there's one. False if there's none.
    void roam(const Wall& area); // Flies around there to see things
    bool someoneElses(const Thing& npc) const;
    bool isToFight(const Thing& t) const; // An npc that shoots at us, and that can be fought
    bool isSpared(int id) const { auto s = spared.find(id); return s != spared.end() && now < s->second; }
    bool nearMine(Spot from, Spot to, double distance) const; // Anywhere on the straight line
    double away(double x, double y) const;
    bool atEnd() const { return way.size() == 1 && away(way[0].x, way[0].y) < 60; } // Next to a wall that isn't quite where it wanted to go
    double reach(Spot to) const; // How far it is around the walls, below 0 when there's no way to it
    int company() const;
    const Gate* nearestGate() const;

    Ship& ship;
    int pilot;
    Thing me;
    ULONGLONG now = 0, arrived = 0;
    int map = 0;
    int box = 0; // What it's going to take
    std::map<int, ULONGLONG> ignored; // Things not to go for, until when

private:
    void follow();
    bool holdFire();
    bool lost();
    bool revive(bool dead);
    bool danger();
    void run();
    bool passes() const; // Only flies through here and leaves those that shoot alone
    bool goesOn() const; // The gate that it was flying to anyway is the best one to run to
    void turnBack();
    bool defend();
    void fight();
    void circle(const Thing& npc, double radius);
    bool canFly(Spot s) const;
    void spare(int seconds, const std::string& why);
    std::vector<Wall> mines(Spot to, bool exactly) const; // What to fly around because of them

    Log log;
    ULONGLONG started = 0, seen = 0, lastFlight = 0, lastKey = 0;
    Spot wayTo{-1, -1}, stillAt{-1, -1};
    ULONGLONG wayFound = 0, stillSince = 0;
    int stuck = 0;
    int still = 0; // How often in a row it didn't move at all
    ULONGLONG stoodAt = 0; // When that was the last time
    long long minesSeen = 0;
    // Broken connection
    ULONGLONG lostSince = 0, lastReconnect = 0;
    int clicked = 0; // How often on the button, since it's been lost
    std::vector<ULONGLONG> reconnects;
    // After it was destroyed
    ULONGLONG wreckSince = 0, wreckClicked = 0, wreckReady = 0;
    int wreckClicks = 0;
    bool repairing = false; // Its last click was on the button
    std::vector<ULONGLONG> wrecks; // When, in the last hour
protected:
    bool running = false; // Away
private:
    ULONGLONG shotByPlayer = 0, hurt = 0;
    bool reached = false; // The gate it runs to
    double lastHealth = 0;
    std::vector<std::pair<ULONGLONG, double>> hits; // When and how much, in the last moments
    double losing = 0;             // Health a second
    bool onward = false;           // It runs to the gate that it was flying to anyway
    bool turned = false;           // Already counted
    std::map<int, int> turnedBack; // How often it was beaten back on its way through that map
    // Fighting
    std::string targetName;
    bool hunted = false; // Not one that shot at us
    Spot lastPlace{0, 0};
    double lowest = 1;
    ULONGLONG targetSince = 0, inRange = 0, lastDamage = 0, lastSelect = 0, lastShot = 0, lastTurn = 0, lastSeen = 0, lastRange = 0;
    double range = 600;        // How far the weapons reach, as seen from whether the npc is hurt. Stays for the next fights.
    double approach = 550;     // How near it has to be to be selected
    double lastValue = -1;     // Its health and shield
    Spot velocity{0, 0};       // Of the npc, units a second. The game doesn't say its speed.
    bool backwards = false;    // Which way around
    ULONGLONG turnedAt = 0;
    double power = 0;          // Damage our weapons do in a second, 0 when not known yet. Learned from the fights.
    double dealt = 0;          // In this fight
    std::map<std::string, ULONGLONG> slow; // Npcs that take too long to destroy, by their name: until when to leave them alone
    ULONGLONG firstHit = 0;
    int hitsDone = 0;
    double hitting = 0; // Seconds in which the shots reached it
    // An attack on a player that has to stop
    ULONGLONG lastHold = 0;
    int heldFrom = 0;
    double heldHealth = 0;
    bool attackKey(int on); // The key is a switch: only pressed while that ship is the selected one
    std::map<int, ULONGLONG> spared; // Until when
    // Flying between maps
    const Gate* gate = nullptr;
    int gateTo = 0;
    ULONGLONG atGate = 0;
    std::vector<const Gate*> badGates;
    // Collecting
    Spot boxAt{0, 0};
    ULONGLONG boxSince = 0, boxClicked = 0;
    int boxClicks = 0;
    std::map<int, std::pair<ULONGLONG, int>> hidden; // Things that something covered: until when to leave them, and how often it was so
    // Looking around
    struct Squares { std::map<std::pair<int, int>, ULONGLONG> visited; std::map<std::pair<int, int>, int> finds; std::map<std::pair<int, int>, ULONGLONG> blocked; }; // Of 1000 units: when they were last seen, how much was there, and until when not to fly to those that can't be reached
    std::map<int, Squares> squares; // By the map
    Spot roamTo{0, 0};
    ULONGLONG roamSince = 0;
};
