#pragma once

#include <Windows.h>

class Aimbot {
public:
    static void Run(HANDLE hProcess, uintptr_t moduleBase, uintptr_t playerPointer, int myTeam, float fovRadius, int windowWidth, int windowHeight, int aimBone, float smoothFactor);
};
