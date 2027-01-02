// What a bot sees and can do. The real one is pilot.h, tests have a made-up one.
#pragma once
#include "world.h"

enum Touch { CLICKED, FAR_AWAY, COVERED }; // Covered: something else would get the click

class Ship {
public:
    virtual ~Ship() = default;
    virtual bool read(World& world) = 0;                        // False when there's no map, like when loading
    virtual void flyTo(World& world, double x, double y) = 0;   // Units of the map
    virtual Touch touch(World& world, int id) = 0;              // Clicks on something on the map
    virtual void key(int code) = 0;
    virtual void clickAt(double x, double y) = 0;               // Pixels of the game's window
    virtual void read(Missions&) {}
    virtual void read(Cloak&) {}
    virtual void read(Wreck&) {}
    virtual void scroll(double, double, int) {}                 // The wheel over a place in the window, down is above 0. 120 is one step.
    virtual void reconnect() = 0;
    virtual void lookAgain() {}                                 // Something isn't as expected: searches for the game's windows from the beginning
    virtual ULONGLONG now() = 0;                                // Milliseconds
};
