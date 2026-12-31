// Takes missions from mission control and does them: works out where, flies there, hunts, collects, and comes back for the next ones.
#pragma once
#include "autopilot.h"
#include "missions.h"

struct MissionSettings {
    bool take = true;      // New ones from mission control. Otherwise only those that are accepted already.
    bool foreign = false;  // Also on maps of the other companies
    double runBelow = 0.5; // Part of the health
};

class MissionBot : public Autopilot {
public:
    MissionBot(Ship& ship, int pilot, MissionSettings settings, Log log = {}) : Autopilot(ship, pilot, std::move(log)), settings(settings) { tellsAll = false; }

    MissionSettings settings;
    int completed = 0, accepted = 0;
    int goalMap = 0; // Where it works now
    bool hurries() const override { return atDesk; }
    bool atDesk = false; // Clicks in the window of mission control

    struct Row { std::string text; double done, goal; bool finished; };
    struct Card { int id; std::string title, state; bool active; std::vector<Row> rows; }; // For the screen
    std::vector<Card> cards;

    static bool isMissionControl(const Thing& t) { return t.kind == "QuestGiver" || t.look.rfind("questgiver", 0) == 0; }

private:
    void work() override;
    void entered() override;
    void look() override;
    bool covered() const override { return missions.desk.open; }
    void uncover() override { cutShort = true; leaveDesk(); }
    bool worksHere() const override { return map == goalMap; }
    bool tooStrong(const std::string& name) const override;
    bool isWanted(const std::string& name) const override;
    bool defends() const override { return worksHere(); } // On its way it doesn't stop for anyone
    double patience() const override { return 10; }
    void destroyed(const std::string& name) override;
    void beaten(const std::string& name) override;
    void taken() override { usefulUntil = now + USEFUL; lastTaken = now; }
    void cantTake() override { if (world.maxCargo - world.cargo < 130) tight = world.cargo; } // What a Saimon leaves doesn't fit any more
    bool isFull() const { return world.maxCargo > 0 && (world.cargo >= world.maxCargo - 0.5 || (tight > 0 && world.cargo >= tight)); }
    static bool isNormal(int mission); // Not a daily one, a challenge or of an event
    double runBelow() const override { return settings.runBelow; }

    // What there is to do
    struct Accepted { Mission mission; MissionPlan plan; std::string aside; ULONGLONG missing = 0; bool counted = false, hadGoals = false; ULONGLONG since = 0; }; // aside: why it isn't done
    void readMissions();
    void plan();
    void describe();
    bool isAllowed(int map) const;
    bool isHopeless(const Goal& g) const;
    std::vector<const Goal*> goals(bool passive) const; // Passive ones go on while something else is done
    static bool isPassive(const Goal& g) { return g.maps.empty() && g.kind != Goal::RETURN && g.boxes.empty(); }

    // Doing it
    bool looksEmpty(int map) const { auto e = emptyMaps.find(map); return e != emptyMaps.end() && now < e->second; }
    int chooseMap(const std::vector<const Goal*>& goals);
    void doHere(const std::vector<const Goal*>& goals);
    bool needsBox(const Thing& t) const;

    // Mission control
    struct Offer { std::string title; MissionPlan plan; int tab; bool can, there; }; // there: can be taken now
    int nearestDesk() const;
    const Thing* desk() const;
    void visitDesk();
    void review();
    bool showTab(int tab);
    bool select(int id); // True when its details are shown
    double cost(const MissionPlan& plan) const;
    int bestOffer() const;
    void leaveDesk();

    static const ULONGLONG USEFUL = 4 * 60000;

    Missions missions;
    std::map<int, Accepted> mine;
    ULONGLONG missionsRead = 0, known = 0;
    int doneBefore = 0;
    std::map<int, std::string> putAside; // Missions that turned out not to work, and why
    std::map<std::string, int> defeats; // Since it last destroyed one of them
    std::set<std::string> tooHard;

    double tight = 0;            // So much was in the cargo when something didn't fit
    ULONGLONG lastTaken = 0;
    std::vector<std::pair<Spot, ULONGLONG>> wrecks; // Where it destroyed npcs. Only their boxes are taken, not those of others.
    std::map<int, ULONGLONG> emptyMaps; // Until when not to look there
    ULONGLONG usefulUntil = 0, visitSince = 0, visitBegan = 0, backSince = 0;
    double lastProgress = -1;

    std::map<int, Offer> offers; // All that were looked at. What they want doesn't change.
    std::set<int> refused;       // The game didn't let us take them
    std::map<int, ULONGLONG> badDesks; // Until when
    bool isBad(int map) const { auto b = badDesks.find(map); return b != badDesks.end() && now < b->second; }
    void giveUpDesk();
    bool newPlaces = true;       // Maybe there's place for another one
    ULONGLONG deskVisited = 0, deskSince = 0, deskSeen = 0, giverSince = 0, lastTouch = 0, lastPick = 0, acceptedAt = 0, tabSince = 0;
    int touches = 0, picks = 0, pickedOne = 0, accepting = 0, tabTries = 0, shownTab = -1, deskMap = 0, freePlaces = -1;
    std::set<int> looked;        // Tabs
    int longReviews = 0;
    bool leaving = false, cutShort = false; // Closes the window, and that before everything was done
};
