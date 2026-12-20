import bpy
import bmesh
import struct
import os
import sys
from mathutils import Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(SCRIPT_DIR)
RENDERS_DIR = os.path.join(REPO_ROOT, "renders_fdm")
sys.path.insert(0, RENDERS_DIR)
import importlib, fdm_studio_lib
importlib.reload(fdm_studio_lib)
from fdm_studio_lib import (
    configure_cycles_gpu, build_fdm_material, setup_bright_product_studio, create_camera,
)


def load_binary_stl(name, filepath, collection):
    """Fast, context-free binary STL loader into Blender mesh."""
    with open(filepath, "rb") as f:
        f.read(80)
        tri_count = struct.unpack("<I", f.read(4))[0]
        raw = f.read(tri_count * 50)

    bm = bmesh.new()
    verts = []
    faces = []
    v_map = {}
    for i in range(tri_count):
        base = i * 50
        vals = struct.unpack_from("<12f", raw, base)
        tri_idx = []
        for k in (3, 6, 9):
            co = (round(vals[k], 4), round(vals[k + 1], 4), round(vals[k + 2], 4))
            idx = v_map.get(co)
            if idx is None:
                idx = len(verts)
                v_map[co] = idx
                verts.append(co)
            tri_idx.append(idx)
        if len(set(tri_idx)) == 3:
            faces.append(tuple(tri_idx))

    mesh = bpy.data.meshes.new(name + "_Mesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    return obj


bpy.ops.wm.read_homefile(use_empty=True)
scene = bpy.context.scene

mat_petg = build_fdm_material(
    "Plate_PETG_Black",
    base_color=(0.022, 0.024, 0.028, 1.0),
    groove_tint=0.48, roughness_base=0.38, roughness_groove=0.58,
    layer_height_mm=0.20, infill_width_mm=0.42,
    layer_bump_strength=0.46, infill_bump_strength=0.32,
)
mat_graphite = build_fdm_material(
    "Plate_PETG_Graphite",
    base_color=(0.085, 0.090, 0.098, 1.0),
    groove_tint=0.52, roughness_base=0.40, roughness_groove=0.58,
    layer_height_mm=0.20, infill_width_mm=0.42,
    layer_bump_strength=0.46, infill_bump_strength=0.32,
)
mat_tpu_orange = build_fdm_material(
    "Plate_TPU_Orange",
    base_color=(0.84, 0.18, 0.008, 1.0),
    groove_tint=0.65, roughness_base=0.34, roughness_groove=0.48,
    layer_height_mm=0.20, infill_width_mm=0.42,
    layer_bump_strength=0.34, infill_bump_strength=0.24, subsurface=0.08,
)
mat_tpu_dark = build_fdm_material(
    "Plate_TPU_Dark",
    base_color=(0.036, 0.039, 0.044, 1.0),
    groove_tint=0.55, roughness_base=0.38, roughness_groove=0.52,
    layer_height_mm=0.20, infill_width_mm=0.42,
    layer_bump_strength=0.36, infill_bump_strength=0.22,
)
mat_red = build_fdm_material(
    "Plate_PETG_Red",
    base_color=(0.56, 0.020, 0.012, 1.0),
    groove_tint=0.55, roughness_base=0.36, roughness_groove=0.54,
    layer_height_mm=0.20, infill_width_mm=0.42,
    layer_bump_strength=0.36, infill_bump_strength=0.30,
)

def pick_mat(fname):
    f = fname.lower()
    if "redface_red" in f:
        return mat_red
    if "gasket" in f or "armorbumper" in f:
        return mat_tpu_orange
    if "tpu95a" in f:
        return mat_tpu_dark
    if "gnss_cap" in f or "topshelf" in f or "sensorcarrier" in f:
        return mat_graphite
    return mat_petg

# Arrange all 4 kits in 4 neat rows on the studio floor (Z=0)
kits = [
    ("01_slim_hfr",       -150.0),
    ("02_enduro_armor",    -50.0),
    ("03_ultraraid_lora",   55.0),
    ("04_round_topcap",    160.0),
]

root_dir = SCRIPT_DIR
for kit_name, row_y in kits:
    kit_dir = os.path.join(root_dir, kit_name)
    files = sorted(f for f in os.listdir(kit_dir) if f.lower().endswith(".stl"))
    # Put Redface_Red and Redface_Black at the same spot so they show assembled!
    cursor_x = -190.0
    redface_pos = None
    for fn in files:
        obj = load_binary_stl(fn[:-4], os.path.join(kit_dir, fn), scene.collection)
        obj.data.materials.append(pick_mat(fn))
        bb = [Vector(v) for v in obj.bound_box]
        min_x = min(v.x for v in bb); max_x = max(v.x for v in bb)
        min_y = min(v.y for v in bb); max_y = max(v.y for v in bb)
        min_z = min(v.z for v in bb)
        w = max_x - min_x
        cx = (min_x + max_x) / 2.0
        cy = (min_y + max_y) / 2.0

        if "redface_red" in fn.lower():
            if redface_pos is None:
                redface_pos = (cursor_x + w / 2.0, row_y)
                cursor_x += w + 14.0
            obj.location = (redface_pos[0] - cx, redface_pos[1] - cy, -min_z)
        elif "redface_black" in fn.lower():
            if redface_pos is None:
                redface_pos = (cursor_x + w / 2.0, row_y)
                cursor_x += w + 14.0
            obj.location = (redface_pos[0] - cx, redface_pos[1] - cy, -min_z)
        else:
            obj.location = (cursor_x + w / 2.0 - cx, row_y - cy, -min_z)
            cursor_x += w + 14.0

configure_cycles_gpu(scene, width=1800, height=1120, samples=96)
setup_bright_product_studio(scene, floor_z=0.0, center=(15.0, 5.0, 10.0), scale=2.6)
create_camera(
    scene, "PlateCam",
    loc=(15.0, -470.0, 440.0),
    target=(15.0, 5.0, 4.0),
    lens=55.0, fstop=11.0, use_dof=False,
)
scene.render.filepath = os.path.join(RENDERS_DIR, "05_all_stls_printplate.png")
bpy.ops.render.render(write_still=True)
print("Rendered 05_all_stls_printplate.png")
