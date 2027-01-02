#define _CRT_RAND_S
#include "main.hpp"
#include "models/integrity.hpp"
#include "models/player.hpp"
#include "models/terrain.hpp"
#include "models/weapon.hpp"

#include <commctrl.h>
#include <d3dcompiler.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <iphlpapi.h>
#include <mmsystem.h>
#include <netfw.h>
#include <oleauto.h>
#include <psapi.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <winhttp.h>

#include <DirectXMath.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {

constexpr wchar_t kGameClass[] = L"Project1GameWindow";
constexpr wchar_t kMemoryClass[] = L"Project1LocalMemoryView";

constexpr int kScopeLabelId = 3001;
constexpr int kRefreshButtonId = 3002;
constexpr int kRegionListId = 3003;
constexpr int kHexPreviewId = 3004;

constexpr UINT kAmdVendor = 0x1002;
constexpr UINT kIntelVendor = 0x8086;

constexpr float kWalkSpeed = 1.4f;
constexpr float kSprintBonus = 2.0f;
constexpr float kGravity = 9.8f;
constexpr float kJumpSpeed = 4.6f;
constexpr float kStepClimbSpeed = 3.8f;
constexpr float kStepDropSpeed = 4.4f;
constexpr float kMaxSmoothStep = 0.90f;
constexpr float kFloorHalf = kTerrainHalf;
constexpr float kPlayerSize = 1.0f;
constexpr float kPlayerHalf = kPlayerSize * 0.5f;
constexpr float kPlayerHeight = 1.0f;
constexpr float kBlockWidth = kPlayerSize * 2.0f;
constexpr float kBlockDepth = kPlayerSize;
constexpr float kBlockHeight = kPlayerHeight * 0.25f;
constexpr unsigned kMaxBlocks = 512;
constexpr unsigned kBlockVertexCapacity = kMaxBlocks * 36;
constexpr unsigned kOutlineVertexCapacity = 512;
constexpr unsigned kBlastVertexCapacity = 8192;
constexpr int kBlastSlots = 256;
constexpr int kScorchMax = 48;
constexpr float kMortarHalf = 5.0f;
constexpr unsigned kGasVertexCapacity = 131072;
constexpr int kGasCanMax = 8;
constexpr int kGasCloudMax = 4;
constexpr int kGasSphereCount = 48;
constexpr float kGasJetGain = 0.72f;
constexpr float kGasLinger = 20.0f;
constexpr float kGasFade = 7.0f;
constexpr float kGasRadius = 15.0f;
constexpr float kGasTickDamage = 5.0f;
constexpr float kGasBloom = 2.4f;
constexpr float kGasCraterRadius = 1.35f;
constexpr float kGasCraterDamage = 72.0f;
constexpr int kFireZoneMax = 4;
constexpr int kFireSphereCount = 32;
constexpr float kFireRadius = 10.0f;
constexpr float kFireTickDamage = 15.0f;
constexpr float kFireDuration = 12.0f;
constexpr float kFireJetGain = 0.88f;
constexpr float kQuietBirdsDelay = 120.0f;
constexpr float kBirdsFadeTime = 10.0f;
constexpr float kBirdsGain = 0.16f;
constexpr float kRifleReloadTime = 1.87f;
constexpr float kSniperReloadTime = 2.59f;
constexpr unsigned long long kDevPassHash = 0xA446137F0A162225ULL;

unsigned long long hashDevPass(const wchar_t* text) {
    unsigned long long hash = 14695981039346656037ULL;
    char utf8[32] = {};
    WideCharToMultiByte(CP_UTF8, 0, text ? text : L"", -1, utf8, 32, nullptr, nullptr);
    for (int i = 0; utf8[i] != '\0'; ++i) {
        hash ^= static_cast<unsigned char>(utf8[i]);
        hash *= 1099511628211ULL;
    }
    return hash;
}
constexpr float kCrouchHeight = kPlayerHeight * 0.5f;
constexpr float kShoulderBack = 2.6f;
constexpr float kShoulderRight = 0.72f;
constexpr float kShoulderLift = 0.18f;
constexpr float kFovY = 1.22173048f;
constexpr unsigned kHudVertexCapacity = 65536;
constexpr unsigned kWeaponVertexCapacity = 65536;

const char kShaderSource[] = R"(
cbuffer Frame : register(b0) {
    row_major float4x4 viewProj;
    float3 camForward;
    float sky;
    float3 camRight;
    float aspectTan;
    float3 camUp;
    float tanHalf;
    float3 sunDir;
    float sunPad;
    float saturation;
    float3 satPad;
    float4 build0;
    float4 build1;
    float boxCount;
    float3 shadowPad;
    float3 camPos;
    float weather;
    float alpha;
    float time;
    float waterY;
    float clipWater;
    float2 sunUV;
    float2 screenSize;
    row_major float4x4 reflectViewProj;
    float cheapShade;
    float3 cheapPad;
};

struct VSIn {
    float3 pos : POSITION;
    float3 color : COLOR;
};

struct VSOut {
    float4 pos : SV_Position;
    float3 color : COLOR0;
    float3 world : TEXCOORD0;
};

void gerstner(float2 xz, float t, out float3 disp, out float3 nrm) {
    disp = 0;
    float3 tangent = float3(1, 0, 0);
    float3 binormal = float3(0, 0, 1);
    float2 dirs[4] = { normalize(float2(1.0, 0.18)), normalize(float2(0.82, -0.34)), normalize(float2(0.55, 0.62)), normalize(float2(-0.22, 0.96)) };
    float amps[4] = { 0.070, 0.046, 0.028, 0.018 };
    float lens[4] = { 7.4, 4.6, 2.8, 1.7 };
    float spes[4] = { 1.35, 1.70, 2.10, 2.55 };
    float steeps[4] = { 0.42, 0.36, 0.30, 0.24 };
    [unroll] for (int i = 0; i < 4; ++i) {
        float k = 6.2831853 / lens[i];
        float phase = k * (dot(dirs[i], xz) - spes[i] * t);
        float s = sin(phase);
        float c = cos(phase);
        float a = amps[i];
        float q = steeps[i];
        disp.x += q * a * dirs[i].x * c;
        disp.z += q * a * dirs[i].y * c;
        disp.y += a * s;
        tangent += float3(-q * dirs[i].x * dirs[i].x * k * a * s, dirs[i].x * k * a * c, -q * dirs[i].x * dirs[i].y * k * a * s);
        binormal += float3(-q * dirs[i].x * dirs[i].y * k * a * s, dirs[i].y * k * a * c, -q * dirs[i].y * dirs[i].y * k * a * s);
    }
    nrm = normalize(cross(binormal, tangent));
}

VSOut VSMain(VSIn input) {
    VSOut o;
    o.world = input.pos;
    if (sky > 4.5) {
        o.pos = float4(input.pos.xy, 0.0, 1.0);
        o.color = input.color;
    } else if (sky > 3.5) {
        o.world = input.pos;
        o.pos = mul(float4(o.world, 1.0), viewProj);
        o.color = float3(0.0, 1.0, 0.0);
    } else if (sky > 2.5) {
        o.pos = mul(float4(input.pos, 1.0), viewProj);
        o.color = input.color;
    } else if (sky > 1.5) {
        o.pos = float4(input.pos.xy, 0.0, 1.0);
        o.color = input.color;
    } else if (sky > 0.5) {
        o.pos = float4(input.pos.xy, 1.0, 1.0);
        o.color = camForward + camRight * (input.pos.x * aspectTan) + camUp * (input.pos.y * tanHalf);
    } else {
        o.pos = mul(float4(input.pos, 1.0), viewProj);
        o.color = input.color;
    }
    return o;
}

Texture2D heightTex : register(t0);
Texture3D buildTex0 : register(t1);
Texture3D buildTex1 : register(t2);
StructuredBuffer<float4> shadowBoxes : register(t3);
Texture2D pbrMask : register(t4);
Texture2D reflectTex : register(t5);
Texture2D sceneTex : register(t6);
SamplerState shadowSamp : register(s0);
SamplerState linearSamp : register(s1);

float3 graded(float3 color) {
    float luma = dot(color, float3(0.299, 0.587, 0.114));
    return lerp(float3(luma, luma, luma), color, saturation);
}

float sampleTerrain(float x, float z) {
    float2 uv = float2((x + 40.0) / 80.0, (z + 40.0) / 80.0);
    return heightTex.SampleLevel(shadowSamp, uv, 0).r;
}

bool rayBox(float3 origin, float3 dir, float3 bmin, float3 bmax) {
    float3 inv = 1.0 / dir;
    float3 t0 = (bmin - origin) * inv;
    float3 t1 = (bmax - origin) * inv;
    float3 tmin = min(t0, t1);
    float3 tmax = max(t0, t1);
    float tNear = max(max(tmin.x, tmin.y), tmin.z);
    float tFar = min(min(tmax.x, tmax.y), tmax.z);
    return tFar >= max(tNear, 0.0);
}

bool hitBuilding(float3 origin, float3 dir, float4 frame, Texture3D occ) {
    float cs = cos(frame.z);
    float sn = sin(frame.z);
    float3 localO;
    float dx = origin.x - frame.x;
    float dz = origin.z - frame.y;
    localO.x = dx * cs + dz * sn;
    localO.y = origin.y - frame.w;
    localO.z = -dx * sn + dz * cs;
    float3 localD;
    localD.x = dir.x * cs + dir.z * sn;
    localD.y = dir.y;
    localD.z = -dir.x * sn + dir.z * cs;
    float3 bmin = float3(-4.40, -0.55, -3.60);
    float3 bmax = bmin + float3(21.0, 13.0, 18.0) * 0.42;
    float3 inv = 1.0 / localD;
    float3 t0 = (bmin - localO) * inv;
    float3 t1 = (bmax - localO) * inv;
    float3 tmin = min(t0, t1);
    float3 tmax = max(t0, t1);
    float tNear = max(max(tmin.x, tmin.y), tmin.z);
    float tFar = min(min(tmax.x, tmax.y), tmax.z);
    if (tFar < max(tNear, 0.0)) {
        return false;
    }
    float t = max(tNear, 0.02);
    [loop] for (int i = 0; i < 8; ++i) {
        if (t > tFar) {
            break;
        }
        float3 p = localO + localD * t;
        float3 uvw = (p - bmin) / (bmax - bmin);
        if (occ.SampleLevel(shadowSamp, float3(uvw.x, uvw.z, uvw.y), 0).r > 0.5) {
            return true;
        }
        t += 0.72;
    }
    return false;
}

bool onTerrainGround(float3 world) {
    if (world.x < -40.0 || world.x > 40.0 || world.z < -40.0 || world.z > 40.0) {
        return false;
    }
    float ground = sampleTerrain(world.x, world.z);
    return abs(world.y - ground) < 0.55;
}

float traceShadow(float3 world) {
    bool ground = onTerrainGround(world);
    int steps = 8;
    float stride = 10.0 / max((float)steps, 1.0);
    float3 origin = world + sunDir * 0.35;
    if (!ground) {
        [loop] for (int s = 1; s <= 8; ++s) {
            if (s > steps) {
                break;
            }
            float3 p = origin + sunDir * (stride * s);
            if (p.x > -40.0 && p.x < 40.0 && p.z > -40.0 && p.z < 40.0) {
                if (s > 1 && p.y + 0.32 < sampleTerrain(p.x, p.z)) {
                    return 0.38;
                }
            }
            if (p.y > 18.0) {
                break;
            }
        }
    }
    int count = (int)boxCount;
    [loop] for (int i = 0; i < count; ++i) {
        float4 b0 = shadowBoxes[i * 2];
        float4 b1 = shadowBoxes[i * 2 + 1];
        float midX = (b0.x + b1.x) * 0.5;
        float midZ = (b0.z + b1.z) * 0.5;
        float dx = world.x - midX;
        float dz = world.z - midZ;
        if (dx * dx + dz * dz > 64.0) {
            continue;
        }
        if (rayBox(origin, sunDir, b0.xyz, b1.xyz)) {
            return 0.38;
        }
    }
    if (hitBuilding(origin, sunDir, build0, buildTex0) || hitBuilding(origin, sunDir, build1, buildTex1)) {
        return 0.38;
    }
    return 1.0;
}

float3 fresnelSchlick(float cosTheta, float3 f0) {
    return f0 + (1.0 - f0) * pow(1.0 - saturate(cosTheta), 5.0);
}

float distributionGGX(float ndoth, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float d = ndoth * ndoth * (a2 - 1.0) + 1.0;
    return a2 / max(3.14159265 * d * d, 0.0001);
}

float geometrySchlick(float ndotx, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return ndotx / max(ndotx * (1.0 - k) + k, 0.0001);
}

float3 pbrLight(float3 albedo, float3 n, float3 v, float roughness, float metallic, float ao, float shade) {
    float3 l = sunDir;
    float3 h = normalize(v + l);
    float ndotl = saturate(dot(n, l));
    float ndotv = saturate(dot(n, v));
    float ndoth = saturate(dot(n, h));
    float vdoth = saturate(dot(v, h));
    float3 f0 = lerp(float3(0.04, 0.04, 0.04), albedo, metallic);
    float3 f = fresnelSchlick(vdoth, f0);
    float d = distributionGGX(ndoth, max(roughness, 0.04));
    float g = geometrySchlick(ndotv, roughness) * geometrySchlick(ndotl, roughness);
    float3 spec = (d * g * f) / max(4.0 * ndotv * ndotl, 0.001);
    float3 kd = (1.0 - f) * (1.0 - metallic);
    float3 sunCol = float3(1.0, 0.93, 0.78) * (weather > 0.5 ? 0.42 : 1.0);
    float3 ambient = albedo * (0.22 + 0.10 * n.y) * ao;
    float3 lit = ambient + (kd * albedo / 3.14159265 + spec) * sunCol * ndotl * shade;
    return lit;
}

void sampleMask(float3 world, float3 albedo, float3 n, out float roughness, out float metallic, out float ao, out float wet) {
    roughness = 0.72;
    metallic = 0.0;
    ao = 1.0;
    wet = 0.0;
    if (world.x > -40.0 && world.x < 40.0 && world.z > -40.0 && world.z < 40.0) {
        float2 uv = float2((world.x + 40.0) / 80.0, (world.z + 40.0) / 80.0);
        float ground = sampleTerrain(world.x, world.z);
        if (abs(world.y - ground) < 0.55) {
            float4 mask = pbrMask.SampleLevel(linearSamp, uv, 0);
            roughness = mask.r;
            metallic = mask.g;
            ao = mask.b;
            wet = mask.a;
            return;
        }
    }
    float luma = dot(albedo, float3(0.299, 0.587, 0.114));
    float sat = max(albedo.r, max(albedo.g, albedo.b)) - min(albedo.r, min(albedo.g, albedo.b));
    if (sat < 0.08 && luma < 0.45) {
        metallic = 0.72;
        roughness = 0.34;
    } else if (albedo.g > albedo.r + 0.08 && albedo.g > albedo.b) {
        roughness = 0.84;
    } else if (albedo.r > 0.30 && albedo.g > 0.18 && albedo.b < 0.20) {
        roughness = 0.68;
    }
    ao = saturate(0.62 + 0.38 * n.y);
}
)"
R"(
float hash13(float3 p) {
    p = frac(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}

float valueNoise3(float3 p) {
    float3 i = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float n000 = hash13(i);
    float n100 = hash13(i + float3(1, 0, 0));
    float n010 = hash13(i + float3(0, 1, 0));
    float n110 = hash13(i + float3(1, 1, 0));
    float n001 = hash13(i + float3(0, 0, 1));
    float n101 = hash13(i + float3(1, 0, 1));
    float n011 = hash13(i + float3(0, 1, 1));
    float n111 = hash13(i + float3(1, 1, 1));
    float nx00 = lerp(n000, n100, f.x);
    float nx10 = lerp(n010, n110, f.x);
    float nx01 = lerp(n001, n101, f.x);
    float nx11 = lerp(n011, n111, f.x);
    return lerp(lerp(nx00, nx10, f.y), lerp(nx01, nx11, f.y), f.z);
}

float fbm3(float3 p) {
    float v = 0.0;
    float a = 0.5;
    [unroll] for (int i = 0; i < 4; ++i) {
        v += valueNoise3(p) * a;
        p = p * 2.03 + 17.1;
        a *= 0.5;
    }
    return v;
}

float ridged3(float3 p) {
    float v = 0.0;
    float a = 0.5;
    float w = 1.0;
    [unroll] for (int i = 0; i < 5; ++i) {
        float n = 1.0 - abs(valueNoise3(p) * 2.0 - 1.0);
        n *= n;
        n *= w;
        w = saturate(n * 1.6);
        v += n * a;
        p = p * 2.17 + 9.2;
        a *= 0.52;
    }
    return v;
}

float3 bumpNormal(float3 n, float3 world, float height, float strength) {
    float3 dpdx = ddx(world);
    float3 dpdy = ddy(world);
    float dhdx = ddx(height);
    float dhdy = ddy(height);
    float3 r1 = cross(dpdy, n);
    float3 r2 = cross(n, dpdx);
    float det = dot(dpdx, r1);
    float3 grad = (dhdx * r1 + dhdy * r2) / max(abs(det), 0.00001) * sign(det);
    return normalize(n - grad * strength);
}

bool inBuilding(float3 world, float4 frame) {
    float cs = cos(frame.z);
    float sn = sin(frame.z);
    float dx = world.x - frame.x;
    float dz = world.z - frame.y;
    float3 local;
    local.x = dx * cs + dz * sn;
    local.y = world.y - frame.w;
    local.z = -dx * sn + dz * cs;
    return local.x > -4.55 && local.x < 4.55 && local.z > -3.75 && local.z < 4.10 && local.y > -0.70 && local.y < 5.10;
}

float luma3(float3 c) {
    return dot(c, float3(0.299, 0.587, 0.114));
}

float3 fxaa(float2 uv) {
    float2 texel = 1.0 / max(screenSize, float2(1.0, 1.0));
    float3 rgbM = sceneTex.SampleLevel(linearSamp, uv, 0).rgb;
    float3 rgbN = sceneTex.SampleLevel(linearSamp, uv + float2(0, -texel.y), 0).rgb;
    float3 rgbS = sceneTex.SampleLevel(linearSamp, uv + float2(0, texel.y), 0).rgb;
    float3 rgbW = sceneTex.SampleLevel(linearSamp, uv + float2(-texel.x, 0), 0).rgb;
    float3 rgbE = sceneTex.SampleLevel(linearSamp, uv + float2(texel.x, 0), 0).rgb;
    float lumaM = luma3(rgbM);
    float lumaN = luma3(rgbN);
    float lumaS = luma3(rgbS);
    float lumaW = luma3(rgbW);
    float lumaE = luma3(rgbE);
    float lumaMin = min(lumaM, min(min(lumaN, lumaS), min(lumaW, lumaE)));
    float lumaMax = max(lumaM, max(max(lumaN, lumaS), max(lumaW, lumaE)));
    float range = lumaMax - lumaMin;
    if (range < 0.16) {
        return rgbM;
    }
    float3 rgbNW = sceneTex.SampleLevel(linearSamp, uv + float2(-texel.x, -texel.y), 0).rgb;
    float3 rgbNE = sceneTex.SampleLevel(linearSamp, uv + float2(texel.x, -texel.y), 0).rgb;
    float3 rgbSW = sceneTex.SampleLevel(linearSamp, uv + float2(-texel.x, texel.y), 0).rgb;
    float3 rgbSE = sceneTex.SampleLevel(linearSamp, uv + float2(texel.x, texel.y), 0).rgb;
    float2 dir;
    dir.x = -((lumaN + lumaS) - 2.0 * lumaM) + ((luma3(rgbNW) + luma3(rgbSW)) - (luma3(rgbNE) + luma3(rgbSE))) * 0.5;
    dir.y = ((lumaW + lumaE) - 2.0 * lumaM) + ((luma3(rgbNW) + luma3(rgbNE)) - (luma3(rgbSW) + luma3(rgbSE))) * 0.5;
    dir = normalize(dir + 1e-5);
    float3 rgbA = 0.5 * (
        sceneTex.SampleLevel(linearSamp, uv + dir * texel * 0.5, 0).rgb +
        sceneTex.SampleLevel(linearSamp, uv - dir * texel * 0.5, 0).rgb);
    float3 rgbB = rgbA * 0.5 + 0.25 * (
        sceneTex.SampleLevel(linearSamp, uv + dir * texel, 0).rgb +
        sceneTex.SampleLevel(linearSamp, uv - dir * texel, 0).rgb);
    float lumaB = luma3(rgbB);
    float3 aa = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
    return lerp(rgbM, aa, 0.42);
}

float houseHeight(float3 world, float3 n, float3 albedo) {
    float2 uv = abs(n.y) > 0.55 ? world.xz : (abs(n.x) > abs(n.z) ? world.zy : world.xy);
    if (albedo.r > 0.50 && albedo.g > 0.45) {
        uv *= 2.6;
        float row = floor(uv.y);
        uv.x += fmod(row, 2.0) * 0.5;
        float2 f = frac(uv);
        float mortar = smoothstep(0.0, 0.06, f.x) * smoothstep(0.0, 0.08, f.y) * smoothstep(0.0, 0.06, 1.0 - f.x) * smoothstep(0.0, 0.08, 1.0 - f.y);
        return mortar * 0.85 + fbm3(world * 3.4) * 0.15;
    }
    if (albedo.r > 0.30 && albedo.g < 0.22) {
        uv *= 3.8;
        float tile = abs(frac(uv.x) - 0.5) + abs(frac(uv.y * 0.55) - 0.5);
        return saturate(1.0 - tile) + fbm3(world * 4.0) * 0.12;
    }
    return fbm3(world * 5.2);
}

float4 PSMain(VSOut input) : SV_Target {
    if (sky > 4.5) {
        float2 uv = input.pos.xy / max(screenSize, float2(1.0, 1.0));
        float3 scene = fxaa(uv);
        float2 delta = sunUV - uv;
        float decay = 1.0;
        float3 rays = 0;
        float2 stepUV = delta / 12.0;
        float2 sampleUV = uv;
        [loop] for (int i = 0; i < 12; ++i) {
            sampleUV += stepUV;
            float3 tap = sceneTex.SampleLevel(linearSamp, saturate(sampleUV), 0).rgb;
            float lum = dot(tap, float3(0.30, 0.50, 0.20));
            float skyMask = saturate((lum - 0.78) * 2.2);
            rays += tap * skyMask * decay;
            decay *= 0.912;
        }
        rays *= 0.008;
        float sunVisible = saturate(1.0 - length(sunUV - 0.5) * 0.15);
        float weatherFade = weather > 1.5 ? 0.18 : (weather > 0.5 ? 0.28 : 1.0);
        float3 color = scene + rays * weatherFade * sunVisible * float3(1.0, 0.90, 0.68);
        return float4(graded(color), 1.0);
    }
    if (sky > 3.5) {
        float3 n = normalize(input.color);
        float3 v = normalize(camPos - input.world);
        float ndotv = saturate(dot(n, v));
        float3 f = fresnelSchlick(ndotv, float3(0.02, 0.03, 0.04));
        float3 skyRefl = float3(0.46, 0.68, 0.90);
        if (weather > 0.5 && weather < 1.5) {
            skyRefl = float3(0.62, 0.64, 0.66);
        } else if (weather > 1.5) {
            skyRefl = float3(0.42, 0.44, 0.46);
        }
        float3 deep = float3(0.05, 0.16, 0.22);
        float3 shallow = float3(0.10, 0.30, 0.36);
        float3 water = lerp(deep, shallow, saturate(0.35 + n.y * 0.4));
        float3 lit = lerp(water, skyRefl, saturate(0.28 + f.x * 0.42));
        float3 h = normalize(v + sunDir);
        float spec = pow(saturate(dot(n, h)), 96.0) * (weather > 0.5 ? 0.25 : 1.0);
        lit += float3(1.0, 0.94, 0.78) * spec * 0.55;
        if (weather > 0.5 && weather < 1.5) {
            float dist = length(input.world - camPos);
            lit = lerp(lit, float3(0.58, 0.60, 0.62), saturate((dist - 36.0) / 20.0));
        }
        return float4(graded(lit), 0.86);
    }
    if (sky > 2.5) {
        return float4(input.color, sunPad);
    }
    if (sky > 1.5) {
        return float4(input.color, alpha);
    }
    if (sky > 0.5) {
        float3 dir = normalize(input.color);
        float3 horizon = float3(0.66, 0.83, 0.98);
        float3 zenith = float3(0.15, 0.38, 0.86);
        float3 below = float3(0.07, 0.18, 0.42);
        if (weather > 0.5 && weather < 1.5) {
            horizon = float3(0.62, 0.64, 0.66);
            zenith = float3(0.48, 0.50, 0.53);
            below = float3(0.40, 0.42, 0.44);
        } else if (weather > 1.5) {
            horizon = float3(0.46, 0.48, 0.50);
            zenith = float3(0.28, 0.30, 0.33);
            below = float3(0.22, 0.23, 0.25);
        }
        float3 color = dir.y >= 0.0
            ? lerp(horizon, zenith, saturate(dir.y))
            : lerp(horizon, below, saturate(-dir.y));
        if (weather > 1.5) {
            float n = frac(sin(dot(dir.xz, float2(12.9898, 78.233))) * 43758.5453);
            float n2 = frac(sin(dot(dir.xy + dir.z, float2(39.346, 11.135))) * 23421.631);
            float cloud = saturate((n * 0.65 + n2 * 0.35 - 0.42) * 2.4);
            color = lerp(color, float3(0.58, 0.59, 0.61), cloud * saturate(dir.y + 0.15));
        }
        float sunAmount = saturate(dot(dir, sunDir));
        float sun = sunAmount * sunAmount;
        sun *= sun;
        float sunScale = weather > 0.5 ? 0.18 : 1.0;
        color += float3(1.0, 0.86, 0.55) * sun * sunAmount * sunScale;
        color += float3(1.0, 0.72, 0.32) * sun * 0.18 * sunScale;
        return float4(graded(color), 1.0);
    }
    if (clipWater > 0.5 && input.world.y < waterY - 0.04) {
        discard;
    }
    float3 n = normalize(cross(ddx(input.world), ddy(input.world)));
    float3 v = normalize(camPos - input.world);
    if (dot(n, v) < 0.0) {
        n = -n;
    }
    float3 albedo = input.color;
    if (cheapPad.x > 0.5 && albedo.g > albedo.r && albedo.g > albedo.b) {
        float grassLuma = dot(albedo, float3(0.299, 0.587, 0.114));
        albedo = lerp(float3(grassLuma, grassLuma, grassLuma), albedo, 0.38);
    }
    if (cheapShade > 0.5) {
        float shade = saturate(0.40 + 0.60 * saturate(n.y));
        return float4(graded(albedo * (0.52 + 0.48 * shade)), alpha);
    }
    float luma = dot(albedo, float3(0.299, 0.587, 0.114));
    float sat = max(albedo.r, max(albedo.g, albedo.b)) - min(albedo.r, min(albedo.g, albedo.b));
    bool house = inBuilding(input.world, build0) || inBuilding(input.world, build1);
    bool rock = !house && sat < 0.10 && albedo.g <= albedo.r + 0.01 && (
        (luma > 0.38 && luma < 0.58) ||
        (luma > 0.24 && luma < 0.34 && albedo.r < 0.34));
    float dist = length(input.world - camPos);
    bool onGround = onTerrainGround(input.world);
    bool foliage = !house && !onGround && albedo.g > albedo.r + 0.06 && albedo.g > albedo.b;
    float roughness, metallic, ao, wet;
    sampleMask(input.world, input.color, n, roughness, metallic, ao, wet);
    float nearDetail = onGround ? 0.35 : saturate(1.0 - (dist - 8.0) / 18.0);
    float detail = 0.5;
    if (nearDetail > 0.04 && !foliage) {
        detail = fbm3(input.world * 2.15);
        albedo *= 0.992 + detail * 0.016 * nearDetail;
    }
    if (rock && nearDetail > 0.02) {
        float ridge = ridged3(input.world * 3.6);
        albedo *= 0.92 + ridge * 0.14 * nearDetail;
        albedo = lerp(albedo, albedo * float3(0.96, 0.95, 0.93), ridge * nearDetail);
        n = bumpNormal(n, input.world, ridge, 0.20 * nearDetail);
        roughness = 0.66 + (1.0 - ridge) * 0.08;
    } else if (house && nearDetail > 0.02) {
        float h = houseHeight(input.world, n, input.color);
        albedo *= 0.95 + h * 0.06 * nearDetail;
        n = bumpNormal(n, input.world, h, 0.16 * nearDetail);
        roughness = lerp(0.76, 0.58, h);
    } else if (nearDetail > 0.02) {
        n = bumpNormal(n, input.world, detail, 0.018 * nearDetail);
    }
    if (foliage) {
        float3 canopy = normalize(n + float3(0.0, 0.55, 0.0));
        n = normalize(lerp(n, canopy, 0.42));
        roughness = 0.88;
    } else if (!onGround) {
        float edge = saturate(length(fwidth(n)) * 1.8) * nearDetail;
        n = normalize(lerp(n, normalize(n + v * 0.15), edge * 0.22));
    }
    albedo = lerp(albedo, albedo * float3(0.72, 0.78, 0.74), wet * 0.65);
    roughness = lerp(roughness, roughness * 0.45, wet);
    float shade = traceShadow(input.world);
    float3 lit = pbrLight(albedo, n, v, roughness, metallic, ao, shade);
    if (weather > 0.5 && weather < 1.5) {
        float fog = saturate((dist - 36.0) / 20.0);
        lit = lerp(lit, float3(0.58, 0.60, 0.62), fog);
    } else if (weather > 1.5) {
        lit *= 0.78;
    }
    return float4(graded(lit), alpha);
}
)";

struct FrameCB {
    DirectX::XMFLOAT4X4 viewProj;
    DirectX::XMFLOAT3 camForward;
    float sky;
    DirectX::XMFLOAT3 camRight;
    float aspectTan;
    DirectX::XMFLOAT3 camUp;
    float tanHalf;
    DirectX::XMFLOAT3 sunDir;
    float sunPad;
    float saturation;
    float satPad[3];
    DirectX::XMFLOAT4 build0;
    DirectX::XMFLOAT4 build1;
    float boxCount;
    float shadowPad[3];
    DirectX::XMFLOAT3 camPos;
    float weather;
    float alpha;
    float time;
    float waterY;
    float clipWater;
    DirectX::XMFLOAT2 sunUV;
    DirectX::XMFLOAT2 screenSize;
    DirectX::XMFLOAT4X4 reflectViewProj;
    float cheapShade;
    float cheapPad[3];
};

static_assert(sizeof(FrameCB) % 16 == 0, "frame constant buffer alignment");

FrameCB g_drawFrame{};

bool keyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool windowsKeyDown() {
    return keyDown(VK_LWIN) || keyDown(VK_RWIN);
}

Microsoft::WRL::ComPtr<ID3D11Buffer> makeStaticVB(ID3D11Device* device, const Vertex* vertices, UINT count) {
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = sizeof(Vertex) * count;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = vertices;
    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
    if (FAILED(device->CreateBuffer(&desc, &data, &buffer))) {
        return nullptr;
    }
    return buffer;
}

void enableDpiAwareness() {
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
        SetProcessDPIAware();
    }
}

bool isProcessElevated() {
    BOOL elevated = FALSE;
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION elevation{};
        DWORD size = 0;
        if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size)) {
            elevated = elevation.TokenIsElevated;
        }
        CloseHandle(token);
    }
    return elevated == TRUE;
}

bool sameExePath(BSTR application, const wchar_t* exePath) {
    if (!application || !exePath) {
        return false;
    }
    wchar_t fullApp[MAX_PATH] = {};
    wchar_t fullExe[MAX_PATH] = {};
    if (!GetFullPathNameW(application, MAX_PATH, fullApp, nullptr)) {
        wcsncpy_s(fullApp, application, _TRUNCATE);
    }
    if (!GetFullPathNameW(exePath, MAX_PATH, fullExe, nullptr)) {
        wcsncpy_s(fullExe, exePath, _TRUNCATE);
    }
    return _wcsicmp(fullApp, fullExe) == 0;
}

bool gameFirewallAllowsOutside() {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INetFwPolicy2* policy = nullptr;
    INetFwRules* rules = nullptr;
    IUnknown* unknown = nullptr;
    IEnumVARIANT* enumerator = nullptr;
    bool allowed = false;
    bool blocked = false;

    if (FAILED(CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&policy))) ||
        FAILED(policy->get_Rules(&rules)) ||
        FAILED(rules->get__NewEnum(&unknown)) ||
        FAILED(unknown->QueryInterface(__uuidof(IEnumVARIANT), reinterpret_cast<void**>(&enumerator)))) {
        if (enumerator) {
            enumerator->Release();
        }
        if (unknown) {
            unknown->Release();
        }
        if (rules) {
            rules->Release();
        }
        if (policy) {
            policy->Release();
        }
        if (SUCCEEDED(init)) {
            CoUninitialize();
        }
        return false;
    }

    VARIANT item;
    VariantInit(&item);
    while (enumerator->Next(1, &item, nullptr) == S_OK) {
        if (item.vt == VT_DISPATCH && item.pdispVal) {
            INetFwRule* rule = nullptr;
            if (SUCCEEDED(item.pdispVal->QueryInterface(__uuidof(INetFwRule), reinterpret_cast<void**>(&rule)))) {
                BSTR application = nullptr;
                VARIANT_BOOL enabled = VARIANT_FALSE;
                NET_FW_RULE_DIRECTION direction = NET_FW_RULE_DIR_IN;
                NET_FW_ACTION action = NET_FW_ACTION_BLOCK;
                long profiles = 0;
                long protocol = NET_FW_IP_PROTOCOL_ANY;
                rule->get_ApplicationName(&application);
                rule->get_Enabled(&enabled);
                rule->get_Direction(&direction);
                rule->get_Action(&action);
                rule->get_Profiles(&profiles);
                rule->get_Protocol(&protocol);
                if (enabled == VARIANT_TRUE && direction == NET_FW_RULE_DIR_IN && sameExePath(application, exePath)) {
                    if (action == NET_FW_ACTION_BLOCK) {
                        blocked = true;
                    }
                    if (action == NET_FW_ACTION_ALLOW &&
                        (protocol == NET_FW_IP_PROTOCOL_TCP || protocol == NET_FW_IP_PROTOCOL_ANY) &&
                        (profiles & NET_FW_PROFILE2_PUBLIC) != 0 &&
                        (profiles & NET_FW_PROFILE2_PRIVATE) != 0) {
                        allowed = true;
                    }
                }
                if (application) {
                    SysFreeString(application);
                }
                rule->Release();
            }
        }
        VariantClear(&item);
    }

    enumerator->Release();
    unknown->Release();
    rules->Release();
    policy->Release();
    if (SUCCEEDED(init)) {
        CoUninitialize();
    }
    return allowed && !blocked;
}

bool addFirewallAllowRule(INetFwRules* rules, const wchar_t* exePath, const wchar_t* name, long protocol) {
    INetFwRule* rule = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwRule), reinterpret_cast<void**>(&rule)))) {
        return false;
    }
    BSTR existing = SysAllocString(name);
    rules->Remove(existing);
    SysFreeString(existing);
    BSTR ruleName = SysAllocString(name);
    BSTR application = SysAllocString(exePath);
    BSTR description = SysAllocString(L"Allow outside network connections for the game.");
    rule->put_Name(ruleName);
    rule->put_Description(description);
    rule->put_ApplicationName(application);
    rule->put_Protocol(protocol);
    rule->put_Direction(NET_FW_RULE_DIR_IN);
    rule->put_Action(NET_FW_ACTION_ALLOW);
    rule->put_Profiles(NET_FW_PROFILE2_ALL);
    rule->put_Enabled(VARIANT_TRUE);
    rule->put_EdgeTraversal(VARIANT_TRUE);
    const HRESULT added = rules->Add(rule);
    SysFreeString(ruleName);
    SysFreeString(application);
    SysFreeString(description);
    rule->Release();
    return SUCCEEDED(added);
}

bool authorizeGameFirewall() {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INetFwPolicy2* policy = nullptr;
    INetFwRules* rules = nullptr;
    IUnknown* unknown = nullptr;
    IEnumVARIANT* enumerator = nullptr;
    bool ok = false;

    if (FAILED(CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&policy))) ||
        FAILED(policy->get_Rules(&rules)) ||
        FAILED(rules->get__NewEnum(&unknown)) ||
        FAILED(unknown->QueryInterface(__uuidof(IEnumVARIANT), reinterpret_cast<void**>(&enumerator)))) {
        if (enumerator) {
            enumerator->Release();
        }
        if (unknown) {
            unknown->Release();
        }
        if (rules) {
            rules->Release();
        }
        if (policy) {
            policy->Release();
        }
        if (SUCCEEDED(init)) {
            CoUninitialize();
        }
        return false;
    }

    VARIANT item;
    VariantInit(&item);
    while (enumerator->Next(1, &item, nullptr) == S_OK) {
        if (item.vt == VT_DISPATCH && item.pdispVal) {
            INetFwRule* rule = nullptr;
            if (SUCCEEDED(item.pdispVal->QueryInterface(__uuidof(INetFwRule), reinterpret_cast<void**>(&rule)))) {
                BSTR application = nullptr;
                NET_FW_RULE_DIRECTION direction = NET_FW_RULE_DIR_IN;
                rule->get_ApplicationName(&application);
                rule->get_Direction(&direction);
                if (direction == NET_FW_RULE_DIR_IN && sameExePath(application, exePath)) {
                    rule->put_Enabled(VARIANT_FALSE);
                }
                if (application) {
                    SysFreeString(application);
                }
                rule->Release();
            }
        }
        VariantClear(&item);
    }

    ok = addFirewallAllowRule(rules, exePath, L"game1 inbound TCP", NET_FW_IP_PROTOCOL_TCP) &&
         addFirewallAllowRule(rules, exePath, L"game1 inbound UDP", NET_FW_IP_PROTOCOL_UDP);

    enumerator->Release();
    unknown->Release();
    rules->Release();
    policy->Release();
    if (SUCCEEDED(init)) {
        CoUninitialize();
    }
    return ok;
}

void ensureOutsideFirewallAccess() {
    if (gameFirewallAllowsOutside()) {
        return;
    }
    if (isProcessElevated()) {
        authorizeGameFirewall();
        return;
    }
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas";
    info.lpFile = exePath;
    info.lpParameters = L"--allow-firewall";
    info.nShow = SW_HIDE;
    if (ShellExecuteExW(&info) && info.hProcess) {
        WaitForSingleObject(info.hProcess, 60000);
        CloseHandle(info.hProcess);
    }
}

int rankForVendor(UINT vendor) {
    if (vendor == kAmdVendor) {
        return 0;
    }
    if (vendor == kIntelVendor) {
        return 1;
    }
    return 2;
}

const wchar_t* protectName(DWORD protect) {
    switch (protect & 0xFF) {
    case PAGE_NOACCESS: return L"No access";
    case PAGE_READONLY: return L"Read";
    case PAGE_READWRITE: return L"Read/write";
    case PAGE_WRITECOPY: return L"Write copy";
    case PAGE_EXECUTE: return L"Execute";
    case PAGE_EXECUTE_READ: return L"Execute/read";
    case PAGE_EXECUTE_READWRITE: return L"Execute/read/write";
    case PAGE_EXECUTE_WRITECOPY: return L"Execute/write copy";
    default: return L"Other";
    }
}

const wchar_t* typeName(DWORD type) {
    switch (type) {
    case MEM_IMAGE: return L"Image";
    case MEM_MAPPED: return L"Mapped";
    case MEM_PRIVATE: return L"Private";
    default: return L"";
    }
}

bool protectIsReadable(DWORD protect) {
    if (protect & PAGE_GUARD) {
        return false;
    }
    switch (protect & 0xFF) {
    case PAGE_READONLY:
    case PAGE_READWRITE:
    case PAGE_WRITECOPY:
    case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_READWRITE:
    case PAGE_EXECUTE_WRITECOPY:
        return true;
    default:
        return false;
    }
}

bool copyLocalBytes(const void* src, void* dst, std::size_t size) {
    __try {
        std::memcpy(dst, src, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void formatByteSize(std::size_t size, wchar_t* out, std::size_t outChars) {
    if (size >= 1024ull * 1024ull) {
        swprintf_s(out, outChars, L"%.1f MB", static_cast<double>(size) / (1024.0 * 1024.0));
    } else if (size >= 1024ull) {
        swprintf_s(out, outChars, L"%.1f KB", static_cast<double>(size) / 1024.0);
    } else {
        swprintf_s(out, outChars, L"%llu B", static_cast<unsigned long long>(size));
    }
}

HMENU makeMenu() {
    HMENU sizes = CreatePopupMenu();
    for (int i = 0; i < kStandardSizeCount; ++i) {
        AppendMenuW(sizes, MF_STRING, kSizeMenuBase + static_cast<UINT>(i), kStandardSizes[i].label);
    }

    HMENU settings = CreatePopupMenu();
    AppendMenuW(settings, MF_POPUP, reinterpret_cast<UINT_PTR>(sizes), L"Window Size");
    AppendMenuW(settings, MF_STRING, kFullscreenCommand, L"Fullscreen");
    AppendMenuW(settings, MF_STRING, kAudioCommand, L"Audio");
    AppendMenuW(settings, MF_STRING, kAimCommand, L"Aim");
    AppendMenuW(settings, MF_STRING, kNetworkCommand, L"Network");
    AppendMenuW(settings, MF_STRING, kNameCommand, L"Player Name");
    AppendMenuW(settings, MF_STRING, kSaveSettingsCommand, L"Save Settings");
    AppendMenuW(settings, MF_STRING, kUnstuckCommand, L"Unstuck");
    AppendMenuW(settings, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(settings, MF_STRING, kMemoryViewCommand, L"Memory View");

    HMENU bar = CreateMenu();
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(settings), L"Settings");
    HMENU dev = CreatePopupMenu();
    AppendMenuW(dev, MF_STRING, kDevUnlockCommand, L"Unlock Dev");
    AppendMenuW(dev, MF_STRING, kDevMortarCommand, L"Grant Mortar Strike");
    AppendMenuW(dev, MF_STRING, kDevGasCommand, L"Grant Gas Strike");
    AppendMenuW(dev, MF_STRING, kDevFireCommand, L"Grant FireBomb");
    AppendMenuW(dev, MF_STRING, kDevThirdPersonCommand, L"Third Person");
    AppendMenuW(dev, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(dev, MF_STRING, kDevSpawnCommand, L"Spawn Player");
    AppendMenuW(dev, MF_STRING, kDevTeamBlueCommand, L"Dummy Team Blue");
    AppendMenuW(dev, MF_STRING, kDevTeamRedCommand, L"Dummy Team Red");
    CheckMenuItem(dev, kDevTeamRedCommand, MF_CHECKED);
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(dev), L"Dev");
    return bar;
}

}  // namespace

GameWindow::~GameWindow() {
    stopNetwork();
    releaseFirewallSocket();
    if (m_winsock) {
        WSACleanup();
        m_winsock = false;
    }
    releaseGpu();
    if (m_memoryFont) {
        DeleteObject(m_memoryFont);
        m_memoryFont = nullptr;
    }
}

bool GameWindow::collectLocalRegions(MemoryScope scope, std::vector<MemoryRegion>& out) {
    out.clear();
    if (scope != MemoryScope::Local) {
        return false;
    }

    std::uintptr_t address = 0;
    MEMORY_BASIC_INFORMATION info{};
    for (;;) {
        const SIZE_T queried = VirtualQuery(reinterpret_cast<void*>(address), &info, sizeof(info));
        if (queried == 0) {
            break;
        }

        if (info.State == MEM_COMMIT && info.BaseAddress != nullptr) {
            MemoryRegion region{};
            region.base = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
            region.size = info.RegionSize;
            region.protect = info.Protect;
            region.type = info.Type;

            if (info.Type == MEM_IMAGE) {
                wchar_t path[MAX_PATH] = {};
                if (GetMappedFileNameW(GetCurrentProcess(), info.BaseAddress, path, MAX_PATH) > 0) {
                    const wchar_t* slash = wcsrchr(path, L'\\');
                    const wchar_t* file = slash ? slash + 1 : path;
                    wcsncpy_s(region.image, file, _TRUNCATE);
                }
            }
            out.push_back(region);
        }

        const std::uintptr_t next = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (next <= address) {
            break;
        }
        address = next;
    }
    return true;
}

bool GameWindow::create(HINSTANCE instance) {
    m_instance = instance;
    loadSettings();
    assignPlayerId();
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    m_qpcFreq = frequency.QuadPart;
    m_qpcLast = 0;

    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);

    WNDCLASSEXW gameClass{};
    gameClass.cbSize = sizeof(gameClass);
    gameClass.style = CS_HREDRAW | CS_VREDRAW;
    gameClass.lpfnWndProc = &GameWindow::wndProc;
    gameClass.hInstance = instance;
    gameClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    gameClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    gameClass.lpszClassName = kGameClass;
    if (!RegisterClassExW(&gameClass)) {
        MessageBoxW(nullptr, L"Could not register the game window.", L"Game", MB_ICONERROR);
        return false;
    }
    m_classRegistered = true;

    WNDCLASSEXW memoryClass{};
    memoryClass.cbSize = sizeof(memoryClass);
    memoryClass.lpfnWndProc = &GameWindow::memoryProc;
    memoryClass.hInstance = instance;
    memoryClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    memoryClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    memoryClass.lpszClassName = kMemoryClass;
    if (!RegisterClassExW(&memoryClass)) {
        MessageBoxW(nullptr, L"Could not register the memory view.", L"Game", MB_ICONERROR);
        return false;
    }
    m_memoryClassRegistered = true;

    m_windowedStyle = WS_OVERLAPPEDWINDOW;
    m_fullscreen = true;
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const int outerW = monitor.rcMonitor.right - monitor.rcMonitor.left;
    const int outerH = monitor.rcMonitor.bottom - monitor.rcMonitor.top;

    m_hwnd = CreateWindowExW(
        0,
        kGameClass,
        L"Counter Nigger 3",
        WS_POPUP | WS_VISIBLE,
        monitor.rcMonitor.left,
        monitor.rcMonitor.top,
        outerW,
        outerH,
        nullptr,
        nullptr,
        instance,
        this);

    startNetwork();
    m_screen = GameScreen::Menu;
    return m_hwnd != nullptr;
}

int GameWindow::run(int showCommand) {
    ShowWindow(m_hwnd, showCommand);
    UpdateWindow(m_hwnd);
    requestFirewallAccess();
    m_fullscreen = false;
    setFullscreen(true);
    SetMenu(m_hwnd, nullptr);
    syncMenuCursor();
    m_updateChecking = true;
    m_updateLocked = true;
    wcscpy_s(m_updateStatus, L"Checking GitHub for file updates...");
    render();
    checkRepoFiles();
    checkLocalSizeLog();

    MSG msg{};
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                return static_cast<int>(msg.wParam);
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        render();
    }
}

LRESULT CALLBACK GameWindow::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handle(hwnd, msg, wp, lp);
}

LRESULT CALLBACK GameWindow::memoryProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_memoryHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleMemory(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        if (!initDevice()) {
            return -1;
        }
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            resize(LOWORD(lp), HIWORD(lp));
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && menuCursorWanted()) {
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            setCursorHidden(false);
            return TRUE;
        }
        break;
    case WM_ENTERMENULOOP:
        m_menuLoop = true;
        syncMenuCursor();
        return 0;
    case WM_EXITMENULOOP:
        m_menuLoop = false;
        syncMenuCursor();
        return 0;
    case WM_COMMAND: {
        const UINT id = LOWORD(wp);
        if (id >= kSizeMenuBase && id < kSizeMenuBase + static_cast<UINT>(kStandardSizeCount)) {
            const WindowSize& size = kStandardSizes[id - kSizeMenuBase];
            applyClientSize(size.width, size.height);
            return 0;
        }
        if (id == kMemoryViewCommand) {
            openMemoryView();
            return 0;
        }
        if (id == kFullscreenCommand) {
            setFullscreen(!m_fullscreen);
            return 0;
        }
        if (id == kAudioCommand) {
            openAudioView();
            return 0;
        }
        if (id == kAimCommand) {
            openAimView();
            return 0;
        }
        if (id == kNetworkCommand) {
            openNetworkView();
            return 0;
        }
        if (id == kNameCommand) {
            openNameView();
            return 0;
        }
        if (id == kSaveSettingsCommand) {
            saveSettings();
            return 0;
        }
        if (id == kDevUnlockCommand || id == kDevMortarCommand || id == kDevGasCommand || id == kDevFireCommand || id == kDevThirdPersonCommand
            || id == kDevSpawnCommand || id == kDevTeamBlueCommand || id == kDevTeamRedCommand) {
            if (!requireDev(id)) {
                return 0;
            }
            runDevCommand(id);
            return 0;
        }
        if (id == kUnstuckCommand) {
            tryUnstuck();
            return 0;
        }
        break;
    }
    case WM_LBUTTONDOWN:
        if (m_updateChecking) {
            return 0;
        }
        if (m_updateLocked && !m_updateBypass && !m_devUnlocked) {
            openUpdateLock();
            return 0;
        }
        if (frontEndOpen()) {
            clickFrontEnd(static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)));
            return 0;
        }
        if (m_loadoutOpen) {
            clickLoadout(static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)));
            return 0;
        }
        if (matchFrozen()) {
            return 0;
        }
        if (m_mortarAiming) {
            fireMortar();
            return 0;
        }
        if (m_gasAiming) {
            fireGas();
            return 0;
        }
        if (m_fireAiming) {
            fireFireBomb();
            return 0;
        }
        if (m_dead) {
            clickDeathScreen(static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)));
            return 0;
        }
        m_useHeld = true;
        useSelected();
        return 0;
    case WM_LBUTTONUP:
        m_useHeld = false;
        return 0;
    case WM_RBUTTONDOWN:
        if (frontEndOpen() || m_loadoutOpen || m_inventoryOpen) {
            return 0;
        }
        m_looking = true;
        m_aiming = m_hotbarId[m_hotbar] == 1 && !m_dead;
        SetCapture(hwnd);
        GetCursorPos(&m_lookCursor);
        setCursorHidden(true);
        return 0;
    case WM_RBUTTONUP:
        if (m_looking) {
            m_looking = false;
            m_aiming = false;
            ReleaseCapture();
            syncMenuCursor();
        }
        return 0;
    case WM_MOUSEMOVE:
        if (m_loadoutOpen || m_inventoryOpen) {
            m_loadoutMouseX = static_cast<short>(LOWORD(lp));
            m_loadoutMouseY = static_cast<short>(HIWORD(lp));
            return 0;
        }
        if ((m_looking || m_mouseLocked) && !windowsKeyHeld() && !m_winKeyMouseFree) {
            POINT cursor{};
            GetCursorPos(&cursor);
            const float dx = static_cast<float>(cursor.x - m_lookCursor.x);
            const float dy = static_cast<float>(cursor.y - m_lookCursor.y);
            const int aimSlider = m_aiming ? m_aimScoped : m_aimRegular;
            const float look = (m_aiming ? 0.0016f : 0.0028f) * (static_cast<float>(aimSlider) / 50.0f);
            m_yaw += dx * look;
            m_pitch -= dy * look;
            if (m_pitch > 1.15f) {
                m_pitch = 1.15f;
            }
            if (m_pitch < -0.85f) {
                m_pitch = -0.85f;
            }
            SetCursorPos(m_lookCursor.x, m_lookCursor.y);
        }
        return 0;
    case WM_SETFOCUS:
        if (m_mouseLocked && !windowsKeyHeld()) {
            setMouseLock(true);
        }
        return 0;
    case WM_KILLFOCUS:
        if (m_looking) {
            m_looking = false;
            ReleaseCapture();
        }
        ClipCursor(nullptr);
        setCursorHidden(false);
        m_looking = false;
        m_aiming = false;
        break;
    case WM_DESTROY:
        setMouseLock(false);
        releaseGpu();
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleMemory(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        m_memoryFont = CreateFontW(
            -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

        m_memoryLabel = CreateWindowExW(
            0, L"STATIC", L"Scope: Local — this process only",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kScopeLabelId)),
            m_instance, nullptr);

        CreateWindowExW(
            0, L"BUTTON", L"Refresh",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kRefreshButtonId)),
            m_instance, nullptr);

        m_memoryList = CreateWindowExW(
            WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kRegionListId)),
            m_instance, nullptr);
        ListView_SetExtendedListViewStyle(m_memoryList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

        const wchar_t* headers[] = {L"Address", L"Size", L"Protect", L"Type", L"Image"};
        const int widths[] = {150, 90, 150, 80, 220};
        for (int i = 0; i < 5; ++i) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(headers[i]);
            column.cx = widths[i];
            column.iSubItem = i;
            ListView_InsertColumn(m_memoryList, i, &column);
        }

        m_memoryHex = CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kHexPreviewId)),
            m_instance, nullptr);
        SendMessageW(m_memoryHex, WM_SETFONT, reinterpret_cast<WPARAM>(m_memoryFont), TRUE);
        refreshMemoryView();
        return 0;
    }
    case WM_SIZE: {
        RECT client{};
        GetClientRect(hwnd, &client);
        const int width = client.right;
        const int height = client.bottom;
        constexpr int pad = 8;
        constexpr int labelH = 22;
        constexpr int buttonW = 88;
        constexpr int hexH = 150;
        MoveWindow(m_memoryLabel, pad, pad, width - buttonW - pad * 3, labelH, TRUE);
        HWND refresh = GetDlgItem(hwnd, kRefreshButtonId);
        MoveWindow(refresh, width - buttonW - pad, pad - 2, buttonW, 24, TRUE);
        const int listTop = pad + labelH + 8;
        int listH = height - listTop - hexH - pad * 2;
        if (listH < 40) {
            listH = 40;
        }
        MoveWindow(m_memoryList, pad, listTop, width - pad * 2, listH, TRUE);
        MoveWindow(m_memoryHex, pad, listTop + listH + pad, width - pad * 2, hexH, TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == kRefreshButtonId) {
            refreshMemoryView();
            return 0;
        }
        break;
    case WM_NOTIFY: {
        auto* header = reinterpret_cast<NMHDR*>(lp);
        if (header->idFrom == kRegionListId && header->code == LVN_ITEMCHANGED) {
            auto* changed = reinterpret_cast<NMLISTVIEW*>(lp);
            if ((changed->uNewState & LVIS_SELECTED) && changed->iItem >= 0) {
                showRegionPreview(changed->iItem);
            }
        }
        break;
    }
    case WM_DESTROY:
        m_memoryHwnd = nullptr;
        syncMenuCursor();
        m_memoryList = nullptr;
        m_memoryHex = nullptr;
        m_memoryLabel = nullptr;
        if (m_memoryFont) {
            DeleteObject(m_memoryFont);
            m_memoryFont = nullptr;
        }
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool GameWindow::initDevice() {
    HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&m_factory));
    if (FAILED(hr)) {
        MessageBoxW(m_hwnd, L"Could not create DXGI.", L"Game", MB_ICONERROR);
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIAdapter1> ranked[3][8];
    int counts[3] = {};

    for (UINT index = 0;; ++index) {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        if (m_factory->EnumAdapters1(index, &adapter) == DXGI_ERROR_NOT_FOUND) {
            break;
        }
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
            continue;
        }
        const int rank = rankForVendor(desc.VendorId);
        if (counts[rank] < 8) {
            ranked[rank][counts[rank]++] = adapter;
        }
    }

    const D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0,
    };

    bool created = false;
    for (int rank = 0; rank < 3 && !created; ++rank) {
        for (int i = 0; i < counts[rank]; ++i) {
            D3D_FEATURE_LEVEL feature = D3D_FEATURE_LEVEL_11_0;
            hr = D3D11CreateDevice(
                ranked[rank][i].Get(),
                D3D_DRIVER_TYPE_UNKNOWN,
                nullptr,
                D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                levels,
                ARRAYSIZE(levels),
                D3D11_SDK_VERSION,
                &m_device,
                &feature,
                &m_context);
            if (FAILED(hr)) {
                continue;
            }

            DXGI_ADAPTER_DESC1 desc{};
            ranked[rank][i]->GetDesc1(&desc);
            wcsncpy_s(m_gpu.name, desc.Description, _TRUNCATE);
            m_gpu.vendorId = desc.VendorId;
            m_gpu.isAmd = desc.VendorId == kAmdVendor;
            m_gpu.isIntel = desc.VendorId == kIntelVendor;
            created = true;
            break;
        }
    }

    if (!created) {
        MessageBoxW(m_hwnd, L"No Direct3D 11 device could be created.", L"Game", MB_ICONERROR);
        return false;
    }

    RECT client{};
    GetClientRect(m_hwnd, &client);
    m_clientW = client.right - client.left;
    m_clientH = client.bottom - client.top;
    if (m_clientW <= 0 || m_clientH <= 0) {
        m_clientW = kStandardSizes[kDefaultSizeIndex].width;
        m_clientH = kStandardSizes[kDefaultSizeIndex].height;
    }

    if (!createSwapChain(m_clientW, m_clientH) || !createRenderTarget() || !createUiText() || !createShaders() || !createScene()) {
        releaseGpu();
        return false;
    }

    wchar_t title[192];
    const wchar_t* vendor = m_gpu.isAmd ? L"AMD" : (m_gpu.isIntel ? L"Intel" : L"GPU");
    swprintf_s(title, L"Counter Nigger 3 — %s (%s)", vendor, m_gpu.name);
    SetWindowTextW(m_hwnd, title);
    m_factory->MakeWindowAssociation(m_hwnd, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

bool GameWindow::createSwapChain(int width, int height) {
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(width);
    desc.Height = static_cast<UINT>(height);
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap1;
    HRESULT hr = m_factory->CreateSwapChainForHwnd(
        m_device.Get(), m_hwnd, &desc, nullptr, nullptr, &swap1);
    m_swapFlags = desc.Flags;
    if (FAILED(hr)) {
        desc.Flags = 0;
        m_swapFlags = 0;
        desc.BufferCount = 1;
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        hr = m_factory->CreateSwapChainForHwnd(
            m_device.Get(), m_hwnd, &desc, nullptr, nullptr, &swap1);
    }
    if (FAILED(hr)) {
        MessageBoxW(m_hwnd, L"Could not create the swap chain.", L"Game", MB_ICONERROR);
        return false;
    }
    hr = swap1.As(&m_swap);
    if (FAILED(hr)) {
        return false;
    }
    if (m_swapFlags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) {
        m_swap->SetMaximumFrameLatency(1);
        m_frameWait = m_swap->GetFrameLatencyWaitableObject();
    }
    m_factory->MakeWindowAssociation(m_hwnd, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

bool GameWindow::createRenderTarget() {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back;
    HRESULT hr = m_swap->GetBuffer(0, IID_PPV_ARGS(&back));
    if (FAILED(hr)) {
        return false;
    }
    hr = m_device->CreateRenderTargetView(back.Get(), nullptr, &m_target);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_TEXTURE2D_DESC depthDesc{};
    depthDesc.Width = static_cast<UINT>(m_clientW);
    depthDesc.Height = static_cast<UINT>(m_clientH);
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    hr = m_device->CreateTexture2D(&depthDesc, nullptr, &m_depth);
    if (FAILED(hr)) {
        return false;
    }
    hr = m_device->CreateDepthStencilView(m_depth.Get(), nullptr, &m_depthView);
    if (FAILED(hr)) {
        return false;
    }
    return createEffectTargets();
}

bool GameWindow::createShaders() {
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> psBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errors;

    HRESULT hr = D3DCompile(
        kShaderSource, sizeof(kShaderSource) - 1, nullptr, nullptr, nullptr,
        "VSMain", "vs_5_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &vsBlob, &errors);
    if (FAILED(hr)) {
        const char* text = errors ? static_cast<const char*>(errors->GetBufferPointer()) : "Vertex shader failed to compile.";
        MessageBoxA(m_hwnd, text, "Game", MB_ICONERROR);
        return false;
    }
    errors.Reset();
    hr = D3DCompile(
        kShaderSource, sizeof(kShaderSource) - 1, nullptr, nullptr, nullptr,
        "PSMain", "ps_5_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &psBlob, &errors);
    if (FAILED(hr)) {
        const char* text = errors ? static_cast<const char*>(errors->GetBufferPointer()) : "Pixel shader failed to compile.";
        MessageBoxA(m_hwnd, text, "Game", MB_ICONERROR);
        return false;
    }

    hr = m_device->CreateVertexShader(
        vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vertexShader);
    if (FAILED(hr)) {
        return false;
    }
    hr = m_device->CreatePixelShader(
        psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_pixelShader);
    if (FAILED(hr)) {
        return false;
    }

    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    hr = m_device->CreateInputLayout(
        layout, ARRAYSIZE(layout), vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_layout);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = TRUE;
    hr = m_device->CreateRasterizerState(&raster, &m_rasterizer);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_DEPTH_STENCIL_DESC depthOn{};
    depthOn.DepthEnable = TRUE;
    depthOn.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    depthOn.DepthFunc = D3D11_COMPARISON_LESS;
    hr = m_device->CreateDepthStencilState(&depthOn, &m_depthOn);
    if (FAILED(hr)) {
        return false;
    }
    D3D11_DEPTH_STENCIL_DESC depthOff{};
    depthOff.DepthEnable = FALSE;
    depthOff.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    hr = m_device->CreateDepthStencilState(&depthOff, &m_depthOff);
    if (FAILED(hr)) {
        return false;
    }
    D3D11_DEPTH_STENCIL_DESC depthRead{};
    depthRead.DepthEnable = TRUE;
    depthRead.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depthRead.DepthFunc = D3D11_COMPARISON_LESS;
    hr = m_device->CreateDepthStencilState(&depthRead, &m_depthRead);
    if (FAILED(hr)) {
        return false;
    }
    D3D11_DEPTH_STENCIL_DESC depthOccluded{};
    depthOccluded.DepthEnable = TRUE;
    depthOccluded.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    depthOccluded.DepthFunc = D3D11_COMPARISON_GREATER;
    hr = m_device->CreateDepthStencilState(&depthOccluded, &m_depthOccluded);
    if (FAILED(hr)) {
        return false;
    }
    D3D11_BLEND_DESC blend{};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    hr = m_device->CreateBlendState(&blend, &m_blend);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_BUFFER_DESC constants{};
    constants.ByteWidth = sizeof(FrameCB);
    constants.Usage = D3D11_USAGE_DYNAMIC;
    constants.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    constants.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    return SUCCEEDED(m_device->CreateBuffer(&constants, nullptr, &m_frameCB));
}

bool GameWindow::createScene() {
    const Vertex sky[] = {
        {-1.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {-1.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {3.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    };
    m_skyCount = ARRAYSIZE(sky);
    m_skyVB = makeStaticVB(m_device.Get(), sky, m_skyCount);

    terrainSetSeed(m_worldSeed);
    D3D11_BUFFER_DESC terrainVB{};
    terrainVB.ByteWidth = sizeof(Vertex) * kTerrainVertexCapacity;
    terrainVB.Usage = D3D11_USAGE_DYNAMIC;
    terrainVB.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    terrainVB.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3D11_BUFFER_DESC terrainIB{};
    terrainIB.ByteWidth = sizeof(std::uint32_t) * kTerrainIndexCapacity;
    terrainIB.Usage = D3D11_USAGE_DYNAMIC;
    terrainIB.BindFlags = D3D11_BIND_INDEX_BUFFER;
    terrainIB.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&terrainVB, nullptr, &m_floorVB)) ||
        FAILED(m_device->CreateBuffer(&terrainIB, nullptr, &m_floorIB))) {
        MessageBoxW(m_hwnd, L"Could not create the terrain.", L"Game", MB_ICONERROR);
        return false;
    }
    uploadTerrain();

    D3D11_BUFFER_DESC sceneryDesc{};
    sceneryDesc.ByteWidth = sizeof(Vertex) * kSceneryVertexCapacity;
    sceneryDesc.Usage = D3D11_USAGE_DYNAMIC;
    sceneryDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    sceneryDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&sceneryDesc, nullptr, &m_sceneryVB)) ||
        FAILED(m_device->CreateBuffer(&sceneryDesc, nullptr, &m_leafVB))) {
        MessageBoxW(m_hwnd, L"Could not create the trees, rocks, and river.", L"Game", MB_ICONERROR);
        return false;
    }
    D3D11_BUFFER_DESC waterDesc = sceneryDesc;
    waterDesc.ByteWidth = sizeof(Vertex) * kWaterVertexCapacity;
    if (FAILED(m_device->CreateBuffer(&waterDesc, nullptr, &m_waterVB))) {
        MessageBoxW(m_hwnd, L"Could not create the river water.", L"Game", MB_ICONERROR);
        return false;
    }
    uploadScenery();
    placeAtTeamSpawn();

    m_hotbarId[0] = 1;
    m_hotbarCount[0] = 1;
    m_hotbarId[1] = 2;
    m_hotbarCount[1] = 3;
    m_hotbarId[2] = 0;
    m_hotbarCount[2] = 0;
    m_hotbarId[3] = 0;
    m_hotbarCount[3] = 0;
    m_hotbarId[4] = 5;
    m_hotbarCount[4] = 4;
    m_bagId[0] = 0;
    m_bagCount[0] = 0;
    loadWeapons();
    loadPlayerModels();
    refillMagazines();

    constexpr float axis = 20.0f;
    const TerrainSupport origin = terrainSupport(0.0f, 0.0f);
    const float originY = (origin.hit ? origin.height : 0.0f) + 0.05f;
    const TerrainSupport axisNX = terrainSupport(-axis, 0.0f);
    const TerrainSupport axisPX = terrainSupport(axis, 0.0f);
    const TerrainSupport axisNZ = terrainSupport(0.0f, -axis);
    const TerrainSupport axisPZ = terrainSupport(0.0f, axis);
    const Vertex axes[] = {
        {-axis, (axisNX.hit ? axisNX.height : 0.0f) + 0.05f, 0.0f, 0.90f, 0.16f, 0.14f},
        {axis, (axisPX.hit ? axisPX.height : 0.0f) + 0.05f, 0.0f, 0.90f, 0.16f, 0.14f},
        {0.0f, originY, 0.0f, 0.20f, 0.85f, 0.25f},
        {0.0f, originY + axis, 0.0f, 0.20f, 0.85f, 0.25f},
        {0.0f, (axisNZ.hit ? axisNZ.height : 0.0f) + 0.05f, -axis, 0.18f, 0.40f, 0.95f},
        {0.0f, (axisPZ.hit ? axisPZ.height : 0.0f) + 0.05f, axis, 0.18f, 0.40f, 0.95f},
    };
    m_axisCount = ARRAYSIZE(axes);
    m_axisVB = makeStaticVB(m_device.Get(), axes, m_axisCount);

    D3D11_BUFFER_DESC playerDesc{};
    playerDesc.ByteWidth = sizeof(Vertex) * kPlayerVertexCapacity;
    playerDesc.Usage = D3D11_USAGE_DYNAMIC;
    playerDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    playerDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    HRESULT hr = m_device->CreateBuffer(&playerDesc, nullptr, &m_playerVB);
    D3D11_BUFFER_DESC grenadeDesc = playerDesc;
    grenadeDesc.ByteWidth = sizeof(Vertex) * 1024;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&grenadeDesc, nullptr, &m_grenadeVB);
    D3D11_BUFFER_DESC blastDesc = playerDesc;
    blastDesc.ByteWidth = sizeof(Vertex) * kBlastVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&blastDesc, nullptr, &m_blastVB);
    D3D11_BUFFER_DESC hudDesc = playerDesc;
    hudDesc.ByteWidth = sizeof(Vertex) * kHudVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&hudDesc, nullptr, &m_hudVB);
    D3D11_BUFFER_DESC weaponDesc = playerDesc;
    weaponDesc.ByteWidth = sizeof(Vertex) * kWeaponVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&weaponDesc, nullptr, &m_weaponVB);
    D3D11_BUFFER_DESC blockDesc = playerDesc;
    blockDesc.ByteWidth = sizeof(Vertex) * kBlockVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&blockDesc, nullptr, &m_blockVB);
    D3D11_BUFFER_DESC outlineDesc = playerDesc;
    outlineDesc.ByteWidth = sizeof(Vertex) * kOutlineVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&outlineDesc, nullptr, &m_outlineVB);
    D3D11_BUFFER_DESC gasDesc = playerDesc;
    gasDesc.ByteWidth = sizeof(Vertex) * kGasVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&gasDesc, nullptr, &m_gasVB);
    D3D11_BUFFER_DESC rainDesc = playerDesc;
    rainDesc.ByteWidth = sizeof(Vertex) * kRainCount * 6;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&rainDesc, nullptr, &m_rainVB);
    if (FAILED(hr) || !m_skyVB || !m_floorVB || !m_floorIB || !m_axisVB || !m_hudVB || !m_blockVB || !m_outlineVB || !m_weaponVB || !m_sceneryVB || !m_leafVB || !m_waterVB || !m_gasVB || !m_rainVB) {
        MessageBoxW(m_hwnd, L"Could not create the scene geometry.", L"Game", MB_ICONERROR);
        return false;
    }
    return createShadowResources();
}

bool GameWindow::createShadowResources() {
    D3D11_TEXTURE2D_DESC heightDesc{};
    heightDesc.Width = kTerrainVerts;
    heightDesc.Height = kTerrainVerts;
    heightDesc.MipLevels = 1;
    heightDesc.ArraySize = 1;
    heightDesc.Format = DXGI_FORMAT_R32_FLOAT;
    heightDesc.SampleDesc.Count = 1;
    heightDesc.Usage = D3D11_USAGE_DYNAMIC;
    heightDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    heightDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateTexture2D(&heightDesc, nullptr, &m_heightTex)) ||
        FAILED(m_device->CreateShaderResourceView(m_heightTex.Get(), nullptr, &m_heightSRV))) {
        return false;
    }
    D3D11_TEXTURE3D_DESC buildDesc{};
    buildDesc.Width = kBuildOccNX;
    buildDesc.Height = kBuildOccNZ;
    buildDesc.Depth = kBuildOccNY;
    buildDesc.MipLevels = 1;
    buildDesc.Format = DXGI_FORMAT_R8_UNORM;
    buildDesc.Usage = D3D11_USAGE_DYNAMIC;
    buildDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    buildDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    for (int i = 0; i < 2; ++i) {
        if (FAILED(m_device->CreateTexture3D(&buildDesc, nullptr, &m_buildTex[i])) ||
            FAILED(m_device->CreateShaderResourceView(m_buildTex[i].Get(), nullptr, &m_buildSRV[i]))) {
            return false;
        }
    }
    D3D11_BUFFER_DESC boxDesc{};
    boxDesc.ByteWidth = sizeof(float) * 8 * kShadowBoxMax;
    boxDesc.Usage = D3D11_USAGE_DYNAMIC;
    boxDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    boxDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    boxDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    boxDesc.StructureByteStride = sizeof(float) * 4;
    if (FAILED(m_device->CreateBuffer(&boxDesc, nullptr, &m_shadowBoxVB))) {
        return false;
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC boxSRV{};
    boxSRV.Format = DXGI_FORMAT_UNKNOWN;
    boxSRV.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    boxSRV.Buffer.NumElements = kShadowBoxMax * 2;
    if (FAILED(m_device->CreateShaderResourceView(m_shadowBoxVB.Get(), &boxSRV, &m_shadowBoxSRV))) {
        return false;
    }
    D3D11_SAMPLER_DESC samp{};
    samp.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samp.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&samp, &m_shadowSamp))) {
        return false;
    }
    D3D11_SAMPLER_DESC linear{};
    linear.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    linear.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    linear.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    linear.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    linear.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&linear, &m_linearSamp))) {
        return false;
    }
    D3D11_TEXTURE2D_DESC maskDesc{};
    maskDesc.Width = kTerrainVerts;
    maskDesc.Height = kTerrainVerts;
    maskDesc.MipLevels = 1;
    maskDesc.ArraySize = 1;
    maskDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    maskDesc.SampleDesc.Count = 1;
    maskDesc.Usage = D3D11_USAGE_DYNAMIC;
    maskDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    maskDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateTexture2D(&maskDesc, nullptr, &m_pbrMaskTex)) ||
        FAILED(m_device->CreateShaderResourceView(m_pbrMaskTex.Get(), nullptr, &m_pbrMaskSRV))) {
        return false;
    }
    uploadShadows();
    uploadPbrMask();
    return true;
}

bool GameWindow::createEffectTargets() {
    releaseEffectTargets();
    if (!m_device || m_clientW <= 0 || m_clientH <= 0) {
        return false;
    }
    D3D11_TEXTURE2D_DESC sceneDesc{};
    sceneDesc.Width = static_cast<UINT>(m_clientW);
    sceneDesc.Height = static_cast<UINT>(m_clientH);
    sceneDesc.MipLevels = 1;
    sceneDesc.ArraySize = 1;
    sceneDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sceneDesc.SampleDesc.Count = 1;
    sceneDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_device->CreateTexture2D(&sceneDesc, nullptr, &m_sceneTex)) ||
        FAILED(m_device->CreateRenderTargetView(m_sceneTex.Get(), nullptr, &m_sceneRTV)) ||
        FAILED(m_device->CreateShaderResourceView(m_sceneTex.Get(), nullptr, &m_sceneSRV))) {
        return false;
    }
    const UINT reflectW = static_cast<UINT>(m_clientW > 2 ? m_clientW / 2 : 1);
    const UINT reflectH = static_cast<UINT>(m_clientH > 2 ? m_clientH / 2 : 1);
    D3D11_TEXTURE2D_DESC reflectDesc = sceneDesc;
    reflectDesc.Width = reflectW;
    reflectDesc.Height = reflectH;
    if (FAILED(m_device->CreateTexture2D(&reflectDesc, nullptr, &m_reflectTex)) ||
        FAILED(m_device->CreateRenderTargetView(m_reflectTex.Get(), nullptr, &m_reflectRTV)) ||
        FAILED(m_device->CreateShaderResourceView(m_reflectTex.Get(), nullptr, &m_reflectSRV))) {
        return false;
    }
    D3D11_TEXTURE2D_DESC depthDesc{};
    depthDesc.Width = reflectW;
    depthDesc.Height = reflectH;
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (FAILED(m_device->CreateTexture2D(&depthDesc, nullptr, &m_reflectDepth)) ||
        FAILED(m_device->CreateDepthStencilView(m_reflectDepth.Get(), nullptr, &m_reflectDSV))) {
        return false;
    }
    return true;
}

void GameWindow::releaseEffectTargets() {
    m_sceneSRV.Reset();
    m_sceneRTV.Reset();
    m_sceneTex.Reset();
    m_reflectSRV.Reset();
    m_reflectRTV.Reset();
    m_reflectTex.Reset();
    m_reflectDSV.Reset();
    m_reflectDepth.Reset();
}

void GameWindow::uploadPbrMask() {
    if (!m_context || !m_pbrMaskTex) {
        return;
    }
    unsigned char mask[kTerrainVerts * kTerrainVerts * 4];
    terrainFillPbrMask(mask);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_pbrMaskTex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        for (int z = 0; z < kTerrainVerts; ++z) {
            std::memcpy(
                static_cast<unsigned char*>(mapped.pData) + mapped.RowPitch * z,
                mask + z * kTerrainVerts * 4,
                static_cast<size_t>(kTerrainVerts * 4));
        }
        m_context->Unmap(m_pbrMaskTex.Get(), 0);
    }
}

void GameWindow::uploadShadows() {
    if (!m_context || !m_heightTex) {
        return;
    }
    ID3D11ShaderResourceView* none[7] = {};
    m_context->PSSetShaderResources(0, 7, none);
    float heights[kTerrainVerts * kTerrainVerts];
    terrainFillHeights(heights);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_heightTex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        for (int z = 0; z < kTerrainVerts; ++z) {
            std::memcpy(static_cast<unsigned char*>(mapped.pData) + mapped.RowPitch * z, heights + z * kTerrainVerts, sizeof(float) * kTerrainVerts);
        }
        m_context->Unmap(m_heightTex.Get(), 0);
    }
    unsigned char occ[kBuildOccNX * kBuildOccNY * kBuildOccNZ];
    for (int b = 0; b < 2; ++b) {
        sceneryFillBuildOcc(b, occ);
        if (SUCCEEDED(m_context->Map(m_buildTex[b].Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            for (int y = 0; y < kBuildOccNY; ++y) {
                for (int z = 0; z < kBuildOccNZ; ++z) {
                    unsigned char* row = static_cast<unsigned char*>(mapped.pData) + mapped.DepthPitch * y + mapped.RowPitch * z;
                    std::memcpy(row, occ + (y * kBuildOccNZ + z) * kBuildOccNX, kBuildOccNX);
                }
            }
            m_context->Unmap(m_buildTex[b].Get(), 0);
        }
    }
    float boxes[kShadowBoxMax * 6];
    m_shadowBoxCount = sceneryFillShadowBoxes(boxes, kShadowBoxMax);
    if (SUCCEEDED(m_context->Map(m_shadowBoxVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        float* dst = static_cast<float*>(mapped.pData);
        for (int i = 0; i < m_shadowBoxCount; ++i) {
            dst[i * 8 + 0] = boxes[i * 6 + 0];
            dst[i * 8 + 1] = boxes[i * 6 + 1];
            dst[i * 8 + 2] = boxes[i * 6 + 2];
            dst[i * 8 + 3] = 0.0f;
            dst[i * 8 + 4] = boxes[i * 6 + 3];
            dst[i * 8 + 5] = boxes[i * 6 + 4];
            dst[i * 8 + 6] = boxes[i * 6 + 5];
            dst[i * 8 + 7] = 0.0f;
        }
        m_context->Unmap(m_shadowBoxVB.Get(), 0);
    }
    uploadPbrMask();
}

void GameWindow::releaseGpu() {
    if (m_context) {
        m_context->ClearState();
        m_context->Flush();
    }
    m_target.Reset();
    m_depthView.Reset();
    m_depth.Reset();
    m_depthOn.Reset();
    m_depthOff.Reset();
    m_depthRead.Reset();
    m_depthOccluded.Reset();
    m_blend.Reset();
    m_layout.Reset();
    m_rasterizer.Reset();
    m_pixelShader.Reset();
    m_vertexShader.Reset();
    m_frameCB.Reset();
    m_skyVB.Reset();
    m_floorVB.Reset();
    m_floorIB.Reset();
    m_axisVB.Reset();
    m_playerVB.Reset();
    m_grenadeVB.Reset();
    m_blastVB.Reset();
    m_hudVB.Reset();
    m_weaponVB.Reset();
    m_blockVB.Reset();
    m_outlineVB.Reset();
    m_sceneryVB.Reset();
    m_leafVB.Reset();
    m_waterVB.Reset();
    m_gasVB.Reset();
    m_rainVB.Reset();
    releaseEffectTargets();
    m_pbrMaskSRV.Reset();
    m_pbrMaskTex.Reset();
    m_linearSamp.Reset();
    m_heightSRV.Reset();
    m_heightTex.Reset();
    m_buildSRV[0].Reset();
    m_buildSRV[1].Reset();
    m_buildTex[0].Reset();
    m_buildTex[1].Reset();
    m_shadowBoxSRV.Reset();
    m_shadowBoxVB.Reset();
    m_shadowSamp.Reset();
    releaseUiText();
    m_uiBrush.Reset();
    m_d2dTarget.Reset();
    m_d2dDevice.Reset();
    m_menuFormat.Reset();
    m_titleFormat.Reset();
    m_writeFactory.Reset();
    m_d2dFactory.Reset();
    stopSound(L"walk");
    stopSound(L"land");
    stopSound(L"boom");
    stopAutoFire();
    dropRemotes();
    m_swap.Reset();
    m_context.Reset();
    m_device.Reset();
    m_factory.Reset();
}

void GameWindow::resize(int width, int height) {
    if (!m_swap || width <= 0 || height <= 0) {
        return;
    }
    m_clientW = width;
    m_clientH = height;
    if (!m_fullscreen) {
        m_windowedW = width;
        m_windowedH = height;
    }

    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    releaseUiText();
    m_target.Reset();
    m_depthView.Reset();
    m_depth.Reset();
    const HRESULT hr = m_swap->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN, m_swapFlags);
    if (SUCCEEDED(hr)) {
        createRenderTarget();
        createUiText();
    }
    syncSizeMenu();
    if (m_mouseLocked && GetForegroundWindow() == m_hwnd && !windowsKeyHeld()) {
        setMouseLock(true);
    }
}

float GameWindow::playerHeight() const {
    return m_crouching ? kCrouchHeight : kPlayerHeight;
}

void GameWindow::updatePlayer(float dt) {
    const bool focused = GetForegroundWindow() == m_hwnd;
    if (m_screen != GameScreen::Playing) {
        return;
    }
    if (m_dead) {
        updateDeath(dt, focused);
        return;
    }
    if (matchFrozen()) {
        m_moveBlend = 0.0f;
        updateRevive(dt, false);
        updateKillFeed(dt);
        m_leaderboardOpen = focused && keyDown(VK_TAB);
        return;
    }
    if (m_legSlow > 0.0f) {
        m_legSlow -= dt;
        if (m_legSlow < 0.0f) {
            m_legSlow = 0.0f;
        }
    }
    if (m_zombieSlow > 0.0f) {
        m_zombieSlow -= dt;
        if (m_zombieSlow < 0.0f) {
            m_zombieSlow = 0.0f;
        }
    }
    if (m_hitMarker > 0.0f) {
        m_hitMarker -= dt;
        if (m_hitMarker < 0.0f) {
            m_hitMarker = 0.0f;
        }
    }
    const bool lockChord = focused && keyDown(VK_SHIFT) && keyDown('M');
    if (lockChord && !m_lockChordHeld) {
        setMouseLock(!m_mouseLocked);
    }
    m_lockChordHeld = lockChord;

    const bool w = focused && keyDown('W');
    const bool a = focused && keyDown('A');
    const bool s = focused && keyDown('S');
    const bool d = focused && keyDown('D');
    const bool jump = focused && keyDown(VK_SPACE);
    m_crouching = focused && keyDown(VK_CONTROL);

    const float forwardInput = (w ? 1.0f : 0.0f) - (s ? 1.0f : 0.0f);
    const float strafeInput = (d ? 1.0f : 0.0f) - (a ? 1.0f : 0.0f);

    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    const float flatX = yawSin;
    const float flatZ = yawCos;
    const float rightX = yawCos;
    const float rightZ = -yawSin;

    const bool moving = forwardInput != 0.0f || strafeInput != 0.0f;
    m_moveBlend = moving ? 1.0f : 0.0f;
    m_sprinting = false;
    const float stillDx = m_playerX - m_stillX;
    const float stillDy = m_playerY - m_stillY;
    const float stillDz = m_playerZ - m_stillZ;
    if (moving || jump || stillDx * stillDx + stillDy * stillDy + stillDz * stillDz > 0.0025f) {
        m_stillTime = 0.0f;
        m_stillX = m_playerX;
        m_stillY = m_playerY;
        m_stillZ = m_playerZ;
    } else {
        m_stillTime += dt;
    }
    if (m_unstuckWarn > 0.0f) {
        m_unstuckWarn -= dt;
        if (m_unstuckWarn < 0.0f) {
            m_unstuckWarn = 0.0f;
        }
    }
    if (moveBlocked(m_playerX, m_playerZ)) {
        const float nudges[] = {0.12f, 0.24f, 0.40f, 0.60f};
        bool freed = false;
        for (float radius : nudges) {
            for (int dir = 0; dir < 8 && !freed; ++dir) {
                const float angle = static_cast<float>(dir) * 0.7853982f;
                const float tryX = m_playerX + std::cos(angle) * radius;
                const float tryZ = m_playerZ + std::sin(angle) * radius;
                if (!moveBlocked(tryX, tryZ)) {
                    m_playerX = tryX;
                    m_playerZ = tryZ;
                    freed = true;
                }
            }
            if (freed) {
                break;
            }
        }
    }
    if (moving) {
        float speed = kWalkSpeed;
        if (w && (a || s || d)) {
            speed *= 0.75f;
        }
        if (!m_crouching && focused && keyDown(VK_SHIFT) && !keyDown('M')) {
            speed += kSprintBonus;
            m_sprinting = true;
        }
        if (m_legSlow > 0.0f) {
            speed *= 0.42f;
        }
        if (m_zombieSlow > 0.0f) {
            speed *= kZombieSlowScale;
        }
        float moveX = flatX * forwardInput + rightX * strafeInput;
        float moveZ = flatZ * forwardInput + rightZ * strafeInput;
        const float length = std::sqrt(moveX * moveX + moveZ * moveZ);
        if (length > 0.0f) {
            const float scale = speed * dt / length;
            const float stepX = moveX * scale;
            const float stepZ = moveZ * scale;
            const int substeps = 4;
            const float subX = stepX / static_cast<float>(substeps);
            const float subZ = stepZ / static_cast<float>(substeps);
            for (int sub = 0; sub < substeps; ++sub) {
                const float nextX = m_playerX + subX;
                const float nextZ = m_playerZ + subZ;
                if (!moveBlocked(nextX, nextZ)) {
                    m_playerX = nextX;
                    m_playerZ = nextZ;
                    continue;
                }
                const bool preferX = std::fabs(subX) >= std::fabs(subZ);
                const float firstX = preferX ? m_playerX + subX : m_playerX;
                const float firstZ = preferX ? m_playerZ : m_playerZ + subZ;
                const float secondX = preferX ? m_playerX : m_playerX + subX;
                const float secondZ = preferX ? m_playerZ + subZ : m_playerZ;
                if (!moveBlocked(firstX, firstZ)) {
                    m_playerX = firstX;
                    m_playerZ = firstZ;
                    continue;
                }
                if (!moveBlocked(secondX, secondZ)) {
                    m_playerX = secondX;
                    m_playerZ = secondZ;
                    continue;
                }
                const float slideLen = std::sqrt(subX * subX + subZ * subZ);
                if (slideLen <= 0.0001f) {
                    break;
                }
                const float perpX = -subZ / slideLen;
                const float perpZ = subX / slideLen;
                const float leftX = m_playerX + perpX * slideLen;
                const float leftZ = m_playerZ + perpZ * slideLen;
                const float rightX = m_playerX - perpX * slideLen;
                const float rightZ = m_playerZ - perpZ * slideLen;
                const bool leftFree = !moveBlocked(leftX, leftZ);
                const bool rightFree = !moveBlocked(rightX, rightZ);
                if (leftFree && rightFree) {
                    const float leftDot = (leftX - nextX) * (leftX - nextX) + (leftZ - nextZ) * (leftZ - nextZ);
                    const float rightDot = (rightX - nextX) * (rightX - nextX) + (rightZ - nextZ) * (rightZ - nextZ);
                    if (leftDot <= rightDot) {
                        m_playerX = leftX;
                        m_playerZ = leftZ;
                    } else {
                        m_playerX = rightX;
                        m_playerZ = rightZ;
                    }
                } else if (leftFree) {
                    m_playerX = leftX;
                    m_playerZ = leftZ;
                } else if (rightFree) {
                    m_playerX = rightX;
                    m_playerZ = rightZ;
                } else {
                    break;
                }
            }
            if (m_grounded) {
                m_walkPhase += dt * speed * 2.4f;
            }
        }
    }
    updateRecoil(dt);

    const bool tab = focused && keyDown(VK_TAB);
    m_leaderboardOpen = tab;
    m_inventoryOpen = false;
    m_tabHeld = tab;
    const bool eKey = focused && keyDown('E');
    updateRevive(dt, eKey && !m_dead && !m_loadoutOpen && !matchFrozen());
    if (m_zombies && eKey && !m_eHeld) {
        tryPackWeapon();
    }
    m_eHeld = eKey;
    const bool bKey = focused && keyDown('B');
    if (m_zombies) {
        if (m_loadoutOpen) {
            setLoadoutOpen(false);
        }
    } else if (bKey && !m_bHeld) {
        setLoadoutOpen(!m_loadoutOpen);
    }
    m_bHeld = bKey;
    const bool uKey = focused && keyDown('U');
    if (uKey && !m_uHeld && m_mortarReady && !m_loadoutOpen && !m_inventoryOpen) {
        if (m_mortarAiming) {
            fireMortar();
        } else {
            m_mortarAiming = true;
            m_gasAiming = false;
            m_fireAiming = false;
            updateMortarAim();
        }
    }
    m_uHeld = uKey;
    if (m_mortarAiming) {
        updateMortarAim();
    }
    updateMortar(dt);
    const bool yKey = focused && keyDown('Y');
    if (yKey && !m_yHeld && m_gasReady && !m_loadoutOpen && !m_inventoryOpen) {
        if (m_gasAiming) {
            fireGas();
        } else {
            m_gasAiming = true;
            m_mortarAiming = false;
            m_fireAiming = false;
            updateGasAim();
        }
    }
    m_yHeld = yKey;
    if (m_gasAiming) {
        updateGasAim();
    }
    const bool gKey = focused && keyDown('G');
    if (gKey && !m_gHeld && !m_loadoutOpen && !m_inventoryOpen) {
        m_gasMask = !m_gasMask;
    }
    m_gHeld = gKey;
    updateGas(dt);
    const bool hKey = focused && keyDown('H');
    if (hKey && !m_hHeld && m_fireReady && !m_loadoutOpen && !m_inventoryOpen) {
        if (m_fireAiming) {
            fireFireBomb();
        } else {
            m_fireAiming = true;
            m_mortarAiming = false;
            m_gasAiming = false;
            updateFireAim();
        }
    }
    m_hHeld = hKey;
    if (m_fireAiming) {
        updateFireAim();
    }
    updateFire(dt);
    updateBirds(dt);
    updateKillFeed(dt);
    if (m_loadoutOpen) {
        m_loadoutSpin += dt * 0.8f;
    }
    const bool rKey = focused && keyDown('R');
    if (rKey && !m_rHeld && !m_loadoutOpen && !m_inventoryOpen && m_hotbarId[m_hotbar] == 1) {
        startReload();
    }
    m_rHeld = rKey;
    const bool autoHeld = m_useHeld && !m_loadoutOpen && m_hotbarId[m_hotbar] == 1 && weaponDef(m_weaponIndex).automatic && m_health > 0.0f && m_reloadLeft <= 0.0f;
    if (autoHeld) {
        fireRifle();
    } else if (m_autoSound) {
        stopAutoFire();
    }
    for (int i = 0; i < 6; ++i) {
        const bool held = focused && keyDown('1' + i);
        if (held && !m_hotbarHeld[i]) {
            m_hotbar = i;
            m_aiming = m_looking && m_hotbarId[m_hotbar] == 1 && !m_dead;
        }
        m_hotbarHeld[i] = held;
    }

    const bool walking = moving && m_grounded && focused;
    if (walking && !m_walkingSound) {
        playSoundFile(L"walking-sound.mp3", L"walk", true, 2, m_playerX, m_playerY, m_playerZ, false);
        sendWorldSound(0, m_playerX, m_playerY, m_playerZ);
        m_walkingSound = true;
    } else if (!walking && m_walkingSound) {
        stopSound(L"walk");
        sendWorldSound(1, m_playerX, m_playerY, m_playerZ);
        m_walkingSound = false;
    }
    m_animTime += dt;
    if (m_shootAnim > 0.0f) {
        m_shootAnim -= dt;
        if (m_shootAnim < 0.0f) {
            m_shootAnim = 0.0f;
        }
    }
    updateRemoteSounds();

    if (jump && !m_jumpHeld && m_grounded) {
        m_velY = kJumpSpeed;
        m_grounded = false;
    }
    m_jumpHeld = jump;

    m_velY -= kGravity * dt;
    m_playerY += m_velY * dt;

    float groundHeight = 0.0f;
    const bool groundHit = standAt(m_playerX, m_playerZ, m_playerY, groundHeight);
    if (groundHit) {
        const float delta = groundHeight - m_playerY;
        const bool stepping = m_grounded && m_velY <= 0.2f;
        if (stepping && delta > 0.001f && delta <= kMaxSmoothStep) {
            const float rise = kStepClimbSpeed * dt;
            m_playerY += delta < rise ? delta : rise;
            m_velY = 0.0f;
            m_grounded = true;
        } else if (stepping && delta < -0.001f && delta >= -kMaxSmoothStep) {
            const float drop = kStepDropSpeed * dt;
            m_playerY += -delta < drop ? delta : -drop;
            m_velY = 0.0f;
            m_grounded = true;
        } else if (m_playerY <= groundHeight) {
            m_playerY = groundHeight;
            m_velY = 0.0f;
            m_grounded = true;
        } else if (m_grounded && m_velY <= 0.0f && m_playerY - groundHeight < 0.08f) {
            m_playerY = groundHeight;
            m_velY = 0.0f;
        } else {
            m_grounded = false;
        }
    } else {
        m_grounded = false;
    }

    if (!m_grounded) {
        if (!m_falling) {
            m_falling = true;
            m_fallStart = m_playerY;
        } else if (m_playerY > m_fallStart) {
            m_fallStart = m_playerY;
        }
        if (m_playerY < -30.0f) {
            hurtPlayer(100.0f);
        }
    } else if (m_falling) {
        const float drop = m_fallStart - m_playerY;
        if (drop > 3.0f) {
            hurtPlayer((drop - 3.0f) * 14.0f);
        }
        m_falling = false;
    }
}

bool GameWindow::windowsKeyHeld() const {
    return windowsKeyDown();
}

void GameWindow::releaseMouseForWindowsKey() {
    if (m_looking) {
        m_looking = false;
        m_aiming = false;
        ReleaseCapture();
    }
    ClipCursor(nullptr);
    setCursorHidden(false);
    m_winKeyMouseFree = true;
}

void GameWindow::setMouseLock(bool locked) {
    m_mouseLocked = locked;
    if (!m_hwnd) {
        return;
    }
    if (locked && !windowsKeyHeld() && !m_winKeyMouseFree) {
        RECT client{};
        GetClientRect(m_hwnd, &client);
        POINT topLeft{client.left, client.top};
        POINT bottomRight{client.right, client.bottom};
        ClientToScreen(m_hwnd, &topLeft);
        ClientToScreen(m_hwnd, &bottomRight);
        RECT clip{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
        ClipCursor(&clip);
        m_lookCursor.x = (topLeft.x + bottomRight.x) / 2;
        m_lookCursor.y = (topLeft.y + bottomRight.y) / 2;
        SetCursorPos(m_lookCursor.x, m_lookCursor.y);
        syncMenuCursor();
    } else {
        ClipCursor(nullptr);
        syncMenuCursor();
    }
}

bool GameWindow::frontEndOpen() const {
    return m_screen != GameScreen::Playing;
}

bool GameWindow::menuCursorWanted() const {
    if (frontEndOpen() || m_dead || m_loadoutOpen || m_inventoryOpen || m_menuLoop) {
        return true;
    }
    if (m_audioHwnd && IsWindowVisible(m_audioHwnd)) {
        return true;
    }
    if (m_aimHwnd && IsWindowVisible(m_aimHwnd)) {
        return true;
    }
    if (m_netHwnd && IsWindowVisible(m_netHwnd)) {
        return true;
    }
    if (m_nameHwnd && IsWindowVisible(m_nameHwnd)) {
        return true;
    }
    if (m_devPassHwnd && IsWindowVisible(m_devPassHwnd)) {
        return true;
    }
    if (m_devMenuHwnd && IsWindowVisible(m_devMenuHwnd)) {
        return true;
    }
    if (m_updateHwnd && IsWindowVisible(m_updateHwnd)) {
        return true;
    }
    if (m_memoryHwnd && IsWindowVisible(m_memoryHwnd)) {
        return true;
    }
    return !m_looking && !m_mouseLocked;
}

void GameWindow::setCursorHidden(bool hidden) {
    if (hidden == m_cursorHidden) {
        return;
    }
    m_cursorHidden = hidden;
    ShowCursor(hidden ? FALSE : TRUE);
}

void GameWindow::syncMenuCursor() {
    if (windowsKeyHeld() || m_winKeyMouseFree) {
        ClipCursor(nullptr);
        setCursorHidden(false);
        return;
    }
    if (menuCursorWanted()) {
        ClipCursor(nullptr);
        setCursorHidden(false);
        return;
    }
    if (m_mouseLocked && m_hwnd && GetForegroundWindow() == m_hwnd) {
        RECT client{};
        GetClientRect(m_hwnd, &client);
        POINT topLeft{client.left, client.top};
        POINT bottomRight{client.right, client.bottom};
        ClientToScreen(m_hwnd, &topLeft);
        ClientToScreen(m_hwnd, &bottomRight);
        RECT clip{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
        ClipCursor(&clip);
    }
    setCursorHidden(m_looking || m_mouseLocked);
}

void GameWindow::writePlayerModel() {
    PlayerPose pose{};
    pose.x = m_playerX;
    pose.y = m_playerY;
    pose.z = m_playerZ;
    pose.yaw = m_yaw;
    pose.heightScale = playerHeight() / kPlayerHeight;
    pose.walkPhase = m_walkPhase;
    pose.moveBlend = m_moveBlend;
    pose.crouching = m_crouching;
    pose.grounded = m_grounded;
    pose.digBlend = m_digTime > 0.0f ? 1.0f : 0.0f;
    pose.digPhase = m_digPhase;
    pose.team = m_team;
    pose.animTime = m_animTime;
    pose.shootBlend = m_shootAnim > 0.0f ? (m_shootAnim / 0.28f) : 0.0f;
    pose.ragdoll = m_dead;
    pose.ragdollTime = m_dead ? m_deathTime : 0.0f;
    if (m_dead) {
        pose.x = m_playerX;
        pose.y = m_playerY;
        pose.z = m_playerZ;
        pose.yaw = m_yaw;
        pose.moveBlend = 0.0f;
        pose.shootBlend = 0.0f;
        pose.grounded = true;
    }

    std::vector<Vertex> verts(kPlayerVertexCapacity);
    m_playerCount = buildPlayerMesh(pose, verts.data(), kPlayerVertexCapacity);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * m_playerCount);
        m_context->Unmap(m_playerVB.Get(), 0);
    }
}

void GameWindow::uploadScenery() {
    if (!m_sceneryVB || !m_context) {
        return;
    }
    std::vector<Vertex> sceneryVerts(kSceneryVertexCapacity);
    scenerySetWeather(m_weather);
    sceneryBuildMesh(sceneryVerts.data(), kSceneryVertexCapacity, m_sceneryCount);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_sceneryVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        if (m_sceneryCount > 0) {
            std::memcpy(mapped.pData, sceneryVerts.data(), sizeof(Vertex) * m_sceneryCount);
        }
        m_context->Unmap(m_sceneryVB.Get(), 0);
    }
    if (m_leafVB) {
        sceneryBuildLeaves(sceneryVerts.data(), kSceneryVertexCapacity, m_leafCount);
        if (SUCCEEDED(m_context->Map(m_leafVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            if (m_leafCount > 0) {
                std::memcpy(mapped.pData, sceneryVerts.data(), sizeof(Vertex) * m_leafCount);
            }
            m_context->Unmap(m_leafVB.Get(), 0);
        }
    }
    if (m_waterVB) {
        std::vector<Vertex> waterVerts(kWaterVertexCapacity);
        sceneryBuildWaterMesh(waterVerts.data(), kWaterVertexCapacity, m_waterCount);
        if (SUCCEEDED(m_context->Map(m_waterVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            if (m_waterCount > 0) {
                std::memcpy(mapped.pData, waterVerts.data(), sizeof(Vertex) * m_waterCount);
            }
            m_context->Unmap(m_waterVB.Get(), 0);
        }
    }
    uploadShadows();
}

void GameWindow::placeAtTeamSpawn() {
    m_playerX = m_team == kTeamRed ? kRedSpawnX : kBlueSpawnX;
    m_playerZ = m_team == kTeamRed ? kRedSpawnZ : kBlueSpawnZ;
    m_yaw = m_team == kTeamRed ? -2.3561945f : 0.7853982f;
    float spawnHeight = 0.0f;
    m_playerY = groundAt(m_playerX, m_playerZ, spawnHeight) ? spawnHeight : 0.0f;
    m_velY = 0.0f;
}

void GameWindow::uploadTerrain() {
    if (!m_floorVB || !m_floorIB) {
        return;
    }
    if (m_terrainVerts.size() < kTerrainVertexCapacity) {
        m_terrainVerts.resize(kTerrainVertexCapacity);
    }
    if (m_terrainIndices.size() < kTerrainIndexCapacity) {
        m_terrainIndices.resize(kTerrainIndexCapacity);
    }
    unsigned vertexCount = 0;
    unsigned indexCount = 0;
    terrainBuildMesh(m_terrainVerts.data(), m_terrainIndices.data(), vertexCount, indexCount);
    m_floorIndexCount = indexCount;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_floorVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, m_terrainVerts.data(), sizeof(Vertex) * vertexCount);
        m_context->Unmap(m_floorVB.Get(), 0);
    }
    if (SUCCEEDED(m_context->Map(m_floorIB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, m_terrainIndices.data(), sizeof(std::uint32_t) * indexCount);
        m_context->Unmap(m_floorIB.Get(), 0);
    }
    uploadShadows();
}

void GameWindow::useSelected() {
    if (m_dead || matchFrozen() || m_inventoryOpen || m_loadoutOpen) {
        return;
    }
    if (m_hotbarId[m_hotbar] == 1) {
        fireRifle();
        return;
    }
    if (m_hotbarId[m_hotbar] == 2) {
        throwGrenade();
        return;
    }
    if (m_hotbarId[m_hotbar] == 3) {
        return;
    }
    if (m_hotbarId[m_hotbar] == 4) {
        return;
    }
    if (m_hotbarId[m_hotbar] == 5) {
        useBandage();
    }
}

void blockAxes(float yaw, float& rightX, float& rightZ, float& forwardX, float& forwardZ) {
    rightX = std::cos(yaw);
    rightZ = -std::sin(yaw);
    forwardX = std::sin(yaw);
    forwardZ = std::cos(yaw);
}

void blockCorners(const PlaceBlock& block, float out[8][3]) {
    float rightX, rightZ, forwardX, forwardZ;
    blockAxes(block.yaw, rightX, rightZ, forwardX, forwardZ);
    const float hw = kBlockWidth * 0.5f;
    const float hd = kBlockDepth * 0.5f;
    const float y0 = block.y;
    const float y1 = block.y + kBlockHeight;
    int i = 0;
    for (int yi = 0; yi < 2; ++yi) {
        const float y = yi == 0 ? y0 : y1;
        for (int zi = -1; zi <= 1; zi += 2) {
            for (int xi = -1; xi <= 1; xi += 2) {
                out[i][0] = block.x + rightX * hw * static_cast<float>(xi) + forwardX * hd * static_cast<float>(zi);
                out[i][1] = y;
                out[i][2] = block.z + rightZ * hw * static_cast<float>(xi) + forwardZ * hd * static_cast<float>(zi);
                ++i;
            }
        }
    }
}

bool GameWindow::pointInBlock(const PlaceBlock& block, float x, float y, float z) const {
    if (y < block.y - 0.02f || y > block.y + kBlockHeight + 0.02f) {
        return false;
    }
    float rightX, rightZ, forwardX, forwardZ;
    blockAxes(block.yaw, rightX, rightZ, forwardX, forwardZ);
    const float dx = x - block.x;
    const float dz = z - block.z;
    const float localX = dx * rightX + dz * rightZ;
    const float localZ = dx * forwardX + dz * forwardZ;
    return std::fabs(localX) <= kBlockWidth * 0.5f && std::fabs(localZ) <= kBlockDepth * 0.5f;
}

bool GameWindow::groundAt(float x, float z, float& height) const {
    const TerrainSupport terrain = terrainSupport(x, z);
    bool hit = terrain.hit;
    height = terrain.hit ? terrain.height : -1000.0f;
    for (const PlaceBlock& block : m_blocks) {
        if (pointInBlock(block, x, block.y + kBlockHeight * 0.5f, z)) {
            const float top = block.y + kBlockHeight;
            if (!hit || top > height) {
                height = top;
                hit = true;
            }
        }
    }
    float rockHeight = height;
    if (scenerySupport(x, z, rockHeight) && (!hit || rockHeight > height)) {
        height = rockHeight;
        hit = true;
    }
    return hit;
}

bool GameWindow::standAt(float x, float z, float feetY, float& height) const {
    bool hit = groundAt(x, z, height);
    float buildingHeight = height;
    if (buildingSupport(x, z, feetY, buildingHeight) && (!hit || buildingHeight > height)) {
        height = buildingHeight;
        hit = true;
    }
    return hit;
}

bool GameWindow::moveBlocked(float x, float z) const {
    const float edge = kTerrainHalf - 0.7f;
    if (x < -edge || x > edge || z < -edge || z > edge) {
        return true;
    }
    float nextHeight = 0.0f;
    const bool nextHit = standAt(x, z, m_playerY, nextHeight);
    if (m_grounded && nextHit && nextHeight > m_playerY + 0.85f) {
        return true;
    }
    return blockBlocksMove(x, m_playerY, z) || sceneryBlocksMove(x, m_playerY, z) || papBlocksMove(x, z);
}

void GameWindow::applyRecoil() {
    const WeaponDef& weapon = weaponDef(m_weaponIndex);
    if (weapon.automatic) {
        m_recoilRecover = 0.0f;
        m_recoilPitch += 0.016f;
        if (m_recoilPitch > 0.22f) {
            m_recoilPitch = 0.22f;
        }
        m_recoilYaw += (m_recoilShots & 1) ? 0.0055f : -0.0055f;
        if (m_recoilYaw > 0.05f) {
            m_recoilYaw = 0.05f;
        }
        if (m_recoilYaw < -0.05f) {
            m_recoilYaw = -0.05f;
        }
        ++m_recoilShots;
        return;
    }
    m_recoilFrom = weapon.sniper ? 0.090f : 0.048f;
    m_recoilYawFrom = 0.0f;
    m_recoilPitch = m_recoilFrom;
    m_recoilYaw = 0.0f;
    m_recoilRecover = 1.0f;
}

void GameWindow::updateRecoil(float dt) {
    if (m_recoilRecover > 0.0f) {
        m_recoilRecover -= dt;
        float left = m_recoilRecover;
        if (left < 0.0f) {
            left = 0.0f;
        }
        const float t = left;
        const float ease = t * t * (3.0f - 2.0f * t);
        m_recoilPitch = m_recoilFrom * ease;
        m_recoilYaw = m_recoilYawFrom * ease;
        if (m_recoilRecover <= 0.0f) {
            m_recoilRecover = 0.0f;
            m_recoilPitch = 0.0f;
            m_recoilYaw = 0.0f;
        }
        return;
    }
    if (m_recoilPitch > 0.0f) {
        m_recoilPitch -= dt * 0.10f;
        if (m_recoilPitch < 0.0f) {
            m_recoilPitch = 0.0f;
        }
    }
    m_recoilYaw *= 1.0f - dt * 3.5f;
    if (std::fabs(m_recoilYaw) < 0.0004f) {
        m_recoilYaw = 0.0f;
    }
}

bool GameWindow::blockBlocksMove(float x, float feetY, float z) const {
    const float head = feetY + playerHeight();
    for (const PlaceBlock& block : m_blocks) {
        if (feetY >= block.y + kBlockHeight - 0.04f) {
            continue;
        }
        if (head <= block.y + 0.02f) {
            continue;
        }
        if (feetY + 0.85f >= block.y + kBlockHeight) {
            continue;
        }
        float rightX, rightZ, forwardX, forwardZ;
        blockAxes(block.yaw, rightX, rightZ, forwardX, forwardZ);
        const float dx = x - block.x;
        const float dz = z - block.z;
        const float localX = dx * rightX + dz * rightZ;
        const float localZ = dx * forwardX + dz * forwardZ;
        if (std::fabs(localX) < kBlockWidth * 0.5f + kPlayerHalf &&
            std::fabs(localZ) < kBlockDepth * 0.5f + kPlayerHalf) {
            return true;
        }
    }
    return false;
}

void GameWindow::destroyBlocksNear(float x, float y, float z, float radius) {
    const float radiusSq = radius * radius;
    for (std::size_t i = 0; i < m_blocks.size();) {
        const float dx = m_blocks[i].x - x;
        const float dy = (m_blocks[i].y + kBlockHeight * 0.5f) - y;
        const float dz = m_blocks[i].z - z;
        if (dx * dx + dy * dy + dz * dz <= radiusSq) {
            m_blocks.erase(m_blocks.begin() + static_cast<long long>(i));
        } else {
            ++i;
        }
    }
}

void GameWindow::updateBlockPreview() {
    m_blockPreview = false;
    if (m_hotbarId[m_hotbar] != 4 || m_inventoryOpen) {
        return;
    }
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 2.4f;
    float hitY = oy + dy * 2.4f;
    float hitZ = oz + dz * 2.4f;
    bool hit = false;
    for (float t = 0.35f; t <= 6.0f; t += 0.08f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        float ground = 0.0f;
        const bool groundHit = groundAt(x, z, ground);
        bool inside = false;
        for (const PlaceBlock& block : m_blocks) {
            if (pointInBlock(block, x, y, z)) {
                inside = true;
                break;
            }
        }
        if (inside || (groundHit && y <= ground + 0.06f)) {
            hitX = x;
            hitY = groundHit ? ground : y;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        float ground = 0.0f;
        if (groundAt(hitX, hitZ, ground)) {
            hitY = ground;
            hit = true;
        }
    }
    if (!hit) {
        return;
    }
    const float snap = 0.25f;
    m_previewX = std::floor(hitX / snap + 0.5f) * snap;
    m_previewZ = std::floor(hitZ / snap + 0.5f) * snap;
    float ground = 0.0f;
    m_previewY = groundAt(m_previewX, m_previewZ, ground) ? ground : hitY;
    m_previewYaw = m_yaw;
    m_blockPreview = true;
}

void GameWindow::placeBlock() {
    updateBlockPreview();
    if (!m_blockPreview || m_blocks.size() >= kMaxBlocks) {
        return;
    }
    for (const PlaceBlock& block : m_blocks) {
        const float dx = block.x - m_previewX;
        const float dy = block.y - m_previewY;
        const float dz = block.z - m_previewZ;
        if (dx * dx + dy * dy + dz * dz < 0.0025f) {
            return;
        }
    }
    PlaceBlock placed{m_previewX, m_previewY, m_previewZ, m_previewYaw};
    m_blocks.push_back(placed);
    sendBlock(placed.x, placed.y, placed.z, placed.yaw);
}

void GameWindow::writeBlocks() {
    std::vector<Vertex> verts(kBlockVertexCapacity);
    unsigned count = 0;
    auto tri = [&](const float a[3], const float b[3], const float c[3], float r, float g, float bcol) {
        if (count + 3 > kBlockVertexCapacity) {
            return;
        }
        verts[count++] = {a[0], a[1], a[2], r, g, bcol};
        verts[count++] = {b[0], b[1], b[2], r, g, bcol};
        verts[count++] = {c[0], c[1], c[2], r, g, bcol};
    };
    auto box = [&](const PlaceBlock& block) {
        float c[8][3];
        blockCorners(block, c);
        const int faces[6][4] = {
            {4, 5, 7, 6},
            {0, 2, 3, 1},
            {0, 1, 5, 4},
            {2, 6, 7, 3},
            {0, 4, 6, 2},
            {1, 3, 7, 5},
        };
        const float colors[6][3] = {
            {0.70f, 0.54f, 0.32f},
            {0.38f, 0.28f, 0.16f},
            {0.58f, 0.44f, 0.26f},
            {0.52f, 0.38f, 0.22f},
            {0.55f, 0.41f, 0.24f},
            {0.50f, 0.36f, 0.20f},
        };
        for (int f = 0; f < 6; ++f) {
            tri(c[faces[f][0]], c[faces[f][1]], c[faces[f][2]], colors[f][0], colors[f][1], colors[f][2]);
            tri(c[faces[f][0]], c[faces[f][2]], c[faces[f][3]], colors[f][0], colors[f][1], colors[f][2]);
        }
    };
    for (const PlaceBlock& block : m_blocks) {
        box(block);
    }
    if (m_zombies) {
        float ground = 0.0f;
        standAt(kPapX, kPapZ, 8.0f, ground);
        const float hx = 0.55f;
        const float hz = 0.42f;
        const float y0 = ground;
        const float y1 = ground + 1.35f;
        const float x0 = kPapX - hx;
        const float x1 = kPapX + hx;
        const float z0 = kPapZ - hz;
        const float z1 = kPapZ + hz;
        const float p[8][3] = {
            {x0, y0, z0}, {x1, y0, z0}, {x0, y0, z1}, {x1, y0, z1},
            {x0, y1, z0}, {x1, y1, z0}, {x0, y1, z1}, {x1, y1, z1},
        };
        const int faces[6][4] = {{4, 5, 7, 6}, {0, 2, 3, 1}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
        for (int f = 0; f < 6; ++f) {
            const float shade = f == 0 ? 0.95f : 0.72f;
            tri(p[faces[f][0]], p[faces[f][1]], p[faces[f][2]], 0.18f * shade, 0.42f * shade, 0.95f * shade);
            tri(p[faces[f][0]], p[faces[f][2]], p[faces[f][3]], 0.18f * shade, 0.42f * shade, 0.95f * shade);
        }
        const float lid = y1 + 0.18f;
        const float q[8][3] = {
            {x0 + 0.08f, y1, z0 + 0.06f}, {x1 - 0.08f, y1, z0 + 0.06f}, {x0 + 0.08f, y1, z1 - 0.06f}, {x1 - 0.08f, y1, z1 - 0.06f},
            {x0 + 0.08f, lid, z0 + 0.06f}, {x1 - 0.08f, lid, z0 + 0.06f}, {x0 + 0.08f, lid, z1 - 0.06f}, {x1 - 0.08f, lid, z1 - 0.06f},
        };
        for (int f = 0; f < 6; ++f) {
            tri(q[faces[f][0]], q[faces[f][1]], q[faces[f][2]], 0.92f, 0.78f, 0.18f);
            tri(q[faces[f][0]], q[faces[f][2]], q[faces[f][3]], 0.92f, 0.78f, 0.18f);
        }
    }
    m_blockCount = count;
    if (count > 0) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_blockVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
            m_context->Unmap(m_blockVB.Get(), 0);
        }
    }

    Vertex outline[kOutlineVertexCapacity];
    unsigned outlineCount = 0;
    if (m_blockPreview) {
        PlaceBlock preview{m_previewX, m_previewY, m_previewZ, m_previewYaw};
        float c[8][3];
        blockCorners(preview, c);
        const int edges[12][2] = {
            {0, 1}, {1, 3}, {3, 2}, {2, 0},
            {4, 5}, {5, 7}, {7, 6}, {6, 4},
            {0, 4}, {1, 5}, {2, 6}, {3, 7},
        };
        for (int e = 0; e < 12; ++e) {
            const float* a = c[edges[e][0]];
            const float* b = c[edges[e][1]];
            outline[outlineCount++] = {a[0], a[1] + 0.01f, a[2], 0.95f, 0.92f, 0.35f};
            outline[outlineCount++] = {b[0], b[1] + 0.01f, b[2], 0.95f, 0.92f, 0.35f};
        }
    }
    if (m_mortarAiming) {
        const int segs = 8;
        const float x0 = m_mortarX - kMortarHalf;
        const float x1 = m_mortarX + kMortarHalf;
        const float z0 = m_mortarZ - kMortarHalf;
        const float z1 = m_mortarZ + kMortarHalf;
        auto groundY = [&](float x, float z) {
            float height = m_mortarY;
            standAt(x, z, m_mortarY + 2.0f, height);
            return height + 0.08f;
        };
        for (int i = 0; i < segs && outlineCount + 8 <= kOutlineVertexCapacity; ++i) {
            const float t0 = static_cast<float>(i) / static_cast<float>(segs);
            const float t1 = static_cast<float>(i + 1) / static_cast<float>(segs);
            const float ax = x0 + (x1 - x0) * t0;
            const float bx = x0 + (x1 - x0) * t1;
            const float az = z0 + (z1 - z0) * t0;
            const float bz = z0 + (z1 - z0) * t1;
            outline[outlineCount++] = {ax, groundY(ax, z0), z0, 0.95f, 0.12f, 0.10f};
            outline[outlineCount++] = {bx, groundY(bx, z0), z0, 0.95f, 0.12f, 0.10f};
            outline[outlineCount++] = {ax, groundY(ax, z1), z1, 0.95f, 0.12f, 0.10f};
            outline[outlineCount++] = {bx, groundY(bx, z1), z1, 0.95f, 0.12f, 0.10f};
            outline[outlineCount++] = {x0, groundY(x0, az), az, 0.95f, 0.12f, 0.10f};
            outline[outlineCount++] = {x0, groundY(x0, bz), bz, 0.95f, 0.12f, 0.10f};
            outline[outlineCount++] = {x1, groundY(x1, az), az, 0.95f, 0.12f, 0.10f};
            outline[outlineCount++] = {x1, groundY(x1, bz), bz, 0.95f, 0.12f, 0.10f};
        }
    }
    if (m_gasAiming) {
        const int segs = 16;
        auto groundY = [&](float x, float z) {
            float height = m_gasAimY;
            standAt(x, z, m_gasAimY + 2.0f, height);
            return height + 0.08f;
        };
        for (int i = 0; i < segs && outlineCount + 2 <= kOutlineVertexCapacity; ++i) {
            const float a0 = static_cast<float>(i) / static_cast<float>(segs) * 6.2831853f;
            const float a1 = static_cast<float>(i + 1) / static_cast<float>(segs) * 6.2831853f;
            const float x0 = m_gasAimX + std::cos(a0) * 1.4f;
            const float z0 = m_gasAimZ + std::sin(a0) * 1.4f;
            const float x1 = m_gasAimX + std::cos(a1) * 1.4f;
            const float z1 = m_gasAimZ + std::sin(a1) * 1.4f;
            outline[outlineCount++] = {x0, groundY(x0, z0), z0, 0.95f, 0.86f, 0.16f};
            outline[outlineCount++] = {x1, groundY(x1, z1), z1, 0.95f, 0.86f, 0.16f};
        }
    }
    if (m_fireAiming) {
        const int segs = 20;
        auto groundY = [&](float x, float z) {
            float height = m_fireAimY;
            standAt(x, z, m_fireAimY + 2.0f, height);
            return height + 0.08f;
        };
        for (int i = 0; i < segs && outlineCount + 2 <= kOutlineVertexCapacity; ++i) {
            const float a0 = static_cast<float>(i) / static_cast<float>(segs) * 6.2831853f;
            const float a1 = static_cast<float>(i + 1) / static_cast<float>(segs) * 6.2831853f;
            const float x0 = m_fireAimX + std::cos(a0) * kFireRadius;
            const float z0 = m_fireAimZ + std::sin(a0) * kFireRadius;
            const float x1 = m_fireAimX + std::cos(a1) * kFireRadius;
            const float z1 = m_fireAimZ + std::sin(a1) * kFireRadius;
            outline[outlineCount++] = {x0, groundY(x0, z0), z0, 0.98f, 0.38f, 0.08f};
            outline[outlineCount++] = {x1, groundY(x1, z1), z1, 0.98f, 0.38f, 0.08f};
        }
    }
    m_outlineCount = outlineCount;
    if (outlineCount > 0) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_outlineVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, outline, sizeof(Vertex) * outlineCount);
            m_context->Unmap(m_outlineVB.Get(), 0);
        }
    }
}

void GameWindow::fireRifle() {
    if (m_dead || matchFrozen() || m_bolt > 0.0f || m_reloadLeft > 0.0f) {
        return;
    }
    if (m_firstPerson && m_sprinting) {
        return;
    }
    if (m_mag[m_weaponIndex] <= 0) {
        startReload();
        return;
    }
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    applyGunSpread(dx, dy, dz);
    const float sx = ox + dx * 1.4f;
    const float sy = oy + dy * 1.4f;
    const float sz = oz + dz * 1.4f;
    const bool hitscan = weaponDef(m_weaponIndex).hitscan;
    const float speed = hitscan ? 420.0f : 82.0f;
    const float vx = dx * speed;
    const float vy = dy * speed;
    const float vz = dz * speed;
    if (hitscan) {
        fireHitscan(ox, oy, oz, dx, dy, dz);
        spawnShot(0, sx, sy, sz, vx, vy, vz);
    } else {
        spawnShot(m_playerId, sx, sy, sz, vx, vy, vz);
    }
    --m_mag[m_weaponIndex];
    m_bolt = weaponDef(m_weaponIndex).fireDelay;
    noteCombat();
    const float volume = currentShotVolume();
    const bool automatic = weaponDef(m_weaponIndex).automatic;
    if (automatic) {
        if (!m_autoSound) {
            playSoundFile(L"automatic_gun.mp3", L"autoshot", true, 1, m_playerX, m_playerY, m_playerZ, false, volume);
            m_autoSound = true;
        } else {
            setSoundVolume(L"autoshot", 1, m_playerX, m_playerY, m_playerZ, false, volume);
        }
    } else {
        playSoundFile(L"pistol-shot.mp3", L"shot", false, 1, m_playerX, m_playerY, m_playerZ, false, volume);
    }
    sendShot(sx, sy, sz, vx, vy, vz, volume, automatic);
    applyRecoil();
    m_shootAnim = 0.28f;
    if (m_mag[m_weaponIndex] <= 0) {
        startReload();
    }
}

void GameWindow::applyShotHit(int remote, int part, float hitX, float hitY, float hitZ, bool headshotKill) {
    if (remoteIsTeammate(remote)) {
        return;
    }
    float damage = part == 1 ? (headshotKill ? 100.0f : 80.0f) : 28.0f;
    if (weaponDef(m_weaponIndex).automatic) {
        const float body = weaponDef(m_weaponIndex).damage;
        damage = part == 1 ? body + 17.0f : body;
    }
    sendDamage(m_remoteId[remote], damage, part, hitX, hitY, hitZ);
    const float before = m_remoteHealth[remote];
    m_remoteHealth[remote] -= damage;
    if (m_remoteHealth[remote] < 0.0f) {
        m_remoteHealth[remote] = 0.0f;
    }
    if (before > 0.0f && m_remoteHealth[remote] <= 0.0f) {
        ++m_kills;
        noteKillstreak();
        awardTeamKill();
        noteKill(m_remoteId[remote], m_weaponIndex);
    }
    spawnBlood(hitX, hitY, hitZ);
    playSoundFile(L"minecraft_hit_soundmp3converter_WmKv8sp.mp3", L"hit", false, 1, m_playerX, m_playerY, m_playerZ, true);
    sendWorldSound(8, hitX, hitY, hitZ);
    m_hitMarker = 0.18f;
}

void GameWindow::fireHitscan(float ox, float oy, float oz, float dx, float dy, float dz) {
    const float range = 400.0f;
    float blockDist = range;
    for (float t = 0.12f; t <= range; t += 0.12f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        float groundHeight = 0.0f;
        if (y < -40.0f || (groundAt(x, z, groundHeight) && y <= groundHeight)) {
            blockDist = t;
            break;
        }
        bool hitBlock = false;
        for (const PlaceBlock& block : m_blocks) {
            if (pointInBlock(block, x, y, z)) {
                hitBlock = true;
                break;
            }
        }
        if (hitBlock || sceneryBlocksShot(x, y, z)) {
            blockDist = t;
            break;
        }
    }

    const float endX = ox + dx * blockDist;
    const float endY = oy + dy * blockDist;
    const float endZ = oz + dz * blockDist;
    int bestRemote = -1;
    int bestPart = 0;
    float bestDist = blockDist;
    float bestX = endX;
    float bestY = endY;
    float bestZ = endZ;
    for (int remote = 0; remote < kMaxRemotes; ++remote) {
        if (!m_remoteLive[remote] || m_remoteId[remote] == m_playerId || m_remoteHealth[remote] <= 0.0f || remoteIsTeammate(remote)) {
            continue;
        }
        int part = 0;
        float hitX = endX;
        float hitY = endY;
        float hitZ = endZ;
        if (!segmentHitsPlayer(ox, oy, oz, endX, endY, endZ, m_remoteX[remote], m_remoteY[remote], m_remoteZ[remote], m_remoteYaw[remote], 1.0f, part, hitX, hitY, hitZ)) {
            continue;
        }
        const float hx = hitX - ox;
        const float hy = hitY - oy;
        const float hz = hitZ - oz;
        const float dist = std::sqrt(hx * hx + hy * hy + hz * hz);
        if (dist < bestDist) {
            bestDist = dist;
            bestRemote = remote;
            bestPart = part;
            bestX = hitX;
            bestY = hitY;
            bestZ = hitZ;
        }
    }
    int bestDummy = -1;
    for (int dummy = 0; dummy < kDummyMax; ++dummy) {
        if (!m_dummyLive[dummy] || m_dummyHealth[dummy] <= 0.0f || dummyIsTeammate(dummy)) {
            continue;
        }
        int part = 0;
        float hitX = endX;
        float hitY = endY;
        float hitZ = endZ;
        if (!segmentHitsPlayer(ox, oy, oz, endX, endY, endZ, m_dummyX[dummy], m_dummyY[dummy], m_dummyZ[dummy], m_dummyYaw[dummy], 1.0f, part, hitX, hitY, hitZ)) {
            continue;
        }
        const float hx = hitX - ox;
        const float hy = hitY - oy;
        const float hz = hitZ - oz;
        const float dist = std::sqrt(hx * hx + hy * hy + hz * hz);
        if (dist < bestDist) {
            bestDist = dist;
            bestRemote = -1;
            bestDummy = dummy;
            bestPart = part;
            bestX = hitX;
            bestY = hitY;
            bestZ = hitZ;
        }
    }
    if (bestRemote >= 0) {
        applyShotHit(bestRemote, bestPart, bestX, bestY, bestZ, true);
    } else if (bestDummy >= 0) {
        applyDummyHit(bestDummy, bestPart, bestX, bestY, bestZ, true);
    }
}

void GameWindow::stopAutoFire() {
    if (m_autoSound) {
        stopSound(L"autoshot");
        m_autoSound = false;
    }
}

bool GameWindow::rifleAiming() const {
    return m_aiming && m_hotbarId[m_hotbar] == 1 && !weaponDef(m_weaponIndex).sniper;
}

void GameWindow::applyGunSpread(float& dx, float& dy, float& dz) const {
    const WeaponDef& weapon = weaponDef(m_weaponIndex);
    if (weapon.sniper && m_aiming) {
        return;
    }
    float spread = 0.025f;
    if (weapon.pistol) {
        spread = 0.021f;
    } else if (weapon.sniper) {
        spread = 0.014f;
    } else if (weapon.automatic) {
        spread = 0.030f;
    }
    if (m_aiming) {
        spread *= 0.28f;
    }
    if (m_moveBlend > 0.05f) {
        spread *= 1.35f;
    }
    if (!m_grounded) {
        spread *= 1.55f;
    }
    unsigned rx = 0;
    unsigned ry = 0;
    rand_s(&rx);
    rand_s(&ry);
    const float yawOff = (static_cast<float>(rx % 2001) / 1000.0f - 1.0f) * spread;
    const float pitchOff = (static_cast<float>(ry % 2001) / 1000.0f - 1.0f) * spread;
    const float yaw = std::atan2(dx, dz) + yawOff;
    float pitch = std::asin(dy > 1.0f ? 1.0f : (dy < -1.0f ? -1.0f : dy)) + pitchOff;
    if (pitch > 1.2f) {
        pitch = 1.2f;
    }
    if (pitch < -1.2f) {
        pitch = -1.2f;
    }
    const float cp = std::cos(pitch);
    dx = std::sin(yaw) * cp;
    dy = std::sin(pitch);
    dz = std::cos(yaw) * cp;
}

float GameWindow::currentShotVolume() const {
    return weaponDef(m_weaponIndex).volume;
}

void GameWindow::loadWeapons() {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t* slash = wcsrchr(exe, L'\\');
    if (slash) {
        slash[1] = L'\0';
    }
    for (int i = 0; i < kWeaponCount; ++i) {
        wchar_t path[MAX_PATH] = {};
        swprintf_s(path, L"%sweapon_models\\exported\\%s", exe, weaponDef(i).file);
        const float length = weaponDef(i).pistol ? 0.38f : 0.78f;
        loadWeaponMesh(path, length, m_weaponMesh[i], kMeshGun);
    }
    m_optic = -1;
    m_silencer = -1;
}

void GameWindow::setLoadoutOpen(bool open) {
    m_loadoutOpen = open;
    m_useHeld = false;
    stopAutoFire();
    if (open) {
        m_looking = false;
        m_aiming = false;
        ReleaseCapture();
        POINT cursor{};
        GetCursorPos(&cursor);
        ScreenToClient(m_hwnd, &cursor);
        m_loadoutMouseX = cursor.x;
        m_loadoutMouseY = cursor.y;
        syncMenuCursor();
    } else {
        syncMenuCursor();
    }
}

void GameWindow::clickLoadout(int x, int y) {
    const float width = static_cast<float>(m_clientW);
    const float height = static_cast<float>(m_clientH);
    const float cardW = 148.0f;
    const float cardH = 78.0f;
    const float gridX = 28.0f;
    const float gridY = 78.0f;
    for (int i = 0; i < kWeaponCount; ++i) {
        const int col = i % 3;
        const int row = i / 3;
        const float cx = gridX + static_cast<float>(col) * (cardW + 10.0f);
        const float cy = gridY + static_cast<float>(row) * (cardH + 10.0f);
        if (x >= cx && x <= cx + cardW && y >= cy && y <= cy + cardH) {
            m_weaponIndex = i;
            m_hotbar = 0;
            m_optic = -1;
            m_silencer = -1;
            m_reloadLeft = 0.0f;
            stopSound(L"reload");
            return;
        }
    }
    const float equipX = width * 0.5f - 110.0f;
    if (x >= equipX && x <= equipX + 220.0f && y >= height - 168.0f && y <= height - 132.0f) {
        m_hotbar = 0;
        setLoadoutOpen(false);
    }
}

void GameWindow::writeWeapons() {
    std::vector<Vertex> verts(kWeaponVertexCapacity);
    unsigned count = 0;
    auto appendMesh = [&](const WeaponMesh& mesh, float ox, float oy, float oz, float rx, float ry, float rz, float ux, float uy, float uz, float fx, float fy, float fz, float scale) {
        for (const Vertex& src : mesh.verts) {
            if (count >= kWeaponVertexCapacity) {
                return;
            }
            const float lx = src.x * scale;
            const float ly = src.y * scale;
            const float lz = src.z * scale;
            verts[count++] = {
                ox + rx * lx + ux * ly + fx * lz,
                oy + ry * lx + uy * ly + fy * lz,
                oz + rz * lx + uz * ly + fz * lz,
                src.r, src.g, src.b};
        }
    };

    float weaponPitch = m_pitch + m_recoilPitch;
    if (weaponPitch > 1.15f) {
        weaponPitch = 1.15f;
    }
    if (weaponPitch < -0.85f) {
        weaponPitch = -0.85f;
    }
    const float pitchSin = std::sin(weaponPitch);
    const float pitchCos = std::cos(weaponPitch);
    const float yawSin = std::sin(m_yaw + m_recoilYaw);
    const float yawCos = std::cos(m_yaw + m_recoilYaw);
    float fx = yawSin * pitchCos;
    float fy = pitchSin;
    float fz = yawCos * pitchCos;
    float rx = yawCos;
    float ry = 0.0f;
    float rz = -yawSin;
    float ux = fy * rz - fz * ry;
    float uy = fz * rx - fx * rz;
    float uz = fx * ry - fy * rx;

    if (m_loadoutOpen) {
        const float spin = m_loadoutSpin;
        const float cs = std::cos(spin);
        const float ss = std::sin(spin);
        float eyeX = 0.0f, eyeY = 0.0f, eyeZ = 0.0f, fwdX = 0.0f, fwdY = 0.0f, fwdZ = 0.0f, rightX = 0.0f, rightZ = 0.0f, fov = 0.0f;
        viewPose(eyeX, eyeY, eyeZ, fwdX, fwdY, fwdZ, rightX, rightZ, fov);
        const float originX = eyeX + fwdX * 1.15f;
        const float originY = eyeY + fwdY * 1.15f - 0.04f;
        const float originZ = eyeZ + fwdZ * 1.15f;
        const float pfx = cs;
        const float pfz = ss;
        const float prx = ss;
        const float prz = -cs;
        const WeaponMesh& gun = m_weaponMesh[m_weaponIndex];
        appendMesh(gun, originX, originY, originZ, prx, 0.0f, prz, 0.0f, 1.0f, 0.0f, pfx, 0.0f, pfz, 1.55f);
    } else if (m_hotbarId[m_hotbar] == 1 && !(m_firstPerson && m_aiming && weaponDef(m_weaponIndex).sniper)) {
        float handX = m_playerX + rx * 0.22f + fx * 0.28f;
        float handY = m_playerY + playerHeight() * 0.58f + fy * 0.28f;
        float handZ = m_playerZ + rz * 0.22f + fz * 0.28f;
        if (m_firstPerson) {
            float eyeX = 0.0f, eyeY = 0.0f, eyeZ = 0.0f, fwdX = 0.0f, fwdY = 0.0f, fwdZ = 0.0f, rightX = 0.0f, rightZ = 0.0f, fov = 0.0f;
            viewPose(eyeX, eyeY, eyeZ, fwdX, fwdY, fwdZ, rightX, rightZ, fov);
            float side = 0.16f;
            float drop = -0.15f;
            float reach = 0.52f;
            if (m_moveBlend > 0.05f && m_grounded) {
                const float bob = m_sprinting ? 1.55f : 1.0f;
                side += std::sin(m_walkPhase) * 0.018f * bob;
                drop += std::fabs(std::cos(m_walkPhase)) * 0.016f * bob;
            }
            if (m_sprinting) {
                drop -= 0.24f;
                reach -= 0.08f;
                side += 0.04f;
            }
            handX = eyeX + rightX * side + ux * drop + fwdX * reach;
            handY = eyeY + uy * drop + fwdY * reach;
            handZ = eyeZ + rightZ * side + uz * drop + fwdZ * reach;
        } else {
            PlayerPose pose{};
            pose.x = m_playerX;
            pose.y = m_playerY;
            pose.z = m_playerZ;
            pose.yaw = m_yaw;
            pose.heightScale = playerHeight() / kPlayerHeight;
            pose.walkPhase = m_walkPhase;
            pose.moveBlend = m_moveBlend;
            pose.crouching = m_crouching;
            pose.grounded = m_grounded;
            pose.team = m_team;
            pose.animTime = m_animTime;
            pose.shootBlend = m_shootAnim > 0.0f ? (m_shootAnim / 0.28f) : 0.0f;
            float gripX = handX;
            float gripY = handY;
            float gripZ = handZ;
            if (playerRightHand(pose, gripX, gripY, gripZ)) {
                const WeaponMesh& held = m_weaponMesh[m_weaponIndex];
                const float along = (held.maxZ - held.minZ) * 0.28f;
                const float lift = 0.035f;
                handX = gripX + fx * along + rx * 0.012f + ux * lift;
                handY = gripY + fy * along + uy * lift;
                handZ = gripZ + fz * along + rz * 0.012f + uz * lift;
            }
        }
        const WeaponMesh& gun = m_weaponMesh[m_weaponIndex];
        appendMesh(gun, handX, handY, handZ, rx, ry, rz, ux, uy, uz, fx, fy, fz, 1.0f);
    }

    if (!m_loadoutOpen) {
        auto drawHeld = [&](const PlayerPose& pose, float yaw, float pitch) {
            float gripX = pose.x;
            float gripY = pose.y + 0.58f;
            float gripZ = pose.z;
            playerRightHand(pose, gripX, gripY, gripZ);
            const float pSin = std::sin(pitch);
            const float pCos = std::cos(pitch);
            const float ySin = std::sin(yaw);
            const float yCos = std::cos(yaw);
            const float gfx = ySin * pCos;
            const float gfy = pSin;
            const float gfz = yCos * pCos;
            const float grx = yCos;
            const float grz = -ySin;
            const float gux = gfy * grz - gfz * 0.0f;
            const float guy = gfz * grx - gfx * grz;
            const float guz = gfx * 0.0f - gfy * grx;
            const WeaponMesh& held = m_weaponMesh[0];
            const float along = (held.maxZ - held.minZ) * 0.28f;
            appendMesh(held, gripX + gfx * along + grx * 0.012f + gux * 0.035f,
                       gripY + gfy * along + guy * 0.035f,
                       gripZ + gfz * along + grz * 0.012f + guz * 0.035f,
                       grx, 0.0f, grz, gux, guy, guz, gfx, gfy, gfz, 1.0f);
        };
        for (int i = 0; i < kMaxRemotes; ++i) {
            if (!m_remoteLive[i] || m_remoteHealth[i] <= 0.0f) {
                continue;
            }
            PlayerPose pose{};
            pose.x = m_remoteX[i];
            pose.y = m_remoteY[i];
            pose.z = m_remoteZ[i];
            pose.yaw = m_remoteYaw[i];
            pose.heightScale = 1.0f;
            pose.grounded = true;
            pose.team = m_remoteTeam[i] == kTeamRed ? kTeamRed : kTeamBlue;
            pose.animTime = m_remoteAnimTime[i];
            pose.moveBlend = m_remoteWalkLive[i] ? 1.0f : 0.0f;
            pose.shootBlend = m_remoteShootAnim[i] > 0.0f ? (m_remoteShootAnim[i] / 0.28f) : 0.0f;
            drawHeld(pose, m_remoteYaw[i], 0.0f);
        }
        for (int i = 0; i < kDummyMax; ++i) {
            if (!m_dummyLive[i] || m_dummyHealth[i] <= 0.0f) {
                continue;
            }
            PlayerPose pose{};
            pose.x = m_dummyX[i];
            pose.y = m_dummyY[i];
            pose.z = m_dummyZ[i];
            pose.yaw = m_dummyYaw[i];
            pose.heightScale = 1.0f;
            pose.grounded = true;
            pose.team = m_dummyTeamOf[i] == kTeamRed ? kTeamRed : kTeamBlue;
            pose.animTime = m_dummyAnimTime[i];
            if (!m_zombies) {
                drawHeld(pose, m_dummyYaw[i], 0.0f);
            }
        }
    }

    m_weaponCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_weaponVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
        m_context->Unmap(m_weaponVB.Get(), 0);
    }
}

void GameWindow::viewPose(float& eyeX, float& eyeY, float& eyeZ, float& fwdX, float& fwdY, float& fwdZ, float& rightX, float& rightZ, float& fov) const {
    float pitch = m_pitch + m_recoilPitch;
    if (pitch > 1.15f) {
        pitch = 1.15f;
    }
    if (pitch < -0.85f) {
        pitch = -0.85f;
    }
    const float yaw = m_yaw + m_recoilYaw;
    const float pitchSin = std::sin(pitch);
    const float pitchCos = std::cos(pitch);
    const float yawSin = std::sin(yaw);
    const float yawCos = std::cos(yaw);
    const float lookX = yawSin * pitchCos;
    const float lookY = pitchSin;
    const float lookZ = yawCos * pitchCos;
    rightX = yawCos;
    rightZ = -yawSin;
    fov = kFovY;
    if (m_aiming) {
        fov = weaponDef(m_weaponIndex).sniper ? 0.28f : kFovY * 0.94f;
    }
    if (m_winTimer > 0.0f && m_screen == GameScreen::Playing) {
        eyeX = 0.0f;
        eyeY = 46.0f;
        eyeZ = -18.0f;
        fwdX = 0.0f;
        fwdY = -0.92f;
        fwdZ = 0.38f;
        const float lookLen = std::sqrt(fwdX * fwdX + fwdY * fwdY + fwdZ * fwdZ);
        fwdX /= lookLen;
        fwdY /= lookLen;
        fwdZ /= lookLen;
        rightX = 1.0f;
        rightZ = 0.0f;
        fov = 1.05f;
        return;
    }
    if (m_screen == GameScreen::Menu || (m_screen == GameScreen::Settings && !m_settingsFromPause)) {
        const float orbit = m_menuTime * 0.08f;
        eyeX = std::sin(orbit) * 26.0f;
        eyeY = 11.5f;
        eyeZ = std::cos(orbit) * 26.0f;
        fwdX = -eyeX;
        fwdY = 1.2f - eyeY;
        fwdZ = -eyeZ;
        const float lookLen = std::sqrt(fwdX * fwdX + fwdY * fwdY + fwdZ * fwdZ);
        fwdX /= lookLen;
        fwdY /= lookLen;
        fwdZ /= lookLen;
        rightX = fwdZ;
        rightZ = -fwdX;
        const float rightLen = std::sqrt(rightX * rightX + rightZ * rightZ);
        if (rightLen > 0.001f) {
            rightX /= rightLen;
            rightZ /= rightLen;
        }
        fov = 1.05f;
        return;
    }
    if (m_dead) {
        const float back = 2.4f;
        eyeX = m_playerX - yawSin * back;
        eyeY = m_playerY + 1.35f;
        eyeZ = m_playerZ - yawCos * back;
        fwdX = yawSin;
        fwdY = -0.28f;
        fwdZ = yawCos;
        const float lookLen = std::sqrt(fwdX * fwdX + fwdY * fwdY + fwdZ * fwdZ);
        fwdX /= lookLen;
        fwdY /= lookLen;
        fwdZ /= lookLen;
        return;
    }
    if (m_firstPerson) {
        eyeX = m_playerX + lookX * 0.08f;
        eyeY = m_playerY + playerHeight() * 0.92f;
        eyeZ = m_playerZ + lookZ * 0.08f;
        fwdX = lookX;
        fwdY = lookY;
        fwdZ = lookZ;
        return;
    }
    const float shoulderY = m_playerY + playerHeight() * 0.82f;
    const bool sniperAim = m_aiming && weaponDef(m_weaponIndex).sniper;
    const float shoulderBack = sniperAim ? 1.15f : kShoulderBack;
    const float shoulderRight = sniperAim ? 0.28f : kShoulderRight;
    eyeX = m_playerX - lookX * shoulderBack + rightX * shoulderRight;
    eyeY = shoulderY - lookY * shoulderBack + kShoulderLift;
    eyeZ = m_playerZ - lookZ * shoulderBack + rightZ * shoulderRight;
    float eyeFloor = 0.12f;
    standAt(eyeX, eyeZ, eyeY, eyeFloor);
    eyeFloor += 0.12f;
    if (eyeY < eyeFloor) {
        eyeY = eyeFloor;
    }
    const float tx = m_playerX + lookX * 4.0f;
    const float ty = shoulderY + lookY * 4.0f;
    const float tz = m_playerZ + lookZ * 4.0f;
    fwdX = tx - eyeX;
    fwdY = ty - eyeY;
    fwdZ = tz - eyeZ;
    const float length = std::sqrt(fwdX * fwdX + fwdY * fwdY + fwdZ * fwdZ);
    if (length > 0.001f) {
        fwdX /= length;
        fwdY /= length;
        fwdZ /= length;
    }
}

void GameWindow::aimRay(float& ox, float& oy, float& oz, float& dx, float& dy, float& dz) const {
    float rightX = 0.0f;
    float rightZ = 0.0f;
    float fov = 0.0f;
    viewPose(ox, oy, oz, dx, dy, dz, rightX, rightZ, fov);
}

void GameWindow::digShovel() {
    if (m_bolt > 0.0f || m_digTime > 0.0f || m_health <= 0.0f) {
        return;
    }
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 2.2f;
    float hitY = oy + dy * 2.2f;
    float hitZ = oz + dz * 2.2f;
    bool hit = false;
    for (float t = 0.4f; t <= 3.2f; t += 0.12f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        const TerrainSupport ground = terrainSupport(x, z);
        if (ground.hit && y <= ground.height + 0.08f) {
            hitX = x;
            hitY = ground.height;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        const TerrainSupport ground = terrainSupport(hitX, hitZ);
        if (ground.hit) {
            hitY = ground.height;
        }
    }
    m_digX = hitX;
    m_digY = hitY;
    m_digZ = hitZ;
    m_digTime = 9.0f;
    m_digPhase = 0.0f;
    playSoundFile(L"dirt_digging.mp3", L"dig", true, 0, hitX, hitY, hitZ, false);
    sendWorldSound(6, hitX, hitY, hitZ);
}

void GameWindow::updateDig(float dt) {
    if (m_digTime <= 0.0f) {
        return;
    }
    m_digTime -= dt;
    m_digPhase += dt * 7.0f;
    if (m_digTime <= 0.0f) {
        m_digTime = 0.0f;
        terrainExplode(m_digX, m_digY, m_digZ, 2.0f, 64.0f);
        destroyBlocksNear(m_digX, m_digY, m_digZ, 2.0f);
        spawnDigDirt(m_digX, m_digY + 0.08f, m_digZ);
        sendWorldEvent(1, m_digX, m_digY, m_digZ);
        stopSound(L"dig");
        sendWorldSound(7, m_digX, m_digY, m_digZ);
    }
}

void GameWindow::hurtPlayer(float amount) {
    if (m_health <= 0.0f || amount <= 0.0f) {
        return;
    }
    m_health -= amount;
    m_hurtAge = 0.0f;
    if (m_health <= 0.0f) {
        m_health = 0.0f;
        enterDeath();
        if (m_zombies) {
            finishMatch();
        }
    }
}

float GameWindow::hurtOverlayAlpha() const {
    if (m_health >= 100.0f) {
        return 0.0f;
    }
    float intensity = 0.30f + 0.70f * ((100.0f - m_health) / 100.0f);
    if (intensity > 1.0f) {
        intensity = 1.0f;
    }
    if (m_health < 30.0f) {
        return intensity;
    }
    float fade = 2.0f;
    if (m_health < 70.0f) {
        fade = 3.0f;
    } else if (m_health >= 99.0f) {
        fade = 0.45f;
    }
    if (m_hurtAge >= fade) {
        return 0.0f;
    }
    return intensity * (1.0f - m_hurtAge / fade);
}

void GameWindow::enterDeath() {
    if (m_dead) {
        return;
    }
    m_dead = true;
    m_deathTime = 0.0f;
    m_health = 0.0f;
    ++m_deaths;
    m_canRevive = !m_zombies && m_deaths < 2 && !m_lastHitHead;
    m_lastHitHead = false;
    sendReviveState();
    m_looking = false;
    m_aiming = false;
    m_useHeld = false;
    playSoundFile(L"death_sound.mp3", L"death", false, 0, m_playerX, m_playerY, m_playerZ, true);
    sendWorldSound(5, m_playerX, m_playerY, m_playerZ);
    stopAutoFire();
    if (m_walkingSound) {
        stopSound(L"walk");
        sendWorldSound(1, m_playerX, m_playerY, m_playerZ);
        m_walkingSound = false;
    }
    setMouseLock(false);
    syncMenuCursor();
    m_spaceHeld = keyDown(VK_SPACE) != 0;
}

void GameWindow::updateDeath(float dt, bool focused) {
    m_deathTime += dt;
    const bool space = focused && keyDown(VK_SPACE);
    if (m_zombies) {
        m_spaceHeld = space;
        return;
    }
    if (space && !m_spaceHeld) {
        respawnPlayer();
        m_spaceHeld = space;
        return;
    }
    m_spaceHeld = space;
    if (m_autoRespawn && m_deathTime >= 3.0f && !m_canRevive) {
        respawnPlayer();
    }
}

void GameWindow::clickDeathScreen(int x, int y) {
    const float width = static_cast<float>(m_clientW);
    const float height = static_cast<float>(m_clientH);
    const float boxX = width * 0.5f - 118.0f;
    const float boxY = height * 0.5f + 58.0f;
    if (static_cast<float>(x) >= boxX && static_cast<float>(x) <= boxX + 236.0f &&
        static_cast<float>(y) >= boxY && static_cast<float>(y) <= boxY + 28.0f) {
        m_autoRespawn = !m_autoRespawn;
    }
}

bool GameWindow::playerWithin(float range) const {
    const float rangeSq = range * range;
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (!m_remoteLive[i] || m_remoteHealth[i] <= 0.0f) {
            continue;
        }
        const float dx = m_remoteX[i] - m_playerX;
        const float dy = m_remoteY[i] - m_playerY;
        const float dz = m_remoteZ[i] - m_playerZ;
        if (dx * dx + dy * dy + dz * dz <= rangeSq) {
            return true;
        }
    }
    return false;
}

void GameWindow::tryUnstuck() {
    if (playerWithin(20.0f)) {
        m_unstuckWarn = 4.0f;
        respawnPlayer();
        return;
    }
    if (m_stillTime < 5.0f) {
        return;
    }
    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    const float dirs[8][2] = {
        {yawSin, yawCos},
        {yawCos, -yawSin},
        {-yawSin, -yawCos},
        {-yawCos, yawSin},
        {0.7071f, 0.7071f},
        {0.7071f, -0.7071f},
        {-0.7071f, 0.7071f},
        {-0.7071f, -0.7071f},
    };
    m_playerY += 2.0f;
    m_grounded = false;
    m_velY = 0.0f;
    m_falling = false;
    for (int i = 0; i < 8; ++i) {
        const float nextX = m_playerX + dirs[i][0] * 2.0f;
        const float nextZ = m_playerZ + dirs[i][1] * 2.0f;
        if (!moveBlocked(nextX, nextZ)) {
            m_playerX = nextX;
            m_playerZ = nextZ;
            break;
        }
    }
    m_stillTime = 0.0f;
    m_stillX = m_playerX;
    m_stillY = m_playerY;
    m_stillZ = m_playerZ;
}

void GameWindow::respawnPlayer() {
    const bool wasDead = m_dead;
    placeAtTeamSpawn();
    m_health = 100.0f;
    m_hurtAge = 1000.0f;
    m_dead = false;
    m_canRevive = false;
    m_lastHitHead = false;
    m_deathTime = 0.0f;
    sendReviveState();
    m_spaceHeld = true;
    m_stillTime = 0.0f;
    m_stillX = m_playerX;
    m_stillY = m_playerY;
    m_stillZ = m_playerZ;
    m_legSlow = 0.0f;
    m_falling = false;
    m_digTime = 0.0f;
    if (wasDead) {
        m_streakKills = 0;
        m_mortarReady = false;
        m_gasReady = false;
        m_fireReady = false;
        m_mortarAiming = false;
        m_gasAiming = false;
        m_fireAiming = false;
    }
    refillExpendables();
    refillMagazines();
    m_reloadLeft = 0.0f;
    stopSound(L"reload");
    stopSound(L"dig");
    stopAutoFire();
    if (wasDead && m_hwnd && GetForegroundWindow() == m_hwnd) {
        setMouseLock(true);
        syncMenuCursor();
    }
}

bool GameWindow::remoteIsTeammate(int remote) const {
    return remote >= 0 && remote < kMaxRemotes && m_remoteTeam[remote] >= 0 && m_remoteTeam[remote] == m_team;
}

bool GameWindow::idIsTeammate(int id) const {
    if (id == m_playerId) {
        return false;
    }
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (m_remoteLive[i] && m_remoteId[i] == id) {
            return remoteIsTeammate(i);
        }
    }
    return false;
}

int GameWindow::teamCount(int team, int skipId) const {
    int count = (m_team == team && m_playerId != skipId) ? 1 : 0;
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (m_remoteLive[i] && m_remoteId[i] != skipId && m_remoteTeam[i] == team) {
            ++count;
        }
    }
    return count;
}

int GameWindow::chooseTeam(int skipId) const {
    const int blue = teamCount(kTeamBlue, skipId);
    const int red = teamCount(kTeamRed, skipId);
    if (blue == 0 && red == 0) {
        return kTeamBlue;
    }
    if (blue >= kTeamMax && red >= kTeamMax) {
        return -1;
    }
    if (blue >= kTeamMax) {
        return kTeamRed;
    }
    if (red >= kTeamMax) {
        return kTeamBlue;
    }
    if (blue < red) {
        return kTeamBlue;
    }
    if (red < blue) {
        return kTeamRed;
    }
    return kTeamBlue;
}

void GameWindow::setLocalTeam(int team) {
    if (team != kTeamBlue && team != kTeamRed) {
        return;
    }
    if (m_team != team) {
        m_team = team;
        respawnPlayer();
    }
    char line[64];
    sprintf_s(line, "T %d %d\n", m_playerId, m_team);
    sendNetLine(line);
    refreshDevTeamButton();
}

void GameWindow::refreshDevTeamButton() {
    if (!m_devMenuHwnd) {
        return;
    }
    SetWindowTextW(
        GetDlgItem(m_devMenuHwnd, kDevSwitchTeamCommand),
        m_team == kTeamRed ? L"Change Team (Red)" : L"Change Team (Blue)");
}

void GameWindow::sendScores() {
    char line[64];
    sprintf_s(line, "S %d %d\n", m_blueScore, m_redScore);
    sendNetLine(line);
}

void GameWindow::sendTeamState() {
    char line[64];
    sprintf_s(line, "T %d %d\n", m_playerId, m_team);
    sendNetLine(line);
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (!m_remoteLive[i] || m_remoteTeam[i] < 0) {
            continue;
        }
        sprintf_s(line, "T %d %d\n", m_remoteId[i], m_remoteTeam[i]);
        sendNetLine(line);
    }
    sprintf_s(line, "M %u\n", m_worldSeed);
    sendNetLine(line);
    sprintf_s(line, "R %d\n", m_weather);
    sendNetLine(line);
    sendScores();
}

void GameWindow::beginRound(unsigned seed) {
    m_worldSeed = seed == 0 ? 1u : seed;
    m_blueScore = 0;
    m_redScore = 0;
    m_matchLeft = kMatchSeconds;
    m_zombieRound = 1;
    m_deaths = 0;
    m_canRevive = false;
    m_lastHitHead = false;
    m_winTeam = -1;
    m_winTimer = 0.0f;
    m_roundLocked = false;
    m_killNoticeTime = 0.0f;
    m_reviveTime = 0.0f;
    m_reviveRemote = -1;
    m_reviveDummy = -1;
    startCountdown();
    terrainSetSeed(m_worldSeed);
    uploadTerrain();
    if (m_hosting || m_sockets[0] == INVALID_SOCKET) {
        rollWeather();
    } else {
        applyWeather(m_weather);
    }
    uploadScenery();
    m_blocks.clear();
    m_scorchCount = 0;
    m_streakKills = 0;
    m_mortarReady = false;
    m_mortarAiming = false;
    m_mortarInbound = false;
    m_mortarFromLocal = false;
    m_mortarWait = 0.0f;
    m_mortarDropped = 0;
    m_jetLive = false;
    m_jetTime = 0.0f;
    stopSound(L"jet");
    m_gasReady = false;
    m_gasAiming = false;
    m_gasInbound = false;
    m_gasFromLocal = false;
    m_gasWait = 0.0f;
    m_gasShellLive = false;
    m_gasJetLive = false;
    m_gasJetTime = 0.0f;
    m_gasHurtTime = 0.0f;
    m_canCount = 0;
    stopSound(L"gasjet");
    for (int i = 0; i < kGasCanMax; ++i) {
        m_canLive[i] = false;
    }
    for (int i = 0; i < kGasCloudMax; ++i) {
        m_cloudLive[i] = false;
    }
    for (int i = 0; i < kDummyMax; ++i) {
        m_dummyLive[i] = false;
        m_dummyHealth[i] = 0.0f;
        m_dummyGasTime[i] = 0.0f;
        m_dummyFireTime[i] = 0.0f;
        m_dummyDeathTime[i] = 0.0f;
        m_dummyRevivable[i] = false;
        m_zombieAttackWait[i] = 0.0f;
        m_zombieStuck[i] = 0.0f;
    }
    m_zombieSlow = 0.0f;
    m_zombieSpawned = 0;
    m_zombieRoundTime = 0.0f;
    for (int i = 0; i < kWeaponCount; ++i) {
        m_weaponPacked[i] = false;
        m_weaponPapLevel[i] = 0;
    }
    m_zombiePoints = 0;
    m_papUses = 0;
    m_fireReady = false;
    m_fireAiming = false;
    m_fireInbound = false;
    m_fireFromLocal = false;
    m_fireWait = 0.0f;
    m_fireShellLive = false;
    m_fireJetLive = false;
    m_fireJetTime = 0.0f;
    m_fireHurtTime = 0.0f;
    stopSound(L"firejet");
    for (int i = 0; i < kFireZoneMax; ++i) {
        m_fireLive[i] = false;
    }
    m_quietTime = 0.0f;
    if (m_birdsLive) {
        stopSound(L"birds");
        m_birdsLive = false;
        m_birdsGain = 0.0f;
    }
    for (int i = 0; i < kMaxRemotes; ++i) {
        wchar_t alias[16] = {};
        swprintf_s(alias, L"rwalk%d", i);
        stopSound(alias);
        swprintf_s(alias, L"rdig%d", i);
        stopSound(alias);
        m_remoteWalkLive[i] = false;
        m_remoteDigLive[i] = false;
    }
    m_unstuckWarn = 0.0f;
    m_stillTime = 0.0f;
    m_feedCount = 0;
    for (int i = 0; i < 6; ++i) {
        m_feedLife[i] = 0.0f;
    }
    for (int i = 0; i < 6; ++i) {
        m_mortarShotLive[i] = false;
        m_mortarShellLive[i] = false;
    }
    for (int i = 0; i < 12; ++i) {
        m_shotLive[i] = false;
    }
    for (int i = 0; i < 8; ++i) {
        m_nadeLive[i] = false;
    }
    respawnPlayer();
    if (m_zombies) {
        m_matchLeft = 0.0f;
        m_zombieStartSound = true;
        startZombieRound();
    }
    if (m_hosting) {
        char line[64];
        sprintf_s(line, "M %u\n", m_worldSeed);
        sendNetLine(line);
        sprintf_s(line, "R %d\n", m_weather);
        sendNetLine(line);
        sendScores();
    }
}

void GameWindow::rollWeather() {
    unsigned roll = 0;
    rand_s(&roll);
    const unsigned pick = roll % 100u;
    int weather = kWeatherClear;
    if (m_zombies) {
        weather = (pick & 1u) ? kWeatherRain : kWeatherFog;
    } else if (pick >= 85u) {
        weather = kWeatherRain;
    } else if (pick >= 70u) {
        weather = kWeatherFog;
    }
    applyWeather(weather);
}

void GameWindow::applyWeather(int weather) {
    if (weather < kWeatherClear || weather > kWeatherRain) {
        weather = kWeatherClear;
    }
    if (m_zombies && weather == kWeatherClear) {
        weather = kWeatherFog;
    }
    const bool changed = m_weather != weather;
    m_weather = weather;
    if (changed) {
        scenerySetWeather(m_weather);
        uploadScenery();
        stopSound(L"rain");
        stopSound(L"crow");
        if (m_weather == kWeatherRain) {
            playSoundFile(L"dragon-studio-relaxing-rain-444802.mp3", L"rain", true, 0, m_playerX, m_playerY, m_playerZ, true, 0.07f);
            for (int i = 0; i < kRainCount; ++i) {
                m_rainX[i] = m_playerX + (static_cast<float>((i * 37) % 100) / 100.0f - 0.5f) * 28.0f;
                m_rainY[i] = m_playerY + 2.0f + static_cast<float>((i * 17) % 80) / 10.0f;
                m_rainZ[i] = m_playerZ + (static_cast<float>((i * 53) % 100) / 100.0f - 0.5f) * 28.0f;
            }
        }
        unsigned wait = 0;
        rand_s(&wait);
        m_crowWait = 60.0f + static_cast<float>(wait % 21u);
    }
    if (m_hosting) {
        char line[32];
        sprintf_s(line, "R %d\n", m_weather);
        sendNetLine(line);
    }
}

void GameWindow::updateWeather(float dt) {
    if (m_weather == kWeatherRain) {
        setSoundVolume(L"rain", 0, m_playerX, m_playerY, m_playerZ, true, 0.07f);
        for (int i = 0; i < kRainCount; ++i) {
            m_rainY[i] -= dt * (9.5f + static_cast<float>(i % 5));
            const float dx = m_rainX[i] - m_playerX;
            const float dz = m_rainZ[i] - m_playerZ;
            if (m_rainY[i] < m_playerY - 1.0f || dx * dx + dz * dz > 196.0f) {
                m_rainX[i] = m_playerX + (static_cast<float>((i * 37 + static_cast<int>(m_matchLeft * 10.0f)) % 100) / 100.0f - 0.5f) * 28.0f;
                m_rainY[i] = m_playerY + 8.0f + static_cast<float>(i % 7);
                m_rainZ[i] = m_playerZ + (static_cast<float>((i * 53 + static_cast<int>(m_matchLeft * 7.0f)) % 100) / 100.0f - 0.5f) * 28.0f;
            }
        }
    }
    if (m_weather == kWeatherFog && m_screen == GameScreen::Playing) {
        m_crowWait -= dt;
        if (m_crowWait <= 0.0f) {
            playSoundFile(L"u_a4gfvwagf1-crow-sound-effect-hd-336784.mp3", L"crow", false, 0, m_playerX, m_playerY, m_playerZ, true, 0.10f);
            unsigned wait = 0;
            rand_s(&wait);
            m_crowWait = 60.0f + static_cast<float>(wait % 21u);
        }
    }
}

void GameWindow::writeRain() {
    m_rainCount = 0;
    if (m_weather != kWeatherRain || !m_rainVB) {
        return;
    }
    Vertex drops[kRainCount * 6];
    unsigned count = 0;
    for (int i = 0; i < kRainCount; ++i) {
        const float x = m_rainX[i];
        const float y = m_rainY[i];
        const float z = m_rainZ[i];
        const float w = 0.012f;
        drops[count++] = {x - w, y, z, 0.62f, 0.66f, 0.72f};
        drops[count++] = {x + w, y, z, 0.62f, 0.66f, 0.72f};
        drops[count++] = {x, y - 0.16f, z + w, 0.50f, 0.54f, 0.60f};
        drops[count++] = {x, y, z - w, 0.62f, 0.66f, 0.72f};
        drops[count++] = {x, y, z + w, 0.62f, 0.66f, 0.72f};
        drops[count++] = {x + w, y - 0.16f, z, 0.50f, 0.54f, 0.60f};
    }
    m_rainCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_rainVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, drops, sizeof(Vertex) * count);
        m_context->Unmap(m_rainVB.Get(), 0);
    }
}

void GameWindow::finishMatch() {
    if (m_roundLocked) {
        return;
    }
    if (m_blueScore > m_redScore) {
        m_winTeam = kTeamBlue;
    } else if (m_redScore > m_blueScore) {
        m_winTeam = kTeamRed;
    } else {
        m_winTeam = -2;
    }
    m_winTimer = kWinScreenSeconds;
    m_roundLocked = true;
    m_matchLeft = 0.0f;
    m_countdown = 0.0f;
    m_goTime = 0.0f;
    m_reviveTime = 0.0f;
    if (m_hosting) {
        char line[32];
        sprintf_s(line, "W %d\n", m_winTeam);
        sendNetLine(line);
        sendScores();
    }
}

void GameWindow::sendReviveState() {
    char line[48];
    sprintf_s(line, "V %d %d\n", m_playerId, m_canRevive ? 1 : 0);
    sendNetLine(line);
}

void GameWindow::reviveLocal() {
    if (!m_dead || !m_canRevive) {
        return;
    }
    m_dead = false;
    m_canRevive = false;
    m_health = 50.0f;
    m_hurtAge = 0.0f;
    m_deathTime = 0.0f;
    m_legSlow = 0.0f;
    sendReviveState();
    if (m_hwnd && GetForegroundWindow() == m_hwnd) {
        setMouseLock(true);
        syncMenuCursor();
    }
}

void GameWindow::tryRevive() {
    updateRevive(0.0f, true);
}

void GameWindow::updateRevive(float dt, bool holding) {
    const float rangeSq = 100.0f;
    int bestRemote = -1;
    int bestDummy = -1;
    float bestDist = rangeSq;
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (!m_remoteLive[i] || m_remoteHealth[i] > 0.0f || !m_remoteRevivable[i] || !remoteIsTeammate(i)) {
            continue;
        }
        const float dx = m_remoteX[i] - m_playerX;
        const float dy = m_remoteY[i] - m_playerY;
        const float dz = m_remoteZ[i] - m_playerZ;
        const float dist = dx * dx + dy * dy + dz * dz;
        if (dist <= bestDist) {
            bestDist = dist;
            bestRemote = i;
            bestDummy = -1;
        }
    }
    for (int i = 0; i < kDummyMax; ++i) {
        if (!m_dummyLive[i] || m_dummyHealth[i] > 0.0f || !m_dummyRevivable[i] || !dummyIsTeammate(i)) {
            continue;
        }
        const float dx = m_dummyX[i] - m_playerX;
        const float dy = m_dummyY[i] - m_playerY;
        const float dz = m_dummyZ[i] - m_playerZ;
        const float dist = dx * dx + dy * dy + dz * dz;
        if (dist <= bestDist) {
            bestDist = dist;
            bestDummy = i;
            bestRemote = -1;
        }
    }
    if (!holding || (bestRemote < 0 && bestDummy < 0)) {
        m_reviveTime = 0.0f;
        m_reviveRemote = -1;
        m_reviveDummy = -1;
        return;
    }
    if (bestRemote != m_reviveRemote || bestDummy != m_reviveDummy) {
        m_reviveTime = 0.0f;
        m_reviveRemote = bestRemote;
        m_reviveDummy = bestDummy;
    }
    m_reviveTime += dt;
    if (m_reviveTime >= kReviveSeconds) {
        finishRevive();
    }
}

void GameWindow::finishRevive() {
    if (m_reviveDummy >= 0 && m_reviveDummy < kDummyMax && m_dummyLive[m_reviveDummy] && m_dummyRevivable[m_reviveDummy]) {
        m_dummyHealth[m_reviveDummy] = 50.0f;
        m_dummyRevivable[m_reviveDummy] = false;
        m_dummyDeathTime[m_reviveDummy] = 0.0f;
    } else if (m_reviveRemote >= 0 && m_reviveRemote < kMaxRemotes && m_remoteLive[m_reviveRemote] && m_remoteRevivable[m_reviveRemote]) {
        char line[48];
        sprintf_s(line, "Z %d %d\n", m_playerId, m_remoteId[m_reviveRemote]);
        sendNetLine(line);
        m_remoteHealth[m_reviveRemote] = 50.0f;
        m_remoteRevivable[m_reviveRemote] = false;
    }
    m_reviveTime = 0.0f;
    m_reviveRemote = -1;
    m_reviveDummy = -1;
}

bool GameWindow::matchFrozen() const {
    return m_roundLocked || m_countdown > 0.0f;
}

void GameWindow::startCountdown() {
    m_countdown = kCountdownSeconds;
    m_goTime = 0.0f;
    if (m_hosting) {
        char line[32];
        sprintf_s(line, "C %.2f\n", m_countdown);
        sendNetLine(line);
    }
}

void GameWindow::restartMatch() {
    unsigned seed = 1;
    rand_s(&seed);
    m_winTimer = 0.0f;
    m_roundLocked = false;
    beginRound(seed);
}

const char* killWeaponName(int weapon) {
    if (weapon >= 0 && weapon < kWeaponCount) {
        return weaponDef(weapon).name;
    }
    if (weapon == 16) {
        return "MORTAR";
    }
    if (weapon == 17) {
        return "GAS";
    }
    if (weapon == 18) {
        return "FIREBOMB";
    }
    if (weapon == 15) {
        return "GRENADE";
    }
    return "GUN";
}

const char* GameWindow::nameForId(int id) const {
    if (id == m_playerId && m_playerName[0] != '\0') {
        return m_playerName;
    }
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (m_remoteId[i] == id && m_remoteName[i][0] != '\0') {
            return m_remoteName[i];
        }
    }
    if (id >= kDummyIdBase && id < kDummyIdBase + kDummyMax) {
        return "DUMMY";
    }
    return "PLAYER";
}

int GameWindow::teamForId(int id) const {
    if (id == m_playerId) {
        return m_team;
    }
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (m_remoteLive[i] && m_remoteId[i] == id) {
            return m_remoteTeam[i];
        }
    }
    if (id >= kDummyIdBase && id < kDummyIdBase + kDummyMax) {
        return m_dummyTeamOf[id - kDummyIdBase];
    }
    return kTeamBlue;
}

void GameWindow::pushKillFeed(int killerId, int victimId, int weapon) {
    if (m_feedCount >= 6) {
        for (int i = 1; i < 6; ++i) {
            m_feedKiller[i - 1] = m_feedKiller[i];
            m_feedVictim[i - 1] = m_feedVictim[i];
            m_feedWeapon[i - 1] = m_feedWeapon[i];
            m_feedLife[i - 1] = m_feedLife[i];
        }
        m_feedCount = 5;
    }
    m_feedKiller[m_feedCount] = killerId;
    m_feedVictim[m_feedCount] = victimId;
    m_feedWeapon[m_feedCount] = weapon;
    m_feedLife[m_feedCount] = 7.0f;
    ++m_feedCount;
}

void GameWindow::noteKill(int victimId, int weapon) {
    pushKillFeed(m_playerId, victimId, weapon);
    const bool dummyTeam = victimId >= kDummyIdBase && victimId < kDummyIdBase + kDummyMax && dummyIsTeammate(victimId - kDummyIdBase);
    if (!idIsTeammate(victimId) && !dummyTeam) {
        strncpy_s(m_killNotice, nameForId(victimId), _TRUNCATE);
        m_killNoticeTime = 3.0f;
    }
    char line[64];
    sprintf_s(line, "Q %d %d %d\n", m_playerId, victimId, weapon);
    sendNetLine(line);
}

void GameWindow::updateKillFeed(float dt) {
    int write = 0;
    for (int i = 0; i < m_feedCount; ++i) {
        m_feedLife[i] -= dt;
        if (m_feedLife[i] <= 0.0f) {
            continue;
        }
        m_feedKiller[write] = m_feedKiller[i];
        m_feedVictim[write] = m_feedVictim[i];
        m_feedWeapon[write] = m_feedWeapon[i];
        m_feedLife[write] = m_feedLife[i];
        ++write;
    }
    m_feedCount = write;
    if (m_killNoticeTime > 0.0f) {
        m_killNoticeTime -= dt;
        if (m_killNoticeTime < 0.0f) {
            m_killNoticeTime = 0.0f;
        }
    }
}

void GameWindow::awardTeamKill() {
    if (m_roundLocked) {
        return;
    }
    if (!m_hosting) {
        bool connected = false;
        for (int i = 0; i < kMaxPeers; ++i) {
            if (m_sockets[i] != INVALID_SOCKET) {
                connected = true;
                break;
            }
        }
        if (connected) {
            char line[48];
            sprintf_s(line, "K %d\n", m_playerId);
            sendNetLine(line);
            return;
        }
    }
    if (m_team == kTeamRed) {
        m_redScore += kKillPoints;
    } else {
        m_blueScore += kKillPoints;
    }
    sendScores();
}

void GameWindow::refillExpendables() {
    for (int i = 0; i < 6; ++i) {
        if (m_hotbarId[i] == 2) {
            m_hotbarCount[i] = 3;
        } else if (m_hotbarId[i] == 5) {
            m_hotbarCount[i] = 4;
        }
    }
    refillMagazines();
}

void GameWindow::useBandage() {
    if (m_hotbarCount[m_hotbar] <= 0 || m_health >= 100.0f || m_health <= 0.0f) {
        return;
    }
    m_health += 15.0f;
    if (m_health > 100.0f) {
        m_health = 100.0f;
    }
    --m_hotbarCount[m_hotbar];
}

void GameWindow::throwGrenade() {
    if (m_hotbarId[m_hotbar] != 2 || m_hotbarCount[m_hotbar] <= 0) {
        return;
    }

    int slot = -1;
    for (int i = 0; i < 8; ++i) {
        if (!m_nadeLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return;
    }

    float nadePitch = m_pitch + m_recoilPitch;
    if (nadePitch > 1.15f) {
        nadePitch = 1.15f;
    }
    const float pitchSin = std::sin(nadePitch);
    const float pitchCos = std::cos(nadePitch);
    const float yawSin = std::sin(m_yaw + m_recoilYaw);
    const float yawCos = std::cos(m_yaw + m_recoilYaw);
    m_nadeLive[slot] = true;
    m_nadeX[slot] = m_playerX + yawSin * 0.6f;
    m_nadeY[slot] = m_playerY + playerHeight() * 0.7f;
    m_nadeZ[slot] = m_playerZ + yawCos * 0.6f;
    m_nadeVX[slot] = yawSin * pitchCos * 12.0f;
    m_nadeVY[slot] = pitchSin * 12.0f + 3.2f;
    m_nadeVZ[slot] = yawCos * pitchCos * 12.0f;
    m_nadeFuse[slot] = 5.0f;
    m_nadeArmed[slot] = false;
    m_nadeLanded[slot] = false;
    --m_hotbarCount[m_hotbar];
}

void GameWindow::updateGrenades(float dt) {
    for (int i = 0; i < 8; ++i) {
        if (!m_nadeLive[i]) {
            continue;
        }
        m_nadeVY[i] -= kGravity * dt;
        const float prevX = m_nadeX[i];
        const float prevY = m_nadeY[i];
        const float prevZ = m_nadeZ[i];
        m_nadeX[i] += m_nadeVX[i] * dt;
        m_nadeY[i] += m_nadeVY[i] * dt;
        m_nadeZ[i] += m_nadeVZ[i] * dt;
        const float nadeRadius = 0.11f;
        const bool hitNow = sceneryBlocksShot(m_nadeX[i], m_nadeY[i], m_nadeZ[i]) ||
                            sceneryBlocksShot(m_nadeX[i] + nadeRadius, m_nadeY[i], m_nadeZ[i]) ||
                            sceneryBlocksShot(m_nadeX[i] - nadeRadius, m_nadeY[i], m_nadeZ[i]) ||
                            sceneryBlocksShot(m_nadeX[i], m_nadeY[i], m_nadeZ[i] + nadeRadius) ||
                            sceneryBlocksShot(m_nadeX[i], m_nadeY[i], m_nadeZ[i] - nadeRadius) ||
                            sceneryBlocksShot(m_nadeX[i], m_nadeY[i] + nadeRadius, m_nadeZ[i]);
        if (hitNow) {
            const bool hitVertical = sceneryBlocksShot(m_nadeX[i], prevY, m_nadeZ[i]) ||
                                     sceneryBlocksShot(m_nadeX[i], prevY + nadeRadius, m_nadeZ[i]);
            const bool hitX = sceneryBlocksShot(prevX, m_nadeY[i], m_nadeZ[i]) ||
                              sceneryBlocksShot(prevX + nadeRadius, m_nadeY[i], m_nadeZ[i]) ||
                              sceneryBlocksShot(prevX - nadeRadius, m_nadeY[i], m_nadeZ[i]);
            const bool hitZ = sceneryBlocksShot(m_nadeX[i], m_nadeY[i], prevZ) ||
                              sceneryBlocksShot(m_nadeX[i], m_nadeY[i], prevZ + nadeRadius) ||
                              sceneryBlocksShot(m_nadeX[i], m_nadeY[i], prevZ - nadeRadius);
            if (hitVertical) {
                m_nadeY[i] = prevY;
                m_nadeVY[i] = -m_nadeVY[i] * 0.32f;
            }
            if (hitX) {
                m_nadeX[i] = prevX;
                m_nadeVX[i] = -m_nadeVX[i] * 0.40f;
            }
            if (hitZ) {
                m_nadeZ[i] = prevZ;
                m_nadeVZ[i] = -m_nadeVZ[i] * 0.40f;
            }
            if (sceneryBlocksShot(m_nadeX[i], m_nadeY[i], m_nadeZ[i])) {
                m_nadeX[i] = prevX;
                m_nadeY[i] = prevY;
                m_nadeZ[i] = prevZ;
                m_nadeVX[i] *= -0.40f;
                m_nadeVY[i] *= -0.32f;
                m_nadeVZ[i] *= -0.40f;
            }
        }
        m_nadeFuse[i] -= dt;
        if (m_nadeFuse[i] < 4.85f) {
            m_nadeArmed[i] = true;
        }

        float groundHeight = 0.0f;
        const bool groundHit = standAt(m_nadeX[i], m_nadeZ[i], m_nadeY[i] + 0.4f, groundHeight);
        const bool nearGround = groundHit && m_nadeY[i] <= groundHeight + 0.20f;
        if (m_nadeArmed[i] && nearGround) {
            m_nadeY[i] = groundHeight + 0.12f;
            if (m_nadeVY[i] < -1.2f) {
                m_nadeVY[i] = -m_nadeVY[i] * 0.32f;
            } else {
                m_nadeVY[i] = 0.0f;
            }
            float leftH = 0.0f, rightH = 0.0f, backH = 0.0f, frontH = 0.0f;
            const bool leftHit = standAt(m_nadeX[i] - 0.18f, m_nadeZ[i], m_nadeY[i] + 0.4f, leftH);
            const bool rightHit = standAt(m_nadeX[i] + 0.18f, m_nadeZ[i], m_nadeY[i] + 0.4f, rightH);
            const bool backHit = standAt(m_nadeX[i], m_nadeZ[i] - 0.18f, m_nadeY[i] + 0.4f, backH);
            const bool frontHit = standAt(m_nadeX[i], m_nadeZ[i] + 0.18f, m_nadeY[i] + 0.4f, frontH);
            if (leftHit && rightHit) {
                m_nadeVX[i] += (leftH - rightH) * 8.0f * dt;
            }
            if (backHit && frontHit) {
                m_nadeVZ[i] += (backH - frontH) * 8.0f * dt;
            }
            m_nadeVX[i] *= 0.985f;
            m_nadeVZ[i] *= 0.985f;
            if (!m_nadeLanded[i]) {
                playSoundFile(L"grenade landing.mp3", L"land", false, 0, m_nadeX[i], m_nadeY[i], m_nadeZ[i], true);
                sendWorldSound(4, m_nadeX[i], m_nadeY[i], m_nadeZ[i]);
                m_nadeLanded[i] = true;
            }
        }
        if (m_nadeFuse[i] <= 0.0f || m_nadeY[i] < -40.0f) {
            const float blastY = groundHit ? groundHeight : m_nadeY[i];
            terrainExplode(m_nadeX[i], blastY, m_nadeZ[i], 2.0f, 64.0f);
            destroyBlocksNear(m_nadeX[i], blastY, m_nadeZ[i], 2.0f);
            sendWorldEvent(1, m_nadeX[i], blastY, m_nadeZ[i]);
            const float blastDx = m_playerX - m_nadeX[i];
            const float blastDy = (m_playerY + 0.5f) - blastY;
            const float blastDz = m_playerZ - m_nadeZ[i];
            const float blastDist = std::sqrt(blastDx * blastDx + blastDy * blastDy + blastDz * blastDz);
            if (blastDist < 4.0f) {
                hurtPlayer(55.0f * (1.0f - blastDist / 4.0f));
            }
            for (int dummy = 0; dummy < kDummyMax; ++dummy) {
                if (!m_dummyLive[dummy] || m_dummyHealth[dummy] <= 0.0f) {
                    continue;
                }
                const float dx = m_dummyX[dummy] - m_nadeX[i];
                const float dy = (m_dummyY[dummy] + 0.5f) - blastY;
                const float dz = m_dummyZ[dummy] - m_nadeZ[i];
                const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (dist < 4.0f) {
                    hurtDummy(dummy, 55.0f * (1.0f - dist / 4.0f), 15);
                }
            }
            spawnBlast(m_nadeX[i], blastY + 0.2f, m_nadeZ[i]);
            playSoundFile(L"granade_entity_explosion.mp3", L"boom", false, 0, m_nadeX[i], m_nadeY[i], m_nadeZ[i], true);
            sendWorldSound(3, m_nadeX[i], blastY, m_nadeZ[i]);
            m_nadeLive[i] = false;
        }
    }
}

int GameWindow::spawnShot(int owner, float x, float y, float z, float vx, float vy, float vz) {
    int slot = -1;
    for (int i = 0; i < 12; ++i) {
        if (!m_shotLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return -1;
    }
    m_shotLive[slot] = true;
    m_shotOwner[slot] = owner;
    m_shotX[slot] = x;
    m_shotY[slot] = y;
    m_shotZ[slot] = z;
    m_shotVX[slot] = vx;
    m_shotVY[slot] = vy;
    m_shotVZ[slot] = vz;
    m_shotLife[slot] = 2.5f;
    return slot;
}

bool GameWindow::segmentHitsPlayer(float x0, float y0, float z0, float x1, float y1, float z1, float px, float py, float pz, float yaw, float heightScale, int& part, float& hitX, float& hitY, float& hitZ) const {
    const float yawCos = std::cos(yaw);
    const float yawSin = std::sin(yaw);
    auto toLocal = [&](float wx, float wy, float wz, float& lx, float& ly, float& lz) {
        const float dx = wx - px;
        const float dz = wz - pz;
        lx = dx * yawCos - dz * yawSin;
        lz = dx * yawSin + dz * yawCos;
        ly = heightScale > 0.001f ? (wy - py) / heightScale : (wy - py);
    };
    float lx0, ly0, lz0, lx1, ly1, lz1;
    toLocal(x0, y0, z0, lx0, ly0, lz0);
    toLocal(x1, y1, z1, lx1, ly1, lz1);
    const float dx = lx1 - lx0;
    const float dy = ly1 - ly0;
    const float dz = lz1 - lz0;

    auto segmentAabbT = [&](float minX, float minY, float minZ, float maxX, float maxY, float maxZ) {
        float tmin = 0.0f;
        float tmax = 1.0f;
        auto clip = [&](float origin, float delta, float minBound, float maxBound) {
            if (std::fabs(delta) < 0.00001f) {
                return origin >= minBound && origin <= maxBound;
            }
            float t1 = (minBound - origin) / delta;
            float t2 = (maxBound - origin) / delta;
            if (t1 > t2) {
                const float swap = t1;
                t1 = t2;
                t2 = swap;
            }
            if (t1 > tmin) {
                tmin = t1;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            return tmin <= tmax;
        };
        if (!clip(lx0, dx, minX, maxX) || !clip(ly0, dy, minY, maxY) || !clip(lz0, dz, minZ, maxZ)) {
            return -1.0f;
        }
        return tmin;
    };
    auto segmentSphereT = [&](float cx, float cy, float cz, float radius) {
        const float ox = lx0 - cx;
        const float oy = ly0 - cy;
        const float oz = lz0 - cz;
        const float a = dx * dx + dy * dy + dz * dz;
        const float b = 2.0f * (ox * dx + oy * dy + oz * dz);
        const float c = ox * ox + oy * oy + oz * oz - radius * radius;
        if (a < 0.0000001f) {
            return c <= 0.0f ? 0.0f : -1.0f;
        }
        const float disc = b * b - 4.0f * a * c;
        if (disc < 0.0f) {
            return -1.0f;
        }
        const float root = std::sqrt(disc);
        float t = (-b - root) / (2.0f * a);
        if (t < 0.0f) {
            t = (-b + root) / (2.0f * a);
        }
        if (t < 0.0f || t > 1.0f) {
            return -1.0f;
        }
        return t;
    };

    float bestT = 2.0f;
    int bestPart = 0;
    auto consider = [&](float t, int hitPart) {
        if (t >= 0.0f && t < bestT) {
            bestT = t;
            bestPart = hitPart;
        }
    };
    consider(segmentSphereT(0.0f, 0.92f, 0.01f, 0.13f), 1);
    consider(segmentAabbT(-0.20f, 0.48f, -0.16f, 0.20f, 0.84f, 0.16f), 0);
    consider(segmentAabbT(-0.28f, 0.40f, -0.10f, -0.14f, 0.78f, 0.10f), 0);
    consider(segmentAabbT(0.14f, 0.40f, -0.10f, 0.28f, 0.78f, 0.10f), 0);
    consider(segmentAabbT(-0.18f, 0.00f, -0.12f, -0.02f, 0.50f, 0.14f), 2);
    consider(segmentAabbT(0.02f, 0.00f, -0.12f, 0.18f, 0.50f, 0.14f), 2);
    if (bestT > 1.0f) {
        return false;
    }
    const float localX = lx0 + dx * bestT;
    const float localY = ly0 + dy * bestT;
    const float localZ = lz0 + dz * bestT;
    hitX = px + localX * yawCos + localZ * yawSin;
    hitY = py + localY * heightScale;
    hitZ = pz - localX * yawSin + localZ * yawCos;
    part = bestPart;
    return true;
}

void GameWindow::updateShots(float dt) {
    if (m_bolt > 0.0f) {
        m_bolt -= dt;
    }
    updateReload(dt);
    for (int i = 0; i < 8; ++i) {
        if (!m_remoteAutoLive[i]) {
            continue;
        }
        m_remoteAutoTime[i] -= dt;
        if (m_remoteAutoTime[i] <= 0.0f || !m_remoteLive[i]) {
            wchar_t alias[16] = {};
            swprintf_s(alias, L"rauto%d", i);
            stopSound(alias);
            m_remoteAutoLive[i] = false;
            m_remoteAutoTime[i] = 0.0f;
        }
    }
    for (int i = 0; i < 12; ++i) {
        if (!m_shotLive[i]) {
            continue;
        }
        const float oldX = m_shotX[i];
        const float oldY = m_shotY[i];
        const float oldZ = m_shotZ[i];
        m_shotVY[i] -= 1.5f * dt;
        m_shotX[i] += m_shotVX[i] * dt;
        m_shotY[i] += m_shotVY[i] * dt;
        m_shotZ[i] += m_shotVZ[i] * dt;
        m_shotLife[i] -= dt;
        float groundHeight = 0.0f;
        const bool groundHit = groundAt(m_shotX[i], m_shotZ[i], groundHeight);
        bool hitBlock = false;
        for (const PlaceBlock& block : m_blocks) {
            if (pointInBlock(block, m_shotX[i], m_shotY[i], m_shotZ[i])) {
                hitBlock = true;
                break;
            }
        }
        if (!hitBlock && sceneryBlocksShot(m_shotX[i], m_shotY[i], m_shotZ[i])) {
            hitBlock = true;
        }
        bool hitPlayer = false;
        if (m_shotOwner[i] == m_playerId) {
            for (int remote = 0; remote < kMaxRemotes; ++remote) {
                if (!m_remoteLive[remote] || m_remoteId[remote] == m_playerId || m_remoteHealth[remote] <= 0.0f || remoteIsTeammate(remote)) {
                    continue;
                }
                int part = 0;
                float hitX = m_shotX[i];
                float hitY = m_shotY[i];
                float hitZ = m_shotZ[i];
                if (segmentHitsPlayer(oldX, oldY, oldZ, m_shotX[i], m_shotY[i], m_shotZ[i], m_remoteX[remote], m_remoteY[remote], m_remoteZ[remote], m_remoteYaw[remote], 1.0f, part, hitX, hitY, hitZ)) {
                    applyShotHit(remote, part, hitX, hitY, hitZ, false);
                    hitPlayer = true;
                    break;
                }
            }
            if (!hitPlayer) {
                for (int dummy = 0; dummy < kDummyMax; ++dummy) {
                    if (!m_dummyLive[dummy] || m_dummyHealth[dummy] <= 0.0f || dummyIsTeammate(dummy)) {
                        continue;
                    }
                    int part = 0;
                    float hitX = m_shotX[i];
                    float hitY = m_shotY[i];
                    float hitZ = m_shotZ[i];
                    if (segmentHitsPlayer(oldX, oldY, oldZ, m_shotX[i], m_shotY[i], m_shotZ[i], m_dummyX[dummy], m_dummyY[dummy], m_dummyZ[dummy], m_dummyYaw[dummy], 1.0f, part, hitX, hitY, hitZ)) {
                        applyDummyHit(dummy, part, hitX, hitY, hitZ, false);
                        hitPlayer = true;
                        break;
                    }
                }
            }
        }
        if (m_shotLife[i] <= 0.0f || m_shotY[i] < -40.0f || hitBlock || hitPlayer || (groundHit && m_shotY[i] <= groundHeight)) {
            m_shotLive[i] = false;
            m_shotOwner[i] = 0;
        }
    }
}

void GameWindow::writeGrenades() {
    Vertex verts[1024];
    unsigned count = 0;
    auto tri = [&](float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2, float r, float g, float b) {
        if (count + 3 > 1024) {
            return;
        }
        verts[count++] = {x0, y0, z0, r, g, b};
        verts[count++] = {x1, y1, z1, r, g, b};
        verts[count++] = {x2, y2, z2, r, g, b};
    };
    auto ball = [&](float x, float y, float z, float s, float r, float g, float b) {
        tri(x, y + s, z, x + s, y, z, x, y, z + s, r, g, b);
        tri(x, y + s, z, x, y, z + s, x - s, y, z, r, g, b);
        tri(x, y + s, z, x - s, y, z, x, y, z - s, r, g, b);
        tri(x, y + s, z, x, y, z - s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x, y, z + s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x - s, y, z, x, y, z + s, r, g, b);
        tri(x, y - s, z, x, y, z - s, x - s, y, z, r, g, b);
        tri(x, y - s, z, x + s, y, z, x, y, z - s, r, g, b);
    };
    for (int i = 0; i < 8; ++i) {
        if (!m_nadeLive[i]) {
            continue;
        }
        const float x = m_nadeX[i];
        const float y = m_nadeY[i];
        const float z = m_nadeZ[i];
        ball(x, y, z, 0.12f, 0.18f, 0.22f, 0.16f);
    }

    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    const float handX = m_playerX + yawCos * 0.28f + yawSin * 0.18f;
    const float handY = m_playerY + playerHeight() * 0.58f;
    const float handZ = m_playerZ - yawSin * 0.28f + yawCos * 0.18f;
    if (m_hotbarId[m_hotbar] == 2 && m_hotbarCount[m_hotbar] > 0) {
        ball(handX, handY, handZ, 0.10f, 0.18f, 0.28f, 0.16f);
    }
    if (m_hotbarId[m_hotbar] == 3) {
        const float tipX = handX + yawSin * 0.55f;
        const float tipZ = handZ + yawCos * 0.55f;
        tri(handX, handY, handZ, tipX, handY - 0.02f, tipZ, tipX + yawCos * 0.08f, handY - 0.08f, tipZ - yawSin * 0.08f, 0.45f, 0.32f, 0.16f);
        tri(tipX, handY - 0.02f, tipZ, tipX + yawSin * 0.12f, handY - 0.10f, tipZ + yawCos * 0.12f, tipX - yawCos * 0.08f, handY - 0.08f, tipZ + yawSin * 0.08f, 0.55f, 0.56f, 0.58f);
    }
    if (m_hotbarId[m_hotbar] == 4) {
        const float hx = kBlockWidth * 0.12f;
        const float hy = kBlockHeight * 0.45f;
        const float hz = kBlockDepth * 0.12f;
        tri(handX - hx, handY + hy, handZ - hz, handX + hx, handY + hy, handZ - hz, handX + hx, handY + hy, handZ + hz, 0.62f, 0.48f, 0.28f);
        tri(handX - hx, handY + hy, handZ - hz, handX + hx, handY + hy, handZ + hz, handX - hx, handY + hy, handZ + hz, 0.62f, 0.48f, 0.28f);
        tri(handX - hx, handY - hy, handZ + hz, handX + hx, handY - hy, handZ + hz, handX + hx, handY + hy, handZ + hz, 0.50f, 0.36f, 0.20f);
        tri(handX - hx, handY - hy, handZ + hz, handX + hx, handY + hy, handZ + hz, handX - hx, handY + hy, handZ + hz, 0.50f, 0.36f, 0.20f);
    }
    if (m_hotbarId[m_hotbar] == 5 && m_hotbarCount[m_hotbar] > 0) {
        ball(handX, handY, handZ, 0.08f, 0.90f, 0.90f, 0.88f);
    }
    for (int i = 0; i < 12; ++i) {
        if (m_shotLive[i]) {
            ball(m_shotX[i], m_shotY[i], m_shotZ[i], 0.035f, 0.85f, 0.72f, 0.28f);
        }
    }
    for (int i = 0; i < 6; ++i) {
        if (m_mortarShellLive[i]) {
            ball(m_mortarShellX[i], m_mortarShellY[i], m_mortarShellZ[i], 0.18f, 0.16f, 0.16f, 0.14f);
        }
    }
    m_grenadeCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_grenadeVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts, sizeof(Vertex) * count);
        m_context->Unmap(m_grenadeVB.Get(), 0);
    }
}

void GameWindow::setSoundVolume(const wchar_t* alias, int category, float x, float y, float z, bool keepAudible, float gain) {
    const float dx = x - m_playerX;
    const float dy = y - m_playerY;
    const float dz = z - m_playerZ;
    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    float atten = 1.0f / (1.0f + dist * 0.14f);
    if (keepAudible && atten < 0.35f) {
        atten = 0.35f;
    }
    float categoryVol = static_cast<float>(m_volGeneral) / 100.0f;
    if (category == 1) {
        categoryVol *= static_cast<float>(m_volFirearms) / 100.0f;
    } else if (category == 2) {
        categoryVol *= static_cast<float>(m_volWalking) / 100.0f;
    }
    int volume = static_cast<int>(categoryVol * atten * gain * 1000.0f);
    if (volume < 0) {
        volume = 0;
    }
    if (volume > 1000) {
        volume = 1000;
    }
    wchar_t command[96] = {};
    swprintf_s(command, L"setaudio %s volume to %d", alias, volume);
    mciSendStringW(command, nullptr, 0, nullptr);
}

void GameWindow::playSoundFile(const wchar_t* file, const wchar_t* alias, bool loop, int category, float x, float y, float z, bool keepAudible, float gain) {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t* slash = wcsrchr(exe, L'\\');
    if (slash) {
        slash[1] = L'\0';
    }
    wchar_t path[MAX_PATH] = {};
    swprintf_s(path, L"%ssounds\\%s", exe, file);

    wchar_t command[512] = {};
    swprintf_s(command, L"close %s", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
    const wchar_t* mediaType = L"mpegvideo";
    const std::size_t fileLen = wcslen(file);
    if (fileLen >= 4 && _wcsicmp(file + fileLen - 4, L".wav") == 0) {
        mediaType = L"waveaudio";
    }
    swprintf_s(command, L"open \"%s\" type %s alias %s", path, mediaType, alias);
    if (mciSendStringW(command, nullptr, 0, nullptr) != 0) {
        return;
    }
    setSoundVolume(alias, category, x, y, z, keepAudible, gain);
    swprintf_s(command, loop ? L"play %s repeat" : L"play %s from 0", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
}

void GameWindow::openAudioView() {
    if (m_audioHwnd) {
        ShowWindow(m_audioHwnd, SW_SHOW);
        SetForegroundWindow(m_audioHwnd);
        syncMenuCursor();
        return;
    }

    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW audioClass{};
        audioClass.cbSize = sizeof(audioClass);
        audioClass.lpfnWndProc = &GameWindow::audioProc;
        audioClass.hInstance = m_instance;
        audioClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        audioClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        audioClass.lpszClassName = L"Project1AudioView";
        RegisterClassExW(&audioClass);
        registered = true;
    }

    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW,
        L"Project1AudioView",
        L"Audio",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 40,
        game.top + 60,
        380,
        240,
        m_hwnd,
        nullptr,
        m_instance,
        this);
    if (m_audioHwnd) {
        ShowWindow(m_audioHwnd, SW_SHOW);
    }
    syncMenuCursor();
}

LRESULT CALLBACK GameWindow::audioProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_audioHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleAudio(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleAudio(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        const wchar_t* labels[] = {L"General", L"Firearms", L"Walking"};
        const int values[] = {m_volGeneral, m_volFirearms, m_volWalking};
        for (int i = 0; i < 3; ++i) {
            CreateWindowExW(0, L"STATIC", labels[i], WS_CHILD | WS_VISIBLE, 16, 18 + i * 60, 90, 20, hwnd, nullptr, m_instance, nullptr);
            HWND slider = CreateWindowExW(
                0, TRACKBAR_CLASSW, L"",
                WS_CHILD | WS_VISIBLE | TBS_AUTOTICKS,
                110, 14 + i * 60, 230, 32,
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(4001 + i)),
                m_instance, nullptr);
            SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
            SendMessageW(slider, TBM_SETPOS, TRUE, values[i]);
        }
        return 0;
    }
    case WM_HSCROLL: {
        HWND slider = reinterpret_cast<HWND>(lp);
        const int id = GetDlgCtrlID(slider);
        const int pos = static_cast<int>(SendMessageW(slider, TBM_GETPOS, 0, 0));
        if (id == 4001) {
            m_volGeneral = pos;
        } else if (id == 4002) {
            m_volFirearms = pos;
        } else if (id == 4003) {
            m_volWalking = pos;
        }
        if (m_walkingSound) {
            setSoundVolume(L"walk", 2, m_playerX, m_playerY, m_playerZ, false);
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        syncMenuCursor();
        return 0;
    case WM_DESTROY:
        m_audioHwnd = nullptr;
        syncMenuCursor();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void GameWindow::openAimView() {
    if (m_aimHwnd) {
        ShowWindow(m_aimHwnd, SW_SHOW);
        SetForegroundWindow(m_aimHwnd);
        syncMenuCursor();
        return;
    }

    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW aimClass{};
        aimClass.cbSize = sizeof(aimClass);
        aimClass.lpfnWndProc = &GameWindow::aimProc;
        aimClass.hInstance = m_instance;
        aimClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        aimClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        aimClass.lpszClassName = L"Project1AimView";
        RegisterClassExW(&aimClass);
        registered = true;
    }

    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW,
        L"Project1AimView",
        L"Aim",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 40,
        game.top + 60,
        380,
        190,
        m_hwnd,
        nullptr,
        m_instance,
        this);
    if (m_aimHwnd) {
        ShowWindow(m_aimHwnd, SW_SHOW);
    }
    syncMenuCursor();
}

LRESULT CALLBACK GameWindow::aimProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_aimHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleAim(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleAim(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        const wchar_t* labels[] = {L"Scoped", L"Regular"};
        const int values[] = {m_aimScoped, m_aimRegular};
        for (int i = 0; i < 2; ++i) {
            CreateWindowExW(0, L"STATIC", labels[i], WS_CHILD | WS_VISIBLE, 16, 18 + i * 60, 90, 20, hwnd, nullptr, m_instance, nullptr);
            HWND slider = CreateWindowExW(
                0, TRACKBAR_CLASSW, L"",
                WS_CHILD | WS_VISIBLE | TBS_AUTOTICKS,
                110, 14 + i * 60, 230, 32,
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(4101 + i)),
                m_instance, nullptr);
            SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELPARAM(1, 100));
            SendMessageW(slider, TBM_SETPOS, TRUE, values[i]);
        }
        return 0;
    }
    case WM_HSCROLL: {
        HWND slider = reinterpret_cast<HWND>(lp);
        const int id = GetDlgCtrlID(slider);
        const int pos = static_cast<int>(SendMessageW(slider, TBM_GETPOS, 0, 0));
        if (id == 4101) {
            m_aimScoped = pos;
        } else if (id == 4102) {
            m_aimRegular = pos;
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        syncMenuCursor();
        return 0;
    case WM_DESTROY:
        m_aimHwnd = nullptr;
        syncMenuCursor();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void GameWindow::stopSound(const wchar_t* alias) {
    wchar_t command[64] = {};
    swprintf_s(command, L"stop %s", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
    swprintf_s(command, L"close %s", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
}

void GameWindow::spawnDigDirt(float x, float y, float z) {
    for (int i = 0; i < 48; ++i) {
        m_blastLife[i] = 0.0f;
    }
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * 0.8f;
        m_blastX[i] = x;
        m_blastY[i] = y;
        m_blastZ[i] = z;
        m_blastVX[i] = std::cos(angle) * 0.55f;
        m_blastVY[i] = 1.6f + static_cast<float>(i % 3) * 0.25f;
        m_blastVZ[i] = std::sin(angle) * 0.55f;
        m_blastLife[i] = 0.45f;
        m_blastSize[i] = 0.05f;
        m_blastKind[i] = 1;
    }
}

void GameWindow::spawnBlast(float x, float y, float z) {
    int slot = -1;
    for (int i = 0; i < kBlastSlots; ++i) {
        if (m_blastLife[i] <= 0.0f) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = 0;
    }
    m_blastX[slot] = x;
    m_blastY[slot] = y;
    m_blastZ[slot] = z;
    m_blastVX[slot] = 0.0f;
    m_blastVY[slot] = 1.4f;
    m_blastVZ[slot] = 0.0f;
    m_blastLife[slot] = 0.45f;
    m_blastSize[slot] = 0.35f;
    m_blastKind[slot] = 0;

    int spawned = 0;
    for (int i = 0; i < kBlastSlots && spawned < 27; ++i) {
        if (m_blastLife[i] > 0.0f) {
            continue;
        }
        const float angle = static_cast<float>(spawned) * 0.73f;
        const float lift = 3.2f + static_cast<float>(spawned % 5) * 0.55f;
        m_blastX[i] = x;
        m_blastY[i] = y;
        m_blastZ[i] = z;
        m_blastVX[i] = std::cos(angle) * (1.2f + static_cast<float>(spawned % 4) * 0.35f);
        m_blastVY[i] = lift;
        m_blastVZ[i] = std::sin(angle) * (1.2f + static_cast<float>(spawned % 3) * 0.4f);
        m_blastLife[i] = 0.7f + static_cast<float>(spawned % 4) * 0.08f;
        m_blastSize[i] = 0.08f + static_cast<float>(spawned % 3) * 0.03f;
        m_blastKind[i] = 1;
        ++spawned;
    }
}

void GameWindow::grantMortar() {
    m_mortarReady = true;
}

void GameWindow::grantGas() {
    m_gasReady = true;
}

void GameWindow::grantFire() {
    m_fireReady = true;
}

void GameWindow::noteKillstreak() {
    ++m_streakKills;
    if (m_streakKills >= 8 && (m_streakKills % 8) == 0) {
        grantMortar();
    }
    if (m_streakKills >= 12 && (m_streakKills % 12) == 0) {
        grantGas();
    }
    if (m_streakKills >= 16 && (m_streakKills % 16) == 0) {
        grantFire();
    }
}

void GameWindow::updateMortarAim() {
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 18.0f;
    float hitY = oy + dy * 18.0f;
    float hitZ = oz + dz * 18.0f;
    bool hit = false;
    for (float t = 0.4f; t <= 48.0f; t += 0.18f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        float ground = 0.0f;
        const bool groundHit = standAt(x, z, y + 1.0f, ground);
        if ((groundHit && y <= ground + 0.12f) || sceneryBlocksShot(x, y, z)) {
            hitX = x;
            hitY = groundHit ? ground : y;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        float ground = 0.0f;
        if (standAt(hitX, hitZ, m_playerY + 2.0f, ground)) {
            hitY = ground;
        }
    }
    m_mortarX = hitX;
    m_mortarY = hitY;
    m_mortarZ = hitZ;
}

void GameWindow::placeMortarTargets() {
    float placedX[6]{};
    float placedZ[6]{};
    for (int i = 0; i < 6; ++i) {
        float x = m_mortarX;
        float z = m_mortarZ;
        for (int attempt = 0; attempt < 24; ++attempt) {
            unsigned rx = 0;
            unsigned rz = 0;
            rand_s(&rx);
            rand_s(&rz);
            x = m_mortarX + (static_cast<float>(rx % 1000) / 999.0f - 0.5f) * 10.0f;
            z = m_mortarZ + (static_cast<float>(rz % 1000) / 999.0f - 0.5f) * 10.0f;
            bool farEnough = true;
            for (int j = 0; j < i; ++j) {
                const float ddx = x - placedX[j];
                const float ddz = z - placedZ[j];
                if (ddx * ddx + ddz * ddz < 2.4f * 2.4f) {
                    farEnough = false;
                    break;
                }
            }
            if (farEnough) {
                break;
            }
        }
        placedX[i] = x;
        placedZ[i] = z;
        float ground = m_mortarY;
        standAt(x, z, m_mortarY + 2.0f, ground);
        m_mortarShotX[i] = x;
        m_mortarShotY[i] = ground;
        m_mortarShotZ[i] = z;
        m_mortarShotLive[i] = true;
        m_mortarShellLive[i] = false;
    }
}

void GameWindow::startMortarStrike(float x, float y, float z, bool fromLocal) {
    noteCombat();
    m_mortarX = x;
    m_mortarY = y;
    m_mortarZ = z;
    placeMortarTargets();
    m_mortarInbound = true;
    m_mortarFromLocal = fromLocal;
    m_mortarWait = 9.0f;
    m_mortarDropGap = 0.0f;
    m_mortarDropped = 0;
    m_jetLive = true;
    m_jetTime = 0.0f;
    m_jetX = x;
    m_jetY = y;
    m_jetZ = z;
    if (fromLocal) {
        playSoundFile(L"airstrike_jet.mp3", L"jet", false, 0, x, y, z, false, 1.15f);
    }
    if (fromLocal) {
        sendWorldEvent(3, x, y, z);
        sendWorldSound(2, x, y, z, 1.15f);
        m_mortarReady = false;
        m_mortarAiming = false;
    }
}

void GameWindow::fireMortar() {
    if (!m_mortarReady || !m_mortarAiming) {
        return;
    }
    updateMortarAim();
    startMortarStrike(m_mortarX, m_mortarY, m_mortarZ, true);
}

void GameWindow::updateMortar(float dt) {
    if (m_jetLive) {
        m_jetTime += dt;
        setSoundVolume(L"jet", 0, m_jetX, m_jetY, m_jetZ, false, 1.15f);
        if (m_jetTime >= 22.8f) {
            stopSound(L"jet");
            m_jetLive = false;
        }
    }
    if (!m_mortarInbound) {
        return;
    }
    if (m_mortarWait > 0.0f) {
        m_mortarWait -= dt;
        if (m_mortarWait > 0.0f) {
            return;
        }
        m_mortarWait = 0.0f;
        m_mortarDropGap = 0.0f;
    }
    if (m_mortarDropped < 6) {
        for (int i = 0; i < 6; ++i) {
            m_mortarShellX[i] = m_mortarShotX[i];
            m_mortarShellY[i] = m_mortarShotY[i] + 46.0f;
            m_mortarShellZ[i] = m_mortarShotZ[i];
            m_mortarShellVY[i] = -78.0f;
            m_mortarShellLive[i] = true;
            m_mortarShotLive[i] = false;
        }
        m_mortarDropped = 6;
    }
    bool anyLive = m_mortarDropped < 6;
    for (int i = 0; i < 6; ++i) {
        if (!m_mortarShellLive[i]) {
            continue;
        }
        anyLive = true;
        m_mortarShellVY[i] -= kGravity * 4.0f * dt;
        m_mortarShellY[i] += m_mortarShellVY[i] * dt;
        float ground = m_mortarShotY[i];
        standAt(m_mortarShellX[i], m_mortarShellZ[i], m_mortarShellY[i], ground);
        if (m_mortarShellY[i] <= ground + 0.15f) {
            m_mortarShellLive[i] = false;
            if (m_mortarFromLocal) {
                detonateMortar(m_mortarShellX[i], ground, m_mortarShellZ[i], true, m_playerId);
            }
        }
    }
    if (!anyLive) {
        m_mortarInbound = false;
        m_mortarFromLocal = false;
    }
}

void GameWindow::updateGasAim() {
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 18.0f;
    float hitY = oy + dy * 18.0f;
    float hitZ = oz + dz * 18.0f;
    bool hit = false;
    for (float t = 0.4f; t <= 48.0f; t += 0.18f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        float ground = 0.0f;
        const bool groundHit = standAt(x, z, y + 1.0f, ground);
        if ((groundHit && y <= ground + 0.12f) || sceneryBlocksShot(x, y, z)) {
            hitX = x;
            hitY = groundHit ? ground : y;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        float ground = 0.0f;
        if (standAt(hitX, hitZ, m_playerY + 2.0f, ground)) {
            hitY = ground;
        }
    }
    m_gasAimX = hitX;
    m_gasAimY = hitY;
    m_gasAimZ = hitZ;
}

void GameWindow::startGasStrike(float x, float y, float z, bool fromLocal, int callerId) {
    noteCombat();
    m_gasDropX = x;
    m_gasDropY = y;
    m_gasDropZ = z;
    m_gasInbound = true;
    m_gasFromLocal = fromLocal;
    m_gasCaller = callerId;
    m_gasWait = 9.0f;
    m_gasShellLive = false;
    m_gasJetLive = true;
    m_gasJetTime = 0.0f;
    m_gasJetX = x;
    m_gasJetY = y;
    m_gasJetZ = z;
    if (fromLocal) {
        playSoundFile(L"airstrike_jet.mp3", L"gasjet", false, 0, x, y, z, false, kGasJetGain);
    }
    if (fromLocal) {
        sendWorldEvent(4, x, y, z);
        sendWorldSound(9, x, y, z, kGasJetGain);
        m_gasReady = false;
        m_gasAiming = false;
    }
}

void GameWindow::fireGas() {
    if (!m_gasReady || !m_gasAiming) {
        return;
    }
    updateGasAim();
    startGasStrike(m_gasAimX, m_gasAimY, m_gasAimZ, true, m_playerId);
}

void GameWindow::releaseGasCloud(float x, float y, float z, int callerId) {
    int slot = -1;
    for (int i = 0; i < kGasCanMax; ++i) {
        if (!m_canLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = m_canCount % kGasCanMax;
    }
    m_canLive[slot] = true;
    m_canX[slot] = x;
    m_canY[slot] = y;
    m_canZ[slot] = z;
    if (slot + 1 > m_canCount) {
        m_canCount = slot + 1;
    }

    int cloud = -1;
    for (int i = 0; i < kGasCloudMax; ++i) {
        if (!m_cloudLive[i]) {
            cloud = i;
            break;
        }
    }
    if (cloud < 0) {
        cloud = 0;
        float oldest = m_cloudAge[0];
        for (int i = 1; i < kGasCloudMax; ++i) {
            if (m_cloudAge[i] > oldest) {
                oldest = m_cloudAge[i];
                cloud = i;
            }
        }
    }
    m_cloudLive[cloud] = true;
    m_cloudX[cloud] = x;
    m_cloudY[cloud] = y + 0.7f;
    m_cloudZ[cloud] = z;
    m_cloudAge[cloud] = 0.0f;
    m_cloudCaller[cloud] = callerId;
    for (int s = 0; s < kGasSphereCount; ++s) {
        const float angle = static_cast<float>(s) * 2.399963f;
        float ring = 0.35f;
        float lift = 0.28f;
        float size = 1.85f;
        if (s < 12) {
            ring = 0.25f + static_cast<float>(s) * 0.16f;
            lift = 0.22f + static_cast<float>(s % 4) * 0.32f;
            size = 1.70f + static_cast<float>(s % 3) * 0.22f;
        } else {
            const float t = static_cast<float>(s - 12) / static_cast<float>(kGasSphereCount - 13);
            ring = 2.2f + t * 10.0f;
            lift = 0.40f + static_cast<float>(s % 6) * 0.48f;
            size = 2.35f + static_cast<float>(s % 5) * 0.34f;
        }
        m_cloudOffX[cloud][s] = std::cos(angle) * ring;
        m_cloudOffY[cloud][s] = lift;
        m_cloudOffZ[cloud][s] = std::sin(angle) * ring;
        m_cloudSize[cloud][s] = size;
    }
}

bool GameWindow::insideGas(float x, float y, float z) const {
    for (int i = 0; i < kGasCloudMax; ++i) {
        if (!m_cloudLive[i]) {
            continue;
        }
        float radius = kGasRadius;
        if (m_cloudAge[i] < kGasBloom) {
            float bloom = m_cloudAge[i] / kGasBloom;
            bloom = 1.0f - (1.0f - bloom) * (1.0f - bloom);
            radius *= 0.28f + 0.72f * bloom;
        }
        if (m_cloudAge[i] > kGasLinger) {
            const float fade = (m_cloudAge[i] - kGasLinger) / kGasFade;
            radius *= fade < 1.0f ? (1.0f - fade) : 0.0f;
        }
        const float dx = x - m_cloudX[i];
        const float dy = (y + 0.55f) - m_cloudY[i];
        const float dz = z - m_cloudZ[i];
        if (dx * dx + dz * dz <= radius * radius && dy > -1.2f && dy < 7.5f) {
            return true;
        }
    }
    return false;
}

void GameWindow::updateGas(float dt) {
    m_gasPromptTime += dt;
    if (m_gasJetLive) {
        m_gasJetTime += dt;
        setSoundVolume(L"gasjet", 0, m_gasJetX, m_gasJetY, m_gasJetZ, false, kGasJetGain);
        if (m_gasJetTime >= 22.8f) {
            stopSound(L"gasjet");
            m_gasJetLive = false;
        }
    }
    if (m_gasInbound) {
        if (m_gasWait > 0.0f) {
            m_gasWait -= dt;
            if (m_gasWait <= 0.0f) {
                m_gasWait = 0.0f;
                m_gasShellY = m_gasDropY + 46.0f;
                m_gasShellVY = -78.0f;
                m_gasShellLive = true;
            }
        } else if (m_gasShellLive) {
            m_gasShellVY -= kGravity * 4.0f * dt;
            m_gasShellY += m_gasShellVY * dt;
            float ground = m_gasDropY;
            standAt(m_gasDropX, m_gasDropZ, m_gasShellY, ground);
            if (m_gasShellY <= ground + 0.42f) {
                m_gasShellLive = false;
                m_gasInbound = false;
                releaseGasCloud(m_gasDropX, ground, m_gasDropZ, m_gasCaller);
                terrainExplode(m_gasDropX, ground, m_gasDropZ, kGasCraterRadius, kGasCraterDamage);
                if (terrainMeshDirty()) {
                    uploadTerrain();
                }
            }
        }
    }

    bool gasAlive = false;
    for (int i = 0; i < kGasCloudMax; ++i) {
        if (!m_cloudLive[i]) {
            continue;
        }
        m_cloudAge[i] += dt;
        if (m_cloudAge[i] > kGasLinger) {
            m_cloudX[i] += 0.42f * dt;
            m_cloudZ[i] += 0.18f * dt;
            m_cloudY[i] += 0.22f * dt;
            for (int s = 0; s < kGasSphereCount; ++s) {
                m_cloudOffX[i][s] *= 1.0f + dt * 0.18f;
                m_cloudOffZ[i][s] *= 1.0f + dt * 0.18f;
                m_cloudOffY[i][s] += dt * 0.12f;
                m_cloudSize[i][s] *= 1.0f - dt * 0.08f;
            }
        }
        if (m_cloudAge[i] >= kGasLinger + kGasFade) {
            m_cloudLive[i] = false;
            continue;
        }
        gasAlive = true;
    }

    const bool exposed = m_health > 0.0f && !m_gasMask && insideGas(m_playerX, m_playerY, m_playerZ);
    if (exposed) {
        m_gasHurtTime += dt;
        if (m_gasHurtTime >= 1.0f) {
            m_gasHurtTime -= 1.0f;
            int caller = m_playerId;
            for (int i = 0; i < kGasCloudMax; ++i) {
                if (m_cloudLive[i] && insideGas(m_playerX, m_playerY, m_playerZ)) {
                    caller = m_cloudCaller[i];
                    break;
                }
            }
            m_gasHurtBy = caller;
            const float before = m_health;
            hurtPlayer(kGasTickDamage);
            if (before > 0.0f && m_health <= 0.0f && caller == m_playerId) {
                ++m_kills;
                noteKillstreak();
                noteKill(m_playerId, 17);
            }
        }
    } else {
        m_gasHurtTime = 0.0f;
    }

    for (int dummy = 0; dummy < kDummyMax; ++dummy) {
        if (!m_dummyLive[dummy] || m_dummyHealth[dummy] <= 0.0f) {
            m_dummyGasTime[dummy] = 0.0f;
            continue;
        }
        if (!insideGas(m_dummyX[dummy], m_dummyY[dummy], m_dummyZ[dummy])) {
            m_dummyGasTime[dummy] = 0.0f;
            continue;
        }
        m_dummyGasTime[dummy] += dt;
        if (m_dummyGasTime[dummy] >= 1.0f) {
            m_dummyGasTime[dummy] -= 1.0f;
            hurtDummy(dummy, kGasTickDamage, 17);
        }
    }

    for (int remote = 0; remote < kMaxRemotes; ++remote) {
        const bool alive = m_remoteLive[remote] && m_remoteHealth[remote] > 0.0f;
        if (m_remoteGasAlive[remote] && !alive) {
            for (int i = 0; i < kGasCloudMax; ++i) {
                if (!m_cloudLive[i] || m_cloudCaller[i] != m_playerId) {
                    continue;
                }
                float radius = kGasRadius;
                if (m_cloudAge[i] < kGasBloom) {
                    float bloom = m_cloudAge[i] / kGasBloom;
                    bloom = 1.0f - (1.0f - bloom) * (1.0f - bloom);
                    radius *= 0.28f + 0.72f * bloom;
                }
                if (m_cloudAge[i] > kGasLinger) {
                    const float fade = (m_cloudAge[i] - kGasLinger) / kGasFade;
                    radius *= fade < 1.0f ? (1.0f - fade) : 0.0f;
                }
                const float dx = m_remoteX[remote] - m_cloudX[i];
                const float dz = m_remoteZ[remote] - m_cloudZ[i];
                if (dx * dx + dz * dz <= radius * radius) {
                    ++m_kills;
                    noteKillstreak();
                    if (!remoteIsTeammate(remote)) {
                        awardTeamKill();
                    }
                    noteKill(m_remoteId[remote], 17);
                    break;
                }
            }
        }
        m_remoteGasAlive[remote] = alive;
    }

    if (!gasAlive) {
        m_gasPromptTime = m_gasPromptTime;
    }
}

void GameWindow::updateFireAim() {
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 18.0f;
    float hitY = oy + dy * 18.0f;
    float hitZ = oz + dz * 18.0f;
    bool hit = false;
    for (float t = 0.4f; t <= 48.0f; t += 0.18f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        float ground = 0.0f;
        const bool groundHit = standAt(x, z, y + 1.0f, ground);
        if ((groundHit && y <= ground + 0.12f) || sceneryBlocksShot(x, y, z)) {
            hitX = x;
            hitY = groundHit ? ground : y;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        float ground = 0.0f;
        if (standAt(hitX, hitZ, m_playerY + 2.0f, ground)) {
            hitY = ground;
        }
    }
    m_fireAimX = hitX;
    m_fireAimY = hitY;
    m_fireAimZ = hitZ;
}

void GameWindow::startFireStrike(float x, float y, float z, bool fromLocal, int callerId) {
    noteCombat();
    m_fireDropX = x;
    m_fireDropY = y;
    m_fireDropZ = z;
    m_fireInbound = true;
    m_fireFromLocal = fromLocal;
    m_fireCaller = callerId;
    m_fireWait = 9.0f;
    m_fireShellLive = false;
    m_fireJetLive = true;
    m_fireJetTime = 0.0f;
    m_fireJetX = x;
    m_fireJetY = y;
    m_fireJetZ = z;
    if (fromLocal) {
        playSoundFile(L"airstrike_jet.mp3", L"firejet", false, 0, x, y, z, false, kFireJetGain);
        sendWorldEvent(5, x, y, z);
        sendWorldSound(10, x, y, z, kFireJetGain);
        m_fireReady = false;
        m_fireAiming = false;
    }
}

void GameWindow::fireFireBomb() {
    if (!m_fireReady || !m_fireAiming) {
        return;
    }
    updateFireAim();
    startFireStrike(m_fireAimX, m_fireAimY, m_fireAimZ, true, m_playerId);
}

void GameWindow::releaseNapalm(float x, float y, float z, int callerId) {
    int slot = -1;
    for (int i = 0; i < kFireZoneMax; ++i) {
        if (!m_fireLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = 0;
        float oldest = m_fireAge[0];
        for (int i = 1; i < kFireZoneMax; ++i) {
            if (m_fireAge[i] > oldest) {
                oldest = m_fireAge[i];
                slot = i;
            }
        }
    }
    m_fireLive[slot] = true;
    m_fireX[slot] = x;
    m_fireY[slot] = y;
    m_fireZ[slot] = z;
    m_fireAge[slot] = 0.0f;
    m_fireZoneCaller[slot] = callerId;
    for (int s = 0; s < kFireSphereCount; ++s) {
        const float angle = static_cast<float>(s) * 2.399963f;
        const float t = static_cast<float>(s) / static_cast<float>(kFireSphereCount - 1);
        const float ring = 0.4f + t * 8.6f;
        m_fireOffX[slot][s] = std::cos(angle) * ring;
        m_fireOffY[slot][s] = 0.28f + static_cast<float>(s % 5) * 0.22f;
        m_fireOffZ[slot][s] = std::sin(angle) * ring;
        m_fireSize[slot][s] = 1.15f + static_cast<float>(s % 4) * 0.28f;
    }
}

bool GameWindow::insideFire(float x, float y, float z) const {
    for (int i = 0; i < kFireZoneMax; ++i) {
        if (!m_fireLive[i] || m_fireAge[i] >= kFireDuration) {
            continue;
        }
        const float dx = x - m_fireX[i];
        const float dy = (y + 0.55f) - m_fireY[i];
        const float dz = z - m_fireZ[i];
        if (dx * dx + dz * dz <= kFireRadius * kFireRadius && dy > -1.2f && dy < 6.5f) {
            return true;
        }
    }
    return false;
}

void GameWindow::updateFire(float dt) {
    if (m_fireJetLive) {
        m_fireJetTime += dt;
        setSoundVolume(L"firejet", 0, m_fireJetX, m_fireJetY, m_fireJetZ, false, kFireJetGain);
        if (m_fireJetTime >= 22.8f) {
            stopSound(L"firejet");
            m_fireJetLive = false;
        }
    }
    if (m_fireInbound) {
        if (m_fireWait > 0.0f) {
            m_fireWait -= dt;
            if (m_fireWait <= 0.0f) {
                m_fireWait = 0.0f;
                m_fireShellY = m_fireDropY + 46.0f;
                m_fireShellVY = -78.0f;
                m_fireShellLive = true;
            }
        } else if (m_fireShellLive) {
            m_fireShellVY -= kGravity * 4.0f * dt;
            m_fireShellY += m_fireShellVY * dt;
            float ground = m_fireDropY;
            standAt(m_fireDropX, m_fireDropZ, m_fireShellY, ground);
            if (m_fireShellY <= ground + 0.42f) {
                m_fireShellLive = false;
                m_fireInbound = false;
                releaseNapalm(m_fireDropX, ground, m_fireDropZ, m_fireCaller);
                spawnBlast(m_fireDropX, ground + 0.2f, m_fireDropZ);
                wchar_t alias[16] = {};
                swprintf_s(alias, L"bomb%d", std::abs(static_cast<int>(m_fireDropX * 3.0f + m_fireDropZ * 5.0f)) % 4);
                playSoundFile(L"b2_bomb.wav", alias, false, 0, m_fireDropX, ground, m_fireDropZ, true);
            }
        }
    }

    for (int i = 0; i < kFireZoneMax; ++i) {
        if (m_fireLive[i]) {
            m_fireAge[i] += dt;
        }
    }

    const bool burning = m_health > 0.0f && insideFire(m_playerX, m_playerY, m_playerZ);
    if (burning) {
        m_fireHurtTime += dt;
        if (m_fireHurtTime >= 1.0f) {
            m_fireHurtTime -= 1.0f;
            int caller = m_playerId;
            for (int i = 0; i < kFireZoneMax; ++i) {
                if (m_fireLive[i]) {
                    const float dx = m_playerX - m_fireX[i];
                    const float dz = m_playerZ - m_fireZ[i];
                    if (dx * dx + dz * dz <= kFireRadius * kFireRadius) {
                        caller = m_fireZoneCaller[i];
                        break;
                    }
                }
            }
            const float before = m_health;
            hurtPlayer(kFireTickDamage);
            if (before > 0.0f && m_health <= 0.0f && caller == m_playerId) {
                ++m_kills;
                noteKillstreak();
                noteKill(m_playerId, 18);
            }
        }
    } else {
        m_fireHurtTime = 0.0f;
    }

    for (int dummy = 0; dummy < kDummyMax; ++dummy) {
        if (!m_dummyLive[dummy] || m_dummyHealth[dummy] <= 0.0f) {
            m_dummyFireTime[dummy] = 0.0f;
            continue;
        }
        if (!insideFire(m_dummyX[dummy], m_dummyY[dummy], m_dummyZ[dummy])) {
            m_dummyFireTime[dummy] = 0.0f;
            continue;
        }
        m_dummyFireTime[dummy] += dt;
        if (m_dummyFireTime[dummy] >= 1.0f) {
            m_dummyFireTime[dummy] -= 1.0f;
            hurtDummy(dummy, kFireTickDamage, 18);
        }
    }

    for (int remote = 0; remote < kMaxRemotes; ++remote) {
        const bool alive = m_remoteLive[remote] && m_remoteHealth[remote] > 0.0f;
        if (m_remoteFireAlive[remote] && !alive) {
            for (int i = 0; i < kFireZoneMax; ++i) {
                if (!m_fireLive[i] || m_fireZoneCaller[i] != m_playerId) {
                    continue;
                }
                const float dx = m_remoteX[remote] - m_fireX[i];
                const float dz = m_remoteZ[remote] - m_fireZ[i];
                if (dx * dx + dz * dz <= kFireRadius * kFireRadius) {
                    ++m_kills;
                    noteKillstreak();
                    if (!remoteIsTeammate(remote)) {
                        awardTeamKill();
                    }
                    noteKill(m_remoteId[remote], 18);
                    break;
                }
            }
        }
        m_remoteFireAlive[remote] = alive;
    }

    for (int i = 0; i < kFireZoneMax; ++i) {
        if (m_fireLive[i] && m_fireAge[i] >= kFireDuration) {
            m_fireLive[i] = false;
        }
    }
}

void GameWindow::detonateMortar(float x, float y, float z, bool fromLocal, int callerId) {
    terrainExplode(x, y, z, 2.4f, 40.0f);
    buildingExplode(x, y, z, 2.4f, 40.0f);
    destroyBlocksNear(x, y, z, 2.2f);
    if (fromLocal) {
        sendWorldEvent(2, x, y, z);
    }
    const float blastDx = m_playerX - x;
    const float blastDy = (m_playerY + 0.5f) - y;
    const float blastDz = m_playerZ - z;
    const float blastDist = std::sqrt(blastDx * blastDx + blastDy * blastDy + blastDz * blastDz);
    const float healthBefore = m_health;
    if (blastDist < 8.0f) {
        hurtPlayer(110.0f * (1.0f - blastDist / 8.0f));
        if (fromLocal && healthBefore > 0.0f && m_health <= 0.0f) {
            noteKill(m_playerId, 16);
        }
    }
    for (int remote = 0; fromLocal && remote < kMaxRemotes; ++remote) {
        if (!m_remoteLive[remote] || m_remoteHealth[remote] <= 0.0f) {
            continue;
        }
        const float dx = m_remoteX[remote] - x;
        const float dy = (m_remoteY[remote] + 0.5f) - y;
        const float dz = m_remoteZ[remote] - z;
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist >= 8.0f) {
            continue;
        }
        const float damage = 110.0f * (1.0f - dist / 8.0f);
        sendDamage(m_remoteId[remote], damage, 3, m_remoteX[remote], m_remoteY[remote] + 0.5f, m_remoteZ[remote]);
        const float before = m_remoteHealth[remote];
        m_remoteHealth[remote] -= damage;
        if (m_remoteHealth[remote] < 0.0f) {
            m_remoteHealth[remote] = 0.0f;
        }
        if (before > 0.0f && m_remoteHealth[remote] <= 0.0f) {
            ++m_kills;
            noteKillstreak();
            if (!remoteIsTeammate(remote)) {
                awardTeamKill();
            }
            noteKill(m_remoteId[remote], 16);
        }
        spawnBlood(m_remoteX[remote], m_remoteY[remote] + 0.6f, m_remoteZ[remote]);
    }
    for (int dummy = 0; dummy < kDummyMax; ++dummy) {
        if (!m_dummyLive[dummy] || m_dummyHealth[dummy] <= 0.0f) {
            continue;
        }
        const float dx = m_dummyX[dummy] - x;
        const float dy = (m_dummyY[dummy] + 0.5f) - y;
        const float dz = m_dummyZ[dummy] - z;
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist >= 8.0f) {
            continue;
        }
        hurtDummy(dummy, 110.0f * (1.0f - dist / 8.0f), 16);
        spawnBlood(m_dummyX[dummy], m_dummyY[dummy] + 0.6f, m_dummyZ[dummy]);
    }
    spawnBlast(x, y + 0.2f, z);
    spawnSmoke(x, y + 0.4f, z);
    wchar_t alias[16] = {};
    swprintf_s(alias, L"boom%d", std::abs(static_cast<int>(x * 3.0f + z * 5.0f)) % 6);
    if (fromLocal) {
        playSoundFile(L"granade_entity_explosion.mp3", alias, false, 0, x, y, z, true);
        sendWorldSound(3, x, y, z);
    }
    if (terrainMeshDirty()) {
        uploadTerrain();
    }
    if (buildingMeshDirty()) {
        uploadScenery();
    }
}

void GameWindow::addScorch(float x, float y, float z) {
    if (m_scorchCount >= kScorchMax) {
        for (int i = 1; i < kScorchMax; ++i) {
            m_scorchX[i - 1] = m_scorchX[i];
            m_scorchY[i - 1] = m_scorchY[i];
            m_scorchZ[i - 1] = m_scorchZ[i];
        }
        m_scorchCount = kScorchMax - 1;
    }
    m_scorchX[m_scorchCount] = x;
    m_scorchY[m_scorchCount] = y;
    m_scorchZ[m_scorchCount] = z;
    ++m_scorchCount;
}

void GameWindow::spawnSmoke(float x, float y, float z) {
    int spawned = 0;
    for (int i = 0; i < kBlastSlots && spawned < 10; ++i) {
        if (m_blastLife[i] > 0.0f) {
            continue;
        }
        const float angle = static_cast<float>(spawned) * 0.9f;
        const float spread = 0.35f + static_cast<float>(spawned % 4) * 0.22f;
        m_blastX[i] = x + std::cos(angle) * spread;
        m_blastY[i] = y + static_cast<float>(spawned % 3) * 0.35f;
        m_blastZ[i] = z + std::sin(angle) * spread;
        m_blastVX[i] = std::cos(angle) * 0.35f;
        m_blastVY[i] = 0.7f + static_cast<float>(spawned % 3) * 0.2f;
        m_blastVZ[i] = std::sin(angle) * 0.35f;
        m_blastLife[i] = 5.0f;
        m_blastSize[i] = 0.35f + static_cast<float>(spawned % 3) * 0.12f;
        m_blastKind[i] = 3;
        ++spawned;
    }
}

void GameWindow::spawnBlood(float x, float y, float z) {
    int spawned = 0;
    for (int i = 0; i < kBlastSlots && spawned < 14; ++i) {
        if (m_blastLife[i] > 0.0f) {
            continue;
        }
        const float angle = static_cast<float>(spawned) * 0.91f + 0.4f;
        const float spray = 1.4f + static_cast<float>(spawned % 5) * 0.35f;
        m_blastX[i] = x;
        m_blastY[i] = y;
        m_blastZ[i] = z;
        m_blastVX[i] = std::cos(angle) * spray;
        m_blastVY[i] = 1.8f + static_cast<float>(spawned % 4) * 0.45f;
        m_blastVZ[i] = std::sin(angle) * spray;
        m_blastLife[i] = 0.38f + static_cast<float>(spawned % 3) * 0.08f;
        m_blastSize[i] = 0.035f + static_cast<float>(spawned % 3) * 0.012f;
        m_blastKind[i] = 2;
        ++spawned;
    }
}

void GameWindow::updateBlast(float dt) {
    for (int i = 0; i < kBlastSlots; ++i) {
        if (m_blastLife[i] <= 0.0f) {
            continue;
        }
        m_blastLife[i] -= dt;
        if (m_blastKind[i] == 3) {
            m_blastX[i] += m_blastVX[i] * dt;
            m_blastY[i] += m_blastVY[i] * dt;
            m_blastZ[i] += m_blastVZ[i] * dt;
            m_blastSize[i] += dt * 0.85f;
            m_blastVY[i] += dt * 0.15f;
            continue;
        }
        m_blastVY[i] -= kGravity * dt;
        m_blastX[i] += m_blastVX[i] * dt;
        m_blastY[i] += m_blastVY[i] * dt;
        m_blastZ[i] += m_blastVZ[i] * dt;
        if (m_blastKind[i] == 0) {
            m_blastSize[i] += dt * 4.5f;
        } else {
            const TerrainSupport ground = terrainSupport(m_blastX[i], m_blastZ[i]);
            if (ground.hit && m_blastY[i] < ground.height) {
                m_blastY[i] = ground.height;
                m_blastVY[i] *= -0.25f;
                m_blastVX[i] *= 0.6f;
                m_blastVZ[i] *= 0.6f;
            }
        }
    }
}

void GameWindow::writeBlast() {
    Vertex verts[kBlastVertexCapacity];
    unsigned count = 0;
    auto tri = [&](float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2, float r, float g, float b) {
        if (count + 3 > kBlastVertexCapacity) {
            return;
        }
        verts[count++] = {x0, y0, z0, r, g, b};
        verts[count++] = {x1, y1, z1, r, g, b};
        verts[count++] = {x2, y2, z2, r, g, b};
    };
    for (int i = 0; i < kBlastSlots; ++i) {
        if (m_blastLife[i] <= 0.0f) {
            continue;
        }
        const float x = m_blastX[i];
        const float y = m_blastY[i];
        const float z = m_blastZ[i];
        const float s = m_blastSize[i];
        float r = 0.38f;
        float g = 0.26f;
        float b = 0.12f;
        if (m_blastKind[i] == 0) {
            r = 1.0f;
            g = 0.45f;
            b = 0.12f;
        } else if (m_blastKind[i] == 2) {
            r = 0.62f;
            g = 0.04f;
            b = 0.05f;
        } else if (m_blastKind[i] == 3) {
            const float age = 1.0f - (m_blastLife[i] / 5.0f);
            const float shade = 0.62f - age * 0.28f;
            r = shade;
            g = shade;
            b = shade + 0.02f;
        }
        tri(x, y + s, z, x + s, y, z, x, y, z + s, r, g, b);
        tri(x, y + s, z, x, y, z + s, x - s, y, z, r, g, b);
        tri(x, y + s, z, x - s, y, z, x, y, z - s, r, g, b);
        tri(x, y + s, z, x, y, z - s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x, y, z + s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x - s, y, z, x, y, z + s, r, g, b);
        tri(x, y - s, z, x, y, z - s, x - s, y, z, r, g, b);
        tri(x, y - s, z, x + s, y, z, x, y, z - s, r, g, b);
    }
    m_blastCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_blastVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts, sizeof(Vertex) * count);
        m_context->Unmap(m_blastVB.Get(), 0);
    }
}

void GameWindow::writeGas() {
    std::vector<Vertex> verts(kGasVertexCapacity);
    unsigned count = 0;
    auto tri = [&](float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2, float r, float g, float b) {
        if (count + 3 > kGasVertexCapacity) {
            return;
        }
        verts[count++] = {x0, y0, z0, r, g, b};
        verts[count++] = {x1, y1, z1, r, g, b};
        verts[count++] = {x2, y2, z2, r, g, b};
    };
    auto cylinder = [&](float x, float y, float z, float radius, float height) {
        const int segs = 14;
        for (int i = 0; i < segs; ++i) {
            const float a0 = static_cast<float>(i) / static_cast<float>(segs) * 6.2831853f;
            const float a1 = static_cast<float>(i + 1) / static_cast<float>(segs) * 6.2831853f;
            const float x0 = x + std::cos(a0) * radius;
            const float z0 = z + std::sin(a0) * radius;
            const float x1 = x + std::cos(a1) * radius;
            const float z1 = z + std::sin(a1) * radius;
            const float band = (i % 2) == 0 ? 0.78f : 0.62f;
            tri(x0, y, z0, x1, y, z1, x1, y + height, z1, 0.42f, band, 0.16f);
            tri(x0, y, z0, x1, y + height, z1, x0, y + height, z0, 0.36f, band * 0.9f, 0.14f);
            tri(x, y + height, z, x0, y + height, z0, x1, y + height, z1, 0.55f, 0.52f, 0.18f);
            tri(x, y, z, x1, y, z1, x0, y, z0, 0.28f, 0.30f, 0.16f);
        }
    };
    auto sphere = [&](float x, float y, float z, float radius, float r, float g, float b) {
        const int slices = 8;
        const int stacks = 6;
        for (int stack = 0; stack < stacks; ++stack) {
            const float v0 = static_cast<float>(stack) / static_cast<float>(stacks);
            const float v1 = static_cast<float>(stack + 1) / static_cast<float>(stacks);
            const float p0 = v0 * 3.14159265f;
            const float p1 = v1 * 3.14159265f;
            const float y0 = y + std::cos(p0) * radius;
            const float y1 = y + std::cos(p1) * radius;
            const float r0 = std::sin(p0) * radius;
            const float r1 = std::sin(p1) * radius;
            for (int slice = 0; slice < slices; ++slice) {
                const float a0 = static_cast<float>(slice) / static_cast<float>(slices) * 6.2831853f;
                const float a1 = static_cast<float>(slice + 1) / static_cast<float>(slices) * 6.2831853f;
                const float x00 = x + std::cos(a0) * r0;
                const float z00 = z + std::sin(a0) * r0;
                const float x01 = x + std::cos(a1) * r0;
                const float z01 = z + std::sin(a1) * r0;
                const float x10 = x + std::cos(a0) * r1;
                const float z10 = z + std::sin(a0) * r1;
                const float x11 = x + std::cos(a1) * r1;
                const float z11 = z + std::sin(a1) * r1;
                tri(x00, y0, z00, x10, y1, z10, x11, y1, z11, r, g, b);
                tri(x00, y0, z00, x11, y1, z11, x01, y0, z01, r, g, b);
            }
        }
    };

    for (int i = 0; i < kGasCanMax; ++i) {
        if (m_canLive[i]) {
            cylinder(m_canX[i], m_canY[i], m_canZ[i], 0.28f, 0.86f);
        }
    }
    if (m_gasShellLive) {
        cylinder(m_gasDropX, m_gasShellY, m_gasDropZ, 0.28f, 0.86f);
    }
    if (m_fireShellLive) {
        sphere(m_fireDropX, m_fireShellY, m_fireDropZ, 0.42f, 0.18f, 0.16f, 0.14f);
        sphere(m_fireDropX, m_fireShellY + 0.18f, m_fireDropZ, 0.22f, 0.72f, 0.28f, 0.08f);
    }
    m_gasCanCount = count;
    m_fireSolidCount = 0;

    for (int i = 0; i < kGasCloudMax; ++i) {
        if (!m_cloudLive[i]) {
            continue;
        }
        float fade = 1.0f;
        if (m_cloudAge[i] > kGasLinger) {
            fade = 1.0f - (m_cloudAge[i] - kGasLinger) / kGasFade;
            if (fade < 0.0f) {
                fade = 0.0f;
            }
        }
        const float shade = 0.78f + 0.16f * fade;
        float bloom = 1.0f;
        if (m_cloudAge[i] < kGasBloom) {
            bloom = m_cloudAge[i] / kGasBloom;
            bloom = 1.0f - (1.0f - bloom) * (1.0f - bloom);
        }
        for (int s = 0; s < kGasSphereCount; ++s) {
            const float puff = 0.35f + 0.65f * bloom;
            sphere(m_cloudX[i] + m_cloudOffX[i][s] * bloom,
                   m_cloudY[i] + m_cloudOffY[i][s] * (0.45f + 0.55f * bloom),
                   m_cloudZ[i] + m_cloudOffZ[i][s] * bloom,
                   m_cloudSize[i][s] * puff, 0.96f, shade, 0.14f);
        }
    }
    m_gasCloudCount = count - m_gasCanCount;

    const unsigned fireStart = count;
    for (int i = 0; i < kFireZoneMax; ++i) {
        if (!m_fireLive[i]) {
            continue;
        }
        const float life = 1.0f - m_fireAge[i] / kFireDuration;
        const float fade = life > 0.0f ? life : 0.0f;
        for (int s = 0; s < kFireSphereCount; ++s) {
            const float flicker = 0.86f + 0.14f * std::sin(m_fireAge[i] * 9.0f + static_cast<float>(s));
            const float heat = (s % 3) == 0 ? 0.98f : 0.86f;
            sphere(m_fireX[i] + m_fireOffX[i][s],
                   m_fireY[i] + m_fireOffY[i][s] * flicker,
                   m_fireZ[i] + m_fireOffZ[i][s],
                   m_fireSize[i][s] * (0.72f + 0.28f * fade) * flicker,
                   heat, 0.28f + 0.22f * fade, 0.05f);
        }
    }
    m_fireGlowCount = count - fireStart;

    if (count > 0) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_gasVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
            m_context->Unmap(m_gasVB.Get(), 0);
        }
    }
}

void GameWindow::writeHurtBlood() {
    std::vector<Vertex> verts(kHudVertexCapacity);
    unsigned count = 0;
    const float width = static_cast<float>(m_clientW);
    const float height = static_cast<float>(m_clientH);
    auto ndcX = [&](float px) { return px / width * 2.0f - 1.0f; };
    auto ndcY = [&](float py) { return 1.0f - py / height * 2.0f; };
    auto quad = [&](float x, float y, float w, float h, float r, float g, float b) {
        if (count + 6 > kHudVertexCapacity || w <= 0.0f || h <= 0.0f) {
            return;
        }
        const float x0 = ndcX(x);
        const float y0 = ndcY(y);
        const float x1 = ndcX(x + w);
        const float y1 = ndcY(y + h);
        verts[count++] = {x0, y0, 0, r, g, b};
        verts[count++] = {x1, y0, 0, r, g, b};
        verts[count++] = {x1, y1, 0, r, g, b};
        verts[count++] = {x0, y0, 0, r, g, b};
        verts[count++] = {x1, y1, 0, r, g, b};
        verts[count++] = {x0, y1, 0, r, g, b};
    };

    const float edge = 28.0f + (100.0f - m_health) * 0.55f;
    quad(0.0f, 0.0f, width, edge, 0.42f, 0.02f, 0.02f);
    quad(0.0f, height - edge, width, edge, 0.38f, 0.01f, 0.02f);
    quad(0.0f, 0.0f, edge, height, 0.40f, 0.02f, 0.02f);
    quad(width - edge, 0.0f, edge, height, 0.40f, 0.02f, 0.02f);
    quad(0.0f, 0.0f, width, edge * 0.45f, 0.62f, 0.04f, 0.03f);
    quad(0.0f, height - edge * 0.45f, width, edge * 0.45f, 0.58f, 0.03f, 0.03f);
    quad(0.0f, 0.0f, edge * 0.45f, height, 0.60f, 0.04f, 0.03f);
    quad(width - edge * 0.45f, 0.0f, edge * 0.45f, height, 0.60f, 0.04f, 0.03f);

    for (int i = 0; i < 18; ++i) {
        const float t = static_cast<float>(i) / 17.0f;
        const float dripW = 10.0f + static_cast<float>((i * 17) % 16);
        const float dripH = 18.0f + static_cast<float>((i * 29) % 46);
        const float x = 8.0f + t * (width - 24.0f);
        quad(x, 0.0f, dripW, dripH, 0.55f, 0.03f, 0.03f);
        quad(x + 3.0f, height - dripH * 0.7f, dripW * 0.7f, dripH * 0.7f, 0.48f, 0.02f, 0.02f);
    }
    for (int i = 0; i < 12; ++i) {
        const float t = static_cast<float>(i) / 11.0f;
        const float blobW = 16.0f + static_cast<float>((i * 13) % 22);
        const float blobH = 22.0f + static_cast<float>((i * 19) % 36);
        const float y = 10.0f + t * (height - 40.0f);
        quad(0.0f, y, blobW, blobH, 0.52f, 0.03f, 0.03f);
        quad(width - blobW, y + 6.0f, blobW, blobH, 0.50f, 0.02f, 0.03f);
    }

    m_hudCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_hudVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
        m_context->Unmap(m_hudVB.Get(), 0);
    }
}

void GameWindow::writeHud() {
    std::vector<Vertex> verts(kHudVertexCapacity);
    unsigned count = 0;
    const float width = static_cast<float>(m_clientW);
    const float height = static_cast<float>(m_clientH);

    auto ndcX = [&](float px) { return px / width * 2.0f - 1.0f; };
    auto ndcY = [&](float py) { return 1.0f - py / height * 2.0f; };
    auto quad = [&](float x, float y, float w, float h, float r, float g, float b) {
        if (count + 6 > kHudVertexCapacity) {
            return;
        }
        const float x0 = ndcX(x);
        const float y0 = ndcY(y);
        const float x1 = ndcX(x + w);
        const float y1 = ndcY(y + h);
        verts[count++] = {x0, y0, 0, r, g, b};
        verts[count++] = {x1, y0, 0, r, g, b};
        verts[count++] = {x1, y1, 0, r, g, b};
        verts[count++] = {x0, y0, 0, r, g, b};
        verts[count++] = {x1, y1, 0, r, g, b};
        verts[count++] = {x0, y1, 0, r, g, b};
    };

    const int digits[10][15] = {
        {1,1,1, 1,0,1, 1,0,1, 1,0,1, 1,1,1},
        {0,1,0, 1,1,0, 0,1,0, 0,1,0, 1,1,1},
        {1,1,1, 0,0,1, 1,1,1, 1,0,0, 1,1,1},
        {1,1,1, 0,0,1, 1,1,1, 0,0,1, 1,1,1},
        {1,0,1, 1,0,1, 1,1,1, 0,0,1, 0,0,1},
        {1,1,1, 1,0,0, 1,1,1, 0,0,1, 1,1,1},
        {1,1,1, 1,0,0, 1,1,1, 1,0,1, 1,1,1},
        {1,1,1, 0,0,1, 0,0,1, 0,0,1, 0,0,1},
        {1,1,1, 1,0,1, 1,1,1, 1,0,1, 1,1,1},
        {1,1,1, 1,0,1, 1,1,1, 0,0,1, 1,1,1},
    };
    auto drawDigit = [&](int digit, float x, float y, float scale, float r, float g, float b) {
        if (digit < 0 || digit > 9) {
            return;
        }
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < 3; ++col) {
                if (digits[digit][row * 3 + col]) {
                    quad(x + col * scale, y + row * scale, scale - 1.0f, scale - 1.0f, r, g, b);
                }
            }
        }
    };
    auto drawNumber = [&](int value, float x, float y, float scale) {
        if (value < 0) {
            value = 0;
        }
        if (value > 99) {
            value = 99;
        }
        if (value >= 10) {
            drawDigit(value / 10, x, y, scale, 0.95f, 0.95f, 0.92f);
            drawDigit(value % 10, x + scale * 3.4f, y, scale, 0.95f, 0.95f, 0.92f);
        } else {
            drawDigit(value, x, y, scale, 0.95f, 0.95f, 0.92f);
        }
    };
    auto drawScore = [&](int value, float x, float y, float scale, float r, float g, float b) {
        if (value < 0) {
            value = 0;
        }
        if (value > 99999) {
            value = 99999;
        }
        char digitsText[8] = {};
        sprintf_s(digitsText, "%d", value);
        float cursor = x;
        for (int i = 0; digitsText[i] != '\0'; ++i) {
            drawDigit(digitsText[i] - '0', cursor, y, scale, r, g, b);
            cursor += scale * 3.4f;
        }
    };
    const unsigned char letters[26][5] = {
        {0x0E,0x11,0x1F,0x11,0x11},{0x1E,0x11,0x1E,0x11,0x1E},{0x0E,0x11,0x10,0x11,0x0E},{0x1E,0x11,0x11,0x11,0x1E},
        {0x1F,0x10,0x1E,0x10,0x1F},{0x1F,0x10,0x1E,0x10,0x10},{0x0E,0x11,0x17,0x11,0x0E},{0x11,0x11,0x1F,0x11,0x11},
        {0x0E,0x04,0x04,0x04,0x0E},{0x01,0x01,0x01,0x11,0x0E},{0x11,0x12,0x1C,0x12,0x11},{0x10,0x10,0x10,0x10,0x1F},
        {0x11,0x1B,0x15,0x11,0x11},{0x11,0x19,0x15,0x13,0x11},{0x0E,0x11,0x11,0x11,0x0E},{0x1E,0x11,0x1E,0x10,0x10},
        {0x0E,0x11,0x11,0x15,0x0E},{0x1E,0x11,0x1E,0x12,0x11},{0x0F,0x10,0x0E,0x01,0x1E},{0x1F,0x04,0x04,0x04,0x04},
        {0x11,0x11,0x11,0x11,0x0E},{0x11,0x11,0x11,0x0A,0x04},{0x11,0x11,0x15,0x1B,0x11},{0x11,0x0A,0x04,0x0A,0x11},
        {0x11,0x0A,0x04,0x04,0x04},{0x1F,0x02,0x04,0x08,0x1F},
    };
    auto drawChar = [&](char ch, float x, float y, float scale, float r, float g, float b) {
        if (ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
        }
        if (ch < 'A' || ch > 'Z') {
            return;
        }
        const unsigned char* rows = letters[ch - 'A'];
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (rows[row] & (1 << (4 - col))) {
                    quad(x + col * scale, y + row * scale, scale - 0.4f, scale - 0.4f, r, g, b);
                }
            }
        }
    };
    auto drawText = [&](const char* text, float x, float y, float scale, float r, float g, float b) {
        float cursor = x;
        for (int i = 0; text[i] != '\0'; ++i) {
            if (text[i] == ' ' || text[i] == '_') {
                cursor += scale * 3.0f;
                continue;
            }
            if (text[i] >= '0' && text[i] <= '9') {
                drawDigit(text[i] - '0', cursor, y, scale, r, g, b);
                cursor += scale * 4.0f;
                continue;
            }
            drawChar(text[i], cursor, y, scale, r, g, b);
            cursor += scale * 6.0f;
        }
    };
    auto textWidthOf = [&](const char* text, float scale) {
        float textW = 0.0f;
        for (int c = 0; text[c] != '\0'; ++c) {
            if (text[c] == ' ' || text[c] == '_') {
                textW += scale * 3.0f;
            } else if (text[c] >= '0' && text[c] <= '9') {
                textW += scale * 4.0f;
            } else {
                textW += scale * 6.0f;
            }
        }
        return textW;
    };

    if (m_winTimer > 0.0f) {
        const char* result = "DRAW";
        float rr = 0.96f;
        float rg = 0.96f;
        float rb = 0.96f;
        if (m_winTeam == kTeamRed) {
            result = "RED WINS";
            rr = 0.95f;
            rg = 0.28f;
            rb = 0.24f;
        } else if (m_winTeam == kTeamBlue) {
            result = "BLUE WINS";
            rr = 0.30f;
            rg = 0.58f;
            rb = 0.98f;
        }
        const float scale = 8.0f;
        const float resultW = textWidthOf(result, scale);
        drawText(result, (width - resultW) * 0.5f, height * 0.5f - 28.0f, scale, rr, rg, rb);
        m_hudCount = count;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (count > 0 && SUCCEEDED(m_context->Map(m_hudVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
            m_context->Unmap(m_hudVB.Get(), 0);
        }
        return;
    }

    const float slot = 54.0f;
    const float gap = 8.0f;
    const float barW = slot * 6.0f + gap * 5.0f;
    const float barX = (width - barW) * 0.5f;
    quad(18.0f, 18.0f, 180.0f, 16.0f, 0.12f, 0.12f, 0.14f);
    quad(18.0f, 18.0f, 180.0f * (m_health / 100.0f), 16.0f, 0.72f, 0.16f, 0.16f);
    drawNumber(static_cast<int>(m_health + 0.5f), 206.0f, 16.0f, 3.0f);

    const float barY = height - slot - 10.0f;
    for (int i = 0; i < 6; ++i) {
        const float x = barX + static_cast<float>(i) * (slot + gap);
        const bool selected = i == m_hotbar;
        quad(x - 2.0f, barY - 2.0f, slot + 4.0f, slot + 4.0f, selected ? 0.95f : 0.18f, selected ? 0.82f : 0.18f, selected ? 0.28f : 0.20f);
        quad(x, barY, slot, slot, 0.08f, 0.09f, 0.11f);
        drawDigit(i + 1, x + 4.0f, barY + 4.0f, 3.0f, 0.75f, 0.78f, 0.82f);
        if (m_hotbarId[i] == 1) {
            drawText(m_weaponPapLevel[m_weaponIndex] > 0 ? "PAP" : weaponDef(m_weaponIndex).shortName, x + 8.0f, barY + 18.0f, 1.7f, m_weaponPapLevel[m_weaponIndex] > 0 ? 0.95f : 0.90f, m_weaponPapLevel[m_weaponIndex] > 0 ? 0.78f : 0.90f, m_weaponPapLevel[m_weaponIndex] > 0 ? 0.22f : 0.86f);
            drawNumber(m_mag[m_weaponIndex], x + 8.0f, barY + 36.0f, 2.2f);
            drawText("INF", x + 30.0f, barY + 38.0f, 1.4f, 0.72f, 0.74f, 0.70f);
        }
        if (m_hotbarId[i] == 2) {
            quad(x + 16.0f, barY + 16.0f, 22.0f, 22.0f, 0.22f, 0.38f, 0.20f);
            drawNumber(m_hotbarCount[i], x + 28.0f, barY + 36.0f, 3.0f);
        }
        if (m_hotbarId[i] == 5) {
            quad(x + 14.0f, barY + 16.0f, 26.0f, 22.0f, 0.90f, 0.90f, 0.88f);
            quad(x + 24.0f, barY + 18.0f, 6.0f, 18.0f, 0.78f, 0.16f, 0.16f);
            quad(x + 18.0f, barY + 24.0f, 18.0f, 6.0f, 0.78f, 0.16f, 0.16f);
            drawNumber(m_hotbarCount[i], x + 28.0f, barY + 36.0f, 3.0f);
        }
    }

    {
        quad(width * 0.5f - 150.0f, 14.0f, 300.0f, 36.0f, 0.08f, 0.08f, 0.10f);
        drawText("BLUE", width * 0.5f - 138.0f, 22.0f, 2.2f, 0.35f, 0.62f, 0.98f);
        drawScore(m_blueScore, width * 0.5f - 78.0f, 20.0f, 3.0f, 0.55f, 0.75f, 1.0f);
        drawText("RED", width * 0.5f + 28.0f, 22.0f, 2.2f, 0.95f, 0.32f, 0.28f);
        drawScore(m_redScore, width * 0.5f + 78.0f, 20.0f, 3.0f, 1.0f, 0.45f, 0.40f);
        if (m_zombies) {
            drawText("ZOMBIES", 18.0f, 42.0f, 2.0f, 0.28f, 0.92f, 0.32f);
            drawText("ROUND", 18.0f, 68.0f, 2.0f, 0.92f, 0.92f, 0.88f);
            drawScore(m_zombieRound, 92.0f, 66.0f, 2.4f, 0.55f, 0.98f, 0.42f);
            drawText("POINTS", 18.0f, 94.0f, 2.0f, 0.92f, 0.92f, 0.88f);
            drawScore(m_zombiePoints, 108.0f, 92.0f, 2.4f, 0.98f, 0.86f, 0.28f);
            const float papDx = m_playerX - kPapX;
            const float papDz = m_playerZ - kPapZ;
            if (papDx * papDx + papDz * papDz <= kPapRange * kPapRange) {
                const char* papPrompt = "NEED 5000 POINTS";
                if (m_papUses >= kPapMaxUses) {
                    papPrompt = "PACK A PUNCH MAXED";
                } else if (m_zombiePoints >= kPapCost) {
                    papPrompt = "PRESS E TO PACK A PUNCH";
                }
                drawText(papPrompt, width * 0.5f - 150.0f, height * 0.62f, 2.0f, 0.95f, 0.82f, 0.22f);
            }
        } else if (m_team == kTeamRed) {
            drawText("TEAM RED", 18.0f, 42.0f, 2.0f, 0.95f, 0.32f, 0.28f);
        } else {
            drawText("TEAM BLUE", 18.0f, 42.0f, 2.0f, 0.35f, 0.62f, 0.98f);
        }
        const int matchSec = static_cast<int>(m_matchLeft + 0.5f);
        const int matchMin = matchSec / 60;
        const int matchRem = matchSec % 60;
        drawNumber(matchMin, width * 0.5f - 36.0f, 54.0f, 2.2f);
        drawText(":", width * 0.5f - 8.0f, 54.0f, 2.2f, 0.92f, 0.92f, 0.88f);
        drawDigit(matchRem / 10, width * 0.5f + 4.0f, 54.0f, 2.2f, 0.95f, 0.95f, 0.92f);
        drawDigit(matchRem % 10, width * 0.5f + 4.0f + 2.2f * 3.4f, 54.0f, 2.2f, 0.95f, 0.95f, 0.92f);
        if (m_mortarReady && !m_loadoutOpen) {
            const char* prompt = m_mortarAiming ? "CLICK U TO FIRE MORTAR" : "click u for mortar strike";
            float textW = 0.0f;
            for (int c = 0; prompt[c] != '\0'; ++c) {
                textW += (prompt[c] == ' ' || prompt[c] == '_') ? 6.0f : 12.0f;
            }
            const float promptX = (width - textW) * 0.5f;
            quad(promptX - 12.0f, 54.0f, textW + 24.0f, 22.0f, 0.18f, 0.05f, 0.05f);
            drawText(prompt, promptX, 58.0f, 2.0f, 0.98f, 0.86f, 0.28f);
        }
        if (m_gasReady && !m_loadoutOpen) {
            const char* prompt = m_gasAiming ? "CLICK Y TO DROP GAS" : "click y for gas strike";
            float textW = 0.0f;
            for (int c = 0; prompt[c] != '\0'; ++c) {
                textW += (prompt[c] == ' ' || prompt[c] == '_') ? 6.0f : 12.0f;
            }
            const float promptX = (width - textW) * 0.5f;
            const float promptY = m_mortarReady ? 80.0f : 54.0f;
            quad(promptX - 12.0f, promptY, textW + 24.0f, 22.0f, 0.16f, 0.14f, 0.04f);
            drawText(prompt, promptX, promptY + 4.0f, 2.0f, 0.95f, 0.88f, 0.22f);
        }
        if (m_fireReady && !m_loadoutOpen) {
            const char* prompt = m_fireAiming ? "CLICK H TO DROP FIREBOMB" : "click h for firebomb";
            float textW = 0.0f;
            for (int c = 0; prompt[c] != '\0'; ++c) {
                textW += (prompt[c] == ' ' || prompt[c] == '_') ? 6.0f : 12.0f;
            }
            const float promptX = (width - textW) * 0.5f;
            float promptY = 54.0f;
            if (m_mortarReady) {
                promptY += 26.0f;
            }
            if (m_gasReady) {
                promptY += 26.0f;
            }
            quad(promptX - 12.0f, promptY, textW + 24.0f, 22.0f, 0.20f, 0.08f, 0.03f);
            drawText(prompt, promptX, promptY + 4.0f, 2.0f, 0.98f, 0.52f, 0.16f);
        }
        {
            const float streakX = 18.0f;
            const float streakY = height - 86.0f;
            float streakW = 360.0f;
            if (streakX + streakW > barX - 16.0f) {
                streakW = barX - 16.0f - streakX;
            }
            if (streakW < 180.0f) {
                streakW = 180.0f;
            }
            const float streakH = 14.0f;
            int cycle = 0;
            if (m_streakKills > 0) {
                cycle = ((m_streakKills - 1) % 16) + 1;
            }
            const float fill = static_cast<float>(cycle) / 16.0f;
            quad(streakX - 6.0f, streakY - 22.0f, streakW + 12.0f, 58.0f, 0.06f, 0.06f, 0.07f);
            drawText("KILLS", streakX, streakY - 18.0f, 1.6f, 0.86f, 0.86f, 0.82f);
            drawScore(m_kills, streakX + 62.0f, streakY - 20.0f, 2.2f, 0.98f, 0.86f, 0.32f);
            quad(streakX, streakY, streakW, streakH, 0.14f, 0.14f, 0.16f);
            quad(streakX, streakY, streakW * fill, streakH, 0.92f, 0.42f, 0.12f);
            const int marks[3] = {8, 12, 16};
            const char* names[3] = {"MORTAR", "GAS", "FIREBOMB"};
            for (int i = 0; i < 3; ++i) {
                const float markX = streakX + streakW * (static_cast<float>(marks[i]) / 16.0f);
                const bool lit = cycle >= marks[i] || (m_streakKills >= marks[i] && cycle == 16);
                quad(markX - 1.0f, streakY - 3.0f, 2.0f, streakH + 6.0f, lit ? 0.98f : 0.55f, lit ? 0.82f : 0.55f, lit ? 0.28f : 0.50f);
                float nameW = 0.0f;
                for (int c = 0; names[i][c] != '\0'; ++c) {
                    nameW += 7.2f;
                }
                float nameX = markX - nameW * 0.5f;
                if (i == 0) {
                    nameX = streakX + streakW * 0.50f - nameW * 0.5f;
                }
                if (nameX < streakX) {
                    nameX = streakX;
                }
                if (nameX + nameW > streakX + streakW) {
                    nameX = streakX + streakW - nameW;
                }
                drawText(names[i], nameX, streakY + 18.0f, 1.2f, lit ? 0.98f : 0.62f, lit ? 0.78f : 0.62f, lit ? 0.28f : 0.58f);
            }
        }
        if (insideGas(m_playerX, m_playerY, m_playerZ) && !m_gasMask && !m_loadoutOpen) {
            const char* prompt = "PRESS G TO EQUIP GAS MASK";
            float textW = 0.0f;
            for (int c = 0; prompt[c] != '\0'; ++c) {
                textW += (prompt[c] == ' ' || prompt[c] == '_') ? 6.0f : 12.0f;
            }
            const float promptX = (width - textW) * 0.5f;
            const bool flashRed = std::fmod(m_gasPromptTime, 0.40f) < 0.20f;
            const float pr = flashRed ? 0.98f : 0.98f;
            const float pg = flashRed ? 0.16f : 0.96f;
            const float pb = flashRed ? 0.12f : 0.96f;
            quad(promptX - 12.0f, 108.0f, textW + 24.0f, 24.0f, flashRed ? 0.28f : 0.12f, flashRed ? 0.04f : 0.12f, flashRed ? 0.04f : 0.12f);
            drawText(prompt, promptX, 112.0f, 2.0f, pr, pg, pb);
        }
        if (m_unstuckWarn > 0.0f && !m_loadoutOpen) {
            const char* warn = "you will respawn at your teams base";
            float textW = 0.0f;
            for (int c = 0; warn[c] != '\0'; ++c) {
                textW += (warn[c] == ' ' || warn[c] == '_') ? 6.0f : 12.0f;
            }
            const float warnX = (width - textW) * 0.5f;
            quad(warnX - 12.0f, 82.0f, textW + 24.0f, 22.0f, 0.22f, 0.06f, 0.05f);
            drawText(warn, warnX, 86.0f, 2.0f, 0.98f, 0.78f, 0.28f);
        }
    }
    {
        const DirectX::XMMATRIX viewProj = DirectX::XMLoadFloat4x4(&m_hudViewProj);
        for (int i = 0; i < kMaxRemotes; ++i) {
            if (!m_remoteLive[i] || m_remoteHealth[i] <= 0.0f) {
                continue;
            }
            const DirectX::XMVECTOR world = DirectX::XMVectorSet(m_remoteX[i], m_remoteY[i] + 1.18f, m_remoteZ[i], 1.0f);
            const DirectX::XMVECTOR clip = DirectX::XMVector3TransformCoord(world, viewProj);
            const float ndcX = DirectX::XMVectorGetX(clip);
            const float ndcY = DirectX::XMVectorGetY(clip);
            const float ndcZ = DirectX::XMVectorGetZ(clip);
            if (ndcZ < 0.0f || ndcZ > 1.0f || ndcX < -1.1f || ndcX > 1.1f || ndcY < -1.1f || ndcY > 1.1f) {
                continue;
            }
            char label[48];
            const char* name = m_remoteName[i][0] ? m_remoteName[i] : "PLAYER";
            if (m_wallhack) {
                sprintf_s(label, "%s  %d", name, m_remoteKills[i]);
            } else {
                strncpy_s(label, name, _TRUNCATE);
            }
            const float sx = (ndcX * 0.5f + 0.5f) * width;
            const float sy = (0.5f - ndcY * 0.5f) * height;
            float textW = 0.0f;
            for (int c = 0; label[c] != '\0'; ++c) {
                textW += (label[c] == ' ' || label[c] == '_') ? 6.0f : 12.0f;
            }
            const bool red = m_remoteTeam[i] == kTeamRed;
            drawText(label, sx - textW * 0.5f, sy - 10.0f, 2.0f, red ? 0.95f : 0.40f, red ? 0.32f : 0.62f, red ? 0.28f : 0.98f);
        }
        for (int i = 0; i < kDummyMax; ++i) {
            if (!m_dummyLive[i] || m_dummyHealth[i] <= 0.0f) {
                continue;
            }
            const DirectX::XMVECTOR world = DirectX::XMVectorSet(m_dummyX[i], m_dummyY[i] + 1.18f, m_dummyZ[i], 1.0f);
            const DirectX::XMVECTOR clip = DirectX::XMVector3TransformCoord(world, viewProj);
            const float ndcX = DirectX::XMVectorGetX(clip);
            const float ndcY = DirectX::XMVectorGetY(clip);
            const float ndcZ = DirectX::XMVectorGetZ(clip);
            if (ndcZ < 0.0f || ndcZ > 1.0f || ndcX < -1.1f || ndcX > 1.1f || ndcY < -1.1f || ndcY > 1.1f) {
                continue;
            }
            const float sx = (ndcX * 0.5f + 0.5f) * width;
            const float sy = (0.5f - ndcY * 0.5f) * height;
            if (m_zombies) {
                continue;
            }
            const bool red = m_dummyTeamOf[i] == kTeamRed;
            drawText("DUMMY", sx - 30.0f, sy - 10.0f, 2.0f, red ? 0.95f : 0.40f, red ? 0.32f : 0.62f, red ? 0.28f : 0.98f);
        }
        auto reviveSign = [&](float x, float y, float z) {
            const DirectX::XMVECTOR world = DirectX::XMVectorSet(x, y + 0.72f, z, 1.0f);
            const DirectX::XMVECTOR clip = DirectX::XMVector3TransformCoord(world, viewProj);
            const float ndcX = DirectX::XMVectorGetX(clip);
            const float ndcY = DirectX::XMVectorGetY(clip);
            const float ndcZ = DirectX::XMVectorGetZ(clip);
            if (ndcZ < 0.0f || ndcZ > 1.0f || ndcX < -1.15f || ndcX > 1.15f || ndcY < -1.15f || ndcY > 1.15f) {
                return;
            }
            const float sx = (ndcX * 0.5f + 0.5f) * width;
            const float sy = (0.5f - ndcY * 0.5f) * height;
            quad(sx - 7.0f, sy - 7.0f, 14.0f, 14.0f, 0.08f, 0.28f, 0.10f);
            quad(sx - 1.5f, sy - 5.0f, 3.0f, 10.0f, 0.28f, 0.95f, 0.34f);
            quad(sx - 5.0f, sy - 1.5f, 10.0f, 3.0f, 0.28f, 0.95f, 0.34f);
        };
        for (int i = 0; i < kMaxRemotes; ++i) {
            if (m_remoteLive[i] && m_remoteHealth[i] <= 0.0f && m_remoteRevivable[i] && remoteIsTeammate(i)) {
                reviveSign(m_remoteX[i], m_remoteY[i], m_remoteZ[i]);
            }
        }
        for (int i = 0; i < kDummyMax; ++i) {
            if (m_dummyLive[i] && m_dummyHealth[i] <= 0.0f && m_dummyRevivable[i] && dummyIsTeammate(i)) {
                reviveSign(m_dummyX[i], m_dummyY[i], m_dummyZ[i]);
            }
        }
    }

    const bool scoped = m_aiming && m_hotbarId[m_hotbar] == 1 && !m_loadoutOpen && !m_inventoryOpen && weaponDef(m_weaponIndex).sniper;
    if (m_gasMask && !scoped && !m_loadoutOpen && !m_inventoryOpen) {
        const float cy = height * 0.5f;
        const float radius = (width < height ? width : height) * 0.28f;
        const float radiusSq = radius * radius;
        const float leftCx = width * 0.5f - radius * 0.72f;
        const float rightCx = width * 0.5f + radius * 0.72f;
        for (float y = 0.0f; y < height; y += 3.0f) {
            const float dy = (y + 1.5f) - cy;
            const float inside = radiusSq - dy * dy;
            if (inside <= 0.0f) {
                quad(0.0f, y, width, 4.0f, 0.03f, 0.03f, 0.03f);
                continue;
            }
            const float half = std::sqrt(inside);
            const float left0 = leftCx - half;
            const float left1 = leftCx + half;
            const float right0 = rightCx - half;
            const float right1 = rightCx + half;
            if (left0 > 0.0f) {
                quad(0.0f, y, left0, 4.0f, 0.03f, 0.03f, 0.03f);
            }
            if (right0 > left1) {
                quad(left1, y, right0 - left1, 4.0f, 0.03f, 0.03f, 0.03f);
            }
            if (right1 < width) {
                quad(right1, y, width - right1, 4.0f, 0.03f, 0.03f, 0.03f);
            }
        }
    }
    if (scoped) {
        const float cx = width * 0.5f;
        const float cy = height * 0.5f;
        const float radius = (width < height ? width : height) * 0.42f;
        const float radiusSq = radius * radius;
        for (float y = 0.0f; y < height; y += 2.0f) {
            const float dy = (y + 1.0f) - cy;
            const float inside = radiusSq - dy * dy;
            if (inside <= 0.0f) {
                quad(0.0f, y, width, 3.0f, 0.02f, 0.02f, 0.02f);
                continue;
            }
            const float half = std::sqrt(inside);
            const float left = cx - half;
            const float rightEdge = cx + half;
            if (left > 0.0f) {
                quad(0.0f, y, left, 3.0f, 0.02f, 0.02f, 0.02f);
            }
            if (rightEdge < width) {
                quad(rightEdge, y, width - rightEdge, 3.0f, 0.02f, 0.02f, 0.02f);
            }
        }
        quad(cx - radius, cy - 1.0f, radius * 2.0f, 2.0f, 0.05f, 0.05f, 0.05f);
        quad(cx - 1.0f, cy - radius, 2.0f, radius * 2.0f, 0.05f, 0.05f, 0.05f);
        quad(cx - 3.0f, cy - 3.0f, 6.0f, 6.0f, 0.82f, 0.12f, 0.10f);
    } else if (m_hotbarId[m_hotbar] == 1 && !m_loadoutOpen && !m_inventoryOpen) {
        const float cx = width * 0.5f;
        const float cy = height * 0.5f;
        const float gap = m_aiming ? 4.0f : 6.0f;
        const float arm = m_aiming ? 8.0f : 8.0f;
        const float thick = 2.0f;
        const float cr = m_crossR;
        const float cg = m_crossG;
        const float cb = m_crossB;
        quad(cx - gap - arm, cy - thick * 0.5f, arm, thick, cr, cg, cb);
        quad(cx + gap, cy - thick * 0.5f, arm, thick, cr, cg, cb);
        quad(cx - thick * 0.5f, cy - gap - arm, thick, arm, cr, cg, cb);
        quad(cx - thick * 0.5f, cy + gap, thick, arm, cr, cg, cb);
    }
    if (m_hitMarker > 0.0f) {
        const float cx = width * 0.5f;
        const float cy = height * 0.5f;
        const float mark = 7.0f;
        const float fade = m_hitMarker / 0.18f;
        const float hr = 0.95f;
        const float hg = 0.18f + 0.55f * fade;
        const float hb = 0.16f;
        quad(cx - mark - 3.0f, cy - mark - 3.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx - mark - 3.0f, cy - mark - 3.0f, 2.0f, 5.0f, hr, hg, hb);
        quad(cx + mark - 2.0f, cy - mark - 3.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx + mark + 1.0f, cy - mark - 3.0f, 2.0f, 5.0f, hr, hg, hb);
        quad(cx - mark - 3.0f, cy + mark + 1.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx - mark - 3.0f, cy + mark - 2.0f, 2.0f, 5.0f, hr, hg, hb);
        quad(cx + mark - 2.0f, cy + mark + 1.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx + mark + 1.0f, cy + mark - 2.0f, 2.0f, 5.0f, hr, hg, hb);
    }

    if (m_loadoutOpen) {
        quad(0.0f, 0.0f, width, height, 0.04f, 0.05f, 0.07f);
        quad(0.0f, 0.0f, width, 54.0f, 0.08f, 0.09f, 0.12f);
        drawText("LOADOUT", 28.0f, 18.0f, 3.2f, 0.95f, 0.78f, 0.28f);
        drawText("PRESS B TO CLOSE", width - 250.0f, 22.0f, 2.0f, 0.70f, 0.72f, 0.76f);

        const float cardW = 148.0f;
        const float cardH = 78.0f;
        const float gridX = 28.0f;
        const float gridY = 78.0f;
        for (int i = 0; i < kWeaponCount; ++i) {
            const int col = i % 3;
            const int row = i / 3;
            const float x = gridX + static_cast<float>(col) * (cardW + 10.0f);
            const float y = gridY + static_cast<float>(row) * (cardH + 10.0f);
            const bool selected = i == m_weaponIndex;
            const bool hover = m_loadoutMouseX >= static_cast<int>(x) && m_loadoutMouseX <= static_cast<int>(x + cardW) &&
                               m_loadoutMouseY >= static_cast<int>(y) && m_loadoutMouseY <= static_cast<int>(y + cardH);
            quad(x, y, cardW, cardH, selected ? 0.22f : (hover ? 0.16f : 0.10f), selected ? 0.18f : 0.11f, selected ? 0.08f : 0.13f);
            quad(x, y, 4.0f, cardH, selected ? 0.95f : 0.28f, selected ? 0.72f : 0.30f, selected ? 0.22f : 0.34f);
            drawText(weaponDef(i).name, x + 12.0f, y + 16.0f, 1.8f, 0.94f, 0.94f, 0.90f);
            drawText(weaponDef(i).automatic ? "AUTO" : "SEMI", x + 12.0f, y + 42.0f, 1.6f, weaponDef(i).automatic ? 0.95f : 0.55f, weaponDef(i).automatic ? 0.55f : 0.78f, 0.28f);
        }

        const float equipX = width * 0.5f - 110.0f;
        quad(equipX, height - 168.0f, 220.0f, 36.0f, 0.72f, 0.48f, 0.12f);
        drawText("EQUIP SLOT 1", equipX + 32.0f, height - 158.0f, 1.8f, 0.08f, 0.08f, 0.08f);
        drawText(weaponDef(m_weaponIndex).name, width * 0.5f - 80.0f, height - 204.0f, 2.2f, 0.95f, 0.95f, 0.92f);
    }

    if (m_leaderboardOpen) {
        const float panelW = 360.0f;
        const float panelH = 280.0f;
        const float panelX = (width - panelW) * 0.5f;
        const float panelY = (height - panelH) * 0.5f;
        quad(panelX, panelY, panelW, panelH, 0.06f, 0.07f, 0.09f);
        drawText("LEADERBOARD", panelX + 96.0f, panelY + 14.0f, 2.0f, 0.95f, 0.92f, 0.78f);
        drawText(m_playerName, panelX + 24.0f, panelY + 48.0f, 1.8f, m_team == kTeamRed ? 0.95f : 0.40f, m_team == kTeamRed ? 0.32f : 0.62f, m_team == kTeamRed ? 0.28f : 0.98f);
        drawNumber(m_kills, panelX + 280.0f, panelY + 48.0f, 2.0f);
        float rowY = panelY + 74.0f;
        for (int i = 0; i < kMaxRemotes; ++i) {
            if (!m_remoteLive[i]) {
                continue;
            }
            const char* label = m_remoteName[i][0] ? m_remoteName[i] : "PLAYER";
            const bool red = m_remoteTeam[i] == kTeamRed;
            drawText(label, panelX + 24.0f, rowY, 1.8f, red ? 0.95f : 0.40f, red ? 0.32f : 0.62f, red ? 0.28f : 0.98f);
            drawNumber(m_remoteKills[i], panelX + 280.0f, rowY, 2.0f);
            rowY += 24.0f;
        }
    }

    if (m_killNoticeTime > 0.0f && m_killNotice[0] != '\0') {
        char notice[48];
        sprintf_s(notice, "You Killed: %s", m_killNotice);
        float noticeW = 0.0f;
        for (int c = 0; notice[c] != '\0'; ++c) {
            noticeW += (notice[c] == ' ' || notice[c] == '_') ? 6.0f : 12.0f;
        }
        drawText(notice, (width - noticeW) * 0.5f, height - 92.0f, 2.0f, 0.95f, 0.16f, 0.14f);
    }

    if (!m_dead) {
        bool canHelp = false;
        for (int i = 0; i < kMaxRemotes && !canHelp; ++i) {
            if (!m_remoteLive[i] || m_remoteHealth[i] > 0.0f || !m_remoteRevivable[i] || !remoteIsTeammate(i)) {
                continue;
            }
            const float dx = m_remoteX[i] - m_playerX;
            const float dy = m_remoteY[i] - m_playerY;
            const float dz = m_remoteZ[i] - m_playerZ;
            if (dx * dx + dy * dy + dz * dz <= 100.0f) {
                canHelp = true;
            }
        }
        for (int i = 0; i < kDummyMax && !canHelp; ++i) {
            if (!m_dummyLive[i] || m_dummyHealth[i] > 0.0f || !m_dummyRevivable[i] || !dummyIsTeammate(i)) {
                continue;
            }
            const float dx = m_dummyX[i] - m_playerX;
            const float dy = m_dummyY[i] - m_playerY;
            const float dz = m_dummyZ[i] - m_playerZ;
            if (dx * dx + dy * dy + dz * dz <= 100.0f) {
                canHelp = true;
            }
        }
        if (canHelp || m_reviveTime > 0.0f) {
            drawText("HOLD E TO REVIVE", width * 0.5f - 96.0f, height * 0.5f + 36.0f, 2.0f, 0.28f, 0.92f, 0.34f);
            const float barW = 220.0f;
            const float barX = (width - barW) * 0.5f;
            const float fill = m_reviveTime / kReviveSeconds;
            quad(barX, height * 0.5f + 58.0f, barW, 12.0f, 0.08f, 0.10f, 0.08f);
            quad(barX, height * 0.5f + 58.0f, barW * (fill > 1.0f ? 1.0f : fill), 12.0f, 0.24f, 0.90f, 0.32f);
        }
    }

    if (m_zombies && m_zombieBanner > 0.0f && m_countdown <= 0.0f) {
        char roundText[16] = {};
        sprintf_s(roundText, "ROUND %d", m_zombieRound);
        const float roundW = textWidthOf(roundText, 7.0f);
        drawText(roundText, (width - roundW) * 0.5f, height * 0.28f, 7.0f, 0.96f, 0.16f, 0.14f);
    }

    if (m_countdown > 0.0f || m_goTime > 0.0f) {
        if (m_goTime > 0.0f) {
            const char* go = "GO";
            const float goW = textWidthOf(go, 8.0f);
            drawText(go, (width - goW) * 0.5f, height * 0.5f - 28.0f, 8.0f, 0.96f, 0.94f, 0.78f);
        } else {
            int shown = static_cast<int>(std::ceil(m_countdown));
            if (shown < 1) {
                shown = 1;
            }
            if (shown > 5) {
                shown = 5;
            }
            char digit[2] = {static_cast<char>('0' + shown), '\0'};
            const float digitW = textWidthOf(digit, 8.0f);
            drawText(digit, (width - digitW) * 0.5f, height * 0.5f - 28.0f, 8.0f, 0.96f, 0.94f, 0.78f);
        }
    }

    if (m_inventoryOpen) {
        const float panelW = 280.0f;
        const float panelH = 220.0f;
        const float panelX = (width - panelW) * 0.5f;
        const float panelY = (height - panelH) * 0.5f;
        quad(panelX, panelY, panelW, panelH, 0.07f, 0.08f, 0.10f);
        quad(panelX + 8.0f, panelY + 8.0f, panelW - 16.0f, 28.0f, 0.14f, 0.16f, 0.20f);
        for (int i = 0; i < 12; ++i) {
            const int col = i % 4;
            const int row = i / 4;
            const float x = panelX + 18.0f + static_cast<float>(col) * 64.0f;
            const float y = panelY + 52.0f + static_cast<float>(row) * 52.0f;
            quad(x, y, 48.0f, 44.0f, 0.12f, 0.13f, 0.16f);
            if (m_bagId[i] == 2) {
                quad(x + 12.0f, y + 8.0f, 22.0f, 18.0f, 0.22f, 0.38f, 0.20f);
                drawNumber(m_bagCount[i], x + 16.0f, y + 28.0f, 2.5f);
            }
        }
    }

    if (m_loadoutOpen || m_inventoryOpen) {
        const float cx = static_cast<float>(m_loadoutMouseX);
        const float cy = static_cast<float>(m_loadoutMouseY);
        quad(cx, cy, 3.0f, 18.0f, 0.98f, 0.98f, 0.96f);
        quad(cx, cy, 14.0f, 3.0f, 0.98f, 0.98f, 0.96f);
        quad(cx + 3.0f, cy + 3.0f, 3.0f, 12.0f, 0.10f, 0.10f, 0.10f);
        quad(cx + 3.0f, cy + 3.0f, 9.0f, 3.0f, 0.10f, 0.10f, 0.10f);
        quad(cx + 6.0f, cy + 6.0f, 3.0f, 8.0f, 0.98f, 0.98f, 0.96f);
        quad(cx + 6.0f, cy + 10.0f, 7.0f, 3.0f, 0.98f, 0.98f, 0.96f);
    }

    if (m_feedCount > 0) {
        auto textWidth = [&](const char* text, float scale) {
            float widthPx = 0.0f;
            for (int c = 0; text && text[c] != '\0'; ++c) {
                if (text[c] == ' ' || text[c] == '_') {
                    widthPx += scale * 3.0f;
                } else if (text[c] >= '0' && text[c] <= '9') {
                    widthPx += scale * 4.0f;
                } else {
                    widthPx += scale * 6.0f;
                }
            }
            return widthPx;
        };
        const float scale = 1.7f;
        float feedY = 16.0f;
        for (int i = m_feedCount - 1; i >= 0; --i) {
            const char* killer = nameForId(m_feedKiller[i]);
            const char* victim = nameForId(m_feedVictim[i]);
            const char* weaponName = killWeaponName(m_feedWeapon[i]);
            const float killerW = textWidth(killer, scale);
            const float weaponW = textWidth(weaponName, scale);
            const float victimW = textWidth(victim, scale);
            const float gap = 10.0f;
            const float rowW = killerW + gap + weaponW + gap + victimW;
            const float rowX = width - 18.0f - rowW;
            const bool killerRed = teamForId(m_feedKiller[i]) == kTeamRed;
            const bool victimRed = teamForId(m_feedVictim[i]) == kTeamRed;
            quad(rowX - 8.0f, feedY - 3.0f, rowW + 16.0f, 16.0f, 0.05f, 0.05f, 0.06f);
            drawText(killer, rowX, feedY, scale, killerRed ? 0.95f : 0.40f, killerRed ? 0.32f : 0.62f, killerRed ? 0.28f : 0.98f);
            drawText(weaponName, rowX + killerW + gap, feedY, scale, 0.86f, 0.86f, 0.82f);
            drawText(victim, rowX + killerW + gap + weaponW + gap, feedY, scale, victimRed ? 0.95f : 0.40f, victimRed ? 0.32f : 0.62f, victimRed ? 0.28f : 0.98f);
            feedY += 18.0f;
        }
    }

    if (m_dead) {
        quad(width * 0.5f - 220.0f, height * 0.5f - 78.0f, 440.0f, 196.0f, 0.06f, 0.02f, 0.02f);
        const char* died = "You died nigga";
        float diedW = 0.0f;
        for (int c = 0; died[c] != '\0'; ++c) {
            diedW += (died[c] == ' ' || died[c] == '_') ? 12.0f : 24.0f;
        }
        drawText(died, (width - diedW) * 0.5f, height * 0.5f - 48.0f, 4.0f, 0.95f, 0.12f, 0.10f);
        const char* spaceHint = "PRESS SPACE TO RESPAWN";
        float spaceW = 0.0f;
        for (int c = 0; spaceHint[c] != '\0'; ++c) {
            spaceW += (spaceHint[c] == ' ' || spaceHint[c] == '_') ? 6.0f : 12.0f;
        }
        drawText(spaceHint, (width - spaceW) * 0.5f, height * 0.5f + 8.0f, 2.0f, 0.92f, 0.90f, 0.86f);
        if (m_canRevive) {
            drawText("TEAMMATES CAN REVIVE YOU", width * 0.5f - 144.0f, height * 0.5f + 32.0f, 1.8f, 0.28f, 0.92f, 0.34f);
        }
        const float boxX = width * 0.5f - 118.0f;
        const float boxY = height * 0.5f + 58.0f;
        quad(boxX, boxY, 22.0f, 22.0f, 0.18f, 0.18f, 0.18f);
        quad(boxX + 3.0f, boxY + 3.0f, 16.0f, 16.0f, 0.08f, 0.08f, 0.08f);
        if (m_autoRespawn) {
            quad(boxX + 6.0f, boxY + 6.0f, 10.0f, 10.0f, 0.90f, 0.18f, 0.14f);
        }
        drawText("AUTO RESPAWN", boxX + 32.0f, boxY + 4.0f, 2.0f, 0.92f, 0.90f, 0.86f);
        if (m_autoRespawn) {
            float left = 3.0f - m_deathTime;
            if (left < 0.0f) {
                left = 0.0f;
            }
            const char* wait = "RESPAWNING";
            float waitW = 0.0f;
            for (int c = 0; wait[c] != '\0'; ++c) {
                waitW += 12.0f;
            }
            drawText(wait, (width - waitW) * 0.5f, boxY + 36.0f, 2.0f, 0.95f, 0.42f, 0.28f);
            drawNumber(static_cast<int>(left + 0.99f), width * 0.5f + 70.0f, boxY + 34.0f, 2.4f);
        }
    }

    drawText("FPS", width - 92.0f, height - 28.0f, 1.8f, 0.86f, 0.90f, 0.78f);
    drawScore(m_fps, width - 52.0f, height - 30.0f, 2.0f, 0.95f, 0.95f, 0.88f);

    m_hudCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_hudVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
        m_context->Unmap(m_hudVB.Get(), 0);
    }
}

void GameWindow::drawWorldPass(bool includeWater, bool includeTerrain) {
    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    FrameCB frame = g_drawFrame;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    auto uploadSky = [&](float sky, float alpha, float sunPad) {
        if (FAILED(m_context->Map(m_frameCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            return;
        }
        frame.sky = sky;
        frame.alpha = alpha;
        frame.sunPad = sunPad;
        g_drawFrame = frame;
        std::memcpy(mapped.pData, &frame, sizeof(frame));
        m_context->Unmap(m_frameCB.Get(), 0);
    };

    uploadSky(1.0f, 1.0f, 0.0f);
    m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->IASetVertexBuffers(0, 1, m_skyVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_skyCount, 0);

    uploadSky(0.0f, 1.0f, 0.0f);
    m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
    if (includeTerrain) {
        m_context->IASetVertexBuffers(0, 1, m_floorVB.GetAddressOf(), &stride, &offset);
        m_context->IASetIndexBuffer(m_floorIB.Get(), DXGI_FORMAT_R32_UINT, 0);
        m_context->DrawIndexed(m_floorIndexCount, 0, 0);
    }

    if (m_sceneryCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_sceneryVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_sceneryCount, 0);
    }
    if (m_leafCount > 0 && m_leafVB) {
        uploadSky(0.0f, 0.42f, 0.0f);
        const float blendFactor[4] = {0, 0, 0, 0};
        m_context->OMSetBlendState(m_blend.Get(), blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_leafVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_leafCount, 0);
        m_context->OMSetBlendState(nullptr, blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        uploadSky(0.0f, 1.0f, 0.0f);
    }
    if (includeWater && m_waterCount > 0 && m_waterVB) {
        uploadSky(4.0f, 0.86f, 0.0f);
        const float blendFactor[4] = {0, 0, 0, 0};
        m_context->OMSetBlendState(m_blend.Get(), blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_waterVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_waterCount, 0);
        m_context->OMSetBlendState(nullptr, blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        uploadSky(0.0f, 1.0f, 0.0f);
    }
}

void GameWindow::renderPlanarReflection() {
    if (!m_reflectRTV || !m_reflectDSV || !m_sceneRTV) {
        return;
    }
    float eyeX = 0.0f, eyeY = 0.0f, eyeZ = 0.0f, fwdX = 0.0f, fwdY = 0.0f, fwdZ = 0.0f, rightX = 0.0f, rightZ = 0.0f, fov = kFovY;
    viewPose(eyeX, eyeY, eyeZ, fwdX, fwdY, fwdZ, rightX, rightZ, fov);
    float waterY = 0.0f;
    for (int i = 0; i < 9; ++i) {
        waterY += sceneryWaterHeight(-32.0f + static_cast<float>(i) * 8.0f);
    }
    waterY /= 9.0f;
    const DirectX::XMVECTOR eye = DirectX::XMVectorSet(eyeX, waterY * 2.0f - eyeY, eyeZ, 1.0f);
    const DirectX::XMVECTOR forward = DirectX::XMVector3Normalize(DirectX::XMVectorSet(fwdX, -fwdY, fwdZ, 0.0f));
    const DirectX::XMVECTOR right = DirectX::XMVectorSet(rightX, 0.0f, rightZ, 0.0f);
    const DirectX::XMVECTOR up = DirectX::XMVector3Cross(forward, right);
    const DirectX::XMVECTOR target = DirectX::XMVectorAdd(eye, forward);
    const float aspect = m_clientH > 0 ? static_cast<float>(m_clientW) / static_cast<float>(m_clientH) : 1.0f;
    const DirectX::XMMATRIX view = DirectX::XMMatrixLookAtLH(eye, target, up);
    const DirectX::XMMATRIX projection = DirectX::XMMatrixPerspectiveFovLH(fov, aspect, 0.05f, 2000.0f);
    const DirectX::XMMATRIX viewProj = DirectX::XMMatrixMultiply(view, projection);

    FrameCB frame = g_drawFrame;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    DirectX::XMStoreFloat4x4(&frame.viewProj, viewProj);
    DirectX::XMStoreFloat4x4(&frame.reflectViewProj, viewProj);
    DirectX::XMStoreFloat3(&frame.camPos, eye);
    DirectX::XMStoreFloat3(&frame.camForward, forward);
    DirectX::XMStoreFloat3(&frame.camRight, right);
    DirectX::XMStoreFloat3(&frame.camUp, up);
    frame.clipWater = 1.0f;
    frame.waterY = waterY;
    frame.cheapShade = 1.0f;
    frame.sky = 0.0f;
    g_drawFrame = frame;
    if (SUCCEEDED(m_context->Map(m_frameCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &frame, sizeof(frame));
        m_context->Unmap(m_frameCB.Get(), 0);
    }

    ID3D11ShaderResourceView* none[7] = {};
    m_context->PSSetShaderResources(0, 7, none);
    float clear[4] = {0.45f, 0.68f, 0.92f, 1.0f};
    m_context->ClearRenderTargetView(m_reflectRTV.Get(), clear);
    m_context->ClearDepthStencilView(m_reflectDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    m_context->OMSetRenderTargets(1, m_reflectRTV.GetAddressOf(), m_reflectDSV.Get());
    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(m_clientW > 2 ? m_clientW / 2 : 1);
    viewport.Height = static_cast<float>(m_clientH > 2 ? m_clientH / 2 : 1);
    viewport.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &viewport);
    ID3D11ShaderResourceView* views[7] = {
        m_heightSRV.Get(), m_buildSRV[0].Get(), m_buildSRV[1].Get(), m_shadowBoxSRV.Get(),
        m_pbrMaskSRV.Get(), nullptr, nullptr};
    m_context->PSSetShaderResources(0, 7, views);
    drawWorldPass(false, false);
}

void GameWindow::renderGodRays() {
    if (!m_sceneSRV || !m_target) {
        return;
    }
    ID3D11ShaderResourceView* none[7] = {};
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_context->PSSetShaderResources(0, 7, none);
    m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), nullptr);
    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(m_clientW);
    viewport.Height = static_cast<float>(m_clientH);
    viewport.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &viewport);
    ID3D11ShaderResourceView* views[7] = {
        m_heightSRV.Get(), m_buildSRV[0].Get(), m_buildSRV[1].Get(), m_shadowBoxSRV.Get(),
        m_pbrMaskSRV.Get(), m_reflectSRV.Get(), m_sceneSRV.Get()};
    m_context->PSSetShaderResources(0, 7, views);
    FrameCB frame = g_drawFrame;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    frame.sky = 5.0f;
    frame.clipWater = 0.0f;
    g_drawFrame = frame;
    if (SUCCEEDED(m_context->Map(m_frameCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &frame, sizeof(frame));
        m_context->Unmap(m_frameCB.Get(), 0);
    }
    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->IASetVertexBuffers(0, 1, m_skyVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_skyCount, 0);
    m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), m_depthView.Get());
}

void GameWindow::render() {
    if (!m_context || !m_target || !m_depthView) {
        return;
    }
    if (m_frameWait) {
        WaitForSingleObject(m_frameWait, 50);
    }

    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    float dt = 0.0f;
    if (m_qpcLast != 0 && m_qpcFreq != 0) {
        dt = static_cast<float>(now.QuadPart - m_qpcLast) / static_cast<float>(m_qpcFreq);
        if (dt > 0.05f) {
            dt = 0.05f;
        }
    }
    m_qpcLast = now.QuadPart;
    m_fpsFrames += 1;
    m_fpsTime += dt;
    if (m_fpsTime >= 0.25f) {
        m_fps = static_cast<int>(static_cast<float>(m_fpsFrames) / m_fpsTime + 0.5f);
        m_fpsFrames = 0;
        m_fpsTime = 0.0f;
    }
    updateFrontEnd(dt);
    if (windowsKeyHeld()) {
        releaseMouseForWindowsKey();
    } else if (m_winKeyMouseFree) {
        m_winKeyMouseFree = false;
        if (m_mouseLocked && m_hwnd && GetForegroundWindow() == m_hwnd) {
            setMouseLock(true);
        } else {
            syncMenuCursor();
        }
    }
    m_sizeLogAge += dt;
    if (m_sizeLogAge >= 8.0f) {
        m_sizeLogAge = 0.0f;
        checkLocalSizeLog();
    }
    if (m_screen == GameScreen::Playing) {
        updatePlayer(dt);
        updateDig(dt);
        updateNetwork();
        updateRemotePlayers(dt);
        updateGrenades(dt);
        updateShots(dt);
        updateBlast(dt);
        updateWeather(dt);
    } else if (m_screen == GameScreen::Pause || (m_screen == GameScreen::Settings && m_settingsFromPause)) {
        updateNetwork();
        updateWeather(dt);
    }
    if (m_screen == GameScreen::Playing && !m_roundLocked) {
        const bool localClock = m_hosting || m_sockets[0] == INVALID_SOCKET;
        if (m_countdown > 0.0f) {
            if (localClock) {
                m_countdown -= dt;
                if (m_countdown <= 0.0f) {
                    m_countdown = 0.0f;
                    m_goTime = 0.75f;
                }
            }
        } else if (m_goTime > 0.0f) {
            m_goTime -= dt;
            if (m_goTime < 0.0f) {
                m_goTime = 0.0f;
            }
        }
        if (m_countdown <= 0.0f) {
            if (m_zombies) {
                updateZombies(dt);
            } else {
                m_matchLeft -= dt;
                if (m_matchLeft <= 0.0f) {
                    m_matchLeft = 0.0f;
                    if (localClock) {
                        finishMatch();
                    }
                }
            }
        }
    }
    if (m_winTimer > 0.0f) {
        m_winTimer -= dt;
        if (m_winTimer <= 0.0f) {
            m_winTimer = 0.0f;
            m_roundLocked = false;
            if (m_hosting || m_sockets[0] == INVALID_SOCKET) {
                unsigned seed = 1;
                rand_s(&seed);
                beginRound(seed);
            }
        }
    }
    if (terrainMeshDirty()) {
        uploadTerrain();
    }
    sceneryUpdate(dt);
    if (buildingMeshDirty() || sceneryMeshDirty()) {
        uploadScenery();
    }

    float eyeXf = 0.0f, eyeYf = 0.0f, eyeZf = 0.0f, fwdX = 0.0f, fwdY = 0.0f, fwdZ = 0.0f, rightXf = 0.0f, rightZf = 0.0f, fov = kFovY;
    viewPose(eyeXf, eyeYf, eyeZf, fwdX, fwdY, fwdZ, rightXf, rightZf, fov);
    const DirectX::XMVECTOR eye = DirectX::XMVectorSet(eyeXf, eyeYf, eyeZf, 1.0f);
    const DirectX::XMVECTOR forward = DirectX::XMVectorSet(fwdX, fwdY, fwdZ, 0.0f);
    const DirectX::XMVECTOR right = DirectX::XMVectorSet(rightXf, 0.0f, rightZf, 0.0f);
    const DirectX::XMVECTOR up = DirectX::XMVector3Cross(forward, right);
    const DirectX::XMVECTOR target = DirectX::XMVectorAdd(eye, forward);
    const float aspect = m_clientH > 0 ? static_cast<float>(m_clientW) / static_cast<float>(m_clientH) : 1.0f;
    const DirectX::XMMATRIX view = DirectX::XMMatrixLookAtLH(eye, target, DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
    const DirectX::XMMATRIX projection = DirectX::XMMatrixPerspectiveFovLH(fov, aspect, 0.05f, 2000.0f);
    const DirectX::XMMATRIX viewProj = DirectX::XMMatrixMultiply(view, projection);
    DirectX::XMStoreFloat4x4(&m_hudViewProj, viewProj);

    FrameCB frame{};
    DirectX::XMStoreFloat4x4(&frame.viewProj, viewProj);
    DirectX::XMStoreFloat3(&frame.camForward, forward);
    DirectX::XMStoreFloat3(&frame.camRight, right);
    DirectX::XMStoreFloat3(&frame.camUp, up);
    frame.aspectTan = aspect * std::tan(fov * 0.5f);
    frame.tanHalf = std::tan(fov * 0.5f);
    frame.sunDir = {kSunDirX, kSunDirY, kSunDirZ};
    frame.sunPad = 0.0f;
    frame.saturation = 1.0f;
    frame.cheapPad[0] = m_zombies ? 1.0f : 0.0f;
    float buildX = 0.0f, buildZ = 0.0f, buildYaw = 0.0f, buildBase = 0.0f;
    sceneryBuildingFrame(0, buildX, buildZ, buildYaw, buildBase);
    frame.build0 = {buildX, buildZ, buildYaw, buildBase};
    sceneryBuildingFrame(1, buildX, buildZ, buildYaw, buildBase);
    frame.build1 = {buildX, buildZ, buildYaw, buildBase};
    frame.boxCount = static_cast<float>(m_shadowBoxCount);
    frame.camPos = {eyeXf, eyeYf, eyeZf};
    frame.weather = static_cast<float>(m_weather);
    frame.alpha = 1.0f;
    frame.time = m_animTime;
    float waterY = 0.0f;
    for (int i = 0; i < 9; ++i) {
        waterY += sceneryWaterHeight(-32.0f + static_cast<float>(i) * 8.0f);
    }
    waterY /= 9.0f;
    frame.waterY = waterY;
    frame.clipWater = 0.0f;
    frame.screenSize = {static_cast<float>(m_clientW), static_cast<float>(m_clientH)};
    DirectX::XMStoreFloat4x4(&frame.reflectViewProj, viewProj);
    {
        const DirectX::XMVECTOR sunWorld = DirectX::XMVectorAdd(eye, DirectX::XMVectorScale(DirectX::XMVectorSet(kSunDirX, kSunDirY, kSunDirZ, 0.0f), 280.0f));
        const DirectX::XMVECTOR sunClip = DirectX::XMVector3TransformCoord(sunWorld, viewProj);
        DirectX::XMFLOAT3 sunNdc{};
        DirectX::XMStoreFloat3(&sunNdc, sunClip);
        frame.sunUV = {sunNdc.x * 0.5f + 0.5f, -sunNdc.y * 0.5f + 0.5f};
        if (sunNdc.z < 0.0f || sunNdc.z > 1.0f) {
            frame.sunUV = {-1.0f, -1.0f};
        }
    }
    if (m_screen == GameScreen::Playing && m_countdown > 0.0f) {
        float t = 1.0f - m_countdown / kCountdownSeconds;
        if (t < 0.0f) {
            t = 0.0f;
        }
        if (t > 1.0f) {
            t = 1.0f;
        }
        frame.saturation = 0.12f + 0.88f * t;
    }

    auto upload = [&](float sky) {
        frame.sky = sky;
        g_drawFrame = frame;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(m_context->Map(m_frameCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            return;
        }
        std::memcpy(mapped.pData, &frame, sizeof(frame));
        m_context->Unmap(m_frameCB.Get(), 0);
    };

    float clear[4] = {0.45f, 0.68f, 0.92f, 1.0f};
    if (m_weather == kWeatherFog) {
        clear[0] = 0.58f;
        clear[1] = 0.60f;
        clear[2] = 0.62f;
    } else if (m_weather == kWeatherRain) {
        clear[0] = 0.38f;
        clear[1] = 0.40f;
        clear[2] = 0.42f;
    }
    ID3D11ShaderResourceView* noneViews[7] = {};
    m_context->PSSetShaderResources(0, 7, noneViews);
    m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), m_depthView.Get());
    m_context->ClearRenderTargetView(m_sceneRTV ? m_sceneRTV.Get() : m_target.Get(), clear);
    m_context->ClearDepthStencilView(m_depthView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(m_clientW);
    viewport.Height = static_cast<float>(m_clientH);
    viewport.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &viewport);
    m_context->RSSetState(m_rasterizer.Get());
    m_context->IASetInputLayout(m_layout.Get());
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    ID3D11Buffer* constants = m_frameCB.Get();
    m_context->VSSetConstantBuffers(0, 1, &constants);
    m_context->PSSetConstantBuffers(0, 1, &constants);
    ID3D11SamplerState* samplers[2] = {m_shadowSamp.Get(), m_linearSamp.Get()};
    m_context->PSSetSamplers(0, 2, samplers);
    upload(0.0f);
    frame.waterY = waterY;
    m_context->RSSetViewports(1, &viewport);
    m_context->OMSetRenderTargets(1, m_sceneRTV ? m_sceneRTV.GetAddressOf() : m_target.GetAddressOf(), m_depthView.Get());
    ID3D11ShaderResourceView* shadowViews[7] = {
        m_heightSRV.Get(), m_buildSRV[0].Get(), m_buildSRV[1].Get(), m_shadowBoxSRV.Get(),
        m_pbrMaskSRV.Get(), m_reflectSRV.Get(), nullptr};
    m_context->PSSetShaderResources(0, 7, shadowViews);
    frame.clipWater = 0.0f;
    frame.cheapShade = 0.0f;
    DirectX::XMStoreFloat4x4(&frame.viewProj, viewProj);
    frame.camPos = {eyeXf, eyeYf, eyeZf};
    DirectX::XMStoreFloat3(&frame.camForward, forward);
    DirectX::XMStoreFloat3(&frame.camRight, right);
    DirectX::XMStoreFloat3(&frame.camUp, up);

    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;

    upload(1.0f);
    m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->IASetVertexBuffers(0, 1, m_skyVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_skyCount, 0);

    upload(0.0f);
    m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
    m_context->IASetVertexBuffers(0, 1, m_floorVB.GetAddressOf(), &stride, &offset);
    m_context->IASetIndexBuffer(m_floorIB.Get(), DXGI_FORMAT_R32_UINT, 0);
    m_context->DrawIndexed(m_floorIndexCount, 0, 0);

    if (m_sceneryCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_sceneryVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_sceneryCount, 0);
    }
    if (m_leafCount > 0 && m_leafVB) {
        frame.alpha = 0.42f;
        frame.cheapShade = 1.0f;
        upload(0.0f);
        const float blendFactor[4] = {0, 0, 0, 0};
        m_context->OMSetBlendState(m_blend.Get(), blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_leafVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_leafCount, 0);
        m_context->OMSetBlendState(nullptr, blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        frame.alpha = 1.0f;
        frame.cheapShade = 0.0f;
        upload(0.0f);
    }
    if (m_waterCount > 0 && m_waterVB) {
        upload(4.0f);
        const float blendFactor[4] = {0, 0, 0, 0};
        m_context->OMSetBlendState(m_blend.Get(), blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_waterVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_waterCount, 0);
        m_context->OMSetBlendState(nullptr, blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        upload(0.0f);
    }

    updateBlockPreview();
    writeBlocks();
    if (m_blockCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_blockVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_blockCount, 0);
    }
    if (m_outlineCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        m_context->IASetVertexBuffers(0, 1, m_outlineVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_outlineCount, 0);
    }

    const bool scopedView = m_aiming && m_hotbarId[m_hotbar] == 1 && !m_loadoutOpen && weaponDef(m_weaponIndex).sniper;
    const bool showWorldActors = m_screen == GameScreen::Playing || m_screen == GameScreen::Pause || (m_screen == GameScreen::Settings && m_settingsFromPause);
    if (showWorldActors && (m_dead || (!m_firstPerson && !scopedView))) {
        writePlayerModel();
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_playerVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_playerCount, 0);
    }
    if (showWorldActors) {
        drawRemotePlayers();
    }

    writeGrenades();
    if (m_grenadeCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_grenadeVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_grenadeCount, 0);
    }

    if (showWorldActors && !m_loadoutOpen && !m_dead && m_winTimer <= 0.0f) {
        writeWeapons();
        if (m_weaponCount > 0) {
            m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            m_context->IASetVertexBuffers(0, 1, m_weaponVB.GetAddressOf(), &stride, &offset);
            m_context->Draw(m_weaponCount, 0);
        }
    }

    writeRain();
    if (m_rainCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_rainVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_rainCount, 0);
    }

    writeBlast();
    if (m_blastCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_blastVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_blastCount, 0);
    }

    writeGas();
    if (m_gasCanCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_gasVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_gasCanCount, 0);
    }
    if (m_gasCloudCount > 0) {
        float alpha = 0.34f;
        for (int i = 0; i < kGasCloudMax; ++i) {
            if (!m_cloudLive[i] || m_cloudAge[i] <= kGasLinger) {
                continue;
            }
            const float fade = 1.0f - (m_cloudAge[i] - kGasLinger) / kGasFade;
            const float cloudAlpha = 0.34f * (fade > 0.0f ? fade : 0.0f);
            if (cloudAlpha < alpha) {
                alpha = cloudAlpha;
            }
        }
        frame.sky = 3.0f;
        frame.sunPad = alpha;
        D3D11_MAPPED_SUBRESOURCE gasMapped{};
        if (SUCCEEDED(m_context->Map(m_frameCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &gasMapped))) {
            std::memcpy(gasMapped.pData, &frame, sizeof(frame));
            m_context->Unmap(m_frameCB.Get(), 0);
        }
        const float blendFactor[4] = {0, 0, 0, 0};
        m_context->OMSetBlendState(m_blend.Get(), blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        UINT gasOffset = m_gasCanCount;
        m_context->IASetVertexBuffers(0, 1, m_gasVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_gasCloudCount, gasOffset);
        m_context->OMSetBlendState(nullptr, blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        upload(0.0f);
    }
    if (m_fireGlowCount > 0) {
        frame.sky = 3.0f;
        frame.sunPad = 0.52f;
        D3D11_MAPPED_SUBRESOURCE fireMapped{};
        if (SUCCEEDED(m_context->Map(m_frameCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &fireMapped))) {
            std::memcpy(fireMapped.pData, &frame, sizeof(frame));
            m_context->Unmap(m_frameCB.Get(), 0);
        }
        const float blendFactor[4] = {0, 0, 0, 0};
        m_context->OMSetBlendState(m_blend.Get(), blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        UINT fireOffset = m_gasCanCount + m_gasCloudCount;
        m_context->IASetVertexBuffers(0, 1, m_gasVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_fireGlowCount, fireOffset);
        m_context->OMSetBlendState(nullptr, blendFactor, 0xffffffff);
        m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        upload(0.0f);
    }

    if (m_sceneRTV) {
        renderGodRays();
        m_context->IASetInputLayout(m_layout.Get());
        m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
        m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
        m_context->VSSetConstantBuffers(0, 1, &constants);
        m_context->PSSetConstantBuffers(0, 1, &constants);
        m_context->PSSetSamplers(0, 2, samplers);
        frame.clipWater = 0.0f;
    }

    if (m_screen == GameScreen::Playing) {
        m_hurtAge += dt;
        const float bloodAlpha = hurtOverlayAlpha();
        if (bloodAlpha > 0.01f) {
            writeHurtBlood();
            frame.alpha = bloodAlpha;
            upload(2.0f);
            const float blendFactor[4] = {0, 0, 0, 0};
            m_context->OMSetBlendState(m_blend.Get(), blendFactor, 0xffffffff);
            m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
            m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            m_context->IASetVertexBuffers(0, 1, m_hudVB.GetAddressOf(), &stride, &offset);
            m_context->Draw(m_hudCount, 0);
            m_context->OMSetBlendState(nullptr, blendFactor, 0xffffffff);
        }
        writeHud();
        frame.alpha = 1.0f;
        upload(2.0f);
    } else {
        m_hudCount = 0;
    }
    drawUiText();
    m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->IASetVertexBuffers(0, 1, m_hudVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_hudCount, 0);

    if (m_loadoutOpen) {
        writeWeapons();
        if (m_weaponCount > 0) {
            m_context->ClearDepthStencilView(m_depthView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
            upload(0.0f);
            m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
            m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            m_context->IASetVertexBuffers(0, 1, m_weaponVB.GetAddressOf(), &stride, &offset);
            m_context->Draw(m_weaponCount, 0);
        }
    }

    const HRESULT hr = m_swap->Present(0, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        PostQuitMessage(0);
    }
    static long long paceLast = 0;
    LARGE_INTEGER paceNow{};
    QueryPerformanceCounter(&paceNow);
    if (paceLast != 0 && m_qpcFreq != 0) {
        const float target = 1.0f / 120.0f;
        float spent = static_cast<float>(paceNow.QuadPart - paceLast) / static_cast<float>(m_qpcFreq);
        if (spent < target) {
            const float remain = target - spent;
            if (remain > 0.002f) {
                Sleep(static_cast<DWORD>((remain - 0.001f) * 1000.0f));
            }
            do {
                QueryPerformanceCounter(&paceNow);
                spent = static_cast<float>(paceNow.QuadPart - paceLast) / static_cast<float>(m_qpcFreq);
            } while (spent < target);
        }
    }
    QueryPerformanceCounter(&paceNow);
    paceLast = paceNow.QuadPart;
}

void GameWindow::setFullscreen(bool fullscreen) {
    if (!m_hwnd || fullscreen == m_fullscreen) {
        return;
    }
    if (fullscreen) {
        m_windowedW = m_clientW;
        m_windowedH = m_clientH;
        GetWindowRect(m_hwnd, &m_windowedRect);
        m_windowedStyle = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE));
        MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &monitor);
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(
            m_hwnd,
            HWND_TOP,
            monitor.rcMonitor.left,
            monitor.rcMonitor.top,
            monitor.rcMonitor.right - monitor.rcMonitor.left,
            monitor.rcMonitor.bottom - monitor.rcMonitor.top,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, m_windowedStyle);
        SetWindowPos(
            m_hwnd,
            nullptr,
            m_windowedRect.left,
            m_windowedRect.top,
            m_windowedRect.right - m_windowedRect.left,
            m_windowedRect.bottom - m_windowedRect.top,
            SWP_FRAMECHANGED | SWP_NOZORDER | SWP_SHOWWINDOW);
    }
    m_fullscreen = fullscreen;
    if (HMENU bar = GetMenu(m_hwnd)) {
        CheckMenuItem(bar, kFullscreenCommand, MF_BYCOMMAND | (m_fullscreen ? MF_CHECKED : MF_UNCHECKED));
    }
    if (m_mouseLocked && !windowsKeyHeld()) {
        setMouseLock(true);
    }
}

void GameWindow::applyClientSize(int width, int height) {
    if (m_fullscreen) {
        setFullscreen(false);
    }
    RECT bounds{0, 0, width, height};
    const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE));
    const DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE));
    AdjustWindowRectEx(&bounds, style, GetMenu(m_hwnd) != nullptr, exStyle);

    RECT window{};
    GetWindowRect(m_hwnd, &window);
    SetWindowPos(
        m_hwnd,
        nullptr,
        window.left,
        window.top,
        bounds.right - bounds.left,
        bounds.bottom - bounds.top,
        SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_mouseLocked && !windowsKeyHeld()) {
        setMouseLock(true);
    }
}

void GameWindow::syncSizeMenu() {
    int best = kDefaultSizeIndex;
    int bestErr = 0x7fffffff;
    for (int i = 0; i < kStandardSizeCount; ++i) {
        const int dw = kStandardSizes[i].width - m_clientW;
        const int dh = kStandardSizes[i].height - m_clientH;
        const int err = (dw < 0 ? -dw : dw) + (dh < 0 ? -dh : dh);
        if (err < bestErr) {
            bestErr = err;
            best = i;
        }
    }
    m_sizeIndex = best;

    HMENU bar = GetMenu(m_hwnd);
    if (!bar) {
        return;
    }
    HMENU settings = GetSubMenu(bar, 0);
    if (!settings) {
        return;
    }
    HMENU sizes = GetSubMenu(settings, 0);
    if (!sizes) {
        return;
    }
    for (int i = 0; i < kStandardSizeCount; ++i) {
        CheckMenuItem(
            sizes,
            kSizeMenuBase + static_cast<UINT>(i),
            MF_BYCOMMAND | (m_sizeIndex == i ? MF_CHECKED : MF_UNCHECKED));
    }
}

void GameWindow::openMemoryView() {
    if (m_memoryHwnd) {
        ShowWindow(m_memoryHwnd, SW_SHOW);
        SetForegroundWindow(m_memoryHwnd);
        refreshMemoryView();
        syncMenuCursor();
        return;
    }

    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW,
        kMemoryClass,
        L"Memory View — Local",
        WS_OVERLAPPEDWINDOW,
        game.left + 24,
        game.top + 48,
        760,
        560,
        m_hwnd,
        nullptr,
        m_instance,
        this);
    if (m_memoryHwnd) {
        ShowWindow(m_memoryHwnd, SW_SHOW);
        UpdateWindow(m_memoryHwnd);
    }
    syncMenuCursor();
}

void GameWindow::refreshMemoryView() {
    if (!m_memoryList) {
        return;
    }

    wchar_t status[128];
    if (!collectLocalRegions(MemoryScope::Local, m_regions)) {
        ListView_DeleteAllItems(m_memoryList);
        SetWindowTextW(m_memoryLabel, L"Scope: Local — this process only");
        SetWindowTextW(m_memoryHex, L"Only the local scope is allowed.");
        return;
    }

    swprintf_s(
        status,
        L"Scope: Local — this process only (%llu regions)",
        static_cast<unsigned long long>(m_regions.size()));
    SetWindowTextW(m_memoryLabel, status);
    SetWindowTextW(m_memoryHex, L"");

    SendMessageW(m_memoryList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(m_memoryList);
    for (int i = 0; i < static_cast<int>(m_regions.size()); ++i) {
        const MemoryRegion& region = m_regions[static_cast<std::size_t>(i)];
        wchar_t address[32];
        wchar_t size[32];
        swprintf_s(address, L"%016llX", static_cast<unsigned long long>(region.base));
        formatByteSize(region.size, size, 32);

        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = i;
        item.pszText = address;
        ListView_InsertItem(m_memoryList, &item);
        ListView_SetItemText(m_memoryList, i, 1, size);
        ListView_SetItemText(m_memoryList, i, 2, const_cast<wchar_t*>(protectName(region.protect)));
        ListView_SetItemText(m_memoryList, i, 3, const_cast<wchar_t*>(typeName(region.type)));
        ListView_SetItemText(m_memoryList, i, 4, const_cast<wchar_t*>(region.image));
    }
    SendMessageW(m_memoryList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(m_memoryList, nullptr, TRUE);

    if (!m_regions.empty()) {
        ListView_SetItemState(m_memoryList, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(m_memoryList, 0, FALSE);
        showRegionPreview(0);
    }
}

void GameWindow::showRegionPreview(int index) {
    if (!m_memoryHex || index < 0 || index >= static_cast<int>(m_regions.size())) {
        return;
    }

    const MemoryRegion& region = m_regions[static_cast<std::size_t>(index)];
    if (!protectIsReadable(region.protect) || region.size == 0) {
        SetWindowTextW(m_memoryHex, L"This local region is not readable.");
        return;
    }

    const std::size_t count = region.size < 256 ? region.size : 256;
    unsigned char bytes[256] = {};
    if (!copyLocalBytes(reinterpret_cast<const void*>(region.base), bytes, count)) {
        SetWindowTextW(m_memoryHex, L"The local region could not be read.");
        return;
    }

    std::wstring text;
    text.reserve(count * 5);
    for (std::size_t row = 0; row < count; row += 16) {
        wchar_t line[96];
        int used = swprintf_s(
            line,
            L"%016llX  ",
            static_cast<unsigned long long>(region.base + row));
        const std::size_t rowCount = (count - row) < 16 ? (count - row) : 16;
        for (std::size_t col = 0; col < 16; ++col) {
            if (col < rowCount) {
                used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L"%02X ", bytes[row + col]);
            } else {
                used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L"   ");
            }
        }
        used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L" ");
        for (std::size_t col = 0; col < rowCount; ++col) {
            const unsigned char value = bytes[row + col];
            const wchar_t glyph = (value >= 32 && value < 127) ? static_cast<wchar_t>(value) : L'.';
            used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L"%c", glyph);
        }
        text += line;
        text += L"\r\n";
    }
    SetWindowTextW(m_memoryHex, text.c_str());
}

void settingsPath(wchar_t* path, std::size_t chars) {
    GetModuleFileNameW(nullptr, path, static_cast<DWORD>(chars));
    wchar_t* slash = wcsrchr(path, L'\\');
    if (slash) {
        slash[1] = L'\0';
    }
    wcscat_s(path, chars, L"settings.ini");
}

void GameWindow::loadSettings() {
    wchar_t path[MAX_PATH] = {};
    settingsPath(path, MAX_PATH);
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"r") != 0 || !file) {
        return;
    }
    char line[128];
    int width = m_clientW;
    int height = m_clientH;
    while (fgets(line, sizeof(line), file)) {
        int value = 0;
        if (sscanf_s(line, "width=%d", &value) == 1) {
            width = value;
        } else if (sscanf_s(line, "height=%d", &value) == 1) {
            height = value;
        } else if (sscanf_s(line, "fullscreen=%d", &value) == 1) {
            m_fullscreen = value != 0;
        } else if (sscanf_s(line, "general=%d", &value) == 1) {
            m_volGeneral = value;
        } else if (sscanf_s(line, "firearms=%d", &value) == 1) {
            m_volFirearms = value;
        } else if (sscanf_s(line, "walking=%d", &value) == 1) {
            m_volWalking = value;
        } else if (sscanf_s(line, "aimscoped=%d", &value) == 1) {
            m_aimScoped = value;
        } else if (sscanf_s(line, "aimregular=%d", &value) == 1) {
            m_aimRegular = value;
        } else if (sscanf_s(line, "crossr=%d", &value) == 1) {
            m_crossR = static_cast<float>(value) / 255.0f;
        } else if (sscanf_s(line, "crossg=%d", &value) == 1) {
            m_crossG = static_cast<float>(value) / 255.0f;
        } else if (sscanf_s(line, "crossb=%d", &value) == 1) {
            m_crossB = static_cast<float>(value) / 255.0f;
        } else if (sscanf_s(line, "port=%d", &value) == 1) {
            m_netPort = value;
        } else if (strncmp(line, "host=", 5) == 0) {
            strncpy_s(m_netHost, line + 5, _TRUNCATE);
            char* end = m_netHost + strlen(m_netHost);
            while (end > m_netHost && (end[-1] == '\n' || end[-1] == '\r')) {
                *--end = '\0';
            }
        } else if (strncmp(line, "name=", 5) == 0) {
            strncpy_s(m_playerName, line + 5, _TRUNCATE);
            char* end = m_playerName + strlen(m_playerName);
            while (end > m_playerName && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' ')) {
                *--end = '\0';
            }
        }
    }
    fclose(file);
    if (width < 640) {
        width = 640;
    }
    if (height < 480) {
        height = 480;
    }
    if (width > 7680) {
        width = 7680;
    }
    if (height > 4320) {
        height = 4320;
    }
    if (m_volGeneral < 0) {
        m_volGeneral = 0;
    }
    if (m_volGeneral > 100) {
        m_volGeneral = 100;
    }
    if (m_volFirearms < 0) {
        m_volFirearms = 0;
    }
    if (m_volFirearms > 100) {
        m_volFirearms = 100;
    }
    if (m_volWalking < 0) {
        m_volWalking = 0;
    }
    if (m_volWalking > 100) {
        m_volWalking = 100;
    }
    if (m_aimScoped < 1) {
        m_aimScoped = 1;
    }
    if (m_aimScoped > 100) {
        m_aimScoped = 100;
    }
    if (m_aimRegular < 1) {
        m_aimRegular = 1;
    }
    if (m_aimRegular > 100) {
        m_aimRegular = 100;
    }
    if (m_netPort < 1 || m_netPort > 65535) {
        m_netPort = 27015;
    }
    if (m_netHost[0] == '\0') {
        strncpy_s(m_netHost, "127.0.0.1", _TRUNCATE);
    }
    {
        char clean[24] = {};
        int n = 0;
        for (int i = 0; m_playerName[i] != '\0' && n < 16; ++i) {
            const char ch = m_playerName[i];
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
                clean[n++] = ch;
            } else if (ch == ' ' || ch == '_') {
                clean[n++] = '_';
            }
        }
        if (n == 0) {
            strncpy_s(m_playerName, "Player", _TRUNCATE);
        } else {
            strncpy_s(m_playerName, clean, _TRUNCATE);
        }
    }
    m_clientW = width;
    m_clientH = height;
    m_windowedW = width;
    m_windowedH = height;
}

bool GameWindow::settingsDifferFromFile() const {
    wchar_t path[MAX_PATH] = {};
    settingsPath(path, MAX_PATH);
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"r") != 0 || !file) {
        return true;
    }
    int width = -1;
    int height = -1;
    int fullscreen = -1;
    int general = -1;
    int firearms = -1;
    int walking = -1;
    int aimScoped = -1;
    int aimRegular = -1;
    int crossR = -1;
    int crossG = -1;
    int crossB = -1;
    int port = -1;
    char host[64] = {};
    char name[24] = {};
    char line[128];
    while (fgets(line, sizeof(line), file)) {
        int value = 0;
        if (sscanf_s(line, "width=%d", &value) == 1) {
            width = value;
        } else if (sscanf_s(line, "height=%d", &value) == 1) {
            height = value;
        } else if (sscanf_s(line, "fullscreen=%d", &value) == 1) {
            fullscreen = value;
        } else if (sscanf_s(line, "general=%d", &value) == 1) {
            general = value;
        } else if (sscanf_s(line, "firearms=%d", &value) == 1) {
            firearms = value;
        } else if (sscanf_s(line, "walking=%d", &value) == 1) {
            walking = value;
        } else if (sscanf_s(line, "aimscoped=%d", &value) == 1) {
            aimScoped = value;
        } else if (sscanf_s(line, "aimregular=%d", &value) == 1) {
            aimRegular = value;
        } else if (sscanf_s(line, "crossr=%d", &value) == 1) {
            crossR = value;
        } else if (sscanf_s(line, "crossg=%d", &value) == 1) {
            crossG = value;
        } else if (sscanf_s(line, "crossb=%d", &value) == 1) {
            crossB = value;
        } else if (sscanf_s(line, "port=%d", &value) == 1) {
            port = value;
        } else if (strncmp(line, "host=", 5) == 0) {
            strncpy_s(host, line + 5, _TRUNCATE);
            char* end = host + strlen(host);
            while (end > host && (end[-1] == '\n' || end[-1] == '\r')) {
                *--end = '\0';
            }
        } else if (strncmp(line, "name=", 5) == 0) {
            strncpy_s(name, line + 5, _TRUNCATE);
            char* end = name + strlen(name);
            while (end > name && (end[-1] == '\n' || end[-1] == '\r')) {
                *--end = '\0';
            }
        }
    }
    fclose(file);
    const int saveW = m_fullscreen ? m_windowedW : m_clientW;
    const int saveH = m_fullscreen ? m_windowedH : m_clientH;
    return width != saveW || height != saveH || fullscreen != (m_fullscreen ? 1 : 0) ||
           general != m_volGeneral || firearms != m_volFirearms || walking != m_volWalking ||
           aimScoped != m_aimScoped || aimRegular != m_aimRegular ||
           crossR != static_cast<int>(m_crossR * 255.0f + 0.5f) ||
           crossG != static_cast<int>(m_crossG * 255.0f + 0.5f) ||
           crossB != static_cast<int>(m_crossB * 255.0f + 0.5f) ||
           port != m_netPort || strcmp(host, m_netHost) != 0 || strcmp(name, m_playerName) != 0;
}

void GameWindow::saveSettings() {
    wchar_t path[MAX_PATH] = {};
    settingsPath(path, MAX_PATH);
    if (!settingsDifferFromFile()) {
        MessageBoxW(m_hwnd, L"Settings are already saved.", L"Settings", MB_OK);
        return;
    }
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"w") != 0 || !file) {
        MessageBoxW(m_hwnd, L"Could not write settings.ini.", L"Settings", MB_ICONERROR);
        return;
    }
    const int saveW = m_fullscreen ? m_windowedW : m_clientW;
    const int saveH = m_fullscreen ? m_windowedH : m_clientH;
    fprintf(
        file,
        "width=%d\nheight=%d\nfullscreen=%d\ngeneral=%d\nfirearms=%d\nwalking=%d\naimscoped=%d\naimregular=%d\ncrossr=%d\ncrossg=%d\ncrossb=%d\nport=%d\nhost=%s\nname=%s\n",
        saveW, saveH, m_fullscreen ? 1 : 0, m_volGeneral, m_volFirearms, m_volWalking,
        m_aimScoped, m_aimRegular,
        static_cast<int>(m_crossR * 255.0f + 0.5f), static_cast<int>(m_crossG * 255.0f + 0.5f), static_cast<int>(m_crossB * 255.0f + 0.5f),
        m_netPort, m_netHost, m_playerName);
    fclose(file);
    MessageBoxW(m_hwnd, L"Settings saved.", L"Settings", MB_OK);
}

void GameWindow::startNetwork() {
    if (m_winsock) {
        return;
    }
    WSADATA data{};
    m_winsock = WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

void GameWindow::assignPlayerId() {
    unsigned int value = 0;
    if (rand_s(&value) != 0) {
        LARGE_INTEGER counter{};
        QueryPerformanceCounter(&counter);
        value = GetTickCount() ^ GetCurrentProcessId() ^ counter.LowPart;
    }
    m_playerId = static_cast<int>((value % 2000000000u) + 1u);
}

void GameWindow::releaseFirewallSocket() {
    if (m_firewallSocket != INVALID_SOCKET) {
        closesocket(m_firewallSocket);
        m_firewallSocket = INVALID_SOCKET;
    }
}

void GameWindow::requestFirewallAccess() {
    startNetwork();
    if (!m_winsock || m_firewallSocket != INVALID_SOCKET) {
        return;
    }

    m_firewallSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_firewallSocket == INVALID_SOCKET) {
        return;
    }

    BOOL reuse = TRUE;
    setsockopt(m_firewallSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(m_netPort));
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(m_firewallSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        addr.sin_port = 0;
        if (bind(m_firewallSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            releaseFirewallSocket();
            return;
        }
    }
    if (listen(m_firewallSocket, 1) != 0) {
        releaseFirewallSocket();
    }
}

void GameWindow::dropRemotes() {
    for (int i = 0; i < kMaxRemotes; ++i) {
        m_remoteLive[i] = false;
        m_remotePose[i] = false;
        m_remoteId[i] = 0;
        m_remoteTeam[i] = -1;
        if (m_remoteAutoLive[i]) {
            wchar_t alias[16] = {};
            swprintf_s(alias, L"rauto%d", i);
            stopSound(alias);
            m_remoteAutoLive[i] = false;
            m_remoteAutoTime[i] = 0.0f;
        }
    }
}

int GameWindow::remoteSlot(int id) {
    int freeSlot = -1;
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (m_remoteLive[i] && m_remoteId[i] == id) {
            return i;
        }
        if (!m_remoteLive[i] && freeSlot < 0) {
            freeSlot = i;
        }
    }
    return freeSlot;
}

void GameWindow::stopNetwork() {
    closePortForward();
    for (int i = 0; i < kMaxPeers; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            closesocket(m_sockets[i]);
            m_sockets[i] = INVALID_SOCKET;
        }
        m_peerId[i] = 0;
        m_netLen[i] = 0;
    }
    if (m_listenSocket != INVALID_SOCKET) {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
    }
    dropRemotes();
    m_hosting = false;
}

void setNonBlocking(SOCKET socket) {
    u_long mode = 1;
    ioctlsocket(socket, FIONBIO, &mode);
}

bool connectWithTimeout(SOCKET sock, const sockaddr_in& addr, int timeoutMs) {
    setNonBlocking(sock);
    const int result = connect(sock, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if (result == 0) {
        return true;
    }
    if (WSAGetLastError() != WSAEWOULDBLOCK) {
        return false;
    }
    fd_set writeSet;
    FD_ZERO(&writeSet);
    FD_SET(sock, &writeSet);
    timeval wait{};
    wait.tv_sec = timeoutMs / 1000;
    wait.tv_usec = (timeoutMs % 1000) * 1000;
    if (select(0, nullptr, &writeSet, nullptr, &wait) <= 0) {
        return false;
    }
    int error = 0;
    int errorSize = sizeof(error);
    getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &errorSize);
    return error == 0;
}

bool lanAndGateway(char* lanIp, std::size_t lanChars, char* gateway, std::size_t gatewayChars) {
    lanIp[0] = '\0';
    gateway[0] = '\0';
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size == 0) {
        return false;
    }
    std::vector<unsigned char> buffer(size);
    IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
    if (GetAdaptersInfo(adapters, &size) != NO_ERROR) {
        return false;
    }
    DWORD bestIf = 0;
    IN_ADDR probe{};
    inet_pton(AF_INET, "1.1.1.1", &probe);
    GetBestInterface(probe.S_un.S_addr, &bestIf);
    IP_ADAPTER_INFO* chosen = nullptr;
    for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
        if (adapter->IpAddressList.IpAddress.String[0] == '0') {
            continue;
        }
        if (adapter->Index == bestIf) {
            chosen = adapter;
            break;
        }
        if (!chosen && adapter->GatewayList.IpAddress.String[0] != '0') {
            chosen = adapter;
        }
    }
    if (!chosen) {
        return false;
    }
    strncpy_s(lanIp, lanChars, chosen->IpAddressList.IpAddress.String, _TRUNCATE);
    strncpy_s(gateway, gatewayChars, chosen->GatewayList.IpAddress.String, _TRUNCATE);
    return lanIp[0] != '\0';
}

bool anyLanAddress(char* lanIp, std::size_t lanChars) {
    lanIp[0] = '\0';
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size == 0) {
        return false;
    }
    std::vector<unsigned char> buffer(size);
    IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
    if (GetAdaptersInfo(adapters, &size) != NO_ERROR) {
        return false;
    }
    for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
        const char* ip = adapter->IpAddressList.IpAddress.String;
        if (!ip || ip[0] == '0' || strcmp(ip, "127.0.0.1") == 0 || strncmp(ip, "169.254.", 8) == 0) {
            continue;
        }
        strncpy_s(lanIp, lanChars, ip, _TRUNCATE);
        return true;
    }
    return false;
}

bool httpExchange(const wchar_t* host, INTERNET_PORT port, const wchar_t* path, const wchar_t* method, const wchar_t* headers, const char* body, std::string& response) {
    response.clear();
    HINTERNET session = WinHttpOpen(L"Project1/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        return false;
    }
    WinHttpSetTimeouts(session, 2000, 2000, 2000, 2000);
    HINTERNET connect = WinHttpConnect(session, host, port, 0);
    if (!connect) {
        WinHttpCloseHandle(session);
        return false;
    }
    HINTERNET request = WinHttpOpenRequest(connect, method, path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!request) {
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return false;
    }
    const DWORD bodySize = body ? static_cast<DWORD>(strlen(body)) : 0;
    BOOL ok = WinHttpSendRequest(
        request,
        headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS,
        headers ? static_cast<DWORD>(-1) : 0,
        body ? const_cast<char*>(body) : WINHTTP_NO_REQUEST_DATA,
        bodySize,
        bodySize,
        0);
    if (ok) {
        ok = WinHttpReceiveResponse(request, nullptr);
    }
    if (ok) {
        DWORD available = 0;
        while (WinHttpQueryDataAvailable(request, &available) && available > 0) {
            std::string chunk(available, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(request, chunk.data(), available, &read) || read == 0) {
                break;
            }
            chunk.resize(read);
            response += chunk;
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return ok == TRUE && !response.empty();
}

struct RepoFile {
    std::string path;
    std::string sha;
    unsigned long long size = 0;
};

std::vector<RepoFile> g_repoFiles;
std::vector<RepoFile> g_repoMismatch;
std::vector<std::string> g_repoExtra;

void pumpUi() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            PostQuitMessage(static_cast<int>(msg.wParam));
            return;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void gameRootDir(wchar_t* root, DWORD chars) {
    GetModuleFileNameW(nullptr, root, chars);
    wchar_t* slash = wcsrchr(root, L'\\');
    if (slash) {
        slash[1] = L'\0';
    }
}

void utf8ToWide(const std::string& text, wchar_t* out, int chars) {
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out, chars);
}

void appendUrlEncoded(std::wstring& out, const wchar_t* text) {
    for (; text && *text; ++text) {
        const wchar_t ch = *text;
        if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') || (ch >= L'0' && ch <= L'9') ||
            ch == L'-' || ch == L'_' || ch == L'.' || ch == L'~' || ch == L'/') {
            out.push_back(ch);
        } else {
            wchar_t enc[8] = {};
            swprintf_s(enc, L"%%%02X", static_cast<unsigned>(ch) & 0xFFu);
            out += enc;
        }
    }
}

bool httpsGet(const wchar_t* host, const wchar_t* path, const wchar_t* headers, std::string& response) {
    response.clear();
    HINTERNET session = WinHttpOpen(L"CounterNigger3/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        return false;
    }
    WinHttpSetTimeouts(session, 15000, 15000, 30000, 120000);
    HINTERNET connect = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect) {
        WinHttpCloseHandle(session);
        return false;
    }
    HINTERNET request = WinHttpOpenRequest(connect, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request) {
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return false;
    }
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect));
    BOOL ok = WinHttpSendRequest(
        request,
        headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS,
        headers ? static_cast<DWORD>(-1) : 0,
        WINHTTP_NO_REQUEST_DATA,
        0,
        0,
        0);
    if (ok) {
        ok = WinHttpReceiveResponse(request, nullptr);
    }
    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (ok) {
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
        ok = status >= 200 && status < 300;
    }
    if (ok) {
        DWORD available = 0;
        while (WinHttpQueryDataAvailable(request, &available) && available > 0) {
            std::string chunk(available, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(request, chunk.data(), available, &read) || read == 0) {
                break;
            }
            chunk.resize(read);
            response += chunk;
            pumpUi();
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return ok == TRUE;
}

bool jsonStringAfter(const std::string& json, std::size_t from, const char* key, std::string& value, std::size_t limit) {
    const std::string token = std::string("\"") + key + "\":";
    std::size_t start = json.find(token, from);
    if (start == std::string::npos || start >= limit) {
        return false;
    }
    start += token.size();
    while (start < json.size() && json[start] == ' ') {
        ++start;
    }
    if (start >= json.size() || json[start] != '"' || start >= limit) {
        return false;
    }
    const std::size_t valueStart = start + 1;
    const std::size_t end = json.find('"', valueStart);
    if (end == std::string::npos || end > limit) {
        return false;
    }
    value = json.substr(valueStart, end - valueStart);
    return true;
}

bool jsonFlag(const std::string& json, const char* key) {
    const std::string token = std::string("\"") + key + "\":";
    const std::size_t start = json.find(token);
    if (start == std::string::npos) {
        return false;
    }
    std::size_t value = start + token.size();
    while (value < json.size() && json[value] == ' ') {
        ++value;
    }
    return json.compare(value, 4, "true") == 0;
}

bool parseRepoTreeLevel(const std::string& json, const std::string& prefix, std::vector<RepoFile>& files, std::vector<std::pair<std::string, std::string>>& trees) {
    std::size_t pos = 0;
    bool found = false;
    while ((pos = json.find("\"path\":", pos)) != std::string::npos) {
        std::size_t pathStart = pos + 7;
        while (pathStart < json.size() && (json[pathStart] == ' ' || json[pathStart] == ':')) {
            ++pathStart;
        }
        if (pathStart >= json.size() || json[pathStart] != '"') {
            pos += 6;
            continue;
        }
        ++pathStart;
        const std::size_t pathEnd = json.find('"', pathStart);
        if (pathEnd == std::string::npos) {
            break;
        }
        const std::size_t next = json.find("\"path\":", pathEnd);
        const std::size_t limit = next == std::string::npos ? json.size() : next;
        std::string type;
        if (jsonStringAfter(json, pathEnd, "type", type, limit) && type == "blob") {
            const std::size_t sizeKey = json.find("\"size\":", pathEnd);
            if (sizeKey != std::string::npos && sizeKey < limit) {
                std::size_t digits = sizeKey + 7;
                while (digits < json.size() && json[digits] == ' ') {
                    ++digits;
                }
                RepoFile file;
                file.path = prefix + json.substr(pathStart, pathEnd - pathStart);
                file.size = _strtoui64(json.c_str() + digits, nullptr, 10);
                jsonStringAfter(json, pathEnd, "sha", file.sha, limit);
                files.push_back(file);
                found = true;
            }
        } else if (jsonStringAfter(json, pathEnd, "type", type, limit) && type == "tree") {
            std::string sha;
            if (jsonStringAfter(json, pathEnd, "sha", sha, limit)) {
                trees.push_back({prefix + json.substr(pathStart, pathEnd - pathStart) + "/", sha});
                found = true;
            }
        }
        pos = pathEnd + 1;
    }
    return found;
}

bool loadGithubFiles(std::vector<RepoFile>& files) {
    files.clear();
    const wchar_t* headers = L"User-Agent: CounterNigger3\r\nAccept: application/vnd.github+json\r\nCache-Control: no-cache\r\nPragma: no-cache\r\n";
    std::vector<std::pair<std::string, std::string>> pending;
    pending.push_back({"", "main"});
    for (std::size_t index = 0; index < pending.size() && index < 512; ++index) {
        const std::string prefix = pending[index].first;
        const std::string sha = pending[index].second;
        std::wstring path = L"/repos/TheMarkedStrelok/game1/git/trees/";
        appendUrlEncoded(path, std::wstring(sha.begin(), sha.end()).c_str());
        path += L"?t=";
        path += std::to_wstring(GetTickCount64());
        std::string json;
        if (!httpsGet(L"api.github.com", path.c_str(), headers, json) || jsonFlag(json, "truncated")) {
            files.clear();
            return false;
        }
        if (!parseRepoTreeLevel(json, prefix, files, pending)) {
            files.clear();
            return false;
        }
    }
    if (pending.size() > 512) {
        files.clear();
        return false;
    }
    return !files.empty();
}

bool localFileSize(const wchar_t* path, unsigned long long& size) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &data) || (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }
    size = (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    return true;
}

bool readWholeFile(const wchar_t* path, std::string& data) {
    data.clear();
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 64ll * 1024ll * 1024ll) {
        CloseHandle(file);
        return false;
    }
    data.resize(static_cast<std::size_t>(size.QuadPart));
    DWORD read = 0;
    const BOOL ok = data.empty() || ReadFile(file, data.data(), static_cast<DWORD>(data.size()), &read, nullptr);
    CloseHandle(file);
    return ok && read == data.size();
}

bool gitBlobSha(const std::string& data, std::string& sha) {
    sha.clear();
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        return false;
    }
    if (!CryptCreateHash(provider, CALG_SHA1, 0, 0, &hash)) {
        CryptReleaseContext(provider, 0);
        return false;
    }
    char header[64] = {};
    const int headerLen = sprintf_s(header, "blob %zu", data.size());
    BOOL ok = headerLen > 0 && CryptHashData(hash, reinterpret_cast<const BYTE*>(header), static_cast<DWORD>(headerLen + 1), 0);
    if (ok && !data.empty()) {
        ok = CryptHashData(hash, reinterpret_cast<const BYTE*>(data.data()), static_cast<DWORD>(data.size()), 0);
    }
    BYTE digest[20] = {};
    DWORD digestLen = 20;
    if (ok) {
        ok = CryptGetHashParam(hash, HP_HASHVAL, digest, &digestLen, 0);
    }
    CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    if (!ok || digestLen != 20) {
        return false;
    }
    char hex[41] = {};
    for (DWORD i = 0; i < digestLen; ++i) {
        sprintf_s(hex + i * 2, 3, "%02x", digest[i]);
    }
    sha = hex;
    return true;
}

bool localFileMatchesRepo(const wchar_t* path, const RepoFile& repo) {
    std::string data;
    if (!readWholeFile(path, data)) {
        return false;
    }
    std::string sha;
    if (gitBlobSha(data, sha) && _stricmp(sha.c_str(), repo.sha.c_str()) == 0) {
        return true;
    }
    bool binary = false;
    std::string lf;
    lf.reserve(data.size());
    for (unsigned char ch : data) {
        if (ch == 0) {
            binary = true;
            break;
        }
        if (ch != '\r') {
            lf.push_back(static_cast<char>(ch));
        }
    }
    return !binary && gitBlobSha(lf, sha) && _stricmp(sha.c_str(), repo.sha.c_str()) == 0;
}

bool allowedLocalFile(const std::string& path) {
    return _stricmp(path.c_str(), "settings.ini") == 0 ||
           _stricmp(path.c_str(), "filecache.dat") == 0 ||
           _stricmp(path.c_str(), "apply_update.cmd") == 0 ||
           _stricmp(path.c_str(), "game.exe.pending") == 0;
}

bool repoHasPath(const std::string& path) {
    for (const RepoFile& file : g_repoFiles) {
        if (_stricmp(file.path.c_str(), path.c_str()) == 0) {
            return true;
        }
    }
    return false;
}

void collectLocalFiles(const wchar_t* root, const wchar_t* relative, std::vector<std::string>& files) {
    wchar_t search[MAX_PATH] = {};
    if (relative[0] != L'\0') {
        swprintf_s(search, L"%s%s\\*", root, relative);
    } else {
        swprintf_s(search, L"%s*", root);
    }
    WIN32_FIND_DATAW found{};
    HANDLE find = FindFirstFileW(search, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (wcscmp(found.cFileName, L".") == 0 || wcscmp(found.cFileName, L"..") == 0) {
            continue;
        }
        wchar_t child[MAX_PATH] = {};
        if (relative[0] != L'\0') {
            swprintf_s(child, L"%s\\%s", relative, found.cFileName);
        } else {
            wcsncpy_s(child, found.cFileName, _TRUNCATE);
        }
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (_wcsicmp(found.cFileName, L".git") == 0) {
                continue;
            }
            collectLocalFiles(root, child, files);
            continue;
        }
        char utf8[MAX_PATH] = {};
        WideCharToMultiByte(CP_UTF8, 0, child, -1, utf8, MAX_PATH, nullptr, nullptr);
        std::string path = utf8;
        for (char& ch : path) {
            if (ch == '\\') {
                ch = '/';
            }
        }
        files.push_back(path);
    } while (FindNextFileW(find, &found));
    FindClose(find);
}

bool ensureParentDir(const wchar_t* filePath) {
    wchar_t dir[MAX_PATH] = {};
    wcsncpy_s(dir, filePath, _TRUNCATE);
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (!slash) {
        return true;
    }
    *slash = L'\0';
    wchar_t root[MAX_PATH] = {};
    gameRootDir(root, MAX_PATH);
    if (_wcsicmp(dir, root) == 0 || wcsncmp(dir, root, wcslen(root)) != 0) {
        return CreateDirectoryW(dir, nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
    }
    for (wchar_t* cursor = dir + wcslen(root); *cursor; ++cursor) {
        if (*cursor == L'\\') {
            *cursor = L'\0';
            CreateDirectoryW(dir, nullptr);
            *cursor = L'\\';
        }
    }
    return CreateDirectoryW(dir, nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool writeBinaryFile(const wchar_t* path, const std::string& data) {
    if (!ensureParentDir(path)) {
        return false;
    }
    const DWORD attrs = GetFileAttributesW(path);
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_READONLY))) {
        SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    }
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    const BOOL ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
    CloseHandle(file);
    return ok && written == data.size();
}

bool xmlValue(const std::string& xml, const char* tag, std::string& value) {
    const std::string open = std::string("<") + tag + ">";
    const std::string close = std::string("</") + tag + ">";
    const std::size_t start = xml.find(open);
    if (start == std::string::npos) {
        return false;
    }
    const std::size_t from = start + open.size();
    const std::size_t end = xml.find(close, from);
    if (end == std::string::npos) {
        return false;
    }
    value = xml.substr(from, end - from);
    return true;
}

bool findWanControl(const std::string& xml, std::string& controlPath, std::string& serviceUrn) {
    const char* types[] = {
        "urn:schemas-upnp-org:service:WANIPConnection:1",
        "urn:schemas-upnp-org:service:WANIPConnection:2",
        "urn:schemas-upnp-org:service:WANPPPConnection:1",
        "urn:schemas-upnp-org:service:WANPPPConnection:2",
    };
    for (const char* type : types) {
        const std::size_t service = xml.find(type);
        if (service == std::string::npos) {
            continue;
        }
        const std::size_t tag = xml.find("<controlURL>", service);
        if (tag == std::string::npos) {
            continue;
        }
        if (xmlValue(xml.substr(tag), "controlURL", controlPath)) {
            serviceUrn = type;
            return true;
        }
    }
    return false;
}

bool parseHttpUrl(const char* url, wchar_t* host, INTERNET_PORT& port, wchar_t* path, std::size_t pathChars) {
    if (!url || _strnicmp(url, "http://", 7) != 0) {
        return false;
    }
    const char* rest = url + 7;
    const char* slash = strchr(rest, '/');
    char hostPort[128] = {};
    if (slash) {
        const std::size_t hostLen = static_cast<std::size_t>(slash - rest);
        if (hostLen >= sizeof(hostPort)) {
            return false;
        }
        memcpy(hostPort, rest, hostLen);
        MultiByteToWideChar(CP_UTF8, 0, slash, -1, path, static_cast<int>(pathChars));
    } else {
        strncpy_s(hostPort, rest, _TRUNCATE);
        wcsncpy_s(path, pathChars, L"/", _TRUNCATE);
    }
    port = 80;
    char* colon = strrchr(hostPort, ':');
    if (colon && colon != hostPort) {
        *colon = '\0';
        port = static_cast<INTERNET_PORT>(atoi(colon + 1));
    }
    MultiByteToWideChar(CP_UTF8, 0, hostPort, -1, host, 64);
    return host[0] != L'\0' && port != 0;
}

bool ssdpLocation(const char* lanIp, char* location, std::size_t chars) {
    location[0] = '\0';
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        return false;
    }
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = 0;
    if (lanIp && lanIp[0] != '\0') {
        inet_pton(AF_INET, lanIp, &local.sin_addr);
    }
    if (bind(sock, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        closesocket(sock);
        return false;
    }
    DWORD timeout = 2500;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    if (lanIp && lanIp[0] != '\0') {
        IN_ADDR iface{};
        inet_pton(AF_INET, lanIp, &iface);
        setsockopt(sock, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&iface), sizeof(iface));
    }
    const char* searches[] = {
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n",
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: upnp:rootdevice\r\n\r\n",
    };
    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port = htons(1900);
    inet_pton(AF_INET, "239.255.255.250", &dest.sin_addr);
    for (const char* search : searches) {
        sendto(sock, search, static_cast<int>(strlen(search)), 0, reinterpret_cast<sockaddr*>(&dest), sizeof(dest));
        for (int i = 0; i < 8; ++i) {
            char buffer[1024] = {};
            sockaddr_in from{};
            int fromLen = sizeof(from);
            const int got = recvfrom(sock, buffer, sizeof(buffer) - 1, 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (got <= 0) {
                break;
            }
            buffer[got] = '\0';
            const char* key = nullptr;
            for (char* cursor = buffer; *cursor; ++cursor) {
                if (_strnicmp(cursor, "LOCATION:", 9) == 0) {
                    key = cursor + 9;
                    break;
                }
            }
            if (!key) {
                continue;
            }
            while (*key == ' ' || *key == '\t') {
                ++key;
            }
            std::size_t n = 0;
            while (key[n] && key[n] != '\r' && key[n] != '\n' && n + 1 < chars) {
                location[n] = key[n];
                ++n;
            }
            location[n] = '\0';
            if (location[0] != '\0') {
                closesocket(sock);
                return true;
            }
        }
    }
    closesocket(sock);
    return false;
}

bool discoverGatewayControl(const char* gateway, wchar_t* host, INTERNET_PORT& port, std::string& controlPath, std::string& serviceUrn) {
    wchar_t gatewayWide[64] = {};
    MultiByteToWideChar(CP_UTF8, 0, gateway, -1, gatewayWide, 64);
    const wchar_t* paths[] = {L"/igd.xml", L"/rootDesc.xml", L"/description.xml", L"/gatedesc.xml"};
    const INTERNET_PORT ports[] = {1900, 80, 49152, 5000};
    for (INTERNET_PORT tryPort : ports) {
        for (const wchar_t* path : paths) {
            std::string xml;
            if (!httpExchange(gatewayWide, tryPort, path, L"GET", nullptr, nullptr, xml)) {
                continue;
            }
            if (!findWanControl(xml, controlPath, serviceUrn)) {
                continue;
            }
            wcsncpy_s(host, 64, gatewayWide, _TRUNCATE);
            port = tryPort;
            std::string urlBase;
            if (xmlValue(xml, "URLBase", urlBase)) {
                const std::size_t scheme = urlBase.find("://");
                if (scheme != std::string::npos) {
                    const std::size_t hostStart = scheme + 3;
                    const std::size_t slash = urlBase.find('/', hostStart);
                    std::string hostPort = slash == std::string::npos ? urlBase.substr(hostStart) : urlBase.substr(hostStart, slash - hostStart);
                    const std::size_t colon = hostPort.find(':');
                    if (colon != std::string::npos) {
                        port = static_cast<INTERNET_PORT>(atoi(hostPort.c_str() + colon + 1));
                        hostPort.resize(colon);
                    }
                    MultiByteToWideChar(CP_UTF8, 0, hostPort.c_str(), -1, host, 64);
                }
            }
            return true;
        }
    }
    return false;
}

bool soapWan(const wchar_t* host, INTERNET_PORT port, const std::string& controlPath, const std::string& serviceUrn, const char* action, const char* inner, std::string& response) {
    std::string path = controlPath;
    if (path.empty() || path[0] != '/') {
        path.insert(path.begin(), '/');
    }
    const char* service = serviceUrn.empty() ? "urn:schemas-upnp-org:service:WANIPConnection:1" : serviceUrn.c_str();
    wchar_t pathWide[128] = {};
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, pathWide, 128);
    char body[1024];
    sprintf_s(
        body,
        "<?xml version=\"1.0\"?>"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>",
        action,
        service,
        inner,
        action);
    wchar_t headers[256];
    swprintf_s(
        headers,
        L"Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"%hs#%hs\"\r\n",
        service,
        action);
    return httpExchange(host, port, pathWide, L"POST", headers, body, response);
}

bool GameWindowApplyUrlBase(const std::string& xml, wchar_t* host, INTERNET_PORT& port) {
    std::string urlBase;
    if (!xmlValue(xml, "URLBase", urlBase)) {
        return false;
    }
    const std::size_t scheme = urlBase.find("://");
    if (scheme == std::string::npos) {
        return false;
    }
    const std::size_t hostStart = scheme + 3;
    const std::size_t slash = urlBase.find('/', hostStart);
    std::string hostPort = slash == std::string::npos ? urlBase.substr(hostStart) : urlBase.substr(hostStart, slash - hostStart);
    const std::size_t colon = hostPort.find(':');
    if (colon != std::string::npos) {
        port = static_cast<INTERNET_PORT>(atoi(hostPort.c_str() + colon + 1));
        hostPort.resize(colon);
    }
    MultiByteToWideChar(CP_UTF8, 0, hostPort.c_str(), -1, host, 64);
    return host[0] != L'\0';
}

void GameWindow::openPortForward() {
    m_portMapped = false;
    m_shareAddress[0] = '\0';
    m_upnpHost[0] = L'\0';
    m_upnpPort = 0;
    m_upnpPath.clear();
    m_upnpService.clear();

    char gateway[64] = {};
    if (!lanAndGateway(m_localIp, sizeof(m_localIp), gateway, sizeof(gateway)) &&
        !anyLanAddress(m_localIp, sizeof(m_localIp))) {
        strncpy_s(m_localIp, "127.0.0.1", _TRUNCATE);
        sprintf_s(m_shareAddress, "%s:%d", m_localIp, m_netPort);
        return;
    }

    auto tryMap = [&](const char* lanIp, const char* gatewayIp) {
        if (!lanIp || lanIp[0] == '\0') {
            return false;
        }
        wchar_t host[64] = {};
        INTERNET_PORT port = 1900;
        std::string controlPath;
        std::string serviceUrn;
        wchar_t path[128] = {};
        char location[256] = {};
        bool discovered = false;
        if (ssdpLocation(lanIp, location, sizeof(location)) && parseHttpUrl(location, host, port, path, 128)) {
            std::string xml;
            if (httpExchange(host, port, path, L"GET", nullptr, nullptr, xml) && findWanControl(xml, controlPath, serviceUrn)) {
                discovered = true;
                GameWindowApplyUrlBase(xml, host, port);
            }
        }
        if (!discovered && gatewayIp && gatewayIp[0] != '\0' && strcmp(gatewayIp, "0.0.0.0") != 0) {
            discovered = discoverGatewayControl(gatewayIp, host, port, controlPath, serviceUrn);
        }
        if (!discovered) {
            return false;
        }
        char inner[384];
        sprintf_s(
            inner,
            "<NewRemoteHost></NewRemoteHost>"
            "<NewExternalPort>%d</NewExternalPort>"
            "<NewProtocol>TCP</NewProtocol>"
            "<NewInternalPort>%d</NewInternalPort>"
            "<NewInternalClient>%s</NewInternalClient>"
            "<NewEnabled>1</NewEnabled>"
            "<NewPortMappingDescription>Project1 Game</NewPortMappingDescription>"
            "<NewLeaseDuration>0</NewLeaseDuration>",
            m_netPort,
            m_netPort,
            lanIp);
        std::string response;
        bool mapped = soapWan(host, port, controlPath, serviceUrn, "AddPortMapping", inner, response) &&
                      response.find("UPnPError") == std::string::npos;
        if (!mapped) {
            sprintf_s(
                inner,
                "<NewRemoteHost></NewRemoteHost>"
                "<NewExternalPort>%d</NewExternalPort>"
                "<NewProtocol>TCP</NewProtocol>"
                "<NewInternalPort>%d</NewInternalPort>"
                "<NewInternalClient>%s</NewInternalClient>"
                "<NewEnabled>1</NewEnabled>"
                "<NewPortMappingDescription>Project1 Game</NewPortMappingDescription>"
                "<NewLeaseDuration>3600</NewLeaseDuration>",
                m_netPort,
                m_netPort,
                lanIp);
            mapped = soapWan(host, port, controlPath, serviceUrn, "AddPortMapping", inner, response) &&
                     response.find("UPnPError") == std::string::npos;
        }
        if (!mapped) {
            return false;
        }
        strncpy_s(m_localIp, lanIp, _TRUNCATE);
        wcsncpy_s(m_upnpHost, host, _TRUNCATE);
        m_upnpPort = port;
        m_upnpPath = controlPath;
        m_upnpService = serviceUrn;
        m_portMapped = true;
        std::string publicIp;
        std::string ipResponse;
        if (soapWan(host, port, controlPath, serviceUrn, "GetExternalIPAddress", "", ipResponse)) {
            xmlValue(ipResponse, "NewExternalIPAddress", publicIp);
        }
        if (!publicIp.empty() && publicIp != "0.0.0.0") {
            sprintf_s(m_shareAddress, "%s:%d", publicIp.c_str(), m_netPort);
        } else {
            sprintf_s(m_shareAddress, "%s:%d", m_localIp, m_netPort);
        }
        return true;
    };

    if (tryMap(m_localIp, gateway)) {
        return;
    }

    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size > 0) {
        std::vector<unsigned char> buffer(size);
        IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
        if (GetAdaptersInfo(adapters, &size) == NO_ERROR) {
            for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
                const char* ip = adapter->IpAddressList.IpAddress.String;
                const char* gw = adapter->GatewayList.IpAddress.String;
                if (!ip || ip[0] == '0' || strcmp(ip, m_localIp) == 0) {
                    continue;
                }
                if (tryMap(ip, gw)) {
                    return;
                }
            }
        }
    }
    sprintf_s(m_shareAddress, "%s:%d", m_localIp, m_netPort);
}

void GameWindow::closePortForward() {
    if (!m_portMapped) {
        return;
    }
    if (m_upnpHost[0] != L'\0' && !m_upnpPath.empty()) {
        char inner[160];
        sprintf_s(
            inner,
            "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>TCP</NewProtocol>",
            m_netPort);
        std::string response;
        soapWan(m_upnpHost, m_upnpPort, m_upnpPath, m_upnpService, "DeletePortMapping", inner, response);
    }
    m_portMapped = false;
}

void GameWindow::copyShareAddress() {
    if (m_shareAddress[0] == '\0' || !OpenClipboard(m_hwnd)) {
        return;
    }
    EmptyClipboard();
    const std::size_t bytes = strlen(m_shareAddress) + 1;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory) {
        char* text = static_cast<char*>(GlobalLock(memory));
        if (text) {
            memcpy(text, m_shareAddress, bytes);
            GlobalUnlock(memory);
            SetClipboardData(CF_TEXT, memory);
        }
    }
    CloseClipboard();
}

void GameWindow::hostGame() {
    startNetwork();
    releaseFirewallSocket();
    stopNetwork();
    m_listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_listenSocket == INVALID_SOCKET) {
        return;
    }
    BOOL reuse = TRUE;
    setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(m_netPort));
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(m_listenSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(m_listenSocket, 8) != 0) {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return;
    }
    setNonBlocking(m_listenSocket);
    m_hosting = true;
    m_team = kTeamBlue;
    m_winTeam = -1;
    m_roundLocked = false;
    unsigned seed = 1;
    rand_s(&seed);
    beginRound(seed);
    openPortForward();
}

void GameWindow::joinGame() {
    startNetwork();
    stopNetwork();
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        return;
    }
    char hostName[64] = {};
    strncpy_s(hostName, m_netHost, _TRUNCATE);
    int port = m_netPort;
    char* colon = strrchr(hostName, ':');
    if (colon && colon != hostName) {
        *colon = '\0';
        const int parsed = atoi(colon + 1);
        if (parsed > 0 && parsed <= 65535) {
            port = parsed;
            m_netPort = parsed;
        }
    }
    char portText[16];
    sprintf_s(portText, "%d", port);
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* resolved = nullptr;
    if (getaddrinfo(hostName, portText, &hints, &resolved) != 0 || !resolved) {
        closesocket(sock);
        return;
    }
    const sockaddr_in* resolvedAddr = reinterpret_cast<const sockaddr_in*>(resolved->ai_addr);
    const bool connected = connectWithTimeout(sock, *resolvedAddr, 5000);
    freeaddrinfo(resolved);
    if (!connected) {
        closesocket(sock);
        return;
    }
    BOOL nodelay = TRUE;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
    BOOL keepalive = TRUE;
    setsockopt(sock, SOL_SOCKET, SO_KEEPALIVE, reinterpret_cast<const char*>(&keepalive), sizeof(keepalive));
    setNonBlocking(sock);
    m_sockets[0] = sock;
    m_hosting = false;
    char hello[64];
    sprintf_s(hello, "H %d\n", m_playerId);
    send(sock, hello, static_cast<int>(strlen(hello)), 0);
    sendName();
}

void GameWindow::sendNetLine(const char* line) {
    if (!line) {
        return;
    }
    const int length = static_cast<int>(strlen(line));
    for (int i = 0; i < kMaxPeers; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            send(m_sockets[i], line, length, 0);
        }
    }
}

void GameWindow::sendShot(float x, float y, float z, float vx, float vy, float vz, float volume, bool automatic) {
    char line[128];
    sprintf_s(line, "F %d %.3f %.3f %.3f %.3f %.3f %.3f %.2f %d\n", m_playerId, x, y, z, vx, vy, vz, volume, automatic ? 1 : 0);
    sendNetLine(line);
}

void GameWindow::sendName() {
    char line[64];
    sprintf_s(line, "N %d %s\n", m_playerId, m_playerName);
    sendNetLine(line);
}

void GameWindow::sendDamage(int victimId, float amount, int part, float x, float y, float z) {
    char line[96];
    sprintf_s(line, "D %d %.1f %d %.3f %.3f %.3f %d\n", victimId, amount, part, x, y, z, m_playerId);
    sendNetLine(line);
}

void GameWindow::sendLocalState() {
    char line[128];
    sprintf_s(line, "P %d %.3f %.3f %.3f %.3f %.1f\n", m_playerId, m_playerX, m_playerY, m_playerZ, m_yaw, m_health);
    sendNetLine(line);
    sendName();
    sendKills();
    sendReviveState();
    if (m_hosting) {
        char line[48];
        sprintf_s(line, "Y %.2f\n", m_matchLeft);
        sendNetLine(line);
        sprintf_s(line, "C %.2f\n", m_countdown);
        sendNetLine(line);
        sprintf_s(line, "R %d\n", m_weather);
        sendNetLine(line);
    }
}

void GameWindow::sendKills() {
    char line[48];
    sprintf_s(line, "K %d %d\n", m_playerId, m_kills);
    sendNetLine(line);
}

void GameWindow::sendWorldSound(int kind, float x, float y, float z, float gain) {
    char line[128];
    sprintf_s(line, "A %d %d %.3f %.3f %.3f %.2f\n", m_playerId, kind, x, y, z, gain);
    sendNetLine(line);
}

void GameWindow::playWorldSound(int id, int kind, float x, float y, float z, float gain) {
    if (id == m_playerId) {
        return;
    }
    const int remote = remoteSlot(id);
    wchar_t alias[16] = {};
    if (kind == 0 && remote >= 0) {
        swprintf_s(alias, L"rwalk%d", remote);
        playSoundFile(L"walking-sound.mp3", alias, true, 2, x, y, z, false, gain);
        m_remoteWalkLive[remote] = true;
        return;
    }
    if (kind == 1 && remote >= 0) {
        swprintf_s(alias, L"rwalk%d", remote);
        stopSound(alias);
        m_remoteWalkLive[remote] = false;
        return;
    }
    if (kind == 10) {
        playSoundFile(L"airstrike_jet.mp3", L"firejet", false, 0, x, y, z, false, gain);
        m_fireJetLive = true;
        m_fireJetTime = 0.0f;
        m_fireJetX = x;
        m_fireJetY = y;
        m_fireJetZ = z;
        return;
    }
    if (kind == 9) {
        playSoundFile(L"airstrike_jet.mp3", L"gasjet", false, 0, x, y, z, false, gain);
        m_gasJetLive = true;
        m_gasJetTime = 0.0f;
        m_gasJetX = x;
        m_gasJetY = y;
        m_gasJetZ = z;
        return;
    }
    if (kind == 2) {
        playSoundFile(L"airstrike_jet.mp3", L"jet", false, 0, x, y, z, false, gain);
        m_jetLive = true;
        m_jetTime = 0.0f;
        m_jetX = x;
        m_jetY = y;
        m_jetZ = z;
        return;
    }
    if (kind == 3) {
        swprintf_s(alias, L"boom%d", std::abs(static_cast<int>(x * 3.0f + z * 5.0f)) % 6);
        playSoundFile(L"granade_entity_explosion.mp3", alias, false, 0, x, y, z, true, gain);
        return;
    }
    if (kind == 4) {
        playSoundFile(L"grenade landing.mp3", L"land", false, 0, x, y, z, true, gain);
        return;
    }
    if (kind == 5) {
        playSoundFile(L"death_sound.mp3", L"death", false, 0, x, y, z, true, gain);
        return;
    }
    if (kind == 6 && remote >= 0) {
        swprintf_s(alias, L"rdig%d", remote);
        playSoundFile(L"dirt_digging.mp3", alias, true, 0, x, y, z, false, gain);
        m_remoteDigLive[remote] = true;
        return;
    }
    if (kind == 7 && remote >= 0) {
        swprintf_s(alias, L"rdig%d", remote);
        stopSound(alias);
        m_remoteDigLive[remote] = false;
        return;
    }
    if (kind == 8) {
        playSoundFile(L"minecraft_hit_soundmp3converter_WmKv8sp.mp3", L"hit", false, 1, x, y, z, true, gain);
    }
}

void GameWindow::updateRemoteSounds() {
    for (int i = 0; i < kMaxRemotes; ++i) {
        wchar_t alias[16] = {};
        if (m_remoteWalkLive[i]) {
            swprintf_s(alias, L"rwalk%d", i);
            if (!m_remoteLive[i] || m_remoteHealth[i] <= 0.0f) {
                stopSound(alias);
                m_remoteWalkLive[i] = false;
            } else {
                setSoundVolume(alias, 2, m_remoteX[i], m_remoteY[i], m_remoteZ[i], false);
            }
        }
        if (m_remoteDigLive[i]) {
            swprintf_s(alias, L"rdig%d", i);
            if (!m_remoteLive[i]) {
                stopSound(alias);
                m_remoteDigLive[i] = false;
            } else {
                setSoundVolume(alias, 0, m_remoteX[i], m_remoteY[i], m_remoteZ[i], false);
            }
        }
    }
}

void GameWindow::sendWorldEvent(int type, float x, float y, float z) {
    char line[128];
    sprintf_s(line, "E %d %d %.3f %.3f %.3f\n", m_playerId, type, x, y, z);
    for (int i = 0; i < kMaxPeers; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            send(m_sockets[i], line, static_cast<int>(strlen(line)), 0);
        }
    }
}

void GameWindow::sendBlock(float x, float y, float z, float yaw) {
    char line[128];
    sprintf_s(line, "B %d %.3f %.3f %.3f %.3f\n", m_playerId, x, y, z, yaw);
    for (int i = 0; i < kMaxPeers; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            send(m_sockets[i], line, static_cast<int>(strlen(line)), 0);
        }
    }
}

void GameWindow::sendPlacedBlocks(SOCKET socket) {
    if (socket == INVALID_SOCKET) {
        return;
    }
    for (const PlaceBlock& block : m_blocks) {
        char line[128];
        sprintf_s(line, "B 0 %.3f %.3f %.3f %.3f\n", block.x, block.y, block.z, block.yaw);
        send(socket, line, static_cast<int>(strlen(line)), 0);
    }
}

void GameWindow::localListenText(wchar_t* out, std::size_t chars) const {
    wchar_t addresses[192] = L"";
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size > 0) {
        std::vector<unsigned char> buffer(size);
        IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
        if (GetAdaptersInfo(adapters, &size) == NO_ERROR) {
            for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
                const char* ip = adapter->IpAddressList.IpAddress.String;
                if (!ip || ip[0] == '0' || strcmp(ip, "127.0.0.1") == 0 || strncmp(ip, "169.254.", 8) == 0) {
                    continue;
                }
                wchar_t wide[64] = {};
                MultiByteToWideChar(CP_UTF8, 0, ip, -1, wide, 64);
                if (addresses[0] != L'\0') {
                    wcscat_s(addresses, L", ");
                }
                wcscat_s(addresses, wide);
            }
        }
    }
    if (addresses[0] == L'\0') {
        wcscpy_s(addresses, L"this PC");
    }
    wchar_t share[80] = {};
    MultiByteToWideChar(CP_UTF8, 0, m_shareAddress, -1, share, 80);
    if (m_portMapped) {
        swprintf_s(out, chars, L"Hosting. Outside players join %s. Local addresses: %s", share, addresses);
    } else {
        swprintf_s(out, chars, L"Hosting. Router port open failed. Try %s", addresses);
    }
}

void GameWindow::handleNetLine(int slot, const char* line) {
    int id = 0;
    int type = 0;
    float x = 0, y = 0, z = 0, yaw = 0, health = 0;
    int team = 0;
    int blueScore = 0;
    int redScore = 0;
    unsigned seed = 0;
    if (sscanf_s(line, "T %d %d", &id, &team) == 2 && (team == kTeamBlue || team == kTeamRed)) {
        if (id == m_playerId) {
            if (m_team != team) {
                m_team = team;
                respawnPlayer();
            }
        } else {
            const int remote = remoteSlot(id);
            if (remote >= 0) {
                m_remoteId[remote] = id;
                m_remoteTeam[remote] = team;
                m_remoteLive[remote] = true;
            }
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "S %d %d", &blueScore, &redScore) == 2) {
        if (!m_hosting) {
            m_blueScore = blueScore;
            m_redScore = redScore;
        }
        return;
    }
    if (sscanf_s(line, "M %u", &seed) == 1) {
        if (!m_hosting && seed != 0 && seed != m_worldSeed) {
            m_winTeam = -1;
            beginRound(seed);
        }
        return;
    }
    int weather = 0;
    if (sscanf_s(line, "R %d", &weather) == 1) {
        applyWeather(weather);
        return;
    }
    if (sscanf_s(line, "W %d", &team) == 1) {
        if (!m_hosting) {
            m_winTeam = team;
            m_winTimer = kWinScreenSeconds;
            m_roundLocked = true;
            m_countdown = 0.0f;
            m_goTime = 0.0f;
        }
        return;
    }
    float matchLeft = 0.0f;
    if (sscanf_s(line, "Y %f", &matchLeft) == 1) {
        if (!m_hosting) {
            m_matchLeft = matchLeft;
        }
        return;
    }
    float countdown = 0.0f;
    if (sscanf_s(line, "C %f", &countdown) == 1) {
        if (!m_hosting) {
            if (m_countdown > 0.0f && countdown <= 0.0f && m_goTime <= 0.0f) {
                m_goTime = 0.75f;
            }
            m_countdown = countdown;
        }
        return;
    }
    int reviveFlag = 0;
    if (sscanf_s(line, "V %d %d", &id, &reviveFlag) == 2 && id != m_playerId) {
        const int remote = remoteSlot(id);
        if (remote >= 0) {
            m_remoteId[remote] = id;
            m_remoteRevivable[remote] = reviveFlag != 0;
            m_remoteLive[remote] = true;
        }
        if (m_hosting) {
            char relay[64];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    int reviveTarget = 0;
    if (sscanf_s(line, "Z %d %d", &id, &reviveTarget) == 2) {
        if (reviveTarget == m_playerId && m_dead && m_canRevive && idIsTeammate(id)) {
            reviveLocal();
        }
        if (m_hosting) {
            char relay[64];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    int kills = 0;
    if (sscanf_s(line, "K %d %d", &id, &kills) == 2) {
        if (id != m_playerId) {
            const int remote = remoteSlot(id);
            if (remote >= 0) {
                m_remoteId[remote] = id;
                m_remoteKills[remote] = kills < 0 ? 0 : kills;
                m_remoteLive[remote] = true;
            }
            if (m_hosting) {
                char relay[64];
                sprintf_s(relay, "%s\n", line);
                for (int i = 0; i < kMaxPeers; ++i) {
                    if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                        send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                    }
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "K %d", &id) == 1) {
        if (m_hosting && !m_roundLocked) {
            int killerTeam = -1;
            if (id == m_playerId) {
                killerTeam = m_team;
            } else {
                const int remote = remoteSlot(id);
                if (remote >= 0 && m_remoteLive[remote]) {
                    killerTeam = m_remoteTeam[remote];
                }
            }
            if (killerTeam == kTeamRed) {
                m_redScore += kKillPoints;
            } else if (killerTeam == kTeamBlue) {
                m_blueScore += kKillPoints;
            }
            sendScores();
        }
        return;
    }
    int killerId = 0;
    int victimId = 0;
    int weapon = 0;
    if (sscanf_s(line, "Q %d %d %d", &killerId, &victimId, &weapon) == 3) {
        if (killerId != m_playerId) {
            pushKillFeed(killerId, victimId, weapon);
        }
        if (m_hosting) {
            char relay[64];
            sprintf_s(relay, "Q %d %d %d\n", killerId, victimId, weapon);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    int soundKind = 0;
    float soundGain = 1.0f;
    if (sscanf_s(line, "A %d %d %f %f %f %f", &id, &soundKind, &x, &y, &z, &soundGain) == 6) {
        playWorldSound(id, soundKind, x, y, z, soundGain);
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "H %d", &id) == 1) {
        m_peerId[slot] = id;
        const int remote = remoteSlot(id);
        if (remote >= 0 && id != m_playerId) {
            if (m_remoteId[remote] != id) {
                m_remoteTeam[remote] = -1;
            }
            m_remoteId[remote] = id;
            m_remoteLive[remote] = true;
            if (m_hosting && m_remoteTeam[remote] < 0) {
                const int assigned = chooseTeam(id);
                if (assigned < 0) {
                    closesocket(m_sockets[slot]);
                    m_sockets[slot] = INVALID_SOCKET;
                    m_remoteLive[remote] = false;
                    m_remotePose[remote] = false;
                    m_peerId[slot] = 0;
                    return;
                }
                m_remoteTeam[remote] = assigned;
                char teamLine[64];
                sprintf_s(teamLine, "T %d %d\n", id, assigned);
                sendNetLine(teamLine);
            }
        }
        sendName();
        return;
    }
    char remoteName[24] = {};
    if (line[0] == 'X' && line[1] == ' ') {
        const int kickId = atoi(line + 2);
        const char* reason = strchr(line + 2, ' ');
        reason = reason ? reason + 1 : "";
        if (kickId == m_playerId) {
            strncpy_s(m_kickReason, reason[0] ? reason : "none", _TRUNCATE);
            leaveToMenu();
            return;
        }
        if (m_hosting) {
            kickPlayer(kickId, reason);
        }
        return;
    }
    if (sscanf_s(line, "N %d %23s", &id, remoteName, static_cast<unsigned>(sizeof(remoteName))) == 2 && id != m_playerId) {
        const int remote = remoteSlot(id);
        if (remote >= 0) {
            strncpy_s(m_remoteName[remote], remoteName, _TRUNCATE);
            m_remoteId[remote] = id;
            m_remoteLive[remote] = true;
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "P %d %f %f %f %f %f", &id, &x, &y, &z, &yaw, &health) == 6) {
        if (id == m_playerId) {
            return;
        }
        const int remote = remoteSlot(id);
        if (remote >= 0) {
            const bool fresh = !m_remoteLive[remote] || !m_remotePose[remote] || m_remoteId[remote] != id;
            if (m_remoteId[remote] != id) {
                m_remoteTeam[remote] = -1;
            }
            m_remoteId[remote] = id;
            const float dx = x - m_remoteX[remote];
            const float dy = y - m_remoteY[remote];
            const float dz = z - m_remoteZ[remote];
            const bool jumped = dx * dx + dz * dz > 16.0f || std::fabs(dy) > 2.4f;
            m_remoteTargetX[remote] = x;
            m_remoteTargetY[remote] = y;
            m_remoteTargetZ[remote] = z;
            m_remoteTargetYaw[remote] = yaw;
            if (fresh || jumped) {
                m_remoteX[remote] = x;
                m_remoteY[remote] = y;
                m_remoteZ[remote] = z;
                m_remoteYaw[remote] = yaw;
            }
            m_remoteHealth[remote] = health;
            if (health > 0.0f) {
                m_remoteRevivable[remote] = false;
            }
            m_remoteLive[remote] = true;
            m_remotePose[remote] = true;
            if (m_hosting && m_remoteTeam[remote] < 0) {
                const int assigned = chooseTeam(id);
                if (assigned >= 0) {
                    m_remoteTeam[remote] = assigned;
                    char teamLine[64];
                    sprintf_s(teamLine, "T %d %d\n", id, assigned);
                    sendNetLine(teamLine);
                }
            }
        }
        m_peerId[slot] = id;
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "L %d", &id) == 1 && id != m_playerId) {
        const int remote = remoteSlot(id);
        if (remote >= 0 && m_remoteLive[remote] && m_remoteId[remote] == id) {
            m_remoteLive[remote] = false;
            m_remotePose[remote] = false;
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "B %d %f %f %f %f", &id, &x, &y, &z, &yaw) == 5 && id != m_playerId) {
        bool exists = false;
        for (const PlaceBlock& block : m_blocks) {
            const float dx = block.x - x;
            const float dy = block.y - y;
            const float dz = block.z - z;
            if (dx * dx + dy * dy + dz * dz < 0.0025f) {
                exists = true;
                break;
            }
        }
        if (!exists && m_blocks.size() < kMaxBlocks) {
            m_blocks.push_back(PlaceBlock{x, y, z, yaw});
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "E %d %d %f %f %f", &id, &type, &x, &y, &z) == 5 && id != m_playerId) {
        if (type == 1) {
            terrainExplode(x, y, z, 2.0f, 64.0f);
            destroyBlocksNear(x, y, z, 2.0f);
            spawnBlast(x, y, z);
            const float dx = m_playerX - x;
            const float dy = (m_playerY + 0.5f) - y;
            const float dz = m_playerZ - z;
            const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (dist < 4.0f && !idIsTeammate(id)) {
                hurtPlayer(55.0f * (1.0f - dist / 4.0f));
            }
        }
        if (type == 2) {
            detonateMortar(x, y, z, false, id);
        }
        if (type == 3) {
            startMortarStrike(x, y, z, false);
        }
        if (type == 4) {
            startGasStrike(x, y, z, false, id);
        }
        if (type == 5) {
            startFireStrike(x, y, z, false, id);
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    float vx = 0, vy = 0, vz = 0;
    float shotVolume = 1.0f;
    int autoFlag = 0;
    const int shotFields = sscanf_s(line, "F %d %f %f %f %f %f %f %f %d", &id, &x, &y, &z, &vx, &vy, &vz, &shotVolume, &autoFlag);
    if ((shotFields == 7 || shotFields == 8 || shotFields == 9) && id != m_playerId) {
        if (shotFields == 7) {
            shotVolume = 1.0f;
        }
        noteCombat();
        spawnShot(id, x, y, z, vx, vy, vz);
        {
            const int remote = remoteSlot(id);
            if (remote >= 0) {
                m_remoteShootAnim[remote] = 0.28f;
            }
        }
        if (shotFields == 9 && autoFlag != 0) {
            const int remote = remoteSlot(id);
            if (remote >= 0) {
                wchar_t alias[16] = {};
                swprintf_s(alias, L"rauto%d", remote);
                if (!m_remoteAutoLive[remote]) {
                    playSoundFile(L"automatic_gun.mp3", alias, true, 1, x, y, z, true, shotVolume);
                    m_remoteAutoLive[remote] = true;
                } else {
                    setSoundVolume(alias, 1, x, y, z, true, shotVolume);
                }
                m_remoteAutoTime[remote] = 0.22f;
            }
        } else {
            wchar_t alias[16] = {};
            swprintf_s(alias, L"rshot%d", m_remoteShotSound);
            m_remoteShotSound = (m_remoteShotSound + 1) % 4;
            playSoundFile(L"pistol-shot.mp3", alias, false, 1, x, y, z, true, shotVolume);
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    float amount = 0.0f;
    int part = 0;
    int shooter = 0;
    const int damageFields = sscanf_s(line, "D %d %f %d %f %f %f %d", &id, &amount, &part, &x, &y, &z, &shooter);
    if (damageFields == 6 || damageFields == 7) {
        const bool blockedTeamHit = damageFields == 7 && part != 3 && id == m_playerId && idIsTeammate(shooter);
        if (!blockedTeamHit) {
            spawnBlood(x, y, z);
            if (id == m_playerId) {
                m_lastHitHead = part == 1 && amount >= m_health;
                hurtPlayer(amount);
                if (part == 2) {
                    m_legSlow = 5.0f;
                }
            }
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < kMaxPeers; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
    }
}

void GameWindow::updateNetwork() {
    if (m_hosting && m_listenSocket != INVALID_SOCKET) {
        SOCKET incoming = accept(m_listenSocket, nullptr, nullptr);
        if (incoming != INVALID_SOCKET) {
            int slot = -1;
            for (int i = 0; i < kMaxPeers; ++i) {
                if (m_sockets[i] == INVALID_SOCKET) {
                    slot = i;
                    break;
                }
            }
            if (slot >= 0) {
                BOOL nodelay = TRUE;
                setsockopt(incoming, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
                BOOL keepalive = TRUE;
                setsockopt(incoming, SOL_SOCKET, SO_KEEPALIVE, reinterpret_cast<const char*>(&keepalive), sizeof(keepalive));
                setNonBlocking(incoming);
                m_sockets[slot] = incoming;
                char hello[64];
                sprintf_s(hello, "H %d\n", m_playerId);
                send(incoming, hello, static_cast<int>(strlen(hello)), 0);
                char nameLine[64];
                sprintf_s(nameLine, "N %d %s\n", m_playerId, m_playerName);
                send(incoming, nameLine, static_cast<int>(strlen(nameLine)), 0);
                sendPlacedBlocks(incoming);
                char teamLine[64];
                sprintf_s(teamLine, "T %d %d\n", m_playerId, m_team);
                send(incoming, teamLine, static_cast<int>(strlen(teamLine)), 0);
                char mapLine[64];
                sprintf_s(mapLine, "M %u\n", m_worldSeed);
                send(incoming, mapLine, static_cast<int>(strlen(mapLine)), 0);
                char weatherLine[32];
                sprintf_s(weatherLine, "R %d\n", m_weather);
                send(incoming, weatherLine, static_cast<int>(strlen(weatherLine)), 0);
                char scoreLine[64];
                sprintf_s(scoreLine, "S %d %d\n", m_blueScore, m_redScore);
                send(incoming, scoreLine, static_cast<int>(strlen(scoreLine)), 0);
                for (int remote = 0; remote < kMaxRemotes; ++remote) {
                    if (!m_remoteLive[remote] || m_remoteTeam[remote] < 0) {
                        continue;
                    }
                    sprintf_s(teamLine, "T %d %d\n", m_remoteId[remote], m_remoteTeam[remote]);
                    send(incoming, teamLine, static_cast<int>(strlen(teamLine)), 0);
                }
            } else {
                closesocket(incoming);
            }
        }
    }

    for (int i = 0; i < kMaxPeers; ++i) {
        if (m_sockets[i] == INVALID_SOCKET) {
            continue;
        }
        char chunk[128];
        const int got = recv(m_sockets[i], chunk, sizeof(chunk), 0);
        if (got == 0 || (got < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) {
            closesocket(m_sockets[i]);
            m_sockets[i] = INVALID_SOCKET;
            if (m_hosting) {
                const int remote = remoteSlot(m_peerId[i]);
                if (m_peerId[i] != 0 && remote >= 0 && m_remoteLive[remote] && m_remoteId[remote] == m_peerId[i]) {
                    m_remoteLive[remote] = false;
                    m_remotePose[remote] = false;
                    m_remoteTeam[remote] = -1;
                    char leave[32];
                    sprintf_s(leave, "L %d\n", m_peerId[i]);
                    for (int peer = 0; peer < kMaxPeers; ++peer) {
                        if (peer != i && m_sockets[peer] != INVALID_SOCKET) {
                            send(m_sockets[peer], leave, static_cast<int>(strlen(leave)), 0);
                        }
                    }
                }
            } else {
                dropRemotes();
            }
            m_peerId[i] = 0;
            m_netLen[i] = 0;
            continue;
        }
        if (got < 0) {
            continue;
        }
        for (int n = 0; n < got; ++n) {
            if (chunk[n] == '\n') {
                m_netBuf[i][m_netLen[i]] = '\0';
                handleNetLine(i, m_netBuf[i]);
                m_netLen[i] = 0;
            } else if (m_netLen[i] < 255) {
                m_netBuf[i][m_netLen[i]++] = chunk[n];
            }
        }
    }

    m_netSendTimer += 0.016f;
    if (m_netSendTimer >= 0.05f) {
        m_netSendTimer = 0.0f;
        sendLocalState();
        if (m_hosting) {
            sendTeamState();
        }
    }
}

void GameWindow::updateRemotePlayers(float dt) {
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (!m_remoteLive[i] || !m_remotePose[i]) {
            continue;
        }
        const float blend = dt * 14.0f;
        const float follow = blend > 1.0f ? 1.0f : blend;
        m_remoteX[i] += (m_remoteTargetX[i] - m_remoteX[i]) * follow;
        m_remoteZ[i] += (m_remoteTargetZ[i] - m_remoteZ[i]) * follow;
        float yawDelta = m_remoteTargetYaw[i] - m_remoteYaw[i];
        while (yawDelta > 3.14159265f) {
            yawDelta -= 6.2831853f;
        }
        while (yawDelta < -3.14159265f) {
            yawDelta += 6.2831853f;
        }
        m_remoteYaw[i] += yawDelta * follow;

        float supportY = m_remoteY[i];
        const bool supported = standAt(m_remoteX[i], m_remoteZ[i], m_remoteY[i], supportY);
        const bool airborne = supported && m_remoteTargetY[i] > supportY + 0.14f;
        float standY = m_remoteTargetY[i];
        if (!airborne && supported && supportY > standY) {
            standY = supportY;
        }
        const float delta = standY - m_remoteY[i];
        if (airborne) {
            m_remoteY[i] += delta * follow;
        } else if (delta > 0.001f && delta <= kMaxSmoothStep) {
            const float rise = kStepClimbSpeed * dt;
            m_remoteY[i] += delta < rise ? delta : rise;
        } else if (delta < -0.001f && delta >= -kMaxSmoothStep) {
            const float drop = kStepDropSpeed * dt;
            m_remoteY[i] += -delta < drop ? delta : -drop;
        } else {
            m_remoteY[i] += delta * follow;
        }
        m_remoteAnimTime[i] += dt;
        if (m_remoteHealth[i] <= 0.0f) {
            m_remoteRagdollTime[i] += dt;
        } else {
            m_remoteRagdollTime[i] = 0.0f;
        }
        if (m_remoteShootAnim[i] > 0.0f) {
            m_remoteShootAnim[i] -= dt;
            if (m_remoteShootAnim[i] < 0.0f) {
                m_remoteShootAnim[i] = 0.0f;
            }
        }
    }
    for (int i = 0; i < kDummyMax; ++i) {
        if (m_dummyLive[i]) {
            const float animScale = (m_zombies && m_dummyHealth[i] > 0.0f) ? (m_zombieRunning[i] ? 1.55f : 0.88f) : 1.0f;
            m_dummyAnimTime[i] += dt * animScale;
            if (m_dummyHealth[i] <= 0.0f) {
                m_dummyDeathTime[i] += dt;
                if (m_zombies && m_dummyDeathTime[i] >= 3.0f) {
                    m_dummyLive[i] = false;
                }
            } else {
                m_dummyDeathTime[i] = 0.0f;
            }
        }
    }
}

void GameWindow::drawRemotePlayers() {
    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (!m_remoteLive[i]) {
            continue;
        }
        PlayerPose pose{};
        pose.x = m_remoteX[i];
        pose.y = m_remoteY[i];
        pose.z = m_remoteZ[i];
        pose.yaw = m_remoteYaw[i];
        pose.heightScale = 1.0f;
        pose.grounded = true;
        pose.team = m_remoteTeam[i] == kTeamRed ? kTeamRed : kTeamBlue;
        const float rdx = m_remoteX[i] - m_remotePrevX[i];
        const float rdz = m_remoteZ[i] - m_remotePrevZ[i];
        pose.moveBlend = (rdx * rdx + rdz * rdz) > 0.0004f || m_remoteWalkLive[i] ? 1.0f : 0.0f;
        pose.walkPhase = m_remoteAnimTime[i] * 8.0f;
        pose.animTime = m_remoteAnimTime[i];
        pose.shootBlend = m_remoteAutoLive[i] ? 1.0f : (m_remoteShootAnim[i] > 0.0f ? (m_remoteShootAnim[i] / 0.28f) : 0.0f);
        pose.ragdoll = m_remoteHealth[i] <= 0.0f;
        pose.ragdollTime = pose.ragdoll ? m_remoteRagdollTime[i] : 0.0f;
        if (pose.ragdoll) {
            pose.moveBlend = 0.0f;
            pose.shootBlend = 0.0f;
            pose.grounded = true;
        }
        float supportY = m_remoteY[i];
        if (!pose.ragdoll && standAt(m_remoteX[i], m_remoteZ[i], m_remoteY[i], supportY) && m_remoteY[i] > supportY + 0.14f) {
            pose.grounded = false;
        }
        std::vector<Vertex> verts(kPlayerVertexCapacity);
        const UINT count = buildPlayerMesh(pose, verts.data(), kPlayerVertexCapacity);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
            m_context->Unmap(m_playerVB.Get(), 0);
        }
        m_context->IASetVertexBuffers(0, 1, m_playerVB.GetAddressOf(), &stride, &offset);
        if (m_wallhack) {
            for (UINT v = 0; v < count; ++v) {
                verts[v].r = 0.18f;
                verts[v].g = 0.92f;
                verts[v].b = 0.22f;
            }
            if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
                m_context->Unmap(m_playerVB.Get(), 0);
            }
            m_context->OMSetDepthStencilState(m_depthOccluded.Get(), 0);
            m_context->Draw(count, 0);
            for (UINT v = 0; v < count; ++v) {
                verts[v].r = 0.95f;
                verts[v].g = 0.16f;
                verts[v].b = 0.14f;
            }
            if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
                m_context->Unmap(m_playerVB.Get(), 0);
            }
            m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
            m_context->Draw(count, 0);
            m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        } else {
            m_context->Draw(count, 0);
        }
        if (m_remoteHealth[i] <= 0.0f && m_remoteRevivable[i] && remoteIsTeammate(i)) {
            for (UINT v = 0; v < count; ++v) {
                verts[v].r = 0.18f;
                verts[v].g = 0.95f;
                verts[v].b = 0.28f;
            }
            if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
                m_context->Unmap(m_playerVB.Get(), 0);
            }
            m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
            m_context->Draw(count, 0);
            m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        }
        m_remotePrevX[i] = m_remoteX[i];
        m_remotePrevZ[i] = m_remoteZ[i];
    }
    std::vector<Vertex> zombieWalkMesh;
    std::vector<Vertex> zombieRunMesh;
    UINT zombieWalkCount = 0;
    UINT zombieRunCount = 0;
    if (m_zombies) {
        zombieWalkMesh.resize(kPlayerVertexCapacity);
        zombieRunMesh.resize(kPlayerVertexCapacity);
        PlayerPose shared{};
        shared.heightScale = 1.0f;
        shared.grounded = true;
        shared.team = kTeamRed;
        shared.moveBlend = 1.0f;
        shared.animTime = m_animTime * 0.88f;
        shared.walkPhase = shared.animTime * 7.0f;
        zombieWalkCount = buildPlayerMeshLocal(shared, zombieWalkMesh.data(), kPlayerVertexCapacity);
        shared.animTime = m_animTime * 1.55f;
        shared.walkPhase = shared.animTime * 11.0f;
        zombieRunCount = buildPlayerMeshLocal(shared, zombieRunMesh.data(), kPlayerVertexCapacity);
        for (UINT v = 0; v < zombieWalkCount; ++v) {
            zombieWalkMesh[v].r = zombieWalkMesh[v].r * 0.62f + 0.16f;
            zombieWalkMesh[v].g = zombieWalkMesh[v].g * 0.58f + 0.34f;
            zombieWalkMesh[v].b = zombieWalkMesh[v].b * 0.48f + 0.10f;
        }
        for (UINT v = 0; v < zombieRunCount; ++v) {
            zombieRunMesh[v].r = zombieRunMesh[v].r * 0.62f + 0.16f;
            zombieRunMesh[v].g = zombieRunMesh[v].g * 0.58f + 0.34f;
            zombieRunMesh[v].b = zombieRunMesh[v].b * 0.48f + 0.10f;
        }
    }
    for (int i = 0; i < kDummyMax; ++i) {
        if (!m_dummyLive[i]) {
            continue;
        }
        PlayerPose pose{};
        pose.x = m_dummyX[i];
        pose.y = m_dummyY[i];
        pose.z = m_dummyZ[i];
        pose.yaw = m_dummyYaw[i];
        pose.heightScale = 1.0f;
        pose.grounded = true;
        pose.team = m_dummyTeamOf[i] == kTeamRed ? kTeamRed : kTeamBlue;
        pose.animTime = m_dummyAnimTime[i];
        pose.moveBlend = (m_zombies && m_dummyHealth[i] > 0.0f) ? 1.0f : 0.0f;
        pose.walkPhase = m_dummyAnimTime[i] * (m_zombieRunning[i] ? 11.0f : 7.0f);
        pose.shootBlend = 0.0f;
        pose.ragdoll = m_dummyHealth[i] <= 0.0f;
        pose.ragdollTime = pose.ragdoll ? m_dummyDeathTime[i] : 0.0f;
        std::vector<Vertex> verts(kPlayerVertexCapacity);
        UINT count = 0;
        if (m_zombies && !pose.ragdoll && zombieWalkCount > 0) {
            const std::vector<Vertex>& src = m_zombieRunning[i] && zombieRunCount > 0 ? zombieRunMesh : zombieWalkMesh;
            count = m_zombieRunning[i] && zombieRunCount > 0 ? zombieRunCount : zombieWalkCount;
            const float yawSin = std::sin(pose.yaw);
            const float yawCos = std::cos(pose.yaw);
            for (UINT v = 0; v < count; ++v) {
                const float lx = src[v].x;
                const float lz = src[v].z;
                verts[v] = src[v];
                verts[v].x = pose.x + lx * yawCos + lz * yawSin;
                verts[v].y = pose.y + src[v].y;
                verts[v].z = pose.z - lx * yawSin + lz * yawCos;
            }
        } else {
            count = buildPlayerMesh(pose, verts.data(), kPlayerVertexCapacity);
            if (m_zombies) {
                for (UINT v = 0; v < count; ++v) {
                    verts[v].r = verts[v].r * 0.62f + 0.16f;
                    verts[v].g = verts[v].g * 0.58f + 0.34f;
                    verts[v].b = verts[v].b * 0.48f + 0.10f;
                }
            }
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
            m_context->Unmap(m_playerVB.Get(), 0);
        }
        m_context->IASetVertexBuffers(0, 1, m_playerVB.GetAddressOf(), &stride, &offset);
        if (m_wallhack) {
            for (UINT v = 0; v < count; ++v) {
                verts[v].r = 0.18f;
                verts[v].g = 0.92f;
                verts[v].b = 0.22f;
            }
            if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
                m_context->Unmap(m_playerVB.Get(), 0);
            }
            m_context->OMSetDepthStencilState(m_depthOccluded.Get(), 0);
            m_context->Draw(count, 0);
            for (UINT v = 0; v < count; ++v) {
                verts[v].r = 0.95f;
                verts[v].g = 0.16f;
                verts[v].b = 0.14f;
            }
            if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
                m_context->Unmap(m_playerVB.Get(), 0);
            }
            m_context->OMSetDepthStencilState(m_depthRead.Get(), 0);
            m_context->Draw(count, 0);
            m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        } else {
            m_context->Draw(count, 0);
        }
        if (m_dummyHealth[i] <= 0.0f && m_dummyRevivable[i] && dummyIsTeammate(i)) {
            for (UINT v = 0; v < count; ++v) {
                verts[v].r = 0.18f;
                verts[v].g = 0.95f;
                verts[v].b = 0.28f;
            }
            if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
                m_context->Unmap(m_playerVB.Get(), 0);
            }
            m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
            m_context->Draw(count, 0);
            m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
        }
    }
}

void GameWindow::openNetworkView() {
    if (m_netHwnd) {
        ShowWindow(m_netHwnd, SW_SHOW);
        SetForegroundWindow(m_netHwnd);
        syncMenuCursor();
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW netClass{};
        netClass.cbSize = sizeof(netClass);
        netClass.lpfnWndProc = &GameWindow::netProc;
        netClass.hInstance = m_instance;
        netClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        netClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        netClass.lpszClassName = L"Project1NetworkView";
        RegisterClassExW(&netClass);
        registered = true;
    }
    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW, L"Project1NetworkView", L"Network",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 48, game.top + 72, 460, 400,
        m_hwnd, nullptr, m_instance, this);
    if (m_netHwnd) {
        ShowWindow(m_netHwnd, SW_SHOW);
    }
    syncMenuCursor();
}

LRESULT CALLBACK GameWindow::netProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_netHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleNet(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleNet(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        wchar_t idText[16];
        wchar_t portText[16];
        wchar_t hostText[64];
        swprintf_s(idText, L"%d", m_playerId);
        swprintf_s(portText, L"%d", m_netPort);
        MultiByteToWideChar(CP_UTF8, 0, m_netHost, -1, hostText, 64);
        CreateWindowExW(0, L"STATIC", L"Player ID", WS_CHILD | WS_VISIBLE, 16, 16, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", idText, WS_CHILD | WS_VISIBLE, 110, 16, 200, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5001)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Port", WS_CHILD | WS_VISIBLE, 16, 50, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", portText, WS_CHILD | WS_VISIBLE | ES_NUMBER, 110, 48, 200, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5002)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Join", WS_CHILD | WS_VISIBLE, 16, 84, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", hostText, WS_CHILD | WS_VISIBLE, 110, 82, 310, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5003)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Share", WS_CHILD | WS_VISIBLE, 16, 118, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT, 110, 116, 310, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5009)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Host", WS_CHILD | WS_VISIBLE, 16, 156, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5004)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Connect", WS_CHILD | WS_VISIBLE, 104, 156, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5005)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Copy", WS_CHILD | WS_VISIBLE, 192, 156, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5008)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Disconnect", WS_CHILD | WS_VISIBLE, 280, 156, 100, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5006)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Anyone can host. Press Host, then share the address.", WS_CHILD | WS_VISIBLE, 16, 200, 420, 120, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5007)), m_instance, nullptr);
        return 0;
    }
    case WM_COMMAND: {
        wchar_t text[64] = {};
        GetWindowTextW(GetDlgItem(hwnd, 5002), text, 16);
        m_netPort = _wtoi(text);
        if (m_netPort < 1 || m_netPort > 65535) {
            m_netPort = 27015;
        }
        GetWindowTextW(GetDlgItem(hwnd, 5003), text, 64);
        WideCharToMultiByte(CP_UTF8, 0, text, -1, m_netHost, 64, nullptr, nullptr);
        if (LOWORD(wp) == 5004) {
            hostGame();
            if (m_hosting) {
                wchar_t status[256] = {};
                wchar_t share[80] = {};
                localListenText(status, 256);
                MultiByteToWideChar(CP_UTF8, 0, m_shareAddress, -1, share, 80);
                SetWindowTextW(GetDlgItem(hwnd, 5009), share);
                SetWindowTextW(GetDlgItem(hwnd, 5007), status);
            } else {
                SetWindowTextW(GetDlgItem(hwnd, 5007), L"Could not host on that port.");
            }
        } else if (LOWORD(wp) == 5005) {
            joinGame();
            SetWindowTextW(GetDlgItem(hwnd, 5007), m_sockets[0] != INVALID_SOCKET ? L"Connected." : L"Could not connect. Paste the host Share address.");
            if (m_sockets[0] != INVALID_SOCKET) {
                enterMatch();
            }
        } else if (LOWORD(wp) == 5008) {
            copyShareAddress();
            SetWindowTextW(GetDlgItem(hwnd, 5007), m_shareAddress[0] ? L"Share address copied." : L"Host first to get a share address.");
        } else if (LOWORD(wp) == 5006) {
            stopNetwork();
            SetWindowTextW(GetDlgItem(hwnd, 5009), L"");
            SetWindowTextW(GetDlgItem(hwnd, 5007), L"Disconnected");
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        syncMenuCursor();
        return 0;
    case WM_DESTROY:
        m_netHwnd = nullptr;
        syncMenuCursor();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void GameWindow::applyPlayerName(const wchar_t* text) {
    char utf8[64] = {};
    WideCharToMultiByte(CP_UTF8, 0, text ? text : L"", -1, utf8, 64, nullptr, nullptr);
    char clean[24] = {};
    int n = 0;
    for (int i = 0; utf8[i] != '\0' && n < 16; ++i) {
        const char ch = utf8[i];
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
            clean[n++] = ch;
        } else if (ch == ' ' || ch == '_') {
            clean[n++] = '_';
        }
    }
    if (n == 0) {
        strncpy_s(m_playerName, "Player", _TRUNCATE);
    } else {
        strncpy_s(m_playerName, clean, _TRUNCATE);
    }
    sendName();
}

void GameWindow::openNameView() {
    if (m_nameHwnd) {
        ShowWindow(m_nameHwnd, SW_SHOW);
        SetForegroundWindow(m_nameHwnd);
        syncMenuCursor();
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW nameClass{};
        nameClass.cbSize = sizeof(nameClass);
        nameClass.lpfnWndProc = &GameWindow::nameProc;
        nameClass.hInstance = m_instance;
        nameClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        nameClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        nameClass.lpszClassName = L"Project1NameView";
        RegisterClassExW(&nameClass);
        registered = true;
    }
    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW, L"Project1NameView", L"Player Name",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 56, game.top + 80, 430, 170,
        m_hwnd, nullptr, m_instance, this);
    if (m_nameHwnd) {
        ShowWindow(m_nameHwnd, SW_SHOW);
    }
    syncMenuCursor();
}

LRESULT CALLBACK GameWindow::nameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_nameHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleName(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleName(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        wchar_t nameText[24] = {};
        MultiByteToWideChar(CP_UTF8, 0, m_playerName, -1, nameText, 24);
        CreateWindowExW(0, L"STATIC", L"Name", WS_CHILD | WS_VISIBLE, 16, 18, 60, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nameText, WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 80, 16, 310, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(6001)), m_instance, nullptr);
        SendMessageW(GetDlgItem(hwnd, 6001), EM_SETLIMITTEXT, 16, 0);
        CreateWindowExW(0, L"BUTTON", L"Apply", WS_CHILD | WS_VISIBLE, 80, 56, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(6002)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Letters, numbers, and spaces. Save Settings to keep it.", WS_CHILD | WS_VISIBLE, 16, 96, 390, 20, hwnd, nullptr, m_instance, nullptr);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == 6002) {
            wchar_t text[24] = {};
            GetWindowTextW(GetDlgItem(hwnd, 6001), text, 24);
            applyPlayerName(text);
            wchar_t shown[24] = {};
            MultiByteToWideChar(CP_UTF8, 0, m_playerName, -1, shown, 24);
            SetWindowTextW(GetDlgItem(hwnd, 6001), shown);
        }
        return 0;
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        syncMenuCursor();
        return 0;
    case WM_DESTROY:
        m_nameHwnd = nullptr;
        syncMenuCursor();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int GameWindow::magSizeFor(int weapon) const {
    const WeaponDef& def = weaponDef(weapon);
    if (def.sniper) {
        return 5;
    }
    if (def.pistol) {
        return 12;
    }
    if (weapon == 9 || weapon == 10 || weapon == 11) {
        return 8;
    }
    return 30;
}

void GameWindow::refillMagazines() {
    for (int i = 0; i < kWeaponCount; ++i) {
        m_mag[i] = magSizeFor(i);
    }
}

void GameWindow::startReload() {
    if (m_reloadLeft > 0.0f || m_health <= 0.0f || m_hotbarId[m_hotbar] != 1) {
        return;
    }
    const int magSize = magSizeFor(m_weaponIndex);
    if (m_mag[m_weaponIndex] >= magSize) {
        return;
    }
    const bool sniper = weaponDef(m_weaponIndex).sniper;
    m_reloadLeft = sniper ? kSniperReloadTime : kRifleReloadTime;
    stopAutoFire();
    playSoundFile(sniper ? L"sniper_reload.mp3" : L"ar_reload.mp3", L"reload", false, 1, m_playerX, m_playerY, m_playerZ, false);
}

void GameWindow::updateReload(float dt) {
    if (m_reloadLeft <= 0.0f) {
        return;
    }
    m_reloadLeft -= dt;
    if (m_reloadLeft <= 0.0f) {
        m_reloadLeft = 0.0f;
        m_mag[m_weaponIndex] = magSizeFor(m_weaponIndex);
    }
}

void GameWindow::noteCombat() {
    m_quietTime = 0.0f;
    if (m_birdsLive) {
        stopSound(L"birds");
        m_birdsLive = false;
        m_birdsGain = 0.0f;
    }
}

void GameWindow::updateBirds(float dt) {
    m_quietTime += dt;
    if (m_quietTime < kQuietBirdsDelay) {
        return;
    }
    if (!m_birdsLive) {
        playSoundFile(L"birds_onnoshots.mp3", L"birds", true, 0, m_playerX, m_playerY, m_playerZ, true, 0.01f);
        m_birdsLive = true;
        m_birdsGain = 0.0f;
    }
    m_birdsGain += dt * (kBirdsGain / kBirdsFadeTime);
    if (m_birdsGain > kBirdsGain) {
        m_birdsGain = kBirdsGain;
    }
    setSoundVolume(L"birds", 0, m_playerX, m_playerY, m_playerZ, true, m_birdsGain);
}

bool GameWindow::dummyIsTeammate(int dummy) const {
    if (m_zombies) {
        return false;
    }
    return dummy >= 0 && dummy < kDummyMax && m_dummyLive[dummy] && m_dummyTeamOf[dummy] == m_team;
}

void GameWindow::hurtDummy(int dummy, float amount, int weapon) {
    if (dummy < 0 || dummy >= kDummyMax || !m_dummyLive[dummy] || m_dummyHealth[dummy] <= 0.0f) {
        return;
    }
    const float before = m_dummyHealth[dummy];
    m_dummyHealth[dummy] -= amount;
    if (m_dummyHealth[dummy] < 0.0f) {
        m_dummyHealth[dummy] = 0.0f;
    }
    if (before > 0.0f && m_dummyHealth[dummy] <= 0.0f) {
        const bool teammate = dummyIsTeammate(dummy);
        m_dummyDeathTime[dummy] = 0.0f;
        ++m_kills;
        noteKillstreak();
        if (!teammate) {
            awardTeamKill();
        }
        noteKill(kDummyIdBase + dummy, weapon);
    }
}

void GameWindow::applyDummyHit(int dummy, int part, float hitX, float hitY, float hitZ, bool headshotKill) {
    if (dummyIsTeammate(dummy)) {
        return;
    }
    float damage = part == 1 ? (headshotKill ? 100.0f : 80.0f) : 28.0f;
    if (weaponDef(m_weaponIndex).automatic) {
        const float body = weaponDef(m_weaponIndex).damage;
        damage = part == 1 ? body + 17.0f : body;
    }
    if (m_weaponPapLevel[m_weaponIndex] > 0) {
        damage *= 1.0f + 0.75f * static_cast<float>(m_weaponPapLevel[m_weaponIndex]);
    }
    hurtDummy(dummy, damage, m_weaponIndex);
    if (m_zombies) {
        m_zombiePoints += kZombieHitPoints;
    }
    spawnBlood(hitX, hitY, hitZ);
    playSoundFile(L"minecraft_hit_soundmp3converter_WmKv8sp.mp3", L"hit", false, 1, m_playerX, m_playerY, m_playerZ, true);
    m_hitMarker = 0.18f;
}

int GameWindow::spawnDummyAtAim() {
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 12.0f;
    float hitY = oy + dy * 12.0f;
    float hitZ = oz + dz * 12.0f;
    bool hit = false;
    for (float t = 0.4f; t <= 48.0f; t += 0.18f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        float ground = 0.0f;
        const bool groundHit = standAt(x, z, y + 1.0f, ground);
        if ((groundHit && y <= ground + 0.12f) || sceneryBlocksShot(x, y, z)) {
            hitX = x;
            hitY = groundHit ? ground : y;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        float ground = 0.0f;
        if (standAt(hitX, hitZ, m_playerY + 2.0f, ground)) {
            hitY = ground;
        }
    }
    int slot = -1;
    for (int i = 0; i < kDummyMax; ++i) {
        if (!m_dummyLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = 0;
    }
    m_dummyLive[slot] = true;
    m_dummyX[slot] = hitX;
    m_dummyY[slot] = hitY;
    m_dummyZ[slot] = hitZ;
    m_dummyYaw[slot] = m_yaw + 3.14159265f;
    m_dummyHealth[slot] = 100.0f;
    m_dummyTeamOf[slot] = m_dummyTeam == kTeamRed ? kTeamRed : kTeamBlue;
    m_dummyGasTime[slot] = 0.0f;
    m_dummyDeathTime[slot] = 0.0f;
    m_dummyRevivable[slot] = false;
    return slot;
}

float GameWindow::zombieHealthForRound(int round) const {
    float health = 100.0f;
    for (int i = 1; i < round; ++i) {
        health *= 1.28f;
    }
    return health;
}

bool GameWindow::zombieBlocked(float x, float z, float feetY) const {
    const float edge = kTerrainHalf - 0.7f;
    if (x < -edge || x > edge || z < -edge || z > edge) {
        return true;
    }
    float nextHeight = 0.0f;
    const bool nextHit = standAt(x, z, feetY, nextHeight);
    if (nextHit && nextHeight > feetY + 0.95f) {
        return true;
    }
    return blockBlocksMove(x, feetY, z) || sceneryBlocksMove(x, feetY, z) || papBlocksMove(x, z);
}

bool GameWindow::playerSeesPoint(float x, float y, float z) const {
    float eyeX = 0.0f, eyeY = 0.0f, eyeZ = 0.0f, fwdX = 0.0f, fwdY = 0.0f, fwdZ = 0.0f, rightX = 0.0f, rightZ = 0.0f, fov = kFovY;
    viewPose(eyeX, eyeY, eyeZ, fwdX, fwdY, fwdZ, rightX, rightZ, fov);
    const float dx = x - eyeX;
    const float dy = y - eyeY;
    const float dz = z - eyeZ;
    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (dist < 0.001f) {
        return true;
    }
    const float look = (dx * fwdX + dy * fwdY + dz * fwdZ) / dist;
    if (look < 0.42f) {
        return false;
    }
    const float steps = dist / 1.15f;
    const int count = steps < 1.0f ? 1 : static_cast<int>(steps);
    for (int i = 1; i < count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(count);
        if (sceneryBlocksShot(eyeX + dx * t, eyeY + dy * t, eyeZ + dz * t)) {
            return false;
        }
    }
    return true;
}

bool GameWindow::spawnZombieOutsideLos() {
    int slot = -1;
    for (int i = 0; i < kDummyMax; ++i) {
        if (!m_dummyLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return false;
    }
    const bool forceSpawn = m_zombieRoundTime >= kZombieSpawnWindow;
    for (int attempt = 0; attempt < 18; ++attempt) {
        unsigned roll = 0;
        rand_s(&roll);
        const float angle = (static_cast<float>(roll % 6283u) / 1000.0f);
        rand_s(&roll);
        const float dist = 12.0f + static_cast<float>(roll % 1800u) / 100.0f;
        const float x = m_playerX + std::cos(angle) * dist;
        const float z = m_playerZ + std::sin(angle) * dist;
        float ground = 0.0f;
        if (!standAt(x, z, m_playerY + 2.0f, ground) || zombieBlocked(x, z, ground)) {
            continue;
        }
        if (!forceSpawn && playerSeesPoint(x, ground + 0.9f, z) && attempt < 14) {
            continue;
        }
        m_dummyLive[slot] = true;
        m_dummyX[slot] = x;
        m_dummyY[slot] = ground;
        m_dummyZ[slot] = z;
        m_dummyYaw[slot] = std::atan2(m_playerX - x, m_playerZ - z);
        m_dummyHealth[slot] = zombieHealthForRound(m_zombieRound);
        m_dummyTeamOf[slot] = kTeamRed;
        m_dummyGasTime[slot] = 0.0f;
        m_dummyDeathTime[slot] = 0.0f;
        m_dummyRevivable[slot] = false;
        m_dummyAnimTime[slot] = 0.0f;
        m_zombieAttackWait[slot] = 0.0f;
        m_zombieStuck[slot] = 0.0f;
        m_zombieRepath[slot] = 0.0f;
        m_zombieVoiceWait[slot] = 1.2f + static_cast<float>(slot) * 0.18f;
        m_zombieSprint[slot] = false;
        m_zombieRunning[slot] = false;
        m_zombiePathX[slot] = x;
        m_zombiePathZ[slot] = z;
        return true;
    }
    return false;
}

void GameWindow::rebuildZombieWalk(float feetY) {
    constexpr int kGrid = 80;
    constexpr float kCell = kTerrainSize / static_cast<float>(kGrid);
    for (int cz = 0; cz < kGrid; ++cz) {
        for (int cx = 0; cx < kGrid; ++cx) {
            const float x = -kTerrainHalf + (static_cast<float>(cx) + 0.5f) * kCell;
            const float z = -kTerrainHalf + (static_cast<float>(cz) + 0.5f) * kCell;
            float ground = 0.0f;
            const bool ok = standAt(x, z, feetY + 1.4f, ground) && !zombieBlocked(x, z, ground);
            m_zombieWalk[cz * kGrid + cx] = ok ? 1 : 0;
        }
    }
}

bool GameWindow::zombiePathStep(float fromX, float fromZ, float feetY, float goalX, float goalZ, float& nextX, float& nextZ) const {
    constexpr int kGrid = 80;
    constexpr float kCell = kTerrainSize / static_cast<float>(kGrid);
    auto cellOf = [&](float v) {
        int cell = static_cast<int>((v + kTerrainHalf) / kCell);
        if (cell < 0) {
            cell = 0;
        }
        if (cell >= kGrid) {
            cell = kGrid - 1;
        }
        return cell;
    };
    auto worldOf = [&](int cell) {
        return -kTerrainHalf + (static_cast<float>(cell) + 0.5f) * kCell;
    };
    auto walkable = [&](int cx, int cz) {
        return m_zombieWalk[cz * kGrid + cx] != 0;
    };
    (void)feetY;

    const int startX = cellOf(fromX);
    const int startZ = cellOf(fromZ);
    int goalCX = cellOf(goalX);
    int goalCZ = cellOf(goalZ);
    if (!walkable(goalCX, goalCZ)) {
        int best = 9999;
        for (int dz = -3; dz <= 3; ++dz) {
            for (int dx = -3; dx <= 3; ++dx) {
                const int cx = goalCX + dx;
                const int cz = goalCZ + dz;
                if (cx < 0 || cz < 0 || cx >= kGrid || cz >= kGrid || !walkable(cx, cz)) {
                    continue;
                }
                const int score = dx * dx + dz * dz;
                if (score < best) {
                    best = score;
                    goalCX = cx;
                    goalCZ = cz;
                }
            }
        }
        if (best == 9999) {
            return false;
        }
    }

    int parentX[kGrid * kGrid];
    int parentZ[kGrid * kGrid];
    unsigned char seen[kGrid * kGrid]{};
    int queue[kGrid * kGrid];
    int head = 0;
    int tail = 0;
    const int start = startZ * kGrid + startX;
    seen[start] = 1;
    parentX[start] = startX;
    parentZ[start] = startZ;
    queue[tail++] = start;
    const int goal = goalCZ * kGrid + goalCX;
    bool found = start == goal;
    const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    while (head < tail && !found) {
        const int cur = queue[head++];
        const int cx = cur % kGrid;
        const int cz = cur / kGrid;
        for (const auto& dir : dirs) {
            const int nx = cx + dir[0];
            const int nz = cz + dir[1];
            if (nx < 0 || nz < 0 || nx >= kGrid || nz >= kGrid) {
                continue;
            }
            const int id = nz * kGrid + nx;
            if (seen[id] || !walkable(nx, nz)) {
                continue;
            }
            if (dir[0] != 0 && dir[1] != 0 && (!walkable(cx + dir[0], cz) || !walkable(cx, cz + dir[1]))) {
                continue;
            }
            seen[id] = 1;
            parentX[id] = cx;
            parentZ[id] = cz;
            queue[tail++] = id;
            if (id == goal) {
                found = true;
                break;
            }
        }
    }
    if (!found) {
        return false;
    }
    int cx = goalCX;
    int cz = goalCZ;
    int prevX = cx;
    int prevZ = cz;
    while (!(cx == startX && cz == startZ)) {
        prevX = cx;
        prevZ = cz;
        const int id = cz * kGrid + cx;
        cx = parentX[id];
        cz = parentZ[id];
    }
    if (prevX == startX && prevZ == startZ) {
        nextX = goalX;
        nextZ = goalZ;
        return true;
    }
    nextX = worldOf(prevX);
    nextZ = worldOf(prevZ);
    return true;
}

float GameWindow::zombieMoveSpeed(int index) const {
    const bool run = m_zombieSprint[index] || m_zombieRound >= kZombieRunRound;
    if (!run) {
        return kZombieWalkSpeed;
    }
    float runSpeed = 2.35f + static_cast<float>(m_zombieRound - kZombieRunRound) * 0.08f;
    if (m_zombieSprint[index]) {
        runSpeed = kZombieRunSpeed;
    }
    if (runSpeed > kZombieRunSpeed) {
        runSpeed = kZombieRunSpeed;
    }
    return runSpeed;
}

bool GameWindow::papBlocksMove(float x, float z) const {
    if (!m_zombies) {
        return false;
    }
    return std::fabs(x - kPapX) < 0.72f && std::fabs(z - kPapZ) < 0.58f;
}

void GameWindow::tryPackWeapon() {
    if (!m_zombies || m_dead || m_hotbarId[m_hotbar] != 1) {
        return;
    }
    const float dx = m_playerX - kPapX;
    const float dz = m_playerZ - kPapZ;
    if (dx * dx + dz * dz > kPapRange * kPapRange) {
        return;
    }
    if (m_papUses >= kPapMaxUses || m_zombiePoints < kPapCost) {
        return;
    }
    m_zombiePoints -= kPapCost;
    ++m_papUses;
    ++m_weaponPapLevel[m_weaponIndex];
    m_weaponPacked[m_weaponIndex] = true;
    m_mag[m_weaponIndex] = magSizeFor(m_weaponIndex);
}

void GameWindow::startZombieRound() {
    for (int i = 0; i < kDummyMax; ++i) {
        m_dummyLive[i] = false;
        m_dummyHealth[i] = 0.0f;
        m_dummyDeathTime[i] = 0.0f;
        m_dummyRevivable[i] = false;
        m_zombieAttackWait[i] = 0.0f;
        m_zombieStuck[i] = 0.0f;
        m_zombieRepath[i] = 0.0f;
        m_zombieVoiceWait[i] = 0.0f;
        m_zombieSprint[i] = false;
        m_zombieRunning[i] = false;
    }
    m_zombieSpawned = 0;
    m_zombieRoundTime = 0.0f;
    m_zombieLastRoll = false;
    m_zombieBannerPending = true;
    m_zombieWalkAge = 1.0f;
    m_zombieScreechWait = 0.0f;
    m_zombieRunAnnounced = false;
}

void GameWindow::playRunnerScreech(int index) {
    if (index < 0 || index >= kDummyMax) {
        return;
    }
    playSoundFile(L"u_klymi2aebc-zombie-screech-sound-effect-312865-446996.mp3", L"zscreech", false, 0, m_dummyX[index], m_dummyY[index], m_dummyZ[index], true, 1.0f);
    m_zombieScreechWait = 3.4f;
}

void GameWindow::updateZombies(float dt) {
    if (!m_zombies || m_dead || matchFrozen()) {
        return;
    }
    m_zombieRoundTime += dt;
    if (m_zombieBannerPending) {
        m_zombieBannerPending = false;
        m_zombieBanner = 2.4f;
        if (m_zombieStartSound) {
            m_zombieStartSound = false;
            playSoundFile(L"alex_jauk-mutated-zombie-sound-211722.mp3", L"zstart", false, 0, m_playerX, m_playerY, m_playerZ, true, 1.0f);
        }
    }
    if (m_zombieBanner > 0.0f) {
        m_zombieBanner -= dt;
        if (m_zombieBanner < 0.0f) {
            m_zombieBanner = 0.0f;
        }
    }
    if (m_zombieScreechWait > 0.0f) {
        m_zombieScreechWait -= dt;
        if (m_zombieScreechWait < 0.0f) {
            m_zombieScreechWait = 0.0f;
        }
    }
    m_zombieWalkAge += dt;
    if (m_zombieWalkAge >= 0.22f) {
        rebuildZombieWalk(m_playerY);
        m_zombieWalkAge = 0.0f;
    }
    const float spawnEvery = kZombieSpawnWindow / static_cast<float>(kZombieSpawnCount);
    while (m_zombieSpawned < kZombieSpawnCount && m_zombieRoundTime >= spawnEvery * static_cast<float>(m_zombieSpawned)) {
        if (!spawnZombieOutsideLos()) {
            break;
        }
        ++m_zombieSpawned;
    }
    if (m_zombieRoundTime >= kZombieSpawnWindow && m_zombieSpawned < kZombieSpawnCount) {
        if (spawnZombieOutsideLos()) {
            ++m_zombieSpawned;
        }
    }

    int alive = 0;
    for (int i = 0; i < kDummyMax; ++i) {
        if (!m_dummyLive[i] || m_dummyHealth[i] <= 0.0f) {
            continue;
        }
        ++alive;
        if (m_zombieAttackWait[i] > 0.0f) {
            m_zombieAttackWait[i] -= dt;
            if (m_zombieAttackWait[i] < 0.0f) {
                m_zombieAttackWait[i] = 0.0f;
            }
        }
        const float dx = m_playerX - m_dummyX[i];
        const float dz = m_playerZ - m_dummyZ[i];
        const float dist = std::sqrt(dx * dx + dz * dz);
        m_dummyYaw[i] = std::atan2(dx, dz);
        m_zombieVoiceWait[i] -= dt;
        if (m_zombieVoiceWait[i] <= 0.0f) {
            m_zombieVoiceWait[i] = 5.2f;
            unsigned roll = 0;
            rand_s(&roll);
            if ((roll % 100u) < 3u) {
                if (dist <= 12.0f) {
                    playSoundFile(L"vilches86-zombie-15965.mp3", L"znear", false, 0, m_dummyX[i], m_dummyY[i], m_dummyZ[i], true, 0.95f);
                } else {
                    playSoundFile(L"alex_jauk-zombie-screaming-207590.mp3", L"zfar", false, 0, m_dummyX[i], m_dummyY[i], m_dummyZ[i], true, 0.90f);
                }
            }
        }
        const float speed = zombieMoveSpeed(i);
        const bool wasRunning = m_zombieRunning[i];
        m_zombieRunning[i] = speed > kZombieWalkSpeed + 0.05f;
        if (m_zombieRunning[i] && (!wasRunning || !m_zombieRunAnnounced) && m_zombieScreechWait <= 0.0f) {
            playRunnerScreech(i);
            m_zombieRunAnnounced = true;
        } else if (m_zombieRunning[i] && m_zombieScreechWait <= 0.0f) {
            unsigned screechRoll = 0;
            rand_s(&screechRoll);
            m_zombieScreechWait = 2.8f;
            if ((screechRoll % 100u) < 22u) {
                playRunnerScreech(i);
            }
        }
        if (dist > 0.001f && dist > kZombieReach * 0.72f) {
            const float step = speed * dt;
            float goalX = m_playerX;
            float goalZ = m_playerZ;
            m_zombieRepath[i] -= dt;
            if (m_zombieRepath[i] <= 0.0f) {
                float pathX = goalX;
                float pathZ = goalZ;
                if (zombiePathStep(m_dummyX[i], m_dummyZ[i], m_dummyY[i], goalX, goalZ, pathX, pathZ)) {
                    m_zombiePathX[i] = pathX;
                    m_zombiePathZ[i] = pathZ;
                } else {
                    m_zombiePathX[i] = goalX;
                    m_zombiePathZ[i] = goalZ;
                }
                m_zombieRepath[i] = 0.38f;
            }
            goalX = m_zombiePathX[i];
            goalZ = m_zombiePathZ[i];
            const float pdx = goalX - m_dummyX[i];
            const float pdz = goalZ - m_dummyZ[i];
            const float pdist = std::sqrt(pdx * pdx + pdz * pdz);
            const float dirX = pdist > 0.001f ? pdx / pdist : dx / dist;
            const float dirZ = pdist > 0.001f ? pdz / pdist : dz / dist;
            bool moved = false;
            const float tries[] = {0.0f, 0.55f, -0.55f, 1.10f, -1.10f, 1.70f, -1.70f, 2.40f, -2.40f, 3.14f};
            for (float turn : tries) {
                const float cs = std::cos(turn);
                const float sn = std::sin(turn);
                const float mx = dirX * cs - dirZ * sn;
                const float mz = dirX * sn + dirZ * cs;
                const float nextX = m_dummyX[i] + mx * step;
                const float nextZ = m_dummyZ[i] + mz * step;
                if (!zombieBlocked(nextX, nextZ, m_dummyY[i])) {
                    m_dummyX[i] = nextX;
                    m_dummyZ[i] = nextZ;
                    moved = true;
                    break;
                }
            }
            if (moved) {
                m_zombieStuck[i] = 0.0f;
            } else {
                m_zombieStuck[i] += dt;
                if (m_zombieStuck[i] > 0.45f) {
                    const float side = (i & 1) ? 1.0f : -1.0f;
                    const float nextX = m_dummyX[i] - dirZ * side * step * 1.4f;
                    const float nextZ = m_dummyZ[i] + dirX * side * step * 1.4f;
                    if (!zombieBlocked(nextX, nextZ, m_dummyY[i])) {
                        m_dummyX[i] = nextX;
                        m_dummyZ[i] = nextZ;
                    }
                }
            }
        }
        float ground = m_dummyY[i];
        if (standAt(m_dummyX[i], m_dummyZ[i], m_dummyY[i] + 1.2f, ground)) {
            m_dummyY[i] = ground;
        }
        const float adx = m_playerX - m_dummyX[i];
        const float adz = m_playerZ - m_dummyZ[i];
        const float reach = std::sqrt(adx * adx + adz * adz);
        if (reach <= kZombieReach && m_zombieAttackWait[i] <= 0.0f && !m_dead) {
            hurtPlayer(kZombieAttackDamage);
            m_zombieSlow = 1.8f;
            m_zombieAttackWait[i] = kZombieAttackCooldown;
        }
    }

    if (m_zombieSpawned >= kZombieSpawnCount && alive == 1 && !m_zombieLastRoll) {
        m_zombieLastRoll = true;
        unsigned roll = 0;
        rand_s(&roll);
        if ((roll % 100u) < 30u) {
            for (int i = 0; i < kDummyMax; ++i) {
                if (m_dummyLive[i] && m_dummyHealth[i] > 0.0f) {
                    m_zombieSprint[i] = true;
                    m_zombieRunning[i] = true;
                    playRunnerScreech(i);
                    break;
                }
            }
        }
    }
    if (m_zombieSpawned >= kZombieSpawnCount && alive == 0) {
        if (m_zombieRound >= kZombieRoundMax) {
            finishMatch();
        } else {
            ++m_zombieRound;
            startZombieRound();
        }
    }
}

void GameWindow::spawnDownedTeammate() {
    const int slot = spawnDummyAtAim();
    if (slot < 0) {
        return;
    }
    m_dummyTeamOf[slot] = m_team;
    m_dummyHealth[slot] = 0.0f;
    m_dummyDeathTime[slot] = 0.0f;
    m_dummyRevivable[slot] = true;
}

void GameWindow::syncDevMenu() {
    HMENU dev = GetSubMenu(GetMenu(m_hwnd), 1);
    if (!dev) {
        return;
    }
    CheckMenuItem(dev, kDevThirdPersonCommand, m_firstPerson ? MF_UNCHECKED : MF_CHECKED);
    CheckMenuItem(dev, kDevTeamBlueCommand, m_dummyTeam == kTeamBlue ? MF_CHECKED : MF_UNCHECKED);
    CheckMenuItem(dev, kDevTeamRedCommand, m_dummyTeam == kTeamRed ? MF_CHECKED : MF_UNCHECKED);
    EnableMenuItem(dev, kDevUnlockCommand, m_devUnlocked ? MF_GRAYED : MF_ENABLED);
    refreshDevTeamButton();
}

bool GameWindow::requireDev(UINT command) {
    if (m_devUnlocked) {
        return true;
    }
    m_devPending = command;
    openDevPass();
    return false;
}

void GameWindow::runDevCommand(UINT command) {
    if (command == kDevUnlockCommand) {
        m_devUnlocked = true;
        syncDevMenu();
        return;
    }
    if (command == kDevMortarCommand) {
        grantMortar();
        return;
    }
    if (command == kDevGasCommand) {
        grantGas();
        return;
    }
    if (command == kDevFireCommand) {
        grantFire();
        return;
    }
    if (command == kDevThirdPersonCommand) {
        m_firstPerson = !m_firstPerson;
        syncDevMenu();
        return;
    }
    if (command == kDevSpawnCommand) {
        spawnDummyAtAim();
        return;
    }
    if (command == kDevDownedCommand) {
        spawnDownedTeammate();
        return;
    }
    if (command == kDevWinCommand) {
        finishMatch();
        return;
    }
    if (command == kDevRestartCommand) {
        restartMatch();
        return;
    }
    if (command == kDevSwitchTeamCommand) {
        setLocalTeam(m_team == kTeamRed ? kTeamBlue : kTeamRed);
        return;
    }
    if (command == kDevWeatherClearCommand || command == kDevWeatherFogCommand || command == kDevWeatherRainCommand) {
        int weather = kWeatherClear;
        if (command == kDevWeatherFogCommand) {
            weather = kWeatherFog;
        } else if (command == kDevWeatherRainCommand) {
            weather = kWeatherRain;
        }
        if (m_zombies && weather == kWeatherClear) {
            weather = kWeatherFog;
        }
        if (m_hosting || m_sockets[0] == INVALID_SOCKET) {
            applyWeather(weather);
        } else {
            char line[32];
            sprintf_s(line, "R %d\n", weather);
            sendNetLine(line);
        }
        return;
    }
    if (command == kDevTeamBlueCommand) {
        m_dummyTeam = kTeamBlue;
        syncDevMenu();
        return;
    }
    if (command == kDevTeamRedCommand) {
        m_dummyTeam = kTeamRed;
        syncDevMenu();
        return;
    }
    if (command == kDevWallhackCommand) {
        m_wallhack = !m_wallhack;
        if (m_devMenuHwnd) {
            SetWindowTextW(GetDlgItem(m_devMenuHwnd, kDevWallhackCommand), m_wallhack ? L"Wallhack On" : L"Wallhack Off");
        }
        return;
    }
    if (command == kDevKickCommand) {
        if (!m_devMenuHwnd) {
            return;
        }
        HWND list = GetDlgItem(m_devMenuHwnd, kDevPlayerListId);
        const int sel = static_cast<int>(SendMessageW(list, LB_GETCURSEL, 0, 0));
        if (sel < 0) {
            return;
        }
        const int id = static_cast<int>(SendMessageW(list, LB_GETITEMDATA, static_cast<WPARAM>(sel), 0));
        wchar_t reasonWide[96] = {};
        GetWindowTextW(GetDlgItem(m_devMenuHwnd, kDevReasonEditId), reasonWide, 96);
        char reason[96] = {};
        WideCharToMultiByte(CP_UTF8, 0, reasonWide, -1, reason, 96, nullptr, nullptr);
        for (int i = 0; reason[i] != '\0'; ++i) {
            if (reason[i] == '\n' || reason[i] == '\r') {
                reason[i] = ' ';
            }
        }
        if (reason[0] == '\0') {
            strncpy_s(reason, "none", _TRUNCATE);
        }
        applyKick(id, reason);
        refreshDevPlayers();
    }
}

void GameWindow::refreshDevPlayers() {
    if (!m_devMenuHwnd) {
        return;
    }
    HWND list = GetDlgItem(m_devMenuHwnd, kDevPlayerListId);
    if (!list) {
        return;
    }
    const int sel = static_cast<int>(SendMessageW(list, LB_GETCURSEL, 0, 0));
    const int selId = sel >= 0 ? static_cast<int>(SendMessageW(list, LB_GETITEMDATA, static_cast<WPARAM>(sel), 0)) : 0;
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    int restore = -1;
    for (int i = 0; i < kMaxRemotes; ++i) {
        if (!m_remoteLive[i] || m_remoteId[i] == 0 || m_remoteId[i] == m_playerId) {
            continue;
        }
        wchar_t name[32] = {};
        MultiByteToWideChar(CP_UTF8, 0, m_remoteName[i][0] ? m_remoteName[i] : "PLAYER", -1, name, 32);
        wchar_t row[64];
        swprintf_s(row, L"%s  %d", name, m_remoteKills[i]);
        const int index = static_cast<int>(SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row)));
        SendMessageW(list, LB_SETITEMDATA, static_cast<WPARAM>(index), static_cast<LPARAM>(m_remoteId[i]));
        if (m_remoteId[i] == selId) {
            restore = index;
        }
    }
    if (restore >= 0) {
        SendMessageW(list, LB_SETCURSEL, static_cast<WPARAM>(restore), 0);
    }
}

void GameWindow::applyKick(int id, const char* reason) {
    if (id == 0 || id == m_playerId) {
        return;
    }
    if (m_hosting) {
        kickPlayer(id, reason);
        return;
    }
    char line[128];
    sprintf_s(line, "X %d %s\n", id, reason && reason[0] ? reason : "none");
    sendNetLine(line);
}

void GameWindow::kickPlayer(int id, const char* reason) {
    if (!m_hosting || id == 0 || id == m_playerId) {
        return;
    }
    char kickLine[128];
    sprintf_s(kickLine, "X %d %s\n", id, reason && reason[0] ? reason : "none");
    for (int i = 0; i < kMaxPeers; ++i) {
        if (m_sockets[i] != INVALID_SOCKET && m_peerId[i] == id) {
            send(m_sockets[i], kickLine, static_cast<int>(strlen(kickLine)), 0);
            closesocket(m_sockets[i]);
            m_sockets[i] = INVALID_SOCKET;
            m_peerId[i] = 0;
            m_netLen[i] = 0;
        }
    }
    const int remote = remoteSlot(id);
    if (remote >= 0) {
        m_remoteLive[remote] = false;
        m_remotePose[remote] = false;
        m_remoteTeam[remote] = -1;
        m_remoteKills[remote] = 0;
    }
    char leave[32];
    sprintf_s(leave, "L %d\n", id);
    for (int i = 0; i < kMaxPeers; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            send(m_sockets[i], leave, static_cast<int>(strlen(leave)), 0);
        }
    }
}

void GameWindow::openDevPass() {
    if (m_devPassHwnd) {
        ShowWindow(m_devPassHwnd, SW_SHOW);
        if (m_updateLocked || m_updateChecking) {
            SetWindowPos(m_devPassHwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
        SetForegroundWindow(m_devPassHwnd);
        syncMenuCursor();
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW passClass{};
        passClass.cbSize = sizeof(passClass);
        passClass.lpfnWndProc = &GameWindow::devPassProc;
        passClass.hInstance = m_instance;
        passClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        passClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        passClass.lpszClassName = L"Project1DevPassView";
        RegisterClassExW(&passClass);
        registered = true;
    }
    RECT game{};
    GetWindowRect(m_hwnd, &game);
    const DWORD passEx = WS_EX_APPWINDOW | ((m_updateLocked || m_updateChecking) ? WS_EX_TOPMOST : 0);
    CreateWindowExW(
        passEx, L"Project1DevPassView", L"Dev",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 64, game.top + 88, 360, 160,
        m_hwnd, nullptr, m_instance, this);
    if (m_devPassHwnd) {
        ShowWindow(m_devPassHwnd, SW_SHOW);
        if (m_updateLocked || m_updateChecking) {
            SetWindowPos(m_devPassHwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
        SetForegroundWindow(m_devPassHwnd);
    }
    syncMenuCursor();
}

LRESULT CALLBACK GameWindow::devPassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_devPassHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleDevPass(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleDevPass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        CreateWindowExW(0, L"STATIC", L"Password", WS_CHILD | WS_VISIBLE, 16, 18, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, 100, 16, 220, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(7001)), m_instance, nullptr);
        SendMessageW(GetDlgItem(hwnd, 7001), EM_SETLIMITTEXT, 24, 0);
        CreateWindowExW(0, L"BUTTON", L"Unlock", WS_CHILD | WS_VISIBLE, 100, 56, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(7002)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 16, 96, 310, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(7003)), m_instance, nullptr);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == 7002) {
            wchar_t text[32] = {};
            GetWindowTextW(GetDlgItem(hwnd, 7001), text, 32);
            if (hashDevPass(text) == kDevPassHash) {
                m_devUnlocked = true;
                m_updateBypass = true;
                m_updateLocked = false;
                if (m_updateHwnd) {
                    ShowWindow(m_updateHwnd, SW_HIDE);
                }
                SetWindowTextW(GetDlgItem(hwnd, 7001), L"");
                ShowWindow(hwnd, SW_HIDE);
                syncDevMenu();
                const UINT pending = m_devPending;
                m_devPending = 0;
                if (pending == kDevMenuCommand || pending == kDevUnlockCommand || pending == 0) {
                    openDevMenu();
                } else if (pending != 0) {
                    runDevCommand(pending);
                }
                syncMenuCursor();
            } else {
                SetWindowTextW(GetDlgItem(hwnd, 7003), L"Wrong password.");
                SetWindowTextW(GetDlgItem(hwnd, 7001), L"");
            }
        }
        return 0;
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        m_devPending = 0;
        syncMenuCursor();
        return 0;
    case WM_DESTROY:
        m_devPassHwnd = nullptr;
        syncMenuCursor();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool GameWindow::createUiText() {
    releaseUiText();
    if (!m_swap || !m_device) {
        return false;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HRESULT hr = S_OK;
    if (!m_d2dFactory) {
        hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr, reinterpret_cast<void**>(m_d2dFactory.GetAddressOf()));
        if (FAILED(hr)) {
            return false;
        }
    }
    if (!m_d2dDevice) {
        Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
        hr = m_device.As(&dxgiDevice);
        if (FAILED(hr)) {
            return false;
        }
        hr = m_d2dFactory->CreateDevice(dxgiDevice.Get(), &m_d2dDevice);
        if (FAILED(hr)) {
            return false;
        }
    }
    if (!m_d2dTarget) {
        hr = m_d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_d2dTarget);
        if (FAILED(hr)) {
            return false;
        }
    }
    if (!m_writeFactory) {
        hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(m_writeFactory.GetAddressOf()));
        if (FAILED(hr)) {
            return false;
        }
    }
    if (!m_titleFormat) {
        hr = m_writeFactory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 56.0f, L"en-us", &m_titleFormat);
        if (FAILED(hr)) {
            return false;
        }
        m_titleFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_titleFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (!m_menuFormat) {
        hr = m_writeFactory->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 26.0f, L"en-us", &m_menuFormat);
        if (FAILED(hr)) {
            return false;
        }
        m_menuFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_menuFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    if (!m_uiBrush) {
        hr = m_d2dTarget->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f), &m_uiBrush);
        if (FAILED(hr)) {
            return false;
        }
    }
    return true;
}

void GameWindow::releaseUiText() {
    if (m_d2dTarget) {
        m_d2dTarget->SetTarget(nullptr);
    }
    m_d2dBitmap.Reset();
}

void GameWindow::enterMatch() {
    if ((m_updateChecking || m_updateLocked) && !m_updateBypass && !m_devUnlocked) {
        if (m_updateLocked && !m_updateChecking) {
            openUpdateLock();
        }
        return;
    }
    m_screen = GameScreen::Playing;
    m_quitConfirm = false;
    m_settingsFromPause = false;
    m_kickReason[0] = '\0';
    if (!m_hosting && m_sockets[0] == INVALID_SOCKET) {
        rollWeather();
    }
    startCountdown();
    if (m_netHwnd) {
        ShowWindow(m_netHwnd, SW_HIDE);
    }
    setMouseLock(true);
    syncMenuCursor();
}

void GameWindow::leaveToMenu() {
    stopNetwork();
    stopSound(L"rain");
    stopSound(L"crow");
    m_zombies = false;
    applyWeather(kWeatherClear);
    m_zombieSlow = 0.0f;
    for (int i = 0; i < kDummyMax; ++i) {
        m_dummyLive[i] = false;
        m_dummyHealth[i] = 0.0f;
    }
    m_screen = GameScreen::Menu;
    m_quitConfirm = false;
    m_settingsFromPause = false;
    m_dead = false;
    m_health = 100.0f;
    setMouseLock(false);
    syncMenuCursor();
}

void GameWindow::updateFrontEnd(float dt) {
    m_menuTime += dt;
    const bool focused = GetForegroundWindow() == m_hwnd;
    const bool esc = focused && keyDown(VK_ESCAPE);
    if ((m_updateChecking || m_updateLocked) && !m_updateBypass && !m_devUnlocked) {
        m_escHeld = esc;
        const bool zero = keyDown('0');
        if (zero && !m_zeroHeld) {
            if (!m_devUnlocked) {
                m_devPending = kDevMenuCommand;
                openDevPass();
            } else {
                openDevMenu();
            }
        }
        m_zeroHeld = zero;
        if (m_updateLocked && !m_updateChecking && m_updateHwnd && !IsWindowVisible(m_updateHwnd)) {
            openUpdateLock();
        }
        refreshDevQuitButton();
        return;
    }
    if (esc && !m_escHeld) {
        if (m_screen == GameScreen::Playing) {
            m_screen = GameScreen::Pause;
            m_quitConfirm = false;
            m_looking = false;
            m_aiming = false;
            m_useHeld = false;
            setMouseLock(false);
            syncMenuCursor();
        } else if (m_screen == GameScreen::Pause && !m_quitConfirm) {
            m_screen = GameScreen::Playing;
            setMouseLock(true);
            syncMenuCursor();
        } else if (m_screen == GameScreen::Pause && m_quitConfirm) {
            m_quitConfirm = false;
        } else if (m_screen == GameScreen::Settings) {
            m_screen = m_settingsFromPause ? GameScreen::Pause : GameScreen::Menu;
            syncMenuCursor();
        }
    }
    m_escHeld = esc;
    const bool zero = focused && keyDown('0');
    if (zero && !m_zeroHeld) {
        if (m_updateLocked && !m_updateBypass && !m_devUnlocked) {
            openUpdateLock();
        } else if (!m_devUnlocked) {
            m_devPending = kDevMenuCommand;
            openDevPass();
        } else {
            openDevMenu();
        }
    }
    m_zeroHeld = zero;
    static float devListAge = 0.0f;
    devListAge += dt;
    if (m_devMenuHwnd && IsWindowVisible(m_devMenuHwnd) && devListAge >= 0.5f) {
        devListAge = 0.0f;
        refreshDevPlayers();
    }
}

void GameWindow::clickFrontEnd(int x, int y) {
    if (m_updateChecking) {
        return;
    }
    if (m_updateLocked && !m_updateBypass && !m_devUnlocked) {
        openUpdateLock();
        return;
    }
    const float width = static_cast<float>(m_clientW);
    const float height = static_cast<float>(m_clientH);
    auto hit = [&](float bx, float by, float bw, float bh) {
        return static_cast<float>(x) >= bx && static_cast<float>(x) <= bx + bw &&
               static_cast<float>(y) >= by && static_cast<float>(y) <= by + bh;
    };
    const float btnW = 280.0f;
    const float btnH = 52.0f;
    const float btnX = (width - btnW) * 0.5f;
    if (m_screen == GameScreen::Menu) {
        if (hit(btnX + btnW + 16.0f, height * 0.46f + 128.0f, 168.0f, btnH)) {
            m_zombiesSelect = !m_zombiesSelect;
            return;
        }
        if (hit(btnX, height * 0.46f, btnW, btnH)) {
            stopNetwork();
            m_zombies = m_zombiesSelect;
            restartMatch();
            enterMatch();
            return;
        }
        if (hit(btnX, height * 0.46f + 64.0f, btnW, btnH)) {
            if (m_zombiesSelect) {
                stopNetwork();
                m_zombies = true;
                restartMatch();
                enterMatch();
                return;
            }
            m_zombies = false;
            hostGame();
            if (m_hosting) {
                enterMatch();
            } else {
                openNetworkView();
            }
            return;
        }
        if (hit(btnX, height * 0.46f + 128.0f, btnW, btnH)) {
            if (m_zombiesSelect) {
                stopNetwork();
                m_zombies = true;
                restartMatch();
                enterMatch();
                return;
            }
            m_zombies = false;
            joinGame();
            if (m_sockets[0] != INVALID_SOCKET) {
                enterMatch();
            } else {
                openNetworkView();
            }
            return;
        }
        if (hit(btnX, height * 0.46f + 192.0f, btnW, btnH)) {
            m_settingsFromPause = false;
            m_screen = GameScreen::Settings;
            return;
        }
    }
    if (m_screen == GameScreen::Pause) {
        if (m_quitConfirm) {
            if (hit(width * 0.5f - 150.0f, height * 0.58f, 130.0f, 48.0f)) {
                PostQuitMessage(0);
                return;
            }
            if (hit(width * 0.5f + 20.0f, height * 0.58f, 130.0f, 48.0f)) {
                m_quitConfirm = false;
            }
            return;
        }
        if (hit(btnX, height * 0.42f, btnW, btnH)) {
            leaveToMenu();
            return;
        }
        if (hit(btnX, height * 0.42f + 64.0f, btnW, btnH)) {
            m_settingsFromPause = true;
            m_screen = GameScreen::Settings;
            return;
        }
        if (hit(btnX, height * 0.42f + 128.0f, btnW, btnH)) {
            m_quitConfirm = true;
        }
        return;
    }
    if (m_screen == GameScreen::Settings) {
        const float left = width * 0.5f - 220.0f;
        const float rowH = 42.0f;
        float rowY = 150.0f;
        auto rowHit = [&](int index) {
            return hit(left, rowY + static_cast<float>(index) * rowH, 440.0f, 36.0f);
        };
        if (rowHit(0)) {
            openAudioView();
        } else if (rowHit(1)) {
            openAimView();
        } else if (rowHit(2)) {
            openNetworkView();
        } else if (rowHit(3)) {
            openNameView();
        } else if (rowHit(4)) {
            m_sizeIndex = (m_sizeIndex + 1) % kStandardSizeCount;
            if (m_fullscreen) {
                m_windowedW = kStandardSizes[m_sizeIndex].width;
                m_windowedH = kStandardSizes[m_sizeIndex].height;
            } else {
                applyClientSize(kStandardSizes[m_sizeIndex].width, kStandardSizes[m_sizeIndex].height);
            }
        } else if (rowHit(5)) {
            setFullscreen(!m_fullscreen);
        } else if (rowHit(6)) {
            saveSettings();
        } else if (rowHit(7)) {
            openMemoryView();
        } else if (rowHit(8) && m_settingsFromPause) {
            tryUnstuck();
        } else if (rowHit(9)) {
            static const float colors[][3] = {
                {0.95f, 0.95f, 0.92f}, {0.20f, 0.95f, 0.28f}, {0.95f, 0.18f, 0.16f},
                {0.20f, 0.85f, 0.95f}, {0.98f, 0.86f, 0.18f}, {0.95f, 0.35f, 0.85f},
            };
            int current = 0;
            for (int i = 0; i < 6; ++i) {
                if (std::fabs(m_crossR - colors[i][0]) < 0.02f && std::fabs(m_crossG - colors[i][1]) < 0.02f && std::fabs(m_crossB - colors[i][2]) < 0.02f) {
                    current = i;
                    break;
                }
            }
            current = (current + 1) % 6;
            m_crossR = colors[current][0];
            m_crossG = colors[current][1];
            m_crossB = colors[current][2];
        } else if (rowHit(10)) {
            m_screen = m_settingsFromPause ? GameScreen::Pause : GameScreen::Menu;
        }
    }
}

void GameWindow::drawUiText() {
    if (!m_d2dTarget || !m_uiBrush || !m_swap || m_screen == GameScreen::Playing) {
        return;
    }
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    m_target->GetResource(&resource);
    Microsoft::WRL::ComPtr<IDXGISurface> surface;
    if (!resource || FAILED(resource.As(&surface))) {
        m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), m_depthView.Get());
        return;
    }
    const D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_R8G8B8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));
    m_d2dBitmap.Reset();
    if (FAILED(m_d2dTarget->CreateBitmapFromDxgiSurface(surface.Get(), &props, &m_d2dBitmap))) {
        m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), m_depthView.Get());
        return;
    }
    m_d2dTarget->SetTarget(m_d2dBitmap.Get());
    m_d2dTarget->BeginDraw();
    m_d2dTarget->SetTransform(D2D1::Matrix3x2F::Identity());
    const float width = static_cast<float>(m_clientW);
    const float height = static_cast<float>(m_clientH);
    auto fill = [&](float x, float y, float w, float h, float r, float g, float b, float a) {
        m_uiBrush->SetColor(D2D1::ColorF(r, g, b, a));
        m_d2dTarget->FillRectangle(D2D1::RectF(x, y, x + w, y + h), m_uiBrush.Get());
    };
    auto label = [&](const wchar_t* text, float x, float y, float w, float h, IDWriteTextFormat* format, float r, float g, float b) {
        m_uiBrush->SetColor(D2D1::ColorF(r, g, b, 1.0f));
        m_d2dTarget->DrawTextW(text, static_cast<UINT32>(wcslen(text)), format, D2D1::RectF(x, y, x + w, y + h), m_uiBrush.Get());
    };
    if (m_updateChecking) {
        fill(0.0f, 0.0f, width, height, 0.02f, 0.03f, 0.04f, 0.72f);
        label(L"Checking GitHub", 0.0f, height * 0.28f, width, 70.0f, m_titleFormat.Get(), 0.98f, 0.86f, 0.28f);
        label(m_updateStatus, width * 0.5f - 420.0f, height * 0.40f, 840.0f, 70.0f, m_menuFormat.Get(), 0.95f, 0.95f, 0.92f);
    } else if (m_updateLocked && !m_updateBypass && !m_devUnlocked) {
        fill(0.0f, 0.0f, width, height, 0.02f, 0.03f, 0.04f, 0.72f);
        label(L"Update required", 0.0f, height * 0.28f, width, 70.0f, m_titleFormat.Get(), 0.98f, 0.86f, 0.28f);
        label(m_updateStatus, width * 0.5f - 420.0f, height * 0.40f, 840.0f, 70.0f, m_menuFormat.Get(), 0.95f, 0.95f, 0.92f);
        label(L"Unauthorized changes must be updated, or enter the dev code.", 0.0f, height * 0.52f, width, 40.0f, m_menuFormat.Get(), 0.90f, 0.90f, 0.86f);
    } else if (m_screen == GameScreen::Menu) {
        fill(0.0f, 0.0f, width, height, 0.02f, 0.03f, 0.04f, 0.38f);
        label(L"Counter Nigger 3", 0.0f, height * 0.18f, width, 80.0f, m_titleFormat.Get(), 0.98f, 0.92f, 0.78f);
        const float btnW = 280.0f;
        const float btnH = 52.0f;
        const float btnX = (width - btnW) * 0.5f;
        const wchar_t* items[] = {L"load", L"host", L"join", L"settings"};
        for (int i = 0; i < 4; ++i) {
            const float y = height * 0.46f + static_cast<float>(i) * 64.0f;
            fill(btnX, y, btnW, btnH, 0.08f, 0.09f, 0.11f, 0.82f);
            label(items[i], btnX, y, btnW, btnH, m_menuFormat.Get(), 0.95f, 0.95f, 0.92f);
        }
        const float joinY = height * 0.46f + 128.0f;
        fill(btnX + btnW + 16.0f, joinY, 168.0f, btnH, m_zombiesSelect ? 0.10f : 0.08f, m_zombiesSelect ? 0.22f : 0.09f, 0.11f, 0.86f);
        label(m_zombiesSelect ? L"zombies" : L"standard", btnX + btnW + 16.0f, joinY, 168.0f, btnH, m_menuFormat.Get(), 0.95f, 0.95f, 0.92f);
        if (m_kickReason[0] != '\0') {
            wchar_t kickText[160];
            wchar_t reasonWide[96];
            MultiByteToWideChar(CP_UTF8, 0, m_kickReason, -1, reasonWide, 96);
            swprintf_s(kickText, L"moderation has removed you from the match: reason - %s", reasonWide);
            fill(width * 0.5f - 360.0f, height * 0.78f, 720.0f, 56.0f, 0.22f, 0.06f, 0.05f, 0.90f);
            label(kickText, width * 0.5f - 360.0f, height * 0.78f, 720.0f, 56.0f, m_menuFormat.Get(), 0.98f, 0.86f, 0.72f);
        }
    } else if (m_screen == GameScreen::Pause) {
        fill(0.0f, 0.0f, width, height, 0.02f, 0.02f, 0.03f, 0.55f);
        if (m_quitConfirm) {
            label(L"are you sure?", 0.0f, height * 0.38f, width, 60.0f, m_titleFormat.Get(), 0.98f, 0.86f, 0.28f);
            fill(width * 0.5f - 150.0f, height * 0.58f, 130.0f, 48.0f, 0.28f, 0.08f, 0.08f, 0.90f);
            fill(width * 0.5f + 20.0f, height * 0.58f, 130.0f, 48.0f, 0.10f, 0.12f, 0.14f, 0.90f);
            label(L"yes", width * 0.5f - 150.0f, height * 0.58f, 130.0f, 48.0f, m_menuFormat.Get(), 0.98f, 0.90f, 0.88f);
            label(L"no", width * 0.5f + 20.0f, height * 0.58f, 130.0f, 48.0f, m_menuFormat.Get(), 0.95f, 0.95f, 0.92f);
        } else {
            label(L"Counter Nigger 3", 0.0f, height * 0.18f, width, 70.0f, m_titleFormat.Get(), 0.98f, 0.92f, 0.78f);
            const float btnW = 280.0f;
            const float btnH = 52.0f;
            const float btnX = (width - btnW) * 0.5f;
            const wchar_t* items[] = {L"leave", L"settings", L"quit"};
            for (int i = 0; i < 3; ++i) {
                const float y = height * 0.42f + static_cast<float>(i) * 64.0f;
                fill(btnX, y, btnW, btnH, 0.08f, 0.09f, 0.11f, 0.86f);
                label(items[i], btnX, y, btnW, btnH, m_menuFormat.Get(), 0.95f, 0.95f, 0.92f);
            }
        }
    } else if (m_screen == GameScreen::Settings) {
        fill(0.0f, 0.0f, width, height, 0.02f, 0.03f, 0.04f, 0.62f);
        label(L"settings", 0.0f, 48.0f, width, 60.0f, m_titleFormat.Get(), 0.98f, 0.92f, 0.78f);
        const float left = width * 0.5f - 220.0f;
        wchar_t sizeText[64];
        const int sizeIndex = (m_sizeIndex >= 0 && m_sizeIndex < kStandardSizeCount) ? m_sizeIndex : kDefaultSizeIndex;
        swprintf_s(sizeText, L"window size  %s", kStandardSizes[sizeIndex].label);
        wchar_t crossText[64];
        swprintf_s(crossText, L"crosshair color");
        const wchar_t* rows[] = {
            L"audio", L"aim", L"network", L"player name", sizeText,
            m_fullscreen ? L"fullscreen windowed  on" : L"fullscreen windowed  off",
            L"save settings", L"memory view", L"unstuck", crossText, L"back",
        };
        for (int i = 0; i < 11; ++i) {
            if (i == 8 && !m_settingsFromPause) {
                continue;
            }
            const float y = 150.0f + static_cast<float>(i) * 42.0f;
            fill(left, y, 440.0f, 36.0f, 0.08f, 0.09f, 0.11f, 0.86f);
            label(rows[i], left, y, 440.0f, 36.0f, m_menuFormat.Get(), 0.94f, 0.94f, 0.90f);
        }
        fill(left + 360.0f, 150.0f + 9.0f * 42.0f + 8.0f, 22.0f, 20.0f, m_crossR, m_crossG, m_crossB, 1.0f);
    }
    m_d2dTarget->EndDraw();
    m_d2dTarget->SetTarget(nullptr);
    m_d2dBitmap.Reset();
    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(m_clientW);
    viewport.Height = static_cast<float>(m_clientH);
    viewport.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &viewport);
    m_context->RSSetState(m_rasterizer.Get());
    m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), m_depthView.Get());
    m_context->IASetInputLayout(m_layout.Get());
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    ID3D11Buffer* constants = m_frameCB.Get();
    m_context->VSSetConstantBuffers(0, 1, &constants);
    m_context->PSSetConstantBuffers(0, 1, &constants);
}

void GameWindow::refreshDevQuitButton() {
    if (!m_devMenuHwnd) {
        return;
    }
    HWND quit = GetDlgItem(m_devMenuHwnd, kDevQuitCommand);
    const bool show = m_updateLocked || m_updateChecking || (m_updateHwnd && IsWindowVisible(m_updateHwnd));
    if (!quit && show) {
        CreateWindowExW(
            0, L"BUTTON", L"Quit", WS_CHILD | WS_VISIBLE, 16, 748, 250, 28, m_devMenuHwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevQuitCommand)), m_instance, nullptr);
        quit = GetDlgItem(m_devMenuHwnd, kDevQuitCommand);
    }
    if (quit) {
        ShowWindow(quit, show ? SW_SHOW : SW_HIDE);
    }
}

void GameWindow::quitBothApps() {
    m_updateLocked = false;
    m_updateChecking = false;
    m_updateBusy = false;
    ClipCursor(nullptr);
    setCursorHidden(false);
    HWND update = m_updateHwnd;
    HWND pass = m_devPassHwnd;
    HWND game = m_hwnd;
    m_updateHwnd = nullptr;
    m_devPassHwnd = nullptr;
    if (update) {
        DestroyWindow(update);
    }
    if (pass) {
        DestroyWindow(pass);
    }
    if (game) {
        DestroyWindow(game);
    } else {
        PostQuitMessage(0);
    }
}

void GameWindow::openDevMenu() {
    if (m_devMenuHwnd) {
        ShowWindow(m_devMenuHwnd, SW_SHOW);
        if (m_updateLocked || m_updateChecking) {
            SetWindowPos(m_devMenuHwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
        SetForegroundWindow(m_devMenuHwnd);
        refreshDevPlayers();
        refreshDevTeamButton();
        refreshDevQuitButton();
        syncMenuCursor();
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW devClass{};
        devClass.cbSize = sizeof(devClass);
        devClass.lpfnWndProc = &GameWindow::devMenuProc;
        devClass.hInstance = m_instance;
        devClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        devClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        devClass.lpszClassName = L"Project1DevMenu";
        RegisterClassExW(&devClass);
        registered = true;
    }
    RECT game{};
    GetWindowRect(m_hwnd, &game);
    const DWORD devEx = WS_EX_APPWINDOW | ((m_updateLocked || m_updateChecking) ? WS_EX_TOPMOST : 0);
    CreateWindowExW(
        devEx, L"Project1DevMenu", L"Dev",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 64, game.top + 80, 300, 860,
        m_hwnd, nullptr, m_instance, this);
    if (m_devMenuHwnd) {
        ShowWindow(m_devMenuHwnd, SW_SHOW);
        if (m_updateLocked || m_updateChecking) {
            SetWindowPos(m_devMenuHwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
        SetForegroundWindow(m_devMenuHwnd);
        refreshDevQuitButton();
    }
    syncMenuCursor();
}

LRESULT CALLBACK GameWindow::devMenuProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_devMenuHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleDevMenu(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleDevMenu(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        CreateWindowExW(0, L"BUTTON", L"Grant Mortar Strike", WS_CHILD | WS_VISIBLE, 16, 16, 230, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevMortarCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Grant Gas Strike", WS_CHILD | WS_VISIBLE, 16, 52, 230, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevGasCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Grant FireBomb", WS_CHILD | WS_VISIBLE, 16, 88, 230, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevFireCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Third Person", WS_CHILD | WS_VISIBLE, 16, 124, 230, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevThirdPersonCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Spawn Player", WS_CHILD | WS_VISIBLE, 16, 160, 230, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevSpawnCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Dummy Team Blue", WS_CHILD | WS_VISIBLE, 16, 196, 230, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevTeamBlueCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Dummy Team Red", WS_CHILD | WS_VISIBLE, 16, 232, 230, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevTeamRedCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Wallhack Off", WS_CHILD | WS_VISIBLE, 16, 268, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevWallhackCommand)), m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY, 16, 304, 250, 96, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevPlayerListId)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Kick reason", WS_CHILD | WS_VISIBLE, 16, 408, 250, 18, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 16, 428, 250, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevReasonEditId)), m_instance, nullptr);
        SendMessageW(GetDlgItem(hwnd, kDevReasonEditId), EM_SETLIMITTEXT, 80, 0);
        CreateWindowExW(0, L"BUTTON", L"Kick Player", WS_CHILD | WS_VISIBLE, 16, 460, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevKickCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Spawn Downed Teammate", WS_CHILD | WS_VISIBLE, 16, 496, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevDownedCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Win Match", WS_CHILD | WS_VISIBLE, 16, 532, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevWinCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Restart Match", WS_CHILD | WS_VISIBLE, 16, 568, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevRestartCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Weather Clear", WS_CHILD | WS_VISIBLE, 16, 604, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevWeatherClearCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Weather Fog", WS_CHILD | WS_VISIBLE, 16, 640, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevWeatherFogCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Weather Rain", WS_CHILD | WS_VISIBLE, 16, 676, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevWeatherRainCommand)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Change Team (Blue)", WS_CHILD | WS_VISIBLE, 16, 712, 250, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kDevSwitchTeamCommand)), m_instance, nullptr);
        refreshDevPlayers();
        refreshDevTeamButton();
        refreshDevQuitButton();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == kDevQuitCommand) {
            quitBothApps();
            return 0;
        }
        runDevCommand(LOWORD(wp));
        return 0;
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        syncMenuCursor();
        return 0;
    case WM_DESTROY:
        m_devMenuHwnd = nullptr;
        syncMenuCursor();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void GameWindow::checkRepoFiles() {
    if (m_updateBypass || m_devUnlocked) {
        m_updateChecking = false;
        m_updateLocked = false;
        if (m_updateHwnd) {
            ShowWindow(m_updateHwnd, SW_HIDE);
        }
        return;
    }
    m_updateChecking = true;
    m_updateLocked = true;
    g_repoFiles.clear();
    g_repoMismatch.clear();
    g_repoExtra.clear();
    wcscpy_s(m_updateStatus, L"Checking GitHub for file updates...");
    if (!loadGithubFiles(g_repoFiles)) {
        m_updateChecking = false;
        m_updateLocked = true;
        wcscpy_s(m_updateStatus, L"Could not compare files with GitHub. Update or enter the dev code.");
        openUpdateLock();
        return;
    }
    wchar_t root[MAX_PATH] = {};
    gameRootDir(root, MAX_PATH);
    std::vector<LocalSizeEntry> githubSizes;
    for (const RepoFile& file : g_repoFiles) {
        if (allowedLocalFile(file.path)) {
            continue;
        }
        LocalSizeEntry entry;
        entry.path = file.path;
        entry.size = file.size;
        githubSizes.push_back(entry);
    }
    writeFileSizeLog(root, githubSizes);
    for (const RepoFile& file : g_repoFiles) {
        if (allowedLocalFile(file.path)) {
            continue;
        }
        wchar_t relative[MAX_PATH] = {};
        utf8ToWide(file.path, relative, MAX_PATH);
        for (wchar_t* cursor = relative; *cursor; ++cursor) {
            if (*cursor == L'/') {
                *cursor = L'\\';
            }
        }
        wchar_t local[MAX_PATH] = {};
        swprintf_s(local, L"%s%s", root, relative);
        if (!localFileMatchesRepo(local, file)) {
            g_repoMismatch.push_back(file);
        }
    }
    std::vector<std::string> localFiles;
    collectLocalFiles(root, L"", localFiles);
    g_repoExtra.clear();
    for (const std::string& path : localFiles) {
        if (allowedLocalFile(path) || repoHasPath(path)) {
            continue;
        }
        g_repoExtra.push_back(path);
    }
    m_updateChecking = false;
    if (m_updateBypass) {
        m_updateLocked = false;
        if (m_updateHwnd) {
            ShowWindow(m_updateHwnd, SW_HIDE);
        }
        refreshDevQuitButton();
        return;
    }
    if (!g_repoMismatch.empty() || !g_repoExtra.empty()) {
        m_updateLocked = true;
        swprintf_s(
            m_updateStatus,
            L"Unauthorized file changes detected. %u changed or missing, %u extra. Update to continue.",
            static_cast<unsigned>(g_repoMismatch.size()),
            static_cast<unsigned>(g_repoExtra.size()));
        openUpdateLock();
        return;
    }
    m_updateLocked = false;
    if (m_updateHwnd) {
        ShowWindow(m_updateHwnd, SW_HIDE);
    }
    refreshDevQuitButton();
}

void GameWindow::checkLocalSizeLog() {
    if (m_updateChecking || m_updateBypass || m_devUnlocked) {
        return;
    }
    wchar_t root[MAX_PATH] = {};
    gameRootDir(root, MAX_PATH);
    LocalSizeLogResult log{};
    const bool readOk = readFileSizeLog(root, log);
    if (!log.present) {
        return;
    }
    if (!readOk || log.tampered || log.sizesChanged) {
        bool githubMiss = !readOk || log.tampered || g_repoFiles.empty();
        for (const std::string& path : log.changedPaths) {
            const RepoFile* repo = nullptr;
            for (const RepoFile& file : g_repoFiles) {
                if (_stricmp(file.path.c_str(), path.c_str()) == 0) {
                    repo = &file;
                    break;
                }
            }
            if (!repo) {
                githubMiss = true;
                break;
            }
            wchar_t relative[MAX_PATH] = {};
            utf8ToWide(path, relative, MAX_PATH);
            for (wchar_t* cursor = relative; *cursor; ++cursor) {
                if (*cursor == L'/') {
                    *cursor = L'\\';
                }
            }
            wchar_t local[MAX_PATH] = {};
            swprintf_s(local, L"%s%s", root, relative);
            if (!localFileMatchesRepo(local, *repo)) {
                githubMiss = true;
                break;
            }
        }
        if (githubMiss) {
            m_updateLocked = true;
            wcscpy_s(m_updateStatus, L"Local file sizes changed and do not match GitHub. Update to continue.");
            openUpdateLock();
        }
    }
}

void GameWindow::openUpdateLock() {
    if (!m_updateLocked || m_updateBypass || m_devUnlocked) {
        return;
    }
    if (m_updateHwnd) {
        ShowWindow(m_updateHwnd, SW_SHOW);
        SetForegroundWindow(m_updateHwnd);
        SetWindowTextW(GetDlgItem(m_updateHwnd, 7203), m_updateStatus);
        refreshDevQuitButton();
        syncMenuCursor();
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW updateClass{};
        updateClass.cbSize = sizeof(updateClass);
        updateClass.lpfnWndProc = &GameWindow::updateLockProc;
        updateClass.hInstance = m_instance;
        updateClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        updateClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        updateClass.lpszClassName = L"Project1UpdateLock";
        RegisterClassExW(&updateClass);
        registered = true;
    }
    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_APPWINDOW, L"Project1UpdateLock", L"Update required",
        WS_OVERLAPPED | WS_CAPTION,
        game.left + 80, game.top + 80, 460, 280,
        m_hwnd, nullptr, m_instance, this);
    if (m_updateHwnd) {
        ShowWindow(m_updateHwnd, SW_SHOW);
        SetForegroundWindow(m_updateHwnd);
    }
    refreshDevQuitButton();
    syncMenuCursor();
}

void GameWindow::applyRepoUpdate() {
    if (m_updateBusy) {
        return;
    }
    m_updateBusy = true;
    wcscpy_s(m_updateStatus, L"Downloading files from GitHub...");
    if (m_updateHwnd) {
        SetWindowTextW(GetDlgItem(m_updateHwnd, 7203), m_updateStatus);
        EnableWindow(GetDlgItem(m_updateHwnd, 7201), FALSE);
        EnableWindow(GetDlgItem(m_updateHwnd, 7202), FALSE);
    }
    if (g_repoMismatch.empty() && g_repoExtra.empty()) {
        checkRepoFiles();
        if (!m_updateLocked) {
            m_updateBusy = false;
            return;
        }
    }
    wchar_t root[MAX_PATH] = {};
    gameRootDir(root, MAX_PATH);
    bool ok = true;
    for (std::size_t i = 0; i < g_repoMismatch.size(); ++i) {
        const RepoFile& file = g_repoMismatch[i];
        swprintf_s(m_updateStatus, L"Downloading %u / %u", static_cast<unsigned>(i + 1), static_cast<unsigned>(g_repoMismatch.size()));
        if (m_updateHwnd) {
            SetWindowTextW(GetDlgItem(m_updateHwnd, 7203), m_updateStatus);
        }
        pumpUi();
        wchar_t widePath[MAX_PATH] = {};
        utf8ToWide(file.path, widePath, MAX_PATH);
        std::wstring url = L"/TheMarkedStrelok/game1/main/";
        appendUrlEncoded(url, widePath);
        for (wchar_t& ch : url) {
            if (ch == L'\\') {
                ch = L'/';
            }
        }
        std::string data;
        const wchar_t* headers = L"User-Agent: CounterNigger3\r\n";
        if (!httpsGet(L"raw.githubusercontent.com", url.c_str(), headers, data) || data.size() != file.size) {
            ok = false;
            break;
        }
        wchar_t relative[MAX_PATH] = {};
        wcsncpy_s(relative, widePath, _TRUNCATE);
        for (wchar_t* cursor = relative; *cursor; ++cursor) {
            if (*cursor == L'/') {
                *cursor = L'\\';
            }
        }
        wchar_t dest[MAX_PATH] = {};
        if (_stricmp(file.path.c_str(), "game.exe") == 0) {
            swprintf_s(dest, L"%sgame.exe.pending", root);
        } else {
            swprintf_s(dest, L"%s%s", root, relative);
        }
        if (!writeBinaryFile(dest, data)) {
            ok = false;
            break;
        }
    }
    if (ok) {
        for (const std::string& path : g_repoExtra) {
            wchar_t relative[MAX_PATH] = {};
            utf8ToWide(path, relative, MAX_PATH);
            for (wchar_t* cursor = relative; *cursor; ++cursor) {
                if (*cursor == L'/') {
                    *cursor = L'\\';
                }
            }
            wchar_t dest[MAX_PATH] = {};
            swprintf_s(dest, L"%s%s", root, relative);
            if (!DeleteFileW(dest) && GetLastError() != ERROR_FILE_NOT_FOUND) {
                ok = false;
                break;
            }
        }
    }
    m_updateBusy = false;
    if (m_updateHwnd) {
        EnableWindow(GetDlgItem(m_updateHwnd, 7201), TRUE);
        EnableWindow(GetDlgItem(m_updateHwnd, 7202), TRUE);
    }
    if (!ok) {
        wcscpy_s(m_updateStatus, L"Update failed. Try again or enter the dev code.");
        if (m_updateHwnd) {
            SetWindowTextW(GetDlgItem(m_updateHwnd, 7203), m_updateStatus);
        }
        return;
    }
    wcscpy_s(m_updateStatus, L"Update complete. Restarting the game...");
    if (m_updateHwnd) {
        SetWindowTextW(GetDlgItem(m_updateHwnd, 7203), m_updateStatus);
    }
    restartAfterUpdate();
}

void GameWindow::restartAfterUpdate() {
    wchar_t root[MAX_PATH] = {};
    gameRootDir(root, MAX_PATH);
    wchar_t script[MAX_PATH] = {};
    swprintf_s(script, L"%sapply_update.cmd", root);
    wchar_t body[1024] = {};
    swprintf_s(
        body,
        L"@echo off\r\n"
        L"cd /d \"%%~dp0\"\r\n"
        L":wait\r\n"
        L"tasklist /FI \"PID eq %lu\" /NH | find \"%lu\" >nul\r\n"
        L"if not errorlevel 1 (\r\n"
        L"  timeout /t 1 /nobreak >nul\r\n"
        L"  goto wait\r\n"
        L")\r\n"
        L"if exist game.exe.pending (\r\n"
        L"  del /f /q game.exe >nul 2>nul\r\n"
        L"  move /y game.exe.pending game.exe >nul\r\n"
        L")\r\n"
        L"start \"\" \"%%~dp0game.exe\"\r\n"
        L"del \"%%~f0\"\r\n",
        GetCurrentProcessId(),
        GetCurrentProcessId());
    char utf8[1024] = {};
    WideCharToMultiByte(CP_UTF8, 0, body, -1, utf8, 1024, nullptr, nullptr);
    writeBinaryFile(script, std::string(utf8));
    ShellExecuteW(nullptr, L"open", script, nullptr, root, SW_HIDE);
    PostQuitMessage(0);
}

LRESULT CALLBACK GameWindow::updateLockProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_updateHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleUpdateLock(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleUpdateLock(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        CreateWindowExW(0, L"STATIC", L"Unauthorized file changes detected. Update to continue.", WS_CHILD | WS_VISIBLE, 16, 16, 410, 36, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Update", WS_CHILD | WS_VISIBLE, 16, 60, 120, 32, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(7201)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Dev code", WS_CHILD | WS_VISIBLE, 16, 112, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL, 100, 108, 220, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(7204)), m_instance, nullptr);
        SendMessageW(GetDlgItem(hwnd, 7204), EM_SETLIMITTEXT, 24, 0);
        CreateWindowExW(0, L"BUTTON", L"Unlock", WS_CHILD | WS_VISIBLE, 330, 106, 90, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(7202)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", m_updateStatus, WS_CHILD | WS_VISIBLE, 16, 156, 410, 60, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(7203)), m_instance, nullptr);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == 7201) {
            applyRepoUpdate();
        } else if (LOWORD(wp) == 7202) {
            wchar_t text[32] = {};
            GetWindowTextW(GetDlgItem(hwnd, 7204), text, 32);
            if (hashDevPass(text) == kDevPassHash) {
                m_devUnlocked = true;
                m_updateBypass = true;
                m_updateLocked = false;
                SetWindowTextW(GetDlgItem(hwnd, 7204), L"");
                ShowWindow(hwnd, SW_HIDE);
                refreshDevQuitButton();
                syncMenuCursor();
            } else {
                SetWindowTextW(GetDlgItem(hwnd, 7203), L"Wrong dev code.");
                SetWindowTextW(GetDlgItem(hwnd, 7204), L"");
            }
        }
        return 0;
    case WM_CLOSE:
        return 0;
    case WM_DESTROY:
        m_updateHwnd = nullptr;
        if (m_updateLocked && !m_updateBypass && !m_devUnlocked) {
            openUpdateLock();
        }
        syncMenuCursor();
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR cmd, int showCommand) {
    enableDpiAwareness();
    if (cmd && wcsstr(cmd, L"--allow-firewall")) {
        return authorizeGameFirewall() ? 0 : 1;
    }
    ensureOutsideFirewallAccess();

    GameWindow window;
    if (!window.create(instance)) {
        return 1;
    }
    return window.run(showCommand);
}
