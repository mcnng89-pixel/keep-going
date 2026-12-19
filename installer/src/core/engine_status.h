// engine_status.h — 引擎状态快照（UI 定时读取）
#pragma once
#include <windows.h>

namespace kg {

struct EngineStatus {
    volatile LONG state = 0;        // 0=idle 1=running 2=done 3=failed 4=cancelled
    volatile LONG percent = 0;      // 0..1000（千分比，真实进度）
    wchar_t text[192] = {0};        // 阶段文字
    wchar_t detail[2048] = {0};     // 完成/失败说明
};

} // namespace kg
