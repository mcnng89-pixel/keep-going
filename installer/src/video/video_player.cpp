// video_player.cpp — Media Foundation 播放器 + MCIWnd 后备 + 失败回调
#include "video_player.h"
#include "../common/util.h"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <evr.h>
#include <propvarutil.h>
#include <vfw.h>
#include <deque>
#include <vector>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "evr.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "vfw32.lib")
#pragma comment(lib, "winmm.lib")

// MinGW-w64 的 mfuuid 导入库缺少部分 MF 服务 GUID，此处兜底定义（仅 MinGW 构建）。
// MSVC 构建会使用 mfuuid.lib 中的定义，跳过此段。
#if defined(__MINGW32__)
extern "C" const GUID MR_VIDEO_RENDER_SERVICE =
    {0x1092a86c, 0xab1a, 0x459a, {0xa3, 0x36, 0x83, 0x1f, 0xbc, 0x4d, 0x11, 0xff}};
#endif

namespace kg {

// ---------- MF 异步事件回调 ----------
class MfEventCallback : public IMFAsyncCallback {
public:
    MfEventCallback() : ref_(1) {}
    STDMETHODIMP QueryInterface(REFIID iid, void** pp) {
        if (!pp) return E_POINTER;
        if (iid == IID_IUnknown || iid == IID_IMFAsyncCallback) {
            *pp = (IMFAsyncCallback*)this; AddRef(); return S_OK;
        }
        *pp = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&ref_); }
    STDMETHODIMP_(ULONG) Release() {
        ULONG r = InterlockedDecrement(&ref_);
        if (r == 0) delete this;
        return r;
    }
    STDMETHODIMP GetParameters(DWORD*, DWORD*) { return E_NOTIMPL; }
    STDMETHODIMP Invoke(IMFAsyncResult* result);
    void Attach(VideoPlayer* player, IMFMediaSession* session, HANDLE event);

private:
    long ref_;
    VideoPlayer* player_ = nullptr;
    IMFMediaSession* session_ = nullptr;
    HANDLE event_ = nullptr;
};

void MfEventCallback::Attach(VideoPlayer* p, IMFMediaSession* s, HANDLE e) {
    player_ = p; session_ = s; event_ = e;
}
STDMETHODIMP MfEventCallback::Invoke(IMFAsyncResult* result) {
    if (player_ && session_) {
        IMFMediaEvent* ev = nullptr;
        if (SUCCEEDED(session_->EndGetEvent(result, &ev))) {
            player_->handleMfEvent(ev);   // 投递到播放器（内部加锁入队并置事件）
        }
        session_->BeginGetEvent(this, nullptr); // 重新挂起
    }
    return S_OK;
}

// ---------- 播放器内部状态 ----------
struct VideoPlayer::Impl {
    // MF 后端
    IMFMediaSession* session = nullptr;
    IMFMediaSource* source = nullptr;
    IMFPresentationDescriptor* pd = nullptr;
    IMFTopology* fullTopo = nullptr;
    IMFVideoDisplayControl* disp = nullptr;
    IMFSimpleAudioVolume* vol = nullptr;
    MfEventCallback* cbAsync = nullptr;
    HANDLE evtSignal = nullptr;       // 事件队列信号
    HANDLE evtClosed = nullptr;       // Close 完成信号
    CRITICAL_SECTION lock;
    std::deque<IMFMediaEvent*> queue;
    bool ready = false;
    bool closed = false;
    RECT rc = {0,0,0,0};
    bool mfStarted = false;

    Impl() {
        InitializeCriticalSection(&lock);
        evtSignal = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        evtClosed = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    }
    ~Impl() {
        DeleteCriticalSection(&lock);
        if (evtSignal) CloseHandle(evtSignal);
        if (evtClosed) CloseHandle(evtClosed);
    }
};

static LRESULT CALLBACK videoWndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    VideoPlayer* p = (VideoPlayer*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_NCCREATE) {
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        return TRUE;
    }
    if (p && m == MCIWNDM_NOTIFYMODE) { p->onMciNotify(l); return 0; }
    return DefWindowProcW(h, m, w, l);
}

VideoPlayer::VideoPlayer() : m_(new Impl()) {}
VideoPlayer::~VideoPlayer() {
    stop();
    delete m_;
}

void VideoPlayer::setState(VideoState s, const std::wstring& msg) {
    state_ = s;
    if (cb_) cb_(s, msg);
}

bool VideoPlayer::create(HWND parent, HINSTANCE hinst, const VideoConfig& cfg, Callback cb) {
    parent_ = parent;
    hinst_ = hinst;
    cfg_ = cfg;
    cb_ = cb;
    if (cfg_.backend == "none") {
        setState(VideoState::Failed, L"视频后端被配置为 none");
        return false;
    }
    bool ok = false;
    if (cfg_.backend == "auto" || cfg_.backend == "mf") {
        ok = initMf();
        if (!ok) logLine(L"MF 视频后端初始化失败，尝试后备后端");
    }
    if (!ok && (cfg_.backend == "auto" || cfg_.backend == "mci")) {
        ok = initMci();
    }
    if (!ok) {
        setState(VideoState::Failed, L"视频无法播放：" + fileNameOf(cfg_.file));
    }
    return ok;
}

// ---------------- Media Foundation 后端 ----------------
static bool s_mfStartupDone = false;

bool VideoPlayer::initMf() {
    if (!fileExists(cfg_.file)) return false;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (hr == RPC_E_CHANGED_MODE) hr = S_OK;
    if (FAILED(hr)) return false;
    if (!s_mfStartupDone) {
        if (FAILED(MFStartup(MF_VERSION))) return false;
        s_mfStartupDone = true;
    }
    m_->mfStarted = true;

    // 子窗口
    static bool clsReg = false;
    if (!clsReg) {
        WNDCLASSW wc = {0};
        wc.lpfnWndProc = videoWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"KgVideoFrame";
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        if (!RegisterClassW(&wc)) return false;
        clsReg = true;
    }
    hwnd_ = CreateWindowExW(0, L"KgVideoFrame", L"", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10,
                            parent_, nullptr, GetModuleHandleW(nullptr), this);
    if (!hwnd_) return false;

    // 字节流 → 源
    IMFByteStream* stream = nullptr;
    hr = MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE,
                      cfg_.file.c_str(), &stream);
    if (FAILED(hr)) { cleanupMf(); return false; }
    IMFSourceResolver* resolver = nullptr;
    hr = MFCreateSourceResolver(&resolver);
    if (FAILED(hr)) { stream->Release(); cleanupMf(); return false; }
    MF_OBJECT_TYPE otype = MF_OBJECT_INVALID;
    hr = resolver->CreateObjectFromByteStream(stream, nullptr, MF_RESOLUTION_MEDIASOURCE, nullptr,
                                              &otype, (IUnknown**)&m_->source);
    resolver->Release();
    stream->Release();
    if (FAILED(hr) || !m_->source) { cleanupMf(); return false; }

    hr = m_->source->CreatePresentationDescriptor(&m_->pd);
    if (FAILED(hr)) { cleanupMf(); return false; }

    DWORD count = 0;
    m_->pd->GetStreamDescriptorCount(&count);
    DWORD videoIdx = (DWORD)-1, audioIdx = (DWORD)-1;
    IMFStreamDescriptor* videoSd = nullptr;
    IMFStreamDescriptor* audioSd = nullptr;
    for (DWORD i = 0; i < count; ++i) {
        BOOL sel = FALSE;
        IMFStreamDescriptor* sd = nullptr;
        if (FAILED(m_->pd->GetStreamDescriptorByIndex(i, &sel, &sd))) continue;
        IMFMediaTypeHandler* mth = nullptr;
        GUID major = GUID_NULL;
        if (SUCCEEDED(sd->GetMediaTypeHandler(&mth))) {
            mth->GetMajorType(&major);
            mth->Release();
        }
        if (major == MFMediaType_Video && videoIdx == (DWORD)-1) { videoIdx = i; videoSd = sd; }
        else if (major == MFMediaType_Audio && audioIdx == (DWORD)-1) { audioIdx = i; audioSd = sd; }
        else sd->Release();
    }
    if (videoIdx == (DWORD)-1) { cleanupMf(); return false; }

    // 部分拓扑：视频 → EVR；非静音且存在音频流时附加音频 → SAR
    IMFTopology* partial = nullptr;
    hr = MFCreateTopology(&partial);
    if (FAILED(hr)) { cleanupMf(); return false; }

    IMFTopologyNode* vSrcNode = nullptr;
    hr = MFCreateTopologyNode(MF_TOPOLOGY_SOURCESTREAM_NODE, &vSrcNode);
    if (SUCCEEDED(hr)) {
        vSrcNode->SetUnknown(MF_TOPONODE_SOURCE, m_->source);
        vSrcNode->SetUnknown(MF_TOPONODE_PRESENTATION_DESCRIPTOR, m_->pd);
        vSrcNode->SetUnknown(MF_TOPONODE_STREAM_DESCRIPTOR, videoSd);
        partial->AddNode(vSrcNode);
    }
    IMFActivate* vrAct = nullptr;
    IMFTopologyNode* vSnkNode = nullptr;
    if (SUCCEEDED(hr)) hr = MFCreateVideoRendererActivate(hwnd_, &vrAct);
    if (SUCCEEDED(hr)) {
        hr = MFCreateTopologyNode(MF_TOPOLOGY_OUTPUT_NODE, &vSnkNode);
        if (SUCCEEDED(hr)) {
            vSnkNode->SetObject(vrAct);
            partial->AddNode(vSnkNode);
            vSrcNode->ConnectOutput(0, vSnkNode, 0);
        }
    }
    if (videoSd) videoSd->Release();

    if (!cfg_.muted && audioIdx != (DWORD)-1 && SUCCEEDED(hr)) {
        IMFTopologyNode* aSrcNode = nullptr;
        hr = MFCreateTopologyNode(MF_TOPOLOGY_SOURCESTREAM_NODE, &aSrcNode);
        if (SUCCEEDED(hr)) {
            aSrcNode->SetUnknown(MF_TOPONODE_SOURCE, m_->source);
            aSrcNode->SetUnknown(MF_TOPONODE_PRESENTATION_DESCRIPTOR, m_->pd);
            aSrcNode->SetUnknown(MF_TOPONODE_STREAM_DESCRIPTOR, audioSd);
            partial->AddNode(aSrcNode);
            IMFActivate* arAct = nullptr;
            IMFTopologyNode* aSnkNode = nullptr;
            if (SUCCEEDED(MFCreateAudioRendererActivate(&arAct)) &&
                SUCCEEDED(MFCreateTopologyNode(MF_TOPOLOGY_OUTPUT_NODE, &aSnkNode))) {
                aSnkNode->SetObject(arAct);
                partial->AddNode(aSnkNode);
                aSrcNode->ConnectOutput(0, aSnkNode, 0);
                aSnkNode->Release();
            }
            if (arAct) arAct->Release();
            aSrcNode->Release();
        }
    }
    if (audioSd) audioSd->Release();

    // 解析拓扑（自动插入 H.264 解码器等）
    IMFTopoLoader* loader = nullptr;
    if (SUCCEEDED(hr)) hr = MFCreateTopoLoader(&loader);
    if (SUCCEEDED(hr)) hr = loader->Load(partial, &m_->fullTopo, nullptr);
    if (loader) loader->Release();
    if (partial) partial->Release();
    if (vSrcNode) vSrcNode->Release();
    if (vSnkNode) vSnkNode->Release();
    if (vrAct) vrAct->Release();
    if (FAILED(hr)) { cleanupMf(); return false; }

    // 会话
    hr = MFCreateMediaSession(nullptr, &m_->session);
    if (FAILED(hr)) { cleanupMf(); return false; }
    m_->cbAsync = new MfEventCallback();
    m_->cbAsync->Attach(this, m_->session, m_->evtSignal);
    hr = m_->session->BeginGetEvent(m_->cbAsync, nullptr);
    if (FAILED(hr)) { cleanupMf(); return false; }
    hr = m_->session->SetTopology(0, m_->fullTopo);
    if (FAILED(hr)) { cleanupMf(); return false; }

    setState(VideoState::Loading);
    return true;
}

void VideoPlayer::applyDisplay() {
    if (!m_ || !m_->disp || !m_->session) return;
    RECT dst = m_->rc;
    MFVideoNormalizedRect full = {0.0f, 0.0f, 1.0f, 1.0f};
    if (cfg_.scaling == "fill") {
        m_->disp->SetAspectRatioMode(MFVideoARMode_None);
        SIZE sz = {0, 0}, ar = {0, 0};
        if (SUCCEEDED(m_->disp->GetNativeVideoSize(&sz, &ar)) && sz.cx && sz.cy) {
            LONG sw = sz.cx, sh = sz.cy;
            MFVideoNormalizedRect src = full;
            double target = (double)(dst.right - dst.left) / (dst.bottom - dst.top);
            double native = (double)sw / sh;
            if (native > target) { // 裁左右
                double w = sh * target;
                double cut = (sw - w) / 2;
                src.left = (float)(cut / sw);
                src.right = (float)((cut + w) / sw);
            } else {               // 裁上下
                double h = sw / target;
                double cut = (sh - h) / 2;
                src.top = (float)(cut / sh);
                src.bottom = (float)((cut + h) / sh);
            }
            m_->disp->SetVideoPosition(&src, &dst);
        } else {
            m_->disp->SetVideoPosition(&full, &dst);
        }
    } else { // fit：等比例缩放留黑边
        m_->disp->SetAspectRatioMode(MFVideoARMode_PreservePicture);
        m_->disp->SetVideoPosition(&full, &dst);
    }
}

void VideoPlayer::handleMfEvent(void* evPtr) {
    IMFMediaEvent* ev = (IMFMediaEvent*)evPtr;
    if (!m_ || !ev) return;
    EnterCriticalSection(&m_->lock);
    m_->queue.push_back(ev);
    LeaveCriticalSection(&m_->lock);
    SetEvent(m_->evtSignal);
}

void VideoPlayer::pump() {
    if (!m_ || mciMode_) return;
    for (;;) {
        if (WaitForSingleObject(m_->evtSignal, 0) != WAIT_OBJECT_0) break;
        IMFMediaEvent* ev = nullptr;
        EnterCriticalSection(&m_->lock);
        if (!m_->queue.empty()) { ev = m_->queue.front(); m_->queue.pop_front(); }
        LeaveCriticalSection(&m_->lock);
        if (!ev) continue;
        MediaEventType t = MEUnknown;
        ev->GetType(&t);
        switch (t) {
        case MESessionTopologyStatus: {
            UINT32 st = 0;
            ev->GetUINT32(MF_EVENT_TOPOLOGY_STATUS, &st);
            if (st == MF_TOPOSTATUS_READY && !m_->ready) {
                m_->ready = true;
                if (!m_->disp)
                    MFGetService(m_->session, MR_VIDEO_RENDER_SERVICE, IID_PPV_ARGS(&m_->disp));
                if (m_->disp) m_->disp->SetVideoWindow(hwnd_);
                applyDisplay();
                if (!cfg_.muted && !m_->vol)
                    MFGetService(m_->session, MR_POLICY_VOLUME_SERVICE, IID_PPV_ARGS(&m_->vol));
                if (m_->vol) m_->vol->SetMasterVolume(cfg_.volume);
                if (cfg_.autoPlay) {
                    PROPVARIANT pos;
                    InitPropVariantFromInt64(0, &pos);
                    m_->session->Start(nullptr, &pos);
                    PropVariantClear(&pos);
                    setState(VideoState::Playing);
                } else {
                    setState(VideoState::Stopped);
                }
            }
            break;
        }
        case MEError: {
            HRESULT hr = 0;
            ev->GetStatus(&hr);
            wchar_t msg[128];
            swprintf(msg, 128, L"视频播放错误 0x%08X", (unsigned)hr);
            logLine(msg);
            setState(VideoState::Failed, msg);
            break;
        }
        case MESessionEnded: {
            if (cfg_.loop) {
                m_->session->Stop();
                PROPVARIANT pos;
                InitPropVariantFromInt64(0, &pos);
                m_->session->Start(nullptr, &pos);
                PropVariantClear(&pos);
            } else {
                setState(VideoState::Ended);
            }
            break;
        }
        case MESessionClosed:
            m_->closed = true;
            SetEvent(m_->evtClosed);
            break;
        default:
            break;
        }
        ev->Release();
    }
}

void VideoPlayer::cleanupMf() {
    if (!m_) return;
    if (m_->session) {
        m_->session->Stop();
        if (m_->ready) {
            m_->session->Close();
            if (m_->evtClosed) WaitForSingleObject(m_->evtClosed, 3000);
        }
        m_->session->Shutdown();
        m_->session->Release();
        m_->session = nullptr;
    }
    if (m_->disp) { m_->disp->Release(); m_->disp = nullptr; }
    if (m_->vol) { m_->vol->Release(); m_->vol = nullptr; }
    if (m_->fullTopo) { m_->fullTopo->Release(); m_->fullTopo = nullptr; }
    if (m_->pd) { m_->pd->Release(); m_->pd = nullptr; }
    if (m_->source) { m_->source->Release(); m_->source = nullptr; }
    if (m_->cbAsync) { m_->cbAsync->Release(); m_->cbAsync = nullptr; }
    EnterCriticalSection(&m_->lock);
    while (!m_->queue.empty()) { m_->queue.front()->Release(); m_->queue.pop_front(); }
    LeaveCriticalSection(&m_->lock);
    if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
}

// ---------------- MCIWnd 后备后端 ----------------
bool VideoPlayer::initMci() {
    if (!fileExists(cfg_.file)) return false;
    hwnd_ = MCIWndCreateW(parent_, GetModuleHandleW(nullptr),
                          MCIWNDF_NOPLAYBAR | MCIWNDF_NOMENU | MCIWNDF_NOTIFYMODE |
                          WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
                          cfg_.file.c_str());
    if (!hwnd_) return false;
    mciMode_ = true;
    MCIWndSetRepeat(hwnd_, cfg_.loop ? TRUE : FALSE);
    MCIWndSetVolume(hwnd_, cfg_.muted ? 0 : (UINT)(cfg_.volume * 1000.0f));
    if (cfg_.autoPlay) {
        MCIWndPlay(hwnd_);
        setState(VideoState::Playing);
    } else {
        setState(VideoState::Stopped);
    }
    return true;
}

void VideoPlayer::onMciNotify(LPARAM lParam) {
    if (!mciMode_) return;
    if (lParam == MCIWNDM_NOTIFYERROR) {
        setState(VideoState::Failed, L"MCI 播放失败");
    } else if (lParam == MCIWNDM_NOTIFYMEDIA) {
        // 循环由 MCIWndSetRepeat 处理；这里只同步状态
        if (state_ == VideoState::Playing && !cfg_.loop) setState(VideoState::Ended);
    }
}

// ---------------- 公共控制 ----------------
void VideoPlayer::start() {
    if (mciMode_) {
        if (hwnd_) { MCIWndPlay(hwnd_); setState(VideoState::Playing); }
        return;
    }
    if (m_ && m_->session && m_->ready && state_ != VideoState::Playing) {
        PROPVARIANT pos;
        InitPropVariantFromInt64(0, &pos);
        m_->session->Start(nullptr, &pos);
        PropVariantClear(&pos);
        setState(VideoState::Playing);
    }
}

void VideoPlayer::stop() {
    if (mciMode_) {
        if (hwnd_) { MCIWndClose(hwnd_); hwnd_ = nullptr; }
        mciMode_ = false;
        setState(VideoState::Stopped);
        return;
    }
    if (m_ && m_->session) {
        cleanupMf();
        setState(VideoState::Stopped);
    }
}

void VideoPlayer::setRect(const RECT& r) {
    if (!hwnd_) return;
    m_->rc = r;
    SetWindowPos(hwnd_, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    if (!mciMode_) applyDisplay();
}

} // namespace kg
