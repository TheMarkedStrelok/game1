#pragma once

#include "vertex.hpp"

#include <cstdint>

inline constexpr float kTerrainSize = 250.0f;
inline constexpr float kTerrainHalf = kTerrainSize * 0.5f;
inline constexpr int kTerrainCells = 128;
inline constexpr int kTerrainVerts = kTerrainCells + 1;
inline constexpr int kTerrainMaxLayer = 8;
inline constexpr float kTerrainLayerDepth = 0.8f;
inline constexpr unsigned kTerrainVertexCapacity = 420000;
inline constexpr unsigned kTerrainIndexCapacity = 420000;

struct TerrainSupport {
    bool hit;
    float height;
};

void terrainReset();
float terrainBaseHeight(float x, float z);
bool terrainContains(float x, float z);
TerrainSupport terrainSupport(float x, float z);
int terrainExplode(float x, float y, float z, float radius, float damage);
bool terrainMeshDirty();
void terrainBuildMesh(Vertex* vertices, std::uint32_t* indices, unsigned& vertexCount, unsigned& indexCount);
