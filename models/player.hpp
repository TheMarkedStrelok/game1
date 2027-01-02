#pragma once

#include "vertex.hpp"

inline constexpr unsigned kPlayerVertexCapacity = 65536;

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
    int team;
    float animTime;
    float shootBlend;
    bool ragdoll;
    float ragdollTime;
};

bool loadPlayerModels();
unsigned buildPlayerMesh(const PlayerPose& pose, Vertex* out, unsigned capacity);
unsigned buildPlayerMeshLocal(const PlayerPose& pose, Vertex* out, unsigned capacity);
bool playerRightHand(const PlayerPose& pose, float& x, float& y, float& z);
