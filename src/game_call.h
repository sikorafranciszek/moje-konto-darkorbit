#pragma once
#include <algorithm>
#include <cwctype>
#include <string>
#include <vector>

// The buttons in the game (hangar, shop, auctions...) ask the web page to open another one. Gives the action and what follows it, or nothing.
static std::wstring pageAskedByGame(const std::wstring& request) {
    std::vector<std::wstring> args;
    size_t at = request.find(L"<arguments>");
    if (at == std::wstring::npos) return L"";
    for (at += 11; at < request.size() && request[at] == L'<' && request.compare(at, 2, L"</") != 0;) {
        size_t close = request.find(L'>', at);
        if (close == std::wstring::npos) return L"";
        std::wstring value;
        if (request.compare(at, 8, L"<string>") == 0) {
            size_t end = request.find(L"</string>", close);
            if (end == std::wstring::npos) return L"";
            value = request.substr(close + 1, end - close - 1);
            for (size_t a; (a = value.find(L"&amp;")) != std::wstring::npos;) value.replace(a, 5, L"&");
            close = end + 8;
        } else if (request[close - 1] != L'/') { // Like <number>1</number>
            close = request.find(L'>', close + 1);
            if (close == std::wstring::npos) return L"";
        }
        args.push_back(value);
        at = close + 1;
    }
    if (args.empty() || args[0].empty()) return L"";
    std::wstring out = args[0]; // Then the title and the part of the page
    if (args.size() > 2 && !args[2].empty()) out += L"&tpl=" + args[2];
    bool plain = std::all_of(out.begin(), out.end(), [](wchar_t c) { return c < 128 && (iswalnum(c) || wcschr(L"_-.=&", c)); });
    return plain && out.size() < 200 ? out : L"";
}
