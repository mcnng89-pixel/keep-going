// util.cpp — 公共工具实现（Win7+ 兼容）
#include "util.h"
#include <shlobj.h>
#include <shellapi.h>
#include <time.h>
#include <cstdio>

namespace kg {

static std::wstring s_logPath;

// ---------------- 字符串 ----------------
std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
std::string wideToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string u(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &u[0], n, nullptr, nullptr);
    return u;
}
std::wstring expandEnv(const std::wstring& s) {
    std::wstring out(s);
    for (;;) {
        size_t a = out.find(L'%');
        if (a == std::wstring::npos) break;
        size_t b = out.find(L'%', a + 1);
        if (b == std::wstring::npos) break;
        std::wstring name = out.substr(a + 1, b - a - 1);
        wchar_t buf[32768] = {0};
        DWORD n = GetEnvironmentVariableW(name.c_str(), buf, 32767);
        std::wstring val = (n > 0 && n < 32768) ? std::wstring(buf) : L"";
        out = out.substr(0, a) + val + out.substr(b + 1);
    }
    return out;
}
std::wstring trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}
std::wstring lower(const std::wstring& s) {
    std::wstring r = s;
    for (auto& c : r) c = towlower(c);
    return r;
}
bool iequals(const std::wstring& a, const std::wstring& b) { return lower(a) == lower(b); }
bool startsWith(const std::wstring& s, const std::wstring& p) {
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}
bool endsWith(const std::wstring& s, const std::wstring& p) {
    return s.size() >= p.size() && s.compare(s.size() - p.size(), p.size(), p) == 0;
}
std::wstring replaceAll(std::wstring s, const std::wstring& from, const std::wstring& to) {
    if (from.empty()) return s;
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::wstring::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}
std::vector<std::wstring> split(const std::wstring& s, wchar_t sep) {
    std::vector<std::wstring> v;
    size_t a = 0;
    for (;;) {
        size_t b = s.find(sep, a);
        if (b == std::wstring::npos) { v.push_back(s.substr(a)); break; }
        v.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return v;
}
std::wstring join(const std::vector<std::wstring>& parts, const std::wstring& sep) {
    std::wstring r;
    for (size_t i = 0; i < parts.size(); ++i) { if (i) r += sep; r += parts[i]; }
    return r;
}
std::wstring errMsg(DWORD code) {
    wchar_t* buf = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                             FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, code, 0, (LPWSTR)&buf, 0, nullptr);
    std::wstring r = buf ? std::wstring(buf, n) : L"未知错误";
    if (buf) LocalFree(buf);
    return trim(r);
}

// ---------------- 文件系统 ----------------
std::wstring exePath() {
    wchar_t buf[MAX_PATH + 1] = {0};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return buf;
}
std::wstring exeDir() { return parentDir(exePath()); }
bool fileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
bool dirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
bool readFile(const std::wstring& p, std::vector<unsigned char>& out) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz; sz.QuadPart = 0;
    GetFileSizeEx(h, &sz);
    if (sz.QuadPart > (1LL << 32)) { CloseHandle(h); return false; } // 拒绝超大文件
    out.resize((size_t)sz.QuadPart);
    DWORD done = 0;
    BOOL ok = ReadFile(h, out.empty() ? nullptr : out.data(), (DWORD)out.size(), &done, nullptr);
    CloseHandle(h);
    return ok && done == out.size();
}
bool writeFile(const std::wstring& p, const void* data, size_t len) {
    createDirs(parentDir(p));
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD done = 0;
    BOOL ok = WriteFile(h, data, (DWORD)len, &done, nullptr);
    CloseHandle(h);
    return ok && done == len;
}
bool appendFile(const std::wstring& p, const void* data, size_t len) {
    HANDLE h = CreateFileW(p.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    SetFilePointer(h, 0, nullptr, FILE_END);
    DWORD done = 0;
    BOOL ok = WriteFile(h, data, (DWORD)len, &done, nullptr);
    CloseHandle(h);
    return ok && done == len;
}
bool createDirs(const std::wstring& p) {
    if (p.empty()) return true;
    return SHCreateDirectoryExW(nullptr, p.c_str(), nullptr) == ERROR_SUCCESS || dirExists(p);
}
bool deleteFileQuiet(const std::wstring& p) {
    SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
    return DeleteFileW(p.c_str()) != FALSE;
}
bool removeDirRecursive(const std::wstring& dir) {
    if (!dirExists(dir)) return true;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        std::wstring full = dir + L"\\" + name;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ok &= removeDirRecursive(full);
        else ok &= deleteFileQuiet(full);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    SetFileAttributesW(dir.c_str(), FILE_ATTRIBUTE_NORMAL);
    return RemoveDirectoryW(dir.c_str()) != FALSE && ok;
}
std::wstring normalizePath(const std::wstring& p) {
    std::wstring r = replaceAll(p, L"/", L"\\");
    while (r.size() > 1 && r.back() == L'\\') r.pop_back();
    return r;
}
bool pathWithin(const std::wstring& root, const std::wstring& path) {
    std::wstring r = lower(normalizePath(root));
    std::wstring p = lower(normalizePath(path));
    if (p == r) return true;
    return p.size() > r.size() && startsWith(p, r) && p[r.size()] == L'\\';
}
std::wstring tempDir(const std::wstring& sub) {
    wchar_t buf[MAX_PATH] = {0};
    GetTempPathW(MAX_PATH, buf);
    std::wstring d = combine(buf, sub);
    createDirs(d);
    return d;
}
unsigned long long fileSizeOf(const std::wstring& p) {
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fa)) return 0;
    return ((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
}
bool copyFileOver(const std::wstring& from, const std::wstring& to) {
    createDirs(parentDir(to));
    return CopyFileW(from.c_str(), to.c_str(), FALSE) != FALSE;
}
std::wstring parentDir(const std::wstring& p) {
    std::wstring n = normalizePath(p);
    size_t pos = n.find_last_of(L'\\');
    if (pos == std::wstring::npos) return L"";
    std::wstring r;
    if (pos == 2 && n[1] == L':') r = n.substr(0, 3); // C:\
    else r = n.substr(0, pos);
    return r;
}
std::wstring fileNameOf(const std::wstring& p) {
    std::wstring n = normalizePath(p);
    size_t pos = n.find_last_of(L'\\');
    return pos == std::wstring::npos ? n : n.substr(pos + 1);
}
std::wstring combine(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    if (b.size() >= 2 && b[1] == L':') return b;
    std::wstring r = normalizePath(a);
    if (r.back() != L'\\') r += L'\\';
    return r + (startsWith(b, L"\\") ? b.substr(1) : b);
}
std::wstring resolvePath(const std::wstring& base, const std::string& spec) {
    if (spec.empty()) return base;
    std::wstring w = replaceAll(utf8ToWide(spec), L"%INSTALLDIR%", base);
    w = replaceAll(expandEnv(w), L"/", L"\\");
    if (w.size() >= 2 && w[1] == L':') return normalizePath(w);
    return combine(base, w);
}

// ---------------- 进程 ----------------
ProcResult runCapture(const std::wstring& exe, const std::wstring& args,
                      const std::wstring& cwd, DWORD timeoutMs) {
    ProcResult r;
    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return r;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    std::wstring cmdline = L"\"" + exe + L"\" " + args;
    std::vector<wchar_t> cmd(cmdline.begin(), cmdline.end());
    cmd.push_back(0);
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr; si.hStdError = wr; si.hStdInput = nullptr;
    PROCESS_INFORMATION pi = {0};
    BOOL ok = CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr,
                             cwd.empty() ? nullptr : cwd.c_str(), &si, &pi);
    CloseHandle(wr);
    if (!ok) { CloseHandle(rd); return r; }

    DWORD wait = WaitForSingleObject(pi.hProcess, timeoutMs);
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(pi.hProcess, 1);
        r.timedOut = true;
    } else {
        GetExitCodeProcess(pi.hProcess, &r.exitCode);
    }
    // 读取输出（进程结束或超时后一次性读完）
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n > 0) r.out.append(buf, n);
    CloseHandle(rd);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return r;
}
bool launchDetached(const std::wstring& exe, const std::wstring& args, const std::wstring& cwd) {
    SHELLEXECUTEINFOW sei = { sizeof(sei) };
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"open";
    sei.lpFile = exe.c_str();
    sei.lpParameters = args.empty() ? nullptr : args.c_str();
    sei.lpDirectory = cwd.empty() ? nullptr : cwd.c_str();
    sei.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&sei)) return false;
    if (sei.hProcess) CloseHandle(sei.hProcess);
    return true;
}

// ---------------- 版本 ----------------
SemVer parseVersion(const std::string& s) {
    SemVer v;
    std::string t = s;
    while (!t.empty() && (t[0] == 'v' || t[0] == 'V' || t[0] == ' ')) t.erase(t.begin());
    size_t dash = t.find('-');
    if (dash != std::string::npos) { v.pre = t.substr(dash + 1); t = t.substr(0, dash); }
    int nums[3] = {0, 0, 0};
    size_t pos = 0;
    for (int i = 0; i < 3; ++i) {
        size_t dot = t.find('.', pos);
        std::string part = t.substr(pos, dot == std::string::npos ? std::string::npos : dot - pos);
        if (part.empty()) break;
        bool digits = !part.empty();
        for (char c : part) if (c < '0' || c > '9') digits = false;
        if (!digits) return v;
        nums[i] = atoi(part.c_str());
        if (dot == std::string::npos) break;
        pos = dot + 1;
        if (i == 2) return v; // 多余段位忽略
    }
    v.major = nums[0]; v.minor = nums[1]; v.patch = nums[2];
    v.valid = true;
    return v;
}
int compareVersion(const SemVer& a, const SemVer& b) {
    if (a.major != b.major) return a.major < b.major ? -1 : 1;
    if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
    if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
    if (a.pre.empty() && !b.pre.empty()) return 1;
    if (!a.pre.empty() && b.pre.empty()) return -1;
    return a.pre.compare(b.pre);
}

std::string windowsVersionId() {
    DWORD major = 0, minor = 0, build = 0;
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    typedef LONG(WINAPI * RtlGetVersionFn)(RTL_OSVERSIONINFOW*);
    RtlGetVersionFn fn = (RtlGetVersionFn)(ntdll ? (void*)GetProcAddress(ntdll, "RtlGetVersion") : nullptr);
    bool ok = false;
    RTL_OSVERSIONINFOW oi = {0};
    oi.dwOSVersionInfoSize = sizeof(oi);
    if (fn) {
        oi.dwOSVersionInfoSize = sizeof(oi);
        ok = fn(&oi) == 0;
        if (ok) { major = oi.dwMajorVersion; minor = oi.dwMinorVersion; build = oi.dwBuildNumber; }
    }
    if (!ok) {
        OSVERSIONINFOW o2 = {0};
        o2.dwOSVersionInfoSize = sizeof(o2);
        if (GetVersionExW(&o2)) { major = o2.dwMajorVersion; minor = o2.dwMinorVersion; build = o2.dwBuildNumber; ok = true; }
    }
    if (!ok) return "other";
    if (major == 6 && minor == 1) return "windows7";
    if (major == 6 && minor == 2) return "windows8";
    if (major == 6 && minor == 3) return "windows8.1";
    if (major == 10 && build >= 22000) return "windows11";
    if (major == 10) return "windows10";
    return "other";
}

// ---------------- 注册表 ----------------
HKEY parseRoot(const std::wstring& spec, std::wstring& rest) {
    std::wstring s = lower(spec);
    if (startsWith(s, L"hkcu\\")) { rest = spec.substr(5); return HKEY_CURRENT_USER; }
    if (startsWith(s, L"hklm\\"))  { rest = spec.substr(5); return HKEY_LOCAL_MACHINE; }
    rest = spec;
    return HKEY_CURRENT_USER;
}
std::wstring regReadString(HKEY root, const std::wstring& sub, const std::wstring& name) {
    HKEY k = nullptr;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return L"";
    wchar_t buf[1024] = {0};
    DWORD type = 0, size = sizeof(buf);
    LSTATUS st = RegQueryValueExW(k, name.c_str(), nullptr, &type, (LPBYTE)buf, &size);
    RegCloseKey(k);
    if (st != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return L"";
    return buf;
}
bool regWriteString(HKEY root, const std::wstring& sub, const std::wstring& name, const std::wstring& value) {
    HKEY k = nullptr;
    DWORD disp = 0;
    if (RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, &disp) != ERROR_SUCCESS) return false;
    LSTATUS st = RegSetValueExW(k, name.c_str(), 0, REG_SZ, (const BYTE*)value.c_str(),
                                (DWORD)((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(k);
    return st == ERROR_SUCCESS;
}
bool regDeleteKey(HKEY root, const std::wstring& sub) {
    return RegDeleteKeyW(root, sub.c_str()) == ERROR_SUCCESS || RegDeleteKeyW(root, sub.c_str()) == ERROR_FILE_NOT_FOUND;
}

// ---------------- 其他 ----------------
std::string randomToken(int len) {
    static const char* tbl = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    std::string s;
    s.reserve(len);
    for (int i = 0; i < len; ++i) s += tbl[rand() % 62];
    return s;
}
std::wstring fmtTime() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t buf[64];
    swprintf(buf, 64, L"%04d-%02d-%02dT%02d:%02d:%02d", st.wYear, st.wMonth, st.wDay,
             st.wHour, st.wMinute, st.wSecond);
    return buf;
}
unsigned long long nowMs() { return (unsigned long long)GetTickCount64(); }

std::wstring logPath() {
    if (s_logPath.empty()) {
        wchar_t buf[MAX_PATH] = {0};
        GetTempPathW(MAX_PATH, buf);
        s_logPath = std::wstring(buf) + L"KeepGoing_Setup.log";
    }
    return s_logPath;
}
void logLine(const std::wstring& s) {
    std::wstring line = L"[" + fmtTime() + L"] " + s + L"\r\n";
    appendFile(logPath(), line.data(), line.size() * sizeof(wchar_t));
}

} // namespace kg
