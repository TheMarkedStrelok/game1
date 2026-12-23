#pragma once

#include "vertex.hpp"

#include <vector>

struct WeaponMesh {
    std::vector<Vertex> verts;
    float minX = 0.0f;
    float maxX = 0.0f;
    float minY = 0.0f;
    float maxY = 0.0f;
    float minZ = 0.0f;
    float maxZ = 0.0f;
    float barrelY = 0.0f;
    float railY = 0.0f;
    float railZ = 0.0f;
};

struct WeaponDef {
    const char* name;
    const char* shortName;
    const wchar_t* file;
    bool automatic;
    bool pistol;
    float fireDelay;
    float volume;
    bool sniper;
    bool hitscan;
    float damage;
};

struct AttachDef {
    const char* name;
    const wchar_t* file;
    bool optic;
};

inline constexpr int kWeaponCount = 15;
inline constexpr int kAttachCount = 6;
inline constexpr int kMeshGun = 0;
inline constexpr int kMeshOptic = 1;
inline constexpr int kMeshMuzzle = 2;

const WeaponDef& weaponDef(int index);
const AttachDef& attachDef(int index);
bool loadWeaponMesh(const wchar_t* path, float targetLength, WeaponMesh& out, int kind);
