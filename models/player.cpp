#include "player.hpp"

#include <cmath>

namespace {

struct Vec3 {
    float x, y, z;
};

Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 scale(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }

Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3 normalize(Vec3 v) {
    const float length = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (length <= 0.0001f) {
        return {0.0f, 1.0f, 0.0f};
    }
    return scale(v, 1.0f / length);
}

Vec3 rotateX(Vec3 v, float angle) {
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    return {v.x, v.y * c - v.z * s, v.y * s + v.z * c};
}

struct Builder {
    const PlayerPose* pose;
    Vertex* out;
    unsigned capacity;
    unsigned count;
    float yawSin;
    float yawCos;

    Vec3 toWorld(Vec3 local) const {
        const float scaledY = local.y * pose->heightScale;
        return {
            pose->x + local.x * yawCos + local.z * yawSin,
            pose->y + scaledY,
            pose->z - local.x * yawSin + local.z * yawCos,
        };
    }

    void tri(Vec3 a, Vec3 b, Vec3 c, float r, float g, float bcol) {
        if (count + 3 > capacity) {
            return;
        }
        const Vec3 wa = toWorld(a);
        const Vec3 wb = toWorld(b);
        const Vec3 wc = toWorld(c);
        const Vec3 normal = normalize(cross(sub(wb, wa), sub(wc, wa)));
        float ndotl = normal.x * kSunDirX + normal.y * kSunDirY + normal.z * kSunDirZ;
        if (ndotl < 0.0f) {
            ndotl = 0.0f;
        }
        const float light = 0.34f + 0.66f * ndotl;
        const float lr = r * light;
        const float lg = g * light;
        const float lb = bcol * light;

        out[count++] = {wa.x, wa.y, wa.z, lr, lg, lb};
        out[count++] = {wb.x, wb.y, wb.z, lr, lg, lb};
        out[count++] = {wc.x, wc.y, wc.z, lr, lg, lb};
    }

    void prism(Vec3 from, Vec3 to, float radiusFrom, float radiusTo, int sides, float r, float g, float b) {
        const Vec3 axis = normalize(sub(to, from));
        Vec3 helper = std::fabs(axis.y) < 0.9f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
        const Vec3 side = normalize(cross(axis, helper));
        const Vec3 up = cross(side, axis);

        for (int i = 0; i < sides; ++i) {
            const float a0 = 6.2831853f * static_cast<float>(i) / static_cast<float>(sides);
            const float a1 = 6.2831853f * static_cast<float>(i + 1) / static_cast<float>(sides);
            const Vec3 o0 = add(scale(side, std::cos(a0)), scale(up, std::sin(a0)));
            const Vec3 o1 = add(scale(side, std::cos(a1)), scale(up, std::sin(a1)));
            const Vec3 b0 = add(from, scale(o0, radiusFrom));
            const Vec3 b1 = add(from, scale(o1, radiusFrom));
            const Vec3 t0 = add(to, scale(o0, radiusTo));
            const Vec3 t1 = add(to, scale(o1, radiusTo));
            tri(b0, t0, t1, r, g, b);
            tri(b0, t1, b1, r, g, b);
            tri(from, b1, b0, r * 0.86f, g * 0.86f, b * 0.86f);
            tri(to, t0, t1, r, g, b);
        }
    }

    void head(Vec3 center, float radius, float r, float g, float b) {
        constexpr int rings = 4;
        constexpr int sides = 6;
        for (int ring = 0; ring < rings; ++ring) {
            const float v0 = 3.14159265f * static_cast<float>(ring) / static_cast<float>(rings);
            const float v1 = 3.14159265f * static_cast<float>(ring + 1) / static_cast<float>(rings);
            for (int side = 0; side < sides; ++side) {
                const float u0 = 6.2831853f * static_cast<float>(side) / static_cast<float>(sides);
                const float u1 = 6.2831853f * static_cast<float>(side + 1) / static_cast<float>(sides);
                const Vec3 p00 = {
                    center.x + radius * std::sin(v0) * std::cos(u0),
                    center.y + radius * std::cos(v0),
                    center.z + radius * std::sin(v0) * std::sin(u0),
                };
                const Vec3 p01 = {
                    center.x + radius * std::sin(v0) * std::cos(u1),
                    center.y + radius * std::cos(v0),
                    center.z + radius * std::sin(v0) * std::sin(u1),
                };
                const Vec3 p10 = {
                    center.x + radius * std::sin(v1) * std::cos(u0),
                    center.y + radius * std::cos(v1),
                    center.z + radius * std::sin(v1) * std::sin(u0),
                };
                const Vec3 p11 = {
                    center.x + radius * std::sin(v1) * std::cos(u1),
                    center.y + radius * std::cos(v1),
                    center.z + radius * std::sin(v1) * std::sin(u1),
                };
                if (ring == 0) {
                    tri(p00, p11, p10, r, g, b);
                } else if (ring == rings - 1) {
                    tri(p00, p01, p10, r, g, b);
                } else {
                    tri(p00, p01, p11, r, g, b);
                    tri(p00, p11, p10, r, g, b);
                }
            }
        }
    }
};

Vec3 limbPoint(Vec3 pivot, Vec3 local, float swing) {
    return add(pivot, rotateX(local, swing));
}

}  // namespace

unsigned buildPlayerMesh(const PlayerPose& pose, Vertex* out, unsigned capacity) {
    Builder builder{};
    builder.pose = &pose;
    builder.out = out;
    builder.capacity = capacity;
    builder.yawSin = std::sin(pose.yaw);
    builder.yawCos = std::cos(pose.yaw);

    const float swing = std::sin(pose.walkPhase) * 0.55f * pose.moveBlend;
    const float airTuck = pose.grounded ? 0.0f : 0.35f;
    const float crouchBend = pose.crouching ? 0.55f : 0.0f;
    const float leftLeg = swing + airTuck + crouchBend;
    const float rightLeg = -swing + airTuck + crouchBend;
    float leftArm = -swing * 0.85f;
    float rightArm = swing * 0.85f;
    if (pose.digBlend > 0.0f) {
        const float digSwing = std::sin(pose.digPhase) * 0.95f;
        leftArm = 0.35f + digSwing * 0.25f;
        rightArm = -0.85f + digSwing;
    }
    const float knee = 0.18f + airTuck * 0.8f + crouchBend * 0.7f + std::fabs(swing) * 0.25f;

    constexpr float skinR = 0.86f, skinG = 0.66f, skinB = 0.52f;
    constexpr float shirtR = 0.18f, shirtG = 0.38f, shirtB = 0.72f;
    constexpr float pantsR = 0.16f, pantsG = 0.18f, pantsB = 0.24f;
    constexpr float shoeR = 0.12f, shoeG = 0.10f, shoeB = 0.10f;

    builder.prism({0.0f, 0.50f, 0.0f}, {0.0f, 0.78f, 0.0f}, 0.16f, 0.18f, 7, shirtR, shirtG, shirtB);
    builder.prism({0.0f, 0.78f, 0.0f}, {0.0f, 0.84f, 0.0f}, 0.07f, 0.06f, 6, skinR, skinG, skinB);
    builder.head({0.0f, 0.92f, 0.01f}, 0.11f, skinR, skinG, skinB);

    const Vec3 leftHip{-0.09f, 0.50f, 0.0f};
    const Vec3 rightHip{0.09f, 0.50f, 0.0f};
    const Vec3 leftKnee = limbPoint(leftHip, {0.0f, -0.24f, 0.0f}, leftLeg);
    const Vec3 rightKnee = limbPoint(rightHip, {0.0f, -0.24f, 0.0f}, rightLeg);
    const Vec3 leftFoot = limbPoint(leftKnee, {0.0f, -0.24f, 0.02f}, leftLeg - knee);
    const Vec3 rightFoot = limbPoint(rightKnee, {0.0f, -0.24f, 0.02f}, rightLeg - knee);

    builder.prism(leftHip, leftKnee, 0.065f, 0.055f, 6, pantsR, pantsG, pantsB);
    builder.prism(rightHip, rightKnee, 0.065f, 0.055f, 6, pantsR, pantsG, pantsB);
    builder.prism(leftKnee, leftFoot, 0.050f, 0.042f, 6, pantsR, pantsG, pantsB);
    builder.prism(rightKnee, rightFoot, 0.050f, 0.042f, 6, pantsR, pantsG, pantsB);
    builder.prism(leftFoot, add(leftFoot, {0.0f, -0.03f, 0.08f}), 0.045f, 0.040f, 5, shoeR, shoeG, shoeB);
    builder.prism(rightFoot, add(rightFoot, {0.0f, -0.03f, 0.08f}), 0.045f, 0.040f, 5, shoeR, shoeG, shoeB);

    const Vec3 leftShoulder{-0.20f, 0.74f, 0.0f};
    const Vec3 rightShoulder{0.20f, 0.74f, 0.0f};
    const Vec3 leftElbow = limbPoint(leftShoulder, {0.0f, -0.18f, 0.0f}, leftArm);
    const Vec3 rightElbow = limbPoint(rightShoulder, {0.0f, -0.18f, 0.0f}, rightArm);
    const Vec3 leftHand = limbPoint(leftElbow, {0.0f, -0.16f, 0.0f}, leftArm * 0.6f);
    const Vec3 rightHand = limbPoint(rightElbow, {0.0f, -0.16f, 0.0f}, rightArm * 0.6f);

    builder.prism(leftShoulder, leftElbow, 0.048f, 0.040f, 6, shirtR, shirtG, shirtB);
    builder.prism(rightShoulder, rightElbow, 0.048f, 0.040f, 6, shirtR, shirtG, shirtB);
    builder.prism(leftElbow, leftHand, 0.038f, 0.032f, 6, skinR, skinG, skinB);
    builder.prism(rightElbow, rightHand, 0.038f, 0.032f, 6, skinR, skinG, skinB);
    builder.head(leftHand, 0.035f, skinR, skinG, skinB);
    builder.head(rightHand, 0.035f, skinR, skinG, skinB);

    return builder.count;
}
