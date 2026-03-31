#include "ESP.h"
#include "offsets.h"
#include "Math.h"
#include "imgui.h"
#include <stdio.h>
#include <vector>
#include <algorithm>

struct DrawnLabel {
    ImVec2 pos;
    ImVec2 size;
};

void ESP::Render(HANDLE hProcess, uintptr_t moduleBase, uintptr_t playerPointer, int myTeam, int windowWidth, int windowHeight, bool bShowTeam, int boxType, bool bSkeleton, bool bSnaplines, bool bTextInfo, bool bItemESP, float* enemyCol, float* teamCol) {
    if (!hProcess || playerPointer == 0) return;

    static std::vector<DrawnLabel> occupiedRegions;
    occupiedRegions.clear();

    // Convert float[3] to ImU32
    ImU32 enemyColor = IM_COL32((int)(enemyCol[0]*255), (int)(enemyCol[1]*255), (int)(enemyCol[2]*255), 255);
    ImU32 teamColor = IM_COL32((int)(teamCol[0]*255), (int)(teamCol[1]*255), (int)(teamCol[2]*255), 255);

    // Read ViewMatrix
    float viewMatrix[16];
    ReadProcessMemory(hProcess, (LPCVOID)(moduleBase + offset::viewMatrix), &viewMatrix, sizeof(viewMatrix), NULL);

    Vec3 myPos;
    ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::pos_x), &myPos, 12, NULL);

    uintptr_t possibleEntityBaseOffsets[] = { 0x191FCC, 0x17E0AC, 0x18AC04, 0x10F4F8, 0x10f4f4, 0x18AC00 };

    int playerCount = 0, drawnBoxes = 0;
    
    // --- 1. PLAYER ESP LOOP ---
    for (int ptrMethod = 1; ptrMethod <= 2; ptrMethod++) {
        for (int offsetIdx = 0; offsetIdx < 6; offsetIdx++) {
            playerCount = 0;
            uint32_t arrayBase = 0;
            if (ptrMethod == 1) ReadProcessMemory(hProcess, (LPCVOID)(moduleBase + possibleEntityBaseOffsets[offsetIdx]), &arrayBase, 4, NULL);
            else arrayBase = (uint32_t)(moduleBase + possibleEntityBaseOffsets[offsetIdx]);

            if (arrayBase != 0) {
                for (int i = 0; i < 32; i++) {
                    uint32_t enemyPtr = 0;
                    ReadProcessMemory(hProcess, (LPCVOID)((uintptr_t)arrayBase + (i * 4)), &enemyPtr, 4, NULL);
                    if (enemyPtr == 0 || enemyPtr == playerPointer) continue;

                    int enemyHealth = 0;
                    ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::health), &enemyHealth, 4, NULL);
                    if (enemyHealth <= 0 || enemyHealth > 1000) continue;

                    int enemyTeam = 0;
                    ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::team), &enemyTeam, 4, NULL);
                    if (!bShowTeam && enemyTeam == myTeam && myTeam != -1) continue;

                    playerCount++;
                    Vec3 headPos, feetPos;
                    ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_x_head), &headPos, 12, NULL);
                    ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::pos_x), &feetPos, 12, NULL);

                    Vec2 screenHead, screenFeet;
                    headPos.z += 0.8f; 
                    
                    if (WorldToScreen(headPos, screenHead, viewMatrix, windowWidth, windowHeight) && 
                        WorldToScreen(feetPos, screenFeet, viewMatrix, windowWidth, windowHeight)) {
                        
                        drawnBoxes++;
                        float boxHeight = screenFeet.y - screenHead.y;
                        float boxWidth = boxHeight / 2.0f;
                        ImVec2 topLeft(screenHead.x - boxWidth / 2.0f, screenHead.y);
                        ImVec2 bottomRight(screenHead.x + boxWidth / 2.0f, screenFeet.y);

                        // --- Dynamic Team Colors ---
                        ImU32 currentBoxColor = (enemyTeam == myTeam && myTeam != -1) ? teamColor : enemyColor;

                        // --- 2. PREMIUM BARS (HP/AP) ---
                        int enemyArmor = 0;
                        ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::armor), &enemyArmor, 4, NULL);
                        float healthPerc = enemyHealth / 100.0f; if (healthPerc > 1.0f) healthPerc = 1.0f;
                        float armorPerc = enemyArmor / 100.0f; if (armorPerc > 1.0f) armorPerc = 1.0f;

                        auto DrawPremiumBar = [&](ImVec2 tBg, ImVec2 bBg, float p, ImU32 cT, ImU32 cB) {
                            float barWidth = bBg.x - tBg.x;
                            float barHeight = bBg.y - tBg.y;
                            
                            // Outer glow shadow
                            ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(tBg.x-2, tBg.y-2), ImVec2(bBg.x+2, bBg.y+2), IM_COL32(0,0,0,180), 1.0f);
                            ImGui::GetBackgroundDrawList()->AddRect(ImVec2(tBg.x-2, tBg.y-2), ImVec2(bBg.x+2, bBg.y+2), IM_COL32(0,0,0,100), 1.0f, 0, 1.5f);
                            
                            // Dark background
                            ImGui::GetBackgroundDrawList()->AddRectFilled(tBg, bBg, IM_COL32(15,15,20,240), 0.5f);
                            
                            // Border with glow
                            ImGui::GetBackgroundDrawList()->AddRect(ImVec2(tBg.x-1, tBg.y-1), ImVec2(bBg.x+1, bBg.y+1), IM_COL32(100,100,120,180), 0.5f, 0, 1.0f);
                            ImGui::GetBackgroundDrawList()->AddRect(tBg, bBg, IM_COL32(200,200,220,200), 0.5f, 0, 0.8f);
                            
                            // Health/Armor fill with gradient
                            if (p > 0) {
                                float fillHeight = barHeight * p;
                                ImVec2 fT(tBg.x+0.5f, bBg.y - fillHeight);
                                ImVec2 fB(bBg.x-0.5f, bBg.y-0.5f);
                                
                                // Gradient fill
                                ImGui::GetBackgroundDrawList()->AddRectFilledMultiColor(fT, fB, cT, cT, cB, cB);
                                
                                // Inner bright line for 3D effect
                                ImGui::GetBackgroundDrawList()->AddLine(ImVec2(fT.x, fT.y+1), ImVec2(fB.x, fT.y+1), IM_COL32(255,255,255,220), 1.2f);
                                
                                // Outer highlight edge
                                ImGui::GetBackgroundDrawList()->AddRect(fT, fB, IM_COL32(255,255,255,150), 0.5f, 0, 0.6f);
                            }
                            
                            // Top shine effect
                            ImGui::GetBackgroundDrawList()->AddLine(ImVec2(tBg.x+1, tBg.y+0.5f), ImVec2(bBg.x-1, tBg.y+0.5f), IM_COL32(255,255,255,100), 0.8f);
                        };
                        DrawPremiumBar(ImVec2(topLeft.x-13, topLeft.y), ImVec2(topLeft.x-9, bottomRight.y), armorPerc, IM_COL32(0,255,255,255), IM_COL32(0,100,200,255));
                        DrawPremiumBar(ImVec2(topLeft.x-8, topLeft.y), ImVec2(topLeft.x-4, bottomRight.y), healthPerc, IM_COL32(0,255,127,255), IM_COL32(0,128,0,255));

                        // --- 3. SKELETON (STICKMAN) ---
                        if (bSkeleton) {
                            ImU32 skelCol = IM_COL32(200, 200, 255, 220);
                            ImU32 skelGlow = IM_COL32(100, 100, 200, 100);
                            float neckY = screenHead.y + boxHeight * 0.15f;
                            float pelvisY = screenHead.y + boxHeight * 0.6f;
                            ImVec2 sH(screenHead.x, screenHead.y); 
                            ImVec2 sF(screenFeet.x, screenFeet.y);
                            
                            auto DrawBoneGlow = [&](ImVec2 from, ImVec2 to) {
                                // Glow effect
                                ImGui::GetBackgroundDrawList()->AddLine(from, to, skelGlow, 3.5f);
                                // Main bone
                                ImGui::GetBackgroundDrawList()->AddLine(from, to, skelCol, 1.8f);
                            };
                            
                            // Spine
                            DrawBoneGlow(sH, ImVec2(screenHead.x, pelvisY));
                            // Shoulders
                            DrawBoneGlow(ImVec2(screenHead.x - boxWidth*0.4f, neckY), ImVec2(screenHead.x + boxWidth*0.4f, neckY));
                            // Left arm
                            DrawBoneGlow(ImVec2(screenHead.x - boxWidth*0.4f, neckY), ImVec2(screenHead.x - boxWidth*0.5f, pelvisY));
                            // Right arm
                            DrawBoneGlow(ImVec2(screenHead.x + boxWidth*0.4f, neckY), ImVec2(screenHead.x + boxWidth*0.5f, pelvisY));
                            // Legs
                            DrawBoneGlow(ImVec2(screenHead.x, pelvisY), sF);
                            
                            // Head circle
                            ImGui::GetBackgroundDrawList()->AddCircle(sH, 4.0f, skelGlow, 8, 2.5f);
                            ImGui::GetBackgroundDrawList()->AddCircle(sH, 4.0f, skelCol, 8, 1.2f);
                        }

                        // --- 4. BOX RENDERING ---
                        if (boxType == 0) {
                            // Outer glow effect
                            ImGui::GetBackgroundDrawList()->AddRect(ImVec2(topLeft.x-3, topLeft.y-3), ImVec2(bottomRight.x+3, bottomRight.y+3), IM_COL32(0,0,0,100), 0, 0, 1.5f);
                            ImGui::GetBackgroundDrawList()->AddRect(ImVec2(topLeft.x-2, topLeft.y-2), ImVec2(bottomRight.x+2, bottomRight.y+2), IM_COL32(0,0,0,150), 0, 0, 1.0f);
                            // Main box with gradient-like effect
                            ImGui::GetBackgroundDrawList()->AddRect(topLeft, bottomRight, currentBoxColor, 0, 0, 1.5f);
                            // Inner bright edge
                            ImGui::GetBackgroundDrawList()->AddRect(ImVec2(topLeft.x+1, topLeft.y+1), ImVec2(bottomRight.x-1, bottomRight.y-1), 
                                                                      IM_COL32(255,255,255,80), 0, 0, 0.6f);
                        } else if (boxType == 2) {
                            float lW = boxWidth/4, lH = boxHeight/4;
                            auto DrawC = [&](ImVec2 s, ImVec2 e1, ImVec2 e2) {
                                // Enhanced corner with glow
                                ImGui::GetBackgroundDrawList()->AddLine(s, e1, IM_COL32(0,0,0,220), 4.0f); 
                                ImGui::GetBackgroundDrawList()->AddLine(s, e2, IM_COL32(0,0,0,220), 4.0f);
                                ImGui::GetBackgroundDrawList()->AddLine(s, e1, currentBoxColor, 1.6f); 
                                ImGui::GetBackgroundDrawList()->AddLine(s, e2, currentBoxColor, 1.6f);
                                // Bright corner point
                                ImGui::GetBackgroundDrawList()->AddCircleFilled(s, 2.0f, IM_COL32(255,255,255,180), 4);
                            };
                            DrawC(topLeft, ImVec2(topLeft.x+lW, topLeft.y), ImVec2(topLeft.x, topLeft.y+lH));
                            DrawC(ImVec2(bottomRight.x, topLeft.y), ImVec2(bottomRight.x-lW, topLeft.y), ImVec2(bottomRight.x, topLeft.y+lH));
                            DrawC(ImVec2(topLeft.x, bottomRight.y), ImVec2(topLeft.x+lW, bottomRight.y), ImVec2(topLeft.x, bottomRight.y-lH));
                            DrawC(bottomRight, ImVec2(bottomRight.x-lW, bottomRight.y), ImVec2(bottomRight.x, bottomRight.y-lH));
                        }

                        // --- 5. TEXT INFO ---
                        if (bTextInfo) {
                            char name[16]={0}; ReadProcessMemory(hProcess, (LPCVOID)(enemyPtr + offset::player_name), name, 16, NULL);
                            float d = Get3DDistance(myPos, feetPos)/4.0f;
                            char info[128]; sprintf_s(info, "%s [%.0fm]\nHP: %d | AP: %d", name, d, enemyHealth, enemyArmor);
                            ImVec2 tS = ImGui::CalcTextSize(info);
                            ImVec2 tP(screenHead.x - tS.x/2.0f, screenHead.y - tS.y - 14.0f);
                            
                            // Outer glow shadow (large)
                            ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(tP.x-6, tP.y-4), ImVec2(tP.x+tS.x+6, tP.y+tS.y+4), IM_COL32(0,0,0,80), 6.0f);
                            
                            // Dark background with border
                            ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(tP.x-4, tP.y-2), ImVec2(tP.x+tS.x+4, tP.y+tS.y+2), IM_COL32(10,10,15,200), 3.0f);
                            ImGui::GetBackgroundDrawList()->AddRect(ImVec2(tP.x-4, tP.y-2), ImVec2(tP.x+tS.x+4, tP.y+tS.y+2), IM_COL32(100,150,255,180), 3.0f, 0, 1.2f);
                            
                            // Top highlight line
                            ImGui::GetBackgroundDrawList()->AddLine(ImVec2(tP.x-2, tP.y), ImVec2(tP.x+tS.x+2, tP.y), IM_COL32(150,200,255,150), 1.5f);
                            
                            // Main text with shadow
                            ImGui::GetBackgroundDrawList()->AddText(ImVec2(tP.x+1, tP.y+1), IM_COL32(0,0,0,120), info);
                            ImGui::GetBackgroundDrawList()->AddText(tP, IM_COL32(200,220,255,255), info);
                        }

                        if (bSnaplines) {
                            ImVec2 start(windowWidth/2.0f, (float)windowHeight);
                            ImVec2 sF(screenFeet.x, screenFeet.y);
                            // Glow effect (double line for thickness)
                            ImGui::GetBackgroundDrawList()->AddLine(start, sF, IM_COL32(0,0,0,200), 3.5f);
                            ImGui::GetBackgroundDrawList()->AddLine(start, sF, currentBoxColor, 1.5f);
                            // Dashed appearance with dotted effect
                            ImGui::GetBackgroundDrawList()->AddCircleFilled(start, 3.0f, currentBoxColor, 6);
                            ImGui::GetBackgroundDrawList()->AddCircleFilled(sF, 2.5f, currentBoxColor, 6);
                        }
                    }
                }
            }
            if (playerCount > 0) break;
        }
        if (playerCount > 0) break;
    }

    // --- 2. ITEM ESP ---
    if (bItemESP) {
        uintptr_t pickup_list_ptr = 0;
        ReadProcessMemory(hProcess, (LPCVOID)(moduleBase + 0x18F420), &pickup_list_ptr, 4, NULL);
        int num_pickups = 0;
        ReadProcessMemory(hProcess, (LPCVOID)(moduleBase + 0x18F424), &num_pickups, 4, NULL);
        if (pickup_list_ptr && num_pickups > 0 && num_pickups < 1000) {
            for (int i = 0; i < num_pickups; i++) {
                uintptr_t item_ptr = 0; ReadProcessMemory(hProcess, (LPCVOID)(pickup_list_ptr + i * 4), &item_ptr, 4, NULL);
                if (!item_ptr) continue;
                short spawned = 0; ReadProcessMemory(hProcess, (LPCVOID)(item_ptr + 0x22), &spawned, 2, NULL);
                if (!spawned) continue;
                Vec3 itemPos; ReadProcessMemory(hProcess, (LPCVOID)(item_ptr + 0x14), &itemPos, 12, NULL);
                Vec2 sI;
                if (WorldToScreen(itemPos, sI, viewMatrix, windowWidth, windowHeight)) {
                    short type = 0; ReadProcessMemory(hProcess, (LPCVOID)(item_ptr + 0x1E), &type, 2, NULL);
                    const char* n = "Item";
                    switch(type){case 0:n="Ammo";break;case 1:n="Health";break;case 2:n="Armor";break;case 3:n="Grenade";break;}
                    ImGui::GetBackgroundDrawList()->AddText(ImVec2(sI.x, sI.y), IM_COL32(255, 255, 0, 200), n);
                }
            }
        }
    }
}

void ESP::RenderRadar(HANDLE hProcess, uintptr_t moduleBase, uintptr_t playerPointer, int myTeam, bool bShowTeam, float* enemyCol, float* teamCol) {
    if (!hProcess || playerPointer == 0) return;

    ImU32 enemyColor = IM_COL32((int)(enemyCol[0]*255), (int)(enemyCol[1]*255), (int)(enemyCol[2]*255), 255);
    ImU32 teamColor = IM_COL32((int)(teamCol[0]*255), (int)(teamCol[1]*255), (int)(teamCol[2]*255), 255);

    ImGui::SetNextWindowSize(ImVec2(220, 220), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("2D Radar", nullptr, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End(); return;
    }

    ImDrawList* dL = ImGui::GetWindowDrawList();
    ImVec2 wP = ImGui::GetWindowPos(); ImVec2 wS = ImGui::GetWindowSize();
    float hH = ImGui::GetTextLineHeightWithSpacing() + 8.0f;
    ImVec2 c(wP.x + wS.x/2.0f, wP.y + hH + (wS.y - hH)/2.0f);
    float r = min(wS.x/2.0f, (wS.y - hH)/2.0f) * 0.9f;

    dL->AddCircleFilled(c, r, IM_COL32(35, 35, 35, 255), 64);
    dL->AddCircle(c, r, IM_COL32(80, 80, 80, 255), 64, 1.5f);
    dL->AddLine(ImVec2(c.x, c.y-r), ImVec2(c.x, c.y+r), IM_COL32(80, 80, 80, 255));
    dL->AddLine(ImVec2(c.x-r, c.y), ImVec2(c.x+r, c.y), IM_COL32(80, 80, 80, 255));
    dL->AddCircleFilled(c, 4.0f, IM_COL32(255, 255, 255, 255));

    Vec3 mP; ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::pos_x), &mP, 12, NULL);
    float mY = 0; ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::angle_x), &mY, 4, NULL);
    float yR = mY * (3.14159f / 180.0f); float s = sin(yR), cV = cos(yR);

    uintptr_t offsets[] = { 0x191FCC, 0x17E0AC, 0x18AC04, 0x10F4F8, 0x10f4f4, 0x18AC00 };
    for (int m = 1; m <= 2; m++) {
        bool f = false;
        for (int oIdx = 0; oIdx < 6; oIdx++) {
            uint32_t aB = 0; 
            if (m == 1) ReadProcessMemory(hProcess, (LPCVOID)(moduleBase + offsets[oIdx]), &aB, 4, NULL);
            else aB = (uint32_t)(moduleBase + offsets[oIdx]);
            if (aB == 0) continue;
            for (int i = 0; i < 32; i++) {
                uint32_t eP = 0; ReadProcessMemory(hProcess, (LPCVOID)((uintptr_t)aB + (i*4)), &eP, 4, NULL);
                if (eP == 0 || eP == playerPointer) continue;
                int eH = 0; ReadProcessMemory(hProcess, (LPCVOID)(eP + offset::health), &eH, 4, NULL);
                if (eH <= 0 || eH > 1000) continue;
                f = true;
                int eT = 0; ReadProcessMemory(hProcess, (LPCVOID)(eP + offset::team), &eT, 4, NULL);
                if (eT == myTeam && myTeam != -1 && !bShowTeam) continue;
                Vec3 eP3; ReadProcessMemory(hProcess, (LPCVOID)(eP + offset::pos_x), &eP3, 12, NULL);
                float dx = eP3.x - mP.x, dy = eP3.y - mP.y;
                float rX = dy * -s + dx * cV, rY = dy * cV + dx * s;
                float d = sqrt(rX*rX + rY*rY);
                if (d > 50.0f) { rX = (rX/d)*50.0f; rY = (rY/d)*50.0f; }
                ImVec2 dP(c.x + (rX/50.0f)*r, c.y - (rY/50.0f)*r);
                ImU32 col = (eT == myTeam && myTeam != -1) ? teamColor : enemyColor;
                dL->AddCircleFilled(dP, 4.0f, col); dL->AddCircle(dP, 4.5f, IM_COL32(0,0,0,255));
            }
            if (f) break;
        }
        if (f) break;
    }
    ImGui::End();
}
