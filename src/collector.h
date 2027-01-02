// Only collects boxes, on the map that was chosen, and as an invisible ship if it has the CPU for that. It never shoots.
#pragma once
#include "autopilot.h"

struct CollectorSettings {
    int map = 0; // 0: where the ship is when it starts
    bool bonus = true, sun = true, others = false; // Which boxes
    bool hide = true;      // Uses the cloaking CPU, when it's on one of the quick bars
    double runBelow = 0.5; // Part of the health
};

class Collector : public Autopilot {
public:
    Collector(Ship& ship, int pilot, CollectorSettings settings, Log log = {}) : Autopilot(ship, pilot, std::move(log)), settings(settings) { tellsAll = false; }

    CollectorSettings settings;
    int collected = 0;
    double cloaks = -1; // How often it can still hide, -1 when not known

    enum Box { NONE, BONUS, SUN, OTHER };
    static Box which(const Thing& t); // None also for those that need a key, the cargo of ships, and those with a captcha
    bool takes(const Thing& t) const;

private:
    void work() override;
    void entered() override { note("Jestem na " + starMap::name(map)); }
    void taken() override { collected++; }
    void look() override;
    bool covered() const override { return world.open("ore_trade"); } // A click next to the base of 5-2 can open it
    void uncover() override;
    bool fights() const override { return false; }
    bool fleesPlayers() const override { return true; }
    bool revives() const override { return true; }
    int tries() const override { return 4; }
    double runBelow() const override { return settings.runBelow; }
    bool isLost(const Thing& box) const; // Somebody else will be there first
    void hide();
    void tellOnce(const std::string& text);

    int field = 0;
    ULONGLONG cloakRead = 0, nextHide = 0, hiddenSince = 0, closed = 0;
    int presses = 0;
    bool wasHidden = false;
    std::string told;
};
