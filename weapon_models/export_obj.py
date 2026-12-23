import os
import sys

import bpy

src = sys.argv[sys.argv.index("--") + 1]
dst = sys.argv[sys.argv.index("--") + 2]

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.open_mainfile(filepath=src)

depsgraph = bpy.context.evaluated_depsgraph_get()
verts = []
faces = []

for obj in bpy.data.objects:
    if obj.type != "MESH":
        continue
    eval_obj = obj.evaluated_get(depsgraph)
    mesh = eval_obj.to_mesh()
    if mesh is None:
        continue
    mesh.transform(obj.matrix_world)
    mesh.calc_loop_triangles()
    base = len(verts)
    for vert in mesh.vertices:
        verts.append(vert.co.copy())
    for tri in mesh.loop_triangles:
        faces.append((base + tri.vertices[0] + 1, base + tri.vertices[1] + 1, base + tri.vertices[2] + 1))
    eval_obj.to_mesh_clear()

if not verts or not faces:
    raise SystemExit("no mesh in " + src)

os.makedirs(os.path.dirname(dst), exist_ok=True)
with open(dst, "w", encoding="utf-8") as out:
    out.write("# exported from blend\n")
    for vert in verts:
        out.write("v %.6f %.6f %.6f\n" % (vert.x, vert.y, vert.z))
    for face in faces:
        out.write("f %d %d %d\n" % face)

print("exported", len(verts), "verts", len(faces), "tris")
