// The Flash file the game needs. It isn't part of this program: DarkBot's copy is used, or the same file is downloaded from DarkBot's server.
#pragma once
#include <functional>
#include <string>

namespace flashFile {
// Both throw std::runtime_error with a readable message
void download(const std::wstring& to, const std::function<void(int percent)>& progress, int testPort = 0); // Tests use a server on this computer
void save(const std::string& bytes, const std::wstring& to); // Only if it's exactly the right file
}
