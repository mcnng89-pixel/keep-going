// video_player.h — 宣传视频播放器（独立模块，与安装流程解耦）
// 后端链：Media Foundation（Win7+ 原生 H.264）→ MCIWnd（兼容后备）→ 失败回调（UI 显示备用内容）
// 全部播放参数（区域、缩放、自动播放、循环、静音、停止时机）由 VideoConfig 控制。
#pragma once
#include <windows.h>
#include <string>
#include <functional>

namespace kg {

struct VideoConfig {
    std::wstring file;                 // 视频文件绝对路径（安装器启动时已解压到临时目录）
    std::string scaling = "fit";       // fit=等比例缩放 | fill=裁剪填充
    bool autoPlay = true;
    bool loop = true;
    bool muted = true;                 // true 时不构建音频链路（彻底静音）
    bool stopOnComplete = true;        // 安装完成界面停止视频（由 UI 调用 stop）
    std::string backend = "auto";      // auto | mf | mci | none
    float volume = 1.0f;               // muted=false 时的音量 0..1
};

enum class VideoState { None, Loading, Playing, Failed, Ended, Stopped };

class VideoPlayer {
public:
    typedef std::function<void(VideoState, const std::wstring&)> Callback;

    VideoPlayer();
    ~VideoPlayer();

    // 创建并（按配置）开始播放。成功返回 true；失败会走 fallback 状态回调。
    bool create(HWND parent, HINSTANCE hinst, const VideoConfig& cfg, Callback cb);
    void start();                      // autoPlay=false 时手动开始
    void stop();                       // 停止并释放（安装完成时调用）
    void setRect(const RECT& r);       // 更新视频区域（大小/位置/缩放方式重新应用）
    void pump();                       // 主循环 WM_TIMER 中调用，驱动 MF 事件
    HWND hwnd() const { return hwnd_; }
    VideoState state() const { return state_; }
    void onMciNotify(LPARAM lParam);   // 父窗口转发 MCIWNDM_NOTIFYMODE

private:
    struct Impl;
    Impl* m_ = nullptr;

    HWND hwnd_ = nullptr;
    HWND parent_ = nullptr;
    HINSTANCE hinst_ = nullptr;
    VideoConfig cfg_;
    Callback cb_;
    VideoState state_ = VideoState::None;
    bool mciMode_ = false;

    void setState(VideoState s, const std::wstring& msg = L"");
    bool initMf();
    void cleanupMf();
    bool initMci();
    void applyDisplay();
public:
    void handleMfEvent(void* ev);      // MF 异步回调投递入口
};

} // namespace kg
