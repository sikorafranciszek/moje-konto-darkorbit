// Collects palladium on 5-3 until the cargo is full, sells it on 5-2 and comes back.
#pragma once
#include "autopilot.h"

struct PalladiumSettings {
    // Where to look on 5-3, parts of the map from the top left corner
    // At first the fog on the bottom of the map (11857 18000 to 32315 25560), where the ore comes back
    double left = 0.282, top = 0.683, right = 0.77, bottom = 0.975;
    double runBelow = 0.5, goOnAbove = 0.9; // Parts of the health
};

class Palladium : public Autopilot {
public:
    Palladium(Ship& ship, int pilot, PalladiumSettings settings, Log log = {}) : Autopilot(ship, pilot, std::move(log)), settings(settings) {}

    int collected = 0, trips = 0;
    double sold = 0;
    PalladiumSettings settings;

    static bool isPalladium(const Thing& t);

    static const int FIELD = 93, BASE = 92;

private:
    void work() override;
    void entered() override;
    void taken() override { collected++; failed = 0; }
    void cantTake() override;
    bool covered() const override { return world.open("ore_trade"); }
    void uncover() override;
    bool isFull() const { return world.maxCargo > 0 && world.cargo >= world.maxCargo - 0.5; }
    bool defends() const override { return map == FIELD && !selling && !isFull(); } // Going to sell or to collect it isn't there to fight
    bool pickUpNear(const Thing& npc) override { return map == FIELD && world.cargo < world.maxCargo - 0.5 && takeOre(&npc); } // While fighting
    double runBelow() const override { return settings.runBelow; }
    double goOnAbove() const override { return settings.goOnAbove; }

    void sell();
    void collect();
    bool takeOre(const Thing* around = nullptr); // Only what's near that. False if there's none.

    // Selling
    bool selling = false;
    ULONGLONG onBase = 0, opened = 0, lastClick = 0;
    int openTries = 0, sellTries = 0;
    double before = 0, atClick = 0; // The cargo when the trade was opened, and at the last click
    int failed = 0; // Pieces of ore one after another
};
