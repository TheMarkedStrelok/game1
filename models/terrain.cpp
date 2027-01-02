#include "terrain.hpp"

#include <cmath>
#include <vector>

namespace {

constexpr float kStep = kTerrainSize / static_cast<float>(kTerrainCells);

std::uint8_t g_layer[kTerrainVerts][kTerrainVerts];
std::uint8_t g_hp[kTerrainVerts][kTerrainVerts];
bool g_dirty = true;
unsigned g_worldSeed = 1;

float hash2(int x, int z) {
    unsigned n = static_cast<unsigned>(x) * 374761393u + static_cast<unsigned>(z) * 668265263u + g_worldSeed * 747796405u;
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

void litColor(float height, int layer, float nx, float ny, float nz, float riverDist, float riverHalf, float& r, float& g, float& b) {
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
    if (layer == 0 && riverDist < riverHalf) {
        r = 0.28f;
        g = 0.30f;
        b = 0.22f;
    } else if (layer == 0 && riverDist < riverHalf + 2.2f) {
        r = 0.46f;
        g = 0.42f;
        b = 0.26f;
    }
    (void)nx;
    (void)ny;
    (void)nz;
}

}  // namespace

struct SceneryProp {
    float x;
    float y;
    float z;
    float radius;
    float height;
    float yaw;
    float hx;
    float hz;
    float restY;
    float fall;
    float fallVel;
    int kind;
    bool falling;
};

std::vector<SceneryProp> g_props;
int g_weather = 0;
bool g_sceneryDirty = false;

void sceneryReset();

void terrainSetSeed(unsigned seed) {
    g_worldSeed = seed == 0 ? 1u : seed;
    terrainReset();
}

unsigned terrainSeed() {
    return g_worldSeed;
}

void terrainReset() {
    for (int z = 0; z < kTerrainVerts; ++z) {
        for (int x = 0; x < kTerrainVerts; ++x) {
            g_layer[x][z] = 0;
            g_hp[x][z] = static_cast<std::uint8_t>(hardness(0));
        }
    }
    g_dirty = true;
    sceneryReset();
}

float terrainRiverCenterZ(float x) {
    const float phase = static_cast<float>(g_worldSeed % 17) * 0.37f;
    const float shift = static_cast<float>(g_worldSeed % 5) * 0.28f;
    return shift + std::sin(x * 0.070f + phase) * 3.4f + std::sin(x * 0.14f + 1.1f + phase) * 1.5f;
}

float terrainRiverHalfWidth(float x) {
    return 3.6f + valueNoise(x * 0.055f, 4.2f) * 1.4f;
}

float riverDistance(float x, float z) {
    const float center = terrainRiverCenterZ(x);
    const float slope = (terrainRiverCenterZ(x + 0.6f) - terrainRiverCenterZ(x - 0.6f)) / 1.2f;
    return std::fabs(z - center) / std::sqrt(1.0f + slope * slope);
}

float terrainBaseHeight(float x, float z) {
    const float broad = valueNoise(x * 0.016f, z * 0.016f);
    const float hills = valueNoise(x * 0.038f + 19.0f, z * 0.038f - 7.0f);
    const float detail = valueNoise(x * 0.080f - 3.0f, z * 0.080f + 11.0f);
    float height = broad * 1.8f + hills * 0.55f + detail * 0.12f;
    const float half = terrainRiverHalfWidth(x);
    const float dist = riverDistance(x, z);
    if (dist < half) {
        const float t = 1.0f - dist / half;
        height -= (0.55f + 0.70f * t) * t;
    } else if (dist < half + 2.4f) {
        const float t = 1.0f - (dist - half) / 2.4f;
        height += 0.08f * t;
    }
    return height;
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
            const float wx = -kTerrainHalf + static_cast<float>(x) * kStep;
            const float wz = -kTerrainHalf + static_cast<float>(z) * kStep;
            float r, g, b;
            litColor(height, g_layer[x][z], nx, ny, nz, riverDistance(wx, wz), terrainRiverHalfWidth(wx), r, g, b);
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

namespace {

void pushVert(Vertex* vertices, unsigned capacity, unsigned& count, float x, float y, float z, float r, float g, float b) {
    if (count >= capacity) {
        return;
    }
    vertices[count++] = {x, y, z, r, g, b};
}

void pushTri(Vertex* vertices, unsigned capacity, unsigned& count,
             float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2,
             float r, float g, float b) {
    pushVert(vertices, capacity, count, x0, y0, z0, r, g, b);
    pushVert(vertices, capacity, count, x1, y1, z1, r, g, b);
    pushVert(vertices, capacity, count, x2, y2, z2, r, g, b);
}

void addBox(Vertex* vertices, unsigned capacity, unsigned& count, float x, float y, float z, float hx, float hy, float hz, float yaw, float r, float g, float b) {
    const float cs = std::cos(yaw);
    const float sn = std::sin(yaw);
    float p[8][3];
    const float lx[8] = {-hx, hx, hx, -hx, -hx, hx, hx, -hx};
    const float ly[8] = {0.0f, 0.0f, 0.0f, 0.0f, hy, hy, hy, hy};
    const float lz[8] = {-hz, -hz, hz, hz, -hz, -hz, hz, hz};
    for (int i = 0; i < 8; ++i) {
        p[i][0] = x + lx[i] * cs - lz[i] * sn;
        p[i][1] = y + ly[i];
        p[i][2] = z + lx[i] * sn + lz[i] * cs;
    }
    const int faces[6][4] = {
        {0, 1, 2, 3}, {4, 7, 6, 5}, {0, 4, 5, 1}, {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 5, 6, 2},
    };
    for (int f = 0; f < 6; ++f) {
        const int* q = faces[f];
        pushTri(vertices, capacity, count, p[q[0]][0], p[q[0]][1], p[q[0]][2], p[q[1]][0], p[q[1]][1], p[q[1]][2], p[q[2]][0], p[q[2]][1], p[q[2]][2], r, g, b);
        pushTri(vertices, capacity, count, p[q[0]][0], p[q[0]][1], p[q[0]][2], p[q[2]][0], p[q[2]][1], p[q[2]][2], p[q[3]][0], p[q[3]][1], p[q[3]][2], r, g, b);
    }
}

void fallTreePoint(const SceneryProp& prop, float& x, float& y, float& z) {
    if (prop.fall <= 0.0f) {
        return;
    }
    const float angle = prop.fall * 1.45f;
    const float cs = std::cos(angle);
    const float sn = std::sin(angle);
    const float dirX = std::cos(prop.yaw);
    const float dirZ = std::sin(prop.yaw);
    const float lx = x - prop.x;
    const float ly = y - prop.y;
    const float lz = z - prop.z;
    const float along = lx * dirX + lz * dirZ;
    const float side = -lx * dirZ + lz * dirX;
    const float fallenAlong = along * cs + ly * sn;
    const float fallenY = -along * sn + ly * cs;
    x = prop.x + dirX * fallenAlong - dirZ * side;
    y = prop.y + fallenY;
    z = prop.z + dirZ * fallenAlong + dirX * side;
}

void transformTreeVerts(Vertex* vertices, unsigned start, unsigned count, const SceneryProp& prop) {
    for (unsigned i = start; i < count; ++i) {
        fallTreePoint(prop, vertices[i].x, vertices[i].y, vertices[i].z);
    }
}

void addCone(Vertex* vertices, unsigned capacity, unsigned& count, float x, float y, float z, float radius, float height, float r, float g, float b) {
    const int sides = 14;
    for (int i = 0; i < sides; ++i) {
        const float a0 = static_cast<float>(i) * 6.2831853f / static_cast<float>(sides);
        const float a1 = static_cast<float>(i + 1) * 6.2831853f / static_cast<float>(sides);
        const float x0 = x + std::cos(a0) * radius;
        const float z0 = z + std::sin(a0) * radius;
        const float x1 = x + std::cos(a1) * radius;
        const float z1 = z + std::sin(a1) * radius;
        pushTri(vertices, capacity, count, x, y + height, z, x0, y, z0, x1, y, z1, r, g, b);
        pushTri(vertices, capacity, count, x, y, z, x1, y, z1, x0, y, z0, r * 0.82f, g * 0.82f, b * 0.82f);
    }
}

float treeRand(const SceneryProp& prop, int salt) {
    const int ix = static_cast<int>(std::floor(prop.x * 17.0f));
    const int iz = static_cast<int>(std::floor(prop.z * 17.0f));
    return hash2(ix + salt * 19, iz - salt * 29);
}

void limbBasis(float dx, float dy, float dz, float& ax, float& ay, float& az, float& bx, float& by, float& bz) {
    float ux = 0.0f;
    float uy = 1.0f;
    float uz = 0.0f;
    if (std::fabs(dy) > 0.92f) {
        ux = 1.0f;
        uy = 0.0f;
    }
    ax = dy * uz - dz * uy;
    ay = dz * ux - dx * uz;
    az = dx * uy - dy * ux;
    const float al = std::sqrt(ax * ax + ay * ay + az * az);
    const float invA = al > 0.0001f ? 1.0f / al : 1.0f;
    ax *= invA;
    ay *= invA;
    az *= invA;
    bx = dy * az - dz * ay;
    by = dz * ax - dx * az;
    bz = dx * ay - dy * ax;
}

void addLimb(Vertex* vertices, unsigned capacity, unsigned& count,
             float x0, float y0, float z0, float x1, float y1, float z1,
             float r0, float r1, float cr, float cg, float cb) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float dz = z1 - z0;
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 0.001f) {
        return;
    }
    dx /= len;
    dy /= len;
    dz /= len;
    float ax, ay, az, bx, by, bz;
    limbBasis(dx, dy, dz, ax, ay, az, bx, by, bz);
    const int sides = 5;
    for (int i = 0; i < sides; ++i) {
        const float a0 = static_cast<float>(i) * 6.2831853f / static_cast<float>(sides);
        const float a1 = static_cast<float>(i + 1) * 6.2831853f / static_cast<float>(sides);
        const float c0 = std::cos(a0);
        const float s0 = std::sin(a0);
        const float c1 = std::cos(a1);
        const float s1 = std::sin(a1);
        const float x00 = x0 + (ax * c0 + bx * s0) * r0;
        const float y00 = y0 + (ay * c0 + by * s0) * r0;
        const float z00 = z0 + (az * c0 + bz * s0) * r0;
        const float x01 = x0 + (ax * c1 + bx * s1) * r0;
        const float y01 = y0 + (ay * c1 + by * s1) * r0;
        const float z01 = z0 + (az * c1 + bz * s1) * r0;
        const float x10 = x1 + (ax * c0 + bx * s0) * r1;
        const float y10 = y1 + (ay * c0 + by * s0) * r1;
        const float z10 = z1 + (az * c0 + bz * s0) * r1;
        const float x11 = x1 + (ax * c1 + bx * s1) * r1;
        const float y11 = y1 + (ay * c1 + by * s1) * r1;
        const float z11 = z1 + (az * c1 + bz * s1) * r1;
        pushTri(vertices, capacity, count, x00, y00, z00, x10, y10, z10, x11, y11, z11, cr, cg, cb);
        pushTri(vertices, capacity, count, x00, y00, z00, x11, y11, z11, x01, y01, z01, cr * 0.92f, cg * 0.92f, cb * 0.92f);
    }
}

void addLeafCard(Vertex* vertices, unsigned capacity, unsigned& count,
                 float x, float y, float z, float yaw, float tilt, float size, float r, float g, float b) {
    const float cs = std::cos(yaw);
    const float sn = std::sin(yaw);
    const float ct = std::cos(tilt);
    const float st = std::sin(tilt);
    const float hx = cs * size * 0.42f;
    const float hz = sn * size * 0.42f;
    const float tx = sn * size * ct;
    const float ty = size * st;
    const float tz = cs * size * ct;
    pushTri(vertices, capacity, count, x - hx, y, z - hz, x + hx, y, z + hz, x + tx, y + ty, z + tz, r, g, b);
    pushTri(vertices, capacity, count, x - hx, y, z - hz, x + tx, y + ty, z + tz, x - tx * 0.15f, y + ty * 0.55f, z - tz * 0.15f, r * 0.90f, g * 0.94f, b * 0.88f);
}

void growBranch(Vertex* vertices, unsigned capacity, unsigned& count, const SceneryProp& prop, bool leaves,
                float x, float y, float z, float dx, float dy, float dz, float length, float radius, int depth, int salt) {
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 0.001f || length < 0.04f || radius < 0.012f) {
        return;
    }
    dx /= len;
    dy /= len;
    dz /= len;
    const float x1 = x + dx * length;
    const float y1 = y + dy * length;
    const float z1 = z + dz * length;
    const float bark = 0.92f + treeRand(prop, salt) * 0.12f;
    addLimb(vertices, capacity, count, x, y, z, x1, y1, z1, radius, radius * 0.62f, 0.34f * bark, 0.21f * bark, 0.10f * bark);
    if (depth >= 4) {
        if (!leaves) {
            return;
        }
        const int leafCount = 9 + static_cast<int>(treeRand(prop, salt + 3) * 6.0f);
        const float puff = 0.22f + treeRand(prop, salt + 4) * 0.16f;
        for (int i = 0; i < leafCount; ++i) {
            const float yaw = treeRand(prop, salt * 7 + i * 3) * 6.2831853f;
            const float tilt = 0.18f + treeRand(prop, salt * 11 + i * 5) * 1.05f;
            const float size = 0.22f + treeRand(prop, salt * 13 + i) * 0.16f;
            const float ox = (treeRand(prop, salt + i * 17) - 0.5f) * puff * 2.1f;
            const float oy = (treeRand(prop, salt + i * 19) - 0.5f) * puff * 1.5f;
            const float oz = (treeRand(prop, salt + i * 23) - 0.5f) * puff * 2.1f;
            const float shade = 0.82f + treeRand(prop, salt + i * 29) * 0.26f;
            addLeafCard(vertices, capacity, count, x1 + ox, y1 + oy, z1 + oz, yaw, tilt, size,
                        0.15f * shade, 0.46f * shade, 0.14f * shade);
            addLeafCard(vertices, capacity, count, x1 + ox, y1 + oy, z1 + oz, yaw + 1.5707963f, tilt * 0.72f, size * 0.88f,
                        0.13f * shade, 0.42f * shade, 0.13f * shade);
        }
        return;
    }
    if (leaves && depth >= 3) {
        const int fill = 3 + static_cast<int>(treeRand(prop, salt + 6) * 3.0f);
        for (int i = 0; i < fill; ++i) {
            const float along = 0.45f + treeRand(prop, salt + i * 9) * 0.50f;
            const float yaw = treeRand(prop, salt * 5 + i * 4) * 6.2831853f;
            const float shade = 0.84f + treeRand(prop, salt + i * 15) * 0.22f;
            addLeafCard(vertices, capacity, count,
                        x + dx * length * along, y + dy * length * along, z + dz * length * along,
                        yaw, 0.30f + treeRand(prop, salt + i * 21) * 0.80f,
                        0.18f + treeRand(prop, salt + i * 27) * 0.12f,
                        0.14f * shade, 0.44f * shade, 0.13f * shade);
        }
    }
    const int kids = 2 + (treeRand(prop, salt + 5) > 0.38f ? 1 : 0);
    for (int k = 0; k < kids; ++k) {
        const float yaw = prop.yaw + treeRand(prop, salt * 3 + k * 7) * 6.2831853f;
        const float out = 0.52f + treeRand(prop, salt + k * 11) * 0.46f;
        const float up = 0.16f + treeRand(prop, salt + k * 13) * 0.34f;
        float ndx = dx * 0.40f + std::cos(yaw) * out;
        float ndy = dy * 0.28f + up;
        float ndz = dz * 0.40f + std::sin(yaw) * out;
        const float childLen = length * (0.66f + treeRand(prop, salt + k * 17) * 0.14f);
        const float childRad = radius * (0.54f + treeRand(prop, salt + k * 19) * 0.08f);
        growBranch(vertices, capacity, count, prop, leaves, x1, y1, z1, ndx, ndy, ndz, childLen, childRad, depth + 1, salt * 5 + k + 1);
    }
}

void addFractalTree(Vertex* vertices, unsigned capacity, unsigned& count, const SceneryProp& prop, bool includeTrunk, bool leaves) {
    const float trunkFrac = 0.26f + treeRand(prop, 2) * 0.12f;
    const float trunkTop = prop.y + prop.height * trunkFrac;
    const float leanX = (treeRand(prop, 6) - 0.5f) * 0.10f;
    const float leanZ = (treeRand(prop, 7) - 0.5f) * 0.10f;
    if (includeTrunk) {
        addLimb(vertices, capacity, count, prop.x, prop.y, prop.z, prop.x + leanX, trunkTop, prop.z + leanZ,
                prop.radius, prop.radius * 0.74f, 0.36f, 0.22f, 0.10f);
    }
    growBranch(vertices, capacity, count, prop, leaves, prop.x + leanX, trunkTop, prop.z + leanZ,
               leanX * 2.0f, 1.0f, leanZ * 2.0f,
               prop.height * (0.30f + treeRand(prop, 9) * 0.10f), prop.radius * 0.70f, 0, 1);
    const int scaffolds = 4 + (treeRand(prop, 8) > 0.42f ? 1 : 0) + (treeRand(prop, 10) > 0.72f ? 1 : 0);
    const float spread = 0.78f + treeRand(prop, 11) * 0.38f;
    for (int i = 0; i < scaffolds; ++i) {
        const float t = trunkFrac - 0.04f + static_cast<float>(i) * (0.10f + treeRand(prop, 12) * 0.04f);
        const float y = prop.y + prop.height * (t < 0.22f ? 0.22f : t);
        const float yaw = prop.yaw + static_cast<float>(i) * (6.2831853f / static_cast<float>(scaffolds)) + treeRand(prop, 20 + i) * 0.85f;
        const float out = spread + treeRand(prop, 30 + i) * 0.28f;
        const float rise = 0.10f + treeRand(prop, 40 + i) * 0.28f;
        growBranch(vertices, capacity, count, prop, leaves, prop.x + leanX * 0.6f, y, prop.z + leanZ * 0.6f,
                   std::cos(yaw) * out, rise, std::sin(yaw) * out,
                   prop.height * (0.30f + treeRand(prop, 50 + i) * 0.12f), prop.radius * 0.50f, 1, 60 + i * 9);
    }
}

void addGrassBlade(Vertex* vertices, unsigned capacity, unsigned& count, float x, float y, float z, float yaw, float height, float r, float g, float b) {
    const float cs = std::cos(yaw);
    const float sn = std::sin(yaw);
    const float half = 0.028f + height * 0.03f;
    const float mid = 0.55f;
    const float tipX = x + sn * height * 0.18f;
    const float tipZ = z + cs * height * 0.18f;
    const float midX = x + sn * height * 0.08f;
    const float midZ = z + cs * height * 0.08f;
    const float midHalf = half * 0.62f;
    pushTri(vertices, capacity, count, x - cs * half, y, z - sn * half, x + cs * half, y, z + sn * half, midX + cs * midHalf, y + height * mid, midZ + sn * midHalf, r, g, b);
    pushTri(vertices, capacity, count, x - cs * half, y, z - sn * half, midX + cs * midHalf, y + height * mid, midZ + sn * midHalf, midX - cs * midHalf, y + height * mid, midZ - sn * midHalf, r, g, b);
    pushTri(vertices, capacity, count, midX - cs * midHalf, y + height * mid, midZ - sn * midHalf, midX + cs * midHalf, y + height * mid, midZ + sn * midHalf, tipX, y + height, tipZ, r * 1.04f, g * 1.04f, b);
    const float cs2 = std::cos(yaw + 1.5707963f);
    const float sn2 = std::sin(yaw + 1.5707963f);
    const float tipX2 = x + sn2 * height * 0.16f;
    const float tipZ2 = z + cs2 * height * 0.16f;
    const float midX2 = x + sn2 * height * 0.07f;
    const float midZ2 = z + cs2 * height * 0.07f;
    pushTri(vertices, capacity, count, x - cs2 * half, y, z - sn2 * half, x + cs2 * half, y, z + sn2 * half, midX2 + cs2 * midHalf, y + height * mid, midZ2 + sn2 * midHalf, r * 0.90f, g * 0.94f, b * 0.88f);
    pushTri(vertices, capacity, count, x - cs2 * half, y, z - sn2 * half, midX2 + cs2 * midHalf, y + height * mid, midZ2 + sn2 * midHalf, midX2 - cs2 * midHalf, y + height * mid, midZ2 - sn2 * midHalf, r * 0.90f, g * 0.94f, b * 0.88f);
    pushTri(vertices, capacity, count, midX2 - cs2 * midHalf, y + height * mid, midZ2 - sn2 * midHalf, midX2 + cs2 * midHalf, y + height * mid, midZ2 + sn2 * midHalf, tipX2, y + height * 0.92f, tipZ2, r * 0.94f, g * 0.98f, b * 0.90f);
}

void addRock(Vertex* vertices, unsigned capacity, unsigned& count, const SceneryProp& rock) {
    const float cs = std::cos(rock.yaw);
    const float sn = std::sin(rock.yaw);
    float p[6][3];
    const float local[6][3] = {
        {0.0f, rock.height, 0.0f},
        {rock.radius, rock.height * 0.28f, 0.0f},
        {0.0f, rock.height * 0.22f, rock.radius * 0.86f},
        {-rock.radius * 0.92f, rock.height * 0.30f, 0.0f},
        {0.0f, rock.height * 0.18f, -rock.radius * 0.80f},
        {0.0f, 0.0f, 0.0f},
    };
    for (int i = 0; i < 6; ++i) {
        p[i][0] = rock.x + local[i][0] * cs - local[i][2] * sn;
        p[i][1] = rock.y + local[i][1];
        p[i][2] = rock.z + local[i][0] * sn + local[i][2] * cs;
    }
    const float shade = 0.42f + hash2(static_cast<int>(rock.x * 10.0f), static_cast<int>(rock.z * 10.0f)) * 0.12f;
    const int faces[8][3] = {
        {0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 1},
        {5, 2, 1}, {5, 3, 2}, {5, 4, 3}, {5, 1, 4},
    };
    for (int f = 0; f < 8; ++f) {
        pushTri(vertices, capacity, count,
                p[faces[f][0]][0], p[faces[f][0]][1], p[faces[f][0]][2],
                p[faces[f][1]][0], p[faces[f][1]][1], p[faces[f][1]][2],
                p[faces[f][2]][0], p[faces[f][2]][1], p[faces[f][2]][2],
                shade, shade * 0.98f, shade * 0.92f);
    }
}

bool nearSpawn(float x, float z) {
    const float blueDx = x - kBlueSpawnX;
    const float blueDz = z - kBlueSpawnZ;
    const float redDx = x - kRedSpawnX;
    const float redDz = z - kRedSpawnZ;
    const float blueBx = x - kBlueBuildingX;
    const float blueBz = z - kBlueBuildingZ;
    const float redBx = x - kRedBuildingX;
    const float redBz = z - kRedBuildingZ;
    return blueDx * blueDx + blueDz * blueDz < 8.0f * 8.0f || redDx * redDx + redDz * redDz < 8.0f * 8.0f ||
           blueBx * blueBx + blueBz * blueBz < 9.0f * 9.0f || redBx * redBx + redBz * redBz < 9.0f * 9.0f;
}

constexpr float kBuildHalfW = 4.1f;
constexpr float kBuildHalfD = 3.3f;
constexpr float kBuildWall = 0.28f;
constexpr float kStory = 2.20f;
constexpr float kFloorThick = 0.16f;
constexpr int kStairCount = 7;
constexpr float kStairRun = 0.48f;
constexpr float kStairWidth = 1.40f;
constexpr float kStairWallGap = 0.70f;
constexpr float kStairFrontGap = 0.55f;
constexpr float kBuildCell = 0.42f;
constexpr float kBuildOriginX = -4.40f;
constexpr float kBuildOriginY = -0.55f;
constexpr float kBuildOriginZ = -3.60f;
constexpr int kBuildNX = 21;
constexpr int kBuildNY = 13;
constexpr int kBuildNZ = 18;
constexpr std::uint8_t kCellWall = 1;
constexpr std::uint8_t kCellFloor = 2;
constexpr std::uint8_t kCellRoof = 3;
constexpr std::uint8_t kCellStair = 4;
constexpr std::uint8_t kCellBase = 5;

std::uint8_t g_buildKind[2][kBuildNX][kBuildNY][kBuildNZ]{};
std::uint8_t g_buildHp[2][kBuildNX][kBuildNY][kBuildNZ]{};
bool g_buildDirty = true;

struct BuildingSpot {
    float x;
    float z;
    float yaw;
};

BuildingSpot buildingSpot(int index) {
    BuildingSpot spot{};
    if (index == 0) {
        spot.x = kBlueBuildingX;
        spot.z = kBlueBuildingZ;
        spot.yaw = -0.7853982f;
    } else {
        spot.x = kRedBuildingX;
        spot.z = kRedBuildingZ;
        spot.yaw = 2.3561945f;
    }
    return spot;
}

void buildingToWorld(const BuildingSpot& spot, float lx, float lz, float& x, float& z);

float buildingBaseY(const BuildingSpot& spot) {
    float x = 0.0f;
    float z = 0.0f;
    buildingToWorld(spot, 0.0f, -kBuildHalfD - 0.6f, x, z);
    return terrainBaseHeight(x, z);
}

void worldToBuilding(const BuildingSpot& spot, float x, float z, float& lx, float& lz) {
    const float dx = x - spot.x;
    const float dz = z - spot.z;
    const float cs = std::cos(spot.yaw);
    const float sn = std::sin(spot.yaw);
    lx = dx * cs + dz * sn;
    lz = -dx * sn + dz * cs;
}

void buildingToWorld(const BuildingSpot& spot, float lx, float lz, float& x, float& z) {
    const float cs = std::cos(spot.yaw);
    const float sn = std::sin(spot.yaw);
    x = spot.x + lx * cs - lz * sn;
    z = spot.z + lx * sn + lz * cs;
}

bool inDoorGap(float lx, float lz, float feetY, float baseY) {
    return std::fabs(lx) < 0.92f && lz < -kBuildHalfD + 0.70f && feetY < baseY + 1.78f && feetY + 1.0f > baseY;
}

bool inWindowGap(float lx, float y, float lz, float baseY) {
    const float localY = y - baseY;
    const bool groundWindow = localY > 0.82f && localY < 1.72f;
    const bool upperWindow = localY > kStory + 0.82f && localY < kStory + 1.72f;
    if (!groundWindow && !upperWindow) {
        return false;
    }
    const bool sideWall = std::fabs(lx) > kBuildHalfW - 0.55f && std::fabs(lz) < 1.15f;
    const bool backWall = lz > kBuildHalfD - 0.55f && std::fabs(lx) < 1.15f;
    const bool frontWall = lz < -kBuildHalfD + 0.55f && std::fabs(lx) > 1.35f && std::fabs(lx) < 2.85f;
    return sideWall || backWall || frontWall;
}

bool wallBlocksLocal(float lx, float lz, float feetY, float baseY, float radius) {
    if (feetY > baseY + kStory * 2.0f + 0.2f || feetY + 1.0f < baseY) {
        return false;
    }
    const float outerX = kBuildHalfW + radius;
    const float outerZ = kBuildHalfD + radius;
    if (std::fabs(lx) > outerX || std::fabs(lz) > outerZ) {
        return false;
    }
    const float innerX = kBuildHalfW - kBuildWall - radius;
    const float innerZ = kBuildHalfD - kBuildWall - radius;
    const bool inWallBand = std::fabs(lx) > innerX || std::fabs(lz) > innerZ;
    if (!inWallBand) {
        return false;
    }
    if (inDoorGap(lx, lz, feetY, baseY)) {
        return false;
    }
    return true;
}

bool rangesOverlap(float a0, float a1, float b0, float b1);

float stairX0() {
    return kBuildHalfW - kBuildWall - kStairWallGap - kStairWidth;
}

float stairX1() {
    return kBuildHalfW - kBuildWall - kStairWallGap;
}

float stairZ0() {
    return -kBuildHalfD + kBuildWall + kStairFrontGap;
}

float stairZ1() {
    return stairZ0() + kStairRun * static_cast<float>(kStairCount);
}

float stairHeight(float lx, float lz, float baseY) {
    if (lx < stairX0() || lx > stairX1()) {
        return -1000.0f;
    }
    float along = lz - stairZ0();
    if (along < 0.0f || along > kStairRun * static_cast<float>(kStairCount)) {
        return -1000.0f;
    }
    int step = static_cast<int>(along / kStairRun);
    if (step >= kStairCount) {
        step = kStairCount - 1;
    }
    const float rise = kStory / static_cast<float>(kStairCount);
    float top = kFloorThick + (static_cast<float>(step) + 1.0f) * rise;
    if (step >= kStairCount - 2) {
        top = kStory + kFloorThick;
    }
    return baseY + top;
}

bool stairFootprintOverlaps(float x0, float x1, float z0, float z1) {
    return rangesOverlap(x0, x1, stairX0(), stairX1()) && rangesOverlap(z0, z1, stairZ0(), stairZ1());
}

bool stairHoleOverlaps(float x0, float x1, float z0, float z1) {
    const float holeX0 = stairX0() - kBuildCell;
    return rangesOverlap(x0, x1, holeX0, stairX1()) && rangesOverlap(z0, z1, stairZ0(), stairZ1());
}

float stairCellTop(float x0, float x1, float z0, float z1, float baseY) {
    if (!stairFootprintOverlaps(x0, x1, z0, z1)) {
        return -1000.0f;
    }
    float sampleX = (x0 + x1) * 0.5f;
    if (sampleX < stairX0()) {
        sampleX = stairX0() + 0.01f;
    } else if (sampleX > stairX1()) {
        sampleX = stairX1() - 0.01f;
    }
    float sampleZ = z1 - 0.001f;
    if (sampleZ > stairZ1() - 0.001f) {
        sampleZ = stairZ1() - 0.001f;
    }
    if (sampleZ < stairZ0() + 0.001f) {
        sampleZ = stairZ0() + 0.001f;
    }
    return stairHeight(sampleX, sampleZ, baseY);
}

void buildingCellLocal(int ix, int iy, int iz, float& lx, float& ly, float& lz) {
    lx = kBuildOriginX + (static_cast<float>(ix) + 0.5f) * kBuildCell;
    ly = kBuildOriginY + (static_cast<float>(iy) + 0.5f) * kBuildCell;
    lz = kBuildOriginZ + (static_cast<float>(iz) + 0.5f) * kBuildCell;
}

bool rangesOverlap(float a0, float a1, float b0, float b1) {
    return a0 < b1 && a1 > b0;
}

std::uint8_t buildingCellKind(float lx, float ly, float lz, float baseY) {
    const float half = kBuildCell * 0.5f;
    const float x0 = lx - half;
    const float x1 = lx + half;
    const float y0 = ly - half;
    const float y1 = ly + half;
    const float z0 = lz - half;
    const float z1 = lz + half;
    const float wallH = kStory * 2.0f;
    const float y = baseY + ly;
    if (rangesOverlap(y0, y1, 0.0f, kFloorThick) && rangesOverlap(x0, x1, -kBuildHalfW + 0.05f, kBuildHalfW - 0.05f) &&
        rangesOverlap(z0, z1, -kBuildHalfD + 0.05f, kBuildHalfD - 0.05f)) {
        return kCellFloor;
    }
    if (rangesOverlap(y0, y1, kStory, kStory + kFloorThick) && rangesOverlap(x0, x1, -kBuildHalfW + 0.08f, kBuildHalfW - 0.08f) &&
        rangesOverlap(z0, z1, -kBuildHalfD + 0.08f, kBuildHalfD - 0.08f) && !stairHoleOverlaps(x0, x1, z0, z1)) {
        return kCellFloor;
    }
    if (rangesOverlap(y0, y1, wallH, wallH + 0.18f) && rangesOverlap(x0, x1, -kBuildHalfW - 0.18f, kBuildHalfW + 0.18f) &&
        rangesOverlap(z0, z1, -kBuildHalfD - 0.18f, kBuildHalfD + 0.18f)) {
        return kCellRoof;
    }
    if (stairFootprintOverlaps(x0, x1, z0, z1)) {
        const float stairTop = stairCellTop(x0, x1, z0, z1, baseY);
        if (stairTop > -999.0f && rangesOverlap(y0, y1, 0.0f, stairTop - baseY)) {
            return kCellStair;
        }
    }
    const bool wallX = rangesOverlap(x0, x1, -kBuildHalfW, -kBuildHalfW + kBuildWall) || rangesOverlap(x0, x1, kBuildHalfW - kBuildWall, kBuildHalfW);
    const bool wallZ = rangesOverlap(z0, z1, -kBuildHalfD, -kBuildHalfD + kBuildWall) || rangesOverlap(z0, z1, kBuildHalfD - kBuildWall, kBuildHalfD);
    if ((wallX || wallZ) && rangesOverlap(y0, y1, 0.0f, wallH) && rangesOverlap(x0, x1, -kBuildHalfW, kBuildHalfW) &&
        rangesOverlap(z0, z1, -kBuildHalfD, kBuildHalfD)) {
        if (inDoorGap(lx, lz, y - 0.2f, baseY) || inWindowGap(lx, y, lz, baseY)) {
            return 0;
        }
        return kCellWall;
    }
    if (rangesOverlap(y0, y1, -0.55f, 0.05f) && rangesOverlap(x0, x1, -kBuildHalfW - 0.15f, kBuildHalfW + 0.15f) &&
        rangesOverlap(z0, z1, -kBuildHalfD - 0.15f, kBuildHalfD + 0.15f)) {
        return kCellBase;
    }
    return 0;
}

void buildingReset() {
    for (int b = 0; b < 2; ++b) {
        const BuildingSpot spot = buildingSpot(b);
        const float baseY = buildingBaseY(spot);
        for (int ix = 0; ix < kBuildNX; ++ix) {
            for (int iy = 0; iy < kBuildNY; ++iy) {
                for (int iz = 0; iz < kBuildNZ; ++iz) {
                    float lx = 0.0f;
                    float ly = 0.0f;
                    float lz = 0.0f;
                    buildingCellLocal(ix, iy, iz, lx, ly, lz);
                    const std::uint8_t kind = buildingCellKind(lx, ly, lz, baseY);
                    g_buildKind[b][ix][iy][iz] = kind;
                    g_buildHp[b][ix][iy][iz] = kind ? static_cast<std::uint8_t>(hardness(0)) : 0;
                }
            }
        }
    }
    g_buildDirty = true;
}

void addBuilding(Vertex* vertices, unsigned capacity, unsigned& count, int building) {
    const BuildingSpot spot = buildingSpot(building);
    const float baseY = buildingBaseY(spot);
    const float half = kBuildCell * 0.5f;
    for (int ix = 0; ix < kBuildNX; ++ix) {
        for (int iy = 0; iy < kBuildNY; ++iy) {
            for (int iz = 0; iz < kBuildNZ; ++iz) {
                const std::uint8_t kind = g_buildKind[building][ix][iy][iz];
                if (kind == 0) {
                    continue;
                }
                float lx = 0.0f;
                float ly = 0.0f;
                float lz = 0.0f;
                buildingCellLocal(ix, iy, iz, lx, ly, lz);
                float x = 0.0f;
                float z = 0.0f;
                buildingToWorld(spot, lx, lz, x, z);
                float r = 0.62f;
                float g = 0.56f;
                float bcol = 0.46f;
                if (kind == kCellFloor || kind == kCellStair) {
                    r = 0.42f;
                    g = 0.32f;
                    bcol = 0.22f;
                } else if (kind == kCellRoof) {
                    r = 0.34f;
                    g = 0.16f;
                    bcol = 0.12f;
                } else if (kind == kCellBase) {
                    r = 0.38f;
                    g = 0.36f;
                    bcol = 0.32f;
                }
                const float drawHalf = half * 1.02f;
                addBox(vertices, capacity, count, x, baseY + ly - drawHalf, z, drawHalf, drawHalf * 2.0f, drawHalf, spot.yaw, r, g, bcol);
            }
        }
    }
}

bool buildingCellLive(int building, int ix, int iy, int iz) {
    return ix >= 0 && iy >= 0 && iz >= 0 && ix < kBuildNX && iy < kBuildNY && iz < kBuildNZ && g_buildKind[building][ix][iy][iz] != 0;
}

}  // namespace

void sceneryReset() {
    buildingReset();
    g_props.clear();
    g_sceneryDirty = false;
    for (int gz = -18; gz <= 18; ++gz) {
        for (int gx = -18; gx <= 18; ++gx) {
            const float jx = (hash2(gx, gz) - 0.5f) * 5.2f;
            const float jz = (hash2(gx + 17, gz - 9) - 0.5f) * 5.2f;
            const float x = static_cast<float>(gx) * 6.6f + jx;
            const float z = static_cast<float>(gz) * 6.6f + jz;
            if (!terrainContains(x, z) || nearSpawn(x, z)) {
                continue;
            }
            if (riverDistance(x, z) < terrainRiverHalfWidth(x) + 3.2f) {
                continue;
            }
            const float roll = hash2(gx * 3 + 4, gz * 5 - 2);
            if (roll < 0.46f) {
                continue;
            }
            SceneryProp prop{};
            prop.x = x;
            prop.z = z;
            prop.y = terrainBaseHeight(x, z);
            const TerrainSupport planted = terrainSupport(x, z);
            if (planted.hit) {
                prop.y = planted.height;
            }
            prop.yaw = hash2(gx - 3, gz + 8) * 6.2831853f;
            if (roll > 0.78f) {
                prop.kind = 0;
                prop.radius = 0.28f + hash2(gx, gz + 21) * 0.10f;
                prop.height = 2.4f + hash2(gx + 5, gz) * 1.5f;
            } else {
                prop.kind = 1;
                prop.radius = 0.55f + hash2(gx + 2, gz - 4) * 0.70f;
                prop.height = 0.38f + hash2(gx - 6, gz + 1) * 0.55f;
            }
            prop.hx = prop.radius;
            prop.hz = prop.radius;
            prop.restY = prop.y;
            prop.fall = 0.0f;
            prop.fallVel = 0.0f;
            prop.falling = false;
            g_props.push_back(prop);
        }
    }

    auto tooClose = [](float x, float z, float gap) {
        for (const SceneryProp& prop : g_props) {
            const float dx = x - prop.x;
            const float dz = z - prop.z;
            const float reach = prop.radius + gap;
            if (dx * dx + dz * dz < reach * reach) {
                return true;
            }
        }
        return false;
    };

    for (int gz = -10; gz <= 10; ++gz) {
        for (int gx = -10; gx <= 10; ++gx) {
            const float jx = (hash2(gx + 41, gz - 13) - 0.5f) * 4.4f;
            const float jz = (hash2(gx - 19, gz + 27) - 0.5f) * 4.4f;
            const float x = static_cast<float>(gx) * 7.4f + jx;
            const float z = static_cast<float>(gz) * 7.4f + jz;
            if (!terrainContains(x, z) || nearSpawn(x, z)) {
                continue;
            }
            if (riverDistance(x, z) < terrainRiverHalfWidth(x) + 3.6f) {
                continue;
            }
            const float roll = hash2(gx * 7 + 2, gz * 11 - 5);
            if (roll < 0.42f) {
                continue;
            }
            if (tooClose(x, z, 2.6f)) {
                continue;
            }
            SceneryProp prop{};
            prop.x = x;
            prop.z = z;
            prop.y = terrainBaseHeight(x, z);
            prop.yaw = hash2(gx + 9, gz - 4) * 6.2831853f;
            if (roll > 0.78f) {
                prop.kind = 3;
                prop.hx = 1.35f + hash2(gx, gz + 3) * 0.55f;
                prop.hz = 0.22f + hash2(gx - 2, gz) * 0.08f;
                prop.height = 1.28f + hash2(gx + 6, gz - 1) * 0.22f;
                prop.radius = prop.hx;
            } else if (roll > 0.60f) {
                prop.kind = 2;
                prop.hx = 0.52f + hash2(gx + 1, gz) * 0.16f;
                prop.hz = 0.48f + hash2(gx, gz - 8) * 0.14f;
                prop.height = 1.05f + hash2(gx - 7, gz + 2) * 0.28f;
                prop.radius = prop.hx > prop.hz ? prop.hx : prop.hz;
            } else {
                prop.kind = 4;
                prop.hx = 0.70f + hash2(gx + 4, gz - 6) * 0.22f;
                prop.hz = 0.62f + hash2(gx - 5, gz + 9) * 0.18f;
                prop.height = 0.92f + hash2(gx + 8, gz) * 0.20f;
                prop.radius = prop.hx > prop.hz ? prop.hx : prop.hz;
            }
            prop.restY = prop.y;
            prop.fall = 0.0f;
            prop.fallVel = 0.0f;
            prop.falling = false;
            g_props.push_back(prop);
        }
    }
}

float sceneryWaterHeight(float x) {
    const float z = terrainRiverCenterZ(x);
    const float w = terrainRiverHalfWidth(x) * 0.98f;
    const float slope = (terrainRiverCenterZ(x + 0.6f) - terrainRiverCenterZ(x - 0.6f)) / 1.2f;
    const float len = std::sqrt(1.0f + slope * slope);
    const float nx = -slope / len;
    const float nz = 1.0f / len;
    const float bed = terrainBaseHeight(x, z);
    const float bank = terrainBaseHeight(x + nx * (w + 1.6f), z + nz * (w + 1.6f));
    float rise = bank - bed;
    if (rise < 0.70f) {
        rise = 0.70f;
    }
    return bed + rise * 0.82f;
}

void sceneryBuildMesh(Vertex* vertices, unsigned capacity, unsigned& vertexCount) {
    vertexCount = 0;
    for (const SceneryProp& prop : g_props) {
        if (prop.kind == 0) {
            const unsigned start = vertexCount;
            const float stumpH = g_weather == 1 ? prop.height * 0.22f : prop.height * (0.26f + treeRand(prop, 2) * 0.12f);
            addLimb(vertices, capacity, vertexCount, prop.x, prop.y, prop.z, prop.x, prop.y + stumpH, prop.z,
                    prop.radius, prop.radius * (g_weather == 1 ? 0.92f : 0.74f), 0.36f, 0.22f, 0.10f);
            if (g_weather != 1 && prop.fall < 1.0f) {
                addFractalTree(vertices, capacity, vertexCount, prop, false, false);
            }
            transformTreeVerts(vertices, start, vertexCount, prop);
        } else if (prop.kind == 1) {
            addRock(vertices, capacity, vertexCount, prop);
        } else if (prop.kind == 2) {
            addBox(vertices, capacity, vertexCount, prop.x, prop.y, prop.z, prop.hx, prop.height, prop.hz, prop.yaw, 0.46f, 0.32f, 0.16f);
            addBox(vertices, capacity, vertexCount, prop.x, prop.y + prop.height * 0.86f, prop.z, prop.hx * 0.92f, prop.height * 0.14f, prop.hz * 0.92f, prop.yaw, 0.34f, 0.24f, 0.12f);
        } else if (prop.kind == 3) {
            addBox(vertices, capacity, vertexCount, prop.x, prop.y, prop.z, prop.hx, prop.height, prop.hz, prop.yaw, 0.38f, 0.36f, 0.30f);
            addBox(vertices, capacity, vertexCount, prop.x, prop.y + prop.height * 0.86f, prop.z, prop.hx * 1.02f, prop.height * 0.14f, prop.hz * 1.15f, prop.yaw, 0.30f, 0.28f, 0.24f);
        } else {
            addBox(vertices, capacity, vertexCount, prop.x, prop.y, prop.z, prop.hx, prop.height, prop.hz, prop.yaw, 0.50f, 0.50f, 0.46f);
        }
    }

    addBuilding(vertices, capacity, vertexCount, 0);
    addBuilding(vertices, capacity, vertexCount, 1);

    for (int gz = -54; gz <= 54; ++gz) {
        for (int gx = -54; gx <= 54; ++gx) {
            const float jx = (hash2(gx + 90, gz - 40) - 0.5f) * 0.42f;
            const float jz = (hash2(gx - 21, gz + 63) - 0.5f) * 0.42f;
            const float x = static_cast<float>(gx) * 0.74f + jx;
            const float z = static_cast<float>(gz) * 0.74f + jz;
            if (!terrainContains(x, z) || nearSpawn(x, z)) {
                continue;
            }
            if (riverDistance(x, z) < terrainRiverHalfWidth(x) + 1.4f) {
                continue;
            }
            if (hash2(gx * 5 + 3, gz * 7 - 8) < 0.34f) {
                continue;
            }
            TerrainSupport support = terrainSupport(x, z);
            const float y = support.hit ? support.height : terrainBaseHeight(x, z);
            const float yaw = hash2(gx - 11, gz + 4) * 6.2831853f;
            const float bladeH = 0.16f + hash2(gx + 8, gz - 2) * 0.18f;
            const float shade = 0.78f + hash2(gx, gz + 15) * 0.22f;
            float grassR = 0.18f * shade;
            float grassG = 0.52f * shade;
            float grassB = 0.14f * shade;
            if (g_weather == 1) {
                grassR = 0.22f * shade;
                grassG = 0.30f * shade;
                grassB = 0.16f * shade;
            }
            addGrassBlade(vertices, capacity, vertexCount, x, y, z, yaw, bladeH, grassR, grassG, grassB);
            if (hash2(gx + 19, gz - 6) > 0.74f) {
                addGrassBlade(vertices, capacity, vertexCount, x + 0.08f, y, z - 0.05f, yaw + 0.9f, bladeH * 0.82f, grassR * 0.90f, grassG * 0.92f, grassB * 0.88f);
            }
        }
    }
    g_buildDirty = false;
    g_sceneryDirty = false;
}

void sceneryBuildLeaves(Vertex* vertices, unsigned capacity, unsigned& vertexCount) {
    vertexCount = 0;
    if (g_weather == 1) {
        return;
    }
    for (const SceneryProp& prop : g_props) {
        if (prop.kind != 0 || prop.fall < 1.0f) {
            continue;
        }
        const unsigned start = vertexCount;
        addFractalTree(vertices, capacity, vertexCount, prop, false, true);
        transformTreeVerts(vertices, start, vertexCount, prop);
    }
    unsigned write = 0;
    for (unsigned i = 0; i + 2 < vertexCount; i += 3) {
        const Vertex& a = vertices[i];
        const Vertex& b = vertices[i + 1];
        const Vertex& c = vertices[i + 2];
        const float abx = b.x - a.x;
        const float aby = b.y - a.y;
        const float abz = b.z - a.z;
        const float acx = c.x - a.x;
        const float acy = c.y - a.y;
        const float acz = c.z - a.z;
        const float nx = aby * acz - abz * acy;
        const float ny = abz * acx - abx * acz;
        const float nz = abx * acy - aby * acx;
        if (nx * nx + ny * ny + nz * nz < 0.0000004f) {
            continue;
        }
        vertices[write++] = a;
        vertices[write++] = b;
        vertices[write++] = c;
    }
    vertexCount = write;
}

bool sceneryUpdate(float dt) {
    if (dt <= 0.0f) {
        return g_sceneryDirty;
    }
    for (SceneryProp& prop : g_props) {
        if (prop.kind != 0 || prop.fall >= 1.0f) {
            continue;
        }
        float minH = 1000.0f;
        bool hit = false;
        const float sample = prop.radius + 0.18f;
        const float ox[5] = {0.0f, sample, -sample, 0.0f, 0.0f};
        const float oz[5] = {0.0f, 0.0f, 0.0f, sample, -sample};
        for (int i = 0; i < 5; ++i) {
            const TerrainSupport support = terrainSupport(prop.x + ox[i], prop.z + oz[i]);
            if (support.hit && support.height < minH) {
                minH = support.height;
                hit = true;
            }
        }
        if (hit && prop.restY - minH > 0.30f) {
            prop.falling = true;
        }
        if (!prop.falling) {
            continue;
        }
        prop.fallVel += 3.4f * dt;
        prop.fall += prop.fallVel * dt;
        if (prop.fall >= 1.0f) {
            prop.fall = 1.0f;
            prop.fallVel = 0.0f;
            prop.falling = false;
        }
        if (hit && prop.y > minH) {
            prop.y -= 3.2f * dt;
            if (prop.y < minH) {
                prop.y = minH;
            }
        }
        g_sceneryDirty = true;
    }
    return g_sceneryDirty;
}

bool sceneryMeshDirty() {
    return g_sceneryDirty;
}

void scenerySetWeather(int weather) {
    g_weather = weather;
}

void terrainFillHeights(float* heights) {
    if (!heights) {
        return;
    }
    for (int z = 0; z < kTerrainVerts; ++z) {
        for (int x = 0; x < kTerrainVerts; ++x) {
            heights[z * kTerrainVerts + x] = vertexHeight(x, z);
        }
    }
}

void terrainFillPbrMask(unsigned char* rgba) {
    if (!rgba) {
        return;
    }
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
            ny /= length > 0.0001f ? length : 1.0f;
            const float slope = 1.0f - ny;
            const float height = vertexHeight(x, z);
            const float wx = -kTerrainHalf + static_cast<float>(x) * kStep;
            const float wz = -kTerrainHalf + static_cast<float>(z) * kStep;
            const float riverDist = riverDistance(wx, wz);
            const float riverHalf = terrainRiverHalfWidth(wx);
            const int layer = g_layer[x][z];

            float roughness = 0.86f;
            float metallic = 0.0f;
            float ao = 0.92f - slope * 0.28f;
            float wet = 0.0f;
            if (layer >= 4) {
                roughness = 0.52f;
                ao = 0.78f;
            } else if (layer >= 2) {
                roughness = 0.74f;
            } else if (layer >= 1) {
                roughness = 0.80f;
            } else if (height > 2.2f) {
                roughness = 0.58f;
            }
            if (slope > 0.28f) {
                roughness = roughness * 0.72f + 0.48f * 0.28f;
            }
            if (riverDist < riverHalf) {
                roughness = 0.38f;
                wet = 1.0f;
                ao = 0.70f;
            } else if (riverDist < riverHalf + 2.2f) {
                const float t = 1.0f - (riverDist - riverHalf) / 2.2f;
                roughness = roughness * (1.0f - t) + 0.42f * t;
                wet = t;
            }
            if (ao < 0.45f) {
                ao = 0.45f;
            }
            unsigned char* pixel = rgba + (z * kTerrainVerts + x) * 4;
            pixel[0] = static_cast<unsigned char>(roughness * 255.0f + 0.5f);
            pixel[1] = static_cast<unsigned char>(metallic * 255.0f + 0.5f);
            pixel[2] = static_cast<unsigned char>(ao * 255.0f + 0.5f);
            pixel[3] = static_cast<unsigned char>(wet * 255.0f + 0.5f);
        }
    }
}

void sceneryBuildWaterMesh(Vertex* vertices, unsigned capacity, unsigned& vertexCount) {
    vertexCount = 0;
    const int along = 192;
    const int across = 12;
    const float startX = -kTerrainHalf - 14.0f;
    const float endX = kTerrainHalf + 14.0f;
    auto point = [&](float x, float side, float& ox, float& oy, float& oz) {
        const float z = terrainRiverCenterZ(x);
        const float w = terrainRiverHalfWidth(x) * 0.98f;
        const float slope = (terrainRiverCenterZ(x + 0.6f) - terrainRiverCenterZ(x - 0.6f)) / 1.2f;
        const float len = std::sqrt(1.0f + slope * slope);
        const float nx = -slope / len;
        const float nz = 1.0f / len;
        ox = x + nx * w * side;
        oz = z + nz * w * side;
        oy = sceneryWaterHeight(x);
    };
    for (int i = 0; i < along; ++i) {
        const float x0 = startX + (endX - startX) * static_cast<float>(i) / static_cast<float>(along);
        const float x1 = startX + (endX - startX) * static_cast<float>(i + 1) / static_cast<float>(along);
        for (int j = 0; j < across; ++j) {
            const float s0 = -1.0f + 2.0f * static_cast<float>(j) / static_cast<float>(across);
            const float s1 = -1.0f + 2.0f * static_cast<float>(j + 1) / static_cast<float>(across);
            float x00, y00, z00, x10, y10, z10, x01, y01, z01, x11, y11, z11;
            point(x0, s0, x00, y00, z00);
            point(x1, s0, x10, y10, z10);
            point(x0, s1, x01, y01, z01);
            point(x1, s1, x11, y11, z11);
            pushTri(vertices, capacity, vertexCount, x00, y00, z00, x10, y10, z10, x01, y01, z01, 0.08f, 0.28f, 0.42f);
            pushTri(vertices, capacity, vertexCount, x01, y01, z01, x10, y10, z10, x11, y11, z11, 0.08f, 0.28f, 0.42f);
        }
    }
}

int sceneryFillShadowBoxes(float* boxes, int maxBoxes) {
    if (!boxes || maxBoxes <= 0) {
        return 0;
    }
    int count = 0;
    for (const SceneryProp& prop : g_props) {
        if (count >= maxBoxes) {
            break;
        }
        float hx = prop.radius;
        float hz = prop.radius;
        float hy = prop.height;
        if (prop.kind == 0) {
            hx = g_weather == 1 ? prop.radius : prop.height * 0.78f;
            hz = hx;
            hy = g_weather == 1 ? prop.height * 0.22f : prop.height;
            if (prop.fall > 0.0f) {
                hx = prop.height;
                hz = prop.height;
                hy = prop.height * 0.78f;
            }
        } else if (prop.kind >= 2) {
            hx = prop.hx;
            hz = prop.hz;
        }
        boxes[count * 6 + 0] = prop.x - hx;
        boxes[count * 6 + 1] = prop.y;
        boxes[count * 6 + 2] = prop.z - hz;
        boxes[count * 6 + 3] = prop.x + hx;
        boxes[count * 6 + 4] = prop.y + hy;
        boxes[count * 6 + 5] = prop.z + hz;
        ++count;
    }
    return count;
}

void sceneryFillBuildOcc(int building, unsigned char* cells) {
    if (!cells || building < 0 || building > 1) {
        return;
    }
    int i = 0;
    for (int iy = 0; iy < kBuildNY; ++iy) {
        for (int iz = 0; iz < kBuildNZ; ++iz) {
            for (int ix = 0; ix < kBuildNX; ++ix) {
                cells[i++] = g_buildKind[building][ix][iy][iz] != 0 ? 255 : 0;
            }
        }
    }
}

void sceneryBuildingFrame(int building, float& x, float& z, float& yaw, float& baseY) {
    const BuildingSpot spot = buildingSpot(building == 1 ? 1 : 0);
    x = spot.x;
    z = spot.z;
    yaw = spot.yaw;
    baseY = buildingBaseY(spot);
}

bool sceneryBlocksMove(float x, float feetY, float z) {
    for (int i = 0; i < 2; ++i) {
        const BuildingSpot spot = buildingSpot(i);
        float lx = 0.0f;
        float lz = 0.0f;
        worldToBuilding(spot, x, z, lx, lz);
        const float baseY = buildingBaseY(spot);
        if (std::fabs(lx) > kBuildHalfW + 0.6f || std::fabs(lz) > kBuildHalfD + 0.6f) {
            continue;
        }
        for (int ix = 0; ix < kBuildNX; ++ix) {
            for (int iy = 0; iy < kBuildNY; ++iy) {
                for (int iz = 0; iz < kBuildNZ; ++iz) {
                    if (g_buildKind[i][ix][iy][iz] != kCellWall) {
                        continue;
                    }
                    float cx = 0.0f;
                    float cy = 0.0f;
                    float cz = 0.0f;
                    buildingCellLocal(ix, iy, iz, cx, cy, cz);
                    const float half = kBuildCell * 0.5f;
                    if (std::fabs(lx - cx) < half + 0.38f && std::fabs(lz - cz) < half + 0.38f &&
                        feetY < baseY + cy + half && feetY + 1.0f > baseY + cy - half) {
                        return true;
                    }
                }
            }
        }
    }
    for (const SceneryProp& prop : g_props) {
        if (prop.kind == 0 && prop.fall > 0.45f) {
            continue;
        }
        if (feetY >= prop.y + prop.height - 0.04f) {
            continue;
        }
        if (prop.kind >= 2) {
            const float dx = x - prop.x;
            const float dz = z - prop.z;
            const float cs = std::cos(prop.yaw);
            const float sn = std::sin(prop.yaw);
            const float lx = dx * cs + dz * sn;
            const float lz = -dx * sn + dz * cs;
            if (std::fabs(lx) < prop.hx + 0.38f && std::fabs(lz) < prop.hz + 0.38f) {
                return true;
            }
            continue;
        }
        const float dx = x - prop.x;
        const float dz = z - prop.z;
        const float reach = prop.radius + 0.42f;
        if (dx * dx + dz * dz > reach * reach) {
            continue;
        }
        if (prop.kind == 1 && feetY + 0.85f >= prop.y + prop.height) {
            continue;
        }
        return true;
    }
    return false;
}

bool scenerySupport(float x, float z, float& height) {
    bool hit = false;
    for (const SceneryProp& prop : g_props) {
        if (prop.kind != 1) {
            continue;
        }
        const float dx = x - prop.x;
        const float dz = z - prop.z;
        if (dx * dx + dz * dz > prop.radius * prop.radius) {
            continue;
        }
        const float top = prop.y + prop.height;
        if (!hit || top > height) {
            height = top;
            hit = true;
        }
    }
    return hit;
}

bool buildingSupport(float x, float z, float feetY, float& height) {
    bool hit = false;
    for (int i = 0; i < 2; ++i) {
        const BuildingSpot spot = buildingSpot(i);
        float lx = 0.0f;
        float lz = 0.0f;
        worldToBuilding(spot, x, z, lx, lz);
        if (std::fabs(lx) > kBuildHalfW + 0.2f || std::fabs(lz) > kBuildHalfD + 0.2f) {
            continue;
        }
        const float baseY = buildingBaseY(spot);
        float best = -1000.0f;
        for (int ix = 0; ix < kBuildNX; ++ix) {
            for (int iy = 0; iy < kBuildNY; ++iy) {
                for (int iz = 0; iz < kBuildNZ; ++iz) {
                    const std::uint8_t kind = g_buildKind[i][ix][iy][iz];
                    if (kind != kCellFloor && kind != kCellStair && kind != kCellBase && kind != kCellRoof) {
                        continue;
                    }
                    float cx = 0.0f;
                    float cy = 0.0f;
                    float cz = 0.0f;
                    buildingCellLocal(ix, iy, iz, cx, cy, cz);
                    const float half = kBuildCell * 0.5f;
                    if (std::fabs(lx - cx) > half + 0.08f || std::fabs(lz - cz) > half + 0.08f) {
                        continue;
                    }
                    const float top = baseY + cy + half;
                    const float bottom = baseY + cy - half;
                    const float reach = kind == kCellRoof ? 0.85f : 1.60f;
                    const bool canStep = top <= feetY + reach;
                    const bool insideCell = feetY < top + 0.04f && feetY + 0.50f > bottom;
                    if ((canStep || insideCell) && top > best) {
                        best = top;
                    }
                }
            }
        }
        if (best > -999.0f && (!hit || best > height)) {
            height = best;
            hit = true;
        }
    }
    return hit;
}

bool sceneryBlocksShot(float x, float y, float z) {
    for (int i = 0; i < 2; ++i) {
        const BuildingSpot spot = buildingSpot(i);
        float lx = 0.0f;
        float lz = 0.0f;
        worldToBuilding(spot, x, z, lx, lz);
        const float baseY = buildingBaseY(spot);
        const float ly = y - baseY;
        if (ly < kBuildOriginY - 0.2f || ly > kBuildOriginY + kBuildCell * static_cast<float>(kBuildNY) + 0.2f) {
            continue;
        }
        if (std::fabs(lx) > kBuildHalfW + 0.3f || std::fabs(lz) > kBuildHalfD + 0.3f) {
            continue;
        }
        for (int ix = 0; ix < kBuildNX; ++ix) {
            for (int iy = 0; iy < kBuildNY; ++iy) {
                for (int iz = 0; iz < kBuildNZ; ++iz) {
                    if (!buildingCellLive(i, ix, iy, iz)) {
                        continue;
                    }
                    float cx = 0.0f;
                    float cy = 0.0f;
                    float cz = 0.0f;
                    buildingCellLocal(ix, iy, iz, cx, cy, cz);
                    const float half = kBuildCell * 0.5f;
                    if (std::fabs(lx - cx) <= half && std::fabs(ly - cy) <= half && std::fabs(lz - cz) <= half) {
                        return true;
                    }
                }
            }
        }
    }
    for (const SceneryProp& prop : g_props) {
        if (prop.kind == 0 && prop.fall > 0.45f) {
            continue;
        }
        if (y < prop.y || y > prop.y + prop.height) {
            continue;
        }
        const float dx = x - prop.x;
        const float dz = z - prop.z;
        if (prop.kind >= 2) {
            const float cs = std::cos(prop.yaw);
            const float sn = std::sin(prop.yaw);
            const float lx = dx * cs + dz * sn;
            const float lz = -dx * sn + dz * cs;
            if (std::fabs(lx) <= prop.hx && std::fabs(lz) <= prop.hz) {
                return true;
            }
            continue;
        }
        const float radius = prop.kind == 0 ? prop.radius * 2.4f : prop.radius;
        if (dx * dx + dz * dz <= radius * radius) {
            return true;
        }
    }
    return false;
}

int buildingExplode(float x, float y, float z, float radius, float damage) {
    int broken = 0;
    const float radiusSq = radius * radius;
    for (int b = 0; b < 2; ++b) {
        const BuildingSpot spot = buildingSpot(b);
        const float baseY = buildingBaseY(spot);
        for (int ix = 0; ix < kBuildNX; ++ix) {
            for (int iy = 0; iy < kBuildNY; ++iy) {
                for (int iz = 0; iz < kBuildNZ; ++iz) {
                    if (!buildingCellLive(b, ix, iy, iz)) {
                        continue;
                    }
                    float lx = 0.0f;
                    float ly = 0.0f;
                    float lz = 0.0f;
                    buildingCellLocal(ix, iy, iz, lx, ly, lz);
                    float wx = 0.0f;
                    float wz = 0.0f;
                    buildingToWorld(spot, lx, lz, wx, wz);
                    const float wy = baseY + ly;
                    const float dx = wx - x;
                    const float dy = wy - y;
                    const float dz = wz - z;
                    const float distSq = dx * dx + dy * dy + dz * dz;
                    if (distSq > radiusSq) {
                        continue;
                    }
                    const float dist = std::sqrt(distSq);
                    const float falloff = 0.45f + 0.55f * (1.0f - dist / radius);
                    const int dealt = static_cast<int>(damage * falloff + 0.5f);
                    if (dealt <= 0) {
                        continue;
                    }
                    if (dealt < g_buildHp[b][ix][iy][iz]) {
                        g_buildHp[b][ix][iy][iz] = static_cast<std::uint8_t>(g_buildHp[b][ix][iy][iz] - dealt);
                        g_buildDirty = true;
                        continue;
                    }
                    g_buildKind[b][ix][iy][iz] = 0;
                    g_buildHp[b][ix][iy][iz] = 0;
                    ++broken;
                    g_buildDirty = true;
                }
            }
        }
    }
    return broken;
}

bool buildingMeshDirty() {
    return g_buildDirty;
}
