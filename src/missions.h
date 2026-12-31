// The game's missions: what is accepted, what mission control offers, and what a mission wants from the pilot.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

struct Task { // One condition of a mission, with the conditions that belong to it
    std::string type, text; // Like KILL_NPC, "Zniszcz Mordonowie."
    double done = 0, goal = 0;
    bool open = true; // Later steps are closed until the ones before are done
    bool completed = false;
    std::vector<Task> parts;
    bool finished() const { return completed || (goal > 0 && done >= goal); }
};

struct Mission {
    int id = 0;
    std::string title;
    bool completed = false;
    std::vector<Task> tasks;
};

struct MissionOffer {
    int id = 0;
    std::string title;
    bool available = false, done = false;
};

struct Place { double x = 0, y = 0, width = 0, height = 0; bool shown = false; double midX() const { return x + width / 2; } double midY() const { return y + height / 2; } };

// The window of mission control. Everything in pixels of the game's window.
struct MissionDesk {
    bool open = false;
    int tab = -1; // From the left: normal, challenges, daily, weekly, of an event
    std::vector<Place> tabs;
    std::vector<MissionOffer> offers; // In the order of the list
    Place list;
    double scrolled = 0;           // How far down the list is
    std::map<int, Place> rows;     // Those that are drawn, by the mission. They may be cut off by the edge of the list.
    int selected = 0;              // Mission in the list
    Mission details;               // Of the selected one, a moment later
    Place accept, close;
    int freePlaces = -1;           // How many more can be accepted, -1 when not known
};

struct Missions {
    bool known = false; // False while the game is loading
    std::vector<Mission> accepted;
    MissionDesk desk;
};

// ---- What to do for them

std::string npcKey(const std::string& name);            // "..::{ Boss Mordon }::.." and "Boss-Mordonowie" are both "boss mordon"

struct Goal {
    enum Kind { KILL, COLLECT, VISIT, STAY, RETURN };
    Kind kind = KILL;
    int mission = 0;
    std::string title, text;
    double done = 0, goal = 0;
    std::set<std::string> npcs;  // Keys, see npcKey. Empty: any, or the one that's named below
    std::string unknown;         // Letters of the text when it names an npc that isn't known here
    std::set<std::string> boxes; // What the box looks like: FROM_SHIP, BONUS_BOX, ore_0...
    std::set<std::string> drops; // Npcs that leave a box with it, when it's an ore
    std::vector<int> maps;       // Where it can be done. Empty: anywhere
    double x = -1, y = -1;       // The place on the map, if it matters
    bool isOn(int map) const;
    bool wants(const std::string& npc) const; // By the name of a ship
    bool hunts(const std::string& npc) const { return wants(npc) || drops.count(npcKey(npc)); }
};

struct MissionPlan {
    std::vector<Goal> goals;           // To do now
    std::vector<Goal> later;           // After those
    std::vector<std::string> manual;   // Left for the user
    std::vector<std::string> blockers; // Conditions that the bot could break just by flying around. Then the mission isn't touched.
    std::set<std::string> forbidden;   // Npcs that must not be killed
    bool whole = true;                 // Whether the bot can do all of it, also the later steps
    double hurry = 0;                  // Seconds it has to be done in, 0 when there's no limit
};

// company: 1 to 3, the first number of the company's maps
MissionPlan planMission(const Mission& mission, int company);

double effortOf(const Goal& goal); // Roughly in minutes
double cargoFor(const Goal& goal); // How much place it takes to collect the rest: what ships leave has all the ores

std::set<std::string> npcKeys(const std::string& text); // All the known ones named in a text
std::vector<int> npcMaps(const std::string& key, int company); // Where it lives. The company's own maps and the neutral ones.
std::string cleanText(const std::string& text);         // Without html
