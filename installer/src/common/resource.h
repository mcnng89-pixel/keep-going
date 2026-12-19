// resource.h — 从 EXE 内嵌资源读取配置文件
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace kg {

// 从 RCDATA 资源读取文本（UTF-8），name 形如 "INSTALLER_CFG"
std::string loadTextResource(HMODULE mod, const wchar_t* name);
// 从 RCDATA 资源读取二进制
std::vector<unsigned char> loadBinaryResource(HMODULE mod, const wchar_t* name);

} // namespace kg
