#include "player.hpp"
#include "ufbx.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include <windows.h>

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
        out[count++] = {wa.x, wa.y, wa.z, r * light, g * light, bcol * light};
        out[count++] = {wb.x, wb.y, wb.z, r * light, g * light, bcol * light};
        out[count++] = {wc.x, wc.y, wc.z, r * light, g * light, bcol * light};
    }
};

struct SoldierClip {
    int stack = -1;
    double begin = 0.0;
    double end = 0.0;
};

struct SoldierModel {
    ufbx_scene* scene = nullptr;
    ufbx_node* meshNode = nullptr;
    SoldierClip idle{};
    SoldierClip run{};
    SoldierClip jump{};
    SoldierClip shoot{};
    SoldierClip runShoot{};
    float scale = 1.0f;
    float originX = 0.0f;
    float originY = 0.0f;
    float originZ = 0.0f;
    float faceYaw = 0.0f;
    bool ready = false;
};

SoldierModel g_soldiers[2]{};
bool g_loadTried = false;

std::string exeDir() {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    char* slash = std::strrchr(path, '\\');
    if (slash) {
        slash[1] = '\0';
    }
    return path;
}

bool nameHas(const char* name, const char* key) {
    if (!name || !key) {
        return false;
    }
    const size_t n = std::strlen(name);
    const size_t k = std::strlen(key);
    if (k == 0 || n < k) {
        return false;
    }
    for (size_t i = 0; i + k <= n; ++i) {
        size_t j = 0;
        while (j < k) {
            char a = name[i + j];
            char b = key[j];
            if (a >= 'A' && a <= 'Z') {
                a = static_cast<char>(a - 'A' + 'a');
            }
            if (b >= 'A' && b <= 'Z') {
                b = static_cast<char>(b - 'A' + 'a');
            }
            if (a != b) {
                break;
            }
            ++j;
        }
        if (j == k) {
            return true;
        }
    }
    return false;
}

ufbx_node* findBone(ufbx_scene* scene, const char* name) {
    for (size_t i = 0; i < scene->nodes.count; ++i) {
        if (scene->nodes.data[i]->name.data && std::strcmp(scene->nodes.data[i]->name.data, name) == 0) {
            return scene->nodes.data[i];
        }
    }
    return nullptr;
}

void rotateNodeTree(ufbx_node* node, Vec3 origin, float angle) {
    if (!node || std::fabs(angle) < 0.0001f) {
        return;
    }
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    auto apply = [&](ufbx_matrix& m) {
        const float tx = static_cast<float>(m.m03) - origin.x;
        const float ty = static_cast<float>(m.m13) - origin.y;
        const float tz = static_cast<float>(m.m23) - origin.z;
        const float ry = ty * c - tz * s;
        const float rz = ty * s + tz * c;
        m.m03 = origin.x + tx;
        m.m13 = origin.y + ry;
        m.m23 = origin.z + rz;
        ufbx_real* colsY[3] = {&m.m10, &m.m11, &m.m12};
        ufbx_real* colsZ[3] = {&m.m20, &m.m21, &m.m22};
        for (int col = 0; col < 3; ++col) {
            const float oy = static_cast<float>(*colsY[col]);
            const float oz = static_cast<float>(*colsZ[col]);
            *colsY[col] = oy * c - oz * s;
            *colsZ[col] = oy * s + oz * c;
        }
    };
    apply(node->node_to_world);
    apply(node->geometry_to_world);
    for (size_t i = 0; i < node->children.count; ++i) {
        rotateNodeTree(node->children.data[i], origin, angle);
    }
}

void refreshSkin(ufbx_mesh* mesh) {
    if (!mesh) {
        return;
    }
    for (size_t s = 0; s < mesh->skin_deformers.count; ++s) {
        ufbx_skin_deformer* skin = mesh->skin_deformers.data[s];
        for (size_t c = 0; c < skin->clusters.count; ++c) {
            ufbx_skin_cluster* cluster = skin->clusters.data[c];
            if (cluster->bone_node) {
                cluster->geometry_to_world = ufbx_matrix_mul(&cluster->bone_node->node_to_world, &cluster->geometry_to_bone);
            }
        }
    }
}

Vec3 boneOrigin(ufbx_node* node) {
    return {
        static_cast<float>(node->node_to_world.m03),
        static_cast<float>(node->node_to_world.m13),
        static_cast<float>(node->node_to_world.m23),
    };
}

ufbx_node* findBoneAny(ufbx_scene* scene, const char* a, const char* b) {
    if (ufbx_node* bone = findBone(scene, a)) {
        return bone;
    }
    return findBone(scene, b);
}

void applyProcedural(ufbx_scene* scene, const PlayerPose& pose, bool hasRun, bool hasJump, bool hasShoot) {
    const float swing = std::sin(pose.walkPhase) * 0.70f * pose.moveBlend;
    if (!hasRun && pose.moveBlend > 0.05f && pose.grounded) {
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftUpLeg", "UpperLeg.L")) {
            rotateNodeTree(bone, boneOrigin(bone), swing);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightUpLeg", "UpperLeg.R")) {
            rotateNodeTree(bone, boneOrigin(bone), -swing);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftArm", "UpperArm.L")) {
            rotateNodeTree(bone, boneOrigin(bone), -swing * 0.55f);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightArm", "UpperArm.R")) {
            rotateNodeTree(bone, boneOrigin(bone), swing * 0.55f);
        }
    }
    if (!hasJump && !pose.grounded) {
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftUpLeg", "UpperLeg.L")) {
            rotateNodeTree(bone, boneOrigin(bone), 0.55f);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightUpLeg", "UpperLeg.R")) {
            rotateNodeTree(bone, boneOrigin(bone), 0.55f);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftLeg", "LowerLeg.L")) {
            rotateNodeTree(bone, boneOrigin(bone), -0.85f);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightLeg", "LowerLeg.R")) {
            rotateNodeTree(bone, boneOrigin(bone), -0.85f);
        }
    }
    if (!hasShoot && pose.shootBlend > 0.01f) {
        const float raise = -1.15f * pose.shootBlend;
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftArm", "UpperArm.L")) {
            rotateNodeTree(bone, boneOrigin(bone), raise);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightArm", "UpperArm.R")) {
            rotateNodeTree(bone, boneOrigin(bone), raise);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftForeArm", "LowerArm.L")) {
            rotateNodeTree(bone, boneOrigin(bone), -0.35f * pose.shootBlend);
        }
        if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightForeArm", "LowerArm.R")) {
            rotateNodeTree(bone, boneOrigin(bone), -0.35f * pose.shootBlend);
        }
    }
    for (size_t i = 0; i < scene->meshes.count; ++i) {
        refreshSkin(scene->meshes.data[i]);
    }
}

void applyRagdoll(ufbx_scene* scene, const PlayerPose& pose) {
    float t = pose.ragdollTime / 0.70f;
    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0f) {
        t = 1.0f;
    }
    const float fall = t * t * (3.0f - 2.0f * t);
    const float flop = std::sin(pose.ragdollTime * 7.0f) * (1.0f - fall) * 0.35f;
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:Spine", "Spine")) {
        rotateNodeTree(bone, boneOrigin(bone), 0.55f * fall);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftArm", "UpperArm.L")) {
        rotateNodeTree(bone, boneOrigin(bone), -1.15f * fall + flop);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightArm", "UpperArm.R")) {
        rotateNodeTree(bone, boneOrigin(bone), 1.05f * fall - flop);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftForeArm", "LowerArm.L")) {
        rotateNodeTree(bone, boneOrigin(bone), -0.70f * fall);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightForeArm", "LowerArm.R")) {
        rotateNodeTree(bone, boneOrigin(bone), 0.55f * fall);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftUpLeg", "UpperLeg.L")) {
        rotateNodeTree(bone, boneOrigin(bone), 0.42f * fall);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightUpLeg", "UpperLeg.R")) {
        rotateNodeTree(bone, boneOrigin(bone), -0.28f * fall);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:LeftLeg", "LowerLeg.L")) {
        rotateNodeTree(bone, boneOrigin(bone), -0.85f * fall);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:RightLeg", "LowerLeg.R")) {
        rotateNodeTree(bone, boneOrigin(bone), -0.62f * fall);
    }
    if (ufbx_node* bone = findBoneAny(scene, "mixamorig:Head", "Head")) {
        rotateNodeTree(bone, boneOrigin(bone), 0.40f * fall);
    }
    for (size_t i = 0; i < scene->meshes.count; ++i) {
        refreshSkin(scene->meshes.data[i]);
    }
}

void materialColor(const ufbx_mesh* mesh, uint32_t faceIndex, int team, float& r, float& g, float& b) {
    r = 0.55f;
    g = 0.50f;
    b = 0.28f;
    const char* name = "";
    if (mesh->face_material.count > faceIndex) {
        const uint32_t matIndex = mesh->face_material.data[faceIndex];
        if (matIndex < mesh->materials.count && mesh->materials.data[matIndex]) {
            const ufbx_material* mat = mesh->materials.data[matIndex];
            name = mat->name.data ? mat->name.data : "";
            if (mat->pbr.base_color.has_value) {
                r = static_cast<float>(mat->pbr.base_color.value_vec3.x);
                g = static_cast<float>(mat->pbr.base_color.value_vec3.y);
                b = static_cast<float>(mat->pbr.base_color.value_vec3.z);
            } else if (mat->fbx.diffuse_color.has_value) {
                r = static_cast<float>(mat->fbx.diffuse_color.value_vec3.x);
                g = static_cast<float>(mat->fbx.diffuse_color.value_vec3.y);
                b = static_cast<float>(mat->fbx.diffuse_color.value_vec3.z);
            }
        }
    }
    const bool uniform = nameHas(name, "jacket") || nameHas(name, "shirt") || nameHas(name, "vest") || nameHas(name, "pants");
    if (uniform) {
        if (team == 1) {
            r = r * 0.35f + 0.72f * 0.65f;
            g = g * 0.35f + 0.14f * 0.65f;
            b = b * 0.35f + 0.12f * 0.65f;
        } else {
            r = r * 0.35f + 0.14f * 0.65f;
            g = g * 0.35f + 0.30f * 0.65f;
            b = b * 0.35f + 0.78f * 0.65f;
        }
    }
}

bool skinVertex(const ufbx_mesh* mesh, const ufbx_node* node, uint32_t vertex, Vec3& out) {
    ufbx_vec3 local = mesh->vertices.data[vertex];
    if (mesh->skin_deformers.count > 0) {
        const ufbx_skin_deformer* skin = mesh->skin_deformers.data[0];
        const ufbx_matrix mat = ufbx_get_skin_vertex_matrix(skin, vertex, &node->geometry_to_world);
        local = ufbx_transform_position(&mat, mesh->vertices.data[vertex]);
    } else {
        local = ufbx_transform_position(&node->geometry_to_world, local);
    }
    out = {static_cast<float>(local.x), static_cast<float>(local.y), static_cast<float>(local.z)};
    return true;
}

bool loadSoldier(const char* file, SoldierModel& model) {
    ufbx_load_opts opts{};
    opts.target_axes = ufbx_axes_right_handed_y_up;
    opts.target_unit_meters = 1.0f;
    opts.generate_missing_normals = true;
    ufbx_error error{};
    model.scene = ufbx_load_file(file, &opts, &error);
    if (!model.scene) {
        return false;
    }
    for (size_t i = 0; i < model.scene->nodes.count; ++i) {
        if (model.scene->nodes.data[i]->mesh) {
            model.meshNode = model.scene->nodes.data[i];
            break;
        }
    }
    if (!model.meshNode || !model.meshNode->mesh) {
        return false;
    }
    for (size_t i = 0; i < model.scene->anim_stacks.count; ++i) {
        const ufbx_anim_stack* stack = model.scene->anim_stacks.data[i];
        SoldierClip clip;
        clip.stack = static_cast<int>(i);
        clip.begin = stack->time_begin;
        clip.end = stack->time_end;
        const char* name = stack->name.data ? stack->name.data : "";
        const char* key = name;
        for (const char* p = name; *p; ++p) {
            if (*p == '|') {
                key = p + 1;
            }
        }
        if (nameHas(key, "run_shoot")) {
            model.runShoot = clip;
        } else if (nameHas(key, "gun_shoot") || ((nameHas(key, "shoot") || nameHas(key, "fire")) && !nameHas(key, "idle"))) {
            model.shoot = clip;
        } else if (nameHas(key, "idle_gun_shoot")) {
            if (model.shoot.stack < 0) {
                model.shoot = clip;
            }
        } else if ((nameHas(key, "run") && !nameHas(key, "run_")) || nameHas(key, "walk")) {
            if (model.run.stack < 0 || nameHas(key, "run")) {
                model.run = clip;
            }
        } else if (nameHas(key, "jump")) {
            model.jump = clip;
        } else if (nameHas(key, "idle_gun") && !nameHas(key, "shoot") && !nameHas(key, "point")) {
            model.idle = clip;
        } else if (nameHas(key, "idle") && model.idle.stack < 0) {
            model.idle = clip;
        } else if (model.idle.stack < 0 && !nameHas(key, "death") && !nameHas(key, "hit")) {
            model.idle = clip;
        }
    }
    if (model.idle.stack < 0 && model.scene->anim_stacks.count > 0) {
        model.idle.stack = 0;
        model.idle.begin = model.scene->anim_stacks.data[0]->time_begin;
        model.idle.end = model.scene->anim_stacks.data[0]->time_end;
    }

    ufbx_anim* anim = model.idle.stack >= 0 ? model.scene->anim_stacks.data[model.idle.stack]->anim : model.scene->anim;
    ufbx_scene* posed = ufbx_evaluate_scene(model.scene, anim, model.idle.begin, nullptr, nullptr);
    if (!posed) {
        return false;
    }
    float minY = 1.0e9f;
    float maxY = -1.0e9f;
    float minX = 1.0e9f;
    float maxX = -1.0e9f;
    float minZ = 1.0e9f;
    float maxZ = -1.0e9f;
    for (size_t i = 0; i < posed->nodes.count; ++i) {
        ufbx_node* posedMesh = posed->nodes.data[i];
        if (!posedMesh->mesh) {
            continue;
        }
        for (size_t v = 0; v < posedMesh->mesh->num_vertices; ++v) {
            Vec3 p{};
            skinVertex(posedMesh->mesh, posedMesh, static_cast<uint32_t>(v), p);
            if (p.y < minY) minY = p.y;
            if (p.y > maxY) maxY = p.y;
            if (p.x < minX) minX = p.x;
            if (p.x > maxX) maxX = p.x;
            if (p.z < minZ) minZ = p.z;
            if (p.z > maxZ) maxZ = p.z;
        }
    }
    ufbx_free_scene(posed);
    const float height = maxY - minY;
    model.scale = height > 0.001f ? (1.0f / height) : 1.0f;
    model.originX = (minX + maxX) * 0.5f;
    model.originY = minY;
    model.originZ = (minZ + maxZ) * 0.5f;
    model.faceYaw = 0.0f;
    model.ready = true;
    return true;
}

unsigned buildFallback(const PlayerPose& pose, Vertex* out, unsigned capacity) {
    Builder builder{};
    builder.pose = &pose;
    builder.out = out;
    builder.capacity = capacity;
    builder.yawSin = std::sin(pose.yaw);
    builder.yawCos = std::cos(pose.yaw);
    const bool redTeam = pose.team == 1;
    builder.tri({-0.18f, 0.0f, -0.12f}, {0.18f, 0.0f, -0.12f}, {0.18f, 1.0f, -0.12f}, redTeam ? 0.74f : 0.16f, redTeam ? 0.16f : 0.34f, redTeam ? 0.16f : 0.78f);
    builder.tri({-0.18f, 0.0f, -0.12f}, {0.18f, 1.0f, -0.12f}, {-0.18f, 1.0f, -0.12f}, redTeam ? 0.74f : 0.16f, redTeam ? 0.16f : 0.34f, redTeam ? 0.16f : 0.78f);
    return builder.count;
}

}  // namespace

bool loadPlayerModels() {
    if (g_loadTried) {
        return g_soldiers[0].ready || g_soldiers[1].ready;
    }
    g_loadTried = true;
    const std::string root = exeDir();
    const std::string blue = root + "fbx_models\\Swat.fbx";
    const std::string red = root + "fbx_models\\redteamsoldier.fbx";
    loadSoldier(blue.c_str(), g_soldiers[0]);
    loadSoldier(red.c_str(), g_soldiers[1]);
    return g_soldiers[0].ready || g_soldiers[1].ready;
}

unsigned buildPlayerMeshLocal(const PlayerPose& pose, Vertex* out, unsigned capacity) {
    PlayerPose local = pose;
    local.x = 0.0f;
    local.y = 0.0f;
    local.z = 0.0f;
    local.yaw = 0.0f;
    return buildPlayerMesh(local, out, capacity);
}

unsigned buildPlayerMesh(const PlayerPose& pose, Vertex* out, unsigned capacity) {
    if (!g_loadTried) {
        loadPlayerModels();
    }
    const int team = pose.team == 1 ? 1 : 0;
    SoldierModel& model = g_soldiers[team].ready ? g_soldiers[team] : g_soldiers[1 - team];
    if (!model.ready || !model.scene || !model.meshNode) {
        return buildFallback(pose, out, capacity);
    }

    const bool shooting = pose.shootBlend > 0.05f;
    SoldierClip clip = model.idle;
    if (!pose.ragdoll && shooting && pose.moveBlend > 0.05f && model.runShoot.stack >= 0) {
        clip = model.runShoot;
    } else if (!pose.ragdoll && shooting && model.shoot.stack >= 0) {
        clip = model.shoot;
    } else if (!pose.ragdoll && !pose.grounded && model.jump.stack >= 0) {
        clip = model.jump;
    } else if (!pose.ragdoll && pose.moveBlend > 0.05f && model.run.stack >= 0) {
        clip = model.run;
    }
    double time = clip.begin;
    const double span = clip.end - clip.begin;
    if (span > 0.0001) {
        double t = static_cast<double>(pose.animTime);
        const bool shootClip = (clip.stack == model.shoot.stack && model.shoot.stack >= 0)
            || (clip.stack == model.runShoot.stack && model.runShoot.stack >= 0);
        if (shootClip && pose.shootBlend < 0.99f) {
            t = (1.0 - static_cast<double>(pose.shootBlend)) * span;
            if (t < 0.0) {
                t = 0.0;
            }
            if (t > span) {
                t = span;
            }
        } else {
            t = std::fmod(t, span);
            if (t < 0.0) {
                t += span;
            }
        }
        time = clip.begin + t;
    }
    ufbx_anim* anim = clip.stack >= 0 ? model.scene->anim_stacks.data[clip.stack]->anim : model.scene->anim;
    ufbx_scene* posed = ufbx_evaluate_scene(model.scene, anim, time, nullptr, nullptr);
    if (!posed) {
        return buildFallback(pose, out, capacity);
    }
    if (pose.ragdoll) {
        applyRagdoll(posed, pose);
    } else {
        applyProcedural(posed, pose, model.run.stack >= 0, model.jump.stack >= 0, model.shoot.stack >= 0);
    }

    const float yaw = pose.yaw + model.faceYaw;
    const float yawSin = std::sin(yaw);
    const float yawCos = std::cos(yaw);
    unsigned count = 0;
    uint32_t triIndices[64];
    bool anyMesh = false;
    for (size_t nodeIndex = 0; nodeIndex < posed->nodes.count; ++nodeIndex) {
        ufbx_node* meshNode = posed->nodes.data[nodeIndex];
        if (!meshNode->mesh) {
            continue;
        }
        anyMesh = true;
        const ufbx_mesh* mesh = meshNode->mesh;
        for (size_t faceIndex = 0; faceIndex < mesh->faces.count; ++faceIndex) {
            const ufbx_face face = mesh->faces.data[faceIndex];
            const uint32_t tris = ufbx_triangulate_face(triIndices, 64, mesh, face);
            float r, g, b;
            materialColor(mesh, static_cast<uint32_t>(faceIndex), pose.team, r, g, b);
            for (uint32_t t = 0; t < tris; ++t) {
                if (count + 3 > capacity) {
                    break;
                }
                Vec3 world[3];
                for (int k = 0; k < 3; ++k) {
                    const uint32_t index = triIndices[t * 3 + k];
                    const uint32_t vertex = mesh->vertex_indices.data[index];
                    Vec3 p{};
                    skinVertex(mesh, meshNode, vertex, p);
                    p.x = (p.x - model.originX) * model.scale;
                    p.y = (p.y - model.originY) * model.scale * pose.heightScale;
                    p.z = (p.z - model.originZ) * model.scale;
                    if (pose.ragdoll) {
                        float t = pose.ragdollTime / 0.70f;
                        if (t < 0.0f) {
                            t = 0.0f;
                        }
                        if (t > 1.0f) {
                            t = 1.0f;
                        }
                        const float fall = t * t * (3.0f - 2.0f * t);
                        const float angle = fall * 1.48f;
                        const float hip = 0.50f * pose.heightScale;
                        const float y = p.y - hip;
                        const float z = p.z;
                        const float c = std::cos(angle);
                        const float s = std::sin(angle);
                        p.y = hip + y * c - z * s - fall * 0.30f;
                        p.z = y * s + z * c;
                        p.x += fall * 0.08f;
                    }
                    world[k] = {
                        pose.x + p.x * yawCos + p.z * yawSin,
                        pose.y + p.y,
                        pose.z - p.x * yawSin + p.z * yawCos,
                    };
                }
                const Vec3 normal = normalize(cross(sub(world[1], world[0]), sub(world[2], world[0])));
                float ndotl = normal.x * kSunDirX + normal.y * kSunDirY + normal.z * kSunDirZ;
                if (ndotl < 0.0f) {
                    ndotl = 0.0f;
                }
                const float light = 0.34f + 0.66f * ndotl;
                for (int k = 0; k < 3; ++k) {
                    out[count++] = {world[k].x, world[k].y, world[k].z, r * light, g * light, b * light};
                }
            }
        }
    }
    if (!anyMesh) {
        ufbx_free_scene(posed);
        return buildFallback(pose, out, capacity);
    }
    ufbx_free_scene(posed);
    return count;
}

bool playerRightHand(const PlayerPose& pose, float& x, float& y, float& z) {
    if (!g_loadTried) {
        loadPlayerModels();
    }
    const int team = pose.team == 1 ? 1 : 0;
    SoldierModel& model = g_soldiers[team].ready ? g_soldiers[team] : g_soldiers[1 - team];
    if (!model.ready || !model.scene) {
        x = pose.x;
        y = pose.y + 0.58f * pose.heightScale;
        z = pose.z;
        return false;
    }

    const bool shooting = pose.shootBlend > 0.05f;
    SoldierClip clip = model.idle;
    if (!pose.ragdoll && shooting && pose.moveBlend > 0.05f && model.runShoot.stack >= 0) {
        clip = model.runShoot;
    } else if (!pose.ragdoll && shooting && model.shoot.stack >= 0) {
        clip = model.shoot;
    } else if (!pose.ragdoll && !pose.grounded && model.jump.stack >= 0) {
        clip = model.jump;
    } else if (!pose.ragdoll && pose.moveBlend > 0.05f && model.run.stack >= 0) {
        clip = model.run;
    }
    double time = clip.begin;
    const double span = clip.end - clip.begin;
    if (span > 0.0001) {
        double t = static_cast<double>(pose.animTime);
        t = std::fmod(t, span);
        if (t < 0.0) {
            t += span;
        }
        time = clip.begin + t;
    }
    ufbx_anim* anim = clip.stack >= 0 ? model.scene->anim_stacks.data[clip.stack]->anim : model.scene->anim;
    ufbx_scene* posed = ufbx_evaluate_scene(model.scene, anim, time, nullptr, nullptr);
    if (!posed) {
        return false;
    }
    if (pose.ragdoll) {
        applyRagdoll(posed, pose);
    } else {
        applyProcedural(posed, pose, model.run.stack >= 0, model.jump.stack >= 0, model.shoot.stack >= 0);
    }

    ufbx_node* hand = findBoneAny(posed, "mixamorig:RightHand", "Wrist.R");
    ufbx_node* elbow = findBoneAny(posed, "mixamorig:RightForeArm", "LowerArm.R");
    if (!hand) {
        ufbx_free_scene(posed);
        return false;
    }
    Vec3 p = boneOrigin(hand);
    if (elbow) {
        const Vec3 e = boneOrigin(elbow);
        Vec3 dir = sub(p, e);
        dir = normalize(dir);
        p = add(p, scale(dir, 0.045f));
    }
    p.x = (p.x - model.originX) * model.scale;
    p.y = (p.y - model.originY) * model.scale * pose.heightScale;
    p.z = (p.z - model.originZ) * model.scale;
    if (pose.ragdoll) {
        float t = pose.ragdollTime / 0.70f;
        if (t < 0.0f) {
            t = 0.0f;
        }
        if (t > 1.0f) {
            t = 1.0f;
        }
        const float fall = t * t * (3.0f - 2.0f * t);
        const float angle = fall * 1.48f;
        const float hip = 0.50f * pose.heightScale;
        const float ly = p.y - hip;
        const float lz = p.z;
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        p.y = hip + ly * c - lz * s - fall * 0.30f;
        p.z = ly * s + lz * c;
        p.x += fall * 0.08f;
    }
    const float yaw = pose.yaw + model.faceYaw;
    const float yawSin = std::sin(yaw);
    const float yawCos = std::cos(yaw);
    x = pose.x + p.x * yawCos + p.z * yawSin;
    y = pose.y + p.y;
    z = pose.z - p.x * yawSin + p.z * yawCos;
    ufbx_free_scene(posed);
    return true;
}
