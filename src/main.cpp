// A client for the user's own DarkOrbit account: server and SID in, then the pages (hangar, Skylab...), the game itself and automatic bidding.
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <urlmon.h>
#include <wininet.h>
#include <wrl.h>
#include "WebView2.h"
#include "WebView2EnvironmentOptions.h"
#include "flash_file.h"
#include "flash_host.h"
#include "game_page.h"
#include "auctions.h"
#include "bot.h"
#include "earnings.h"
#include "frame_rate.h"
#include "game_call.h"
#include "page_script.h"
#include "remember.h"
#include "update.h"
#include "version.h"
#include <algorithm>
#include <share.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
using namespace Microsoft::WRL;

static HWND window;
static ComPtr<ICoreWebView2Environment> environment;
static ComPtr<ICoreWebView2Controller> barHost, pageHost, panelHost;
static ComPtr<ICoreWebView2> bar, page, panel;
static std::wstring server;
static std::string session; // The SID, only while logged in
static bool loggedIn, starting;
static UINT testWait = 900; // Before the made-up login, 4th argument
static int testPort;        // Where --test-flash gets the file from, 5th argument
static std::wstring testUrl, testMode; // For development: --test <address>, --test-auctions <address>, --test-game <movie>

enum View { PAGES, AUCTIONS, STATS, GAME, BOT };
static View shown = PAGES;
static const UINT TO_PANEL = WM_APP + 1, GAME_READY = WM_APP + 2, OPEN_PAGE = WM_APP + 3, FLASH_GOT = WM_APP + 4, EARNED = WM_APP + 5, UPDATE = WM_APP + 6, BOT_TOLD = WM_APP + 7, BOT_ENDED = WM_APP + 8, TRAY = WM_APP + 9;
static int account; // Goes up on login and logout, so late answers for another session are dropped

static HWND gameWindow;
static std::unique_ptr<FlashHost> game;
static bool gameStarting, fullScreen, gettingFlash;
static int pilotId, lastPilot; // lastPilot stays when the game is closed
static std::unique_ptr<Bot> bot; // From when its tab is opened until the user takes over the ship in the tab with the game
static bool botWaits;            // Starts as soon as the game does
static std::vector<ULONGLONG> loads; // When the game was loaded again because the bot couldn't go on
static std::string loadedWhy;
static int triesLeft;                // To load it again when there's no internet
static bool inTray;
static int frames = 240; // A second, in the game. 0 when this Flash can't do more than 60.

static std::shared_ptr<auctions::Client> auctionClient;
static std::shared_ptr<auctions::Signal> auctionStop;
static bool auctionBusy, bidding, biddingDry, auctionsSeen;

static Earnings earnings;
static std::shared_ptr<std::atomic<bool>> earningsStop;

static bool updateChecked, justUpdated, keepLogin, usingKept; // Whether to keep the login that's just tried, and whether it's the kept one
static std::unique_ptr<update::Release> newVersion;           // Downloaded, waits for a good moment

struct FlashBox { HWND window; std::unique_ptr<FlashHost> flash; };
static std::map<std::wstring, FlashBox> flashes;

static std::wstring wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int) s.size(), nullptr, 0);
    std::wstring out(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int) s.size(), out.data(), n);
    return out;
}

static std::vector<std::wstring> split(const std::wstring& s, wchar_t by) {
    std::vector<std::wstring> out;
    size_t from = 0;
    for (size_t at; (at = s.find(by, from)) != std::wstring::npos; from = at + 1) out.push_back(s.substr(from, at - from));
    out.push_back(s.substr(from));
    return out;
}

static bool endsWith(const std::wstring& s, const std::wstring& end) { return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0; }

static std::wstring hostOf(const std::wstring& url) {
    if (url.rfind(L"https://", 0) != 0) return L"";
    std::wstring host = url.substr(8, url.find_first_of(L"/?#", 8) - 8);
    return host.find(L'@') != std::wstring::npos || host.find(L':') != std::wstring::npos ? L"" : host;
}

// Pages of the game stay here, anything else opens in the usual browser, that doesn't have the session
static bool ofTheGame(const std::wstring& url) {
    std::wstring host = hostOf(url);
    for (const wchar_t* d : {L"darkorbit.com", L"bpsecure.com", L"bigpoint.com", L"bigpoint.net"})
        if (host == d || endsWith(host, std::wstring(L".") + d)) return true;
    return !testUrl.empty() && url.rfind(L"http://127.0.0.1:", 0) == 0;
}

static std::wstring address(const std::wstring& action) { return L"https://" + server + L".darkorbit.com/indexInternal.es?action=" + action; }
static void tellBar(const std::wstring& text) { if (bar) bar->PostWebMessageAsString(text.c_str()); }
static void tellPanel(const std::wstring& json) { if (panel) panel->PostWebMessageAsJson(json.c_str()); }

static std::string narrow(const std::wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int) s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int) s.size(), out.data(), n, nullptr, nullptr);
    return out;
}

static std::wstring quoted(const std::string& text) {
    std::wstring out = L"\"";
    for (wchar_t c : wide(text)) {
        if (c >= 32 && c < 127 && c != L'"' && c != L'\\') { out += c; continue; }
        wchar_t t[8];
        swprintf_s(t, L"\\u%04x", c);
        out += t;
    }
    return out + L"\"";
}

static void closeFlash(const std::wstring& id = L"") {
    for (auto it = flashes.begin(); it != flashes.end();) {
        if (!id.empty() && it->first != id) { ++it; continue; }
        if (it->second.flash) it->second.flash->close();
        DestroyWindow(it->second.window);
        it = flashes.erase(it);
    }
}

static bool botFlies() { return bot && bot->running(); }

// The bar, and under it the links to the pages, or in the game what the bot does and the button that stops it
static int barHeight(View view) { return loggedIn && !(fullScreen && view == GAME) ? MulDiv(view == PAGES ? 98 : view == GAME && botFlies() ? 100 : 56, GetDpiForWindow(window), 96) : 0; }
static int barHeight() { return barHeight(shown); }

static void layout() {
    if (IsIconic(window)) return; // It has no size then. Comes back here when it's shown again.
    RECT r;
    GetClientRect(window, &r);
    RECT top = r, below = r;
    if (loggedIn) top.bottom = barHeight();
    below.top = barHeight();
    if (barHost) { barHost->put_Bounds(top); barHost->put_IsVisible(top.bottom > 0); }
    if (pageHost) { pageHost->put_Bounds(below); pageHost->put_IsVisible(loggedIn && shown == PAGES); }
    if (panelHost) { panelHost->put_Bounds(below); panelHost->put_IsVisible(loggedIn && (shown == AUCTIONS || shown == STATS || shown == BOT || (shown == GAME && !game))); }
    for (auto& [id, box] : flashes) ShowWindow(box.window, shown == PAGES ? SW_SHOWNA : SW_HIDE);
    if (gameWindow) { // On other tabs it's kept outside of the window instead of hidden, as the game goes on
        RECT before;
        GetClientRect(gameWindow, &before);
        // The same size on all the tabs: with another one the game moves its windows, and the bot has to look for the minimap again
        int w = below.right, height = std::max(1, (int) below.bottom - barHeight(GAME));
        if (shown != GAME) { w = std::max(w, 1100); height = std::max(height, 700); } // The bot needs to see something around the ship
        SetWindowPos(gameWindow, HWND_TOP, shown == GAME ? 0 : -w - 100, below.top, w, height, SWP_NOACTIVATE);
        if (game && (before.right != w || before.bottom != height)) game->resize();
    }
}

// The browser component draws a page in a window of its own inside. Now and then that one stays where it was when the program started, so the
// page is shifted and leaves a part of its place empty. It only gets sizes later, never a place, so it's put back here.
static void straightenPages() {
    EnumChildWindows(window, [](HWND h, LPARAM) -> BOOL {
        wchar_t name[64];
        GetClassNameW(h, name, 64);
        if (wcscmp(name, L"Intermediate D3D Window")) return TRUE;
        HWND parent = GetAncestor(h, GA_PARENT);
        RECT is;
        POINT should{};
        if (parent && GetWindowRect(h, &is) && ClientToScreen(parent, &should) && (is.left != should.x || is.top != should.y))
            SetWindowPos(h, nullptr, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
        return TRUE;
    }, 0);
}

static void tellStates() {
    tellBar(std::wstring(L"view|") + (shown == PAGES ? L"pages" : shown == AUCTIONS ? L"auctions" : shown == STATS ? L"stats" : shown == BOT ? L"bot" : L"game"));
    tellBar(bot && bot->running() ? L"bot|1" : L"bot|0");
    tellBar(newVersion ? L"update|" + wide(newVersion->version) : L"update|");
    tellBar(game ? L"game|1" : L"game|0");
    tellBar(L"fps|" + std::to_wstring(frames));
    tellBar(!bidding ? L"bid|0" : biddingDry ? L"bid|1" : L"bid|2");
}

static void setFullScreen(bool on) {
    static WINDOWPLACEMENT before = {sizeof before};
    if (on == fullScreen) return;
    fullScreen = on;
    LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    if (on) {
        MONITORINFO m = {sizeof m};
        GetWindowPlacement(window, &before);
        GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &m);
        SetWindowLongPtrW(window, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(window, HWND_TOP, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top, SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtrW(window, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(window, &before);
        SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
    layout();
}

static void loadAuctions();

// Nobody looks at the game while the bot flies, and it doesn't need more
static void setRate() { if (frames) frameRate::choose(bot && (shown != GAME || inTray) ? 60 : frames); }

struct BotEnd { std::string why; bool again; };

static void watchMap() { // The bot also draws the map while it stands
    HWND flash = game && gameWindow ? GetWindow(gameWindow, GW_CHILD) : nullptr;
    if (bot || !flash || pilotId <= 0) return;
    bot = std::make_unique<Bot>(flash, pilotId,
            [account = account](BotNews news) { PostMessageW(window, BOT_TOLD, account, (LPARAM) new BotNews(std::move(news))); },
            [account = account](std::string why, bool again) { PostMessageW(window, BOT_ENDED, account, (LPARAM) new BotEnd{std::move(why), again}); });
}

static void tellView() { // Also when the page is ready, it may come up after its tab was opened
    if (shown != PAGES) tellPanel(std::wstring(L"{\"t\":\"view\",\"name\":\"") + (shown == GAME ? L"game" : shown == STATS ? L"stats" : shown == BOT ? L"bot" : L"auctions") + L"\"}");
}

static void show(View view) {
    if (view == GAME && !botFlies()) bot.reset(); // Otherwise the user watches it
    if (view == BOT) watchMap();
    shown = view;
    setRate();
    if (view != GAME) setFullScreen(false);
    tellView();
    layout();
    tellStates();
    if (view == AUCTIONS && !auctionsSeen) { auctionsSeen = true; loadAuctions(); }
    if (view == GAME && gameWindow) SetFocus(GetWindow(gameWindow, GW_CHILD));
}

static void stopEarnings() {
    if (earningsStop) *earningsStop = true;
    earningsStop.reset();
}

static void closeGame() {
    stopEarnings();
    bot.reset();
    pilotId = 0;
    gameStarting = false;
    frameRate::follow(nullptr);
    if (game) { game->close(); game.reset(); }
    if (gameWindow) { DestroyWindow(gameWindow); gameWindow = nullptr; }
}

static void setLogin(bool in, const std::wstring& text) {
    loggedIn = in;
    shown = PAGES;
    account++;
    if (!in) {
        setFullScreen(false);
        closeFlash();
        botWaits = false;
        closeGame();
        if (auctionStop) auctionStop->set();
        auctionStop.reset();
        auctionClient.reset();
        SecureZeroMemory(session.data(), session.size());
        session.clear();
    } else auctionClient = std::make_shared<auctions::Client>(testMode == L"--test-auctions" ? narrow(testUrl) : "https://" + narrow(server) + ".darkorbit.com", session);
    auctionBusy = bidding = auctionsSeen = false;
    earnings.reset();
    tellPanel(L"{\"t\":\"reset\"}");
    tellPanel(L"{\"t\":\"state\",\"busy\":false,\"running\":false,\"dry\":false}");
    tellPanel(L"{\"t\":\"game\",\"text\":\"\"}");
    tellStates();
    tellBar((in ? L"in|" : L"out|") + text);
    SetWindowTextW(window, in ? (L"MYDO - " + server).c_str() : L"MYDO");
    layout();
}

static void placeFlash(HWND h, const std::wstring& rect) {
    int x, y, w, height;
    if (swscanf_s(rect.c_str(), L"%d %d %d %d", &x, &y, &w, &height) != 4) return;
    RECT all;
    GetClientRect(window, &all);
    // Only the part below the bar
    int top = std::max(0, -y);
    SetWindowPos(h, HWND_TOP, x, y + barHeight(), w, height, SWP_NOACTIVATE | (shown == PAGES ? SWP_SHOWWINDOW : 0));
    HRGN visible = CreateRectRgn(0, top, w, height);
    SetWindowRgn(h, visible, TRUE);
}

// Text of a call in Flash's xml to a call in the page
static void callPage(const std::wstring& request) {
    size_t a = request.find(L"name=\""), b = a == std::wstring::npos ? a : request.find(L'"', a + 6);
    if (b == std::wstring::npos) return;
    std::wstring name = request.substr(a + 6, b - a - 6);
    if (name.empty() || name.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_$.") != std::wstring::npos) return;
    std::wstring xml;
    for (wchar_t c : request) { wchar_t t[8]; swprintf_s(t, L"\\u%04x", c); xml += t; }
    page->ExecuteScript((LR"((()=>{const p=new DOMParser().parseFromString(")" + xml + LR"(",'text/xml');const v=e=>{switch(e.tagName){case'string':return e.textContent;case'number':return+e.textContent;case'true':return true;case'false':return false;case'null':return null;case'array':return[...e.children].map(x=>v(x.children[0]));case'object':return Object.fromEntries([...e.children].map(x=>[x.id||x.getAttribute('id'),v(x.children[0])]));}};const a=p.querySelector('arguments'),f=")" + name + LR"(".split('.').reduce((o,k)=>o&&o[k],window);if(typeof f==='function')f(...(a?[...a.children].map(v):[]))})())").c_str(), nullptr);
}

static std::wstring besideProgram(const wchar_t* name) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring p = path;
    return p.substr(0, p.find_last_of(L'\\') + 1) + name;
}

static std::wstring knownFolder(REFKNOWNFOLDERID id) {
    PWSTR s = nullptr;
    SHGetKnownFolderPath(id, 0, nullptr, &s);
    std::wstring path = s ? s : L"";
    CoTaskMemFree(s);
    return path;
}

static bool exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Where the Flash file is put when this program downloads it
static std::wstring ownOcx() {
    return testMode == L"--test-flash" ? besideProgram(L"DarkFlash.ocx") : knownFolder(FOLDERID_LocalAppData) + L"\\MojeKontoDarkOrbit\\DarkFlash.ocx";
}

static std::wstring ocxPath() {
    std::wstring darkBots = knownFolder(FOLDERID_RoamingAppData) + L"\\DarkBot\\lib\\DarkFlash.ocx";
    return testMode != L"--test-flash" && exists(darkBots) ? darkBots : ownOcx();
}

static void showFlash(const std::vector<std::wstring>& m) { // flash, id, address, base, vars, rect
    if (m.size() < 6 || !ofTheGame(m[2])) return;
    if (m[2].find(L"/preloader.swf") != std::wstring::npos) return; // The game itself, that would disconnect the bot
    closeFlash(m[1]);
    FlashBox box;
    box.window = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 10, 10, window, nullptr, GetModuleHandleW(nullptr), nullptr);
    placeFlash(box.window, m[5]);
    try {
        box.flash = std::make_unique<FlashHost>(box.window, ocxPath());
        box.flash->onCall = [](const std::wstring& request) { callPage(request); return std::wstring(L"<undefined/>"); };
        std::wstring base = m[3].empty() ? L"https://" + server + L".darkorbit.com/" : m[3];
        box.flash->load(m[2], base, m[4]);
    } catch (const std::exception&) {
        DestroyWindow(box.window);
        return;
    }
    flashes[m[1]] = std::move(box);
}

static void fromPage(const std::wstring& text) {
    auto m = split(text, L'\n');
    if (m[0] == L"flash") showFlash(m);
    auto it = m.size() > 1 ? flashes.find(m[1]) : flashes.end();
    if (it == flashes.end()) return;
    if (m[0] == L"gone") closeFlash(m[1]);
    if (m[0] == L"rect" && m.size() > 2) {
        RECT before, after;
        GetClientRect(it->second.window, &before);
        placeFlash(it->second.window, m[2]);
        GetClientRect(it->second.window, &after);
        if (!EqualRect(&before, &after)) it->second.flash->resize();
    }
}

// ---- The game

static std::wstring answerGame(const std::wstring& request) {
    if (request.find(L"name=\"InternalMapRevolution.detectPepper\"") != std::wstring::npos) return L"<false/>";
    if (request.find(L"name=\"InternalMapRevolution.referToURL\"") != std::wstring::npos) {
        std::wstring action = pageAskedByGame(request);
        if (!action.empty()) PostMessageW(window, OPEN_PAGE, account, (LPARAM) new std::wstring(action));
    }
    return L"<undefined/>";
}

static void notify(const std::wstring& text);

static void gameFailed(const std::string& why) {
    closeGame();
    if (botWaits && !loads.empty() && triesLeft > 0 && (why.rfind("Brak połączenia", 0) == 0 || why.rfind("Serwer gry odpowiedział błędem 5", 0) == 0)) { // The internet may come back
        triesLeft--;
        SetTimer(window, 5, 60000, nullptr);
        layout();
        return tellStates();
    }
    if (botWaits && !loads.empty()) notify(wide(why));
    if (botWaits) tellPanel(L"{\"t\":\"botEnd\",\"text\":" + quoted(why) + L"}");
    botWaits = false;
    tellPanel(L"{\"t\":\"game\",\"text\":" + quoted(why) + L"}");
    layout();
    tellStates();
}

// While the bot flies the game only listens to it, the user's own mouse and keys would get in its way. The bot's come as messages of this program.
static bool fromUser() {
    INPUT_MESSAGE_SOURCE from = {};
    return GetCurrentInputMessageSource(&from) && from.originId != IMO_UNAVAILABLE;
}

static void handle(MSG& msg) {
    bool input = (msg.message >= WM_MOUSEFIRST && msg.message <= WM_MOUSELAST) || (msg.message >= WM_KEYFIRST && msg.message <= WM_KEYLAST && msg.wParam != VK_F11);
    if (input && botFlies() && gameWindow && IsChild(gameWindow, msg.hwnd) && fromUser()) return;
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_F11 && shown == GAME && game) {
        if (!(msg.lParam & 1 << 30)) setFullScreen(!fullScreen);
        return;
    }
    bool taken = shown == GAME && game && game->translate(msg);
    for (auto& [id, box] : flashes) taken |= box.flash && box.flash->translate(msg);
    if (taken) return;
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
}

static std::wstring grouped(double v) {
    std::wstring s = std::to_wstring((long long) std::llround(std::fabs(v)));
    for (int i = (int) s.size() - 3; i > 0; i -= 3) s.insert(i, L".");
    return (v < 0 ? L"-" : L"") + s;
}

static std::wstring anHour(double v) { // 1.234 or 1,25 mln
    if (v < 0) return L"liczę...";
    if (v < 1e6) return grouped(v) + L"/h";
    wchar_t t[40];
    swprintf_s(t, L"%.2f mln/h", v / 1e6);
    std::wstring s = t;
    std::replace(s.begin(), s.end(), L'.', L',');
    return s;
}

static void showEarnings(bool on) {
    std::wstring rows;
    for (int i = 0; i < Belongings::COUNT; i++) {
        auto r = earnings.row(i);
        wchar_t t[200];
        swprintf_s(t, L"%s[%.0f,%.0f,%.0f,%.0f,%.0f]", i ? L"," : L"", r.has, r.earned, r.spent, r.perHour, r.perHourLately);
        rows += t;
    }
    tellPanel(L"{\"t\":\"stats\",\"on\":" + std::wstring(on ? L"true" : L"false") + L",\"seconds\":" + std::to_wstring((long long) earnings.time()) + L",\"rows\":[" + rows + L"]}");
    std::wstring title = L"MYDO - " + server;
    if (on) title += L"     kredyty " + anHour(earnings.row(0).perHour) + L"     uridium " + anHour(earnings.row(1).perHour);
    wchar_t now[300] = L"";
    GetWindowTextW(window, now, 300);
    if (title != now) SetWindowTextW(window, title.c_str());
}

// Reads what the pilot has once a second. Looking for it goes through the whole memory, so only until it's found, and with a low priority.
static void watchEarnings(int pilot) {
    stopEarnings();
    auto stop = earningsStop = std::make_shared<std::atomic<bool>>(false);
    std::thread([stop, pilot, account = account] {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
        BelongingsReader reader(pilot);
        Belongings b;
        for (int wait = 8000, missed = 0; !*stop; Sleep(wait)) {
            bool ok = reader.read(b) || (reader.find() && reader.read(b));
            missed = ok ? 0 : missed + 1;
            wait = ok ? 1000 : missed < 8 ? 8000 : 60000; // The game takes a while to start
            if (ok && !*stop) PostMessageW(window, EARNED, account, (LPARAM) new Belongings(b));
        }
    }).detach();
}

// ---- The bot

static const wchar_t* BOT_FILE = L"palladium.txt"; // It could only do that at first

static BotSettings& botSettings() { // Read once, then the ones in memory count
    static BotSettings settings = [] {
        char text[200] = "";
        FILE* f = _wfsopen(besideProgram(BOT_FILE).c_str(), L"r", _SH_DENYNO);
        if (f) { if (!fgets(text, sizeof text, f)) text[0] = 0; fclose(f); }
        return readBotSettings(text);
    }();
    return settings;
}

static void saveBot(const BotSettings& settings) {
    botSettings() = settings;
    // Also while another program reads it, like an antivirus
    for (int tries = 0; tries < 5; tries++) {
        FILE* f = _wfsopen(besideProgram(BOT_FILE).c_str(), L"w", _SH_DENYNO);
        if (f) { fprintf(f, "%s\n", write(settings).c_str()); fclose(f); break; }
        Sleep(20);
    }
    if (bot) bot->change(settings);
}

static void tellBot() {
    BotSettings settings = botSettings();
    tellPanel(L"{\"t\":\"botSet\",\"text\":" + quoted(write(settings)) + L"}");
    tellBar(settings.extra ? L"extra|1" : L"extra|0");
}

static void startBot() {
    watchMap();
    if (!bot) return tellPanel(L"{\"t\":\"botEnd\",\"text\":" + quoted("Nie znam numeru pilota. Wyłącz grę i uruchom ją jeszcze raz.") + L"}");
    loads.erase(std::remove_if(loads.begin(), loads.end(), [](ULONGLONG t) { return GetTickCount64() - t > 30 * 60000; }), loads.end());
    if (!bot->running()) bot->start(botSettings(), (int) loads.size(), loadedWhy);
    setRate();
    layout();
    tellStates();
}

static void stopBot() {
    if (botWaits && !bot) tellPanel(L"{\"t\":\"botEnd\",\"text\":\"Zatrzymany\"}"); // While the game is loaded again
    botWaits = false;
    if (bot) bot->stop();
    if (shown == GAME) bot.reset();
    setRate();
    layout();
    tellStates();
}

// ---- Next to the clock

static NOTIFYICONDATAW trayIcon() {
    NOTIFYICONDATAW n = {sizeof n};
    n.hWnd = window;
    n.uID = 1;
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    n.uCallbackMessage = TRAY;
    n.hIcon = (HICON) LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    wcscpy_s(n.szTip, L"MYDO");
    return n;
}

static void toTray() {
    if (inTray) return;
    NOTIFYICONDATAW n = trayIcon();
    if (!Shell_NotifyIconW(NIM_ADD, &n)) return; // Without the icon there would be no way back
    inTray = true;
    setFullScreen(false);
    setRate();
    ShowWindow(window, SW_HIDE);
    for (auto& host : {barHost, pageHost, panelHost}) if (host) host->put_IsVisible(FALSE); // Draws nothing then
}

static void fromTray() {
    if (!inTray) return;
    NOTIFYICONDATAW n = trayIcon();
    Shell_NotifyIconW(NIM_DELETE, &n);
    inTray = false;
    setRate();
    ShowWindow(window, SW_SHOW);
    if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
    SetForegroundWindow(window);
    layout();
}

static void trayTip(const std::wstring& text) {
    static std::wstring last;
    if (!inTray || text == last) return;
    last = text;
    NOTIFYICONDATAW n = trayIcon();
    wcsncpy_s(n.szTip, text.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

// Something the user should know about, also when the program can't be seen
static void notify(const std::wstring& text) {
    if (!inTray) {
        MessageBeep(MB_ICONWARNING);
        FLASHWINFO f = {sizeof f, window, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
        FlashWindowEx(&f);
        return;
    }
    NOTIFYICONDATAW n = trayIcon();
    n.uFlags |= NIF_INFO;
    n.dwInfoFlags = NIIF_WARNING;
    wcscpy_s(n.szInfoTitle, L"MYDO: bot się zatrzymał");
    wcsncpy_s(n.szInfo, text.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

static void trayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"Pokaż MYDO");
    AppendMenuW(menu, MF_STRING | (loggedIn ? 0 : MF_GRAYED), 2, bot && bot->running() ? L"Zatrzymaj bota" : botSettings().job == BotSettings::MISSIONS ? L"Rób misje" : botSettings().job == BotSettings::BOXES ? L"Zbieraj skrzynki" : L"Zbieraj palladium");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 3, L"Zakończ");
    SetMenuDefaultItem(menu, 1, FALSE);
    POINT at;
    GetCursorPos(&at);
    SetForegroundWindow(window); // Otherwise the menu stays when something else is clicked
    int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, window, nullptr);
    DestroyMenu(menu);
    if (chosen == 1) fromTray();
    if (chosen == 2) {
        if (botFlies()) stopBot();
        else if (game) { loads.clear(); if (shown == GAME) show(BOT); startBot(); }
        else { fromTray(); show(BOT); }
    }
    if (chosen == 3) { fromTray(); PostMessageW(window, WM_CLOSE, 0, 0); }
}

static void startGame(const GameStart& start) {
    closeGame();
    gameWindow = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, -3000, 0, 1280, 800, window, nullptr, GetModuleHandleW(nullptr), nullptr);
    try {
        layout();
        frameRate::follow(gameWindow);
        game = std::make_unique<FlashHost>(gameWindow, ocxPath());
        frameRate::watch(GetWindow(gameWindow, GW_CHILD), handle);
        game->onCall = answerGame;
        game->load(wide(start.movie), wide(start.base), wide(start.flashVars));
        pilotId = lastPilot = start.userId;
        if (start.userId > 0) watchEarnings(start.userId);
    } catch (const std::exception& e) { return gameFailed(e.what()); }
    tellPanel(L"{\"t\":\"game\",\"text\":\"\"}");
    show(shown);
    if (botWaits) { botWaits = false; startBot(); }
}

struct GameAnswer { GameStart start; std::string error; };

static void openGameInThread() {
    if (gameStarting || game) return;
    gameStarting = true;
    std::thread([account = account, server = narrow(server), sid = session, pilot = lastPilot] {
        if (pilot) rememberClosedGame(pilot);
        auto* answer = new GameAnswer;
        try { answer->start = openGame(server, sid); }
        catch (const std::exception& e) { answer->error = e.what(); }
        PostMessageW(window, GAME_READY, account, (LPARAM) answer);
    }).detach();
}

// ---- Bidding

static const wchar_t* SETTINGS = L"ustawienia-licytacji.json";

static void saveSettings(const std::string& json) { // Written by the panel, items and limits only
    std::wstring path = besideProgram(SETTINGS), temp = path + L".tmp";
    FILE* f = nullptr;
    if (_wfopen_s(&f, temp.c_str(), L"wb") || !f) return;
    bool ok = fwrite(json.data(), 1, json.size(), f) == json.size();
    ok = fclose(f) == 0 && ok;
    if (ok) MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
}

static void sendSettings() {
    FILE* f = nullptr;
    if (_wfopen_s(&f, besideProgram(SETTINGS).c_str(), L"rb") || !f) return;
    std::string json(1024 * 1024, 0);
    json.resize(fread(json.data(), 1, json.size(), f));
    fclose(f);
    if (!json.empty()) tellPanel(L"{\"t\":\"settings\",\"data\":" + wide(json) + L"}"); // Refused by the browser if damaged
}

static const wchar_t* FRAMES = L"klatki.txt";
static bool goodFrames(int n) { return n == 60 || n == 90 || n == 120 || n == 144 || n == 160 || n == 165 || n == 180 || n == 240; }

static void setUpFrames() {
    frames = 240;
    if (!frameRate::prepare(LoadLibraryW(ocxPath().c_str()))) { frames = 0; return; }
    FILE* f = nullptr;
    int saved = 0;
    if (_wfopen_s(&f, besideProgram(FRAMES).c_str(), L"r") == 0 && f) {
        if (fscanf_s(f, "%d", &saved) == 1 && goodFrames(saved)) frames = saved;
        fclose(f);
    }
    frameRate::choose(frames);
}

static void saveFrames() {
    FILE* f = nullptr;
    if (_wfopen_s(&f, besideProgram(FRAMES).c_str(), L"w") == 0 && f) { fprintf(f, "%d\n", frames); fclose(f); }
    if (gameWindow) SetFocus(GetWindow(gameWindow, GW_CHILD));
}

// Windows slows down programs it thinks can wait, like when another window is in front
static void dontSlowDown() {
    PROCESS_POWER_THROTTLING_STATE state = {PROCESS_POWER_THROTTLING_CURRENT_VERSION, PROCESS_POWER_THROTTLING_EXECUTION_SPEED, 0};
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof state);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
}

static void chooseFrames(int n) {
    if (!frames || !goodFrames(n)) return;
    frames = n;
    setRate();
    saveFrames();
}

enum Finished { NOT_YET, LOADED, STOPPED };
struct PanelMessage { std::wstring json; Finished finished; };
static void post(int to, const std::wstring& json, Finished finished = NOT_YET) { PostMessageW(window, TO_PANEL, to, (LPARAM) new PanelMessage{json, finished}); }

// Shown, and kept next to the program to see later what happened. Never has the SID.
static void report(int to, const std::string& text) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char time[32];
    sprintf_s(time, "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);
    post(to, L"{\"t\":\"log\",\"time\":" + quoted(time) + L",\"text\":" + quoted(text) + L"}");
    FILE* f = nullptr;
    if (_wfopen_s(&f, besideProgram(L"przebieg.txt").c_str(), L"ab") || !f) return;
    fprintf(f, "%04d-%02d-%02d %s   %s\r\n", t.wYear, t.wMonth, t.wDay, time, text.c_str());
    fclose(f);
}

static std::wstring pageJson(const auctions::Page& p, const auctions::Ends& ends, bool all) {
    std::wstring items, times;
    for (auto& i : p.items) items += (items.empty() ? L"" : L",") + (L"{\"cat\":" + std::to_wstring((int) i.category) + L",\"key\":" + quoted(i.key()) + L",\"name\":" + quoted(i.name)
            + L",\"now\":" + std::to_wstring(i.current) + L",\"own\":" + std::to_wstring(i.own) + L"}");
    auto now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch());
    for (auto& [c, end] : ends) times += (times.empty() ? L"" : L",") + quoted(auctions::IDS[c]) + L":"
            + std::to_wstring((now + std::chrono::duration_cast<std::chrono::milliseconds>(end - auctions::Clock::now())).count());
    return L"{\"t\":\"page\",\"all\":" + std::wstring(all ? L"true" : L"false") + L",\"credits\":" + std::to_wstring(p.credits) + L",\"items\":[" + items + L"],\"ends\":{" + times + L"}}";
}

static std::wstring problemJson(const std::string& text, bool captcha) { return L"{\"t\":\"problem\",\"text\":" + quoted(text) + L",\"captcha\":" + (captcha ? L"true}" : L"false}"); }

static void tellBidding() {
    auto yes = [](bool b) { return b ? L"true" : L"false"; };
    tellPanel(std::wstring(L"{\"t\":\"state\",\"busy\":") + yes(auctionBusy) + L",\"running\":" + yes(bidding) + L",\"dry\":" + yes(biddingDry) + L"}");
    tellStates();
}

static void loadAuctions() {
    if (auctionBusy || bidding || !auctionClient) return;
    auctionBusy = true;
    auctionStop = std::make_shared<auctions::Signal>();
    tellBidding();
    std::thread([account = account, client = auctionClient, stop = auctionStop] {
        try {
            auctions::Page p = client->load({auctions::HOUR, auctions::DAY, auctions::WEEK}, *stop);
            auctions::Ends ends;
            for (auto& [c, left] : p.timeLeft) ends[c] = auctions::Clock::now() + left;
            post(account, pageJson(p, ends, true));
        } catch (const auctions::Interrupted&) {
        } catch (const auctions::Stop& e) { post(account, problemJson(e.what(), e.captcha));
        } catch (const std::exception& e) { post(account, problemJson(std::string("Nie udało się wczytać aukcji: ") + e.what() + ".", false)); }
        post(account, L"", LOADED);
    }).detach();
}

static void startBidding(const std::vector<std::wstring>& m) { // start, seconds, step, reserve, minute, dry, then key, name, category and limit of each item
    if (auctionBusy || bidding || !auctionClient || m.size() < 10 || (m.size() - 6) % 4) return;
    auto number = [&](size_t i) { return _wtoi64(m[i].c_str()); };
    auctions::Settings s = {(int) number(1), number(2), number(3), (int) number(4), m[5] != L"0", {}};
    if (s.secondsBefore < 5 || s.secondsBefore > 120 || s.step < 1 || s.reserve < 0 || s.hourEndMinute < -1 || s.hourEndMinute > 59) return;
    for (size_t i = 6; i < m.size(); i += 4) {
        long long category = number(i + 2), max = number(i + 3);
        if (category < 0 || category > 2 || max < 1) return;
        s.targets.push_back({narrow(m[i]), narrow(m[i + 1]), (auctions::Category) category, max});
    }
    bidding = true;
    biddingDry = s.dryRun;
    auctionStop = std::make_shared<auctions::Signal>();
    tellBidding();
    std::string what = s.dryRun ? "Start próby, nic nie wydaję:" : "Start. Licytuję naprawdę:";
    for (auto& t : s.targets) what += (&t == &s.targets[0] ? " " : ", ") + t.name + " do " + auctions::money(t.max);
    report(account, what);
    std::thread([account = account, client = auctionClient, stop = auctionStop, s] {
        SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED); // The computer shouldn't fall asleep before the end
        auctions::Listener listener = {[account](const std::string& t) { report(account, t); },
                [account](const auctions::Page& p, const auctions::Ends& ends) { post(account, pageJson(p, ends, false)); }};
        auctions::Sniper sniper(*client, s, listener, *stop);
        std::string why = sniper.run();
        SetThreadExecutionState(ES_CONTINUOUS);
        report(account, why.empty() ? "Zatrzymano." : "Zatrzymano: " + why);
        post(account, why.empty() ? L"" : problemJson(why, sniper.stoppedByCaptcha), STOPPED);
    }).detach();
}

static const char* TEST_START = "lang=pl&userID=1&sessionID=0&basePath=spacemap&pid=0&cdn=https%3A%2F%2Fdarkorbit-22.bpsecure.com%2F"
        "&useHash=0&host=https://gbl6.darkorbit.com&browser=Unknown&fullscreen=1&gameclientPath=spacemap&gameclientAllowedInitDelay=10"
        "&requestScheme=https&useDeviceFonts=0&display2d=1&autoStartEnabled=1&mapID=1&allowChat=0";

static void startTestGame(int pilot = 0) { startGame({narrow(testUrl), "https://gbl6.darkorbit.com/", pilot, TEST_START}); }

static void offerFlash(const std::string& text) { tellPanel(L"{\"t\":\"game\",\"flash\":true,\"text\":" + quoted(text) + L"}"); }

static void play() {
    if (gettingFlash) return;
    if (!exists(ocxPath()) && shown == BOT) show(GAME);
    if (!exists(ocxPath())) return offerFlash("Gra potrzebuje pliku Flash, a na tym komputerze go nie ma. Program może pobrać go z serwera DarkBota i sprawdzić, czy to właściwy plik.");
    if (testMode == L"--test-flash") return startTestGame();
    if (testMode == L"--test-again") return startTestGame(1);
    openGameInThread();
}

// The connection is gone, or the game doesn't react any more. A new start puts the ship where it was, and the bot goes on.
static void loadAgain(const std::string& why) {
    loads.push_back(GetTickCount64());
    loadedWhy = why;
    triesLeft = 20;
    closeGame();
    botWaits = true;
    tellPanel(L"{\"t\":\"botLoads\",\"text\":" + quoted(why + " Wczytuję grę od nowa.") + L"}");
    layout();
    tellStates();
    SetTimer(window, 5, 5000, nullptr); // The server first has to notice that the ship is gone
}

static void getFlash() {
    if (gettingFlash) return;
    gettingFlash = true;
    std::wstring to = ownOcx();
    SHCreateDirectoryExW(nullptr, to.substr(0, to.find_last_of(L'\\')).c_str(), nullptr);
    std::thread([to] {
        auto* problem = new std::string;
        try { flashFile::download(to, [](int percent) { PostMessageW(window, FLASH_GOT, percent, 0); }, testMode == L"--test-flash" ? testPort : 0); }
        catch (const std::exception& e) { *problem = e.what(); }
        PostMessageW(window, FLASH_GOT, 101, (LPARAM) problem);
    }).detach();
}

static void fromPanel(const std::wstring& text) {
    auto m = split(text, L'\n');
    if (m[0] == L"ready") { sendSettings(); tellBot(); tellView(); }
    if (m[0] == L"botSet" && m.size() == 2) {
        BotSettings settings = readBotSettings(narrow(m[1]));
        settings.extra = botSettings().extra; // That isn't for the page to decide
        if (settings.job == BotSettings::MISSIONS && !settings.extra) settings.job = BotSettings::PALLADIUM;
        saveBot(settings);
    }
    if (m[0] == L"save" && m.size() == 2 && m[1].size() < 500000) saveSettings(narrow(m[1]));
    if (!loggedIn) return;
    if (m[0] == L"load") loadAuctions();
    if (m[0] == L"start") startBidding(m);
    if (m[0] == L"stop" && auctionStop) auctionStop->set();
    if (m[0] == L"count") { earnings.reset(); showEarnings(game != nullptr); }
    if (m[0] == L"play") play();
    if (m[0] == L"botStart") { loads.clear(); if (game) startBot(); else { botWaits = true; play(); } }
    if (m[0] == L"botStop") stopBot();
    if (m[0] == L"tray") toTray();
    if (m[0] == L"flash") getFlash();
    if (m[0] == L"page" && m.size() == 2) { show(PAGES); page->Navigate(address(m[1]).c_str()); }
}

// Before something that would end bidding or the game
static bool sure() {
    bool real = bidding && !biddingDry;
    if (!real && !game) return true;
    const wchar_t* text = real && game ? L"Licytowanie i gra są włączone. Zakończyć je?" : real ? L"Licytowanie jest włączone. Zakończyć je?" : L"Gra jest włączona. Zakończyć ją?";
    return MessageBoxW(window, text, L"MYDO", MB_YESNO | MB_ICONQUESTION) == IDYES;
}

// ---- The account's pages

// The page that the game shows instead of the account when the session isn't good
static bool refused(const std::wstring& url) {
    return (url.find(L"action=external") != std::wstring::npos && url.find(L"action=externalDownload") == std::wstring::npos) || url.find(L"loginError") != std::wstring::npos;
}

static std::wstring keptLogin() { return testMode.empty() ? knownFolder(FOLDERID_LocalAppData) + L"\\MojeKontoDarkOrbit\\logowanie.dat" : besideProgram(L"logowanie.dat"); }

static void login(const std::wstring& name, const std::wstring& sid) {
    auto plain = [](const std::wstring& s) { return std::all_of(s.begin(), s.end(), [](wchar_t c) { return c < 128 && iswalnum(c); }); };
    if (name.empty() || name.size() > 12 || !plain(name)) return setLogin(false, L"Serwer wpisz tak: gbl6");
    if (sid.size() < 16 || sid.size() > 64 || !plain(sid)) return setLogin(false, L"SID jest niepełny lub ma niedozwolone znaki");
    if (!page || !panel) return setLogin(false, L"Przeglądarka jeszcze się uruchamia, spróbuj za chwilę");
    server = name;
    session = narrow(sid);
    std::wstring host = server + L".darkorbit.com";
    ComPtr<ICoreWebView2_2> page2;
    ComPtr<ICoreWebView2CookieManager> cookies;
    ComPtr<ICoreWebView2Cookie> cookie;
    if (FAILED(page.As(&page2)) || FAILED(page2->get_CookieManager(&cookies))) return setLogin(false, L"Przeglądarka nie działa prawidłowo");
    cookies->DeleteAllCookies();
    if (FAILED(cookies->CreateCookie(L"dosid", sid.c_str(), host.c_str(), L"/", &cookie))) return setLogin(false, L"Nie udało się ustawić sesji");
    cookie->put_IsSecure(TRUE);
    cookies->AddOrUpdateCookie(cookie.Get());
    InternetSetCookieW((L"https://" + host).c_str(), L"dosid", sid.c_str()); // For Flash parts of the pages, forgotten on exit
    starting = true;
    tellBar(L"busy|Łączę z serwerem");
    page->Navigate(address(L"internalStart").c_str());
}

static void loginAsKept() {
    std::string name, sid;
    if (!remember::load(keptLogin(), name, sid)) return setLogin(false, L"Wklej SID");
    keepLogin = usingKept = true;
    login(wide(name), wide(sid));
    SecureZeroMemory(sid.data(), sid.size());
}

// At the start, after looking for a new version: then the program may still be exchanged without disturbing anything
static void loginAtStart() {
    static bool done = false;
    if (done || !updateChecked || !page || !panel || (!testMode.empty() && testMode != L"--test-kept" && testMode != L"--test-update")) return;
    done = true;
    if (!loggedIn && !starting && exists(keptLogin())) loginAsKept();
    else if (!loggedIn && !starting) tellBar(L"wait|");
}

static bool startProgram(const std::wstring& arguments) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring line = L"\"" + std::wstring(path) + L"\" " + arguments;
    STARTUPINFOW s = {sizeof s};
    PROCESS_INFORMATION p = {};
    if (!CreateProcessW(path, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) return false;
    CloseHandle(p.hThread);
    CloseHandle(p.hProcess);
    return true;
}

static bool useNewVersion() { // True when the new one took over
    if (!newVersion) return false;
    try {
        update::install(newVersion->program);
        if (!startProgram(L"--updated")) throw std::runtime_error("Nowa wersja się nie uruchomiła");
        DestroyWindow(window);
        return true;
    } catch (const std::exception& e) { // For example no right to write there
        newVersion.reset();
        tellStates();
        std::wstring text = wide(e.what()) + L". Otworzyć stronę, z której pobierzesz ją ręcznie?";
        if (loggedIn && MessageBoxW(window, text.c_str(), L"Aktualizacja", MB_YESNO | MB_ICONWARNING) == IDYES)
            ShellExecuteW(nullptr, L"open", L"https://github.com/sikorafranciszek/moje-konto-darkorbit/releases/latest", nullptr, nullptr, SW_SHOWNORMAL);
    }
    return false;
}

static void lookForUpdate() {
    if (!testMode.empty() && testMode != L"--test-update") return;
    std::thread([] {
        update::Release* found = nullptr;
        try {
            update::Release r = update::get(VERSION, testMode.empty() ? 0 : _wtoi(testUrl.c_str()));
            if (!r.version.empty()) found = new update::Release(std::move(r));
        } catch (const std::exception&) {} // Next time
        PostMessageW(window, UPDATE, 0, (LPARAM) found);
    }).detach();
}

static void fromBar(const std::wstring& text) {
    auto m = split(text, L'|');
    if (m[0] == L"ready") {
        tellBot();
        tellBar(L"version|" + wide(VERSION));
        if (justUpdated) tellBar(L"news|" + wide(VERSION) + L"|" + wide(WHATS_NEW));
        std::string name, sid;
        if (remember::load(keptLogin(), name, sid)) tellBar(L"kept|" + wide(name));
        SecureZeroMemory(sid.data(), sid.size());
        if (!updateChecked && (testMode.empty() || testMode == L"--test-update")) tellBar(L"wait|Sprawdzam, czy jest nowsza wersja...");
        return;
    }
    if (m[0] == L"login" && m.size() == 4) {
        if (starting) return;
        if (m[2].empty() && exists(keptLogin())) return loginAsKept();
        keepLogin = m[3] == L"1";
        usingKept = false;
        return login(m[1], m[2]);
    }
    if (m[0] == L"win" && m.size() == 2) { // The window's frame is drawn by the page
        if (m[1] == L"move" || m[1] == L"top") {
            if (m[1] == L"top" && IsZoomed(window)) return;
            ReleaseCapture();
            PostMessageW(window, WM_NCLBUTTONDOWN, m[1] == L"move" ? HTCAPTION : HTTOP, 0);
        }
        if (m[1] == L"min") ShowWindow(window, SW_MINIMIZE);
        if (m[1] == L"max") ShowWindow(window, IsZoomed(window) ? SW_RESTORE : SW_MAXIMIZE);
        if (m[1] == L"close") PostMessageW(window, WM_CLOSE, 0, 0);
        return;
    }
    if (m[0] == L"update" && sure()) { useNewVersion(); return; }
    if (!loggedIn) return;
    if (m[0] == L"extra") { BotSettings settings = botSettings(); settings.extra = true; saveBot(settings); tellBot(); }
    if (m[0] == L"page" && m.size() == 2) { show(PAGES); page->Navigate(address(m[1]).c_str()); }
    if (m[0] == L"account") show(PAGES);
    if (m[0] == L"auctions") show(AUCTIONS);
    if (m[0] == L"stats") show(STATS);
    if (m[0] == L"game") show(GAME);
    if (m[0] == L"bot") show(BOT);
    if (m[0] == L"botStop") stopBot();
    if (m[0] == L"full" && game) { show(GAME); setFullScreen(true); SetFocus(GetWindow(gameWindow, GW_CHILD)); }
    if (m[0] == L"fps" && m.size() == 2) chooseFrames(_wtoi(m[1].c_str()));
    if (m[0] == L"end" && game && MessageBoxW(window, L"Wyłączyć grę?", L"MYDO", MB_YESNO | MB_ICONQUESTION) == IDYES) { botWaits = false; closeGame(); show(GAME); showEarnings(false); }
    if (m[0] == L"back") { show(PAGES); page->GoBack(); }
    if (m[0] == L"reload") { show(PAGES); page->Reload(); }
    if (m[0] == L"logout" && sure()) { // Only forgets the session here, the account stays logged in for the bot
        ComPtr<ICoreWebView2_2> page2;
        ComPtr<ICoreWebView2CookieManager> cookies;
        if (SUCCEEDED(page.As(&page2)) && SUCCEEDED(page2->get_CookieManager(&cookies))) cookies->DeleteAllCookies();
        InternetSetCookieW((L"https://" + server + L".darkorbit.com").c_str(), L"dosid", L"; expires=Sat, 01-Jan-2000 00:00:00 GMT");
        page->Navigate(L"about:blank");
        remember::forget(keptLogin());
        tellBar(L"kept|");
        setLogin(false, L"");
    }
}

static std::wstring take(LPWSTR s) { std::wstring out = s ? s : L""; CoTaskMemFree(s); return out; }

// Pages like the hangar and the shop are only given to the game's client, that is known by its name
static void nameAsClient() {
    ComPtr<ICoreWebView2Settings> settings;
    ComPtr<ICoreWebView2Settings2> settings2;
    LPWSTR s = nullptr;
    page->get_Settings(&settings);
    if (FAILED(settings.As(&settings2)) || FAILED(settings2->get_UserAgent(&s))) return;
    std::wstring name = take(s);
    size_t edge = name.find(L" Edg/");
    if (edge != std::wstring::npos) name.erase(edge);
    size_t chrome = name.find(L"Chrome/");
    name.insert(chrome == std::wstring::npos ? name.size() : chrome, chrome == std::wstring::npos ? L" BigpointClient/1.6.7" : L"BigpointClient/1.6.7 ");
    settings2->put_UserAgent(name.c_str());
    std::string agent = narrow(name);
    UrlMkSetSessionOption(URLMON_OPTION_USERAGENT, agent.data(), (DWORD) agent.size(), 0); // For Flash
}

static void setUpPage() {
    nameAsClient();
    page->AddScriptToExecuteOnDocumentCreated(PAGE_SCRIPT, nullptr);
    page->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* e) -> HRESULT {
        LPWSTR s = nullptr, from = nullptr;
        e->get_Source(&from);
        if (ofTheGame(take(from)) && SUCCEEDED(e->TryGetWebMessageAsString(&s))) fromPage(take(s));
        return S_OK;
    }).Get(), nullptr);
    page->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>([](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* e) -> HRESULT {
        LPWSTR s = nullptr;
        e->get_Uri(&s);
        std::wstring url = take(s);
        if (loggedIn && url.find(L"action=internalMapRevolution") != std::wstring::npos && ofTheGame(url)) { // The page's own start button
            e->put_Cancel(TRUE);
            show(GAME);
            return S_OK;
        }
        if (ofTheGame(url) || url == L"about:blank") { closeFlash(); return S_OK; }
        e->put_Cancel(TRUE);
        if (!hostOf(url).empty()) ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return S_OK;
    }).Get(), nullptr);
    page->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>([](ICoreWebView2* view, ICoreWebView2NewWindowRequestedEventArgs* e) -> HRESULT {
        LPWSTR s = nullptr;
        e->get_Uri(&s);
        e->put_Handled(TRUE);
        view->Navigate(take(s).c_str()); // Checked again above
        return S_OK;
    }).Get(), nullptr);
    page->add_ContentLoading(Callback<ICoreWebView2ContentLoadingEventHandler>([](ICoreWebView2* view, ICoreWebView2ContentLoadingEventArgs* e) -> HRESULT {
        LPWSTR s = nullptr;
        view->get_Source(&s);
        std::wstring url = take(s);
        BOOL error = FALSE;
        e->get_IsErrorPage(&error);
        if (starting && !error && ofTheGame(url) && !refused(url)) tellBar(L"busy|Wczytuję konto"); // The server has answered, the rest of the page takes a moment
        return S_OK;
    }).Get(), nullptr);
    page->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>([](ICoreWebView2* view, ICoreWebView2NavigationCompletedEventArgs* e) -> HRESULT {
        LPWSTR s = nullptr;
        view->get_Source(&s);
        std::wstring url = take(s);
        BOOL ok = FALSE;
        e->get_IsSuccess(&ok);
        if (url == L"about:blank" || !testUrl.empty()) return S_OK;
        if (refused(url) && !starting && game) tellBar(L"at|" + url); // The game goes on
        else if (refused(url)) {
            remember::forget(keptLogin()); // It's of no use any more
            tellBar(L"kept|");
            setLogin(false, !starting ? L"Sesja wygasła, podaj świeży SID" : usingKept ? L"Zapamiętana sesja wygasła, podaj świeży SID" : L"SID jest nieaktualny albo od innego serwera");
        }
        else if (!ok && starting) setLogin(false, L"Brak połączenia z serwerem gry");
        else {
            if (starting) {
                if (!keepLogin) remember::forget(keptLogin());
                else if (!usingKept) remember::save(keptLogin(), narrow(server), session);
                tellBar(keepLogin ? L"kept|" + server : L"kept|");
                setLogin(true, server);
            }
            tellBar(L"at|" + url);
        }
        starting = false;
        return S_OK;
    }).Get(), nullptr);
}

static void failed(const wchar_t* text) { MessageBoxW(window, text, L"MYDO", MB_ICONERROR); PostQuitMessage(1); }

static HRESULT createView(ComPtr<ICoreWebView2Controller>& host, ComPtr<ICoreWebView2>& view, void (*then)()) {
    ComPtr<ICoreWebView2Environment10> env;
    ComPtr<ICoreWebView2ControllerOptions> options;
    if (FAILED(environment.As(&env)) || FAILED(env->CreateCoreWebView2ControllerOptions(&options))) return E_FAIL;
    options->put_IsInPrivateModeEnabled(TRUE); // Nothing about the account stays on the disk
    return env->CreateCoreWebView2ControllerWithOptions(window, options.Get(), Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
            [&host, &view, then](HRESULT hr, ICoreWebView2Controller* c) -> HRESULT {
        if (FAILED(hr) || !c) { failed(L"Nie udało się uruchomić przeglądarki"); return hr; }
        host = c;
        c->get_CoreWebView2(&view);
        ComPtr<ICoreWebView2Controller2> c2;
        if (SUCCEEDED(host.As(&c2))) c2->put_DefaultBackgroundColor({255, 3, 6, 11});
        ComPtr<ICoreWebView2Settings> settings;
        view->get_Settings(&settings);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_AreDevToolsEnabled(FALSE);
        ComPtr<ICoreWebView2Settings4> settings4;
        if (SUCCEEDED(settings.As(&settings4))) { settings4->put_IsPasswordAutosaveEnabled(FALSE); settings4->put_IsGeneralAutofillEnabled(FALSE); }
        layout();
        then();
        return S_OK;
    }).Get());
}

// Where the browser component is when Windows doesn't know it's installed, like after removing Edge
static std::vector<std::wstring> componentFolders() {
    std::vector<std::wstring> out = {L""}; // The registered one first
    PWSTR local = nullptr;
    SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local);
    std::wstring base = std::wstring(local ? local : L"") + L"\\Microsoft\\EdgeWebView\\Application\\", newest;
    CoTaskMemFree(local);
    WIN32_FIND_DATAW f;
    HANDLE h = FindFirstFileW((base + L"*").c_str(), &f);
    int best[4] = {};
    if (h != INVALID_HANDLE_VALUE) {
        do {
            int v[4];
            if (swscanf_s(f.cFileName, L"%d.%d.%d.%d", &v[0], &v[1], &v[2], &v[3]) != 4) continue;
            if (GetFileAttributesW((base + f.cFileName + L"\\msedgewebview2.exe").c_str()) == INVALID_FILE_ATTRIBUTES) continue;
            if (std::lexicographical_compare(best, best + 4, v, v + 4)) { std::copy(v, v + 4, best); newest = base + f.cFileName; }
        } while (FindNextFileW(h, &f));
        FindClose(h);
    }
    if (!newest.empty()) out.push_back(newest);
    wchar_t system[MAX_PATH];
    GetSystemDirectoryW(system, MAX_PATH);
    std::wstring builtIn = std::wstring(system) + L"\\Microsoft-Edge-WebView";
    if (GetFileAttributesW((builtIn + L"\\msedgewebview2.exe").c_str()) != INVALID_FILE_ATTRIBUTES) out.push_back(builtIn);
    return out;
}

static std::string resource(const wchar_t* name) {
    HRSRC r = FindResourceW(nullptr, name, RT_RCDATA);
    HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    return g ? std::string((const char*) LockResource(g), SizeofResource(nullptr, r)) : "";
}

// A page from the folder ui, put together with what the pages share
static std::wstring uiPage(const wchar_t* name) {
    std::string page = resource(name);
    for (auto& [mark, part] : {std::pair<const char*, const wchar_t*>{"/*theme*/", L"THEME"}, {"<!--icons-->", L"ICONS"}, {"/*space*/", L"SPACE"}}) {
        size_t at = page.find(mark);
        if (at != std::string::npos) page.replace(at, strlen(mark), resource(part));
    }
    return wide(page);
}

static void start(size_t attempt = 0) {
    auto folders = componentFolders();
    if (attempt >= folders.size()) return failed(L"Brak składnika WebView2 w Windows. Zainstaluj \"WebView2 Runtime\" ze strony Microsoft.");
    PWSTR local = nullptr;
    SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local);
    // The name from before MYDO, so that Flash and the kept login are still found
    std::wstring folder = std::wstring(local ? local : L"") + L"\\MojeKontoDarkOrbit";
    CoTaskMemFree(local);
    auto options = Make<CoreWebView2EnvironmentOptions>();
    options->put_TargetCompatibleBrowserVersion(L"120.0.2210.55"); // Otherwise only the newest one is accepted
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(folders[attempt].empty() ? nullptr : folders[attempt].c_str(), folder.c_str(), options.Get(), Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [attempt](HRESULT hr, ICoreWebView2Environment* e) -> HRESULT {
        if (FAILED(hr) || !e) { start(attempt + 1); return S_OK; }
        environment = e;
        return createView(barHost, bar, [] {
            bar->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* e) -> HRESULT {
                LPWSTR s = nullptr;
                if (SUCCEEDED(e->TryGetWebMessageAsString(&s))) fromBar(take(s));
                return S_OK;
            }).Get(), nullptr);
            bar->NavigateToString(uiPage(L"BAR").c_str());
            createView(pageHost, page, [] {
                setUpPage();
                createView(panelHost, panel, [] {
                    panel->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* e) -> HRESULT {
                        LPWSTR s = nullptr;
                        if (SUCCEEDED(e->TryGetWebMessageAsString(&s))) fromPanel(take(s));
                        return S_OK;
                    }).Get(), nullptr);
                    panel->NavigateToString(uiPage(L"PANEL").c_str());
                    loginAtStart();
                    if (testUrl.empty() || testMode == L"--test-update") return;
                    server = L"gbl6";
                    SetTimer(window, 1, testWait, nullptr);
                });
            });
        });
    }).Get());
    if (FAILED(hr)) start(attempt + 1);
}

static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    static const UINT newTaskbar = RegisterWindowMessageW(L"TaskbarCreated"); // Explorer was started again, the icons are gone
    if (msg == newTaskbar && inTray) { NOTIFYICONDATAW n = trayIcon(); Shell_NotifyIconW(NIM_ADD, &n); return 0; }
    switch (msg) {
        case WM_NCCALCSIZE: { // No frame on top, the bar takes its place. The sides stay, they're for changing the size.
            if (!w || fullScreen) break;
            RECT& r = ((NCCALCSIZE_PARAMS*) l)->rgrc[0];
            LONG top = r.top;
            DefWindowProcW(h, msg, w, l);
            UINT dpi = GetDpiForWindow(h);
            r.top = top + (IsZoomed(h) ? GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi) : 0);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            UINT dpi = GetDpiForWindow(h);
            ((MINMAXINFO*) l)->ptMinTrackSize = {MulDiv(1060, dpi, 96), MulDiv(640, dpi, 96)};
            return 0;
        }
        case WM_SIZE:
            if (w != SIZE_MINIMIZED) layout(); // The game keeps its size and goes on
            return 0;
        case TO_PANEL: {
            std::unique_ptr<PanelMessage> m((PanelMessage*) l);
            if ((int) w != account) return 0;
            if (!m->json.empty()) tellPanel(m->json);
            if (m->finished == NOT_YET) return 0;
            if (m->finished == STOPPED && !m->json.empty()) { // Stopped by itself
                MessageBeep(MB_ICONWARNING);
                FLASHWINFO f = {sizeof f, h, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
                FlashWindowEx(&f);
            }
            auctionBusy = bidding = false;
            tellBidding();
            return 0;
        }
        case GAME_READY: {
            std::unique_ptr<GameAnswer> answer((GameAnswer*) l);
            if ((int) w != account || !gameStarting) return 0;
            gameStarting = false;
            if (answer->error.empty()) startGame(answer->start);
            else gameFailed(answer->error);
            return 0;
        }
        case FLASH_GOT: {
            if (w <= 100) return tellPanel(L"{\"t\":\"flash\",\"percent\":" + std::to_wstring(w) + L"}"), 0;
            std::unique_ptr<std::string> problem((std::string*) l);
            gettingFlash = false;
            if (!problem->empty()) return offerFlash(*problem), 0;
            setUpFrames(); // It wasn't possible without the file
            tellStates();
            tellPanel(L"{\"t\":\"game\",\"text\":\"\"}");
            if (loggedIn && !game) play();
            return 0;
        }
        case EARNED: {
            std::unique_ptr<Belongings> b((Belongings*) l);
            if ((int) w != account || !game) return 0;
            earnings.add(*b, GetTickCount64() / 1000.0);
            showEarnings(true);
            return 0;
        }
        case BOT_TOLD: {
            std::unique_ptr<BotNews> news((BotNews*) l);
            if ((int) w != account || !bot) return 0;
            static ULONGLONG told = 0;
            if (GetTickCount64() - told > 700) {
                told = GetTickCount64();
                std::wstring cargo = news->maxCargo > 0 ? grouped(news->cargo) + L" / " + grouped(news->maxCargo) : L"";
                trayTip(L"MYDO: " + (news->on ? wide(news->status) : std::wstring(L"bot stoi")));
                if (news->on) tellBar(L"flies|" + wide(news->map) + L"|" + cargo + L"|" + wide(news->status));
            }
            if (!inTray && shown == BOT) tellPanel(wide(news->json)); // Elsewhere it isn't seen
            return 0;
        }
        case BOT_ENDED: {
            std::unique_ptr<BotEnd> end((BotEnd*) l);
            if ((int) w != account || !bot) return 0;
            if (end->again) return loadAgain(end->why), 0;
            if (shown == GAME) bot.reset();
            setRate();
            layout();
            tellStates();
            notify(wide(end->why));
            return 0;
        }
        case TRAY:
            if (l == WM_LBUTTONUP || l == NIN_BALLOONUSERCLICK) fromTray();
            if (l == WM_RBUTTONUP) trayMenu();
            return 0;
        case UPDATE: {
            std::unique_ptr<update::Release> found((update::Release*) l);
            bool first = !updateChecked;
            updateChecked = true;
            if (found) newVersion = std::move(found);
            if (newVersion && first && !loggedIn && !starting && useNewVersion()) return 0;
            if (newVersion) tellStates();
            loginAtStart();
            return 0;
        }
        case OPEN_PAGE: {
            std::unique_ptr<std::wstring> action((std::wstring*) l);
            if ((int) w != account || !loggedIn) return 0;
            tellBar(L"offer|" + *action); // Also things that can't be used ask for it, so the game isn't left without the user wanting that
            return 0;
        }
        case WM_CLOSE:
            if (sure()) DestroyWindow(h);
            return 0;
        case WM_MOVE:
            for (auto& host : {barHost, pageHost, panelHost}) if (host) host->NotifyParentWindowPositionChanged();
            return 0;
        case WM_TIMER:
            if (w == 2) return straightenPages(), 0;
            if (w == 3) return lookForUpdate(), 0;
            if (w == 6) return KillTimer(h, 6), loadAgain("Portale nie odpowiadają."), 0;
            if (w == 5) {
                KillTimer(h, 5);
                if (loggedIn && botWaits && !game) play();
                return 0;
            }
            if (w == 4) { // The answer takes too long, don't hold up the login. It may still come later.
                KillTimer(h, 4);
                updateChecked = true;
                loginAtStart();
                return 0;
            }
            KillTimer(h, 1);
            if (testUrl == L"login") { // A made-up session, the server should refuse it
                testUrl.clear();
                login(server, L"0123456789abcdef0123456789abcdef");
                return 0;
            }
            session = "abcdef1234567890"; // Made up
            setLogin(true, L"test");
            if (testMode == L"--test-auctions") return show(AUCTIONS), 0;
            if (testMode == L"--test-bot") return show(BOT), 0;
            if (testMode == L"--test-flash") return show(GAME), 0; // As on a computer without the Flash file
            if (testMode == L"--test-fly" || testMode == L"--test-again") { // The same, with the bot waiting for a map that never comes
                if (testMode == L"--test-again") SetTimer(h, 6, 9000, nullptr); // And then the game has to be loaded again
                shown = BOT;
                botWaits = true;
                return startTestGame(1), 0;
            }
            if (testMode == L"--test-game") { // The game's public start screen, without an account
                shown = GAME;
                startTestGame();
                return 0;
            }
            page->Navigate(testUrl.c_str());
            return 0;
        case WM_DESTROY:
            if (inTray) { NOTIFYICONDATAW n = trayIcon(); Shell_NotifyIconW(NIM_DELETE, &n); }
            if (auctionStop) auctionStop->set();
            closeGame();
            closeFlash();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    OleInitialize(nullptr);
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc >= 3 && !wcsncmp(argv[1], L"--test", 6)) { if (argc > 3) testWait = _wtoi(argv[3]); if (argc > 4) testPort = _wtoi(argv[4]); testMode = argv[1]; if (testMode != L"--test-kept") testUrl = argv[2]; }

    justUpdated = argc == 2 && !wcscmp(argv[1], L"--updated");
    std::thread(update::removeOld).detach();

    setUpFrames();
    dontSlowDown();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = L"MyAccount";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    wc.hbrBackground = CreateSolidBrush(RGB(3, 6, 11));
    RegisterClassW(&wc);
    window = CreateWindowExW(0, wc.lpszClassName, L"MYDO", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1360, 880, nullptr, nullptr, instance, nullptr);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(window, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    COLORREF edge = RGB(38, 56, 74);
    DwmSetWindowAttribute(window, 34 /* DWMWA_BORDER_COLOR, Windows 11 */, &edge, sizeof edge);
    MARGINS shadow = {0, 0, 1, 0}; // Windows draws the shadow and the round corners only for a window with a frame
    DwmExtendFrameIntoClientArea(window, &shadow);
    SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    ShowWindow(window, SW_SHOW);
    SetTimer(window, 2, 500, nullptr);
    SetTimer(window, 3, 3 * 3600 * 1000, nullptr); // For a program that's left on
    if (justUpdated || (!testMode.empty() && testMode != L"--test-update")) updateChecked = true;
    else { SetTimer(window, 4, 7000, nullptr); lookForUpdate(); }
    start();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) handle(msg);
    return 0;
}
