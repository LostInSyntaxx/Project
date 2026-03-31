#pragma once
#include <cmath>

#define PI 3.141592653589793f

struct Vec3 {
    float x, y, z;
};
struct Vec2 {
    float x, y;
};
struct Vec4 {
    float x, y, z, w;
};

// World to Screen Matrix Multiplication (Converting 3D Coordinates to 2D Screen monitor pixels)
inline bool WorldToScreen(Vec3 pos, Vec2& screen, float matrix[16], int windowWidth, int windowHeight) {
    Vec4 clipCoords;
    clipCoords.x = pos.x * matrix[0] + pos.y * matrix[4] + pos.z * matrix[8]  + matrix[12];
    clipCoords.y = pos.x * matrix[1] + pos.y * matrix[5] + pos.z * matrix[9]  + matrix[13];
    clipCoords.z = pos.x * matrix[2] + pos.y * matrix[6] + pos.z * matrix[10] + matrix[14];
    clipCoords.w = pos.x * matrix[3] + pos.y * matrix[7] + pos.z * matrix[11] + matrix[15];

    if (clipCoords.w < 0.1f)
        return false;

    // Perspective Division
    Vec3 NDC;
    NDC.x = clipCoords.x / clipCoords.w;
    NDC.y = clipCoords.y / clipCoords.w;
    NDC.z = clipCoords.z / clipCoords.w;

    // Transform to Screen Coordinates (Windows goes from top to bottom)
    screen.x = (windowWidth / 2.0f * NDC.x) + (windowWidth / 2.0f);
    screen.y = -(windowHeight / 2.0f * NDC.y) + (windowHeight / 2.0f);
    return true;
}

// Calculate 3D Distance using Pythagorean theorem extension
inline float Get3DDistance(Vec3 src, Vec3 dst) {
    return sqrtf(powf(dst.x - src.x, 2) + powf(dst.y - src.y, 2) + powf(dst.z - src.z, 2));
}

// Calculate Angles required to look from 'src' to 'dst'
inline void CalcAngle(Vec3 src, Vec3 dst, float& yaw, float& pitch) {
    float deltaX = dst.x - src.x;
    float deltaY = dst.y - src.y;
    float deltaZ = dst.z - src.z;
    
    // 2D distance for Pitch hypotenuse
    float distXY = sqrtf(deltaX * deltaX + deltaY * deltaY);

    // Calculate Yaw & Pitch using atan2
    yaw = atan2f(deltaY, deltaX) * (180.0f / PI);
    pitch = atan2f(deltaZ, distXY) * (180.0f / PI);

    // AssaultCube specific compass alignment
    yaw += 90.0f;
    if (yaw > 360.0f) yaw -= 360.0f;
    if (yaw < 0.0f) yaw += 360.0f;
}
