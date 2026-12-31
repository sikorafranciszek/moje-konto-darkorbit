#include "update.h"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")

namespace update {

static const wchar_t* HOST = L"github.com";
static const std::wstring RELEASES = L"/sikorafranciszek/moje-konto-darkorbit/releases/";
static const char* PRODUCT = "moje-konto-darkorbit 1"; // The name of the repository. The first line, so nothing signed for another purpose fits
static const size_t MOST = 30 * 1024 * 1024;

// The public half of the key made by tools/new_key.ps1
static const char* KEY = "0a77284c3498884d9e8160f008d7ec9fd84aee4b65c4fd401ec908c20b95f2c2d1a0fea221d543ba5c7285548a50b187fea2ee5781b0090a396b328a0efc4ae0";

static std::vector<int> numbers(const std::string& version) {
    std::vector<int> out{0};
    for (char c : version) {
        if (c == '.') out.push_back(0);
        else if (c >= '0' && c <= '9' && out.back() < 100000) out.back() = out.back() * 10 + c - '0';
        else return {};
    }
    return out;
}

bool newer(const std::string& a, const std::string& b) {
    auto x = numbers(a), y = numbers(b);
    if (x.empty() || y.empty()) return false;
    x.resize(4);
    y.resize(4);
    return x > y;
}

static std::string sha256(const std::string& bytes) {
    std::string hash(32, 0);
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR) bytes.data(), (ULONG) bytes.size(), (PUCHAR) hash.data(), 32) < 0) throw std::runtime_error("Windows nie policzył sumy kontrolnej");
    return hash;
}

static std::string hex(const std::string& bytes) {
    std::string out;
    char t[3];
    for (unsigned char b : bytes) { sprintf_s(t, "%02x", b); out += t; }
    return out;
}

static bool signedByUs(const std::string& text, const std::string& signature) {
    struct { BCRYPT_ECCKEY_BLOB head; BYTE point[64]; } blob = {{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32}};
    for (int i = 0; i < 64; i++) { char t[3] = {KEY[i * 2], KEY[i * 2 + 1]}; blob.point[i] = (BYTE) strtoul(t, nullptr, 16); }
    BCRYPT_KEY_HANDLE key = nullptr;
    if (signature.size() != 64 || BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, (PUCHAR) &blob, sizeof blob, 0) < 0) return false;
    std::string hash = sha256(text);
    bool ok = BCryptVerifySignature(key, nullptr, (PUCHAR) hash.data(), 32, (PUCHAR) signature.data(), 64, 0) == 0;
    BCryptDestroyKey(key);
    return ok;
}

// Lines: product, version, sha256 of the program, its size, signature of the lines before
Release readSigned(const std::string& text) {
    std::vector<std::string> line;
    size_t from = 0;
    for (size_t at; line.size() < 5 && (at = text.find('\n', from)) != std::string::npos; from = at + 1) line.push_back(text.substr(from, at - from));
    if (line.size() < 5 || line[0] != PRODUCT) throw std::runtime_error("Opis aktualizacji jest uszkodzony");
    std::string before = line[0] + "\n" + line[1] + "\n" + line[2] + "\n" + line[3] + "\n", signature(256, 0);
    DWORD size = (DWORD) signature.size();
    if (!CryptStringToBinaryA(line[4].c_str(), 0, CRYPT_STRING_BASE64, (BYTE*) signature.data(), &size, nullptr, nullptr)) size = 0;
    signature.resize(size);
    if (!signedByUs(before, signature)) throw std::runtime_error("Aktualizacja nie ma właściwego podpisu");
    Release r;
    r.version = line[1];
    r.sha256 = line[2];
    r.size = strtoull(line[3].c_str(), nullptr, 10);
    if (numbers(r.version).empty() || r.sha256.size() != 64 || !r.size || r.size > MOST) throw std::runtime_error("Opis aktualizacji jest uszkodzony");
    return r;
}

struct Closer { void operator()(void* h) const { WinHttpCloseHandle(h); } };
using Handle = std::unique_ptr<void, Closer>;

static std::string download(const std::wstring& path, size_t most, int testPort) { // Empty if it isn't there
    Handle session(WinHttpOpen(L"MojeKontoDarkOrbit", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
    if (session) WinHttpSetTimeouts(session.get(), 5000, 5000, 8000, 8000);
    Handle connection(session ? WinHttpConnect(session.get(), testPort ? L"127.0.0.1" : HOST, testPort ? (INTERNET_PORT) testPort : INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr);
    Handle request(connection ? WinHttpOpenRequest(connection.get(), L"GET", (RELEASES + path).c_str(), nullptr, nullptr, nullptr, testPort ? 0 : WINHTTP_FLAG_SECURE) : nullptr);
    if (!request || !WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(request.get(), nullptr)) throw std::runtime_error("Brak połączenia z GitHubem");
    DWORD status = 0, size = sizeof status;
    WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
    if (status == 404) return "";
    if (status != 200) throw std::runtime_error("GitHub odpowiedział błędem " + std::to_string(status));
    std::string out, buffer(65536, 0);
    DWORD read = 0;
    BOOL ok;
    while ((ok = WinHttpReadData(request.get(), buffer.data(), (DWORD) buffer.size(), &read)) && read && out.size() <= most) out.append(buffer, 0, read);
    if (!ok || out.size() > most) throw std::runtime_error("Pobieranie aktualizacji się nie udało");
    return out;
}

Release get(const std::string& current, int testPort) {
    std::string text = download(L"latest/download/update.txt", 4096, testPort);
    if (text.empty()) return {}; // A release from before updates
    Release r = readSigned(text);
    if (!newer(r.version, current)) return {};
    r.program = download(L"download/v" + std::wstring(r.version.begin(), r.version.end()) + L"/MYDO.exe", MOST, testPort);
    if (r.program.size() != r.size || hex(sha256(r.program)) != r.sha256) throw std::runtime_error("Pobrana aktualizacja jest uszkodzona");
    return r;
}

static std::wstring self() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return path;
}

void install(const std::string& program) {
    std::wstring now = self(), old = now + L".old", fresh = now + L".new";
    FILE* f = nullptr;
    bool ok = _wfopen_s(&f, fresh.c_str(), L"wb") == 0 && f && fwrite(program.data(), 1, program.size(), f) == program.size();
    if (f) ok = fclose(f) == 0 && ok;
    // A running program can't be written over, but it can be renamed
    if (ok) ok = MoveFileExW(now.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (ok && !MoveFileExW(fresh.c_str(), now.c_str(), 0)) {
        MoveFileExW(old.c_str(), now.c_str(), 0);
        ok = false;
    }
    if (ok) return;
    DeleteFileW(fresh.c_str());
    throw std::runtime_error("Nie udało się podmienić programu na dysku");
}

void removeOld() {
    std::wstring old = self() + L".old";
    for (int i = 0; i < 40 && GetFileAttributesW(old.c_str()) != INVALID_FILE_ATTRIBUTES && !DeleteFileW(old.c_str()); i++) Sleep(500);
}

}
