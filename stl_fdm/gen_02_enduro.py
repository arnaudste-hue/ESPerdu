import os
import sys
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)

from build123d import (
    BuildPart, Locations, Mode, Align, Axis,
    Box, Cylinder,
)
from cad_common import (
    make_chamfered_prism, make_redface_parts,
    place_on_bed, export_and_verify_stl,
)

OUT_DIR = os.path.join(SCRIPT_DIR, "02_enduro_armor")
os.makedirs(OUT_DIR, exist_ok=True)

W, L = 52.0, 78.0
CORNER_C = 4.0
WALL = 2.6
BACK_H = 10.5
FRONT_H = 8.6
FLOOR_T = 2.6
TOP_T = 2.0
CORNER_HOLES = [(-22.0, -34.8), (22.0, -34.8), (-22.0, 34.8), (22.0, 34.8)]

print("=== Generating 02_enduro_armor STLs ===")

# 1. BACK SHELL (PETG, bottom-down on Z=0, ZERO supports)
with BuildPart() as p_back:
    p_back.part = make_chamfered_prism(W, L, BACK_H, corner_chamfer=CORNER_C, bottom_chamfer=1.2, top_chamfer=0.0)
    cav = make_chamfered_prism(W - 2 * WALL, L - 2 * WALL, BACK_H - FLOOR_T + 0.2, corner_chamfer=CORNER_C - 1.2, bottom_chamfer=0, top_chamfer=0)
    p_back.part -= cav.translate((0, 0, FLOOR_T))

    # 4 corner screw bosses
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, FLOOR_T)):
            Cylinder(radius=3.1, height=BACK_H - FLOOR_T, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Garmin mount internal bosses (2x M2.5 inserts)
    for gy in (-11.0, 7.0):
        with Locations((0, gy, FLOOR_T)):
            Cylinder(radius=3.4, height=2.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Battery / Top-bay divider rib
    with Locations((0, 23.0, FLOOR_T)):
        Box(W - 2 * WALL - 0.4, 1.6, 5.0, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # 4 corner M2.5 through-holes + counterbores
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, -0.1)):
            Cylinder(radius=1.40, height=BACK_H + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            Cylinder(radius=2.70, height=2.1, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Garmin recess + 2x M2.5 brass insert holes
    with Locations((0, -2.0, -0.05)):
        Cylinder(radius=16.5, height=0.85, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    for gy in (-11.0, 7.0):
        with Locations((0, gy, -0.1)):
            Cylinder(radius=1.80, height=4.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Gasket seat groove on top rim
    g_out = make_chamfered_prism(W - 1.2, L - 1.2, 0.7, corner_chamfer=CORNER_C - 0.6, bottom_chamfer=0, top_chamfer=0)
    g_in = make_chamfered_prism(W - 3.6, L - 3.6, 0.8, corner_chamfer=CORNER_C - 1.5, bottom_chamfer=0, top_chamfer=0)
    p_back.part -= (g_out - g_in).translate((0, 0, BACK_H - 0.6))

    # 4 side button slots (2 left, 2 right)
    for sx in (-1, 1):
        for by in (10.0, -12.0):
            with Locations((sx * (W / 2.0 - WALL / 2.0), by, BACK_H - 1.8)):
                Box(WALL + 2.0, 12.6, 4.0, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

    # USB-C slot on -Y wall
    with Locations((0.0, -L / 2.0 + WALL / 2.0, 6.8)):
        Box(13.0, WALL + 2.0, 5.8, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_back.part), os.path.join(OUT_DIR, "02_Enduro_BackShell_PETG.stl"))

# 2. FRONT SHELL (PETG, flipped face-down on Z=0, ZERO supports)
with BuildPart() as p_front:
    p_front.part = make_chamfered_prism(W, L, FRONT_H, corner_chamfer=CORNER_C, bottom_chamfer=0.0, top_chamfer=1.2)
    cav = make_chamfered_prism(W - 2 * WALL, L - 2 * WALL, FRONT_H - TOP_T + 0.1, corner_chamfer=CORNER_C - 1.2, bottom_chamfer=0, top_chamfer=0)
    p_front.part -= cav.translate((0, 0, -0.1))

    # Waveshare AMOLED glass pocket (44.6 x 61.4 mm) + visible screen window (38.2 x 50.8 mm) at y=-6.5
    with Locations((0, -6.5, FRONT_H - TOP_T - 0.05)):
        Box(44.6, 61.4, 1.05, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    with Locations((0, -6.5, FRONT_H - TOP_T - 0.5)):
        Box(38.2, 50.8, TOP_T + 1.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Top GNSS bay opening (43.0 x 13.0 mm) at y=+29.8 so ceramic antenna sits right under GNSS Cap
    with Locations((0, 29.8, FRONT_H - TOP_T - 0.5)):
        Box(43.0, 13.0, TOP_T + 1.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 4 corner M2.5 heat-set brass insert bosses
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, 0.0)):
            Cylinder(radius=3.1, height=FRONT_H - TOP_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
            Cylinder(radius=1.80, height=5.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Lower matching side button cutouts
    for sx in (-1, 1):
        for by in (10.0, -12.0):
            with Locations((sx * (W / 2.0 - WALL / 2.0), by, 1.4)):
                Box(WALL + 2.0, 12.6, 3.0, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_front.part, flip_x=True), os.path.join(OUT_DIR, "02_Enduro_FrontShell_PETG.stl"))

# 3. GNSS TOP CAP WITH HFR REDFACE POCKET (PETG Graphite, flipped face-down on Z=0, ZERO supports!)
red_solid, blk_solid, pocket_cut = make_redface_parts(diameter=11.8, thickness=0.60, clearance=0.15)
with BuildPart() as p_cap:
    p_cap.part = make_chamfered_prism(48.0, 17.5, 5.2, corner_chamfer=2.4, bottom_chamfer=0.0, top_chamfer=1.2)
    # Hollow underside for GNSS ceramic antenna + piezo clearance (wall 2.0mm, roof 1.8mm)
    with Locations((0, 0, -0.1)):
        Box(43.6, 13.2, 3.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    # Redface pocket on top face
    p_cap.part -= pocket_cut.translate((0.0, 0.0, 5.2 - 0.60))

export_and_verify_stl(place_on_bed(p_cap.part, flip_x=True), os.path.join(OUT_DIR, "02_Enduro_GNSS_Cap_PETG.stl"))

# 4. INTERNAL TOP SENSOR SHELF (PETG, flat on Z=0, ZERO supports)
with BuildPart() as p_shelf:
    Box(44.6, 12.2, 1.8, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # Wire pass-through slot
    with Locations((0, -4.5, -0.1)):
        Box(16.0, 3.2, 2.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_shelf.part), os.path.join(OUT_DIR, "02_Enduro_TopShelf_PETG.stl"))

# 5. OUTER ARMOR BUMPER (TPU 95A, 1-piece slip-on bumper with 0.30mm clearance, flat on Z=0, ZERO supports!)
with BuildPart() as p_bump:
    BW, BL, BH = 58.2, 84.2, 20.6
    p_bump.part = make_chamfered_prism(BW, BL, BH, corner_chamfer=5.2, bottom_chamfer=1.4, top_chamfer=1.4)
    # 4 reinforced corner bumper ribs
    for sx in (-1, 1):
        for sy in (-1, 1):
            with Locations((sx * 26.2, sy * 39.2, 1.4)):
                Box(6.8, 6.8, BH - 2.8, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # Through cavity with 0.30mm slip-fit clearance around 52.0 x 78.0 rigid shell
    inner_cut = make_chamfered_prism(W + 0.60, L + 0.60, BH + 2.0, corner_chamfer=CORNER_C, bottom_chamfer=0, top_chamfer=0)
    p_bump.part -= inner_cut.translate((0, 0, -1.0))
    # 4 side button cutouts
    for sx in (-1, 1):
        for by in (10.0, -12.0):
            with Locations((sx * (BW / 2.0 - 1.5), by, 10.2)):
                Box(6.0, 12.6, 6.8, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)
    # USB-C plug cutout on -Y
    with Locations((0, -BL / 2.0 + 1.5, 6.8)):
        Box(13.2, 6.0, 5.8, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_bump.part), os.path.join(OUT_DIR, "02_Enduro_ArmorBumper_TPU95A.stl"))

# 6. WATERPROOF GASKET (TPU 95A, flat on Z=0, ZERO supports)
with BuildPart() as p_gask:
    g_out = make_chamfered_prism(W + 0.4, L + 0.4, 1.8, corner_chamfer=CORNER_C, bottom_chamfer=0.25, top_chamfer=0.25)
    g_in = make_chamfered_prism(W - 4.4, L - 4.4, 2.2, corner_chamfer=CORNER_C - 1.5, bottom_chamfer=0, top_chamfer=0)
    p_gask.part = g_out - g_in.translate((0, 0, -0.2))
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, -0.2)):
            Cylinder(radius=1.6, height=2.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_gask.part), os.path.join(OUT_DIR, "02_Enduro_Gasket_TPU95A.stl"))

# 7. 4x RUGGED SIDE BUTTONS (TPU 95A, flat on Z=0, ZERO supports)
with BuildPart() as p_btns:
    for bx in (-16.0, -5.5, 5.5, 16.0):
        with Locations((bx, 0, 0.0)):
            Box(8.2, 13.6, 1.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        with Locations((bx, 0, 1.2)):
            Box(6.2, 11.8, 3.8, align=(Align.CENTER, Align.CENTER, Align.MIN))
        for ry in (-3.2, 0.0, 3.2):
            with Locations((bx, ry, 4.95)):
                Box(5.4, 1.0, 0.65, align=(Align.CENTER, Align.CENTER, Align.MIN))

export_and_verify_stl(place_on_bed(p_btns.part), os.path.join(OUT_DIR, "02_Enduro_Buttons_4x_TPU95A.stl"))

# 8. USB-C PLUG (TPU 95A, flat on Z=0, ZERO supports)
with BuildPart() as p_usbc:
    Box(12.5, 5.2, 1.6, align=(Align.CENTER, Align.CENTER, Align.MIN))
    with Locations((0, 0, 1.6)):
        Box(8.6, 2.8, 3.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

export_and_verify_stl(place_on_bed(p_usbc.part), os.path.join(OUT_DIR, "02_Enduro_USBC_Plug_TPU95A.stl"))

# 9. HFR REDFACE MULTI-COLOR INLAY PAIR (11.8mm, face-down on Z=0)
export_and_verify_stl(place_on_bed(red_solid, flip_x=True), os.path.join(OUT_DIR, "02_Enduro_Redface_Red_PETG.stl"))
export_and_verify_stl(place_on_bed(blk_solid, flip_x=True), os.path.join(OUT_DIR, "02_Enduro_Redface_Black_PETG.stl"))
print("Done 02_enduro_armor!")
