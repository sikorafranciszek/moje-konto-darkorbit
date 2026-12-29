#include "game_page.h"
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <vector>

static bool alnum(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

bool validServer(const std::string& s) { return !s.empty() && s.size() <= 12 && std::all_of(s.begin(), s.end(), alnum); }
bool validSid(const std::string& s) { return s.size() >= 16 && s.size() <= 64 && std::all_of(s.begin(), s.end(), alnum); }

static void appendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) out += (char) cp;
    else if (cp < 0x800) { out += (char) (0xC0 | cp >> 6); out += (char) (0x80 | (cp & 63)); }
    else if (cp < 0x10000) { out += (char) (0xE0 | cp >> 12); out += (char) (0x80 | (cp >> 6 & 63)); out += (char) (0x80 | (cp & 63)); }
    else { out += (char) (0xF0 | cp >> 18); out += (char) (0x80 | (cp >> 12 & 63)); out += (char) (0x80 | (cp >> 6 & 63)); out += (char) (0x80 | (cp & 63)); }
}

static std::string encode(const std::string& text) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (alnum((char) c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char) c;
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

// Reader for the one-level objects in the page
class Json {
public:
    Json(const std::string& text, size_t pos) : text(text), pos(pos) {}
    char peek() {
        while (pos < text.size() && isspace((unsigned char) text[pos])) pos++;
        if (pos >= text.size()) throw std::runtime_error("Strona gry urwała się w połowie");
        return text[pos];
    }
    bool take(char c) { if (peek() != c) return false; pos++; return true; }
    std::string string() {
        if (!take('"')) throw std::runtime_error("Nie rozumiem danych na stronie gry");
        std::string out;
        while (true) {
            char c = next();
            if (c == '"') return out;
            if (c != '\\') { out += c; continue; }
            c = next();
            if (c == 'u') {
                unsigned cp = unit();
                if (cp >= 0xD800 && cp < 0xDC00 && next() == '\\' && next() == 'u') cp = 0x10000 + ((cp - 0xD800) << 10) + (unit() - 0xDC00);
                appendUtf8(out, cp);
            } else out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
        }
    }
    std::string value() {
        if (peek() == '"') return string();
        std::string out;
        int depth = 0;
        while (true) {
            char c = peek();
            if (depth == 0 && (c == ',' || c == '}')) return out;
            if (c == '[' || c == '{') depth++;
            if (c == ']' || c == '}') depth--;
            out += next();
        }
    }
    size_t at() const { return pos; }
private:
    char next() { if (pos >= text.size()) throw std::runtime_error("Strona gry urwała się w połowie"); return text[pos++]; }
    unsigned unit() { unsigned v = 0; for (int i = 0; i < 4; i++) { char c = next(); v = v * 16 + (c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return v; }
    const std::string& text;
    size_t pos;
};

static std::vector<std::pair<std::string, std::string>> object(Json& json) {
    std::vector<std::pair<std::string, std::string>> out;
    if (!json.take('{')) throw std::runtime_error("Nie rozumiem danych na stronie gry");
    if (json.take('}')) return out;
    do {
        std::string key = json.string();
        if (!json.take(':')) throw std::runtime_error("Nie rozumiem danych na stronie gry");
        out.emplace_back(key, json.value());
    } while (json.take(','));
    if (!json.take('}')) throw std::runtime_error("Nie rozumiem danych na stronie gry");
    return out;
}

GameStart parseGamePage(const std::string& html) {
    size_t call = html.find("flashembed(");
    size_t start = call == std::string::npos ? call : html.find('{', call);
    if (start == std::string::npos) throw std::runtime_error("Na stronie nie ma gry. Możliwe, że gra pokazuje captchę lub komunikat - otwórz mapę w przeglądarce.");
    Json json(html, start);

    GameStart result;
    for (auto& [key, value] : object(json)) {
        if (key == "src") result.movie = value;
        if (key == "base") result.base = value;
    }
    if (result.movie.rfind("//", 0) == 0) result.movie = "https:" + result.movie;
    if (result.movie.rfind("https://", 0) != 0) throw std::runtime_error("Strona gry nie podała adresu gry");
    if (!json.take(',')) throw std::runtime_error("Strona gry nie podała danych startowych");

    bool display = false;
    for (auto& [key, value] : object(json)) {
        if (key == "userID") result.userId = atoi(value.c_str());
        if (key == "autoStartEnabled") value = "1"; // Don't wait for a click on start
        if (key == "display2d") { value = "1"; display = true; } // 1 is 3D, 2D stays black on this computer
        result.flashVars += (result.flashVars.empty() ? "" : "&") + encode(key) + "=" + encode(value);
    }
    if (!display) result.flashVars += "&display2d=1";
    return result;
}

struct Closer { void operator()(void* h) const { WinHttpCloseHandle(h); } };
using Handle = std::unique_ptr<void, Closer>;

GameStart openGame(const std::string& server, const std::string& sid) {
    if (!validServer(server)) throw std::runtime_error("Serwer wpisz tak: gbl6");
    if (!validSid(sid)) throw std::runtime_error("SID jest niepełny lub ma niedozwolone znaki");

    std::wstring host = std::wstring(server.begin(), server.end()) + L".darkorbit.com";
    Handle session(WinHttpOpen(L"BigpointClient/1.6.7", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
    if (session) WinHttpSetTimeouts(session.get(), 10000, 10000, 15000, 20000);
    Handle connection(session ? WinHttpConnect(session.get(), host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr);
    Handle request(connection ? WinHttpOpenRequest(connection.get(), L"GET", L"/indexInternal.es?action=internalMapRevolution",
            nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr);
    if (!request) throw std::runtime_error("Nie udało się przygotować połączenia");

    // The session only goes to this host, so don't follow redirects or let cookies be added
    DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
    WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off);
    std::wstring cookie = L"Cookie: dosid=" + std::wstring(sid.begin(), sid.end());
    if (!WinHttpSendRequest(request.get(), cookie.c_str(), (DWORD) -1, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(request.get(), nullptr))
        throw std::runtime_error("Brak połączenia z serwerem gry");

    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
    if (status >= 300 && status < 400) throw std::runtime_error("SID jest nieaktualny albo od innego serwera");
    if (status != 200) throw std::runtime_error("Serwer gry odpowiedział błędem " + std::to_string(status));

    std::string html;
    char buffer[8192];
    DWORD read;
    while (WinHttpReadData(request.get(), buffer, sizeof buffer, &read) && read) {
        html.append(buffer, read);
        if (html.size() > 4 * 1024 * 1024) break;
    }
    GameStart game = parseGamePage(html);
    if (game.base.rfind("https://", 0) != 0) game.base = "https://" + server + ".darkorbit.com/";
    return game;
}
