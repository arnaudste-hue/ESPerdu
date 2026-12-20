import bpy
import bmesh
import math
from mathutils import Vector, Euler

def set_input(node, names, value):
    if isinstance(names, str):
        names = [names]
    for name in names:
        if name in node.inputs:
            node.inputs[name].default_value = value
            return node.inputs[name]
    return None

def get_input(node, names):
    if isinstance(names, str):
        names = [names]
    for name in names:
        if name in node.inputs:
            return node.inputs[name]
    return None

def configure_cycles_gpu(scene, width=1600, height=1066, samples=128):
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'GPU'
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.012
    scene.cycles.use_denoising = True
    try:
        scene.cycles.denoiser = 'OPENIMAGEDENOISE'
    except Exception:
        pass
    scene.cycles.max_bounces = 10
    scene.cycles.diffuse_bounces = 4
    scene.cycles.glossy_bounces = 4
    scene.cycles.transmission_bounces = 6
    scene.cycles.transparent_max_bounces = 6

    scene.render.resolution_x = width
    scene.render.resolution_y = height
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'

    # Color management: AgX for photorealistic studio highlights & rich blacks
    vs = scene.view_settings
    for vt in ('AgX', 'Filmic', 'Standard'):
        try:
            vs.view_transform = vt
            break
        except Exception:
            pass
    for look in ('AgX - Medium High Contrast', 'AgX - Base Contrast', 'Medium High Contrast', 'None'):
        try:
            vs.look = look
            break
        except Exception:
            pass
    vs.exposure = 0.15
    vs.gamma = 1.0


def build_fdm_material(
    name,
    base_color=(0.032, 0.035, 0.040, 1.0),
    groove_tint=0.58,
    roughness_base=0.40,
    roughness_groove=0.56,
    layer_height_mm=0.20,
    infill_width_mm=0.42,
    layer_bump_strength=0.38,
    infill_bump_strength=0.26,
    micro_grain_strength=0.10,
    coat_weight=0.14,
    coat_roughness=0.26,
    subsurface=0.0,
    infill_angle_deg=45.0,
    coord_scale=1.0,
    pei_texture=False,
):
    """
    Physically convincing procedural FDM 3D-printed polymer shader.
    Works in millimeter-scale CAD scenes (1 BU = 1 mm by default; adjust coord_scale if in meters).
    - Side walls & chamfers: sharp-grooved Z-axis layer lines + Z-banding jitter + micro-filament grain
    - Top/bottom flat faces: 45-deg monotonic extruded infill lines + subtle PEI / matte micro-grain
    - Ambient Occlusion crevice darkening + roughness modulation between crests and grooves
    """
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    nodes = nt.nodes
    links = nt.links

    out = nodes.new('ShaderNodeOutputMaterial')
    out.location = (1100, 0)

    bsdf = nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.location = (760, 0)
    set_input(bsdf, ['Specular IOR Level', 'Specular'], 0.55)
    set_input(bsdf, ['Coat Weight', 'Clearcoat'], coat_weight)
    set_input(bsdf, ['Coat Roughness', 'Clearcoat Roughness'], coat_roughness)
    if subsurface > 0.0:
        set_input(bsdf, ['Subsurface Weight', 'Subsurface'], subsurface)
        set_input(bsdf, ['Subsurface Scale'], 0.8)

    links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])

    # Coordinates (Object space so Z is print build direction)
    tex_coord = nodes.new('ShaderNodeTexCoord')
    tex_coord.location = (-1300, 0)

    # Scale to mm if needed
    coord_map = nodes.new('ShaderNodeMapping')
    coord_map.location = (-1100, 0)
    coord_map.inputs['Scale'].default_value = (coord_scale, coord_scale, coord_scale)
    links.new(tex_coord.outputs['Object'], coord_map.inputs['Vector'])

    # Separate XYZ for Z layer lines
    sep_xyz = nodes.new('ShaderNodeSeparateXYZ')
    sep_xyz.location = (-880, 260)
    links.new(coord_map.outputs['Vector'], sep_xyz.inputs['Vector'])

    # --- 1. SIDE WALLS: Realistic FDM Z-layer profile (flattened oval bead with sharp groove) ---
    # Phase = pi * Z / layer_height_mm
    z_div = nodes.new('ShaderNodeMath')
    z_div.operation = 'MULTIPLY'
    z_div.location = (-680, 340)
    z_div.inputs[1].default_value = math.pi / layer_height_mm
    links.new(sep_xyz.outputs['Z'], z_div.inputs[0])

    # Slight organic Z-wobble (very subtle extrusion variance along X/Y)
    wobble_noise = nodes.new('ShaderNodeTexNoise')
    wobble_noise.location = (-880, 520)
    wobble_noise.inputs['Scale'].default_value = 0.08
    wobble_noise.inputs['Detail'].default_value = 2.0
    links.new(coord_map.outputs['Vector'], wobble_noise.inputs['Vector'])

    wobble_amt = nodes.new('ShaderNodeMath')
    wobble_amt.operation = 'MULTIPLY'
    wobble_amt.location = (-680, 520)
    wobble_amt.inputs[1].default_value = 0.22
    links.new(wobble_noise.outputs['Fac'], wobble_amt.inputs[0])

    z_phase = nodes.new('ShaderNodeMath')
    z_phase.operation = 'ADD'
    z_phase.location = (-500, 380)
    links.new(z_div.outputs['Value'], z_phase.inputs[0])
    links.new(wobble_amt.outputs['Value'], z_phase.inputs[1])

    z_sin = nodes.new('ShaderNodeMath')
    z_sin.operation = 'SINE'
    z_sin.location = (-330, 380)
    links.new(z_phase.outputs['Value'], z_sin.inputs[0])

    z_abs = nodes.new('ShaderNodeMath')
    z_abs.operation = 'ABSOLUTE'
    z_abs.location = (-160, 380)
    links.new(z_sin.outputs['Value'], z_abs.inputs[0])

    # Power 0.55 creates broad rounded filament crest and sharp narrow inter-layer trough
    z_bead = nodes.new('ShaderNodeMath')
    z_bead.operation = 'POWER'
    z_bead.location = (10, 380)
    z_bead.inputs[1].default_value = 0.52
    links.new(z_abs.outputs['Value'], z_bead.inputs[0])

    # Layer-to-layer Z-banding (1D noise purely along Z so individual layers vary slightly)
    z_vec = nodes.new('ShaderNodeCombineXYZ')
    z_vec.location = (-680, 140)
    links.new(sep_xyz.outputs['Z'], z_vec.inputs['Z'])

    z_band_noise = nodes.new('ShaderNodeTexNoise')
    z_band_noise.location = (-480, 140)
    z_band_noise.inputs['Scale'].default_value = 1.8
    z_band_noise.inputs['Detail'].default_value = 3.0
    z_band_noise.inputs['Roughness'].default_value = 0.6
    links.new(z_vec.outputs['Vector'], z_band_noise.inputs['Vector'])

    z_band_map = nodes.new('ShaderNodeMapRange')
    z_band_map.location = (-280, 140)
    z_band_map.inputs['From Min'].default_value = 0.25
    z_band_map.inputs['From Max'].default_value = 0.75
    z_band_map.inputs['To Min'].default_value = 0.78
    z_band_map.inputs['To Max'].default_value = 1.18
    links.new(z_band_noise.outputs['Fac'], z_band_map.inputs['Value'])

    side_height = nodes.new('ShaderNodeMath')
    side_height.operation = 'MULTIPLY'
    side_height.location = (190, 320)
    links.new(z_bead.outputs['Value'], side_height.inputs[0])
    links.new(z_band_map.outputs['Result'], side_height.inputs[1])

    # --- 2. TOP & BOTTOM FACES: 45-deg Monotonic FDM Infill Lines + optional PEI grain ---
    infill_map = nodes.new('ShaderNodeMapping')
    infill_map.location = (-880, -220)
    infill_map.inputs['Rotation'].default_value = (0.0, 0.0, math.radians(infill_angle_deg))
    links.new(coord_map.outputs['Vector'], infill_map.inputs['Vector'])

    sep_infill = nodes.new('ShaderNodeSeparateXYZ')
    sep_infill.location = (-680, -220)
    links.new(infill_map.outputs['Vector'], sep_infill.inputs['Vector'])

    infill_phase = nodes.new('ShaderNodeMath')
    infill_phase.operation = 'MULTIPLY'
    infill_phase.location = (-500, -220)
    infill_phase.inputs[1].default_value = math.pi / infill_width_mm
    links.new(sep_infill.outputs['X'], infill_phase.inputs[0])

    infill_sin = nodes.new('ShaderNodeMath')
    infill_sin.operation = 'SINE'
    infill_sin.location = (-330, -220)
    links.new(infill_phase.outputs['Value'], infill_sin.inputs[0])

    infill_abs = nodes.new('ShaderNodeMath')
    infill_abs.operation = 'ABSOLUTE'
    infill_abs.location = (-160, -220)
    links.new(infill_sin.outputs['Value'], infill_abs.inputs[0])

    infill_bead = nodes.new('ShaderNodeMath')
    infill_bead.operation = 'POWER'
    infill_bead.location = (10, -220)
    infill_bead.inputs[1].default_value = 0.58
    links.new(infill_abs.outputs['Value'], infill_bead.inputs[0])

    # Subtle extrusion flow variation along top lines
    infill_var = nodes.new('ShaderNodeTexNoise')
    infill_var.location = (-330, -400)
    infill_var.inputs['Scale'].default_value = 0.25
    infill_var.inputs['Detail'].default_value = 3.0
    links.new(infill_map.outputs['Vector'], infill_var.inputs['Vector'])

    infill_var_map = nodes.new('ShaderNodeMapRange')
    infill_var_map.location = (-140, -400)
    infill_var_map.inputs['To Min'].default_value = 0.82
    infill_var_map.inputs['To Max'].default_value = 1.15
    links.new(infill_var.outputs['Fac'], infill_var_map.inputs['Value'])

    top_height = nodes.new('ShaderNodeMath')
    top_height.operation = 'MULTIPLY'
    top_height.location = (190, -220)
    links.new(infill_bead.outputs['Value'], top_height.inputs[0])
    links.new(infill_var_map.outputs['Result'], top_height.inputs[1])

    # --- 3. NORMAL-BASED MASK: Separate vertical/chamfer walls from flat top/bottom ---
    geom = nodes.new('ShaderNodeNewGeometry')
    geom.location = (-880, -580)

    sep_norm = nodes.new('ShaderNodeSeparateXYZ')
    sep_norm.location = (-680, -580)
    links.new(geom.outputs['Normal'], sep_norm.inputs['Vector'])

    abs_nz = nodes.new('ShaderNodeMath')
    abs_nz.operation = 'ABSOLUTE'
    abs_nz.location = (-500, -580)
    links.new(sep_norm.outputs['Z'], abs_nz.inputs[0])

    flat_mask = nodes.new('ShaderNodeMapRange')
    flat_mask.location = (-300, -580)
    flat_mask.clamp = True
    flat_mask.inputs['From Min'].default_value = 0.86
    flat_mask.inputs['From Max'].default_value = 0.96
    flat_mask.inputs['To Min'].default_value = 0.0
    flat_mask.inputs['To Max'].default_value = 1.0
    links.new(abs_nz.outputs['Value'], flat_mask.inputs['Value'])

    # --- 4. MICRO-GRAIN (Matte PETG / PETG-CF / PEI surface sparkle) ---
    micro_noise = nodes.new('ShaderNodeTexNoise')
    micro_noise.location = (-140, -760)
    micro_noise.inputs['Scale'].default_value = 6.5 if not pei_texture else 9.5
    micro_noise.inputs['Detail'].default_value = 6.0
    micro_noise.inputs['Roughness'].default_value = 0.72
    links.new(coord_map.outputs['Vector'], micro_noise.inputs['Vector'])

    # --- 5. BUMP CHAIN: Side Layer Bump + Top Infill Bump + Micro Grain Bump ---
    bump_side = nodes.new('ShaderNodeBump')
    bump_side.location = (380, -80)
    bump_side.inputs['Strength'].default_value = layer_bump_strength
    bump_side.inputs['Distance'].default_value = 0.14
    links.new(side_height.outputs['Value'], bump_side.inputs['Height'])

    bump_top = nodes.new('ShaderNodeBump')
    bump_top.location = (380, -300)
    bump_top.inputs['Strength'].default_value = infill_bump_strength
    bump_top.inputs['Distance'].default_value = 0.10
    links.new(top_height.outputs['Value'], bump_top.inputs['Height'])

    # Blend normals between side and top using flat_mask
    # Use a Vector Mix node (ShaderNodeMix with VECTOR)
    mix_norm = nodes.new('ShaderNodeMix')
    mix_norm.data_type = 'VECTOR'
    mix_norm.location = (560, -180)
    links.new(flat_mask.outputs['Result'], mix_norm.inputs['Factor'])
    links.new(bump_side.outputs['Normal'], mix_norm.inputs[4])  # A
    links.new(bump_top.outputs['Normal'], mix_norm.inputs[5])   # B

    # Final micro-grain bump on top of combined FDM normal
    bump_micro = nodes.new('ShaderNodeBump')
    bump_micro.location = (600, -420)
    bump_micro.inputs['Strength'].default_value = micro_grain_strength
    bump_micro.inputs['Distance'].default_value = 0.03
    links.new(micro_noise.outputs['Fac'], bump_micro.inputs['Height'])
    links.new(mix_norm.outputs[1], bump_micro.inputs['Normal'])

    links.new(bump_micro.outputs['Normal'], bsdf.inputs['Normal'])

    # --- 6. COMBINED GROOVE FACTOR for Color & Roughness modulation ---
    mix_height = nodes.new('ShaderNodeMix')
    mix_height.data_type = 'FLOAT'
    mix_height.location = (360, 140)
    links.new(flat_mask.outputs['Result'], mix_height.inputs['Factor'])
    links.new(side_height.outputs['Value'], mix_height.inputs[2])  # A
    links.new(top_height.outputs['Value'], mix_height.inputs[3])   # B

    # Roughness: crests are satin (roughness_base), grooves are rougher (roughness_groove)
    rough_map = nodes.new('ShaderNodeMapRange')
    rough_map.location = (540, 60)
    rough_map.clamp = True
    rough_map.inputs['From Min'].default_value = 0.0
    rough_map.inputs['From Max'].default_value = 1.0
    rough_map.inputs['To Min'].default_value = roughness_groove
    rough_map.inputs['To Max'].default_value = roughness_base
    links.new(mix_height.outputs[0], rough_map.inputs['Value'])
    links.new(rough_map.outputs['Result'], bsdf.inputs['Roughness'])

    # Base Color: subtle darkening in FDM grooves + Ambient Occlusion crevices
    groove_color = (
        base_color[0] * groove_tint,
        base_color[1] * groove_tint,
        base_color[2] * groove_tint,
        1.0,
    )
    color_mix = nodes.new('ShaderNodeMix')
    color_mix.data_type = 'RGBA'
    color_mix.location = (440, 320)
    color_mix.inputs[6].default_value = groove_color  # A (groove)
    color_mix.inputs[7].default_value = base_color    # B (crest)
    links.new(mix_height.outputs[0], color_mix.inputs['Factor'])

    ao = nodes.new('ShaderNodeAmbientOcclusion')
    ao.samples = 16
    ao.location = (380, 520)
    ao.inputs['Distance'].default_value = 4.0
    links.new(color_mix.outputs[2], ao.inputs['Color'])

    ao_mix = nodes.new('ShaderNodeMix')
    ao_mix.data_type = 'RGBA'
    ao_mix.blend_type = 'MULTIPLY'
    ao_mix.location = (580, 360)
    ao_mix.inputs['Factor'].default_value = 0.45
    links.new(color_mix.outputs[2], ao_mix.inputs[6])
    links.new(ao.outputs['AO'], ao_mix.inputs[7])
    links.new(ao_mix.outputs[2], bsdf.inputs['Base Color'])

    return mat


def build_metal_material(name, color=(0.76, 0.77, 0.79, 1.0), roughness=0.24, bump_scale=12.0, bump_strength=0.05):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = color
    bsdf.inputs['Metallic'].default_value = 1.0
    bsdf.inputs['Roughness'].default_value = roughness
    if bump_strength > 0:
        tc = nt.nodes.new('ShaderNodeTexCoord')
        ns = nt.nodes.new('ShaderNodeTexNoise')
        ns.inputs['Scale'].default_value = bump_scale
        ns.inputs['Detail'].default_value = 5.0
        bmp = nt.nodes.new('ShaderNodeBump')
        bmp.inputs['Strength'].default_value = bump_strength
        bmp.inputs['Distance'].default_value = 0.04
        nt.links.new(tc.outputs['Object'], ns.inputs['Vector'])
        nt.links.new(ns.outputs['Fac'], bmp.inputs['Height'])
        nt.links.new(bmp.outputs['Normal'], bsdf.inputs['Normal'])
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat


def build_pcb_material(name, color=(0.015, 0.14, 0.045, 1.0)):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = color
    bsdf.inputs['Roughness'].default_value = 0.28
    set_input(bsdf, ['Coat Weight', 'Clearcoat'], 0.45)
    set_input(bsdf, ['Coat Roughness', 'Clearcoat Roughness'], 0.16)

    # Subtle copper-trace relief under solder mask
    tc = nt.nodes.new('ShaderNodeTexCoord')
    wv = nt.nodes.new('ShaderNodeTexWave')
    wv.wave_type = 'BANDS'
    wv.bands_direction = 'DIAGONAL'
    wv.inputs['Scale'].default_value = 0.8
    wv.inputs['Distortion'].default_value = 0.5
    bmp = nt.nodes.new('ShaderNodeBump')
    bmp.inputs['Strength'].default_value = 0.05
    bmp.inputs['Distance'].default_value = 0.02
    nt.links.new(tc.outputs['Object'], wv.inputs['Vector'])
    nt.links.new(wv.outputs['Fac'], bmp.inputs['Height'])
    nt.links.new(bmp.outputs['Normal'], bsdf.inputs['Normal'])
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat


def build_lipo_foil_material(name):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = (0.78, 0.80, 0.83, 1.0)
    bsdf.inputs['Metallic'].default_value = 0.90
    bsdf.inputs['Roughness'].default_value = 0.27

    tc = nt.nodes.new('ShaderNodeTexCoord')
    ns = nt.nodes.new('ShaderNodeTexNoise')
    ns.inputs['Scale'].default_value = 0.12
    ns.inputs['Detail'].default_value = 4.0
    ns.inputs['Roughness'].default_value = 0.55
    bmp = nt.nodes.new('ShaderNodeBump')
    bmp.inputs['Strength'].default_value = 0.12
    bmp.inputs['Distance'].default_value = 0.15
    nt.links.new(tc.outputs['Object'], ns.inputs['Vector'])
    nt.links.new(ns.outputs['Fac'], bmp.inputs['Height'])
    nt.links.new(bmp.outputs['Normal'], bsdf.inputs['Normal'])
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat


def build_kapton_material(name):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = (0.72, 0.34, 0.015, 1.0)
    bsdf.inputs['Roughness'].default_value = 0.14
    set_input(bsdf, ['Coat Weight', 'Clearcoat'], 0.7)
    set_input(bsdf, ['Coat Roughness', 'Clearcoat Roughness'], 0.08)
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat


def build_ceramic_material(name):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = (0.72, 0.65, 0.54, 1.0)
    bsdf.inputs['Roughness'].default_value = 0.34
    set_input(bsdf, ['Coat Weight', 'Clearcoat'], 0.18)
    tc = nt.nodes.new('ShaderNodeTexCoord')
    ns = nt.nodes.new('ShaderNodeTexNoise')
    ns.inputs['Scale'].default_value = 8.0
    ns.inputs['Detail'].default_value = 4.0
    bmp = nt.nodes.new('ShaderNodeBump')
    bmp.inputs['Strength'].default_value = 0.06
    bmp.inputs['Distance'].default_value = 0.03
    nt.links.new(tc.outputs['Object'], ns.inputs['Vector'])
    nt.links.new(ns.outputs['Fac'], bmp.inputs['Height'])
    nt.links.new(bmp.outputs['Normal'], bsdf.inputs['Normal'])
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat


def build_glass_bezel_material(name):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = (0.006, 0.007, 0.009, 1.0)
    bsdf.inputs['Roughness'].default_value = 0.035
    set_input(bsdf, ['IOR'], 1.52)
    set_input(bsdf, ['Coat Weight', 'Clearcoat'], 1.0)
    set_input(bsdf, ['Coat Roughness', 'Clearcoat Roughness'], 0.02)
    nt.links.new(bsdf.outputs['BSDF'], out.inputs['Surface'])
    return mat


def enhance_screen_material(mat, emission_strength=1.15):
    """Keep existing screen UI image texture but make it look like real glossy AMOLED glass in studio."""
    if not mat or not mat.use_nodes:
        return
    nt = mat.node_tree
    bsdf = next((n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'), None)
    if bsdf:
        bsdf.inputs['Roughness'].default_value = 0.04
        set_input(bsdf, ['Coat Weight', 'Clearcoat'], 1.0)
        set_input(bsdf, ['Coat Roughness', 'Clearcoat Roughness'], 0.02)
        set_input(bsdf, ['Emission Strength'], emission_strength)


def setup_bright_product_studio(scene, floor_z=-4.2, center=(0.0, 0.0, 10.0), scale=1.0):
    """
    Sets up a clean bright-grey/off-white product photography studio (like photo_fdm_studio.jpg)
    with a raking key softbox that reveals FDM layer lines & monotonic infill crispness,
    a soft cool fill light, and a crisp rim strip light.
    """
    # Remove old lights & old floor/backdrop
    for obj in list(bpy.data.objects):
        if obj.type == 'LIGHT':
            bpy.data.objects.remove(obj, do_unlink=True)
        elif obj.name.lower() in ('studio_floor', 'floor', 'studio_sweep', 'backdrop'):
            bpy.data.objects.remove(obj, do_unlink=True)

    # Clean light-grey studio world (subtle ambient bounce, not flat)
    world = scene.world
    if world is None:
        world = bpy.data.worlds.new("StudioWorld")
        scene.world = world
    world.use_nodes = True
    wnt = world.node_tree
    wnt.nodes.clear()
    wout = wnt.nodes.new('ShaderNodeOutputWorld')
    wbg = wnt.nodes.new('ShaderNodeBackground')
    wbg.inputs['Color'].default_value = (0.72, 0.74, 0.77, 1.0)
    wbg.inputs['Strength'].default_value = 0.42
    wnt.links.new(wbg.outputs['Background'], wout.inputs['Surface'])

    # Seamless studio sweep floor (large smooth matte off-white surface)
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=900 * scale)
    fmesh = bpy.data.meshes.new("Studio_Floor_Mesh")
    bm.to_mesh(fmesh)
    bm.free()
    floor = bpy.data.objects.new("Studio_Floor", fmesh)
    scene.collection.objects.link(floor)
    floor.location = (center[0], center[1], floor_z)
    fmat = bpy.data.materials.get("StudioBrightFloor") or bpy.data.materials.new("StudioBrightFloor")
    fmat.use_nodes = True
    fnt = fmat.node_tree
    fnt.nodes.clear()
    fout = fnt.nodes.new('ShaderNodeOutputMaterial')
    fbsdf = fnt.nodes.new('ShaderNodeBsdfPrincipled')
    fbsdf.inputs['Base Color'].default_value = (0.76, 0.77, 0.78, 1.0)
    fbsdf.inputs['Roughness'].default_value = 0.62
    set_input(fbsdf, ['Specular IOR Level', 'Specular'], 0.25)
    fnt.links.new(fbsdf.outputs['BSDF'], fout.inputs['Surface'])
    floor.data.materials.append(fmat)

    cx, cy, cz = center

    def add_area_light(name, loc, target, energy, size_x, size_y, color=(1.0, 1.0, 1.0), spread_deg=85.0):
        ldata = bpy.data.lights.new(name=name, type='AREA')
        ldata.shape = 'RECTANGLE'
        ldata.size = size_x * scale
        ldata.size_y = size_y * scale
        ldata.energy = energy * (scale ** 2)
        ldata.color = color
        if hasattr(ldata, 'spread'):
            ldata.spread = math.radians(spread_deg)
        lobj = bpy.data.objects.new(name=name, object_data=ldata)
        scene.collection.objects.link(lobj)
        lobj.location = (cx + loc[0] * scale, cy + loc[1] * scale, cz + loc[2] * scale)
        direction = Vector((cx + target[0] * scale, cy + target[1] * scale, cz + target[2] * scale)) - lobj.location
        lobj.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
        return lobj

    # 1. Raking Key Softbox (warm-neutral, low-medium elevation ~36 deg -> makes FDM layers & top infill POP!)
    add_area_light(
        "Key_Softbox",
        loc=(-155, -95, 130),
        target=(0, 0, 0),
        energy=125000,
        size_x=110,
        size_y=85,
        color=(1.0, 0.985, 0.965),
        spread_deg=72.0,
    )

    # 2. Soft Cool Fill Softbox (opposite side, keeps shadows clean & readable)
    add_area_light(
        "Fill_Softbox",
        loc=(175, -105, 145),
        target=(0, 0, 0),
        energy=55000,
        size_x=150,
        size_y=120,
        color=(0.94, 0.97, 1.0),
        spread_deg=95.0,
    )

    # 3. Back-Top Rim Strip Light (carves crisp highlight along chamfered PETG edges & orange TPU)
    add_area_light(
        "Rim_Strip",
        loc=(25, 165, 115),
        target=(0, 0, 0),
        energy=95000,
        size_x=160,
        size_y=36,
        color=(1.0, 0.99, 0.98),
        spread_deg=65.0,
    )

    # 4. Subtle overhead diffuser to brighten studio floor cleanly
    add_area_light(
        "Top_Diffuser",
        loc=(0, 20, 260),
        target=(0, 0, 0),
        energy=42000,
        size_x=240,
        size_y=240,
        color=(0.99, 0.995, 1.0),
        spread_deg=110.0,
    )


def create_camera(scene, name, loc, target, lens=85.0, fstop=5.6, use_dof=True):
    cam = bpy.data.objects.get(name)
    if cam is None or cam.type != 'CAMERA':
        cdata = bpy.data.cameras.new(name)
        cam = bpy.data.objects.new(name, cdata)
        scene.collection.objects.link(cam)
    cam.location = Vector(loc)
    direction = Vector(target) - cam.location
    cam.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = lens
    cam.data.clip_start = 0.5
    cam.data.clip_end = 5000.0
    cam.data.dof.use_dof = use_dof
    if use_dof:
        cam.data.dof.focus_distance = direction.length
        cam.data.dof.aperture_fstop = fstop
    scene.camera = cam
    return cam


def create_redface_badge(
    collection,
    prefix="Redface",
    location=(0.0, 0.0, 0.0),
    rotation_euler=(0.0, 0.0, 0.0),
    diameter=14.5,
    thickness=0.50,
    mat_red=None,
    mat_black=None,
):
    """
    Creates a crisp 3D multi-material FDM HFR Redface inlay badge (red disc, black outer ring,
    two closed-U eyes, and O mouth) centered at `location` oriented by `rotation_euler`.
    """
    parent = bpy.data.objects.new(f"{prefix}_Root", None)
    collection.objects.link(parent)
    parent.location = Vector(location)
    parent.rotation_euler = Euler(rotation_euler, 'XYZ')

    scale = diameter / 14.5
    objs = [parent]

    def link_child(obj, mat):
        obj.parent = parent
        if mat:
            if obj.data.materials:
                obj.data.materials[0] = mat
            else:
                obj.data.materials.append(mat)
        objs.append(obj)
        return obj

    # 1. Red base disc
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=64,
        radius1=7.1 * scale, radius2=7.1 * scale, depth=thickness
    )
    dmesh = bpy.data.meshes.new(f"{prefix}_RedDiscMesh")
    bm.to_mesh(dmesh)
    bm.free()
    red_disc = bpy.data.objects.new(f"{prefix}_RedDisc", dmesh)
    collection.objects.link(red_disc)
    link_child(red_disc, mat_red)

    # 2. Black outer ring (hollow cylinder)
    bm = bmesh.new()
    segs = 64
    r_in = 7.05 * scale
    r_out = 8.1 * scale
    hz = (thickness * 1.06) * 0.5
    top_in, top_out, bot_in, bot_out = [], [], [], []
    for i in range(segs):
        a = 2 * math.pi * i / segs
        ca, sa = math.cos(a), math.sin(a)
        top_in.append(bm.verts.new((ca * r_in, sa * r_in, hz)))
        top_out.append(bm.verts.new((ca * r_out, sa * r_out, hz)))
        bot_in.append(bm.verts.new((ca * r_in, sa * r_in, -hz)))
        bot_out.append(bm.verts.new((ca * r_out, sa * r_out, -hz)))
    for i in range(segs):
        j = (i + 1) % segs
        bm.faces.new((top_in[i], top_out[i], top_out[j], top_in[j]))
        bm.faces.new((bot_out[i], bot_in[i], bot_in[j], bot_out[j]))
        bm.faces.new((top_out[i], bot_out[i], bot_out[j], top_out[j]))
        bm.faces.new((bot_in[i], top_in[i], top_in[j], bot_in[j]))
    mesh = bpy.data.meshes.new(f"{prefix}_RingMesh")
    bm.to_mesh(mesh)
    bm.free()
    ring_obj = bpy.data.objects.new(f"{prefix}_BlackRing", mesh)
    collection.objects.link(ring_obj)
    link_child(ring_obj, mat_black)

    # 3. Mouth 'O' ring (slightly below center)
    bm = bmesh.new()
    segs = 48
    mr_in = 1.45 * scale
    mr_out = 2.60 * scale
    my = -2.1 * scale
    hz = (thickness * 1.12) * 0.5
    top_in, top_out, bot_in, bot_out = [], [], [], []
    for i in range(segs):
        a = 2 * math.pi * i / segs
        ca, sa = math.cos(a), math.sin(a)
        top_in.append(bm.verts.new((ca * mr_in, my + sa * mr_in, hz)))
        top_out.append(bm.verts.new((ca * mr_out, my + sa * mr_out, hz)))
        bot_in.append(bm.verts.new((ca * mr_in, my + sa * mr_in, -hz)))
        bot_out.append(bm.verts.new((ca * mr_out, my + sa * mr_out, -hz)))
    for i in range(segs):
        j = (i + 1) % segs
        bm.faces.new((top_in[i], top_out[i], top_out[j], top_in[j]))
        bm.faces.new((bot_out[i], bot_in[i], bot_in[j], bot_out[j]))
        bm.faces.new((top_out[i], bot_out[i], bot_out[j], top_out[j]))
        bm.faces.new((bot_in[i], top_in[i], top_in[j], bot_in[j]))
    mmesh = bpy.data.meshes.new(f"{prefix}_MouthMesh")
    bm.to_mesh(mmesh)
    bm.free()
    mouth_obj = bpy.data.objects.new(f"{prefix}_MouthO", mmesh)
    collection.objects.link(mouth_obj)
    link_child(mouth_obj, mat_black)

    # 4. Two closed-U eyes (semicircular arcs facing down: U U)
    for idx, ex in enumerate((-2.75 * scale, 2.75 * scale)):
        bm = bmesh.new()
        segs = 24
        er_in = 1.15 * scale
        er_out = 2.10 * scale
        ey = 2.85 * scale
        hz = (thickness * 1.12) * 0.5
        top_in, top_out, bot_in, bot_out = [], [], [], []
        for i in range(segs + 1):
            a = math.pi + math.pi * i / segs  # bottom half of circle (U shape)
            ca, sa = math.cos(a), math.sin(a)
            top_in.append(bm.verts.new((ex + ca * er_in, ey + sa * er_in, hz)))
            top_out.append(bm.verts.new((ex + ca * er_out, ey + sa * er_out, hz)))
            bot_in.append(bm.verts.new((ex + ca * er_in, ey + sa * er_in, -hz)))
            bot_out.append(bm.verts.new((ex + ca * er_out, ey + sa * er_out, -hz)))
        for i in range(segs):
            bm.faces.new((top_in[i], top_out[i], top_out[i + 1], top_in[i + 1]))
            bm.faces.new((bot_out[i], bot_in[i], bot_in[i + 1], bot_out[i + 1]))
            bm.faces.new((top_out[i], bot_out[i], bot_out[i + 1], top_out[i + 1]))
            bm.faces.new((bot_in[i], top_in[i], top_in[i + 1], bot_in[i + 1]))
        # Cap ends
        bm.faces.new((top_in[0], bot_in[0], bot_out[0], top_out[0]))
        bm.faces.new((top_out[-1], bot_out[-1], bot_in[-1], top_in[-1]))
        emesh = bpy.data.meshes.new(f"{prefix}_EyeMesh_{idx}")
        bm.to_mesh(emesh)
        bm.free()
        eye_obj = bpy.data.objects.new(f"{prefix}_EyeU_{idx}", emesh)
        collection.objects.link(eye_obj)
        link_child(eye_obj, mat_black)

    return parent
