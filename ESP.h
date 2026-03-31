#pragma once
#include <Windows.h>
#include <cstdint>
#include "Math.h"

class ESP {
public:
    static void Render(HANDLE hProcess, uintptr_t moduleBase, uintptr_t playerPointer, int myTeam, int windowWidth, int windowHeight, bool bShowTeam, int boxType, bool bSkeleton, bool bSnaplines, bool bTextInfo, bool bItemESP, float* enemyCol, float* teamCol);
    static void RenderRadar(HANDLE hProcess, uintptr_t moduleBase, uintptr_t playerPointer, int myTeam, bool bShowTeam, float* enemyCol, float* teamCol);
};
