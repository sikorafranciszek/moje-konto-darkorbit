// The maps of the game and the gates between them.
#pragma once
#include <string>
#include <vector>

struct Gate { double x, y; int to; };

namespace starMap {
std::string name(int map); // Like 5-3, or a number when it isn't known
int id(const std::string& name); // 0 when it isn't known
const std::vector<Gate>& gates(int map);
// The gate to take now, going the shortest way. Maps of other companies count three times, they are dangerous. Those in `not` are left out, they didn't work.
// length: how far it is, with a bit for each jump.
const Gate* next(int from, double x, double y, int to, int company, const std::vector<const Gate*>& bad = {}, double* length = nullptr);
double distance(int from, double x, double y, int to, int company); // The same length, 0 when it's there and below 0 when there's no way
}
