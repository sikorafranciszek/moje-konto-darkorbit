#include "flash_file.h"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <cstdio>
#include <memory>
#include <stdexcept>
#pragma comment(lib, "bcrypt.lib")

namespace flashFile {

// The same address and checksum DarkBot uses
static const wchar_t* HOST = L"host.darkbot.eu";
static const wchar_t* PATH = L"/uploads/DarkFlash_34_0_0_267.ocx";
static const char* SHA256 = "b0475512d5ad449dfa7d21b5a2645cb1711d2ce98b42c9fe000b5fbc0f8231bd";
static const size_t SIZE = 13849816;

struct Closer { void operator()(void* h) const { WinHttpCloseHandle(h); } };
using Handle = std::unique_ptr<void, Closer>;

static std::string checksum(const std::string& bytes) {
    BYTE hash[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR) bytes.data(), (ULONG) bytes.size(), hash, sizeof hash) < 0) return "";
    std::string out;
    char t[3];
    for (BYTE b : hash) { sprintf_s(t, "%02x", b); out += t; }
    return out;
}

void save(const std::string& bytes, const std::wstring& to) {
    if (bytes.size() != SIZE || checksum(bytes) != SHA256) throw std::runtime_error("Pobrany plik Flash nie jest tym, którego potrzeba, więc go nie zapisuję. Spróbuj później.");
    std::wstring temp = to + L".tmp";
    FILE* f = nullptr;
    bool ok = _wfopen_s(&f, temp.c_str(), L"wb") == 0 && f && fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    if (f) ok = fclose(f) == 0 && ok;
    if (ok && MoveFileExW(temp.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) return;
    DeleteFileW(temp.c_str());
    throw std::runtime_error("Nie udało się zapisać pliku Flash na dysku.");
}

void download(const std::wstring& to, const std::function<void(int percent)>& progress, int testPort) {
    Handle session(WinHttpOpen(L"MojeKontoDarkOrbit", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
    if (session) WinHttpSetTimeouts(session.get(), 10000, 10000, 20000, 20000);
    Handle connection(session ? WinHttpConnect(session.get(), testPort ? L"127.0.0.1" : HOST, testPort ? (INTERNET_PORT) testPort : INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr);
    Handle request(connection ? WinHttpOpenRequest(connection.get(), L"GET", PATH, nullptr, nullptr, nullptr, testPort ? 0 : WINHTTP_FLAG_SECURE) : nullptr);
    if (!request || !WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(request.get(), nullptr))
        throw std::runtime_error("Brak połączenia z serwerem DarkBota. Sprawdź internet albo antywirusa i spróbuj ponownie.");
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
    if (status != 200) throw std::runtime_error("Serwer DarkBota odpowiedział błędem " + std::to_string(status) + ". Spróbuj później.");
    std::string bytes;
    bytes.reserve(SIZE);
    std::string buffer(256 * 1024, 0);
    DWORD read = 0;
    int last = -1;
    BOOL ok;
    while ((ok = WinHttpReadData(request.get(), buffer.data(), (DWORD) buffer.size(), &read)) && read && bytes.size() <= SIZE) {
        bytes.append(buffer, 0, read);
        int percent = (int) (bytes.size() * 100 / SIZE);
        if (percent != last) progress(last = percent);
    }
    if (!ok) throw std::runtime_error("Pobieranie urwało się w połowie. Spróbuj ponownie.");
    save(bytes, to);
}

}
