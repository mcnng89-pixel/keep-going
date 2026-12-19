// install_record.cpp
#include "install_record.h"
#include "../common/sha256.h"
#include "../../third_party/json.hpp"

namespace kg {

using Json = nlohmann::json;

std::wstring InstallRecord::recordDirOf(const std::wstring& installDir, const std::string& recordDirName) {
    return combine(installDir, utf8ToWide(recordDirName));
}
std::wstring InstallRecord::recordPathOf(const std::wstring& installDir, const std::string& recordDirName) {
    return combine(recordDirOf(installDir, recordDirName), L"install-record.json");
}

bool InstallRecord::loadFrom(const std::wstring& installDir, const std::string& recordDirName) {
    std::wstring p = recordPathOf(installDir, recordDirName);
    std::vector<unsigned char> data;
    if (!readFile(p, data)) return false;
    bool ok = false;
    *this = fromJson(std::string((const char*)data.data(), data.size()), &ok);
    return ok;
}

bool InstallRecord::saveTo(const std::wstring& installDir, const std::string& recordDirName) const {
    std::string s = toJson();
    std::wstring dir = recordDirOf(installDir, recordDirName);
    return writeFile(recordPathOf(installDir, recordDirName), s.data(), s.size());
}

std::string InstallRecord::toJson() const {
    Json j;
    j["schemaVersion"] = schemaVersion;
    j["appName"] = appName;
    j["appVersion"] = appVersion;
    j["installerVersion"] = installerVersion;
    j["buildProfile"] = buildProfile;
    j["installDir"] = wideToUtf8(installDir);
    j["installedAt"] = wideToUtf8(installedAt);
    j["markerToken"] = markerToken;
    Json n;
    n["source"] = node.source;
    n["osId"] = node.osId;
    n["path"] = wideToUtf8(node.path);
    n["exe"] = wideToUtf8(node.exe);
    n["version"] = node.version;
    n["fileListHash"] = node.fileListHash;
    n["fileList"] = node.fileList;
    j["node"] = n;
    Json files = Json::array();
    for (auto& f : this->files) files.push_back(Json::array({f.first, f.second}));
    j["files"] = files;
    Json sc = Json::array();
    for (auto& s : shortcuts) sc.push_back(wideToUtf8(s));
    j["shortcuts"] = sc;
    j["registryKeys"] = registryKeys;
    return j.dump(1);
}

InstallRecord InstallRecord::fromJson(const std::string& text, bool* ok) {
    InstallRecord r;
    if (ok) *ok = false;
    try {
        Json j = Json::parse(text);
        r.schemaVersion = j.value("schemaVersion", 1);
        r.appName = j.value("appName", "");
        r.appVersion = j.value("appVersion", "");
        r.installerVersion = j.value("installerVersion", "");
        r.buildProfile = j.value("buildProfile", "");
        r.installDir = utf8ToWide(j.value("installDir", ""));
        r.installedAt = utf8ToWide(j.value("installedAt", ""));
        r.markerToken = j.value("markerToken", "");
        if (j.contains("node") && j["node"].is_object()) {
            auto& n = j["node"];
            r.node.source = n.value("source", "");
            r.node.osId = n.value("osId", "");
            r.node.path = utf8ToWide(n.value("path", ""));
            r.node.exe = utf8ToWide(n.value("exe", ""));
            r.node.version = n.value("version", "");
            r.node.fileListHash = n.value("fileListHash", "");
            if (n.contains("fileList") && n["fileList"].is_array())
                for (auto& e : n["fileList"]) if (e.is_string()) r.node.fileList.push_back(e.get<std::string>());
        }
        if (j.contains("files") && j["files"].is_array())
            for (auto& e : j["files"])
                if (e.is_array() && e.size() == 2 && e[0].is_string() && e[1].is_number())
                    r.files.push_back({e[0].get<std::string>(), e[1].get<unsigned long long>()});
        if (j.contains("shortcuts") && j["shortcuts"].is_array())
            for (auto& e : j["shortcuts"]) if (e.is_string()) r.shortcuts.push_back(utf8ToWide(e.get<std::string>()));
        if (j.contains("registryKeys") && j["registryKeys"].is_array())
            for (auto& e : j["registryKeys"]) if (e.is_string()) r.registryKeys.push_back(e.get<std::string>());
        if (ok) *ok = true;
    } catch (const std::exception&) {
        return r;
    }
    return r;
}

} // namespace kg
