// Gets what the game page would pass to Flash.
#pragma once
#include <string>

struct GameStart {
    std::string movie;     // Address of the preloader
    std::string base;      // Where the game looks for files it names without an address, like in a browser
    int userId = 0;        // The id of the user's ship
    std::string flashVars; // key=value&..., contains the session: never log it
};

// Throws std::runtime_error with a readable message
GameStart openGame(const std::string& server, const std::string& sid);
GameStart parseGamePage(const std::string& html);
bool validServer(const std::string& server);
bool validSid(const std::string& sid);
