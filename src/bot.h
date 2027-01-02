// Runs the bot, for palladium, boxes or missions, in its own thread, and tells the window about the map a few times a second, also when it stands still.
#pragma once
#include "collector.h"
#include "mission_bot.h"
#include "palladium.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>

struct BotSettings {
    enum Job { PALLADIUM, MISSIONS, BOXES } job = PALLADIUM;
    PalladiumSettings palladium; // How much health is left when it runs away is for all of them
    CollectorSettings boxes;
    bool take = true, foreign = false; // See MissionSettings
    bool extra = false;                // Missions can be chosen
    MissionSettings forMissions() const { return {take, foreign, palladium.runBelow}; }
    CollectorSettings forBoxes() const { CollectorSettings b = boxes; b.runBelow = palladium.runBelow; return b; }
};

struct BotNews { // For the window, about 10 times a second
    std::string json;        // For the panel
    std::string status, map;
    double cargo = -1, maxCargo = -1;
    bool on = false;
};

class Bot {
public:
    // stopped: why it stopped by itself, and whether it could go on in a game that's loaded again. Both functions are called from the bot's threads.
    using Stopped = std::function<void(std::string why, bool again)>;
    Bot(HWND flash, int pilot, std::function<void(BotNews)> tell, Stopped stopped);
    ~Bot(); // The threads end by themselves a moment later
    void start(const BotSettings& settings, int loads = 0, const std::string& why = ""); // How often the game was loaded again for it lately, and why the last time
    void stop();
    void change(const BotSettings& settings); // Also while it works. What it does only changes with the next start.
    bool running() const { return on; }

    struct Shared;

private:
    std::shared_ptr<Shared> shared;
    std::atomic<bool>& on;
};

BotSettings readBotSettings(const std::string& text); // Fourteen numbers, what's wrong or missing is left as usual
std::string write(const BotSettings& settings);
