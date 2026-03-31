#pragma once
#include <windows.h>
#include <TlHelp32.h>

DWORD GetProcessID(const wchar_t* processName);
uintptr_t GetModuleBaseAddress(DWORD procId, const wchar_t* modName);
