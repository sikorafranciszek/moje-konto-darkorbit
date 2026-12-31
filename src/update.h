// New versions from the project's releases. A version is only used when it's signed with the project's key, so somebody who gets
// into the GitHub account, or in between, still can't give out another program.
#pragma once
#include <string>

namespace update {
struct Release { std::string version, sha256, program; size_t size = 0; };

bool newer(const std::string& a, const std::string& b); // 1.10.0 is newer than 1.9.2
Release readSigned(const std::string& text);            // Throws std::runtime_error if it isn't signed or is damaged
// Downloads a version newer than this one, checked. An empty version if there's none. Throws std::runtime_error.
Release get(const std::string& current, int testPort = 0);
void install(const std::string& program);               // In place of the running program, that goes on until it ends. Throws.
void removeOld();                                       // What install() left, once the old one ended
}
