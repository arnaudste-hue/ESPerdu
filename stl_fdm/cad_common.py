import math
import os
import struct
from build123d import (
    BuildPart, BuildSketch, BuildLine, Locations, Location, Mode, Align, Axis, Plane,
    Box, Cylinder, Rectangle, Circle, Polygon, Polyline, ThreePointArc,
    extrude, chamfer, fillet, make_face, export_stl, Compound, Solid, Part,
)


def make_chamfered_rect_sketch(w, h, corner_chamfer=4.5):
    """2D octagon (rectangle with 45-deg corners) centered at origin — prints cleanly in FDM."""
    hw, hh = w / 2.0, h / 2.0
    c = min(corner_chamfer, hw * 0.45, hh * 0.45)
    pts = [
        (-hw + c, -hh),
        ( hw - c, -hh),
        ( hw,     -hh + c),
        ( hw,      hh - c),
        ( hw - c,  hh),
        (-hw + c,  hh),
        (-hw,      hh - c),
        (-hw,     -hh + c),
    ]
    with BuildSketch() as sk:
        Polygon(*pts, align=None)
    return sk.sketch


def make_chamfered_prism(w, h, z_height, corner_chamfer=4.5, bottom_chamfer=1.0, top_chamfer=1.0):
    """
    3D chamfered-corner prism from Z=0 to Z=z_height, with optional 45-deg bottom/top bevels.
    45-deg bevels print without sagging or support on FDM printers!
    """
    with BuildPart() as p:
        sk = make_chamfered_rect_sketch(w, h, corner_chamfer)
        extrude(sk, amount=z_height)
        if bottom_chamfer > 0:
            bot_edges = p.edges().filter_by_position(Axis.Z, -0.01, 0.01)
            chamfer(bot_edges, length=bottom_chamfer)
        if top_chamfer > 0:
            top_edges = p.edges().filter_by_position(Axis.Z, z_height - 0.01, z_height + 0.01)
            chamfer(top_edges, length=top_chamfer)
    return p.part


def make_redface_parts(diameter=14.5, thickness=0.60, clearance=0.15):
    """
    Builds watertight B-Rep solids for the HFR Redface multi-color FDM inlay (Z=0..thickness):
      - red_part: red PETG background disc with black features subtracted (zero overlap for AMS/MMU!)
      - black_part: outer black ring + two curved-U closed eyes + O mouth
      - pocket_cutter: cylindrical cutter (diameter + 2*clearance) to recess into FrontShell/Cap
    Oriented upright (+Y = top of eyes, -Y = mouth).
    """
    s = diameter / 14.5
    r_outer = 8.05 * s
    r_red = 7.10 * s

    # Black features solid (Z = 0 .. thickness)
    with BuildPart() as bp_blk:
        # Outer black ring
        with BuildSketch():
            Circle(r_outer)
            Circle(r_red - 0.05, mode=Mode.SUBTRACT)
        extrude(amount=thickness)

        # Mouth 'O' ring
        my = -2.10 * s
        with BuildSketch():
            with Locations((0.0, my)):
                Circle(2.60 * s)
                Circle(1.42 * s, mode=Mode.SUBTRACT)
        extrude(amount=thickness)

        # Two closed-U eyes (semicircular arcs facing down)
        for ex in (-2.75 * s, 2.75 * s):
            ey = 2.85 * s
            r_in = 1.12 * s
            r_out = 2.08 * s
            with BuildSketch():
                with BuildLine():
                    p1 = (ex - r_out, ey)
                    p2 = (ex, ey - r_out)
                    p3 = (ex + r_out, ey)
                    p4 = (ex + r_in, ey)
                    p5 = (ex, ey - r_in)
                    p6 = (ex - r_in, ey)
                    ThreePointArc(p1, p2, p3)
                    Polyline(p3, p4)
                    ThreePointArc(p4, p5, p6)
                    Polyline(p6, p1)
                make_face()
            extrude(amount=thickness)

    black_part = bp_blk.part

    # Red disc minus black features (clean zero-overlap multi-color print!)
    with BuildPart() as bp_red:
        with BuildSketch():
            Circle(r_red)
        extrude(amount=thickness)
    red_part = bp_red.part - black_part

    # Pocket cutter for shell (slightly oversized by clearance)
    with BuildPart() as bp_cut:
        with BuildSketch():
            Circle(r_outer + clearance)
        extrude(amount=thickness + 0.05)
    pocket_cutter = bp_cut.part

    return red_part, black_part, pocket_cutter


def place_on_bed(part, flip_x=False):
    """Orient part flat on Z=0 build plate (optionally flipped 180 deg around X for face-down printing)."""
    p = part
    if flip_x:
        p = p.rotate(Axis.X, 180)
    bb = p.bounding_box()
    p = p.translate((0.0, 0.0, -bb.min.Z))
    return p


def export_and_verify_stl(part, filepath, tolerance=0.02, angular_tolerance=0.15):
    """Export B-Rep part to binary STL and verify watertightness, Z=0 bed placement, and dimensions."""
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    bb = part.bounding_box()
    assert part.is_valid, f"Invalid B-Rep solid for {filepath}!"
    vol = part.volume
    assert vol > 0.0, f"Non-positive volume ({vol}) for {filepath}!"
    solids = list(part.solids())
    for idx, s in enumerate(solids):
        sbb = s.bounding_box()
        assert abs(sbb.min.Z) < 0.05, f"Floating solid #{idx} in {filepath}: z_min={sbb.min.Z:.3f}!"

    export_stl(part, filepath, tolerance=tolerance, angular_tolerance=angular_tolerance)

    # Verify binary STL header & triangle count
    with open(filepath, "rb") as f:
        f.read(80)
        tri_count = struct.unpack("<I", f.read(4))[0]
        expected_size = 84 + tri_count * 50
    actual_size = os.path.getsize(filepath)
    assert actual_size == expected_size, f"STL size mismatch for {filepath}: {actual_size} != {expected_size}"

    dx = bb.max.X - bb.min.X
    dy = bb.max.Y - bb.min.Y
    dz = bb.max.Z - bb.min.Z
    print(
        f"  [OK] {os.path.basename(filepath):34s} | "
        f"{dx:5.1f} x {dy:5.1f} x {dz:4.1f} mm | "
        f"Z=[{bb.min.Z:5.2f},{bb.max.Z:5.2f}] | "
        f"vol={vol:7.1f} mm3 | tris={tri_count}"
    )
    return dict(file=filepath, dims=(dx, dy, dz), z=(bb.min.Z, bb.max.Z), vol=vol, tris=tri_count)
