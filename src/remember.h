// The login kept between runs, only when the user wants it. Encrypted by Windows, so only this user on this computer can read it.
#pragma once
#include <string>

namespace remember {
bool save(const std::wstring& file, const std::string& server, const std::string& sid);
bool load(const std::wstring& file, std::string& server, std::string& sid); // False if there's nothing, or it can't be read
void forget(const std::wstring& file);
}
