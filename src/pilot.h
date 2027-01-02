// Steers the ship with messages sent straight to the game's window. Works also when it can't be seen, and the real mouse isn't used.
// The game's own functions aren't called: the one for flying tells the server about calls from outside, and that's not worked around here.
// Flying goes through the minimap, where there's nothing to hit by accident. Things on the map are only clicked in a
// spot that the game itself counts as belonging to that one thing.
#pragma once
#include "ship.h"

class Pilot : public Ship {
public:
    Pilot(HWND flash, int pilot, SharedReader& reader) : flash(flash), pilot(pilot), reader(reader) {}
    bool read(World& world) override { return reader.read(world); }
    void read(Missions& missions) override { reader.read(missions); }
    void read(Cloak& cloak) override { reader.read(cloak); }
    void read(Wreck& wreck) override { reader.read(wreck); }
    void scroll(double x, double y, int down) override;
    void flyTo(World& world, double x, double y) override;
    Touch touch(World& world, int id) override;
    void key(int code) override;
    void clickAt(double x, double y) override { click({x, y}); }
    void reconnect() override; // Clicks the button of the "connection lost" message
    void lookAgain() override { reader.lookAgain(); }
    ULONGLONG now() override { return GetTickCount64(); }

private:
    struct Point { double x, y; };
    // Makes the game update where everything is on the screen, then reads it. Needed right before clicking on something.
    bool look(World& world, int what);
    Touch searchBase(const World& world, const Thing& ship, const Thing& base);
    Touch clickOn(const World& world, const Thing& ship, const Thing& what);
    void click(Point p);
    Point size() const;
    Point guess(const Thing& ship, const Thing& o) const; // Roughly where something is drawn
    bool inTheOpen(Point p) const; // Away from the edges, where the game's own windows are
    bool uncovered(const World& world, Point p) const; // More than that: anywhere between its menus where no window is open
    bool isFree(const World& world, const Thing& ship, Point p, int except, const Thing* like = nullptr) const; // like: others of the same kind don't matter

    HWND flash;
    int pilot; // Id of our ship
    SharedReader& reader;
    int reconnects = 0;
    // Where to click on a base that doesn't say it. Stays at what was tried last, that's what worked.
    size_t baseSpot = 0;
    int baseTried = 0;
    ULONGLONG baseClicked = 0;
};
