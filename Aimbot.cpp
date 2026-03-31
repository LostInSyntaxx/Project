#include "Aimbot.h"
#include "offsets.h"
#include "Math.h"

#include <cstdlib>

void Aimbot::Run(HANDLE hProcess, uintptr_t moduleBase, uintptr_t playerPointer, int myTeam, float fovRadius, int windowWidth, int windowHeight, int aimBone, float smoothFactor) {
    uint32_t entityListBase = 0;
    ReadProcessMemory(hProcess, (LPCVOID)(moduleBase + offset::entityList), &entityListBase, 4, NULL);

    if (entityListBase != 0) {
        float viewMatrix[16];
        ReadProcessMemory(hProcess, (LPCVOID)(moduleBase + offset::viewMatrix), &viewMatrix, sizeof(viewMatrix), NULL);

        Vec3 closestEnemyHead = { 0, 0, 0 };
        float closestDistance = fovRadius; // Base max distance on FOV setting
        bool targetFound = false;

        // 1. Get our LocalPlayer Head Position
        Vec3 myHead;
        ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::pos_x_head), &myHead.x, sizeof(float), NULL);
        ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::pos_y_head), &myHead.y, sizeof(float), NULL);
        ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::pos_z_head), &myHead.z, sizeof(float), NULL);

        // 2. Loop through Maximum 32 Entity Slots
        for (int i = 0; i < 32; i++) {
            uint32_t enemyPtr = 0;
            ReadProcessMemory(hProcess, (LPCVOID)(entityListBase + (i * 4)), &enemyPtr, 4, NULL);

            if (enemyPtr == 0 || enemyPtr == playerPointer) continue;

            int enemyHealth;
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::health), &enemyHealth, sizeof(int), NULL);
            if (enemyHealth <= 0 || enemyHealth > 1000) continue; 

            int enemyTeam;
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::team), &enemyTeam, sizeof(int), NULL);
            if (enemyTeam == myTeam && myTeam != -1) continue; 

            // 3. Get Enemy Head & Feet Position
            Vec3 enemyHead;
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_x_head), &enemyHead.x, sizeof(float), NULL);
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_y_head), &enemyHead.y, sizeof(float), NULL);
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_z_head), &enemyHead.z, sizeof(float), NULL);

            Vec3 enemyFeet;
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_x), &enemyFeet.x, sizeof(float), NULL);
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_y), &enemyFeet.y, sizeof(float), NULL);
            ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_z), &enemyFeet.z, sizeof(float), NULL);

            Vec3 targetPos = enemyHead; 
            
            int currentBone = aimBone;
            if (currentBone == 2) {
                currentBone = rand() % 2; // Randomize 0 (Head) or 1 (Body)
            }
            if (currentBone == 1) { // Body
                targetPos.x = enemyHead.x;
                targetPos.y = enemyHead.y;
                targetPos.z = enemyFeet.z + ((enemyHead.z - enemyFeet.z) * 0.6f); // 60% up from feet is roughly the chest/body
            }

            // 4. Calculate Crosshair 2D Distance
            Vec2 screenPos;
            if (WorldToScreen(targetPos, screenPos, viewMatrix, windowWidth, windowHeight)) {
                Vec2 screenCenter = { windowWidth / 2.0f, windowHeight / 2.0f };
                
                // Euclidean distance in pixels from center of screen
                float dist2D = sqrtf(powf(screenPos.x - screenCenter.x, 2) + powf(screenPos.y - screenCenter.y, 2));

                if (dist2D < closestDistance) {
                    closestDistance = dist2D;
                    closestEnemyHead = targetPos;
                    targetFound = true;
                }
            }
        }

        // 5. Execute AI Smooth Aimbot!
        if (targetFound) {
            float calculatedYaw, calculatedPitch;
            CalcAngle(myHead, closestEnemyHead, calculatedYaw, calculatedPitch);

            // Read CURRENT angles
            float currentYaw, currentPitch;
            ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::angle_x), &currentYaw, sizeof(float), NULL);
            ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::angle_y), &currentPitch, sizeof(float), NULL);

            // Calculate Delta (Difference between current and target)
            float deltaYaw = calculatedYaw - currentYaw;
            float deltaPitch = calculatedPitch - currentPitch;

            // 360-degree Wraparound fix for Yaw so it doesn't spin uncontrollably
            if (deltaYaw > 180.0f) deltaYaw -= 360.0f;
            if (deltaYaw < -180.0f) deltaYaw += 360.0f;

            // Apply AI Smoothing (Divide the delta step to inch towards target gracefully)
            float smoothedYaw = currentYaw + (deltaYaw / smoothFactor);
            float smoothedPitch = currentPitch + (deltaPitch / smoothFactor);

            WriteProcessMemory(hProcess, (LPVOID)(playerPointer + offset::angle_x), &smoothedYaw, sizeof(float), NULL);
            WriteProcessMemory(hProcess, (LPVOID)(playerPointer + offset::angle_y), &smoothedPitch, sizeof(float), NULL);
        }
    }
}
