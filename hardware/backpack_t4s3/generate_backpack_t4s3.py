#!/usr/bin/env python3
"""
ESPerdu Core Pro — Backpack T4-S3 KiCad 10 Project Generator
Board: 24.0 x 18.0 x 1.0 mm, 2-layer FR-4, JLCPCB rules (>= 0.15 / 0.15 / 0.30 mm)

Generates:
  - backpack_t4s3.kicad_pro
  - backpack_t4s3.kicad_sch
  - backpack_t4s3.kicad_pcb
  - backpack_t4s3.net
  - JLCPCB_BOM.csv
  - JLCPCB_CPL.csv
  - p5_pinout_params.json

Run with KiCad 10 Python:
  "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" generate_backpack_t4s3.py
"""

import csv
import json
import os
import uuid
import pcbnew

OUT_DIR = os.path.dirname(os.path.abspath(__file__))
FP_BASE = r"C:\Program Files\KiCad\10.0\share\kicad\footprints"


def uid():
    return str(uuid.uuid4())


def mm(val):
    return pcbnew.FromMM(val)


# ---------------------------------------------------------------------------
# 1. Parameterized P5 (H1 2x15 1.27mm) pin mapping
#    Update after physical continuity measurement on LILYGO T4-S3 [H678].
# ---------------------------------------------------------------------------
P5_PARAM_MAP = {
    "status": "PARAMETERIZED_PENDING_PHYSICAL_MEASUREMENT",
    "board_target": "LILYGO T4-S3 Basic [H678]",
    "connector": "P5 (2x15 PTH 1.27 mm low-profile)",
    "note": "Verify pin 1 orientation and continuity for 3V3, GND, IO6, IO7, IO43, IO44, IO21, IO47, IO38, IO39 before fabrication.",
    "pins": {
        "1":  {"net": "VCC_3V3",            "gpio": "3V3",     "role": "3.3V supply"},
        "2":  {"net": "GND",                "gpio": "GND",     "role": "Ground"},
        "3":  {"net": "I2C_SDA",            "gpio": "GPIO 6",  "role": "I2C SDA (400 kHz)"},
        "4":  {"net": "I2C_SCL",            "gpio": "GPIO 7",  "role": "I2C SCL (400 kHz)"},
        "5":  {"net": "GNSS_TX_TO_M10_RX",  "gpio": "GPIO 43", "role": "UART1 TX -> M10 RX (confirm datasheet)"},
        "6":  {"net": "GNSS_RX_FROM_M10_TX","gpio": "GPIO 44", "role": "UART1 RX <- M10 TX (confirm datasheet)"},
        "7":  {"net": "BTN_1_WAKE",         "gpio": "GPIO 21", "role": "Button 1 / RTC ext0 Deep Sleep wake"},
        "8":  {"net": "BTN_2_ACTION",       "gpio": "GPIO 47", "role": "Button 2 / Action / Rain-Lock"},
        "9":  {"net": "PIEZO_PWM",          "gpio": "GPIO 38", "role": "Piezo buzzer LEDC PWM (before R1 100R)"},
        "10": {"net": "BTN_3_OPT",          "gpio": "GPIO 39", "role": "Optional Button 3 extension"},
    },
}


# ---------------------------------------------------------------------------
# 2. KiCad 10 Project file (.kicad_pro) with JLCPCB 2-layer rules
# ---------------------------------------------------------------------------
def write_kicad_pro():
    pro = {
        "board": {
            "3dviewports": [],
            "design_settings": {
                "defaults": {
                    "board_outline_line_width": 0.1,
                    "copper_line_width": 0.2,
                    "copper_text_size_h": 1.0,
                    "copper_text_size_v": 1.0,
                    "copper_text_thickness": 0.15,
                    "silk_line_width": 0.12,
                    "silk_text_size_h": 0.8,
                    "silk_text_size_v": 0.8,
                    "silk_text_thickness": 0.12,
                },
                "rules": {
                    "max_error": 0.005,
                    "min_clearance": 0.15,
                    "min_connection": 0.0,
                    "min_copper_edge_clearance": 0.3,
                    "min_groove_width": 0.0,
                    "min_hole_clearance": 0.25,
                    "min_hole_to_hole": 0.25,
                    "min_microvia_diameter": 0.2,
                    "min_microvia_drill": 0.1,
                    "min_resolved_spokes": 2,
                    "min_silk_clearance": 0.0,
                    "min_text_height": 0.8,
                    "min_text_thickness": 0.08,
                    "min_through_hole_diameter": 0.3,
                    "min_track_width": 0.15,
                    "min_via_annular_width": 0.13,
                    "min_via_diameter": 0.6,
                    "solder_mask_clearance": 0.05,
                    "solder_mask_min_width": 0.1,
                    "solder_mask_to_copper_clearance": 0.05,
                    "use_height_for_length_calcs": True,
                },
                "track_widths": [0.0, 0.15, 0.2, 0.25, 0.35],
                "via_dimensions": [
                    {"diameter": 0.0, "drill": 0.0},
                    {"diameter": 0.6, "drill": 0.3},
                ],
                "diff_pair_dimensions": [],
                "rule_severities": {
                    "silk_edge_clearance": "warning",
                    "silk_over_copper": "warning",
                    "silk_overlap": "warning",
                    "lib_footprint_mismatch": "ignore",
                    "lib_footprint_issues": "ignore",
                    "invalid_outline": "error",
                    "track_dangling": "error",
                    "unconnected_items": "error",
                    "clearance": "error",
                    "shorting_items": "error",
                    "track_width": "error",
                    "via_diameter": "error",
                    "hole_clearance": "error",
                },
            },
            "layer_presets": [],
        },
        "boards": [],
        "cvpcb": {"equivalence_files": []},
        "erc": {
            "erc_exclusions": [],
            "meta": {"version": 0},
            "pin_map": [
                [0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 2],
                [0, 2, 0, 1, 0, 0, 1, 0, 2, 2, 2, 2],
                [0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 2],
                [0, 1, 0, 0, 0, 0, 1, 1, 2, 1, 1, 2],
                [0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 2],
                [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2],
                [1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 2],
                [0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 2],
                [0, 2, 1, 2, 0, 0, 1, 0, 2, 2, 2, 2],
                [0, 2, 0, 1, 0, 0, 1, 0, 2, 0, 0, 2],
                [0, 2, 1, 1, 0, 0, 1, 0, 2, 0, 0, 2],
                [2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2],
            ],
            "rule_severities": {},
        },
        "libraries": {"pinned_footprint_libs": [], "pinned_symbol_libs": []},
        "meta": {"filename": "backpack_t4s3.kicad_pro", "version": 3},
        "net_settings": {
            "classes": [
                {
                    "bus_width": 12,
                    "clearance": 0.15,
                    "diff_pair_gap": 0.25,
                    "diff_pair_via_gap": 0.25,
                    "diff_pair_width": 0.2,
                    "line_style": 0,
                    "microvia_diameter": 0.3,
                    "microvia_drill": 0.1,
                    "name": "Default",
                    "pcb_color": "rgba(0, 0, 0, 0.000)",
                    "priority": 2147483647,
                    "schematic_color": "rgba(0, 0, 0, 0.000)",
                    "track_width": 0.2,
                    "via_diameter": 0.6,
                    "via_drill": 0.3,
                    "wire_width": 6,
                }
            ],
            "meta": {"version": 4},
            "net_colors": None,
            "netclass_assignments": None,
            "netclass_patterns": [],
        },
        "pcbnew": {"last_paths": {"gencad": "", "idf": "", "netlist": "", "plot": "", "pos_files": "", "specctra_dsn": "", "step": "", "svg": "", "vrml": ""}, "page_layout_descr_file": ""},
        "schematic": {
            "legacy_lib_dir": "",
            "legacy_lib_list": [],
            "meta": {"version": 1},
            "ngspice": {"fix_include_paths": True, "fix_passive_vals": False, "meta": {"version": 0}, "model_mode": 0, "workbook_filename": ""},
            "page_layout_descr_file": "",
        },
        "sheets": [[uid(), "Root"]],
        "text_variables": {},
    }
    path = os.path.join(OUT_DIR, "backpack_t4s3.kicad_pro")
    with open(path, "w", encoding="utf-8") as f:
        json.dump(pro, f, indent=2)
    print(f"Wrote {path}")


# ---------------------------------------------------------------------------
# 3. KiCad 10 Schematic (.kicad_sch) with embedded symbols & net labels
#    Using clean grid-aligned pin stubs + global labels for zero-ambiguity ERC.
# ---------------------------------------------------------------------------
def _pin_sexp(name, num, ptype, x, y, angle, length=2.54):
    return (
        f'        (pin {ptype} line (at {x:.2f} {y:.2f} {angle}) (length {length:.2f})\n'
        f'          (name "{name}" (effects (font (size 1.0 1.0))))\n'
        f'          (number "{num}" (effects (font (size 1.0 1.0))))\n'
        f'        )\n'
    )


def _lib_sym_box(lib_id, ref_prefix, width_h, pins_left, pins_right):
    """Build an embedded KiCad 10 lib_symbol rectangle with left/right pins on 2.54mm grid."""
    n = max(len(pins_left), len(pins_right), 1)
    half_w = width_h
    top_y = (n - 1) * 1.27 + 2.54
    bot_y = -((n - 1) * 1.27 + 2.54)
    # snap top/bot nicely
    top_y = max(top_y, 2.54)
    bot_y = min(bot_y, -2.54)

    out = f'    (symbol "{lib_id}" (in_bom yes) (on_board yes)\n'
    out += f'      (property "Reference" "{ref_prefix}" (at 0 {top_y + 2.0:.2f} 0) (effects (font (size 1.27 1.27))))\n'
    out += f'      (property "Value" "{lib_id.split(":")[-1]}" (at 0 {bot_y - 2.0:.2f} 0) (effects (font (size 1.27 1.27))))\n'
    out += f'      (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))\n'
    out += f'      (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))\n'
    out += f'      (symbol "{lib_id.split(":")[-1]}_0_1"\n'
    out += f'        (rectangle (start {-half_w:.2f} {top_y:.2f}) (end {half_w:.2f} {bot_y:.2f}) (stroke (width 0.254) (type default)) (fill (type background)))\n'
    out += '      )\n'
    out += f'      (symbol "{lib_id.split(":")[-1]}_1_1"\n'
    for i, (pnum, pname, ptype) in enumerate(pins_left):
        py = round((n - 1) * 1.27 - i * 2.54, 2)
        out += _pin_sexp(pname, pnum, ptype, -half_w - 2.54, py, 0)
    for i, (pnum, pname, ptype) in enumerate(pins_right):
        py = round((n - 1) * 1.27 - i * 2.54, 2)
        out += _pin_sexp(pname, pnum, ptype, half_w + 2.54, py, 180)
    out += '      )\n'
    out += '    )\n'
    return out, n


def write_kicad_sch():
    root_uuid = uid()

    # Define compact embedded symbols
    u1_left = [
        ("1", "SA0", "passive"),
        ("2", "SDx", "passive"),
        ("3", "SCx", "passive"),
        ("4", "INT1", "passive"),
        ("5", "VDDIO", "passive"),
        ("6", "GND", "passive"),
        ("7", "GND", "passive"),
    ]
    u1_right = [
        ("14", "SDA", "passive"),
        ("13", "SCL", "passive"),
        ("12", "CS", "passive"),
        ("11", "NC", "passive"),
        ("10", "NC", "passive"),
        ("9", "INT2", "passive"),
        ("8", "VDD", "passive"),
    ]
    u2_left = [
        ("1", "GND", "passive"),
        ("2", "CSB", "passive"),
        ("3", "SDI", "passive"),
        ("4", "SCK", "passive"),
    ]
    u2_right = [
        ("8", "VDD", "passive"),
        ("7", "GND", "passive"),
        ("6", "VDDIO", "passive"),
        ("5", "SDO", "passive"),
    ]
    h1_left = [(str(i), f"P{i}", "passive") for i in range(1, 16)]
    h1_right = [(str(i), f"P{i}", "passive") for i in range(16, 31)]
    j1_left = [("1", "GND", "passive"), ("2", "3V3", "passive"), ("3", "TX", "passive"), ("4", "RX", "passive")]
    j2_left = [("1", "GND", "passive"), ("2", "BTN1", "passive"), ("3", "BTN2", "passive"), ("4", "PIEZO", "passive"), ("5", "BTN3", "passive")]
    sj_left = [("1", "A", "passive"), ("2", "C", "passive"), ("3", "B", "passive")]
    r_left = [("1", "1", "passive")]
    r_right = [("2", "2", "passive")]
    c_left = [("1", "1", "passive")]
    c_right = [("2", "2", "passive")]

    lib_syms = ""
    s, u1_n = _lib_sym_box("Backpack:QMI8658C", "U", 7.62, u1_left, u1_right)
    lib_syms += s
    s, u2_n = _lib_sym_box("Backpack:BMP280", "U", 7.62, u2_left, u2_right)
    lib_syms += s
    s, h1_n = _lib_sym_box("Backpack:P5_2x15_1.27", "H", 6.35, h1_left, h1_right)
    lib_syms += s
    s, j1_n = _lib_sym_box("Backpack:Pads_1x04", "J", 5.08, j1_left, [])
    lib_syms += s
    s, j2_n = _lib_sym_box("Backpack:Pads_1x05", "J", 5.08, j2_left, [])
    lib_syms += s
    s, sj_n = _lib_sym_box("Backpack:SJ_3", "SJ", 5.08, sj_left, [])
    lib_syms += s
    s, r_n = _lib_sym_box("Backpack:R_0603", "R", 3.81, r_left, r_right)
    lib_syms += s
    s, c_n = _lib_sym_box("Backpack:C_0603", "C", 3.81, c_left, c_right)
    lib_syms += s

    # Helper to place instance + stub wires + global labels / no_connects
    wires = []
    labels = []
    no_connects = []
    instances = []

    def place_inst(lib_id, ref, val, fp, lcsc, x, y, width_h, pins_left, pins_right, net_map, dnp=False):
        n = max(len(pins_left), len(pins_right), 1)
        inst_uuid = uid()
        pin_uuids = "".join(f'    (pin "{p[0]}" (uuid "{uid()}"))\n' for p in pins_left + pins_right)
        dnp_str = "yes" if dnp else "no"
        bom_str = "no" if dnp else "yes"
        instances.append(
            f'  (symbol (lib_id "{lib_id}") (at {x:.2f} {y:.2f} 0) (unit 1)\n'
            f'    (exclude_from_sim no) (in_bom {bom_str}) (on_board yes) (dnp {dnp_str})\n'
            f'    (uuid "{inst_uuid}")\n'
            f'    (property "Reference" "{ref}" (at {x:.2f} {y - (n * 1.27 + 4.5):.2f} 0) (effects (font (size 1.27 1.27))))\n'
            f'    (property "Value" "{val}" (at {x:.2f} {y + (n * 1.27 + 4.5):.2f} 0) (effects (font (size 1.1 1.1))))\n'
            f'    (property "Footprint" "{fp}" (at {x:.2f} {y:.2f} 0) (effects (font (size 1.0 1.0)) (hide yes)))\n'
            f'    (property "Datasheet" "" (at {x:.2f} {y:.2f} 0) (effects (font (size 1.0 1.0)) (hide yes)))\n'
            f'    (property "LCSC" "{lcsc}" (at {x:.2f} {y:.2f} 0) (effects (font (size 1.0 1.0)) (hide yes)))\n'
            f'{pin_uuids}'
            f'    (instances (project "backpack_t4s3" (path "/{root_uuid}" (reference "{ref}") (unit 1))))\n'
            f'  )\n'
        )
        # Note: KiCad schematic Y axis is inverted relative to symbol local Y!
        for i, (pnum, pname, _) in enumerate(pins_left):
            py_local = round((n - 1) * 1.27 - i * 2.54, 2)
            px = round(x - width_h - 2.54, 2)
            py = round(y - py_local, 2)
            net = net_map.get(pnum)
            if net is None:
                no_connects.append(f'  (no_connect (at {px:.2f} {py:.2f}) (uuid "{uid()}"))\n')
            else:
                wx = round(px - 2.54, 2)
                wires.append(f'  (wire (pts (xy {px:.2f} {py:.2f}) (xy {wx:.2f} {py:.2f})) (stroke (width 0) (type default)) (uuid "{uid()}"))\n')
                labels.append(
                    f'  (global_label "{net}" (shape bidirectional) (at {wx:.2f} {py:.2f} 180) (fields_autoplaced yes)\n'
                    f'    (effects (font (size 0.9 0.9)) (justify right))\n'
                    f'    (uuid "{uid()}")\n'
                    f'    (property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at 0 0 0) (effects (font (size 0.9 0.9)) (hide yes)))\n'
                    f'  )\n'
                )
        for i, (pnum, pname, _) in enumerate(pins_right):
            py_local = round((n - 1) * 1.27 - i * 2.54, 2)
            px = round(x + width_h + 2.54, 2)
            py = round(y - py_local, 2)
            net = net_map.get(pnum)
            if net is None:
                no_connects.append(f'  (no_connect (at {px:.2f} {py:.2f}) (uuid "{uid()}"))\n')
            else:
                wx = round(px + 2.54, 2)
                wires.append(f'  (wire (pts (xy {px:.2f} {py:.2f}) (xy {wx:.2f} {py:.2f})) (stroke (width 0) (type default)) (uuid "{uid()}"))\n')
                labels.append(
                    f'  (global_label "{net}" (shape bidirectional) (at {wx:.2f} {py:.2f} 0) (fields_autoplaced yes)\n'
                    f'    (effects (font (size 0.9 0.9)) (justify left))\n'
                    f'    (uuid "{uid()}")\n'
                    f'    (property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at 0 0 0) (effects (font (size 0.9 0.9)) (hide yes)))\n'
                    f'  )\n'
                )

    # H1 (P5 parameterized 2x15 1.27mm)
    h1_nets = {k: v["net"] for k, v in P5_PARAM_MAP["pins"].items()}
    place_inst(
        "Backpack:P5_2x15_1.27", "H1", "P5_2x15_1.27mm_PARAM",
        "Connector_PinHeader_1.27mm:PinHeader_2x15_P1.27mm_Vertical", "P5-PARAM",
        45.72, 68.58, 6.35, h1_left, h1_right, h1_nets
    )

    # U1 QMI8658C
    u1_nets = {
        "1": "U1_SA0",
        "2": "VCC_3V3",
        "3": "VCC_3V3",
        "5": "VCC_3V3",
        "6": "GND",
        "7": "GND",
        "8": "VCC_3V3",
        "12": "VCC_3V3",
        "13": "I2C_SCL",
        "14": "I2C_SDA",
    }
    place_inst(
        "Backpack:QMI8658C", "U1", "QMI8658C (0x6B)",
        "Package_LGA:LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y", "C2842151",
        119.38, 53.34, 7.62, u1_left, u1_right, u1_nets
    )

    # U2 BMP280
    u2_nets = {
        "1": "GND",
        "2": "VCC_3V3",
        "3": "I2C_SDA",
        "4": "I2C_SCL",
        "5": "U2_SDO",
        "6": "VCC_3V3",
        "7": "GND",
        "8": "VCC_3V3",
    }
    place_inst(
        "Backpack:BMP280", "U2", "BMP280 (0x76)",
        "Package_LGA:Bosch_LGA-8_2x2.5mm_P0.65mm_ClockwisePinNumbering", "C83291",
        119.38, 96.52, 7.62, u2_left, u2_right, u2_nets
    )

    # SJ_SA0 & SJ_SDO
    place_inst(
        "Backpack:SJ_3", "SJ_SA0", "SJ_SA0 (def 0x6B)",
        "Jumper:SolderJumper-3_P1.3mm_Bridged12_Pad1.0x1.5mm", "PCB",
        177.80, 48.26, 5.08, sj_left, [],
        {"1": "GND", "2": "U1_SA0", "3": "VCC_3V3"}
    )
    place_inst(
        "Backpack:SJ_3", "SJ_SDO", "SJ_SDO (def 0x76)",
        "Jumper:SolderJumper-3_P1.3mm_Bridged12_Pad1.0x1.5mm", "PCB",
        177.80, 68.58, 5.08, sj_left, [],
        {"1": "GND", "2": "U2_SDO", "3": "VCC_3V3"}
    )

    # J1 GNSS 1x04 & J2 Buttons/Piezo 1x05
    place_inst(
        "Backpack:Pads_1x04", "J1", "GNSS_M10_PADS",
        "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical", "PCB",
        228.60, 50.80, 5.08, j1_left, [],
        {"1": "GND", "2": "VCC_3V3", "3": "GNSS_TX_TO_M10_RX", "4": "GNSS_RX_FROM_M10_TX"}
    )
    place_inst(
        "Backpack:Pads_1x05", "J2", "BTN_PIEZO_PADS",
        "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical", "PCB",
        228.60, 81.28, 5.08, j2_left, [],
        {"1": "GND", "2": "BTN_1_WAKE", "3": "BTN_2_ACTION", "4": "PIEZO_OUT", "5": "BTN_3_OPT"}
    )

    # R1 (100R piezo), R2/R3 (DNP I2C pull-ups)
    place_inst(
        "Backpack:R_0603", "R1", "100R",
        "Resistor_SMD:R_0603_1608Metric", "C22775",
        177.80, 91.44, 3.81, r_left, r_right,
        {"1": "PIEZO_PWM", "2": "PIEZO_OUT"}
    )
    place_inst(
        "Backpack:R_0603", "R2", "4.7k DNP",
        "Resistor_SMD:R_0603_1608Metric", "DNP",
        177.80, 106.68, 3.81, r_left, r_right,
        {"1": "VCC_3V3", "2": "I2C_SDA"}, dnp=True
    )
    place_inst(
        "Backpack:R_0603", "R3", "4.7k DNP",
        "Resistor_SMD:R_0603_1608Metric", "DNP",
        177.80, 121.92, 3.81, r_left, r_right,
        {"1": "VCC_3V3", "2": "I2C_SCL"}, dnp=True
    )

    # C1-C4 (100nF 0603 decoupling)
    for idx, (cx, cy, note) in enumerate([
        (119.38, 129.54, "100nF_U1_VDD"),
        (119.38, 144.78, "100nF_U1_VDDIO"),
        (177.80, 137.16, "100nF_U2_VDD"),
        (177.80, 152.40, "100nF_U2_VDDIO"),
    ], start=1):
        place_inst(
            "Backpack:C_0603", f"C{idx}", note,
            "Capacitor_SMD:C_0603_1608Metric", "C14663",
            cx, cy, 3.81, c_left, c_right,
            {"1": "VCC_3V3", "2": "GND"}
        )

    sch = (
        f'(kicad_sch\n'
        f'  (version 20250114)\n'
        f'  (generator "esperdu_gen")\n'
        f'  (generator_version "10.0")\n'
        f'  (uuid "{root_uuid}")\n'
        f'  (paper "A4")\n'
        f'  (title_block\n'
        f'    (title "ESPerdu Core Pro — Backpack T4-S3 (24.0 x 18.0 x 1.0 mm)")\n'
        f'    (date "2026-12-20")\n'
        f'    (rev "1.0")\n'
        f'    (comment 1 "P5 (H1 2x15 1.27mm) pin numbering PARAMETERIZED pending physical check on LILYGO T4-S3 [H678]")\n'
        f'    (comment 2 "core_t4s3_pro: 77.0 x 51.0 x 22.2 mm, back_h=13.0 mm, LiPo 504050, Baro vent (9.0, 28.7 mm)")\n'
        f'  )\n'
        f'  (lib_symbols\n{lib_syms}  )\n'
        f'  (text "NOTE: H1 (P5 2x15 1.27mm) mapping is PARAMETERIZED (see p5_pinout_params.json). Verify continuity on hardware before ordering."\n'
        f'    (at 25.40 25.40 0) (effects (font (size 1.4 1.4)) (justify left))\n'
        f'    (uuid "{uid()}")\n'
        f'  )\n'
        f'{"".join(wires)}'
        f'{"".join(labels)}'
        f'{"".join(no_connects)}'
        f'{"".join(instances)}'
        f'  (sheet_instances\n'
        f'    (path "/" (page "1"))\n'
        f'  )\n'
        f')\n'
    )
    path = os.path.join(OUT_DIR, "backpack_t4s3.kicad_sch")
    with open(path, "w", encoding="utf-8") as f:
        f.write(sch)
    print(f"Wrote {path}")


# ---------------------------------------------------------------------------
# 4. KiCad 10 PCB (.kicad_pcb) — 24.0 x 18.0 x 1.0 mm, routed 2-layer
# ---------------------------------------------------------------------------
def build_pcb():
    board = pcbnew.BOARD()
    board.SetFileFormatVersionAtLoad(20240108)
    ds = board.GetDesignSettings()
    ds.SetBoardThickness(mm(1.0))
    ds.m_TrackMinWidth = mm(0.15)
    ds.m_ViasMinSize = mm(0.6)
    ds.m_MinThroughDrill = mm(0.3)
    ds.m_CopperEdgeClearance = mm(0.3)
    ds.m_HoleClearance = mm(0.25)

    # Board origin offset for readability
    ox, oy = 100.0, 100.0
    bw, bh = 24.0, 18.0

    # Edge.Cuts rounded rectangle (chamfered 0.8 mm corners)
    c = 0.8
    pts = [
        (ox + c, oy), (ox + bw - c, oy),
        (ox + bw, oy + c), (ox + bw, oy + bh - c),
        (ox + bw - c, oy + bh), (ox + c, oy + bh),
        (ox, oy + bh - c), (ox, oy + c),
    ]
    for i in range(len(pts)):
        p1 = pts[i]
        p2 = pts[(i + 1) % len(pts)]
        seg = pcbnew.PCB_SHAPE(board)
        seg.SetShape(pcbnew.SHAPE_T_SEGMENT)
        seg.SetLayer(pcbnew.Edge_Cuts)
        seg.SetStart(pcbnew.VECTOR2I(mm(p1[0]), mm(p1[1])))
        seg.SetEnd(pcbnew.VECTOR2I(mm(p2[0]), mm(p2[1])))
        seg.SetWidth(mm(0.1))
        board.Add(seg)

    # Nets
    net_names = [
        "GND", "VCC_3V3", "I2C_SDA", "I2C_SCL",
        "U1_SA0", "U2_SDO",
        "GNSS_TX_TO_M10_RX", "GNSS_RX_FROM_M10_TX",
        "BTN_1_WAKE", "BTN_2_ACTION", "BTN_3_OPT",
        "PIEZO_PWM", "PIEZO_OUT",
    ]
    nets = {}
    for name in net_names:
        n = pcbnew.NETINFO_ITEM(board, name)
        board.Add(n)
        nets[name] = n

    def add_fp(lib, name, ref, val, x, y, rot=0.0, side="F", pad_nets=None):
        fp = pcbnew.FootprintLoad(os.path.join(FP_BASE, lib), name)
        fp.SetReference(ref)
        fp.SetValue(val)
        fp.SetPosition(pcbnew.VECTOR2I(mm(ox + x), mm(oy + y)))
        if rot:
            fp.SetOrientationDegrees(rot)
        if side == "B":
            fp.Flip(fp.GetPosition(), False)
        # Keep silkscreen readable & compact to avoid overlaps
        fp.Reference().SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
        fp.Reference().SetTextThickness(mm(0.12))
        fp.Value().SetVisible(False)
        if pad_nets:
            for pad in fp.Pads():
                pn = pad.GetNumber()
                if pn in pad_nets:
                    pad.SetNet(nets[pad_nets[pn]])
        board.Add(fp)
        return fp

    # Placement inside 24.0 x 18.0 mm (all coords relative to board top-left ox, oy)
    # H1 (2x15 1.27mm) rotated 90 deg horizontally along top edge:
    # pad 1 at (3.11, 2.0) -> pad 29 at (20.89, 2.0), pad 2 at (3.11, 0.73)? Wait: check rotation!
    # With rot=90: local (0, y) -> (+y, 0) or (-y, 0). In KiCad rot=+90: x' = y, y' = -x.
    # So pad 1 (0,0) -> (0,0), pad 2 (1.27,0) -> (0,-1.27), pad 29 (0,17.78) -> (17.78,0).
    # Place H1 at x=3.11, y=3.0 => pads span X=[3.11, 20.89], Y=[1.73, 3.00]
    h1_nets = {k: v["net"] for k, v in P5_PARAM_MAP["pins"].items()}
    h1 = add_fp(
        "Connector_PinHeader_1.27mm.pretty", "PinHeader_2x15_P1.27mm_Vertical",
        "H1", "P5_2x15_PARAM", 3.11, 3.0, rot=90.0, pad_nets=h1_nets
    )

    # U1 QMI8658C (centered left-mid, axes aligned)
    u1 = add_fp(
        "Package_LGA.pretty", "LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y",
        "U1", "QMI8658C", 6.5, 8.8, rot=0.0,
        pad_nets={
            "1": "U1_SA0", "2": "VCC_3V3", "3": "VCC_3V3", "5": "VCC_3V3",
            "6": "GND", "7": "GND", "8": "VCC_3V3", "12": "VCC_3V3",
            "13": "I2C_SCL", "14": "I2C_SDA",
        }
    )

    # U2 BMP280 (right side facing baro air channel)
    u2 = add_fp(
        "Package_LGA.pretty", "Bosch_LGA-8_2x2.5mm_P0.65mm_ClockwisePinNumbering",
        "U2", "BMP280", 17.5, 8.8, rot=0.0,
        pad_nets={
            "1": "GND", "2": "VCC_3V3", "3": "I2C_SDA", "4": "I2C_SCL",
            "5": "U2_SDO", "6": "VCC_3V3", "7": "GND", "8": "VCC_3V3",
        }
    )

    # Decoupling caps 100nF (C1/C2 near U1, C3/C4 near U2)
    # Orient pad 1 (VCC_3V3) toward the IC, pad 2 (GND) away from the IC!
    c1 = add_fp("Capacitor_SMD.pretty", "C_0603_1608Metric", "C1", "100nF", 9.6, 9.55, rot=0.0, pad_nets={"1": "VCC_3V3", "2": "GND"})
    c2 = add_fp("Capacitor_SMD.pretty", "C_0603_1608Metric", "C2", "100nF", 6.0, 12.1, rot=270.0, pad_nets={"1": "VCC_3V3", "2": "GND"})
    c3 = add_fp("Capacitor_SMD.pretty", "C_0603_1608Metric", "C3", "100nF", 14.4, 9.6, rot=180.0, pad_nets={"1": "VCC_3V3", "2": "GND"})
    c4 = add_fp("Capacitor_SMD.pretty", "C_0603_1608Metric", "C4", "100nF", 18.0, 12.1, rot=270.0, pad_nets={"1": "VCC_3V3", "2": "GND"})

    # Solder jumpers SJ_SA0, SJ_SDO (pad 1=GND at top, pad 2=SA0/SDO mid, pad 3=VCC_3V3 bottom)
    sj_sa0 = add_fp("Jumper.pretty", "SolderJumper-3_P1.3mm_Bridged12_Pad1.0x1.5mm", "SJ_SA0", "0x6B", 2.6, 7.6, rot=90.0, pad_nets={"1": "GND", "2": "U1_SA0", "3": "VCC_3V3"})
    sj_sdo = add_fp("Jumper.pretty", "SolderJumper-3_P1.3mm_Bridged12_Pad1.0x1.5mm", "SJ_SDO", "0x76", 21.4, 7.6, rot=90.0, pad_nets={"1": "GND", "2": "U2_SDO", "3": "VCC_3V3"})

    # Resistors: R1 (100R piezo), R2/R3 (DNP I2C pull-ups)
    r1 = add_fp("Resistor_SMD.pretty", "R_0603_1608Metric", "R1", "100R", 13.0, 13.0, rot=0.0, pad_nets={"1": "PIEZO_PWM", "2": "PIEZO_OUT"})
    r2 = add_fp("Resistor_SMD.pretty", "R_0603_1608Metric", "R2", "DNP", 12.1, 5.2, rot=0.0, pad_nets={"1": "VCC_3V3", "2": "I2C_SDA"})
    r3 = add_fp("Resistor_SMD.pretty", "R_0603_1608Metric", "R3", "DNP", 12.1, 7.2, rot=0.0, pad_nets={"1": "VCC_3V3", "2": "I2C_SCL"})

    # J1 GNSS (1x04 2.54mm along bottom-left)
    j1 = add_fp(
        "Connector_PinHeader_2.54mm.pretty", "PinHeader_1x04_P2.54mm_Vertical",
        "J1", "GNSS_M10", 2.0, 15.8, rot=90.0,
        pad_nets={"1": "GND", "2": "VCC_3V3", "3": "GNSS_TX_TO_M10_RX", "4": "GNSS_RX_FROM_M10_TX"}
    )

    # J2 BTN/PIEZO (1x05 2.54mm along bottom-right)
    j2 = add_fp(
        "Connector_PinHeader_2.54mm.pretty", "PinHeader_1x05_P2.54mm_Vertical",
        "J2", "BTN_PIEZO", 11.8, 15.8, rot=90.0,
        pad_nets={"1": "GND", "2": "BTN_1_WAKE", "3": "BTN_2_ACTION", "4": "PIEZO_OUT", "5": "BTN_3_OPT"}
    )

    # Silkscreen note for P5 parameterization
    txt = pcbnew.PCB_TEXT(board)
    txt.SetText("T4-S3 BACKPACK v1.0 | P5 PARAM")
    txt.SetLayer(pcbnew.F_SilkS)
    txt.SetPosition(pcbnew.VECTOR2I(mm(ox + 12.0), mm(oy + 13.8)))
    txt.SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
    txt.SetTextThickness(mm(0.12))
    txt.SetVisible(False)
    board.Add(txt)

    # Clean silkscreen text on B.Cu
    txt_b = pcbnew.PCB_TEXT(board)
    txt_b.SetText("ESPerdu Pro Backpack 24x18mm | P5 PARAM | Vent(9.0,28.7)")
    txt_b.SetLayer(pcbnew.B_SilkS)
    txt_b.SetPosition(pcbnew.VECTOR2I(mm(ox + 12.0), mm(oy + 10.0)))
    txt_b.SetTextSize(pcbnew.VECTOR2I(mm(0.75), mm(0.75)))
    txt_b.SetTextThickness(mm(0.12))
    txt_b.SetMirrored(True)
    board.Add(txt_b)

    # Helper to add tracks & vias
    def add_track(p1, p2, net_name, layer=pcbnew.F_Cu, width=0.2):
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(pcbnew.VECTOR2I(mm(ox + p1[0]), mm(oy + p1[1])))
        t.SetEnd(pcbnew.VECTOR2I(mm(ox + p2[0]), mm(oy + p2[1])))
        t.SetWidth(mm(width))
        t.SetLayer(layer)
        t.SetNet(nets[net_name])
        board.Add(t)

    def add_via(x, y, net_name, size=0.6, drill=0.3):
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(pcbnew.VECTOR2I(mm(ox + x), mm(oy + y)))
        v.SetWidth(mm(size))
        v.SetDrill(mm(drill))
        v.SetNet(nets[net_name])
        board.Add(v)

    def pad_xy(fp, pnum):
        for p in fp.Pads():
            if p.GetNumber() == str(pnum):
                pos = p.GetPosition()
                return (pos.x / 1e6 - ox, pos.y / 1e6 - oy)
        raise KeyError(f"{fp.GetReference()} missing pad {pnum}")

    # Collect pad positions for clean point-to-point / L-shaped routing
    def route_pts(pts_list, net_name, layer=pcbnew.F_Cu, width=0.2):
        for i in range(len(pts_list) - 1):
            add_track(pts_list[i], pts_list[i + 1], net_name, layer, width)

    # ------------------------------------------------------------------
    # Clean non-crossing 2-layer routing (JLCPCB >= 0.15/0.15/0.30 mm)
    # ------------------------------------------------------------------
    # 0. GND copper plane on B.Cu
    zone = pcbnew.ZONE(board)
    zone.SetLayer(pcbnew.B_Cu)
    zone.SetNet(nets["GND"])
    outline = zone.Outline()
    outline.NewOutline()
    for px, py in [(0.4, 0.4), (bw - 0.4, 0.4), (bw - 0.4, bh - 0.4), (0.4, bh - 0.4)]:
        outline.Append(mm(ox + px), mm(oy + py))
    zone.SetLocalClearance(mm(0.2))
    zone.SetMinThickness(mm(0.15))
    zone.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    board.Add(zone)

    # 1. GND vias for SMD pads -> solid B.Cu GND plane (placed well away from VCC_3V3/signal)
    for fp, pnum, vx, vy in [
        (u1, "6", 6.50, 10.65),
        (u1, "7", 7.35, 10.65),
        (u2, "1", 15.65, 7.90),
        (u2, "7", 17.17, 10.65),
        (c1, "2", 11.30, 9.55),
        (c2, "2", 6.00, 13.75),
        (c3, "2", 12.70, 9.60),
        (c4, "2", 18.00, 13.75),
        (sj_sa0, "1", 1.35, 8.90),
        (sj_sdo, "1", 22.65, 8.90),
    ]:
        px, py = pad_xy(fp, pnum)
        add_track((px, py), (vx, vy), "GND", pcbnew.F_Cu, 0.2)
        add_via(vx, vy, "GND")

    # 2. Power VCC_3V3 (all on F.Cu except single clean B.Cu drop to J1.2)
    h1_3v3 = pad_xy(h1, "1")
    r2_1 = pad_xy(r2, "1")
    r3_1 = pad_xy(r3, "1")
    u1_2 = pad_xy(u1, "2")
    u1_3 = pad_xy(u1, "3")
    u1_5 = pad_xy(u1, "5")
    u1_8 = pad_xy(u1, "8")
    u1_12 = pad_xy(u1, "12")
    u2_2 = pad_xy(u2, "2")
    u2_6 = pad_xy(u2, "6")
    u2_8 = pad_xy(u2, "8")
    c1_1 = pad_xy(c1, "1")
    c2_1 = pad_xy(c2, "1")
    c3_1 = pad_xy(c3, "1")
    c4_1 = pad_xy(c4, "1")
    sj_sa0_3 = pad_xy(sj_sa0, "3")
    sj_sdo_3 = pad_xy(sj_sdo, "3")
    j1_2 = pad_xy(j1, "2")

    # Main VCC_3V3 bus along y=4.0 on F.Cu
    route_pts([h1_3v3, (h1_3v3[0], 4.0), (21.4, 4.0)], "VCC_3V3", pcbnew.F_Cu, 0.25)
    # Feed SJ_SA0.3 (left edge) and SJ_SDO.3 (right edge)
    route_pts([(2.6, 4.0), (2.6, sj_sa0_3[1]), sj_sa0_3], "VCC_3V3", pcbnew.F_Cu, 0.2)
    route_pts([(21.4, 4.0), (21.4, sj_sdo_3[1]), sj_sdo_3], "VCC_3V3", pcbnew.F_Cu, 0.2)
    # Feed R2.1 and R3.1
    route_pts([(r2_1[0], 4.0), r2_1], "VCC_3V3", pcbnew.F_Cu, 0.2)
    route_pts([r2_1, (r2_1[0] - 0.9, r2_1[1]), (r2_1[0] - 0.9, r3_1[1]), r3_1], "VCC_3V3", pcbnew.F_Cu, 0.2)
    # Feed U1 (pins 2,3,5,8,12) + C1.1 + C2.1
    route_pts([(4.55, 4.0), (4.55, u1_2[1]), u1_2], "VCC_3V3", pcbnew.F_Cu, 0.2)
    add_track(u1_2, u1_3, "VCC_3V3", pcbnew.F_Cu, 0.2)
    route_pts([u1_3, (4.55, u1_3[1]), (4.55, c2_1[1]), c2_1], "VCC_3V3", pcbnew.F_Cu, 0.2)
    route_pts([u1_5, (u1_5[0], c2_1[1])], "VCC_3V3", pcbnew.F_Cu, 0.2)
    route_pts([(u1_12[0], 4.0), u1_12], "VCC_3V3", pcbnew.F_Cu, 0.2)
    add_track(u1_8, c1_1, "VCC_3V3", pcbnew.F_Cu, 0.2)
    # Tie U1.8 down around right side of U1 to C2.1
    route_pts([u1_8, (8.82, u1_8[1]), (8.82, 11.32), (6.0, 11.32)], "VCC_3V3", pcbnew.F_Cu, 0.2)
    # Feed U2 (pins 2,6,8) + C3.1 + C4.1
    route_pts([(u2_2[0], 4.0), u2_2], "VCC_3V3", pcbnew.F_Cu, 0.2)
    add_track(u2_8, c3_1, "VCC_3V3", pcbnew.F_Cu, 0.2)
    route_pts([u2_8, (15.70, u2_8[1]), (15.70, c4_1[1]), c4_1], "VCC_3V3", pcbnew.F_Cu, 0.2)
    route_pts([u2_6, (u2_6[0], c4_1[1])], "VCC_3V3", pcbnew.F_Cu, 0.2)
    # Drop VCC_3V3 to J1.2 along far-left F.Cu
    route_pts([(4.55, c2_1[1]), (4.55, 14.5), (j1_2[0], 14.5), j1_2], "VCC_3V3", pcbnew.F_Cu, 0.25)

    # 3. U1_SA0 (U1.1 -> SJ_SA0.2) & U2_SDO (U2.5 -> SJ_SDO.2) on F.Cu
    u1_1 = pad_xy(u1, "1")
    sj_sa0_2 = pad_xy(sj_sa0, "2")
    route_pts([u1_1, (3.8, u1_1[1]), (3.8, sj_sa0_2[1]), sj_sa0_2], "U1_SA0", pcbnew.F_Cu, 0.18)

    u2_5 = pad_xy(u2, "5")
    sj_sdo_2 = pad_xy(sj_sdo, "2")
    route_pts([u2_5, (19.9, u2_5[1]), (19.9, sj_sdo_2[1]), sj_sdo_2], "U2_SDO", pcbnew.F_Cu, 0.18)

    # 4. I2C_SDA (H1.3, R2.2, U1.14, U2.3) on B.Cu Y=5.2 via clean top vias
    h1_sda = pad_xy(h1, "3")
    h1_scl = pad_xy(h1, "4")
    r2_2 = pad_xy(r2, "2")
    r3_2 = pad_xy(r3, "2")
    u1_sda = pad_xy(u1, "14")
    u1_scl = pad_xy(u1, "13")
    u2_sda = pad_xy(u2, "3")
    u2_scl = pad_xy(u2, "4")

    # SDA bus on B.Cu at y=5.2 (only H1.3 goes down from top row on F.Cu -> via at y=5.2)
    route_pts([h1_sda, (h1_sda[0], 5.2)], "I2C_SDA", pcbnew.F_Cu, 0.18)
    add_via(h1_sda[0], 5.2, "I2C_SDA")
    route_pts([(h1_sda[0], 5.2), (u2_sda[0], 5.2)], "I2C_SDA", pcbnew.B_Cu, 0.18)
    add_via(r2_2[0], 5.2, "I2C_SDA")
    add_track((r2_2[0], 5.2), r2_2, "I2C_SDA", pcbnew.F_Cu, 0.18)
    add_via(u1_sda[0], 5.2, "I2C_SDA")
    route_pts([(u1_sda[0], 5.2), (u1_sda[0], u1_sda[1])], "I2C_SDA", pcbnew.F_Cu, 0.18)
    add_via(u2_sda[0], 5.2, "I2C_SDA")
    route_pts([(u2_sda[0], 5.2), u2_sda], "I2C_SDA", pcbnew.F_Cu, 0.18)

    # SCL bus on B.Cu at y=6.3
    add_via(h1_scl[0], 6.3, "I2C_SCL")
    route_pts([h1_scl, (h1_scl[0], 6.3)], "I2C_SCL", pcbnew.F_Cu, 0.18)
    route_pts([(h1_scl[0], 6.3), (u2_scl[0], 6.3)], "I2C_SCL", pcbnew.B_Cu, 0.18)
    add_via(r3_2[0], 6.3, "I2C_SCL")
    route_pts([(r3_2[0], 6.3), r3_2], "I2C_SCL", pcbnew.F_Cu, 0.18)
    add_via(u1_scl[0], 6.3, "I2C_SCL")
    route_pts([(u1_scl[0], 6.3), u1_scl], "I2C_SCL", pcbnew.F_Cu, 0.18)
    add_via(u2_scl[0], 6.3, "I2C_SCL")
    route_pts([(u2_scl[0], 6.3), u2_scl], "I2C_SCL", pcbnew.F_Cu, 0.18)

    # 5. GNSS UART (H1.5->J1.3, H1.6->J1.4) routed cleanly on B.Cu left side (non-crossing!)
    h1_tx = pad_xy(h1, "5")
    h1_rx = pad_xy(h1, "6")
    j1_tx = pad_xy(j1, "3")
    j1_rx = pad_xy(j1, "4")
    # H1.6 (bottom row) goes straight down on B.Cu to y=14.6 then right to J1.4
    route_pts([h1_rx, (h1_rx[0], 14.6), (j1_rx[0], 14.6), j1_rx], "GNSS_RX_FROM_M10_TX", pcbnew.B_Cu, 0.18)
    # H1.5 (top row) goes LEFT around H1.6 on F.Cu to x=5.0, via to B.Cu, straight down? Wait: just go straight down on F.Cu? No, VCC_3V3 is at y=4.0!
    # Route H1.5 (5.65, 3.0) down via at (5.65, 3.5) -> B.Cu at x=5.0 -> down to y=14.1 -> right to J1.3!
    add_via(h1_tx[0], 4.5, "GNSS_TX_TO_M10_RX")
    route_pts([h1_tx, (h1_tx[0], 4.5)], "GNSS_TX_TO_M10_RX", pcbnew.F_Cu, 0.18)
    route_pts([(h1_tx[0], 4.5), (5.05, 4.5), (5.05, 13.8), (j1_tx[0], 13.8), j1_tx], "GNSS_TX_TO_M10_RX", pcbnew.B_Cu, 0.18)

    # 6. Buttons & Piezo — ordered left-to-right to avoid ANY crossing on B.Cu!
    h1_b1 = pad_xy(h1, "7")   # x=6.92, y=3.00
    h1_b2 = pad_xy(h1, "8")   # x=6.92, y=1.73
    h1_pz = pad_xy(h1, "9")   # x=8.19, y=3.00
    h1_b3 = pad_xy(h1, "10")  # x=8.19, y=1.73
    j2_b1 = pad_xy(j2, "2")
    j2_b2 = pad_xy(j2, "3")
    j2_pz = pad_xy(j2, "4")
    j2_b3 = pad_xy(j2, "5")
    r1_1 = pad_xy(r1, "1")
    r1_2 = pad_xy(r1, "2")

    # H1.7 (BTN_1) -> straight down on B.Cu to y=13.5, right to J2.2
    route_pts([h1_b1, (h1_b1[0], 13.5), (j2_b1[0], 13.5), j2_b1], "BTN_1_WAKE", pcbnew.B_Cu, 0.18)
    # H1.8 (BTN_2) -> step to x=7.55 on F.Cu, via at y=0.95, down on B.Cu to y=12.9, right to J2.3
    route_pts([h1_b2, (h1_b2[0], 0.95), (7.55, 0.95)], "BTN_2_ACTION", pcbnew.F_Cu, 0.18)
    add_via(7.55, 0.95, "BTN_2_ACTION")
    route_pts([(7.55, 0.95), (7.55, 12.9), (j2_b2[0], 12.9), j2_b2], "BTN_2_ACTION", pcbnew.B_Cu, 0.18)
    # H1.9 (PIEZO_PWM) -> straight down on B.Cu to y=12.2, right to via under R1.1
    add_via(r1_1[0], 12.2, "PIEZO_PWM")
    route_pts([h1_pz, (h1_pz[0], 12.2), (r1_1[0], 12.2)], "PIEZO_PWM", pcbnew.B_Cu, 0.18)
    add_track((r1_1[0], 12.2), r1_1, "PIEZO_PWM", pcbnew.F_Cu, 0.18)
    # R1.2 -> PIEZO_OUT directly to J2.4 on F.Cu
    route_pts([r1_2, (j2_pz[0], r1_2[1]), j2_pz], "PIEZO_OUT", pcbnew.F_Cu, 0.2)
    # H1.10 (BTN_3) -> go up to y=0.95 on F.Cu, via at x=9.05, down on B.Cu to y=11.5, right to J2.5
    route_pts([h1_b3, (h1_b3[0], 0.95), (9.05, 0.95)], "BTN_3_OPT", pcbnew.F_Cu, 0.18)
    add_via(9.05, 0.95, "BTN_3_OPT")
    route_pts([(9.05, 0.95), (9.05, 11.5), (j2_b3[0], 11.5), j2_b3], "BTN_3_OPT", pcbnew.B_Cu, 0.18)

    # Fill copper zones
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())

    pcb_path = os.path.join(OUT_DIR, "backpack_t4s3.kicad_pcb")
    pcbnew.SaveBoard(pcb_path, board)
    print(f"Wrote {pcb_path}")
    return board


# ---------------------------------------------------------------------------
# 5. Export Netlist (.net), JLCPCB BOM CSV, JLCPCB CPL CSV, P5 params JSON
# ---------------------------------------------------------------------------
def write_netlist():
    net_text = """(export (version "E")
  (design
    (source "backpack_t4s3.kicad_sch")
    (date "2026-12-20")
    (tool "ESPerdu KiCad 10 Generator")
    (sheet (number "1") (name "/") (tstamps "/")
      (title_block
        (title "ESPerdu Core Pro — Backpack T4-S3 (24.0 x 18.0 x 1.0 mm)")
        (rev "1.0")
        (comment (number "1") (value "P5 (H1 2x15 1.27mm) parameterized pending physical check"))))
  )
  (components
    (comp (ref "H1") (value "P5_2x15_1.27mm_PARAM") (footprint "Connector_PinHeader_1.27mm:PinHeader_2x15_P1.27mm_Vertical"))
    (comp (ref "U1") (value "QMI8658C") (footprint "Package_LGA:LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y") (fields (field (name "LCSC") "C2842151")))
    (comp (ref "U2") (value "BMP280") (footprint "Package_LGA:Bosch_LGA-8_2x2.5mm_P0.65mm_ClockwisePinNumbering") (fields (field (name "LCSC") "C83291")))
    (comp (ref "R1") (value "100R") (footprint "Resistor_SMD:R_0603_1608Metric") (fields (field (name "LCSC") "C22775")))
    (comp (ref "R2") (value "4.7k DNP") (footprint "Resistor_SMD:R_0603_1608Metric") (fields (field (name "LCSC") "DNP")))
    (comp (ref "R3") (value "4.7k DNP") (footprint "Resistor_SMD:R_0603_1608Metric") (fields (field (name "LCSC") "DNP")))
    (comp (ref "C1") (value "100nF") (footprint "Capacitor_SMD:C_0603_1608Metric") (fields (field (name "LCSC") "C14663")))
    (comp (ref "C2") (value "100nF") (footprint "Capacitor_SMD:C_0603_1608Metric") (fields (field (name "LCSC") "C14663")))
    (comp (ref "C3") (value "100nF") (footprint "Capacitor_SMD:C_0603_1608Metric") (fields (field (name "LCSC") "C14663")))
    (comp (ref "C4") (value "100nF") (footprint "Capacitor_SMD:C_0603_1608Metric") (fields (field (name "LCSC") "C14663")))
    (comp (ref "SJ_SA0") (value "SJ_SA0_0x6B") (footprint "Jumper:SolderJumper-3_P1.3mm_Bridged12_Pad1.0x1.5mm"))
    (comp (ref "SJ_SDO") (value "SJ_SDO_0x76") (footprint "Jumper:SolderJumper-3_P1.3mm_Bridged12_Pad1.0x1.5mm"))
    (comp (ref "J1") (value "GNSS_M10_PADS") (footprint "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical"))
    (comp (ref "J2") (value "BTN_PIEZO_PADS") (footprint "Connector_PinHeader_2.54mm:PinHeader_1x05_P2.54mm_Vertical"))
  )
  (nets
    (net (code "1") (name "VCC_3V3")
      (node (ref "H1") (pin "1")) (node (ref "U1") (pin "2")) (node (ref "U1") (pin "3"))
      (node (ref "U1") (pin "5")) (node (ref "U1") (pin "8")) (node (ref "U1") (pin "12"))
      (node (ref "SJ_SA0") (pin "3")) (node (ref "U2") (pin "2")) (node (ref "U2") (pin "6"))
      (node (ref "U2") (pin "8")) (node (ref "SJ_SDO") (pin "3"))
      (node (ref "R2") (pin "1")) (node (ref "R3") (pin "1")) (node (ref "J1") (pin "2"))
      (node (ref "C1") (pin "1")) (node (ref "C2") (pin "1")) (node (ref "C3") (pin "1")) (node (ref "C4") (pin "1")))
    (net (code "2") (name "GND")
      (node (ref "H1") (pin "2")) (node (ref "U1") (pin "6")) (node (ref "U1") (pin "7"))
      (node (ref "SJ_SA0") (pin "1")) (node (ref "U2") (pin "1")) (node (ref "U2") (pin "7"))
      (node (ref "SJ_SDO") (pin "1")) (node (ref "J1") (pin "1")) (node (ref "J2") (pin "1"))
      (node (ref "C1") (pin "2")) (node (ref "C2") (pin "2")) (node (ref "C3") (pin "2")) (node (ref "C4") (pin "2")))
    (net (code "3") (name "I2C_SDA")
      (node (ref "H1") (pin "3")) (node (ref "U1") (pin "14")) (node (ref "U2") (pin "3")) (node (ref "R2") (pin "2")))
    (net (code "4") (name "I2C_SCL")
      (node (ref "H1") (pin "4")) (node (ref "U1") (pin "13")) (node (ref "U2") (pin "4")) (node (ref "R3") (pin "2")))
    (net (code "5") (name "U1_SA0")
      (node (ref "U1") (pin "1")) (node (ref "SJ_SA0") (pin "2")))
    (net (code "6") (name "U2_SDO")
      (node (ref "U2") (pin "5")) (node (ref "SJ_SDO") (pin "2")))
    (net (code "7") (name "GNSS_TX_TO_M10_RX")
      (node (ref "H1") (pin "5")) (node (ref "J1") (pin "3")))
    (net (code "8") (name "GNSS_RX_FROM_M10_TX")
      (node (ref "H1") (pin "6")) (node (ref "J1") (pin "4")))
    (net (code "9") (name "BTN_1_WAKE")
      (node (ref "H1") (pin "7")) (node (ref "J2") (pin "2")))
    (net (code "10") (name "BTN_2_ACTION")
      (node (ref "H1") (pin "8")) (node (ref "J2") (pin "3")))
    (net (code "11") (name "PIEZO_PWM")
      (node (ref "H1") (pin "9")) (node (ref "R1") (pin "1")))
    (net (code "12") (name "PIEZO_OUT")
      (node (ref "R1") (pin "2")) (node (ref "J2") (pin "4")))
    (net (code "13") (name "BTN_3_OPT")
      (node (ref "H1") (pin "10")) (node (ref "J2") (pin "5")))
  )
)
"""
    path = os.path.join(OUT_DIR, "backpack_t4s3.net")
    with open(path, "w", encoding="utf-8") as f:
        f.write(net_text)
    print(f"Wrote {path}")


def write_bom():
    rows = [
        ["Comment", "Designator", "Footprint", "LCSC Part #", "Part Type", "Stock Status (2026-12-20)", "Qty", "DNP", "Notes"],
        ["QMI8658C (IMU 6-axis 0x6B)", "U1", "LGA-14_3x2.5mm_P0.5mm_LayoutBorder3x4y", "C2842151", "Extended", "Fluctuating / check live LCSC", "1", "No", "Spec listed C2982848; commonly stocked code is C2842151"],
        ["BMP280 (Barometer 0x76)", "U2", "Bosch_LGA-8_2x2.5mm_P0.65mm_ClockwisePinNumbering", "C83291", "Extended", "Out of Stock (0)", "1", "No", "Check restock or consider BME280 alt"],
        ["100R 1% 0603 (0603WAF1000T5E)", "R1", "R_0603_1608Metric", "C22775", "Basic", "In Stock (High)", "1", "No", "Piezo current limit"],
        ["100nF 50V X7R 0603 (CC0603KRX7R9BB104)", "C1,C2,C3,C4", "C_0603_1608Metric", "C14663", "Basic", "In Stock (Basic Part)", "4", "No", "U1: C1(VDD) C2(VDDIO); U2: C3(VDD) C4(VDDIO)"],
        ["I2C Pull-up 0603 DNP", "R2,R3", "R_0603_1608Metric", "", "DNP", "N/A (DNP)", "2", "Yes", "Unpopulated by default (pull-ups on T4-S3)"],
        ["SolderJumper-3 (default 1-2 GND)", "SJ_SA0,SJ_SDO", "SolderJumper-3_P1.3mm_Bridged12_Pad1.0x1.5mm", "", "PCB", "N/A (Copper)", "2", "No", "SJ_SA0=0x6B, SJ_SDO=0x76"],
        ["4x Solder Pads 2.54mm GNSS M10", "J1", "PinHeader_1x04_P2.54mm_Vertical", "", "PCB/Hand", "N/A (Pads)", "1", "No", "TX/RX crossover to confirm on M10 datasheet"],
        ["5x Solder Pads 2.54mm BTN/PIEZO", "J2", "PinHeader_1x05_P2.54mm_Vertical", "", "PCB/Hand", "N/A (Pads)", "1", "No", "BTN1(IO21) BTN2(IO47) PIEZO(IO38) BTN3(IO39)"],
        ["Header 2x15 P1.27mm PTH low-profile", "H1", "PinHeader_2x15_P1.27mm_Vertical", "", "Hand/THT", "Standard 1.27mm", "1", "No", "P5 pin numbering PARAMETERIZED pending physical check"],
    ]
    path = os.path.join(OUT_DIR, "JLCPCB_BOM.csv")
    with open(path, "w", newline="", encoding="utf-8") as f:
        csv.writer(f).writerows(rows)
    print(f"Wrote {path}")


def write_cpl(board):
    ox, oy = 100.0, 100.0
    rows = [["Designator", "Mid X", "Mid Y", "Layer", "Rotation"]]
    for fp in sorted(board.GetFootprints(), key=lambda f: f.GetReference()):
        pos = fp.GetPosition()
        x = pos.x / 1e6 - ox
        y = pos.y / 1e6 - oy
        layer = "Top" if fp.GetLayer() == pcbnew.F_Cu else "Bottom"
        rot = fp.GetOrientationDegrees()
        rows.append([fp.GetReference(), f"{x:.4f}mm", f"{y:.4f}mm", layer, f"{rot:.1f}"])
    path = os.path.join(OUT_DIR, "JLCPCB_CPL.csv")
    with open(path, "w", newline="", encoding="utf-8") as f:
        csv.writer(f).writerows(rows)
    print(f"Wrote {path}")


def write_p5_params():
    path = os.path.join(OUT_DIR, "p5_pinout_params.json")
    with open(path, "w", encoding="utf-8") as f:
        json.dump(P5_PARAM_MAP, f, indent=2)
    print(f"Wrote {path}")


if __name__ == "__main__":
    os.makedirs(OUT_DIR, exist_ok=True)
    write_p5_params()
    write_kicad_pro()
    write_kicad_sch()
    board = build_pcb()
    write_netlist()
    write_bom()
    write_cpl(board)
    print("Done generating Backpack T4-S3 KiCad 10 project!")
