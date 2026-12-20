import math
import os
import sys
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)

from build123d import (
    BuildPart, Locations, Mode, Align, Axis,
    Box, Cylinder, chamfer,
)
from cad_common import (
    make_redface_parts, place_on_bed, export_and_verify_stl,
)

OUT_DIR = os.path.join(SCRIPT_DIR, "04_round_topcap")
os.makedirs(OUT_DIR, exist_ok=True)

R_OUT = 27.0
WALL = 2.6
BACK_H = 9.6
FRONT_H = 8.5
FLOOR_T = 2.4
TOP_T = 2.0
# 3 radial M2.5 screws at 120-deg intervals (r=21.8mm)
SCREW_PTS = [
    (21.8 * math.cos(math.radians(30)),  21.8 * math.sin(math.radians(30))),
    (21.8 * math.cos(math.radians(150)), 21.8 * math.sin(math.radians(150))),
    (21.8 * math.cos(math.radians(270)), 21.8 * math.sin(math.radians(270))),
]

print("=== Generating 04_round_topcap STLs ===")

# 1. BACK SHELL (PETG, bottom-down on Z=0, ZERO supports)
with BuildPart() as p_back:
    Cylinder(radius=R_OUT, height=BACK_H, align=(Align.CENTER, Align.CENTER, Align.MIN))
    bot_edges = p_back.edges().filter_by_position(Axis.Z, -0.01, 0.01)
    chamfer(bot_edges, length=1.6)

    # Hollow interior cavity
    with Locations((0, 0, FLOOR_T)):
        Cylinder(radius=R_OUT - WALL, height=BACK_H - FLOOR_T + 0.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 3 radial M2.5 screw bosses
    for sx, sy in SCREW_PTS:
        with Locations((sx, sy, FLOOR_T)):
            Cylinder(radius=3.0, height=BACK_H - FLOOR_T, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Central M6 stem-cap bolt boss (supports clamping load cleanly)
    with Locations((0, 0, FLOOR_T)):
        Cylinder(radius=7.0, height=3.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Central M6 bolt through-hole (Ø6.4mm) + internal countersunk head seat (Ø11.2 x 2.8mm)
    with Locations((0, 0, -0.1)):
        Cylinder(radius=3.2, height=FLOOR_T + 4.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    with Locations((0, 0, FLOOR_T + 0.6)):
        Cylinder(radius=5.6, height=3.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Bottom stem-cap registration recess (Ø35.4 x 0.8mm)
    with Locations((0, 0, -0.05)):
        Cylinder(radius=17.7, height=0.85, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 3 radial M2.5 through-holes + bottom counterbores
    for sx, sy in SCREW_PTS:
        with Locations((sx, sy, -0.1)):
            Cylinder(radius=1.40, height=BACK_H + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            Cylinder(radius=2.65, height=2.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Top perimeter gasket seat groove
    with Locations((0, 0, BACK_H - 0.6)):
        g_o = Cylinder(radius=R_OUT - 0.7, height=0.7, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.PRIVATE)
        g_i = Cylinder(radius=R_OUT - 2.0, height=0.9, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.PRIVATE)
    p_back.part -= (g_o - g_i)

    # 2 side button slots on +X wall (y = ±7.5)
    for by in (7.5, -7.5):
        with Locations((R_OUT - WALL / 2.0, by, BACK_H - 1.6)):
            Box(WALL + 3.0, 9.0, 3.6, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_back.part), os.path.join(OUT_DIR, "04_Round_BackShell_PETG.stl"))

# 2. KNURLED FRONT BEZEL WITH 6-O'CLOCK HFR REDFACE LUG (PETG, flipped face-down on Z=0, ZERO supports!)
red_solid, blk_solid, pocket_cut = make_redface_parts(diameter=8.8, thickness=0.60, clearance=0.15)
with BuildPart() as p_front:
    Cylinder(radius=R_OUT, height=FRONT_H, align=(Align.CENTER, Align.CENTER, Align.MIN))
    top_edges = p_front.edges().filter_by_position(Axis.Z, FRONT_H - 0.01, FRONT_H + 0.01)
    chamfer(top_edges, length=1.2)

    # 36 vertical knurling grip ribs around perimeter (skipping the 6-o'clock Redface lug zone)
    for i in range(36):
        ang = 2.0 * math.pi * i / 36.0
        # Skip angles near -90 deg (270 deg) where the Redface lug sits
        deg = (i * 10) % 360
        if 250 <= deg <= 290:
            continue
        rx = (R_OUT - 0.1) * math.cos(ang)
        ry = (R_OUT - 0.1) * math.sin(ang)
        rib = Box(1.2, 1.3, FRONT_H - 2.0, align=(Align.CENTER, Align.CENTER, Align.MIN))
        rib = rib.rotate(Axis.Z, deg).translate((rx, ry, 0.5))
        p_front.part += rib

    # Integrated 6-o'clock Redface badge boss at (0, -26.8), flush with top face (Z=FRONT_H)
    with Locations((0.0, -26.8, 0.0)):
        Cylinder(radius=6.0, height=FRONT_H, align=(Align.CENTER, Align.CENTER, Align.MIN))

    # Hollow interior cavity
    with Locations((0, 0, -0.1)):
        Cylinder(radius=R_OUT - WALL, height=FRONT_H - TOP_T + 0.1, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # Circular AMOLED glass stepped pocket (Ø45.2mm) + visible screen aperture (Ø43.2mm)
    with Locations((0, 0, FRONT_H - TOP_T - 0.05)):
        Cylinder(radius=22.6, height=1.05, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    with Locations((0, 0, FRONT_H - TOP_T - 0.5)):
        Cylinder(radius=21.6, height=TOP_T + 1.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # 3 radial M2.5 heat-set brass insert bosses (Ø6.0 OD, Ø3.6 ID x 4.8mm deep)
    for sx, sy in SCREW_PTS:
        with Locations((sx, sy, 0.0)):
            Cylinder(radius=3.0, height=FRONT_H - TOP_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
            Cylinder(radius=1.80, height=4.8, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    # HFR Redface 8.8mm pocket flush on top of 6-o'clock lug
    p_front.part -= pocket_cut.translate((0.0, -26.8, FRONT_H - 0.60))

    # Lower matching 2x side button cutouts
    for by in (7.5, -7.5):
        with Locations((R_OUT - WALL / 2.0, by, 1.4)):
            Box(WALL + 3.0, 9.0, 3.0, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_front.part, flip_x=True), os.path.join(OUT_DIR, "04_Round_FrontBezel_PETG.stl"))

# 3. INTERNAL SENSOR CARRIER DISC (PETG, flat on Z=0, ZERO supports)
with BuildPart() as p_carrier:
    Cylinder(radius=22.2, height=1.4, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # Clearances for 3 radial M2.5 bosses
    for sx, sy in SCREW_PTS:
        with Locations((sx, sy, -0.1)):
            Cylinder(radius=3.4, height=1.8, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    # Wire pass-through slot
    with Locations((0.0, 12.0, -0.1)):
        Box(14.0, 3.5, 1.8, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_carrier.part), os.path.join(OUT_DIR, "04_Round_SensorCarrier_PETG.stl"))

# 4. WATERPROOF GASKET RING (TPU 95A, flat on Z=0, ZERO supports)
with BuildPart() as p_gask:
    Cylinder(radius=R_OUT + 0.3, height=1.8, align=(Align.CENTER, Align.CENTER, Align.MIN))
    with Locations((0, 0, -0.1)):
        Cylinder(radius=R_OUT - 2.6, height=2.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    for sx, sy in SCREW_PTS:
        with Locations((sx, sy, -0.1)):
            Cylinder(radius=1.6, height=2.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

export_and_verify_stl(place_on_bed(p_gask.part), os.path.join(OUT_DIR, "04_Round_Gasket_TPU95A.stl"))

# 5. 2x SIDE BUTTONS (TPU 95A, flat on Z=0, ZERO supports)
with BuildPart() as p_btns:
    for bx in (-7.0, 7.0):
        with Locations((bx, 0, 0.0)):
            Box(7.2, 10.2, 1.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        with Locations((bx, 0, 1.2)):
            Box(4.8, 8.4, 3.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

export_and_verify_stl(place_on_bed(p_btns.part), os.path.join(OUT_DIR, "04_Round_Buttons_2x_TPU95A.stl"))

# 6. HFR REDFACE MULTI-COLOR INLAY PAIR (8.8mm, face-down on Z=0)
export_and_verify_stl(place_on_bed(red_solid, flip_x=True), os.path.join(OUT_DIR, "04_Round_Redface_Red_PETG.stl"))
export_and_verify_stl(place_on_bed(blk_solid, flip_x=True), os.path.join(OUT_DIR, "04_Round_Redface_Black_PETG.stl"))
print("Done 04_round_topcap!")
