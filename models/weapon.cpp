#include "weapon.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

namespace {

const WeaponDef kWeapons[kWeaponCount] = {
    {"M4A1", "M4A1", L"M4A1.obj", true, false, 0.10f, 0.95f, false, false, 17.0f},
    {"AK47", "AK47", L"AK47.obj", true, false, 0.11f, 1.00f, false, false, 22.0f},
    {"SCAR", "SCAR", L"SCAR.obj", true, false, 0.11f, 0.98f, false, false, 17.0f},
    {"AWP", "AWP", L"AWP.obj", false, false, 1.45f, 1.25f, true, true, 28.0f},
    {"HUNTING RIFLE", "HUNT", L"Hunting Rifle.obj", false, false, 1.15f, 1.10f, true, false, 28.0f},
    {"LEVER ACTION", "LEVER", L"Lever Action.obj", false, false, 0.72f, 1.05f, false, true, 28.0f},
    {"MP5", "MP5", L"MP5.obj", true, false, 0.055f, 0.78f, false, false, 14.0f},
    {"MP7", "MP7", L"MP7.obj", true, false, 0.048f, 0.74f, false, false, 14.0f},
    {"VECTOR", "VECTOR", L"Vector.obj", true, false, 0.048f, 0.76f, false, false, 14.0f},
    {"AUTO SHOTGUN", "ASHOT", L"Auto Shotgun.obj", true, false, 0.24f, 1.18f, false, false, 17.0f},
    {"PUMP SHOTGUN", "PUMP", L"Pump Shotgun.obj", false, false, 0.88f, 1.15f, false, false, 28.0f},
    {"MOSSBERG", "MOSS", L"MossbergShotgun.obj", false, false, 0.90f, 1.16f, false, false, 28.0f},
    {"1911", "1911", L"1911.obj", false, true, 0.22f, 0.68f, false, false, 28.0f},
    {"USP", "USP", L"USP.obj", false, true, 0.20f, 0.64f, false, false, 28.0f},
    {"RUGER 22", "RUGER", L"Ruger 22.obj", false, true, 0.16f, 0.48f, false, false, 28.0f},
};

const AttachDef kAttachments[kAttachCount] = {
    {"RED DOT", L"Red_Dot_Sight.obj", true},
    {"2X RED DOT", L"2xRedDotOptic.obj", true},
    {"EOTECH", L"EOTechSight.obj", true},
    {"SILENCER", L"Silencer.obj", false},
    {"FAT SILENCER", L"Silencer_Fat.obj", false},
    {"RECT SILENCER", L"Silencer_Rectangle.obj", false},
};

bool pathHas(const wchar_t* path, const wchar_t* name) {
    return path && name && wcsstr(path, name) != nullptr;
}

bool gunFacesBackward(const wchar_t* path) {
    return pathHas(path, L"M4A1.obj")
        || pathHas(path, L"AK47.obj")
        || pathHas(path, L"Lever Action.obj")
        || pathHas(path, L"MP5.obj")
        || pathHas(path, L"MP7.obj")
        || pathHas(path, L"Vector.obj")
        || pathHas(path, L"Auto Shotgun.obj")
        || pathHas(path, L"Pump Shotgun.obj")
        || pathHas(path, L"MossbergShotgun.obj")
        || pathHas(path, L"1911.obj")
        || pathHas(path, L"Ruger 22.obj");
}

bool opticFacesBackward(const wchar_t* path) {
    return pathHas(path, L"2xRedDotOptic.obj") || pathHas(path, L"EOTechSight.obj");
}

void lightFace(Vertex& a, Vertex& b, Vertex& c) {
    const float ux = b.x - a.x;
    const float uy = b.y - a.y;
    const float uz = b.z - a.z;
    const float vx = c.x - a.x;
    const float vy = c.y - a.y;
    const float vz = c.z - a.z;
    float nx = uy * vz - uz * vy;
    float ny = uz * vx - ux * vz;
    float nz = ux * vy - uy * vx;
    const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (length > 0.0001f) {
        nx /= length;
        ny /= length;
        nz /= length;
    } else {
        nx = 0.0f;
        ny = 1.0f;
        nz = 0.0f;
    }
    float ndotl = nx * kSunDirX + ny * kSunDirY + nz * kSunDirZ;
    if (ndotl < 0.0f) {
        ndotl = 0.0f;
    }
    const float light = 0.32f + 0.68f * ndotl;
    const float r = 0.22f * light;
    const float g = 0.23f * light;
    const float bcol = 0.25f * light;
    a.r = r;
    a.g = g;
    a.b = bcol;
    b.r = r;
    b.g = g;
    b.b = bcol;
    c.r = r;
    c.g = g;
    c.b = bcol;
}

}  // namespace

const WeaponDef& weaponDef(int index) {
    if (index < 0 || index >= kWeaponCount) {
        return kWeapons[0];
    }
    return kWeapons[index];
}

const AttachDef& attachDef(int index) {
    if (index < 0 || index >= kAttachCount) {
        return kAttachments[0];
    }
    return kAttachments[index];
}

bool loadWeaponMesh(const wchar_t* path, float targetLength, WeaponMesh& out, int kind) {
    out = {};
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"r") != 0 || !file) {
        return false;
    }

    std::vector<float> px;
    std::vector<float> py;
    std::vector<float> pz;
    char line[256];
    while (fgets(line, sizeof(line), file)) {
        if (line[0] == 'v' && line[1] == ' ') {
            float x = 0.0f;
            float y = 0.0f;
            float z = 0.0f;
            if (sscanf_s(line, "v %f %f %f", &x, &y, &z) == 3) {
                px.push_back(x);
                py.push_back(y);
                pz.push_back(z);
            }
        } else if (line[0] == 'f' && line[1] == ' ') {
            int i0 = 0;
            int i1 = 0;
            int i2 = 0;
            if (sscanf_s(line, "f %d %d %d", &i0, &i1, &i2) == 3) {
                const int count = static_cast<int>(px.size());
                if (i0 < 0) {
                    i0 = count + i0 + 1;
                }
                if (i1 < 0) {
                    i1 = count + i1 + 1;
                }
                if (i2 < 0) {
                    i2 = count + i2 + 1;
                }
                if (i0 >= 1 && i1 >= 1 && i2 >= 1 && i0 <= count && i1 <= count && i2 <= count) {
                    Vertex a{px[i0 - 1], pz[i0 - 1], py[i0 - 1], 1, 1, 1};
                    Vertex b{px[i1 - 1], pz[i1 - 1], py[i1 - 1], 1, 1, 1};
                    Vertex c{px[i2 - 1], pz[i2 - 1], py[i2 - 1], 1, 1, 1};
                    out.verts.push_back(a);
                    out.verts.push_back(b);
                    out.verts.push_back(c);
                }
            }
        }
    }
    fclose(file);
    if (out.verts.size() < 3) {
        out.verts.clear();
        return false;
    }

    float minX = out.verts[0].x, maxX = minX;
    float minY = out.verts[0].y, maxY = minY;
    float minZ = out.verts[0].z, maxZ = minZ;
    for (const Vertex& v : out.verts) {
        if (v.x < minX) minX = v.x;
        if (v.x > maxX) maxX = v.x;
        if (v.y < minY) minY = v.y;
        if (v.y > maxY) maxY = v.y;
        if (v.z < minZ) minZ = v.z;
        if (v.z > maxZ) maxZ = v.z;
    }
    auto measure = [&]() {
        minX = maxX = out.verts[0].x;
        minY = maxY = out.verts[0].y;
        minZ = maxZ = out.verts[0].z;
        for (const Vertex& v : out.verts) {
            if (v.x < minX) minX = v.x;
            if (v.x > maxX) maxX = v.x;
            if (v.y < minY) minY = v.y;
            if (v.y > maxY) maxY = v.y;
            if (v.z < minZ) minZ = v.z;
            if (v.z > maxZ) maxZ = v.z;
        }
    };
    measure();
    const float dx = maxX - minX;
    const float dy = maxY - minY;
    const float dz = maxZ - minZ;
    int axis = (dx >= dy && dx >= dz) ? 0 : (dy >= dz ? 1 : 2);
    if (kind == kMeshOptic) {
        if (dy > dx && dy > dz) {
            axis = 1;
        } else {
            axis = dx >= dz ? 0 : 2;
        }
    }
    for (Vertex& v : out.verts) {
        const float x = v.x;
        const float y = v.y;
        const float z = v.z;
        if (axis == 0) {
            v.x = z;
            v.z = x;
        } else if (axis == 1) {
            v.y = -z;
            v.z = y;
        }
    }

    measure();
    float cx = (minX + maxX) * 0.5f;
    float cy = (minY + maxY) * 0.5f;
    for (Vertex& v : out.verts) {
        v.x -= cx;
        v.y -= cy;
    }
    measure();
    const float lengthHint = maxZ - minZ;
    const float tip = lengthHint * 0.08f;
    float plusRadius = 0.0f;
    float minusRadius = 0.0f;
    int plusN = 0;
    int minusN = 0;
    for (const Vertex& v : out.verts) {
        const float radial = std::sqrt(v.x * v.x + v.y * v.y);
        if (v.z >= maxZ - tip) {
            plusRadius += radial;
            ++plusN;
        }
        if (v.z <= minZ + tip) {
            minusRadius += radial;
            ++minusN;
        }
    }
    const bool flipEnds = plusN > 0 && minusN > 0 && (kind == kMeshOptic
        ? plusRadius / static_cast<float>(plusN) < minusRadius / static_cast<float>(minusN)
        : plusRadius / static_cast<float>(plusN) > minusRadius / static_cast<float>(minusN));
    if (flipEnds) {
        for (Vertex& v : out.verts) {
            v.z = -v.z;
            v.x = -v.x;
        }
        measure();
    }

    if (kind == kMeshGun) {
        const float muzzle = (maxZ - minZ) * 0.08f;
        float barrelSum = 0.0f;
        int barrelN = 0;
        for (const Vertex& v : out.verts) {
            if (v.z >= maxZ - muzzle) {
                barrelSum += v.y;
                ++barrelN;
            }
        }
        if (barrelN > 0) {
            const float barrelY = barrelSum / static_cast<float>(barrelN);
            if ((maxY - barrelY) > (barrelY - minY) * 1.18f) {
                for (Vertex& v : out.verts) {
                    v.y = -v.y;
                    v.x = -v.x;
                }
                measure();
            }
        }
    }

    const bool reverseLength = (kind == kMeshGun && gunFacesBackward(path))
        || (kind == kMeshOptic && opticFacesBackward(path));
    if (reverseLength) {
        for (Vertex& v : out.verts) {
            v.z = -v.z;
            v.x = -v.x;
        }
        measure();
    }

    if (kind == kMeshMuzzle) {
        const float end = (maxZ - minZ) * 0.12f;
        auto endHole = [&](bool positive) {
            float cxEnd = 0.0f;
            float cyEnd = 0.0f;
            int count = 0;
            for (const Vertex& v : out.verts) {
                if (positive ? v.z >= maxZ - end : v.z <= minZ + end) {
                    cxEnd += v.x;
                    cyEnd += v.y;
                    ++count;
                }
            }
            if (count == 0) {
                return 1.0e9f;
            }
            cxEnd /= static_cast<float>(count);
            cyEnd /= static_cast<float>(count);
            float hole = 1.0e9f;
            for (const Vertex& v : out.verts) {
                if (positive ? v.z >= maxZ - end : v.z <= minZ + end) {
                    const float dxr = v.x - cxEnd;
                    const float dyr = v.y - cyEnd;
                    const float radial = std::sqrt(dxr * dxr + dyr * dyr);
                    if (radial < hole) {
                        hole = radial;
                    }
                }
            }
            return hole;
        };
        if (endHole(true) + 0.0001f < endHole(false)) {
            for (Vertex& v : out.verts) {
                v.z = -v.z;
                v.x = -v.x;
            }
            measure();
        }
    }

    cx = (minX + maxX) * 0.5f;
    cy = (minY + maxY) * 0.5f;
    if (kind == kMeshMuzzle) {
        const float end = (maxZ - minZ) * 0.12f;
        float rearX = 0.0f;
        float rearY = 0.0f;
        int rearN = 0;
        for (const Vertex& v : out.verts) {
            if (v.z <= minZ + end) {
                rearX += v.x;
                rearY += v.y;
                ++rearN;
            }
        }
        if (rearN > 0) {
            rearX /= static_cast<float>(rearN);
            rearY /= static_cast<float>(rearN);
            float minRear = 1.0e9f;
            float maxRear = 0.0f;
            for (const Vertex& v : out.verts) {
                if (v.z <= minZ + end) {
                    const float dxr = v.x - rearX;
                    const float dyr = v.y - rearY;
                    const float radial = std::sqrt(dxr * dxr + dyr * dyr);
                    if (radial < minRear) {
                        minRear = radial;
                    }
                    if (radial > maxRear) {
                        maxRear = radial;
                    }
                }
            }
            float boreX = 0.0f;
            float boreY = 0.0f;
            int boreN = 0;
            const float inner = minRear + (maxRear - minRear) * 0.45f;
            for (const Vertex& v : out.verts) {
                if (v.z <= minZ + end) {
                    const float dxr = v.x - rearX;
                    const float dyr = v.y - rearY;
                    const float radial = std::sqrt(dxr * dxr + dyr * dyr);
                    if (radial <= inner) {
                        boreX += v.x;
                        boreY += v.y;
                        ++boreN;
                    }
                }
            }
            if (boreN > 0) {
                cx = boreX / static_cast<float>(boreN);
                cy = boreY / static_cast<float>(boreN);
            }
        }
    }
    const float cz = (minZ + maxZ) * 0.5f;
    float length = maxZ - minZ;
    if (kind == kMeshOptic) {
        const float spanX = maxX - minX;
        const float spanY = maxY - minY;
        if (spanX > length) {
            length = spanX;
        }
        if (spanY > length) {
            length = spanY;
        }
    }
    if (length < 0.0001f) {
        length = 1.0f;
    }
    const float scale = targetLength / length;
    out.minX = out.maxX = 0.0f;
    out.minY = out.maxY = 0.0f;
    out.minZ = out.maxZ = 0.0f;
    bool first = true;
    for (Vertex& v : out.verts) {
        v.x = (v.x - cx) * scale;
        v.y = (v.y - cy) * scale;
        v.z = (v.z - cz) * scale;
        if (first) {
            out.minX = out.maxX = v.x;
            out.minY = out.maxY = v.y;
            out.minZ = out.maxZ = v.z;
            first = false;
        } else {
            if (v.x < out.minX) out.minX = v.x;
            if (v.x > out.maxX) out.maxX = v.x;
            if (v.y < out.minY) out.minY = v.y;
            if (v.y > out.maxY) out.maxY = v.y;
            if (v.z < out.minZ) out.minZ = v.z;
            if (v.z > out.maxZ) out.maxZ = v.z;
        }
    }

    const float scaledLen = out.maxZ - out.minZ;
    float barrelSum = 0.0f;
    int barrelN = 0;
    float railY = out.minY;
    float railZ = 0.0f;
    bool railHit = false;
    const float railZ0 = out.minZ + scaledLen * 0.18f;
    const float railZ1 = out.minZ + scaledLen * 0.62f;
    for (const Vertex& v : out.verts) {
        if (v.z >= out.maxZ - scaledLen * 0.08f) {
            barrelSum += v.y;
            ++barrelN;
        }
        if (v.z >= railZ0 && v.z <= railZ1 && v.y >= railY) {
            railY = v.y;
            railZ = v.z;
            railHit = true;
        }
    }
    out.barrelY = barrelN > 0 ? barrelSum / static_cast<float>(barrelN) : 0.0f;
    out.railY = railHit ? railY : out.maxY;
    out.railZ = railHit ? railZ : 0.0f;
    if (kind != kMeshGun) {
        out.barrelY = 0.0f;
        out.railY = out.minY;
        out.railZ = 0.0f;
    }

    for (std::size_t i = 0; i + 2 < out.verts.size(); i += 3) {
        lightFace(out.verts[i], out.verts[i + 1], out.verts[i + 2]);
    }
    return true;
}
