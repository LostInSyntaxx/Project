#include <Windows.h>
#include <iostream>
#include <thread>
#include <d3d11.h>

#include "process.h"
#include "offsets.h"

// ImGui Headers
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "Math.h"
#include "Aimbot.h"
#include "ESP.h"

// ==========================================
// GLOBALS
// ==========================================
bool bGodMode = false;
bool bInfArmor = false;
bool bInfAmmo = false;
bool bNoRecoil = false; // New: No Recoil Toggle
bool bAimbot = false;
int g_aimBone = 0; // 0: Head, 1: Body, 2: Random
int g_aimKey = 0;  // 0: Right Click, 1: Left Shift, 2: Left Alt
bool bShowFOV = true;
float g_aimbotFOV = 100.0f;
float g_aimSmoothing = 5.0f; // New AI Smoothness variable
bool bESP = false;
bool bRadar = false;
bool bSkeleton = false; // Fake spine
bool bSnaplines = false; // Tracers
bool bTextInfo = false; // Enemy info text
int g_espBoxType = 0; // 0: 2D Box, 1: 3D Box
bool bShowTeam = false; // By default only show enemies
bool bShowMenu = true;
bool bShowFPS = true; // New: FPS Counter Toggle
bool bItemESP = true; // New: Item ESP Toggle
float g_colorEnemy[3] = { 1.0f, 0.2f, 0.2f }; // Red
float g_colorTeam[3] = { 0.2f, 0.8f, 1.0f };  // Cyan

// Shared Process Globals for the Graphics Thread to use
HANDLE g_hProcess = NULL;
uintptr_t g_moduleBase = 0;
uintptr_t g_playerPointer = 0;
int g_myTeam = -1;
int g_windowWidth = 800;
int g_windowHeight = 600;

// DirectX / Overlay Globals
ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
IDXGISwapChain* g_pSwapChain = nullptr;
bool g_SwapChainOccluded = false;
UINT g_ResizeWidth = 0, g_ResizeHeight = 0;
ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

// External window stuff required for ImGui inputs
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Forward Declares
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// ==========================================
// BACKGROUND HACK THREAD
// ==========================================
void HackThread() {
    const wchar_t* processName = L"t.exe"; 
    DWORD procId = 0;
    
    // Keep scanning until we find the game
    while (!procId) {
        procId = GetProcessID(processName);
        if (!procId) {
            processName = L"ac_client.exe"; 
            procId = GetProcessID(processName);
        }
        Sleep(100);
    }
    
    uintptr_t moduleBase = GetModuleBaseAddress(procId, processName);
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, procId);
    
    if (hProcess) {
        uintptr_t localPlayerAddress = moduleBase + offset::localPlayer;
        uintptr_t playerPointer = 0;

        int freezeVal = 1337;
        int ammoVal   = 999;

        // Infinite Background Logic Loop
        while (true) {
            ReadProcessMemory(hProcess, (LPCVOID)localPlayerAddress, &playerPointer, sizeof(playerPointer), NULL);
            
            if (playerPointer != 0) {
                // Share with our Graphics Thread (ESP)
                g_hProcess = hProcess;
                g_moduleBase = moduleBase;
                g_playerPointer = playerPointer;
                ReadProcessMemory(hProcess, (LPCVOID)(playerPointer + offset::team), &g_myTeam, sizeof(int), NULL);

                if (bGodMode) {
                    WriteProcessMemory(hProcess, (LPVOID)(playerPointer + offset::health), &freezeVal, sizeof(freezeVal), NULL);
                }
                if (bInfArmor) {
                    WriteProcessMemory(hProcess, (LPVOID)(playerPointer + offset::armor), &freezeVal, sizeof(freezeVal), NULL);
                }
                if (bInfAmmo) {
                    WriteProcessMemory(hProcess, (LPVOID)(playerPointer + offset::rifle_ammo), &ammoVal, sizeof(ammoVal), NULL);
                }

                // --- No Recoil Code Patch ---
                static bool lastNoRecoilState = false;
                if (bNoRecoil != lastNoRecoilState) {
                    if (bNoRecoil) {
                        // NOP: divss xmm7, xmm4 (4 bytes: F3 0F 5E CC)
                        unsigned char nop_bytes[] = { 0x90, 0x90, 0x90, 0x90 };
                        DWORD oldProtect;
                        VirtualProtectEx(hProcess, (LPVOID)(moduleBase + offset::noRecoilAddr), 4, PAGE_EXECUTE_READWRITE, &oldProtect);
                        WriteProcessMemory(hProcess, (LPVOID)(moduleBase + offset::noRecoilAddr), nop_bytes, 4, NULL);
                        VirtualProtectEx(hProcess, (LPVOID)(moduleBase + offset::noRecoilAddr), 4, oldProtect, &oldProtect);
                    } else {
                        // RESTORE: divss xmm7, xmm4
                        unsigned char orig_bytes[] = { 0xF3, 0x0F, 0x5E, 0xCC };
                        DWORD oldProtect;
                        VirtualProtectEx(hProcess, (LPVOID)(moduleBase + offset::noRecoilAddr), 4, PAGE_EXECUTE_READWRITE, &oldProtect);
                        WriteProcessMemory(hProcess, (LPVOID)(moduleBase + offset::noRecoilAddr), orig_bytes, 4, NULL);
                        VirtualProtectEx(hProcess, (LPVOID)(moduleBase + offset::noRecoilAddr), 4, oldProtect, &oldProtect);
                    }
                    lastNoRecoilState = bNoRecoil;
                }

                // Determine if Aim Key is pressed
                bool bAimKeyPressed = false;
                if (g_aimKey == 0) bAimKeyPressed = (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
                else if (g_aimKey == 1) bAimKeyPressed = (GetAsyncKeyState(VK_LSHIFT) & 0x8000);
                else if (g_aimKey == 2) bAimKeyPressed = (GetAsyncKeyState(VK_LMENU) & 0x8000);

                // Call our beautifully separated Aimbot class!
                if (bAimbot && bAimKeyPressed) {
                    Aimbot::Run(hProcess, moduleBase, playerPointer, g_myTeam, g_aimbotFOV, g_windowWidth, g_windowHeight, g_aimBone, g_aimSmoothing);
                }
            } else {
                g_playerPointer = 0; // Prevent ESP from trying to draw when dead/loading
            }
            Sleep(10);
        }
        CloseHandle(hProcess);
    }
}

// ==========================================
// PROGRAM START (DX11 OVELAY)
// ==========================================
int main() {
    // Hide Console
    HWND consoleWnd = GetConsoleWindow();
    if(consoleWnd) { ShowWindow(consoleWnd, SW_HIDE); }

    // Start background memory writer
    std::thread hack(HackThread);
    hack.detach();

    // Create Transparent Overlay Window
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"AntiGravityOverlay", nullptr };
    ::RegisterClassExW(&wc);
    
    HWND hwnd = ::CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED, // Fixed: Removed WS_EX_TRANSPARENT so the menu is clickable initially!
        wc.lpszClassName, L"AssaultCube ImGui Hack", 
        WS_POPUP, 
        100, 100, 800, 600, 
        nullptr, nullptr, wc.hInstance, nullptr);

    // Make window background transparent using Layered Attributes
    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY);

    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    
    // CUSTOM RED & DARK THEME (#111111 and #E94D54) Lookalike
    ImGuiStyle& style = ImGui::GetStyle();
    
    // Core Backgrounds
    style.Colors[ImGuiCol_WindowBg]       = ImVec4(0.07f, 0.07f, 0.07f, 1.00f); // Very Dark Gray
    style.Colors[ImGuiCol_ChildBg]        = ImVec4(0.09f, 0.09f, 0.09f, 1.00f);
    style.Colors[ImGuiCol_PopupBg]        = ImVec4(0.07f, 0.07f, 0.07f, 1.00f);

    // Titles and Headers (Red Theme)
    style.Colors[ImGuiCol_TitleBg]        = ImVec4(0.91f, 0.30f, 0.33f, 1.00f); // #E94D54 Red
    style.Colors[ImGuiCol_TitleBgActive]  = ImVec4(0.91f, 0.30f, 0.33f, 1.00f);
    style.Colors[ImGuiCol_TitleBgCollapsed]=ImVec4(0.91f, 0.30f, 0.33f, 1.00f);
    
    style.Colors[ImGuiCol_Header]         = ImVec4(0.91f, 0.30f, 0.33f, 0.40f);
    style.Colors[ImGuiCol_HeaderHovered]  = ImVec4(0.91f, 0.30f, 0.33f, 0.70f); 
    style.Colors[ImGuiCol_HeaderActive]   = ImVec4(0.91f, 0.30f, 0.33f, 1.00f);

    // Borders
    style.Colors[ImGuiCol_Border]         = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    style.Colors[ImGuiCol_BorderShadow]   = ImVec4(0.000f, 0.000f, 0.000f, 0.00f);

    // Interactive Elements (Checkboxes, Frames)
    style.Colors[ImGuiCol_FrameBg]        = ImVec4(0.15f, 0.15f, 0.15f, 1.00f); 
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.20f, 0.20f, 0.20f, 1.00f); 
    style.Colors[ImGuiCol_FrameBgActive]  = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);

    // Red Accents (Checkmarks and Sliders)
    style.Colors[ImGuiCol_CheckMark]      = ImVec4(0.91f, 0.30f, 0.33f, 1.00f); // Red Checkmark
    style.Colors[ImGuiCol_SliderGrab]     = ImVec4(0.91f, 0.30f, 0.33f, 1.00f);
    style.Colors[ImGuiCol_SliderGrabActive]=ImVec4(0.95f, 0.35f, 0.38f, 1.00f);

    // Buttons (Base inactive state: Dark Gray)
    style.Colors[ImGuiCol_Button]         = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
    style.Colors[ImGuiCol_ButtonHovered]  = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    style.Colors[ImGuiCol_ButtonActive]   = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);

    // Text color
    style.Colors[ImGuiCol_Text]           = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);

    // Smoothing borders and corners
    style.WindowRounding    = 6.0f;
    style.ChildRounding     = 4.0f;
    style.FrameRounding     = 4.0f;
    style.PopupRounding     = 4.0f;
    style.GrabRounding      = 4.0f;
    style.WindowBorderSize  = 1.0f;
    style.FrameBorderSize   = 1.0f;

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Main render loop
    bool done = false;
    while (!done) {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done) break;

        // Toggle menu with INSERT key
        if (GetAsyncKeyState(VK_INSERT) & 1) {
            bShowMenu = !bShowMenu;
            // Toggle click-through transparency when menu is hidden
            if (bShowMenu) {
                SetWindowLong(hwnd, GWL_EXSTYLE, WS_EX_TOPMOST | WS_EX_LAYERED);
            } else {
                SetWindowLong(hwnd, GWL_EXSTYLE, WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED);
            }
        }

    
        HWND gameHwnd = FindWindowW(NULL, L"AssaultCube");
        if (gameHwnd) {
            RECT clientRect;
            GetClientRect(gameHwnd, &clientRect);
            
            POINT ptClientUL = { clientRect.left, clientRect.top };
            ClientToScreen(gameHwnd, &ptClientUL);
            
            int width = clientRect.right - clientRect.left;
            int height = clientRect.bottom - clientRect.top;
            
            static int oldWidth=0, oldHeight=0, oldX=0, oldY=0;
            if (width != oldWidth || height != oldHeight || ptClientUL.x != oldX || ptClientUL.y != oldY) {
                MoveWindow(hwnd, ptClientUL.x, ptClientUL.y, width, height, TRUE);
                g_windowWidth = width;
                g_windowHeight = height;
                oldWidth = width; oldHeight = height; oldX = ptClientUL.x; oldY = ptClientUL.y;
            }
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

    
        if (bShowMenu) {
            ImGui::SetNextWindowSize(ImVec2(550, 360), ImGuiCond_FirstUseEver);
            ImGui::Begin("Menu", &bShowMenu, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);

            static int activeTab = 0;

            // ===================================
            // Left Pane: Navigation
            // ===================================
            ImGui::BeginChild("TabsPane", ImVec2(140, 0), true);
            
            auto DrawMenuTab = [](const char* label, int tabIndex) {
                bool isSelected = (activeTab == tabIndex);
                if (isSelected) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.91f, 0.30f, 0.33f, 1.0f)); // Red Base
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.95f, 0.35f, 0.38f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.85f, 0.25f, 0.28f, 1.0f));
                }
                
                if (ImGui::Button(label, ImVec2(-1, 40))) {
                    activeTab = tabIndex;
                }
                
                if (isSelected) {
                    ImGui::PopStyleColor(3);
                }
                ImGui::Spacing();
            };

            ImGui::Spacing();
            DrawMenuTab("Aimbot", 0);
            DrawMenuTab("ESP", 1);
            DrawMenuTab("Colors", 4);
            DrawMenuTab("Misc", 2);
            DrawMenuTab("Config", 3);

            ImGui::EndChild();

            ImGui::SameLine();

            // ===================================
            // Right Pane: Content
            // ===================================
            ImGui::BeginChild("ContentPane", ImVec2(0, 0), true);

            if (activeTab == 0) { // Aimbot
                ImGui::Text("Aimbot Settings");
                ImGui::Separator();
                ImGui::Spacing();
                
                ImGui::Checkbox("Enable Aimbot Lock-on", &bAimbot);
                if (bAimbot) {
                    ImGui::Spacing();
                    const char* aimKeys[] = { "Right Click", "Left Shift", "Left Alt" };
                    ImGui::Combo("Aim Key", &g_aimKey, aimKeys, IM_ARRAYSIZE(aimKeys));

                    const char* aimBones[] = { "Head", "Body", "Random" };
                    ImGui::Combo("Target Bone", &g_aimBone, aimBones, IM_ARRAYSIZE(aimBones));
                    
                    ImGui::Spacing();
                    ImGui::Checkbox("Draw Aimbot FOV Circle", &bShowFOV);
                    ImGui::SliderFloat("FOV Radius", &g_aimbotFOV, 10.0f, 600.0f, "%.0f px");

                    ImGui::Spacing();
                    ImGui::SliderFloat("AI Smooth Mode", &g_aimSmoothing, 1.0f, 20.0f, "%.1f");
                }
            }
            else if (activeTab == 1) { // ESP
                ImGui::Text("Visuals (ESP)");
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::Checkbox("Enable Visual ESP", &bESP);
                if (bESP) {
                    ImGui::Spacing();
                    const char* boxTypes[] = { "2D Box Outline", "3D Bounding Box", "2D Corner Box" };
                    ImGui::Combo("ESP Style", &g_espBoxType, boxTypes, IM_ARRAYSIZE(boxTypes));
                    ImGui::Checkbox("Skeleton (Fake Spine)", &bSkeleton);
                    ImGui::Checkbox("Snaplines (Tracers)", &bSnaplines);
                    ImGui::Checkbox("Text Info (Name/HP/Dist)", &bTextInfo);
                    ImGui::Checkbox("Draw Items (Pickups)", &bItemESP);
                    ImGui::Checkbox("Draw Teammates (Blue Boxes)", &bShowTeam);
                }
            }
            else if (activeTab == 2) { // Misc
                ImGui::Text("Miscellaneous");
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::Checkbox("God Mode (1337 HP)", &bGodMode);
                ImGui::Checkbox("Infinite Armor", &bInfArmor);
                ImGui::Checkbox("Infinite Rifle Ammo", &bInfAmmo);
                ImGui::Checkbox("No Recoil (Instant Patch)", &bNoRecoil);
                
                ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
                
                ImGui::Checkbox("Enable 2D Radar Window", &bRadar);
                ImGui::Checkbox("Show FPS Counter", &bShowFPS);
            }
            else if (activeTab == 4) { // Colors
                ImGui::Text("Color Customization");
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::ColorEdit3("Color Enemy", g_colorEnemy, ImGuiColorEditFlags_NoInputs);
                ImGui::ColorEdit3("Color Team", g_colorTeam, ImGuiColorEditFlags_NoInputs);
                
                ImGui::Spacing();
                ImGui::TextDisabled("Modify colors for boxes, skeletons, and tracers.");
            }
            else if (activeTab == 3) { // Config
                ImGui::Text("Configuration");
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextWrapped("Configuration and layout changes are applied automatically.");
                ImGui::Spacing();ImGui::Spacing();

                if (ImGui::Button("Exit Cheat", ImVec2(120, 40))) {
                    done = true; // Safely kills the cheat
                }
            }

            ImGui::EndChild();

            ImGui::End();
        }

        if (bAimbot && bShowFOV) {
            // Shadow / Outline (Black)
            ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(g_windowWidth / 2.0f, g_windowHeight / 2.0f), g_aimbotFOV, IM_COL32(0, 0, 0, 255), 128, 2.5f);
            
            // Core line (Crisp White)
            ImGui::GetBackgroundDrawList()->AddCircle(ImVec2(g_windowWidth / 2.0f, g_windowHeight / 2.0f), g_aimbotFOV, IM_COL32(255, 255, 255, 255), 128, 1.0f);
        }

        if (bESP && g_hProcess != NULL) {
            ESP::Render(g_hProcess, g_moduleBase, g_playerPointer, g_myTeam, g_windowWidth, g_windowHeight, bShowTeam, g_espBoxType, bSkeleton, bSnaplines, bTextInfo, bItemESP, g_colorEnemy, g_colorTeam);
        }

        if (bRadar && g_hProcess != NULL) {
            ESP::RenderRadar(g_hProcess, g_moduleBase, g_playerPointer, g_myTeam, bShowTeam, g_colorEnemy, g_colorTeam);
        }

        if (bShowFPS) {
            char fpsText[32];
            sprintf_s(fpsText, "Overlay FPS: %.0f", ImGui::GetIO().Framerate);
            ImVec2 fpsPos((float)(g_windowWidth - 140), 15.0f);
            // Black Shadow
            ImGui::GetBackgroundDrawList()->AddText(ImVec2(fpsPos.x + 1, fpsPos.y + 1), IM_COL32(0, 0, 0, 255), fpsText);
            ImGui::GetBackgroundDrawList()->AddText(ImVec2(fpsPos.x - 1, fpsPos.y - 1), IM_COL32(0, 0, 0, 255), fpsText);
            ImGui::GetBackgroundDrawList()->AddText(ImVec2(fpsPos.x + 1, fpsPos.y - 1), IM_COL32(0, 0, 0, 255), fpsText);
            ImGui::GetBackgroundDrawList()->AddText(ImVec2(fpsPos.x - 1, fpsPos.y + 1), IM_COL32(0, 0, 0, 255), fpsText);
            // Neon Green Text
            ImGui::GetBackgroundDrawList()->AddText(fpsPos, IM_COL32(50, 255, 50, 255), fpsText);
        }
        // ------------------------------------------

        ImGui::Render();
        const float clear_color_with_alpha[4] = { 0.0f, 0.0f, 0.0f, 0.0f }; // Solid black clear for transparency keying
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        
        g_pSwapChain->Present(1, 0); // VSYNC ON
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

// ==========================================
// DX11 BOILERPLATE CODE
// ==========================================
bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg) {
    case WM_SIZE:
        if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) 
            return 0; // Disable ALT application menu
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}
