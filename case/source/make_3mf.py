"""Write a Bambu Studio project (.3mf) for the Bambu Lab A1 0.4 with Bambu PLA Basic,
two plates (black parts / orange parts) and per-object print settings.
Takes the base settings (A1, PLA Basic @BBL A1, 0.20mm Standard @BBL A1) from the project in the parent folder.

The published project: FINAL_ALL=1 python3 make_3mf.py output.3mf"""
import sys, json, uuid, zipfile, io, numpy as np
from pathlib import Path
import case_model as B

if len(sys.argv) != 2:
    sys.exit('usage: make_3mf.py output.3mf')
OUT = sys.argv[1]
with zipfile.ZipFile(Path(__file__).resolve().parent.parent / 'meteoplaneradar-case-a1-pla.3mf') as z:
    TEMPLATE = z.read('Metadata/project_settings.config')
    SLICE_INFO = z.read('Metadata/slice_info.config')
BED = 256.0
STRIDE = BED * 1.2          # Bambu Studio places plate i at x = i * 1.2 * bed width

P = B.build_all()
def flat(m):
    bb = m.bounding_box(); return m.translate([-(bb[0] + bb[3]) / 2, -(bb[1] + bb[4]) / 2, -bb[2]])

# name, manifold (print orientation), plate, filament slot, (x, y) on plate, per-object settings
FINE = {'layer_height': '0.16'}
# higher quality for the small precise black parts: thinner layers, 3 walls, slow outer walls
Q = {'wall_loops': '3', 'outer_wall_speed': '60', 'inner_wall_speed': '120', 'top_surface_speed': '100'}
Q12 = dict(Q, layer_height='0.08', seam_position='aligned', wall_generator='classic', precise_outer_wall='1',
           outer_wall_speed='40', inner_wall_speed='80')   # v9: module at 0.08 mm, classic walls, precise outer wall
Q08 = dict(Q, layer_height='0.08', wall_generator='classic', precise_outer_wall='1', outer_wall_speed='40')
OBJ = [
 ('Anello frontale', flat(P['ring'].rotate([180, 0, 0])), 1, 1, (95, 128),
  dict(FINE, brim_type='no_brim', wall_loops='3')),
 ('Modulo tasti', flat(P['module']), 1, 1, (185, 128),
  dict(Q12, brim_type='no_brim', sparse_infill_density='100%')),
 ('Pulsante BOOT', flat(P['plunger_BOOT'].rotate([0, -90, 0])), 1, 1, (205, 108),
  dict(Q08, brim_type='outer_only', brim_width='3', sparse_infill_density='100%')),
 ('Pulsante RST', flat(P['plunger_RST'].rotate([0, -90, 0])), 1, 1, (205, 148),
  dict(Q08, brim_type='outer_only', brim_width='3', sparse_infill_density='100%')),
 ('Cursore ON-OFF', flat(P['slider']), 1, 1, (224, 128),
  dict(Q08, brim_type='outer_only', brim_width='3', sparse_infill_density='100%')),
 ('Coperchio posteriore', flat(P['cup']), 2, 2, (72, 140), dict(brim_type='no_brim')),
 ('Supporto', flat(P['stand'].rotate([90, 0, 0])), 2, 2, (180, 140),
  dict(wall_loops='4', sparse_infill_density='25%', brim_type='no_brim')),
 ('Anello di centraggio', flat(P['centering']), 2, 2, (180, 58),
  dict(brim_type='no_brim', wall_loops='3', sparse_infill_density='100%')),
 ('Perno 1', flat(P['pin_R'].rotate([0, 90, 0])), 2, 2, (60, 60),
  dict(wall_loops='4', sparse_infill_density='100%', brim_type='no_brim')),
 ('Perno 2', flat(P['pin_R'].rotate([0, 90, 0])), 2, 2, (84, 60),
  dict(wall_loops='4', sparse_infill_density='100%', brim_type='no_brim')),
]

import os
OBJ_ALL = list(OBJ)
if os.environ.get('ONLY_RING'):
    OBJ = [o for o in OBJ if o[0] == 'Anello frontale']
if os.environ.get('ONLY_ORANGE'):
    OBJ = [(n, m, 1, f, pos, st) for (n, m, pl, f, pos, st) in OBJ if pl == 2]
if os.environ.get('ONLY_REPRINT'):
    OBJ = [o for o in OBJ if o[0] == 'Modulo tasti'] + [(n, m, 1, 1, (95, 128), dict(st, layer_height='0.16')) for (n, m, pl, f, pos, st) in OBJ if n == 'Anello di centraggio']
if os.environ.get('ONLY_CENTER'):
    OBJ = [(n, m, 1, 1, (128, 128), dict(st, layer_height='0.16')) for (n, m, pl, f, pos, st) in OBJ if n == 'Anello di centraggio']
if os.environ.get('ONLY_SLIDER'):
    OBJ = [(n, m, 1, 1, (128, 128), st) for (n, m, pl, f, pos, st) in OBJ if n in ('Cursore ON-OFF')]
if os.environ.get('MOD_SLIDER'):
    OBJ = [o for o in OBJ if o[0] in ('Modulo tasti', 'Cursore ON-OFF')]
def smooth_zones(m_open=1.5, m_notch=2.8):
    """Smooth (no fuzzy) zones = each opening's outline offset by a constant margin -> rounded frames
    concentric to the opening they surround."""
    import math
    ex = []
    for ang, tc in B.USB.values():                      # USB-C: outer chamfer outline rrect(W+2, H+2, r1.8) + margin
        ex.append(B.hole_u(ang, B.rrect(B.USB_W + 2 + 2 * m_open, B.USB_H + 2 + 2 * m_open, 1.8 + m_open), 30, 46, tc, B.USB_ZC))
    t0, t1, z0, z1 = -9.4, 8.0, -6.8, 0.6                # microSD finger scoop outline
    ex.append(B.hole_u(B.SD_ANG, B.rrect(t1 - t0 + 2 * m_open, z1 - z0 + 2 * m_open, m_open), 30, 46, (t0 + t1) / 2, (z0 + z1) / 2))
    # twist-lock alignment marks near the back edge: engraved line (locked) and dot (insert position)
    ex.append(B.hole_u(B.LUG_ANG0, B.rrect(0.8 + 2 * m_open, 2.4 + 2 * m_open, m_open + 0.4), 30, 46, 0, B.Z_J + 1.8))
    ex.append(B.hole_u(B.LUG_ANG0 - B.TWIST, B.CrossSection.circle(0.9 + m_open, 48), 30, 46, 0, B.Z_J + 1.8))
    # button-module notch (+ its hidden tongue grooves): offset of the notch outline, rounded top corners
    da = math.degrees(m_notch / 40.5); ztop = B.Z_NOTCH + m_notch
    a0, a1 = B.NOTCH_A - da, B.NOTCH_B + da
    ex.append(B.sector(30, 46, a0 + da, a1 - da, B.Z_J - 3, ztop))
    ex.append(B.sector(30, 46, a0, a1, B.Z_J - 3, B.Z_NOTCH))
    for ac in (B.NOTCH_A, B.NOTCH_B):
        ex.append(B.hole_u(ac, B.CrossSection.circle(m_notch, 48), 30, 46, 0, B.Z_NOTCH))
    return sum(ex[1:], ex[0])

def seam_paint(ring_print, tr, rot):
    """Seam enforcers (paint_seam="4") on whole triangles, chosen in the device frame:
    - the two side faces of the button-module notch (covered by the module)
    - a narrow strip of the outer surface right above the module (full-circle layers)
    - the display window edge and the bore at 12 o'clock (the window edge faces down there: not visible)"""
    import math
    mm = ring_print.to_mesh(); V = np.asarray(mm.vert_properties)[:, :3]; F = np.asarray(mm.tri_verts)
    q = V - np.array(tr)
    a = math.radians(-rot); x = q[:, 0] * math.cos(a) - q[:, 1] * math.sin(a); y = q[:, 0] * math.sin(a) + q[:, 1] * math.cos(a)
    Vd = np.c_[x, -y, -q[:, 2]]                          # undo rotate([0,0,rot]) then rotate([180,0,0])
    C = Vd[F].mean(axis=1); R = np.hypot(C[:, 0], C[:, 1]); A = np.degrees(np.arctan2(C[:, 1], C[:, 0])); Z = C[:, 2]
    N = np.cross(Vd[F[:, 1]] - Vd[F[:, 0]], Vd[F[:, 2]] - Vd[F[:, 0]]); N /= np.linalg.norm(N, axis=1)[:, None] + 1e-12
    radial = np.c_[np.cos(np.radians(A)), np.sin(np.radians(A))]
    nr = np.abs((N[:, :2] * radial).sum(1))
    mid = (B.NOTCH_A + B.NOTCH_B) / 2
    notch_faces = (nr < 0.3) & (np.abs(N[:, 2]) < 0.3) & (R > 37.8) & (Z < B.Z_NOTCH + 0.05) & \
                  ((np.abs(A - B.NOTCH_A) < 2.5) | (np.abs(A - B.NOTCH_B) < 2.5))
    side = (nr > 0.5) & (np.abs(N[:, 2]) < 0.8)              # vertical walls and 45-degree bevels, no flat faces
    above = (R > 38.4) & (np.abs(A - mid) < 1.2) & (Z > B.Z_NOTCH - 0.1) & side
    top_in = (np.abs(A - 90.0) < 1.2) & side & (R < 38.2)       # window bevel + lip edge + bore at 12 o'clock
    sel = notch_faces | above | top_in
    print('seam paint: notch faces', int(notch_faces.sum()), 'above module', int(above.sum()), 'window/bore top', int(top_in.sum()))
    return ['4' if s_ else '' for s_ in sel]

def fuzzy_ring():
    """Front ring with fuzzy skin on its OUTER surface only: one modifier band (fuzzy on) that stays away from
    the display bore, the button-module notch and its tongue grooves, the USB-C openings and the microSD slot."""
    ROT = 90.0 - (-(B.NOTCH_A + B.NOTCH_B) / 2)        # notch facing the back of the plate (+Y): seam hides in it
    rr = P['ring'].rotate([180, 0, 0]).rotate([0, 0, ROT]); bb = rr.bounding_box()
    tr = [-(bb[0] + bb[3]) / 2, -(bb[1] + bb[4]) / 2, -bb[2]]
    band = B.revolve([(38.9, B.Z_J - 1.5), (42.5, B.Z_J - 1.5), (42.5, 8.0), (38.9, 8.0)])
    ex = smooth_zones()
    band = band - ex
    mod = band.rotate([180, 0, 0]).rotate([0, 0, ROT]).translate(tr)
    ring = rr.translate(tr)
    fz = dict(fuzzy_skin='external', fuzzy_skin_thickness='0.25', fuzzy_skin_point_distance='0.6',
              override_filament_scarf_seam_setting='1', seam_slope_type='none')
    paint = seam_paint(ring, tr, ROT)
    return ('Anello frontale fuzzy', ring, 1, 1, (128, 128), dict(FINE, brim_type='no_brim', wall_loops='3', fuzzy_skin='none', seam_position='aligned',
                 override_filament_scarf_seam_setting='1', seam_slope_type='external', seam_slope_conditional='1',
                 seam_slope_min_length='20', seam_slope_steps='20', seam_slope_inner_walls='1', seam_gap='10%'),
            [('Zona fuzzy skin (solo esterno)', mod, fz)], paint,
            [(0.0, 2.24, {'layer_height': '0.08'})])   # both 45-degree bevels (crest on the bed) at 0.08 mm
if os.environ.get('RING_FUZZY'):
    OBJ = [fuzzy_ring()]
if os.environ.get('FINAL_ALL'):
    fr = fuzzy_ring(); fr = (fr[0], fr[1], 1, 1, (95, 128)) + fr[5:]
    OBJ = [fr if o[0] == 'Anello frontale' else o for o in OBJ_ALL]
    OBJ += [('Anello frontale liscio (alternativa)', fr[1], 3, 1, (128, 128), fr[5], [], fr[7], fr[8])]   # same seam paint and fine bevel layers, no fuzzy
if os.environ.get('MOD_BTN'):
    OBJ = [o for o in OBJ if o[0] in ('Modulo tasti', 'Pulsante BOOT', 'Pulsante RST')]
if os.environ.get('SLIDER_BTN'):
    OBJ = [o for o in OBJ if o[0] in ('Pulsante BOOT', 'Pulsante RST', 'Cursore ON-OFF')]
if os.environ.get('NOW'):
    OBJ = [o for o in OBJ if o[0] in ('Modulo tasti', 'Pulsante BOOT', 'Pulsante RST', 'Cursore ON-OFF')] + [(n, m, 1, 1, (95, 128), dict(st, layer_height='0.16')) for (n, m, pl, f, pos, st) in OBJ if n == 'Anello di centraggio']
    OBJ += [(n, m, 1, 1, {'Perno 1': (180, 60), 'Perno 2': (200, 60)}[n], dict(st, layer_height='0.16')) for (n, m, pl, f, pos, st) in OBJ_ALL if n in ('Perno 1', 'Perno 2')]
if os.environ.get('ONLY_BUTTONS'):
    OBJ = [o for o in OBJ if o[0] in ('Modulo tasti', 'Pulsante BOOT', 'Pulsante RST', 'Cursore ON-OFF')]
# ------------------------------------------------------------------ project settings
cfg = json.loads(TEMPLATE)
cfg.update({
    'enable_support': '0',
    'wall_loops': '3',
    'sparse_infill_density': '15%',
    'sparse_infill_pattern': 'gyroid',
    'top_shell_layers': '5',
    'bottom_shell_layers': '4',
    'brim_type': 'auto_brim',
    'filament_colour': ['#000000', '#FF6A13', '#FFFFFF'],
})
cfg['different_settings_to_system'] = ['bottom_shell_layers;enable_support;sparse_infill_pattern;wall_loops', '', '', '', '']
for k in ('wipe_tower_x', 'wipe_tower_y'):
    pass
proj = json.dumps(cfg, indent=4)

# ------------------------------------------------------------------ meshes
def mesh_xml(oid, uid, m):
    mm = m.to_mesh()
    V = np.asarray(mm.vert_properties)[:, :3]; F = np.asarray(mm.tri_verts)
    out = io.StringIO()
    out.write('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
              'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
              'xmlns:BambuStudio="http://schemas.bambulab.com/package/2021" '
              'xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06" requiredextensions="p">\n'
              ' <metadata name="BambuStudio:3mfVersion">1</metadata>\n <resources>\n'
              f'  <object id="{oid}" p:UUID="{uid}" type="model">\n   <mesh>\n    <vertices>\n')
    for v in V:
        out.write(f'     <vertex x="{v[0]:.9g}" y="{v[1]:.9g}" z="{v[2]:.9g}"/>\n')
    out.write('    </vertices>\n    <triangles>\n')
    for f in F:
        out.write(f'     <triangle v1="{f[0]}" v2="{f[1]}" v3="{f[2]}"/>\n')
    out.write('    </triangles>\n   </mesh>\n  </object>\n </resources>\n <build/>\n</model>\n')
    return out.getvalue(), len(F)

files = {}
res, build, rels, objcfg = [], [], [], []
plates = {1: [], 2: [], 3: []} if os.environ.get("FINAL_ALL") else {1: [], 2: []} if not (os.environ.get('ONLY_RING') or os.environ.get('ONLY_BUTTONS') or os.environ.get('ONLY_ORANGE') or os.environ.get('NOW') or os.environ.get('ONLY_CENTER') or os.environ.get('ONLY_SLIDER') or os.environ.get('MOD_SLIDER') or os.environ.get('RING_FUZZY') or os.environ.get('MOD_BTN') or os.environ.get('SLIDER_BTN')) else {1: []}
def mesh_obj_xml(oid, m, typ, paint=None):
    mm = m.to_mesh()
    V = np.asarray(mm.vert_properties)[:, :3]; F = np.asarray(mm.tri_verts)
    out = io.StringIO()
    out.write(f'  <object id="{oid}" p:UUID="{uuid.uuid4()}" type="{typ}">\n   <mesh>\n    <vertices>\n')
    for v in V:
        out.write(f'     <vertex x="{v[0]:.9g}" y="{v[1]:.9g}" z="{v[2]:.9g}"/>\n')
    out.write('    </vertices>\n    <triangles>\n')
    for k, f in enumerate(F):
        ps = f' paint_seam="{paint[k]}"' if paint is not None and paint[k] else ''
        out.write(f'     <triangle v1="{f[0]}" v2="{f[1]}" v3="{f[2]}"{ps}/>\n')
    out.write('    </triangles>\n   </mesh>\n  </object>\n')
    return out.getvalue(), len(F)
HDR = ('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
       'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
       'xmlns:BambuStudio="http://schemas.bambulab.com/package/2021" '
       'xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06" requiredextensions="p">\n'
       ' <metadata name="BambuStudio:3mfVersion">1</metadata>\n <resources>\n')
nid = 1
lr = []
for i, entry in enumerate(OBJ):
    name, m, plate, fil, (px, py), settings = entry[:6]
    mods = entry[6] if len(entry) > 6 else []
    paint = entry[7] if len(entry) > 7 else None
    if len(entry) > 8 and entry[8]:
        lr.append(f'  <object id="{i + 1}">\n' + ''.join(f'   <range min_z="{a:.3f}" max_z="{b:.3f}">\n' + ''.join(f'    <option opt_key="{k}">{v}</option>\n' for k, v in o.items()) + '   </range>\n' for a, b, o in entry[8]) + '  </object>\n')
    vols = [(name, m, 'model', 'normal_part', {})] + [(mn, mm_, 'other', 'modifier_part', ms) for (mn, mm_, ms) in mods]
    vids = list(range(nid, nid + len(vols))); outer_id = nid + len(vols); nid = outer_id + 1
    path = f'/3D/Objects/object_{outer_id}.model'
    body, faces = '', []
    for vid, (vn, vm, typ, sub, vs) in zip(vids, vols):
        x, nf = mesh_obj_xml(vid, vm, typ, paint if sub == 'normal_part' else None); body += x; faces.append(nf)
    files[path[1:]] = HDR + body + ' </resources>\n <build/>\n</model>\n'
    rels.append(f' <Relationship Target="{path}" Id="rel-{i + 1}" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>')
    comps = ''.join(f'    <component p:path="{path}" objectid="{vid}" p:UUID="{uuid.uuid4()}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>\n' for vid in vids)
    res.append(f'  <object id="{outer_id}" p:UUID="{uuid.uuid4()}" type="model">\n   <components>\n' + comps + '   </components>\n  </object>')
    x = (plate - 1) * STRIDE + px
    build.append(f'  <item objectid="{outer_id}" p:UUID="{uuid.uuid4()}" transform="1 0 0 0 1 0 0 0 1 {x:.4f} {py:.4f} 0" printable="1"/>')
    s_ = [f'  <object id="{outer_id}">', f'    <metadata key="name" value="{name}"/>', f'    <metadata key="extruder" value="{fil}"/>']
    for k, v in settings.items():
        s_.append(f'    <metadata key="{k}" value="{v}"/>')
    s_.append(f'    <metadata face_count="{sum(faces)}"/>')
    for vid, (vn, vm, typ, sub, vs), nf in zip(vids, vols, faces):
        s_ += [f'    <part id="{vid}" subtype="{sub}">', f'      <metadata key="name" value="{vn}"/>',
               '      <metadata key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/>']
        for k, v in vs.items():
            s_.append(f'      <metadata key="{k}" value="{v}"/>')
        s_ += [f'      <mesh_stat face_count="{nf}" edges_fixed="0" degenerate_facets="0" facets_removed="0" facets_reversed="0" backwards_edges="0"/>',
               '    </part>']
    s_.append('  </object>')
    objcfg.append('\n'.join(s_))
    plates[plate].append(outer_id)

files['3D/3dmodel.model'] = (
    '<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
    'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
    'xmlns:BambuStudio="http://schemas.bambulab.com/package/2021" '
    'xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06" requiredextensions="p">\n'
    ' <metadata name="Application">BambuStudio-02.07.01.62</metadata>\n'
    ' <metadata name="BambuStudio:3mfVersion">1</metadata>\n'
    ' <metadata name="Title">Case Waveshare ESP32-S3 LCD 2.1 - v2</metadata>\n'
    ' <resources>\n' + '\n'.join(res) + '\n </resources>\n'
    f' <build p:UUID="{uuid.uuid4()}">\n' + '\n'.join(build) + '\n </build>\n</model>\n')
files['3D/_rels/3dmodel.model.rels'] = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'
                                        + '\n'.join(rels) + '\n</Relationships>\n')
files['_rels/.rels'] = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'
                        ' <Relationship Target="/3D/3dmodel.model" Id="rel-1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>\n'
                        '</Relationships>\n')
files['[Content_Types].xml'] = ('<?xml version="1.0" encoding="UTF-8"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">\n'
                                ' <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>\n'
                                ' <Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>\n'
                                ' <Default Extension="png" ContentType="image/png"/>\n'
                                ' <Default Extension="gcode" ContentType="text/x.gcode"/>\n</Types>\n')
plate_names = {1: 'Nero - anello fuzzy, modulo e tasti', 2: 'Arancio - coperchio, supporto, perni, centraggio', 3: 'Alternativa - anello frontale liscio'}
pl = []
for p, ids in plates.items():
    s = ['  <plate>', f'    <metadata key="plater_id" value="{p}"/>', f'    <metadata key="plater_name" value="{plate_names[p]}"/>',
         '    <metadata key="locked" value="false"/>', '    <metadata key="filament_map_mode" value="Auto For Flush"/>',
         '    <metadata key="filament_maps" value="1 1 1"/>',
         f'    <metadata key="thumbnail_file" value="Metadata/plate_{p}.png"/>']
    for oid in ids:
        s += ['    <model_instance>', f'      <metadata key="object_id" value="{oid}"/>',
              '      <metadata key="instance_id" value="0"/>', f'      <metadata key="identify_id" value="{100 + oid}"/>', '    </model_instance>']
    s.append('  </plate>')
    pl.append('\n'.join(s))
files['Metadata/model_settings.config'] = '<?xml version="1.0" encoding="UTF-8"?>\n<config>\n' + '\n'.join(objcfg) + '\n' + '\n'.join(pl) + '\n</config>\n'
files['Metadata/project_settings.config'] = proj
if lr:
    files['Metadata/layer_config_ranges.xml'] = '<?xml version="1.0" encoding="utf-8"?>\n<objects>\n' + ''.join(lr) + '</objects>\n'
files['Metadata/slice_info.config'] = SLICE_INFO

# plate thumbnails
try:
    from prender import render
    import trimesh
    for p, ids in plates.items():
        items = []
        for i, ent in enumerate(OBJ):
            name, m, plate, fil, (px, py), st = ent[:6]
            if plate != p: continue
            t = B.to_trimesh(m); t.apply_translation([px, py, 0])
            items.append((t, 'black' if fil == 1 else 'orange'))
        items.append((trimesh.creation.box((BED, BED, 0.5), trimesh.transformations.translation_matrix([BED / 2, BED / 2, -0.3])), (0.82, 0.82, 0.84)))
        render(items, f'/tmp/plate_{p}.png', view_dir=(0, -0.9, 1.0), up=(0, 0, 1), size=(512, 512), target=(BED / 2, BED / 2, 0))
        files[f'Metadata/plate_{p}.png'] = open(f'/tmp/plate_{p}.png', 'rb').read()
except Exception as e:
    print('thumbnail skipped:', e)

with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
    for k in ['[Content_Types].xml', '_rels/.rels', '3D/3dmodel.model', '3D/_rels/3dmodel.model.rels'] + \
             [k for k in files if k.startswith('3D/Objects')] + [k for k in files if k.startswith('Metadata')]:
        z.writestr(k, files[k])
print('written', OUT)
