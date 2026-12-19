// node_env.cpp
#include "node_env.h"
#include "../common/sha256.h"

#define MINIZ_NO_STDIO
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#include "../../third_party/miniz.h"

namespace kg {

bool NodeEnv::verify(const std::wstring& nodeExe, std::string& versionOut) {
    if (!fileExists(nodeExe)) return false;
    ProcResult r = runCapture(nodeExe, L"--version", L"", 15000);
    if (r.timedOut) return false;
    std::string line = r.out;
    size_t nl = line.find_first_of("\r\n");
    if (nl != std::string::npos) line = line.substr(0, nl);
    SemVer v = parseVersion(line);
    if (!v.valid) return false;
    versionOut = line;
    if (!versionOut.empty() && (versionOut[0] == 'v' || versionOut[0] == 'V')) versionOut.erase(versionOut.begin());
    return true;
}

std::wstring NodeEnv::exeInDir(const std::wstring& dir) {
    return combine(dir, L"node.exe");
}

const NodeOsRule& NodeEnv::selectRule(const RuntimeConfig& rt, const std::string& osId) {
    for (auto& kv : rt.osMap) {
        if (kv.first == osId) return kv.second;
    }
    return rt.defaultRule;
}

bool NodeEnv::versionInRule(const std::string& version, const NodeOsRule& rule) {
    SemVer v = parseVersion(version);
    if (!v.valid) return false;
    if (compareVersion(v, parseVersion(rule.minVersion)) < 0) return false;
    if (!rule.maxVersion.empty() && compareVersion(v, parseVersion(rule.maxVersion)) >= 0) return false;
    return true;
}

bool NodeEnv::detectSystem(const RuntimeConfig& rt, NodeInfo& out) {
    for (auto& method : rt.checkOrder) {
        if (method == "path") {
            wchar_t buf[MAX_PATH + 1] = {0};
            DWORD n = SearchPathW(nullptr, L"node.exe", nullptr, MAX_PATH, buf, nullptr);
            if (n > 0 && n <= MAX_PATH) {
                std::string ver;
                if (verify(buf, ver)) {
                    out.found = true; out.exePath = buf; out.version = ver; out.source = "path";
                    return true;
                }
            }
        } else if (method == "registry") {
            struct Rk { HKEY root; const wchar_t* sub; DWORD flag; };
            const Rk keys[] = {
                { HKEY_LOCAL_MACHINE, L"Software\\Node.js", KEY_WOW64_64KEY | KEY_READ },
                { HKEY_LOCAL_MACHINE, L"Software\\Node.js", KEY_WOW64_32KEY | KEY_READ },
                { HKEY_CURRENT_USER,  L"Software\\Node.js", KEY_READ },
            };
            for (auto& k : keys) {
                HKEY h = nullptr;
                if (RegOpenKeyExW(k.root, k.sub, 0, k.flag, &h) == ERROR_SUCCESS) {
                    wchar_t buf[1024] = {0};
                    DWORD type = 0, size = sizeof(buf);
                    if (RegQueryValueExW(h, L"InstallPath", nullptr, &type, (LPBYTE)buf, &size) == ERROR_SUCCESS) {
                        std::wstring exe = combine(buf, L"node.exe");
                        std::string ver;
                        if (verify(exe, ver)) {
                            out.found = true; out.exePath = exe; out.version = ver; out.source = "registry";
                            RegCloseKey(h);
                            return true;
                        }
                    }
                    RegCloseKey(h);
                }
            }
        } else if (method == "commonDirs") {
            const wchar_t* vars[] = { L"%ProgramFiles%\\nodejs\\node.exe",
                                      L"%ProgramFiles(x86)%\\nodejs\\node.exe",
                                      L"%ProgramW6432%\\nodejs\\node.exe",
                                      L"%LOCALAPPDATA%\\Programs\\nodejs\\node.exe" };
            for (auto* v : vars) {
                std::wstring exe = expandEnv(v);
                std::string ver;
                if (verify(exe, ver)) {
                    out.found = true; out.exePath = exe; out.version = ver; out.source = "commonDirs";
                    return true;
                }
            }
        }
    }
    out.found = false;
    return false;
}

bool NodeEnv::unpackDist(const std::wstring& nodeZipPath, const std::wstring& destDir,
                         const std::function<void(double)>& cb,
                         std::vector<std::string>* fileList) {
    std::vector<unsigned char> data;
    if (!readFile(nodeZipPath, data)) return false;
    mz_zip_archive z;
    memset(&z, 0, sizeof(z));
    if (!mz_zip_reader_init_mem(&z, data.data(), data.size(), 0)) return false;

    size_t n = mz_zip_reader_get_num_files(&z);
    unsigned long long total = 0;
    for (size_t i = 0; i < n; ++i) {
        mz_zip_archive_file_stat st;
        if (mz_zip_reader_file_stat(&z, (mz_uint)i, &st) && !mz_zip_reader_is_file_a_directory(&z, (mz_uint)i))
            total += st.m_uncomp_size;
    }
    unsigned long long done = 0;
    bool ok = true;
    for (size_t i = 0; i < n && ok; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&z, (mz_uint)i, &st)) { ok = false; break; }
        if (mz_zip_reader_is_file_a_directory(&z, (mz_uint)i)) continue;
        std::string name = st.m_filename ? st.m_filename : "";
        // 去掉首层目录（node-vX-win-x64/）
        size_t slash = name.find('/');
        std::string rel = (slash == std::string::npos) ? name : name.substr(slash + 1);
        if (rel.empty()) continue;
        std::wstring dest = combine(destDir, replaceAll(utf8ToWide(rel), L"/", L"\\"));
        size_t size = 0;
        void* p = mz_zip_reader_extract_to_heap(&z, (mz_uint)i, &size, 0);
        if (!p) { ok = false; break; }
        bool w = writeFile(dest, p, size);
        mz_free(p);
        if (!w) { ok = false; break; }
        done += st.m_uncomp_size;
        if (fileList) {
            std::string reln = rel;
            for (auto& ch : reln) if (ch == '/') ch = '\\';
            fileList->push_back(reln);
        }
        if (cb) cb(total ? (double)done / (double)total : 1.0);
    }
    mz_zip_reader_end(&z);
    return ok;
}

std::string NodeEnv::fileListHash(const std::wstring& baseDir, const std::vector<std::string>& fileList) {
    Sha256 agg;
    for (auto& f : fileList) {
        std::wstring full = combine(baseDir, utf8ToWide(f));
        std::string h = Sha256::ofFile(full);
        std::string line = f + "|" + std::to_string(fileSizeOf(full)) + "|" + h;
        agg.update(line.data(), line.size());
    }
    unsigned char d[32];
    agg.final(d);
    return Sha256::hex(d, 32);
}

} // namespace kg
