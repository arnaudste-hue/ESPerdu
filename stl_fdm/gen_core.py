"""
ESPerdu Core — Parametric FDM CAD Generator (0% supports, watertight B-Rep -> STL)
Generates all 3 hardware geometries (NO external TPU bumper):
  1. core_waveshare  : 52.0 x 83.0 x 20.5 mm (Waveshare 2.41" AMOLED)
  2. core_t4s3_pro   : 51.0 x 77.0 x 22.2 mm (LILYGO T4-S3 Pro / Backpack PTH 1.27mm, LiPo 504050)
  3. core_t4s3_qwiic : 51.0 x 81.0 x 21.5 mm (LILYGO T4-S3 Solderless Qwiic)

Shared mechanical features:
  - Rigid PETG/ASA 2-piece shell (4x M2.5/M3 corner screws + brass inserts)
  - 1.6 mm raised rigid screen bezel integrated into FrontShell
  - Internal TPU 95A perimeter gasket groove (1.2 x 1.2 mm, 25% compression)
  - Separate flat-printed Garmin quarter-turn mount (2x M3 + brass inserts),
    offset +6.0 mm toward -Y for 35 mm short MTB stems, with integrated leash eyelet
  - Top RF bay (+Y) with 1.6 mm PETG/ASA roof above u-blox M10 ceramic antenna
  - Ø1.0 mm barometer vent + Ø6.0 mm internal ePTFE hydrophobic membrane recess
  - 1.2 mm internal LiPo protection barrier (fits 704050 / 804050 2000-2500 mAh)
"""

import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, SCRIPT_DIR)

from build123d import (
    BuildPart, BuildSketch, Locations, Mode, Align, Axis,
    Box, Cylinder, Circle, extrude,
)
from cad_common import (
    make_chamfered_prism, place_on_bed, export_and_verify_stl,
)


def make_garmin_mount_with_leash():
    """
    Separate flat-printed Garmin quarter-turn mount (layers parallel to shear plane).
    Fixed by 2x M3 countersunk screws (spacing 20.0 mm along Y) + integrated leash eyelet at -Y.
    """
    with BuildPart() as p:
        # Base mounting flange (Ø33.0 x 2.6 mm)
        Cylinder(radius=16.5, height=2.6, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Quarter-turn central boss (Ø23.6 x 4.8 mm total from Z=0)
        Cylinder(radius=11.8, height=4.8, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Two opposing Garmin quarter-turn locking tabs along X (32.0 x 9.2 x 1.8 mm at top)
        with Locations((0.0, 0.0, 3.0)):
            Box(32.0, 9.2, 1.8, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Integrated lanyard / leash eyelet lug extending toward -Y
        with Locations((0.0, -18.5, 0.0)):
            Box(12.0, 10.0, 2.6, align=(Align.CENTER, Align.CENTER, Align.MIN))
            Cylinder(radius=6.0, height=2.6, align=(Align.CENTER, Align.CENTER, Align.MIN))
        # Leash hole (Ø4.4 mm)
        with Locations((0.0, -19.5, -0.1)):
            Cylinder(radius=2.2, height=3.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # 2x M3 countersunk mounting holes along Y (-10.0, +10.0)
        for gy in (-10.0, 10.0):
            with Locations((0.0, gy, -0.1)):
                Cylinder(radius=1.65, height=5.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            with Locations((0.0, gy, 2.8)):
                Cylinder(radius=3.1, height=2.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

    return place_on_bed(p.part, flip_x=False)


def make_gasket(w, l, corner_c):
    """Perimeter TPU 95A gasket (1.1 mm wide x 1.5 mm tall -> 25% compression in 1.2 mm groove)."""
    with BuildPart() as p:
        g_out = make_chamfered_prism(w - 1.5, l - 1.5, 1.5, corner_chamfer=corner_c - 0.7, bottom_chamfer=0, top_chamfer=0)
        g_in = make_chamfered_prism(w - 3.7, l - 3.7, 1.7, corner_chamfer=corner_c - 1.7, bottom_chamfer=0, top_chamfer=0)
        p.part = g_out - g_in.translate((0, 0, -0.1))
    return place_on_bed(p.part, flip_x=False)


def make_tpu_buttons(num_buttons=2):
    """Side TPU tactile buttons printed flat on Z=0."""
    with BuildPart() as p:
        for i in range(num_buttons):
            x_off = (i - (num_buttons - 1) / 2.0) * 14.0
            with Locations((x_off, 0.0, 0.0)):
                # Inner retention flange (11.6 x 5.2 x 1.2 mm)
                Box(11.6, 5.2, 1.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
                # Tactile nub protruding through shell wall (8.4 x 3.0 x 4.0 mm)
                Box(8.4, 3.0, 4.0, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return place_on_bed(p.part, flip_x=False)


def make_tpu_plug(plug_w=13.4, plug_h=4.6):
    """Captive waterproof TPU plug covering USB-C (+ MicroSD slot)."""
    with BuildPart() as p:
        # Outer sealing cap
        Box(plug_w + 3.0, plug_h + 2.6, 1.6, align=(Align.CENTER, Align.CENTER, Align.MIN))
        # Inner friction-fit boss
        Box(plug_w - 0.3, plug_h - 0.3, 4.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        # Captive retention tether tab
        with Locations(((plug_w + 3.0) / 2.0 + 3.5, 0.0, 0.0)):
            Box(8.0, 2.8, 1.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return place_on_bed(p.part, flip_x=False)


def make_lipo_barrier(w, wall, bay_len, wire_notches=False, baro_x=9.0):
    """1.2 mm thick PETG internal anti-puncture separator between PCB and LiPo 2500 mAh.
    When wire_notches=True (core_t4s3_pro), adds edge notches on +/-Y so:
      - -Y notch (14 x 5 mm): LiPo 504050 battery leads / MX1.25 connector pass freely
      - +Y right notch (10 x 5.5 mm @ baro_x): aligns with BMP280 air channel & GNSS M10 (J1) wires
      - +Y left notch (10 x 4.5 mm @ x=-10): Backpack J2 / piezo / button wire harness pass-through
    Full +/-X support ledge bearing and central anti-puncture zone remain 100% intact.
    """
    bw = w - 2 * wall - 1.0
    with BuildPart() as p:
        Box(bw, bay_len, 1.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
        if wire_notches:
            # -Y: LiPo battery lead / connector pass-through
            with Locations((0.0, -bay_len / 2.0 + 2.5, -0.1)):
                Box(14.0, 5.2, 1.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            # +Y (right, aligned with baro_x): BMP280 air channel + GNSS J1 wires
            with Locations((baro_x, bay_len / 2.0 - 2.75, -0.1)):
                Box(10.0, 5.7, 1.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            # +Y (left): Backpack J2 / piezo / button wires
            with Locations((-10.0, bay_len / 2.0 - 2.25, -0.1)):
                Box(10.0, 4.7, 1.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
    return place_on_bed(p.part, flip_x=False)


def generate_core_variant(
    out_subdir,
    prefix,
    w,
    l,
    back_h,
    front_h,
    pcb_w,
    pcb_l,
    pcb_y_center,
    rf_bay_y_rib,
    is_t4s3=False,
    is_qwiic=False,
    lipo_rail_h=0.0,
    barrier_ledge_z=None,
    baro_x_override=None,
    baro_air_channel=False,
):
    """Parametric builder for any ESPerdu Core hardware variant."""
    out_dir = os.path.join(SCRIPT_DIR, out_subdir)
    os.makedirs(out_dir, exist_ok=True)
    print(f"\n=== Generating {out_subdir} ({w:.1f} x {l:.1f} x {back_h + front_h:.1f} mm) ===")

    corner_c = 4.2
    wall = 2.6
    floor_t = 2.7
    top_t = 2.0
    bezel_h = 1.6  # Raised rigid protective bezel around AMOLED glass
    garmin_y_offset = -6.0  # +6.0 mm offset toward -Y for 35 mm short MTB stems

    cx_h = w / 2.0 - 4.4
    cy_h = l / 2.0 - 4.4
    corner_holes = [(-cx_h, -cy_h), (cx_h, -cy_h), (-cx_h, cy_h), (cx_h, cy_h)]

    # 1. BACK SHELL (prints bottom-down on Z=0, ZERO supports)
    with BuildPart() as p_back:
        p_back.part = make_chamfered_prism(w, l, back_h, corner_chamfer=corner_c, bottom_chamfer=1.2, top_chamfer=0.0)
        cav = make_chamfered_prism(
            w - 2 * wall, l - 2 * wall, back_h - floor_t + 0.2,
            corner_chamfer=corner_c - 1.2, bottom_chamfer=0.0, top_chamfer=0.0,
        )
        p_back.part -= cav.translate((0, 0, floor_t))

        # 4 corner screw bosses (M2.5/M3)
        for cx, cy in corner_holes:
            with Locations((cx, cy, floor_t)):
                Cylinder(radius=3.1, height=back_h - floor_t, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Internal divider rib separating LiPo bay from top RF/GNSS bay
        with Locations((0.0, rf_bay_y_rib, floor_t)):
            Box(w - 2 * wall - 0.4, 1.4, 5.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Internal LiPo barrier support ledges
        ledge_top_z = barrier_ledge_z if barrier_ledge_z is not None else (floor_t + 1.4)
        ledge_h = ledge_top_z - floor_t
        for sx in (-1, 1):
            with Locations((sx * (w / 2.0 - wall - 1.2), pcb_y_center, floor_t)):
                Box(2.2, min(pcb_l - 8.0, 44.0), ledge_h, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Flat internal LiPo support rails (keep LiPo >= 0.3 mm above Garmin M3 insert bosses)
        if lipo_rail_h > 0.0:
            for sx in (-1, 1):
                with Locations((sx * 12.0, pcb_y_center, floor_t)):
                    Box(3.0, min(pcb_l - 12.0, 44.0), lipo_rail_h, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Garmin mount internal brass-insert bosses (2x M3, offset -6.0 mm along Y)
        for dy in (-10.0, 10.0):
            with Locations((0.0, garmin_y_offset + dy, floor_t)):
                Cylinder(radius=3.8, height=2.2, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Qwiic-specific rigid QMI8658 IMU clamp cradle (zero foam, stepped pocket + 2x M2 bosses)
        if is_qwiic:
            imu_y = rf_bay_y_rib + 7.5
            with Locations((-11.0, imu_y, floor_t)):
                # Raised rigid shelf for QMI8658 Qwiic breakout (15 x 15 mm)
                Box(16.0, 14.0, 2.0, align=(Align.CENTER, Align.CENTER, Align.MIN))
            for mx in (-17.5, -4.5):
                with Locations((mx, imu_y, floor_t)):
                    Cylinder(radius=2.2, height=4.2, align=(Align.CENTER, Align.CENTER, Align.MIN))
                    Cylinder(radius=0.95, height=4.4, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

            # Compliant 3D-printed pusher boss aligned on +X wall to actuate T4-S3 BOOT (GPIO 0)
            with Locations((w / 2.0 - wall - 1.5, pcb_y_center - 16.0, floor_t)):
                Box(3.0, 8.0, 5.0, align=(Align.CENTER, Align.CENTER, Align.MIN))

        # Subtract 4 corner M2.5/M3 through-holes + bottom counterbores
        for cx, cy in corner_holes:
            with Locations((cx, cy, -0.1)):
                Cylinder(radius=1.45, height=back_h + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
                Cylinder(radius=2.75, height=2.1, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Garmin registration recess (Ø33.4 x 0.8 mm) + 2x M3 brass insert holes (Ø4.2 mm)
        with Locations((0.0, garmin_y_offset, -0.05)):
            Cylinder(radius=16.7, height=0.85, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
        for dy in (-10.0, 10.0):
            with Locations((0.0, garmin_y_offset + dy, -0.1)):
                Cylinder(radius=2.1, height=4.6, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Barometer Ø1.0 mm vent hole + Ø6.0 mm internal ePTFE membrane pocket (under BMP280 in RF bay)
        baro_x = baro_x_override if baro_x_override is not None else 12.5
        baro_y = rf_bay_y_rib + 7.5
        with Locations((baro_x, baro_y, -0.1)):
            Cylinder(radius=0.55, height=floor_t + 0.5, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
        with Locations((baro_x, baro_y, floor_t - 0.8)):
            Cylinder(radius=3.05, height=1.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Dedicated air channel through divider rib connecting ePTFE RF bay vent to Backpack BMP280 zone
        if baro_air_channel:
            with Locations((baro_x, rf_bay_y_rib, floor_t)):
                Box(6.0, 2.2, 5.6, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # T4-S3 internal 1.5 mm clearance pockets for BOOT/RST buttons & side battery switch
        if is_t4s3:
            with Locations((w / 2.0 - wall - 0.2, pcb_y_center - 16.0, back_h - 3.0)):
                Box(1.8, 14.0, 3.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)
            with Locations((-w / 2.0 + wall + 0.2, pcb_y_center - 12.0, back_h - 3.0)):
                Box(1.8, 12.0, 3.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Top perimeter TPU gasket groove (1.2 mm wide x 1.2 mm deep -> 25% compression)
        g_out = make_chamfered_prism(w - 1.4, l - 1.4, 1.3, corner_chamfer=corner_c - 0.7, bottom_chamfer=0, top_chamfer=0)
        g_in = make_chamfered_prism(w - 3.8, l - 3.8, 1.4, corner_chamfer=corner_c - 1.7, bottom_chamfer=0, top_chamfer=0)
        p_back.part -= (g_out - g_in).translate((0, 0, back_h - 1.2))

        # Side button cutouts (+X wall)
        btn_ys = (pcb_y_center + 8.0, pcb_y_center - 10.0) if not is_qwiic else (pcb_y_center - 16.0,)
        for by in btn_ys:
            with Locations((w / 2.0 - wall / 2.0, by, back_h - 2.0)):
                Box(wall + 2.0, 9.2, 3.6, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

        # USB-C (+ MicroSD on T4-S3) port cutout on -Y bottom wall
        port_w = 18.0 if is_t4s3 else 13.4
        with Locations((0.0, -l / 2.0 + wall / 2.0, back_h - 2.4)):
            Box(port_w, wall + 2.0, 4.6, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

    export_and_verify_stl(place_on_bed(p_back.part), os.path.join(out_dir, f"{prefix}_BackShell_PETG.stl"))

    # 2. FRONT SHELL (built assembled Z=0..front_h, then flipped face-down on Z=0 for 0% support!)
    #    Includes 1.6 mm raised rigid protective bezel around the AMOLED glass window.
    with BuildPart() as p_front:
        base_h = front_h - bezel_h
        p_front.part = make_chamfered_prism(w, l, front_h, corner_chamfer=corner_c, bottom_chamfer=0.0, top_chamfer=1.2)

        # Hollow interior cavity from Z=0 to Z = base_h - top_t
        cav = make_chamfered_prism(
            w - 2 * wall, l - 2 * wall, base_h - top_t + 0.1,
            corner_chamfer=corner_c - 1.2, bottom_chamfer=0, top_chamfer=0,
        )
        p_front.part -= cav.translate((0, 0, -0.1))

        # Recessed AMOLED bezel well (creates 1.6 mm protective raised rim around the display!)
        with Locations((0.0, pcb_y_center, base_h)):
            Box(41.4, 54.0, bezel_h + 0.2, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Internal stepped seat for AMOLED glass + PCB
        with Locations((0.0, pcb_y_center, base_h - top_t - 0.05)):
            Box(pcb_w + 0.4, pcb_l + 0.4, 1.05, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Visible AMOLED active window cutout (38.2 x 50.8 mm)
        with Locations((0.0, pcb_y_center, base_h - top_t - 0.5)):
            Box(38.2, 50.8, top_t + bezel_h + 1.0, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Top RF bay (+Y) ceiling thinned to 1.6 mm PETG/ASA directly over M10 ceramic antenna
        rf_y_center = (rf_bay_y_rib + l / 2.0 - wall) / 2.0
        rf_len = max(12.0, (l / 2.0 - wall) - rf_bay_y_rib - 1.4)
        with Locations((0.0, rf_y_center, base_h - top_t - 0.1)):
            Box(w - 2 * wall - 1.0, rf_len, front_h - 1.6 - (base_h - top_t) + 0.1,
                align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # 4 corner M2.5/M3 brass heat-set insert bosses
        for cx, cy in corner_holes:
            with Locations((cx, cy, 0.0)):
                Cylinder(radius=3.1, height=base_h - top_t, align=(Align.CENTER, Align.CENTER, Align.MIN))
                Cylinder(radius=1.85, height=4.8, align=(Align.CENTER, Align.CENTER, Align.MIN), mode=Mode.SUBTRACT)

        # Matching lower edge cutouts for side buttons
        for by in btn_ys:
            with Locations((w / 2.0 - wall / 2.0, by, 1.2)):
                Box(wall + 2.0, 9.2, 2.6, align=(Align.CENTER, Align.CENTER, Align.CENTER), mode=Mode.SUBTRACT)

    export_and_verify_stl(place_on_bed(p_front.part, flip_x=True), os.path.join(out_dir, f"{prefix}_FrontShell_PETG.stl"))

    # 3. SEPARATE FLAT-PRINTED GARMIN QUARTER-TURN MOUNT + LEASH EYELET
    export_and_verify_stl(make_garmin_mount_with_leash(), os.path.join(out_dir, f"{prefix}_GarminMount_PETG.stl"))

    # 4. INTERNAL 1.2 mm LIPO PROTECTION BARRIER
    baro_x = baro_x_override if baro_x_override is not None else 12.5
    export_and_verify_stl(
        make_lipo_barrier(
            w,
            wall,
            min(pcb_l - 4.0, 52.0),
            wire_notches=(is_t4s3 and not is_qwiic),
            baro_x=baro_x,
        ),
        os.path.join(out_dir, f"{prefix}_LiPoBarrier_PETG.stl"),
    )

    # 5. TPU 95A GASKET, BUTTONS & CAPTIVE USB-C/SD PLUG
    export_and_verify_stl(make_gasket(w, l, corner_c), os.path.join(out_dir, f"{prefix}_Gasket_TPU.stl"))
    if not is_qwiic:
        export_and_verify_stl(make_tpu_buttons(2), os.path.join(out_dir, f"{prefix}_Buttons_TPU.stl"))
    export_and_verify_stl(make_tpu_plug(port_w, 4.6), os.path.join(out_dir, f"{prefix}_Plug_TPU.stl"))


if __name__ == "__main__":
    # 1. ESPerdu Core — Option W (Waveshare 2.41"): 52.0 x 83.0 x 20.5 mm
    generate_core_variant(
        out_subdir="core_waveshare",
        prefix="Core_Waveshare",
        w=52.0,
        l=83.0,
        back_h=10.9,
        front_h=9.6,
        pcb_w=44.7,
        pcb_l=61.6,
        pcb_y_center=-7.5,
        rf_bay_y_rib=24.0,
        is_t4s3=False,
        is_qwiic=False,
    )

    # 2. ESPerdu Core — Option T4-S3 Pro (Soldered / Backpack, LiPo 504050): 51.0 x 77.0 x 22.2 mm
    #    Z stack-up (all clearances >= 0.3 mm):
    #      Floor: 0.0..2.7 | Garmin M3 bosses: 2.7..4.9 | LiPo rails: 2.7..5.2 (+0.30 over bosses)
    #      LiPo 504050 (5.0 mm): 5.2..10.2 | Barrier ledges: top at 10.5 (+0.30 over LiPo)
    #      LiPoBarrier (1.2 mm): 10.5..11.7 | Backpack (2.0 mm): 12.1..14.1 (+0.40 over barrier)
    #      T4-S3 (5.5 mm): 14.1..19.6 (seat at back_h + 6.6 = 19.6) | FrontShell top bezel: 22.2
    generate_core_variant(
        out_subdir="core_t4s3_pro",
        prefix="Core_T4S3_Pro",
        w=51.0,
        l=77.0,
        back_h=13.0,
        front_h=9.2,
        pcb_w=44.0,
        pcb_l=56.0,
        pcb_y_center=-7.5,
        rf_bay_y_rib=21.2,
        is_t4s3=True,
        is_qwiic=False,
        lipo_rail_h=2.5,
        barrier_ledge_z=10.5,
        baro_x_override=9.0,
        baro_air_channel=True,
    )

    # 3. ESPerdu Core — Option T4-S3 Qwiic (Solderless): 51.0 x 81.0 x 21.5 mm
    generate_core_variant(
        out_subdir="core_t4s3_qwiic",
        prefix="Core_T4S3_Qwiic",
        w=51.0,
        l=81.0,
        back_h=12.3,
        front_h=9.2,
        pcb_w=44.0,
        pcb_l=56.0,
        pcb_y_center=-9.0,
        rf_bay_y_rib=20.0,
        is_t4s3=True,
        is_qwiic=True,
    )

    print("\n=== ALL ESPerdu Core STLs generated & verified watertight! ===")
