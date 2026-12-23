#pragma once

struct Vertex {
    float x, y, z;
    float r, g, b;
};

// Sun sits halfway up the sky: 45 degrees above the horizon.
inline constexpr float kSunDirX = 0.4330127f;
inline constexpr float kSunDirY = 0.7071068f;
inline constexpr float kSunDirZ = 0.5583380f;
