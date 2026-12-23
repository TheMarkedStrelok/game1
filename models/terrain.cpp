#include "terrain.hpp"

#include <cmath>

namespace {

constexpr float kStep = kTerrainSize / static_cast<float>(kTerrainCells);

std::uint8_t g_layer[kTerrainVerts][kTerrainVerts];
std::uint8_t g_hp[kTerrainVerts][kTerrainVerts];
bool g_dirty = true;

float hash2(int x, int z) {
    unsigned n = static_cast<unsigned>(x) * 374761393u + static_cast<unsigned>(z) * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return static_cast<float>(n & 0x00FFFFFFu) / 16777216.0f;
}

float smoother(float t) {
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float valueNoise(float x, float z) {
    const int x0 = static_cast<int>(std::floor(x));
    const int z0 = static_cast<int>(std::floor(z));
    const float tx = smoother(x - static_cast<float>(x0));
    const float tz = smoother(z - static_cast<float>(z0));
    const float a = hash2(x0, z0);
    const float b = hash2(x0 + 1, z0);
    const float c = hash2(x0, z0 + 1);
    const float d = hash2(x0 + 1, z0 + 1);
    const float ab = a + (b - a) * tx;
    const float cd = c + (d - c) * tx;
    return ab + (cd - ab) * tz;
}

int hardness(int layer) {
    const int hp = 36 + layer * 28;
    return hp > 250 ? 250 : hp;
}

float vertexHeight(int x, int z) {
    const float wx = -kTerrainHalf + static_cast<float>(x) * kStep;
    const float wz = -kTerrainHalf + static_cast<float>(z) * kStep;
    return terrainBaseHeight(wx, wz) - static_cast<float>(g_layer[x][z]) * kTerrainLayerDepth;
}

void triCorners(int cx, int cz, int tri, float out[3][3]) {
    const int corners[2][3][2] = {
        {{0, 0}, {0, 1}, {1, 0}},
        {{1, 0}, {0, 1}, {1, 1}},
    };
    for (int i = 0; i < 3; ++i) {
        const int vx = cx + corners[tri][i][0];
        const int vz = cz + corners[tri][i][1];
        out[i][0] = -kTerrainHalf + static_cast<float>(vx) * kStep;
        out[i][2] = -kTerrainHalf + static_cast<float>(vz) * kStep;
        out[i][1] = vertexHeight(vx, vz);
    }
}

bool locate(float x, float z, int& cx, int& cz, int& tri, float& height) {
    if (!terrainContains(x, z)) {
        return false;
    }
    float u = (x + kTerrainHalf) / kStep;
    float v = (z + kTerrainHalf) / kStep;
    cx = static_cast<int>(std::floor(u));
    cz = static_cast<int>(std::floor(v));
    if (cx < 0) cx = 0;
    if (cz < 0) cz = 0;
    if (cx >= kTerrainCells) cx = kTerrainCells - 1;
    if (cz >= kTerrainCells) cz = kTerrainCells - 1;
    const float fx = u - static_cast<float>(cx);
    const float fz = v - static_cast<float>(cz);
    tri = (fx + fz <= 1.0f) ? 0 : 1;

    float p[3][3];
    triCorners(cx, cz, tri, p);
    const float x0 = p[0][0], y0 = p[0][1], z0 = p[0][2];
    const float x1 = p[1][0], y1 = p[1][1], z1 = p[1][2];
    const float x2 = p[2][0], y2 = p[2][1], z2 = p[2][2];
    const float denom = (z1 - z2) * (x0 - x2) + (x2 - x1) * (z0 - z2);
    if (std::fabs(denom) < 0.00001f) {
        height = (y0 + y1 + y2) / 3.0f;
        return true;
    }
    const float w0 = ((z1 - z2) * (x - x2) + (x2 - x1) * (z - z2)) / denom;
    const float w1 = ((z2 - z0) * (x - x2) + (x0 - x2) * (z - z2)) / denom;
    const float w2 = 1.0f - w0 - w1;
    height = w0 * y0 + w1 * y1 + w2 * y2;
    return true;
}

void litColor(float height, int layer, float nx, float ny, float nz, float& r, float& g, float& b) {
    r = 0.24f;
    g = 0.56f;
    b = 0.22f;
    if (layer >= 4) {
        r = 0.30f;
        g = 0.27f;
        b = 0.24f;
    } else if (layer >= 2) {
        r = 0.40f;
        g = 0.33f;
        b = 0.23f;
    } else if (layer >= 1) {
        r = 0.36f;
        g = 0.40f;
        b = 0.24f;
    } else if (height > 2.2f) {
        r = 0.42f;
        g = 0.46f;
        b = 0.38f;
    }

    float ndotl = nx * kSunDirX + ny * kSunDirY + nz * kSunDirZ;
    if (ndotl < 0.0f) {
        ndotl = 0.0f;
    }
    const float light = 0.34f + 0.66f * ndotl;
    r *= light;
    g *= light;
    b *= light;
}

}  // namespace

void terrainReset() {
    for (int z = 0; z < kTerrainVerts; ++z) {
        for (int x = 0; x < kTerrainVerts; ++x) {
            g_layer[x][z] = 0;
            g_hp[x][z] = static_cast<std::uint8_t>(hardness(0));
        }
    }
    g_dirty = true;
}

float terrainBaseHeight(float x, float z) {
    const float broad = valueNoise(x * 0.016f, z * 0.016f);
    const float hills = valueNoise(x * 0.038f + 19.0f, z * 0.038f - 7.0f);
    const float detail = valueNoise(x * 0.080f - 3.0f, z * 0.080f + 11.0f);
    return broad * 1.8f + hills * 0.55f + detail * 0.12f;
}

bool terrainContains(float x, float z) {
    return x >= -kTerrainHalf && x <= kTerrainHalf && z >= -kTerrainHalf && z <= kTerrainHalf;
}

TerrainSupport terrainSupport(float x, float z) {
    TerrainSupport support{false, -1000.0f};
    int cx = 0;
    int cz = 0;
    int tri = 0;
    float height = 0.0f;
    if (!locate(x, z, cx, cz, tri, height)) {
        return support;
    }
    support.hit = true;
    support.height = height;
    return support;
}

int terrainExplode(float x, float y, float z, float radius, float damage) {
    int broken = 0;
    const float radiusSq = radius * radius;
    const int minX = static_cast<int>(std::floor((x - radius + kTerrainHalf) / kStep)) - 1;
    const int maxX = static_cast<int>(std::floor((x + radius + kTerrainHalf) / kStep)) + 1;
    const int minZ = static_cast<int>(std::floor((z - radius + kTerrainHalf) / kStep)) - 1;
    const int maxZ = static_cast<int>(std::floor((z + radius + kTerrainHalf) / kStep)) + 1;

    for (int vz = minZ; vz <= maxZ; ++vz) {
        for (int vx = minX; vx <= maxX; ++vx) {
            if (vx < 0 || vz < 0 || vx >= kTerrainVerts || vz >= kTerrainVerts) {
                continue;
            }
            const float wx = -kTerrainHalf + static_cast<float>(vx) * kStep;
            const float wz = -kTerrainHalf + static_cast<float>(vz) * kStep;
            const float wy = vertexHeight(vx, vz);
            const float dx = wx - x;
            const float dy = wy - y;
            const float dz = wz - z;
            const float distSq = dx * dx + dy * dy + dz * dz;
            if (distSq > radiusSq) {
                continue;
            }
            if (g_layer[vx][vz] >= kTerrainMaxLayer) {
                continue;
            }
            const float dist = std::sqrt(distSq);
            const float falloff = 0.45f + 0.55f * (1.0f - dist / radius);
            const int dealt = static_cast<int>(damage * falloff + 0.5f);
            if (dealt <= 0) {
                continue;
            }
            if (dealt < g_hp[vx][vz]) {
                g_hp[vx][vz] = static_cast<std::uint8_t>(g_hp[vx][vz] - dealt);
                g_dirty = true;
                continue;
            }
            g_layer[vx][vz] = static_cast<std::uint8_t>(g_layer[vx][vz] + 1);
            g_hp[vx][vz] = static_cast<std::uint8_t>(hardness(g_layer[vx][vz]));
            ++broken;
            g_dirty = true;
        }
    }
    return broken;
}

bool terrainMeshDirty() {
    return g_dirty;
}

void terrainBuildMesh(Vertex* vertices, std::uint32_t* indices, unsigned& vertexCount, unsigned& indexCount) {
    vertexCount = static_cast<unsigned>(kTerrainVerts * kTerrainVerts);
    indexCount = 0;

    for (int z = 0; z < kTerrainVerts; ++z) {
        for (int x = 0; x < kTerrainVerts; ++x) {
            const int left = x > 0 ? x - 1 : x;
            const int right = x + 1 < kTerrainVerts ? x + 1 : x;
            const int down = z > 0 ? z - 1 : z;
            const int up = z + 1 < kTerrainVerts ? z + 1 : z;
            float nx = vertexHeight(left, z) - vertexHeight(right, z);
            float ny = 2.0f * kStep;
            float nz = vertexHeight(x, down) - vertexHeight(x, up);
            const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
            nx /= length;
            ny /= length;
            nz /= length;

            const float height = vertexHeight(x, z);
            float r, g, b;
            litColor(height, g_layer[x][z], nx, ny, nz, r, g, b);
            vertices[z * kTerrainVerts + x] = {
                -kTerrainHalf + static_cast<float>(x) * kStep,
                height,
                -kTerrainHalf + static_cast<float>(z) * kStep,
                r, g, b,
            };
        }
    }

    for (int z = 0; z < kTerrainCells; ++z) {
        for (int x = 0; x < kTerrainCells; ++x) {
            const std::uint32_t i0 = static_cast<std::uint32_t>(z * kTerrainVerts + x);
            const std::uint32_t i1 = i0 + 1;
            const std::uint32_t i2 = i0 + static_cast<std::uint32_t>(kTerrainVerts);
            const std::uint32_t i3 = i2 + 1;
            indices[indexCount++] = i0;
            indices[indexCount++] = i2;
            indices[indexCount++] = i1;
            indices[indexCount++] = i1;
            indices[indexCount++] = i2;
            indices[indexCount++] = i3;
        }
    }

    g_dirty = false;
}
