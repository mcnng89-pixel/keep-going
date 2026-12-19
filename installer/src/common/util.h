// Keep Going Installer / Uninstaller — 公共工具层
// 仅使用 Windows 7 及以上均存在的 API。
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>

namespace kg {

// ---------------- 字符串 ----------------
std::wstring utf8ToWide(const std::string& s);
std::string  wideToUtf8(const std::wstring& s);
std::wstring expandEnv(const std::wstring& s);          // 展开 %VAR%
std::wstring trim(const std::wstring& s);
std::wstring lower(const std::wstring& s);
bool iequals(const std::wstring& a, const std::wstring& b);
bool startsWith(const std::wstring& s, const std::wstring& p);
bool endsWith(const std::wstring& s, const std::wstring& p);
std::wstring replaceAll(std::wstring s, const std::wstring& from, const std::wstring& to);
std::vector<std::wstring> split(const std::wstring& s, wchar_t sep);
std::wstring join(const std::vector<std::wstring>& parts, const std::wstring& sep);
std::wstring errMsg(DWORD code);                        // FormatMessage

// ---------------- 文件系统 ----------------
std::wstring exePath();
std::wstring exeDir();
bool fileExists(const std::wstring& p);
bool dirExists(const std::wstring& p);
bool readFile(const std::wstring& p, std::vector<unsigned char>& out);
bool writeFile(const std::wstring& p, const void* data, size_t len);
bool appendFile(const std::wstring& p, const void* data, size_t len);
bool createDirs(const std::wstring& p);                 // 递归创建
bool deleteFileQuiet(const std::wstring& p);
bool removeDirRecursive(const std::wstring& dir);       // 完整递归删除（仅用于临时目录/自建目录）
bool pathWithin(const std::wstring& root, const std::wstring& path);
std::wstring tempDir(const std::wstring& sub);          // %TEMP%\sub（不存在则创建）
unsigned long long fileSizeOf(const std::wstring& p);
bool copyFileOver(const std::wstring& from, const std::wstring& to);
std::wstring parentDir(const std::wstring& p);
std::wstring fileNameOf(const std::wstring& p);
std::wstring combine(const std::wstring& a, const std::wstring& b);
std::wstring normalizePath(const std::wstring& p);      // 反斜杠统一、去掉尾部斜杠
// 解析相对/占位路径：展开 %INSTALLDIR%（=base）与 %VAR%；绝对路径原样返回，相对路径拼到 base 后
std::wstring resolvePath(const std::wstring& base, const std::string& spec);

// ---------------- 进程 ----------------
struct ProcResult { DWORD exitCode = 0; std::string out; bool timedOut = false; };
// 运行命令并捕获 stdout（UTF-8 返回）
ProcResult runCapture(const std::wstring& exe, const std::wstring& args,
                      const std::wstring& cwd, DWORD timeoutMs);
// 分离启动（安装完成后打开 Keep Going）
bool launchDetached(const std::wstring& exe, const std::wstring& args, const std::wstring& cwd);

// ---------------- 版本（轻量 semver） ----------------
struct SemVer { int major = 0, minor = 0, patch = 0; std::string pre; bool valid = false; };
SemVer parseVersion(const std::string& s);              // 容忍前导 'v'
int compareVersion(const SemVer& a, const SemVer& b);   // -1 / 0 / 1

// ---------------- 系统版本 ----------------
// 返回 windows7 / windows8 / windows8.1 / windows10 / windows11 / other
// 使用 RtlGetVersion（不受兼容清单影响），Win11 按 build >= 22000 区分
std::string windowsVersionId();

// ---------------- 注册表 ----------------
HKEY parseRoot(const std::wstring& spec, std::wstring& rest); // "HKCU\A\B" → HKEY_CURRENT_USER + "A\B"
std::wstring regReadString(HKEY root, const std::wstring& sub, const std::wstring& name);
bool regWriteString(HKEY root, const std::wstring& sub, const std::wstring& name, const std::wstring& value);
bool regDeleteKey(HKEY root, const std::wstring& sub);

// ---------------- 其他 ----------------
std::string randomToken(int len);                       // 随机字母数字
std::wstring fmtTime();                                 // 本地时间 ISO 风格
unsigned long long nowMs();
void logLine(const std::wstring& s);                    // 追加写日志文件
std::wstring logPath();

} // namespace kg
