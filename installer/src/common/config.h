// config.h — 配置文件解析模块（唯一包含 nlohmann/json 的翻译单元在 config.cpp）
#pragma once
#include <string>
#include <vector>
#include <utility>

namespace kg {

// ---------- installer.json ----------
struct VideoSection {
    std::string file;                    // payload 内相对路径，如 Resources/Video/promo.mp4
    int x = 0, y = 0, width = 0, height = 0; // 0 表示自动（居中、按窗口计算）
    std::string scaling = "fit";         // fit=等比例缩放 | fill=裁剪填充
    bool autoPlay = true;
    bool loop = true;
    bool muted = true;
    bool stopOnComplete = true;
    std::string backend = "auto";        // auto | mf | mci | none
    float volume = 1.0f;
    std::string fallbackMode = "text";   // text | image | none
    std::string fallbackText;
    std::string fallbackImage;
};
struct LogoSection {
    std::string file;
    int idleW = 180, idleH = 180, idleY = 62;     // 初始：居中大图
    int activeW = 68, activeH = 68, activeY = 10; // 安装中：顶部小图
};
struct InstallerTexts {
    std::string installButton = "一键安装";
    std::string moreOptions = "更多选项";
    std::string lessOptions = "收起选项";
    std::string installDirLabel = "安装目录：";
    std::string browseButton = "浏览…";
    std::string installingTitle = "正在安装";
    std::string doneTitle = "安装完成";
    std::string finishButton = "完成安装";
    std::string openCheckbox = "立即打开 Keep Going";
    std::string failTitle = "安装失败";
    std::string failRetry = "返回重试";
    std::string testBanner = "测试构建：资源未填充，不能执行真实安装";
    std::string demoBanner = "演示构建：当前为占位演示资源，并非正式版本";
    std::string upgradeBanner = "检测到已安装版本 %s，将进行覆盖升级";
    std::string phaseInit = "正在准备…";
    std::string phaseDetectNode = "正在检测 Node.js 环境…";
    std::string phaseExtract = "正在解压安装文件…";
    std::string phaseNode = "正在配置 Node.js…";
    std::string phaseRecord = "正在写入安装信息…";
    std::string phaseVerify = "正在校验安装结果…";
    std::string cancelConfirm = "安装正在进行，确定要取消吗？已写入的文件将被清理。";
};
struct InstallerConfig {
    std::string appName = "Keep Going";
    std::string publisher, website;
    std::string defaultInstallDir = "%LOCALAPPDATA%\\KeepGoing";
    std::string launchExe = "runtime\\node\\node.exe";   // 相对安装目录
    std::string launchArgs;                              // 启动参数（JSON 数组自动拼接）
    std::string launchCwd;                               // 启动工作目录（相对安装目录）
    std::string launchOpenUrl;                           // 启动后打开的网址（可空）
    int launchUrlDelayMs = 1500;                         // 打开网址前的等待（等本地服务就绪）
    int winW = 720, winH = 460;
    std::string winTitle = "Keep Going 安装程序";
    std::string accentColor = "#FF7A00";
    std::string fontName = "Microsoft YaHei UI";
    std::string fallbackFont = "Segoe UI";
    LogoSection logo;
    InstallerTexts texts;
    bool allowChangeInstallDir = true;
    bool showMoreOptions = true;
    VideoSection video;
    std::string payloadZip = "payload.zip";
    std::string upgradeMode = "overwrite";          // overwrite | ask
    std::vector<std::string> preserveOnUpgrade;
    bool createDesktopShortcut = false;
    bool createStartMenuShortcut = false;
    std::string recordDirName = ".keepgoing";
    std::string nodeConfigFile = "runtime.json";
    std::string embeddedUninstallerName = "KeepGoing_Uninstaller.exe";
    std::string registryRoot = "HKCU\\Software\\KeepGoing";
    bool verifyAfterExtract = true;
};
bool loadInstallerConfig(const std::string& text, InstallerConfig& cfg, std::string& err);

// ---------- version.json ----------
struct VersionConfig {
    std::string appVersion = "0.0.0";
    std::string installerVersion = "0.0.0";
    std::string buildProfile = "test";      // test | demo | release
    std::string channel = "stable";
    std::string buildDate;
    std::string resourceVersion;
};
bool loadVersionConfig(const std::string& text, VersionConfig& cfg, std::string& err);

// ---------- runtime.json ----------
struct NodeOsRule {
    std::string minVersion;      // 该系统允许的最低 Node 版本
    std::string maxVersion;      // 上限（开区间，空 = 不设上限）
    std::string zip;             // 该系统的内置 Node 包（payload 内相对路径）
};
struct RuntimeConfig {
    // 旧字段（单包配置，osMap 为空时生效，向后兼容）
    std::string minVersion = "20.0.0";
    std::string bundledZip = "NodeJS\\node.zip";
    std::string installRelativeDir = "runtime\\node";
    std::string strategy = "auto";           // auto | bundled | system | skip
    std::string onSystemVersionMismatch = "useBundled"; // useBundled | ask | useSystem | fail
    std::vector<std::string> checkOrder;     // path | registry | commonDirs
    bool verifyAfterInstall = true;
    // 新字段：按操作系统选择 Node 包与版本范围
    std::vector<std::pair<std::string, NodeOsRule>> osMap; // osId → 规则
    NodeOsRule defaultRule;                  // 未知系统的兜底规则
};
bool loadRuntimeConfig(const std::string& text, RuntimeConfig& cfg, std::string& err);

// ---------- uninstaller.json ----------
struct UninstallerTexts {
    std::string title = "卸载程序";
    std::string confirmTitle = "确认卸载";
    std::string confirmBody = "此操作不可逆，是否继续卸载 Keep Going？";
    std::string nodeCheckbox = "同时卸载 Node.js";
    std::string uninstallingTitle = "正在卸载";
    std::string doneTitle = "卸载成功";
    std::string doneButton = "完成";
    std::string failTitle = "卸载未完成";
    std::string notFoundTitle = "未找到 Keep Going 安装";
    std::string notFoundHint = "请选择 Keep Going 的安装目录：";
    std::string browseButton = "选择目录…";
    std::string nodeKeptNotice = "Node.js 运行环境因无法确认归属，已保留未删除。";
    std::string userDataKeptNotice = "用户数据已保留在安装目录中。";
};
struct UninstallerConfig {
    std::string appName = "Keep Going";
    std::string registryRoot = "HKCU\\Software\\KeepGoing";
    std::string recordDirName = ".keepgoing";
    int winW = 520, winH = 420;
    std::string accentColor = "#FF7A00";
    std::string logoFile = "Resources/Logo/logo.png";
    UninstallerTexts texts;
    bool onlyInstalledFiles = true;         // 只删除安装记录中的文件（安全默认）
    std::vector<std::string> extraDeletePaths;   // 额外允许删除的相对路径
    std::vector<std::string> preservePaths;      // 永不删除的相对路径
    bool removeEmptyDirs = true;
    bool shortcutCleanup = true;
    bool registryCleanup = true;
    bool userDataDeleteOnUninstall = false;
    bool userDataPromptBeforeDelete = false;
    bool nodeUninstallEnabled = true;
    std::string nodeUninstallStrategy = "bundledOnly"; // bundledOnly
    bool nodeRequireMarker = true;
    bool nodeVerifyFileListHash = true;
};
bool loadUninstallerConfig(const std::string& text, UninstallerConfig& cfg, std::string& err);

} // namespace kg
