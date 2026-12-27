#pragma once

#include "vertex.hpp"

#include <cstdint>

inline constexpr float kTerrainSize = 80.0f;
inline constexpr float kTerrainHalf = kTerrainSize * 0.5f;
inline constexpr float kBlueSpawnX = -35.0f;
inline constexpr float kBlueSpawnZ = -35.0f;
inline constexpr float kRedSpawnX = 35.0f;
inline constexpr float kRedSpawnZ = 35.0f;
inline constexpr float kBlueBuildingX = -22.0f;
inline constexpr float kBlueBuildingZ = -22.0f;
inline constexpr float kRedBuildingX = 22.0f;
inline constexpr float kRedBuildingZ = 22.0f;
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

inline constexpr unsigned kSceneryVertexCapacity = 1200000;
inline constexpr unsigned kWaterVertexCapacity = 16384;
inline constexpr int kShadowBoxMax = 512;
inline constexpr int kBuildOccNX = 21;
inline constexpr int kBuildOccNY = 13;
inline constexpr int kBuildOccNZ = 18;

void terrainReset();
void terrainSetSeed(unsigned seed);
unsigned terrainSeed();
float terrainBaseHeight(float x, float z);
bool terrainContains(float x, float z);
TerrainSupport terrainSupport(float x, float z);
int terrainExplode(float x, float y, float z, float radius, float damage);
bool terrainMeshDirty();
void terrainBuildMesh(Vertex* vertices, std::uint32_t* indices, unsigned& vertexCount, unsigned& indexCount);
float terrainRiverCenterZ(float x);
float terrainRiverHalfWidth(float x);
void scenerySetWeather(int weather);
void sceneryBuildMesh(Vertex* vertices, unsigned capacity, unsigned& vertexCount);
void sceneryBuildLeaves(Vertex* vertices, unsigned capacity, unsigned& vertexCount);
void sceneryBuildWaterMesh(Vertex* vertices, unsigned capacity, unsigned& vertexCount);
float sceneryWaterHeight(float x);
void terrainFillPbrMask(unsigned char* rgba);
bool sceneryUpdate(float dt);
bool sceneryMeshDirty();
bool sceneryBlocksMove(float x, float feetY, float z);
bool scenerySupport(float x, float z, float& height);
bool buildingSupport(float x, float z, float feetY, float& height);
bool sceneryBlocksShot(float x, float y, float z);
int buildingExplode(float x, float y, float z, float radius, float damage);
bool buildingMeshDirty();
void terrainFillHeights(float* heights);
int sceneryFillShadowBoxes(float* boxes, int maxBoxes);
void sceneryFillBuildOcc(int building, unsigned char* cells);
void sceneryBuildingFrame(int building, float& x, float& z, float& yaw, float& baseY);
