#include "remember.h"
#include <windows.h>
#include <dpapi.h>
#include <cstdio>
#pragma comment(lib, "crypt32.lib")

namespace remember {

static const wchar_t* PURPOSE = L"Moje konto DarkOrbit"; // Its name before MYDO, stays for logins that are kept already

bool save(const std::wstring& file, const std::string& server, const std::string& sid) {
    std::string text = server + "|" + sid;
    DATA_BLOB in = {(DWORD) text.size(), (BYTE*) text.data()}, out = {};
    BOOL ok = CryptProtectData(&in, PURPOSE, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out);
    SecureZeroMemory(text.data(), text.size());
    if (!ok) return false;
    FILE* f = nullptr;
    ok = _wfopen_s(&f, file.c_str(), L"wb") == 0 && f && fwrite(out.pbData, 1, out.cbData, f) == out.cbData;
    if (f) ok = fclose(f) == 0 && ok;
    LocalFree(out.pbData);
    if (!ok) DeleteFileW(file.c_str());
    return ok;
}

bool load(const std::wstring& file, std::string& server, std::string& sid) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, file.c_str(), L"rb") || !f) return false;
    std::string bytes(4096, 0);
    bytes.resize(fread(bytes.data(), 1, bytes.size(), f));
    fclose(f);
    DATA_BLOB in = {(DWORD) bytes.size(), (BYTE*) bytes.data()}, out = {};
    if (bytes.empty() || !CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    std::string text((char*) out.pbData, out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    size_t bar = text.find('|');
    if (bar == std::string::npos) return false;
    server = text.substr(0, bar);
    sid = text.substr(bar + 1);
    SecureZeroMemory(text.data(), text.size());
    return true;
}

void forget(const std::wstring& file) { DeleteFileW(file.c_str()); }

}
