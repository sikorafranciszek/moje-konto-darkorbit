#include "../src/game_call.h"
#include <cstdio>
int main() {
    auto call = [](const wchar_t* args) { return pageAskedByGame(std::wstring(L"<invoke name=\"InternalMapRevolution.referToURL\" returntype=\"xml\"><arguments>") + args + L"</arguments></invoke>"); };
    int bad = 0;
    auto check = [&](const std::wstring& got, const wchar_t* want) { if (got != want) { bad++; wprintf(L"FAIL '%s' instead of '%s'\n", got.c_str(), want); } };
    check(call(L"<string>internalAuction</string><null/><null/><false/><null/><null/><null/>"), L"internalAuction");
    check(call(L"<string>internalDock</string><string>seo_tittle_ships</string><string>internalDockShips&amp;checkOffer</string><true/>"), L"internalDock&tpl=internalDockShips&checkOffer");
    check(call(L"<string>internalDock&amp;tpl=internalDockSpecials&amp;shopItem=package_event-deal</string><null/>"), L"internalDock&tpl=internalDockSpecials&shopItem=package_event-deal");
    check(call(L"<string>internalPilotSheet</string><number>5</number><string>achievements</string>"), L"internalPilotSheet&tpl=achievements");
    check(call(L"<string>x\"/evil?a#b</string>"), L"");
    check(call(L""), L"");
    check(pageAskedByGame(L"<invoke>"), L"");
    check(call(L"<string>unfinished"), L"");
    printf(bad ? "%d FAILED\n" : "game calls: ALL PASSED\n", bad);
    return bad;
}
