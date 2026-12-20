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

OUT_DIR = os.path.join(SCRIPT_DIR, "03_ultraraid_lora")
os.makedirs(OUT_DIR, exist_ok=True)

W, L = 56.0, 104.0
CORNER_C = 4.5
WALL = 2.6
BACK_H = 10.5
FRONT_H = 10.0
FLOOR_T = 2.6
TOP_T = 2.0
CORNER_HOLES = [(-23.6, -47.4), (23.6, -47.4), (-23.6, 47.4), (23.6, 47.4)]

print("=== Generating 03_ultraraid_lora STLs ===")

# 1. BACK SHELL (PETG, bottom-down on Z=0, ZERO supports)
with BuildPart() as p_back:
    p_back.part = make_chamfered_prism(W, L, BACK_H, corner_chamfer=CORNER_C, bottom_chamfer=1.2, top_chamfer=0.0)

    # Integrated LoRa 868 MHz side fairing on -X side (y=-31.0), chamfered underside for support-free printing
    fairing = make_chamfered_prism(6.0, 34.0, BACK_H, corner_chamfer=1.8, bottom_chamfer=1.2, top_chamfer=0.0)
    p_back.part += fairing.translate((-W / 2.0 - 1.5, -31.0, 0.0))

    # Main hollow cavity
    cav = make_chamfered_prism(W - 2 * WALL, L - 2 * WALL, BACK_H - FLOOR_T + 0.2, corner_chamfer=CORNER_C - 1.4, bottom_chamfer=0, top_chamfer=0)
    p_back.part -= cav.translate((0, 0, FLOOR_T))

    # LoRa 868 MHz ceramic antenna pocket inside the -X fairing (5.2 x 27.0 mm, 0.3mm clearance)
    with Locations((-W / 2.0 + 1.2, -31.0, FLOOR_T)):
        Box(6.8, 27.0, BACK_H - FLOOR_T + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 4 corner screw bosses
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, FLOOR_T)):
            Cylinder(radius=3.2, height=BACK_H - FLOOR_T, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # RF Divider wall separating 4000mAh LiPo bay (+Y) from LoRa/GNSS/ANT+ bay (-Y)
    with Locations((0, -18.8, FLOOR_T)):
        Box(W - 2 * WALL - 0.4, 1.8, 6.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Garmin mount internal bosses (2x M2.5 inserts)
    for gy in (-1.0, 17.0):
        with Locations((0, gy, FLOOR_T)):
            Cylinder(radius=3.4, height=2.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # 4 corner M2.5 through-holes + bottom counterbores
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, -0.1)):
            Cylinder(radius=1.40, height=BACK_H + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            Cylinder(radius=2.70, height=2.1, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Garmin recess at y=+8.0 + 2x M2.5 insert holes
    with Locations((0, 8.0, -0.05)):
        Cylinder(radius=16.5, height=0.85, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    for gy in (-1.0, 17.0):
        with Locations((0, gy, -0.1)):
            Cylinder(radius=1.80, height=4.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Magnetic 4-pin pogo dock recess on bottom at y=-34.0
    with Locations((0, -34.0, -0.05)):
        Box(22.4, 8.8, 1.05, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    for px in (-4.5, -1.5, 1.5, 4.5):
        with Locations((px, -34.0, -0.1)):
            Cylinder(radius=0.95, height=FLOOR_T + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    for mx in (-8.5, 8.5):
        with Locations((mx, -34.0, -0.1)):
            Cylinder(radius=2.10, height=1.8, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Top gasket seat groove
    g_out = make_chamfered_prism(W - 1.2, L - 1.2, 0.7, corner_chamfer=CORNER_C - 0.6, bottom_chamfer=0, top_chamfer=0)
    g_in = make_chamfered_prism(W - 3.6, L - 3.6, 0.8, corner_chamfer=CORNER_C - 1.5, bottom_chamfer=0, top_chamfer=0)
    p_back.part -= (g_out - g_in).translate((0, 0, BACK_H - 0.6))

    # 3x Side button slots on +X wall (y=+26, +12, -2)
    for by in (26.0, 12.0, -2.0):
        with Locations((W / 2.0 - WALL / 2.0, by, BACK_H - 1.6)):
            Box(WALL + 2.0, 9.8, 3.6, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_back.part), os.path.join(OUT_DIR, "03_UltraRaid_BackShell_PETG.stl"))

# 2. FRONT SHELL WITH HFR REDFACE POCKET (PETG, flipped face-down on Z=0, ZERO supports)
red_solid, blk_solid, pocket_cut = make_redface_parts(diameter=15.0, thickness=0.60, clearance=0.15)
with BuildPart() as p_front:
    p_front.part = make_chamfered_prism(W, L, FRONT_H, corner_chamfer=CORNER_C, bottom_chamfer=0.0, top_chamfer=1.4)
    cav = make_chamfered_prism(W - 2 * WALL, L - 2 * WALL, FRONT_H - TOP_T + 0.1, corner_chamfer=CORNER_C - 1.4, bottom_chamfer=0, top_chamfer=0)
    p_front.part -= cav.translate((0, 0, -0.1))

    # Waveshare AMOLED glass pocket (44.8 x 61.6 mm) + visible screen window (38.2 x 50.8 mm) at y=+16.5
    with Locations((0, 16.5, FRONT_H - TOP_T - 0.05)):
        Box(44.8, 61.6, 1.05, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    with Locations((0, 16.5, FRONT_H - TOP_T - 0.5)):
        Box(38.2, 50.8, TOP_T + 1.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 4 corner M2.5 heat-set brass insert bosses
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, 0.0)):
            Cylinder(radius=3.2, height=FRONT_H - TOP_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
            Cylinder(radius=1.80, height=5.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # HFR Redface 15.0mm pocket on top face at (0, -31.0)
    p_front.part -= pocket_cut.translate((0.0, -31.0, FRONT_H - 0.60))

    # Lower matching 3x side button cutouts
    for by in (26.0, 12.0, -2.0):
        with Locations((W / 2.0 - WALL / 2.0, by, 1.4)):
            Box(WALL + 2.0, 9.8, 3.0, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_front.part, flip_x=True), os.path.join(OUT_DIR, "03_UltraRaid_FrontShell_PETG.stl"))

# 3. WATERPROOF GASKET (TPU 95A, flat on Z=0, ZERO supports)
with BuildPart() as p_gask:
    g_out = make_chamfered_prism(W + 0.4, L + 0.4, 1.8, corner_chamfer=CORNER_C, bottom_chamfer=0.25, top_chamfer=0.25)
    g_in = make_chamfered_prism(W - 4.4, L - 4.4, 2.2, corner_chamfer=CORNER_C - 1.6, bottom_chamfer=0, top_chamfer=0)
    p_gask.part = g_out - g_in.translate((0, 0, -0.2))
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, -0.2)):
            Cylinder(radius=1.6, height=2.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_gask.part), os.path.join(OUT_DIR, "03_UltraRaid_Gasket_TPU95A.stl"))

# 4. 3x SIDE BUTTONS (TPU 95A, flat on Z=0, ZERO supports)
with BuildPart() as p_btns:
    for bx in (-11.0, 0.0, 11.0):
        with Locations((bx, 0, 0.0)):
            Box(8.0, 11.2, 1.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        with Locations((bx, 0, 1.2)):
            Box(5.4, 9.2, 3.4, align=(Align.CENTER, Align.CENTER, Align.MIN))
        for ry in (-2.6, 0.0, 2.6):
            with Locations((bx, ry, 4.55)):
                Box(4.8, 0.9, 0.55, align=(Align.CENTER, Align.CENTER, Align.MIN))

export_and_verify_stl(place_on_bed(p_btns.part), os.path.join(OUT_DIR, "03_UltraRaid_Buttons_3x_TPU95A.stl"))

# 5. HFR REDFACE MULTI-COLOR INLAY PAIR (15.0mm, face-down on Z=0)
export_and_verify_stl(place_on_bed(red_solid, flip_x=True), os.path.join(OUT_DIR, "03_UltraRaid_Redface_Red_PETG.stl"))
export_and_verify_stl(place_on_bed(blk_solid, flip_x=True), os.path.join(OUT_DIR, "03_UltraRaid_Redface_Black_PETG.stl"))
print("Done 03_ultraraid_lora!")
