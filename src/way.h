// Finds a way around the walls of a map. 5-1 is a maze of them.
#pragma once
#include <vector>

struct Wall { double left, top, right, bottom; };
struct Spot { double x, y; };

// Places to fly to one after another, the last is the goal. Keeps the given distance from walls where it can, and less where it has to.
// Empty if there's no way. Around mines it goes just outside of their squares, or through them when there's no other way.
std::vector<Spot> findWay(const std::vector<Wall>& walls, double width, double height, Spot from, Spot to, double distance = 260, const std::vector<Wall>& mines = {});
bool isClear(const std::vector<Wall>& walls, Spot a, Spot b, double distance); // Whether nothing is on the straight line
