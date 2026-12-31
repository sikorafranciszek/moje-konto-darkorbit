// Reads the live game: the map, everything on it, the game's windows and the cargo. Never writes to the game.
// Meant for a thread of its own: after a jump it goes through the whole memory, that takes a second or two.
#pragma once
#include "earnings.h"
#include "missions.h"
#include "way.h"
#include <windows.h>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct Thing {
    uint64_t address = 0;
    int id = 0;
    std::string kind; // Class in the game, like Ship or Portal
    std::string name;
    std::string look; // Which pattern it's drawn with. For a box that's its type, like BONUS_BOX.
    double x = 0, y = 0;
    double hp = 0, maxHp = 0, shield = 0, maxShield = 0; // 0 when the game doesn't know
    double speed = 0;
    double goalX = 0, goalY = 0; // Where it's flying to
    // Where the game takes clicks for it, in pixels of the game window. As old as the last mouse move.
    double screenX = 0, screenY = 0;
    int clickRadius = 0; // 0 if it can't be clicked
    int attacks = 0;    // Id of the ship it's shooting at, 0 if none
    bool taken = false; // The game shows it gray: it belongs to another player
    std::vector<double> info; // Raw numbers of the label, to tell npcs from players
};

struct GameWindow { // Of the game itself, like its minimap
    bool open = false;
    double x = 0, y = 0, width = 0, height = 0; // Pixels in the window of the game
};

struct World {
    int map = 0, width = 0, height = 0;
    int selected = 0; // Id of the ship selected in the game, 0 if none
    std::vector<Thing> things;
    std::vector<Wall> walls; // Places no ship can fly through
    double cargo = -1, maxCargo = -1; // -1 when not known
    GameWindow minimap;                  // Where the map itself is drawn in it. Not open when it isn't on the screen.
    std::map<std::string, GameWindow> windows; // By the names the game uses: minimap, ore_trade, lost_connection...

    const Thing* find(int id) const { for (auto& t : things) if (t.id == id) return &t; return nullptr; }
    bool open(const std::string& window) const { auto w = windows.find(window); return w != windows.end() && w->second.open; }
};

class WorldReader {
public:
    explicit WorldReader(int pilot, HANDLE process = GetCurrentProcess()) : process(process), pilot(pilot), belongings(pilot, process) {}
    // False while there is no map, like when loading or jumping. The windows are read also then.
    bool read(World& world);
    void read(Missions& missions); // Finding them takes half a second, after that it's quick

private:
    template <class T> bool get(uint64_t at, T& out) const { return ReadProcessMemory(process, (void*) at, &out, sizeof out, nullptr) != 0; }
    uint64_t pointer(uint64_t at) const; // Follows one, 0 if it isn't valid
    const std::string& kind(uint64_t object);
    std::string string(uint64_t s, int longest = 300) const;
    double number(uint64_t bindable) const;
    std::string label(uint64_t bindable) const;
    std::string pattern(uint64_t drawing) const;
    bool isMap(uint64_t object);
    bool isWindow(uint64_t object);
    void findWindows();
    void readWindows(World& world);
    bool readMinimap(uint64_t shown, double x, double y, int depth, GameWindow& out);
    uint64_t findMap();
    Thing object(uint64_t address);
    void readParts(uint64_t address, Thing& o);

    HANDLE process;
    int pilot;
    BelongingsReader belongings;
    uint64_t map = 0;
    std::map<std::string, uint64_t> windows;
    ULONGLONG mapLooked = 0, windowsLooked = 0, belongingsLooked = 0;
    std::unordered_map<uint64_t, std::string> kinds; // By vtable
    std::unordered_map<uint64_t, Wall> walls;        // By address. They don't move. An empty one for a zone that isn't a wall.
    int wallsOf = 0;                                 // The map they are on
    Wall wall(uint64_t zone) const;

    // mission_reader.cpp
    std::vector<uint64_t> items(uint64_t array) const;
    Task task(uint64_t condition, int depth);
    Mission mission(uint64_t quest);
    uint64_t findMissions();
    uint64_t findDeskWindow(double& x, double& y);
    void readDesk(uint64_t shown, double x, double y, int depth, bool visible, MissionDesk& desk, uint64_t& list);
    uint64_t quests = 0;
    int partsSeen = 0;
    ULONGLONG questsLooked = 0;
};

// For more than one thread. What was found in the memory is found for all.
class SharedReader {
public:
    explicit SharedReader(int pilot, HANDLE process = GetCurrentProcess()) : reader(pilot, process) {}
    bool read(World& world) { std::lock_guard<std::mutex> g(lock); return reader.read(world); }
    void read(Missions& missions) { std::lock_guard<std::mutex> g(lock); reader.read(missions); }
private:
    std::mutex lock;
    WorldReader reader;
};
