import os
import sys
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)

from build123d import (
    BuildPart, BuildSketch, Locations, Mode, Align, Axis, Plane,
    Box, Cylinder, Rectangle, Circle, extrude, chamfer,
)
from cad_common import (
    make_chamfered_rect_sketch, make_chamfered_prism, make_redface_parts,
    place_on_bed, export_and_verify_stl,
)

OUT_DIR = os.path.join(SCRIPT_DIR, "01_slim_hfr")
os.makedirs(OUT_DIR, exist_ok=True)

# === ESPerdu Slim HFR Parametric Dimensions (mm) ===
W, L = 54.0, 92.0
CORNER_C = 5.0
WALL = 2.6
BACK_H = 8.0
FRONT_H = 10.0
FLOOR_T = 2.4
TOP_T = 2.0
CORNER_HOLES = [(-21.8, -40.8), (21.8, -40.8), (-21.8, 40.8), (21.8, 40.8)]

print("=== Generating 01_slim_hfr STLs ===")

# 1. BACK SHELL (prints bottom-down on Z=0, ZERO supports)
with BuildPart() as p_back:
    # Outer shell with 45-deg bottom chamfer (print-friendly, no elephant foot)
    outer = make_chamfered_prism(W, L, BACK_H, corner_chamfer=CORNER_C, bottom_chamfer=1.2, top_chamfer=0.0)
    p_back.part = outer

    # Hollow interior cavity (from Z=FLOOR_T to Z=BACK_H)
    cav = make_chamfered_prism(W - 2 * WALL, L - 2 * WALL, BACK_H - FLOOR_T + 0.2, corner_chamfer=CORNER_C - 1.5, bottom_chamfer=0.0, top_chamfer=0.0)
    p_back.part -= cav.translate((0, 0, FLOOR_T))

    # Add 4 corner screw bosses inside cavity
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, FLOOR_T)):
            Cylinder(radius=3.2, height=BACK_H - FLOOR_T, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Integrated chin divider rib separating LiPo bay from GNSS/Baro/Piezo chin bay
    with Locations((0, -24.5, FLOOR_T)):
        Box(W - 2 * WALL - 0.4, 1.6, 4.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Integrated Garmin mount internal boss pad (for 2x M2.5 heat-set inserts)
    for gy in (-8.0, 12.0):
        with Locations((0, gy, FLOOR_T)):
            Cylinder(radius=3.4, height=2.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Subtract 4 corner M2.5 through-holes (2.8mm) + bottom counterbores (5.4mm x 2.0mm)
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, -0.1)):
            Cylinder(radius=1.40, height=BACK_H + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            Cylinder(radius=2.70, height=2.1, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Garmin Edge repair tab shallow registration recess (Ø34.2 x 0.8mm) + 2x M2.5 brass insert holes (Ø3.6mm)
    with Locations((0, 2.0, -0.05)):
        Cylinder(radius=17.1, height=0.85, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    for gy in (-8.0, 12.0):
        with Locations((0, gy, -0.1)):
            Cylinder(radius=1.80, height=4.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Barometer ePTFE vent hole under BMP280 (y=-36.5, x=6.8)
    with Locations((6.8, -36.5, -0.1)):
        Cylinder(radius=0.85, height=FLOOR_T + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Top perimeter gasket seat groove (0.6mm deep x 1.2mm wide)
    g_out = make_chamfered_prism(W - 1.4, L - 1.4, 0.7, corner_chamfer=CORNER_C - 0.7, bottom_chamfer=0, top_chamfer=0)
    g_in = make_chamfered_prism(W - 3.8, L - 3.8, 0.8, corner_chamfer=CORNER_C - 1.7, bottom_chamfer=0, top_chamfer=0)
    p_back.part -= (g_out - g_in).translate((0, 0, BACK_H - 0.6))

    # 2x Side TPU button cutouts on +X wall (y=+19.5, +6.0), 0.3mm clearance
    for by in (19.5, 6.0):
        with Locations((W / 2.0 - WALL / 2.0, by, BACK_H - 1.6)):
            Box(WALL + 2.0, 9.0, 3.6, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

    # USB-C plug cutout on +Y wall (0.3mm clearance)
    with Locations((0.0, L / 2.0 - WALL / 2.0, BACK_H - 1.8)):
        Box(12.4, WALL + 2.0, 3.8, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

back_shell = place_on_bed(p_back.part, flip_x=False)
export_and_verify_stl(back_shell, os.path.join(OUT_DIR, "01_Slim_BackShell_PETG.stl"))

# 2. FRONT SHELL (built assembled Z=0..FRONT_H, then FLIPPED FACE-DOWN on Z=0 for zero-support printing!)
red_solid, blk_solid, pocket_cut = make_redface_parts(diameter=14.5, thickness=0.60, clearance=0.15)

with BuildPart() as p_front:
    outer = make_chamfered_prism(W, L, FRONT_H, corner_chamfer=CORNER_C, bottom_chamfer=0.0, top_chamfer=1.4)
    p_front.part = outer

    # Hollow interior cavity from Z=0 to Z=FRONT_H - TOP_T
    cav = make_chamfered_prism(W - 2 * WALL, L - 2 * WALL, FRONT_H - TOP_T + 0.1, corner_chamfer=CORNER_C - 1.5, bottom_chamfer=0, top_chamfer=0)
    p_front.part -= cav.translate((0, 0, -0.1))

    # Internal stepped seat for Waveshare AMOLED glass (45.0 x 61.8 mm, 1.0mm deeper into top wall)
    with Locations((0, 12.6, FRONT_H - TOP_T - 0.05)):
        Box(45.0, 61.8, 1.05, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # AMOLED visible screen cutout (38.2 x 50.6 mm) with 45-deg bezel chamfer
    with Locations((0, 12.6, FRONT_H - TOP_T - 0.5)):
        Box(38.2, 50.6, TOP_T + 1.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 4 corner M2.5 heat-set brass insert bosses (Ø6.4 OD, Ø3.6 ID x 5.2mm deep)
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, 0.0)):
            Cylinder(radius=3.2, height=FRONT_H - TOP_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
            Cylinder(radius=1.80, height=5.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # HFR Redface 0.60mm recessed pocket on top face at (0, -29.2)
    p_front.part -= pocket_cut.translate((0.0, -29.2, FRONT_H - 0.60))

    # Matching side button & USB-C cutouts on lower edge
    for by in (19.5, 6.0):
        with Locations((W / 2.0 - WALL / 2.0, by, 1.4)):
            Box(WALL + 2.0, 9.0, 3.0, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)
    with Locations((0.0, L / 2.0 - WALL / 2.0, 1.4)):
        Box(12.4, WALL + 2.0, 3.0, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

# Flip face-down on Z=0 so the front face + Redface pocket print directly on PEI bed with ZERO supports!
front_shell_bed = place_on_bed(p_front.part, flip_x=True)
export_and_verify_stl(front_shell_bed, os.path.join(OUT_DIR, "01_Slim_FrontShell_PETG.stl"))

# 3. TPU GASKET (prints flat on Z=0, ZERO supports)
with BuildPart() as p_gasket:
    g_outer = make_chamfered_prism(W + 0.3, L + 0.3, 1.8, corner_chamfer=CORNER_C, bottom_chamfer=0.25, top_chamfer=0.25)
    g_inner = make_chamfered_prism(W - 4.4, L - 4.4, 2.2, corner_chamfer=CORNER_C - 1.8, bottom_chamfer=0, top_chamfer=0)
    p_gasket.part = g_outer - g_inner.translate((0, 0, -0.2))
    # Clearance cutouts for 4 corner M2.5 screws
    for cx, cy in CORNER_HOLES:
        with Locations((cx, cy, -0.2)):
            Cylinder(radius=1.6, height=2.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

gasket = place_on_bed(p_gasket.part)
export_and_verify_stl(gasket, os.path.join(OUT_DIR, "01_Slim_Gasket_TPU95A.stl"))

# 4. TPU SIDE BUTTONS (2x waterproof flanged button caps, flat on Z=0, ZERO supports)
with BuildPart() as p_btns:
    for bx in (-8.0, 8.0):
        # Internal retention flange (10.4 x 7.0 x 1.2mm) printed flat on bed
        with Locations((bx, 0, 0.0)):
            Box(10.4, 7.0, 1.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        # External ribbed button plunger (8.4 x 5.0 x 3.2mm) stacked cleanly on Z=1.2
        with Locations((bx, 0, 1.2)):
            Box(8.4, 5.0, 3.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        # Tactile grip ribs fused cleanly on Z=4.4
        for rx in (-2.4, 0.0, 2.4):
            with Locations((bx + rx, 0, 4.35)):
                Box(0.9, 4.4, 0.55, align=(Align.CENTER, Align.CENTER, Align.MIN))

btns = place_on_bed(p_btns.part)
export_and_verify_stl(btns, os.path.join(OUT_DIR, "01_Slim_Buttons_2x_TPU95A.stl"))

# 5. TPU USB-C WATERPROOF PLUG (flat on Z=0, ZERO supports)
with BuildPart() as p_usbc:
    # Outer dust cap (11.8 x 5.2 x 1.6mm) flat on bed
    Box(11.8, 5.2, 1.6, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # Inner friction plug entering USB-C slot (8.4 x 2.8 x 3.0mm)
    with Locations((0, 0, 1.6)):
        Box(8.4, 2.8, 3.0, align=(Align.CENTER, Align.CENTER, Align.MIN))

usbc_plug = place_on_bed(p_usbc.part)
export_and_verify_stl(usbc_plug, os.path.join(OUT_DIR, "01_Slim_USBC_Plug_TPU95A.stl"))

# 6. HFR REDFACE MULTI-COLOR INLAY PAIR (flipped face-down on Z=0 to match FrontShell!)
red_bed = place_on_bed(red_solid, flip_x=True)
blk_bed = place_on_bed(blk_solid, flip_x=True)
export_and_verify_stl(red_bed, os.path.join(OUT_DIR, "01_Slim_Redface_Red_PETG.stl"))
export_and_verify_stl(blk_bed, os.path.join(OUT_DIR, "01_Slim_Redface_Black_PETG.stl"))
print("Done 01_slim_hfr!")
