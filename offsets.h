#pragma once

#include <cstdint>

namespace offset {
    // Base Pointers
    const uintptr_t localPlayer = 0x17E0A8; // From CE
    const uintptr_t entityList = 0x18AC04;  // From CE
    const uintptr_t viewMatrix = 0x17DFD0;  // From CE Formula
    
    
    const uintptr_t pos_x_head = 0x4;
    const uintptr_t pos_y_head = 0x8; // Fixed alignment from 0x9
    const uintptr_t pos_z_head = 0xC;
    const uintptr_t pos_x = 0x28;
    const uintptr_t pos_y = 0x2C;
    const uintptr_t pos_z = 0x30;
    
    // View Angles
    const uintptr_t angle_x = 0x34;
    const uintptr_t angle_y = 0x38;
    const uintptr_t angle_z = 0x3C;
    
    // Player Stats
    const uintptr_t health = 0xEC;
    const uintptr_t armor = 0xF0;
    const uintptr_t rifle_ammo = 0x140; 
    const uintptr_t pistol_ammo = 0x12C;
    const uintptr_t carbine_ammo = 0x130;
    const uintptr_t shotgun_ammo = 0x134;
    const uintptr_t smg_ammo = 0x138;
    const uintptr_t sniper_ammo = 0x13C;
    const uintptr_t grenade_ammo = 0x144;
    const uintptr_t akimbo_ammo = 0x118;
    const uintptr_t currentWeapon = 0x364; // Pointer to Current Weapon (v1.3.0.2)
    const uintptr_t quickReload = 0x164;
    
    // Info
    const uintptr_t player_name = 0x205;
    const uintptr_t team = 0x30C;
    
    // Code Offsets (For Patching)
    const uintptr_t noRecoilAddr = 0xC2EC8; // Instruction: divss xmm7, xmm4 (4 bytes: F3 0F 5E CC)
    
    void PrintAllOffsets();
}
