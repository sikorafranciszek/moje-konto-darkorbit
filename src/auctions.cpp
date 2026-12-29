#include "auctions.h"
#include <winhttp.h>
#include <algorithm>
#include <ctime>
#include <random>
#include <regex>

namespace auctions {

using std::string;
using std::to_string;
using Millis = std::chrono::milliseconds;

const char* const IDS[3] = {"hour", "day", "week"};
const char* const LABELS[3] = {"Godzinna", "Dzienna", "Tygodniowa"};
static const Seconds LONGEST[3] = {Seconds(61 * 60), Seconds(25 * 3600), Seconds(8 * 86400)};
static const char* AUCTION = "/indexInternal.es?action=internalAuction";
static const ULONGLONG MIN_GAP_MS = 1000; // The site answers haste with a captcha
static const Millis TOO_LATE(700);        // A bid that hasn't left by now would arrive after the end
static const int MAX_REJECTED = 3;
static const size_t NONE = string::npos;

// ---- Reading the page

static bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }
static bool digit(char c) { return c >= '0' && c <= '9'; }
static bool word(char c) { return digit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static bool has(const string& s, const char* part) { return s.find(part) != NONE; }

static string trim(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && space(s[a])) a++;
    while (b > a && space(s[b - 1])) b--;
    return s.substr(a, b - a);
}

static void replaceAll(string& s, const string& what, const string& with) {
    for (size_t at = 0; (at = s.find(what, at)) != NONE; at += with.size()) s.replace(at, what.size(), with);
}

static int hexValue(char c) { return digit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static int hex4(const string& s, size_t at) {
    if (at + 4 > s.size()) return -1;
    int v = 0;
    for (size_t i = at; i < at + 4; i++) { int d = hexValue(s[i]); if (d < 0) return -1; v = v * 16 + d; }
    return v;
}

static void addCharacter(string& out, unsigned cp) {
    if (cp < 0x80) out += (char) cp;
    else if (cp < 0x800) { out += (char) (0xC0 | cp >> 6); out += (char) (0x80 | (cp & 63)); }
    else if (cp < 0x10000) { out += (char) (0xE0 | cp >> 12); out += (char) (0x80 | (cp >> 6 & 63)); out += (char) (0x80 | (cp & 63)); }
    else { out += (char) (0xF0 | cp >> 18); out += (char) (0x80 | (cp >> 12 & 63)); out += (char) (0x80 | (cp >> 6 & 63)); out += (char) (0x80 | (cp & 63)); }
}

// At a \uXXXX, moves past it and a second half if there is one
static bool unicode(const string& s, size_t& at, string& out) {
    int v = s.compare(at, 2, "\\u") == 0 ? hex4(s, at + 2) : -1;
    if (v < 0) return false;
    at += 6;
    if (v >= 0xD800 && v < 0xE000) {
        int low = v < 0xDC00 && s.compare(at, 2, "\\u") == 0 ? hex4(s, at + 2) : -1;
        if (low >= 0xDC00 && low < 0xE000) { at += 6; addCharacter(out, 0x10000 + ((v - 0xD800) << 10) + (low - 0xDC00)); }
        else addCharacter(out, 0xFFFD);
    } else addCharacter(out, v);
    return true;
}

static string unescape(const string& s) {
    string out;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '\\' && unicode(s, i, out)) continue;
        if (s.compare(i, 2, "&#") == 0) {
            size_t end = i + 2;
            while (end < s.size() && digit(s[end]) && end < i + 7) end++;
            if (end > i + 2 && end < s.size() && s[end] == ';') {
                int v = atoi(s.c_str() + i + 2);
                addCharacter(out, v > 0 && v < 0x10000 && (v < 0xD800 || v > 0xDFFF) ? v : 0xFFFD);
                i = end + 1;
                continue;
            }
        }
        out += s[i++];
    }
    static const char* names[][2] = {{"&quot;", "\""}, {"&lt;", "<"}, {"&gt;", ">"}, {"&nbsp;", " "}, {"\\'", "'"}, {"&amp;", "&"}};
    for (auto& n : names) replaceAll(out, n[0], n[1]);
    return out;
}

static string withoutTags(const string& s) {
    string out;
    for (size_t i = 0; i < s.size();) {
        size_t end = s[i] == '<' ? s.find('>', i) : NONE;
        if (end == NONE) out += s[i++];
        else { out += ' '; i = end + 1; }
    }
    return out;
}

long long parseAmount(const string& text) {
    string t;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '.' || text[i] == ',' || space(text[i])) continue;
        if (text.compare(i, 2, "\xC2\xA0") == 0) { i++; continue; }
        t += text[i];
    }
    if (t == "-") return 0;
    if (t.empty() || t.size() > 15 || !std::all_of(t.begin(), t.end(), digit)) return -1;
    return _atoi64(t.c_str());
}

// Understands 23:45, 01:23:45, 2d 01:23:45 and 1h 23m 45s
bool parseDuration(const string& text, Seconds& out) {
    static const std::regex clock("(?:(\\d{1,6})\\s*[^\\d:\\s]*\\s+)?(?:(\\d{1,3}):)?(\\d{1,2}):(\\d{2})"), unit("(\\d{1,6})\\s*([dhgmsDHGMS])");
    if (text.size() > 400) return false;
    auto number = [](const std::ssub_match& m) { return m.matched ? atoll(m.str().c_str()) : 0; };
    std::smatch m;
    if (std::regex_search(text, m, clock)) {
        out = Seconds(number(m[1]) * 86400 + number(m[2]) * 3600 + number(m[3]) * 60 + number(m[4]));
        return true;
    }
    bool any = false;
    out = Seconds(0);
    for (std::sregex_iterator i(text.begin(), text.end(), unit), end; i != end; ++i, any = true) {
        char c = (char) tolower((*i)[2].str()[0]);
        out += Seconds(number((*i)[1]) * (c == 'd' ? 86400 : c == 'h' || c == 'g' ? 3600 : c == 'm' ? 60 : 1));
    }
    return any;
}

// First piece of text in the element with this at the end of its class or id. Nested tooltips are left out on purpose.
static bool cell(const string& html, const string& name, string& out) {
    for (size_t at = 0; (at = html.find(name + "\"", at)) != NONE; at++) {
        size_t open = html.find('>', at + name.size() + 1);
        if (open == NONE) return false;
        out = html.substr(open + 1, html.find('<', open + 1) - open - 1);
        return true;
    }
    return false;
}

static int categoryAt(const string& s, size_t at, const char* const names[3]) {
    for (int c = 0; c < 3; c++) if (s.compare(at, strlen(names[c]), names[c]) == 0) return c;
    return -1;
}

// Text after "reloadToken" up to a quote or &, where it's written in one of the given ways
static string tokenAfter(const string& html, size_t from, size_t to, bool link, bool field) {
    for (size_t at = from; (at = html.find("reloadToken", at)) != NONE && at <= to;) {
        at += 11;
        size_t start = NONE;
        if (link && at < html.size() && html[at] == '=') start = at + 1;
        else if (field && at < html.size() && html[at] == '"') {
            size_t i = at + 1;
            while (i < html.size() && space(html[i])) i++;
            if (i > at + 1 && html.compare(i, 7, "value=\"") == 0) start = i + 7;
        }
        if (start == NONE) continue;
        size_t end = html.find_first_of("\"&", start);
        if (end != NONE && end > start) return html.substr(start, end - start);
    }
    return "";
}

static void setTimeLeft(Page& page, int c, Seconds left) { // Zero is what the page shows before its script has run
    if (left.count() > 0 && left <= LONGEST[c]) page.timeLeft[(Category) c] = left;
}

static void readClocks(const string& html, Page& page) {
    for (size_t at = 0; (at = html.find("id=\"countdown_", at)) != NONE;) {
        at += 14;
        int c = categoryAt(html, at, IDS);
        size_t open = c < 0 ? NONE : html.find('>', at), end = open == NONE ? open : html.find("</", open);
        Seconds left;
        if (end != NONE && html[at + strlen(IDS[c])] == '"' && parseDuration(withoutTags(html.substr(open + 1, end - open - 1)), left)) setTimeLeft(page, c, left);
    }

    // The game's own script counts down from these variables, the visible clock starts as zeros
    static const char* const counters[3] = {"Hour", "Day", "Week"};
    static const std::regex part("\\b(week|day|hour|minute|second)\\b[\"'\\]\\s]*[:=]\\s*(?:parseInt\\()?[\"']?(\\d{1,4})");
    std::map<string, long long> parts[3];
    auto counterAt = [&](size_t at) {
        if (at > 0 && word(html[at - 1])) return -1;
        int c = categoryAt(html, at + 7, counters);
        size_t end = c < 0 ? 0 : at + 7 + strlen(counters[c]);
        return c >= 0 && (end >= html.size() || !word(html[end])) ? c : -1;
    };
    for (size_t at = 0; (at = html.find("counter", at)) != NONE;) {
        int c = counterAt(at);
        at += 7;
        if (c < 0) continue;
        size_t end = std::min(at + 404, html.size());
        for (size_t next = at; (next = html.find("counter", next)) != NONE && next < end; next++) if (counterAt(next) >= 0) end = next;
        end = std::min(end, html.find("</script", at));
        string around = html.substr(at, end - at);
        for (std::sregex_iterator i(around.begin(), around.end(), part), none; i != none; ++i) parts[c].emplace((*i)[1].str(), atoll((*i)[2].str().c_str()));
        at = end;
    }
    for (int c = 0; c < 3; c++) {
        auto& p = parts[c];
        if (!p.count("minute") || !p.count("second")) continue;
        setTimeLeft(page, c, Seconds(((p["week"] * 7 + p["day"]) * 24 + p["hour"]) * 3600 + p["minute"] * 60 + p["second"]));
    }
}

Page parsePage(const string& html) {
    Page page;
    for (size_t at = 0; (at = html.find("itemKey=\"item_", at)) != NONE;) {
        size_t id = at + 9, end = html.find('"', id), close = end == NONE ? end : html.find("</tr>", end);
        int c = categoryAt(html, id + 5, IDS);
        at = id;
        if (close == NONE || c < 0) continue;
        string itemId = html.substr(id, end - id), row = html.substr(at, close - at), number = itemId.substr(5 + strlen(IDS[c]));
        if (number.size() < 2 || number[0] != '_' || !std::all_of(number.begin() + 1, number.end(), digit)) continue;
        at = close;

        string loot, name, current, own;
        for (size_t l = 0; loot.empty() && (l = row.find("_lootId\"", l)) != NONE; l++) {
            size_t value = row.find("value=\"", l);
            if (value == NONE || value > row.find('>', l)) continue;
            size_t stop = row.find('"', value + 7);
            if (stop != NONE) loot = unescape(row.substr(value + 7, stop - value - 7));
        }
        if (cell(row, "auction_item_name_col", name)) name = trim(unescape(name));
        if (loot.empty() || name.empty()) continue;
        page.items.push_back({(Category) c, itemId, loot, name,
                cell(row, "auction_item_current", current) ? parseAmount(unescape(current)) : -1,
                cell(row, "auction_item_you", own) ? parseAmount(unescape(own)) : -1});
    }
    readClocks(html, page);

    for (size_t at = 0; (at = html.find("showCaptcha", at)) != NONE;) {
        bool whole = at == 0 || !word(html[at - 1]);
        at += 11;
        size_t i = at;
        while (i < html.size() && space(html[i])) i++;
        if (!whole || i >= html.size() || html[i] != '=') continue;
        i++;
        while (i < html.size() && space(html[i])) i++;
        if (i < html.size() && (html[i] == '"' || html[i] == '\'')) i++;
        size_t end = html.compare(i, 4, "true") == 0 ? i + 4 : html.compare(i, 1, "1") == 0 ? i + 1 : NONE;
        if (end != NONE && (end >= html.size() || !word(html[end]))) page.captcha = true;
    }

    string credits;
    if (cell(html, "header_credits", credits)) {
        size_t n = 0;
        while (n < credits.size() && (digit(credits[n]) || credits[n] == '.' || credits[n] == ',' || space(credits[n]) || credits[n] == '\xC2' || credits[n] == '\xA0')) n++;
        page.credits = parseAmount(credits.substr(0, n));
    }

    size_t form = html.find("placeBid");
    if (form != NONE) page.token = tokenAfter(html, form, form + 608, true, true);
    if (page.token.empty()) page.token = tokenAfter(html, 0, html.size(), true, false);
    if (page.token.empty()) page.token = tokenAfter(html, 0, html.size(), false, true);

    size_t info = html.find("infoText = '"), infoEnd = info == NONE ? info : html.find("';", info + 12);
    size_t icon = infoEnd == NONE ? infoEnd : html.find("icon = '", infoEnd), iconEnd = icon == NONE ? icon : html.find("';", icon);
    if (iconEnd != NONE) {
        page.message = trim(unescape(withoutTags(html.substr(info + 12, infoEnd - info - 12))));
        page.messageIsError = !page.message.empty() && html.substr(icon, iconEnd - icon).find("error") != NONE;
    }
    return page;
}

bool Page::has(Category c) const { return std::any_of(items.begin(), items.end(), [c](const Item& i) { return i.category == c; }); }

// The "code" text out of {"code":"<html>"}
string jsonCode(const string& json) {
    size_t at = json.find("\"code\"");
    at = at == NONE ? at : json.find(':', at);
    at = at == NONE ? at : json.find('"', at + 1);
    if (at == NONE) return "";
    string out;
    for (size_t i = at + 1; i < json.size() && json[i] != '"';) {
        if (json[i] != '\\' || i + 1 >= json.size()) { out += json[i++]; continue; }
        if (json[i + 1] == 'u') { if (!unicode(json, i, out)) return out; continue; }
        char e = json[i + 1];
        out += e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e;
        i += 2;
    }
    return out;
}

string money(long long amount) {
    string s = to_string(amount);
    for (int i = (int) s.size() - 3; i > (amount < 0 ? 1 : 0); i -= 3) s.insert(i, ".");
    return s;
}

// ---- Asking the site

static Stop badSession() { return Stop("Sesja wygasła. Wróć do logowania i podaj świeży SID."); }
static Stop captchaNeeded() { return Stop("Gra prosi o captchę przed wejściem na aukcje. Otwórz zakładkę Aukcje, rozwiąż ją i włącz licytowanie ponownie.", true); }

Client::Client(const string& base, const string& sid) : sid(sid) {
    secure = base.rfind("https://", 0) == 0;
    host = base.substr(secure ? 8 : 7);
    size_t colon = host.find(':');
    port = colon == NONE ? secure ? 443 : 80 : atoi(host.c_str() + colon + 1);
    host = host.substr(0, colon);
}

struct Closer { void operator()(void* h) const { WinHttpCloseHandle(h); } };
using Handle = std::unique_ptr<void, Closer>;

static string lower(string s) { for (char& c : s) c = (char) tolower((unsigned char) c); return s; }

string Client::send(const string& path, const string* form, int redirects, const Signal& stop) {
    stop.wait((long long) (lastRequest + MIN_GAP_MS) - (long long) GetTickCount64());
    lastRequest = GetTickCount64();

    // The same name as the session's client
    Handle session(WinHttpOpen(L"BigpointClient/1.6.7", secure ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0));
    if (session) WinHttpSetTimeouts(session.get(), 8000, 8000, 8000, 8000);
    Handle connection(session ? WinHttpConnect(session.get(), std::wstring(host.begin(), host.end()).c_str(), (INTERNET_PORT) port, 0) : nullptr);
    Handle request(connection ? WinHttpOpenRequest(connection.get(), form ? L"POST" : L"GET", std::wstring(path.begin(), path.end()).c_str(),
            nullptr, nullptr, nullptr, secure ? WINHTTP_FLAG_SECURE : 0) : nullptr);
    if (!request) throw Problem("nie udało się przygotować połączenia");
    DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES; // The session only goes to this host
    WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
    string headers = "Cookie: dosid=" + sid + (form ? "\r\nContent-Type: application/x-www-form-urlencoded" : "");
    DWORD size = form ? (DWORD) form->size() : 0;
    if (!WinHttpSendRequest(request.get(), std::wstring(headers.begin(), headers.end()).c_str(), (DWORD) -1, form ? (void*) form->data() : nullptr, size, size, 0)
            || !WinHttpReceiveResponse(request.get(), nullptr)) throw Problem("brak odpowiedzi serwera");

    DWORD status = 0;
    size = sizeof status;
    WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
    if (status >= 300 && status < 400) {
        wchar_t to[2048] = L"";
        size = sizeof to;
        WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_LOCATION, nullptr, to, &size, nullptr);
        string target;
        for (wchar_t* c = to; *c; c++) target += *c < 128 ? (char) *c : '?';
        string origin = string(secure ? "https://" : "http://") + host + (port == (secure ? 443 : 80) ? "" : ":" + to_string(port));
        if (lower(target.substr(0, origin.size() + 1)) == origin + "/") target = target.substr(origin.size());
        else if (has(target, "://") || target.rfind("//", 0) == 0) throw badSession(); // Another site
        if (target.empty() || target[0] != '/') target = "/" + target;
        if (redirects > 0 && (has(target, "internalAuction") || has(lower(target), "lostpilot"))) return send(target, nullptr, redirects - 1, stop);
        throw badSession();
    }
    if (status != 200) throw Problem("serwer gry odpowiedział błędem " + to_string(status));

    string body;
    char buffer[16384];
    DWORD read = 0;
    BOOL ok;
    while ((ok = WinHttpReadData(request.get(), buffer, sizeof buffer, &read)) && read && body.size() < 8 * 1024 * 1024) body.append(buffer, read);
    if (!ok) throw Problem("połączenie urwało się w połowie");
    bool captcha = has(body, "id=\"captchaScriptContainer\"");
    if (has(lower(path), "lostpilot")) {
        if (captcha) throw captchaNeeded();
        throw Stop("Gra każe zwolnić (strona „lost pilot” bez captchy). Odczekaj kilka minut i spróbuj ponownie.");
    }
    if (body.size() < 2000 && has(body, "redirectToLogin")) throw badSession();
    if (path.rfind("/ajax/", 0) != 0) lastPage = body;
    return body;
}

static string encodeForm(const std::vector<std::pair<string, string>>& form) {
    static const char* hex = "0123456789ABCDEF";
    string out;
    for (auto& [key, value] : form) {
        out += (out.empty() ? "" : "&") + key + "=";
        for (unsigned char c : value) {
            if (word((char) c) || c == '-' || c == '.' || c == '*') out += (char) c;
            else if (c == ' ') out += '+';
            else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
        }
    }
    return out;
}

Page Client::load(const std::set<Category>& wanted, const Signal& stop) {
    std::lock_guard<std::mutex> guard(lock);
    Page page = parsePage(send(AUCTION, nullptr, 3, stop));
    if (page.items.empty()) { // Only suspicious without auctions, normal pages may mention captcha or login too
        if (has(lastPage, "id=\"captchaScriptContainer\"")) throw captchaNeeded();
        if (has(lastPage, "bgcdw_login_form")) throw badSession();
        throw Problem("strona aukcji wczytała się, ale nie widać na niej przedmiotów");
    }
    if (page.captcha) throw captchaNeeded();
    for (Category c : wanted) {
        if (page.has(c)) continue;
        string form = encodeForm({{"command", "getAuctionList"}, {"category", IDS[c]}, {"list", "current"}});
        Page extra = parsePage(jsonCode(send("/ajax/auction.php", &form, 0, stop)));
        for (auto& i : extra.items) if (i.category == c) page.items.push_back(i);
        page.timeLeft.insert(extra.timeLeft.begin(), extra.timeLeft.end());
    }
    return page;
}

Page Client::bid(const Item& item, long long amount, const string& token, const Signal& stop) {
    std::lock_guard<std::mutex> guard(lock);
    string form = encodeForm({{"action", "internalAuction"}, {"reloadToken", token}, {"auctionType", IDS[item.category]}, {"subAction", "bid"},
            {"lootId", item.lootId}, {"itemId", item.itemId}, {"credits", to_string(amount)}, {"auction_buy_button", "BID"}});
    return parsePage(send("/indexInternal.es", &form, 3, stop));
}

// ---- Bidding

static string join(const std::vector<string>& parts) {
    string out;
    for (auto& p : parts) out += (out.empty() ? "" : ", ") + p;
    return out;
}

static const Item* find(const Page& page, const string& key) {
    for (auto& i : page.items) if (i.key() == key) return &i;
    return nullptr;
}

static long long until(Clock::time_point t) { return std::chrono::duration_cast<Millis>(t - Clock::now()).count(); }

// True once the page shows the clock of the next auction: going on would be far too early
static bool newRound(const Page& page, const std::set<Category>& open, Clock::time_point end) {
    for (auto& [c, left] : page.timeLeft) if (open.count(c) && Clock::now() + left > end + Seconds(60)) return true;
    return false;
}

string Sniper::run() {
    for (auto& t : s.targets) wanted.insert(t.category);
    try { loop(); return ""; }
    catch (const Interrupted&) { return ""; }
    catch (const Stop& e) { stoppedByCaptcha = e.captcha; return e.what(); }
    catch (const std::exception& e) { return string("Błąd programu: ") + e.what(); }
}

void Sniper::loop() {
    std::mt19937 random(std::random_device{}());
    for (int errors = 0;;) {
        try {
            refresh();
            errors = 0;
        } catch (const Problem& e) {
            listener.log(string("Problem z połączeniem: ") + e.what() + ". Próbuję dalej.");
            if (++errors >= 10) throw Stop("Zbyt wiele błędów połączenia z rzędu.");
            // Keeps the known end times, so one hiccup doesn't skip an auction
        }

        auto now = Clock::now();
        auto end = Clock::time_point::max();
        for (auto& [c, e] : ends) if (wanted.count(c) && e > now + TOO_LATE) end = std::min(end, e);
        bool known = end != Clock::time_point::max();
        auto fire = known ? end - Seconds(s.secondsBefore) : end;
        if (known && now >= fire) {
            fight(end);
            stop.wait(until(end + Seconds(5))); // Lets the site close the round before reading the new clock
            continue;
        }
        auto wake = now + (errors ? Millis(5000 * errors) : Millis(180000 + random() % 60000));
        if (known) wake = std::min(wake, fire - Seconds(20) > now ? fire - Seconds(20) : fire);
        stop.wait(until(wake));
    }
}

void Sniper::fight(Clock::time_point end) {
    std::set<Category> open; // Several can end together, like the hourly and the daily one
    for (auto& [c, e] : ends) if (std::chrono::abs(e - end) < Seconds(5)) open.insert(c);
    std::vector<Target> all;
    std::vector<string> names;
    for (auto& t : s.targets) if (open.count(t.category)) { all.push_back(t); names.push_back(t.name); }
    listener.log("Końcówka aukcji, licytuję: " + join(names));

    std::vector<Target> targets = all;
    std::map<string, long long> sent, seen;
    std::map<string, int> rejected;
    std::set<string> leading;
    auto drop = [&](const Target& t) { string key = t.key; targets.erase(std::remove_if(targets.begin(), targets.end(), [&](const Target& x) { return x.key == key; }), targets.end()); };

    while (!targets.empty() && Clock::now() < end - TOO_LATE) {
        Page page;
        try {
            page = client.load(open, stop);
        } catch (const Problem& e) {
            listener.log(string("Problem z połączeniem w końcówce: ") + e.what());
            continue;
        }
        if (newRound(page, open, end)) break;
        listener.page(page, ends);
        leading.clear();
        for (auto& t : all) if (auto item = find(page, t.key)) if (item->current > 0) seen[t.name] = item->current;

        for (const Target t : std::vector<Target>(targets)) {
            auto found = find(page, t.key);
            if (!found || found->current < 0) {
                listener.log(t.name + ": nie widzę ceny, pomijam");
                drop(t);
                continue;
            }
            Item item = *found;
            auto mine = sent.find(t.key);
            if ((item.own > 0 && item.own >= item.current) || (item.current > 0 && mine != sent.end() && item.current == mine->second)) {
                leading.insert(t.name);
                continue;
            }
            long long amount = item.current + s.step;
            string refused = refusal(t, amount, page.credits);
            if (!refused.empty()) {
                listener.log(t.name + ": " + refused);
                drop(t);
                continue;
            }
            if (s.dryRun) {
                listener.log("[PRÓBA] " + t.name + ": dałbym " + money(amount));
                drop(t);
                continue;
            }
            if (page.token.empty()) {
                listener.log(t.name + ": strona nie podała kodu potrzebnego do licytacji");
                break;
            }
            if (Clock::now() >= end - TOO_LATE) break;

            sent[t.key] = amount;
            Page answer;
            try {
                answer = client.bid(item, amount, page.token, stop);
            } catch (const Problem& e) {
                listener.log(t.name + ": nie wiem, czy stawka doszła (" + e.what() + "), sprawdzam");
                break; // The page tells whether we lead
            }
            if (answer.messageIsError) {
                sent.erase(t.key);
                listener.log(t.name + ": gra odrzuciła " + money(amount) + " - " + answer.message);
                if (++rejected[t.key] >= MAX_REJECTED) drop(t);
            } else {
                leading.insert(t.name);
                listener.log(t.name + ": wysłana stawka " + money(amount) + (answer.message.empty() ? "" : " - " + answer.message));
            }
            // Each bid uses up the page's code, so the next item needs a fresh one
            if (answer.token.empty() || answer.items.empty() || newRound(answer, open, end)) break;
            for (auto& old : page.items) if (!find(answer, old.key())) answer.items.push_back(old);
            if (answer.credits < 0) answer.credits = page.credits < 0 ? -1 : page.credits - amount;
            page = answer;
        }
        stop.wait(500);
    }

    std::vector<string> prices;
    for (auto& [name, price] : seen) prices.push_back(name + " " + money(price));
    if (!prices.empty()) listener.log("Ostatnie widziane stawki: " + join(prices));
    if (!s.dryRun) listener.log("Koniec rundy. Przy ostatnim sprawdzeniu prowadziłeś(-aś): " + (leading.empty() ? "nic" : join({leading.begin(), leading.end()})));
}

string Sniper::refusal(const Target& t, long long amount, long long credits) const {
    if (amount > t.max) return "trzeba by dać " + money(amount) + ", a Twój limit to " + money(t.max);
    if (credits < 0) return s.reserve > 0 ? "nie widzę stanu kredytów, więc nie ruszam rezerwy" : "";
    if (credits - amount < s.reserve) return "za mało kredytów (masz " + money(credits) + ")";
    return "";
}

static Clock::time_point nextMinute(int minute) {
    time_t now = time(nullptr);
    tm t;
    localtime_s(&t, &now);
    int left = (minute - t.tm_min) * 60 - t.tm_sec;
    return Clock::now() + Seconds(left > 0 ? left : left + 3600);
}

void Sniper::refresh() {
    Page page = client.load(wanted, stop);
    for (Category c : {HOUR, DAY, WEEK}) {
        auto left = page.timeLeft.find(c);
        if (left != page.timeLeft.end()) ends[c] = Clock::now() + left->second;
        else if (c == HOUR && s.hourEndMinute >= 0) ends[c] = nextMinute(s.hourEndMinute);
        else {
            ends.erase(c);
            if (wanted.count(c) && warnedNoClock.insert(c).second)
                listener.log(string("Nie mogę odczytać końca aukcji (") + LABELS[c] + "). " + (c == HOUR ? "Wpisz minutę końca ręcznie." : "Tej aukcji nie obstawię."));
        }
    }
    listener.page(page, ends);
}

}
