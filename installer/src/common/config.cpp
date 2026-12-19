// config.cpp — JSON 配置解析（含默认值兜底与错误提示）
#include "config.h"
#include "../../third_party/json.hpp"

namespace kg {

using Json = nlohmann::json;

static Json safeParse(const std::string& text, std::string& err) {
    try {
        return Json::parse(text);
    } catch (const std::exception& e) {
        err = e.what();
        return Json();
    }
}
static std::string js(const Json& j, const char* k, const std::string& d = "") {
    if (!j.is_object()) return d;
    auto it = j.find(k);
    if (it == j.end() || !it->is_string()) return d;
    return it->get<std::string>();
}
static bool jb(const Json& j, const char* k, bool d = false) {
    if (!j.is_object()) return d;
    auto it = j.find(k);
    if (it == j.end() || !it->is_boolean()) return d;
    return it->get<bool>();
}
static int ji(const Json& j, const char* k, int d = 0) {
    if (!j.is_object()) return d;
    auto it = j.find(k);
    if (it == j.end() || !it->is_number_integer()) return d;
    return it->get<int>();
}
static double jn(const Json& j, const char* k, double d = 0) {
    if (!j.is_object()) return d;
    auto it = j.find(k);
    if (it == j.end() || !it->is_number()) return d;
    return it->get<double>();
}
static std::vector<std::string> jl(const Json& j, const char* k) {
    std::vector<std::string> v;
    if (!j.is_object()) return v;
    auto it = j.find(k);
    if (it == j.end() || !it->is_array()) return v;
    for (auto& e : *it) if (e.is_string()) v.push_back(e.get<std::string>());
    return v;
}
static Json jo(const Json& j, const char* k) {
    if (!j.is_object()) return Json();
    auto it = j.find(k);
    return (it != j.end() && it->is_object()) ? *it : Json();
}
// 参数数组 → 命令行字符串（含空格的参数自动加引号）；兼容旧式纯字符串
static std::string jargs(const Json& j, const char* k) {
    if (!j.is_object()) return "";
    auto it = j.find(k);
    std::string out;
    if (it != j.end() && it->is_array()) {
        for (auto& e : *it) {
            if (!e.is_string()) continue;
            std::string s = e.get<std::string>();
            if (s.empty()) continue;
            if (!out.empty()) out += ' ';
            if (s.find(' ') != std::string::npos || s.find('"') != std::string::npos) {
                out += '"';
                for (char c : s) { if (c == '"') out += '\\'; out += c; }
                out += '"';
            } else {
                out += s;
            }
        }
    } else if (it != j.end() && it->is_string()) {
        out = it->get<std::string>();
    }
    return out;
}

bool loadInstallerConfig(const std::string& text, InstallerConfig& c, std::string& err) {
    Json j = safeParse(text, err);
    if (!err.empty()) { err = "installer.json 解析失败：" + err; return false; }
    if (!j.is_object()) { err = "installer.json 根节点必须是对象"; return false; }
    Json app = jo(j, "app"), win = jo(j, "window"), logo = jo(j, "logo"),
         texts = jo(j, "texts"), opts = jo(j, "options"), vid = jo(j, "video"),
         inst = jo(j, "install"), ext = jo(j, "extraction");
    c.appName = js(app, "name", c.appName);
    c.publisher = js(app, "publisher");
    c.website = js(app, "website");
    c.defaultInstallDir = js(app, "defaultInstallDir", c.defaultInstallDir);
    Json launch = jo(app, "launch");
    c.launchExe = js(launch, "exe", c.launchExe);
    c.launchArgs = jargs(launch, "args");
    c.launchCwd = js(launch, "cwd");
    c.launchOpenUrl = js(launch, "openUrl");
    c.launchUrlDelayMs = ji(launch, "urlDelayMs", c.launchUrlDelayMs);
    c.winW = ji(win, "width", c.winW);
    c.winH = ji(win, "height", c.winH);
    c.winTitle = js(win, "title", c.winTitle);
    c.accentColor = js(win, "accentColor", c.accentColor);
    c.fontName = js(win, "fontName", c.fontName);
    c.fallbackFont = js(win, "fallbackFont", c.fallbackFont);
    c.logo.file = js(logo, "file");
    c.logo.idleW = ji(logo, "idleWidth", c.logo.idleW);
    c.logo.idleH = ji(logo, "idleHeight", c.logo.idleH);
    c.logo.idleY = ji(logo, "idleY", c.logo.idleY);
    c.logo.activeW = ji(logo, "activeWidth", c.logo.activeW);
    c.logo.activeH = ji(logo, "activeHeight", c.logo.activeH);
    c.logo.activeY = ji(logo, "activeY", c.logo.activeY);
    c.texts.installButton = js(texts, "installButton", c.texts.installButton);
    c.texts.moreOptions = js(texts, "moreOptions", c.texts.moreOptions);
    c.texts.lessOptions = js(texts, "lessOptions", c.texts.lessOptions);
    c.texts.installDirLabel = js(texts, "installDirLabel", c.texts.installDirLabel);
    c.texts.browseButton = js(texts, "browseButton", c.texts.browseButton);
    c.texts.installingTitle = js(texts, "installingTitle", c.texts.installingTitle);
    c.texts.doneTitle = js(texts, "doneTitle", c.texts.doneTitle);
    c.texts.finishButton = js(texts, "finishButton", c.texts.finishButton);
    c.texts.openCheckbox = js(texts, "openCheckbox", c.texts.openCheckbox);
    c.texts.failTitle = js(texts, "failTitle", c.texts.failTitle);
    c.texts.failRetry = js(texts, "failRetry", c.texts.failRetry);
    c.texts.testBanner = js(texts, "testBanner", c.texts.testBanner);
    c.texts.demoBanner = js(texts, "demoBanner", c.texts.demoBanner);
    c.texts.upgradeBanner = js(texts, "upgradeBanner", c.texts.upgradeBanner);
    c.texts.phaseInit = js(texts, "phaseInit", c.texts.phaseInit);
    c.texts.phaseDetectNode = js(texts, "phaseDetectNode", c.texts.phaseDetectNode);
    c.texts.phaseExtract = js(texts, "phaseExtract", c.texts.phaseExtract);
    c.texts.phaseNode = js(texts, "phaseNode", c.texts.phaseNode);
    c.texts.phaseRecord = js(texts, "phaseRecord", c.texts.phaseRecord);
    c.texts.phaseVerify = js(texts, "phaseVerify", c.texts.phaseVerify);
    c.texts.cancelConfirm = js(texts, "cancelConfirm", c.texts.cancelConfirm);
    c.allowChangeInstallDir = jb(opts, "allowChangeInstallDir", c.allowChangeInstallDir);
    c.showMoreOptions = jb(opts, "showMoreOptions", c.showMoreOptions);
    c.video.file = js(vid, "file");
    c.video.x = ji(vid, "x", 0);
    c.video.y = ji(vid, "y", 0);
    c.video.width = ji(vid, "width", 0);
    c.video.height = ji(vid, "height", 0);
    c.video.scaling = js(vid, "scaling", c.video.scaling);
    c.video.autoPlay = jb(vid, "autoPlay", c.video.autoPlay);
    c.video.loop = jb(vid, "loop", c.video.loop);
    c.video.muted = jb(vid, "muted", c.video.muted);
    c.video.stopOnComplete = jb(vid, "stopOnComplete", c.video.stopOnComplete);
    c.video.backend = js(vid, "backend", c.video.backend);
    c.video.volume = (float)jn(vid, "volume", 1.0);
    c.video.fallbackMode = js(vid, "fallbackMode", c.video.fallbackMode);
    c.video.fallbackText = js(vid, "fallbackText");
    c.video.fallbackImage = js(vid, "fallbackImage");
    c.payloadZip = js(inst, "payloadZip", c.payloadZip);
    c.upgradeMode = js(inst, "upgradeMode", c.upgradeMode);
    c.preserveOnUpgrade = jl(inst, "preserveOnUpgrade");
    c.createDesktopShortcut = jb(inst, "createDesktopShortcut", false);
    c.createStartMenuShortcut = jb(inst, "createStartMenuShortcut", false);
    c.recordDirName = js(inst, "recordDirName", c.recordDirName);
    c.nodeConfigFile = js(inst, "nodeConfigFile", c.nodeConfigFile);
    c.embeddedUninstallerName = js(inst, "embeddedUninstallerName", c.embeddedUninstallerName);
    c.registryRoot = js(inst, "registryRoot", c.registryRoot);
    c.verifyAfterExtract = jb(ext, "verifyAfterExtract", c.verifyAfterExtract);
    return true;
}

bool loadVersionConfig(const std::string& text, VersionConfig& c, std::string& err) {
    Json j = safeParse(text, err);
    if (!err.empty()) { err = "version.json 解析失败：" + err; return false; }
    c.appVersion = js(j, "appVersion", c.appVersion);
    c.installerVersion = js(j, "installerVersion", c.installerVersion);
    c.buildProfile = js(j, "buildProfile", c.buildProfile);
    c.channel = js(j, "channel", c.channel);
    c.buildDate = js(j, "buildDate");
    c.resourceVersion = js(j, "resourceVersion");
    return true;
}

bool loadRuntimeConfig(const std::string& text, RuntimeConfig& c, std::string& err) {
    Json j = safeParse(text, err);
    if (!err.empty()) { err = "runtime.json 解析失败：" + err; return false; }
    Json node = jo(j, "node");
    c.minVersion = js(node, "minVersion", c.minVersion);
    c.bundledZip = js(node, "bundledZip", c.bundledZip);
    c.installRelativeDir = js(node, "installRelativeDir", c.installRelativeDir);
    c.strategy = js(node, "strategy", c.strategy);
    c.onSystemVersionMismatch = js(node, "onSystemVersionMismatch", c.onSystemVersionMismatch);
    c.checkOrder = jl(node, "checkOrder");
    if (c.checkOrder.empty()) { c.checkOrder = {"path", "registry", "commonDirs"}; }
    c.verifyAfterInstall = jb(node, "verifyAfterInstall", c.verifyAfterInstall);

    // 新格式：osMap（osId → 规则）+ default 兜底
    c.osMap.clear();
    Json osmap = jo(node, "osMap");
    if (osmap.is_object()) {
        for (auto it = osmap.begin(); it != osmap.end(); ++it) {
            if (!it.value().is_object()) continue;
            NodeOsRule r;
            r.minVersion = js(it.value(), "minVersion");
            r.maxVersion = js(it.value(), "maxVersion");
            r.zip = js(it.value(), "zip");
            if (!r.minVersion.empty()) c.osMap.push_back({it.key(), r});
        }
    }
    Json def = jo(node, "default");
    if (def.is_object()) {
        c.defaultRule.minVersion = js(def, "minVersion");
        c.defaultRule.maxVersion = js(def, "maxVersion");
        c.defaultRule.zip = js(def, "zip");
    }
    // 旧格式兼容：没有 osMap 时用 minVersion + bundledZip 作为唯一规则
    if (c.osMap.empty()) {
        c.defaultRule.minVersion = c.minVersion;
        c.defaultRule.maxVersion.clear();
        c.defaultRule.zip = c.bundledZip;
    }
    return true;
}

bool loadUninstallerConfig(const std::string& text, UninstallerConfig& c, std::string& err) {
    Json j = safeParse(text, err);
    if (!err.empty()) { err = "uninstaller.json 解析失败：" + err; return false; }
    Json app = jo(j, "app"), win = jo(j, "window"), logo = jo(j, "logo"),
         texts = jo(j, "texts"), del = jo(j, "delete"), ud = jo(j, "userData"),
         nu = jo(j, "nodeUninstall");
    c.appName = js(app, "name", c.appName);
    c.registryRoot = js(app, "registryRoot", c.registryRoot);
    c.recordDirName = js(app, "recordDirName", c.recordDirName);
    c.winW = ji(win, "width", c.winW);
    c.winH = ji(win, "height", c.winH);
    c.accentColor = js(win, "accentColor", c.accentColor);
    c.logoFile = js(logo, "file", c.logoFile);
    c.texts.title = js(texts, "title", c.texts.title);
    c.texts.confirmTitle = js(texts, "confirmTitle", c.texts.confirmTitle);
    c.texts.confirmBody = js(texts, "confirmBody", c.texts.confirmBody);
    c.texts.nodeCheckbox = js(texts, "nodeCheckbox", c.texts.nodeCheckbox);
    c.texts.uninstallingTitle = js(texts, "uninstallingTitle", c.texts.uninstallingTitle);
    c.texts.doneTitle = js(texts, "doneTitle", c.texts.doneTitle);
    c.texts.doneButton = js(texts, "doneButton", c.texts.doneButton);
    c.texts.failTitle = js(texts, "failTitle", c.texts.failTitle);
    c.texts.notFoundTitle = js(texts, "notFoundTitle", c.texts.notFoundTitle);
    c.texts.notFoundHint = js(texts, "notFoundHint", c.texts.notFoundHint);
    c.texts.browseButton = js(texts, "browseButton", c.texts.browseButton);
    c.texts.nodeKeptNotice = js(texts, "nodeKeptNotice", c.texts.nodeKeptNotice);
    c.texts.userDataKeptNotice = js(texts, "userDataKeptNotice", c.texts.userDataKeptNotice);
    c.onlyInstalledFiles = jb(del, "onlyInstalledFiles", c.onlyInstalledFiles);
    c.extraDeletePaths = jl(del, "extraDeletePaths");
    c.preservePaths = jl(del, "preservePaths");
    c.removeEmptyDirs = jb(del, "removeEmptyDirs", c.removeEmptyDirs);
    c.userDataDeleteOnUninstall = jb(ud, "deleteOnUninstall", false);
    c.userDataPromptBeforeDelete = jb(ud, "promptBeforeDelete", false);
    c.nodeUninstallEnabled = jb(nu, "enabled", c.nodeUninstallEnabled);
    c.nodeUninstallStrategy = js(nu, "strategy", c.nodeUninstallStrategy);
    c.nodeRequireMarker = jb(nu, "requireMarker", c.nodeRequireMarker);
    c.nodeVerifyFileListHash = jb(nu, "verifyFileListHash", c.nodeVerifyFileListHash);
    c.shortcutCleanup = jb(j, "shortcutCleanup", c.shortcutCleanup);
    c.registryCleanup = jb(j, "registryCleanup", c.registryCleanup);
    return true;
}

} // namespace kg
