#pragma once

#include "vertex.hpp"

inline constexpr unsigned kPlayerVertexCapacity = 2048;

struct PlayerPose {
    float x;
    float y;
    float z;
    float yaw;
    float heightScale;
    float walkPhase;
    float moveBlend;
    bool crouching;
    bool grounded;
    float digBlend;
    float digPhase;
};

unsigned buildPlayerMesh(const PlayerPose& pose, Vertex* out, unsigned capacity);
