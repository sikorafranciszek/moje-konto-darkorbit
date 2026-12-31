// Runs the bot, for palladium or for missions, in its own thread, and tells the window about the map a few times a second, also when it stands still.
#pragma once
#include "mission_bot.h"
#include "palladium.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>

struct BotSettings {
    PalladiumSettings palladium; // How much health is left when it runs away is for both
    bool missions = false;       // What it does: missions or palladium
    bool take = true, foreign = false; // See MissionSettings
    bool extra = false;                // Missions can be chosen
    MissionSettings forMissions() const { return {take, foreign, palladium.runBelow}; }
};

struct BotNews { // For the window, about 10 times a second
    std::string json;        // For the panel
    std::string status, map;
    double cargo = -1, maxCargo = -1;
    bool on = false;
};

class Bot {
public:
    // stopped: why it stopped by itself. Both functions are called from the bot's threads.
    Bot(HWND flash, int pilot, std::function<void(BotNews)> tell, std::function<void(std::string)> stopped);
    ~Bot(); // The threads end by themselves a moment later
    void start(const BotSettings& settings);
    void stop();
    void change(const BotSettings& settings); // Also while it works. What it does only changes with the next start.
    bool running() const { return on; }

    struct Shared;

private:
    std::shared_ptr<Shared> shared;
    std::atomic<bool>& on;
};

BotSettings readBotSettings(const std::string& text); // Nine numbers, what's wrong or missing is left as usual
std::string write(const BotSettings& settings);
