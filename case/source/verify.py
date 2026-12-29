import sys, math, json, numpy as np
from pathlib import Path
import case_model as B
from case_model import Manifold, box, cyl, ubox, polar, ADD

P = B.build_all()
board = B.board_model()
WR = P['centering']
rep = {}
iv = lambda a, b: (a ^ b).volume()
U = lambda l: Manifold.batch_boolean(l, ADD)
R = lambda v: round(v, 3)

def gap_along(a, b, d, step=0.02, maxd=3.0):
    d = np.asarray(d, float); d /= np.linalg.norm(d); s = 0.0
    while s < maxd:
        if iv(a.translate(list(d * s)), b) > 1e-4: return round(s, 2)
        s += step
    return None

mod_set = U([P['module'], P['plunger_BOOT'], P['plunger_RST'], P['slider']])
SL = P['slider']

# 1 static interference (assembled, locked)
fit = {}
names = ['ring', 'module', 'cup', 'centering', 'plunger_BOOT', 'plunger_RST', 'slider', 'pin_R', 'pin_L']
for i, a in enumerate(names):
    for b in names[i + 1:]:
        v = iv(P[a], P[b])
        if v > 1e-4 or a in ('ring', 'cup'):
            fit[f'{a} x {b}'] = R(v)
    fit[f'board x {a}'] = R(iv(board, P[a]))
rep['1_static_interference_mm3'] = fit

# 2 gaps
g = {}
g['glass -> lip (board +Z)'] = gap_along(board, P['ring'], (0, 0, 1), 0.01, 1)
g['standoffs -> centering ring (board -Z)'] = gap_along(board, WR, (0, 0, -1), 0.01, 1)
g['centering ring -> cup collar (-Z)'] = gap_along(WR, P['cup'], (0, 0, -1), 0.01, 1)
for d, lab in (((1, 0, 0), '+X'), ((0, 1, 0), '+Y'), ((-0.7, -0.7, 0), 'diag')):
    g['centering ring vs standoffs play ' + lab] = gap_along(WR, board, d, 0.01, 1)
g['centering tab play in module channel +Y'] = gap_along(WR, P['module'], (0, 1, 0), 0.01, 1)
g['centering tab play in module channel -Y'] = gap_along(WR, P['module'], (0, -1, 0), 0.01, 1)
def rot_gap(a, b, sgn):
    for k in range(0, 200):
        if iv(a.rotate([0, 0, sgn * 0.02 * k]), b) > 1e-4: return round(0.02 * k, 2)
    return None
BW = board + WR
g['display+ring rotation play vs module (deg, +)'] = rot_gap(BW, P['module'], 1)
g['display+ring rotation play vs module (deg, -)'] = rot_gap(BW, P['module'], -1)
g['board radial play at glass (+X)'] = gap_along(board, P['ring'], (1, 0, 0), 0.02, 3)
for k in ('plunger_BOOT', 'plunger_RST'):
    g[k + ' -> button tip'] = gap_along(P[k], board, (-1, 0, 0), 0.01, 1)
    g[k + ' outward float'] = gap_along(P[k], P['module'], (1, 0, 0), 0.01, 1)
g['slider -> knob +Y'] = gap_along(P['slider'], board, (0, 1, 0), 0.01, 1)
g['slider -> knob -Y'] = gap_along(P['slider'], board, (0, -1, 0), 0.01, 1)
SLOBS = P['module'] + P['ring']
g['slider travel +Y (to the buttons)'] = gap_along(SL, SLOBS, (0, 1, 0), 0.05, 5)
g['slider travel -Y (to OFF)'] = gap_along(SL, SLOBS, (0, -1, 0), 0.05, 5)
g['slider play X out'] = gap_along(SL, P['module'], (1, 0, 0), 0.01, 1)
g['slider play X in (switch housing)'] = gap_along(SL, board, (-1, 0, 0), 0.01, 1)
g['slider play Z +'] = gap_along(SL, P['module'], (0, 0, 1), 0.01, 1)
g['slider play Z -'] = gap_along(SL, P['module'], (0, 0, -1), 0.01, 1)
def rot_gap2(a, b, axis, c):
    for k in range(0, 300):
        ang = 0.05 * k
        m = a.translate([-c[0], -c[1], -c[2]]).rotate([ang * axis[0], ang * axis[1], ang * axis[2]]).translate(list(c))
        if iv(m, b) > 1e-4: return round(ang, 2)
    return None
cc = (38.0, B.SW_KNOB_Y, B.SW_ZB + 1.5)
for ax, lab in (((1, 0, 0), 'roll about X'), ((-1, 0, 0), 'roll about -X'), ((0, 0, 1), 'yaw about Z'), ((0, 0, -1), 'yaw about -Z')):
    g['slider tilt play ' + lab + ' (deg)'] = rot_gap2(SL, P['module'] + board, ax, cc)
g['slider pushed through the slot from inside (sweep)'] = R(iv(U([P['slider'].translate([-0.5 * k, 0, 0]) for k in range(1, 16)]), P['module']))
for k in ('plunger_BOOT', 'plunger_RST'):
    g[k + ' radial play in hole (Y)'] = gap_along(P[k], P['module'], (0, 1, 0), 0.01, 1)
g['module -> cup shoulder (-Z)'] = gap_along(P['module'], P['cup'], (0, 0, -1), 0.01, 1)
g['module -> notch front end (+Z)'] = gap_along(P['module'], P['ring'], (0, 0, 1), 0.01, 1)
g['USB mouth depth below outer surface (mm)'] = round(B.R_OUT - B.USB_FACE_U, 2)
g['visible black border around display (mm)'] = round(B.LIP_R - B.VIEW_R, 2)
rep['2_gaps_mm'] = g

# 3 assembly sequence
seq = {}
sweep = U([board.translate([0, 0, -0.5 * k]) for k in range(1, 46)])
seq['display inserted from the back through the ring'] = R(iv(sweep, P['ring']))
msweep = U([mod_set.translate([0, 0, -0.5 * k]) for k in range(1, 30)])
seq['button module slid in from the back (vs ring+display)'] = R(iv(msweep, P['ring'] + board))
seq['centering ring put on the standoffs from the back (vs ring+display+module)'] = R(iv(U([WR.translate([0, 0, -0.5 * k]) for k in range(1, 20)]), P['ring'] + board + mod_set))
cup_in = P['cup'].rotate([0, 0, -B.TWIST])
csweep = U([cup_in.translate([0, 0, -0.5 * k]) for k in range(0, 30)])
seq['cup pushed in at insert angle (vs ring+display+module+centering)'] = R(iv(csweep, P['ring'] + board + mod_set + WR))
twist = {}
for psi in range(-30, 1, 2):
    c = P['cup'].rotate([0, 0, psi])
    twist[psi] = {'x ring (bayonet cam)': R(iv(c, P['ring'])), 'x display': R(iv(c, board)), 'x module/buttons': R(iv(c, mod_set)), 'x centering': R(iv(c, WR))}
seq['twist (deg, 0 = locked)'] = twist
lift = {}
for psi in (-30, -15, 0):
    lift[psi] = gap_along(P['cup'].rotate([0, 0, psi]), P['ring'], (0, 0, -1), 0.05, 6.0)
seq['cup pull-off free distance (None = comes off)'] = lift
rep['3_assembly'] = seq

# 4 USB plugs, SD card
def usb_plug(ang, tc, w, h, L=22.0):
    over = ubox(ang, B.USB_FACE_U + 0.05, B.USB_FACE_U + L, tc - w / 2, tc + w / 2, B.USB_ZC - h / 2, B.USB_ZC + h / 2)
    cable = polar(B.along_x(cyl(2.2, 0, 25, 24)).translate([B.USB_FACE_U + L, tc, B.USB_ZC]), ang)
    return over + cable
pl = {}
for name, (ang, tc) in B.USB.items():
    for lab, (w, h) in {'12.4x7.0': (12.4, 7.0), '12.8x8.4': (12.8, 8.4)}.items():
        pl[f'{name} plug {lab} x case'] = R(iv(usb_plug(ang, tc, w, h), P['ring'] + P['cup'] + mod_set))
rep['4_usb_plugs'] = pl
card = ubox(B.SD_ANG, B.SD_FACE_U - 13.0, B.SD_FACE_U + 2.0, -6.2, 4.8, -3.3, -2.5)
d = np.array([math.cos(math.radians(B.SD_ANG)), math.sin(math.radians(B.SD_ANG)), 0])
rep['5_sd_card_path_x_case'] = R(iv(U([card.translate(list(d * s)) for s in np.arange(0, 14, 1.0)]), P['ring'] + P['cup']))

# 6 tilt on the stand
st = P['stand']
right = st ^ box(30, 70, -90, 20, -90, 40); left = st ^ box(-70, -30, -90, 20, -90, 40)
mid = st - box(30, 70, -90, 20, -90, 40) - box(-70, -30, -90, 20, -90, 40)
stand_asm = U([mid, right.translate([B.PRELOAD_ARM, 0, 0]), left.translate([-B.PRELOAD_ARM, 0, 0])])
dev = U([P['ring'], P['cup'], mod_set, board, WR])
plugs = U([usb_plug(a, t, 12.8, 8.4) for a, t in B.USB.values()])
pins = P['pin_R'] + P['pin_L']
tilt = {}
for th in (-5, 0, 5, 10, 20, 30, 40, 45):
    rot = lambda m: m.translate([0, 0, -B.Z_P]).rotate([-th, 0, 0]).translate([0, 0, B.Z_P])
    dv = rot(dev)
    tilt[th] = {'device x stand': R(iv(dv, stand_asm)), 'pins x stand': R(iv(pins, stand_asm)),
                'thick plugs x stand': R(iv(rot(plugs), stand_asm)), 'lowest Y': round(dv.bounding_box()[1], 1)}
rep['6_tilt'] = tilt
rep['6_base_top_Y'] = -B.H_PIVOT

# 7 mass / COM / detent
rho = 1.24e-3
ms = [(P['ring'].volume() * rho * 0.8, B.to_trimesh(P['ring']).center_mass), (P['cup'].volume() * rho * 0.55, B.to_trimesh(P['cup']).center_mass),
      (38.0, np.array([0, 0, -1.0])), (38.0, np.array([0, 0, -18.0]))]
M = sum(m for m, _ in ms); C = sum(m * c for m, c in ms) / M
rep['7_device_mass_g(with 38 g battery)'] = round(M, 1)
rep['7_COM_in_front_of_pivot_mm'] = round(C[2] - B.Z_P, 1)
tq = M * 9.81e-3 * (C[2] - B.Z_P)
L = B.H_PIVOT; E = 3000.0
I = 2 * B.ARM_HW * ((B.ARM_T + B.ARM_T_BASE) / 2) ** 3 / 12
k = 3 * E * I / L ** 3
F = k * B.PRELOAD_ARM
rep['7_gravity_torque_Nmm'] = round(tq, 1)
rep['7_detent_hold_Nmm (2 arms, est.)'] = round(2 * F * 4.5, 1)
stand_m = P['stand'].volume() * rho * 0.45
zc0, zc1 = B.Z_P - 17.0, B.Z_P + 33.0
tip = {}
for th in (0, 20, 45):
    dz = C[2] - B.Z_P; a = math.radians(-th)
    z = B.Z_P + (C[1] * math.sin(a) + dz * math.cos(a))
    zs = (M * z + stand_m * (zc0 + zc1) / 2) / (M + stand_m)
    tip[th] = {'margin_front': round(zc1 - zs, 1), 'margin_back': round(zs - zc0, 1)}
rep['7_tipping_margins_mm'] = tip

# 8 battery
bat = {}
for name, (Lb, W, T) in {'103450 (10x34x50)': (50, 34, 10), '804050 (8x40x50)': (50, 40, 8), '113450 (11x34x50, deeper)': (50, 34, 11),
                         '603450x2 / 14x34x50': (50, 34, 14)}.items():
    z0 = B.Z_BACK + B.FLOOR + 0.05
    bb = box(-Lb / 2, Lb / 2, -W / 2, W / 2, z0, z0 + T)
    path = U([bb.translate([0, 0, s]) for s in np.arange(0, 22, 1.0)])   # dropped in from the front of the cup
    bat[name] = {'fits': R(iv(bb, P['cup']) + iv(bb, board) + iv(bb, WR)), 'insert path x cup': R(iv(path, P['cup']))}
rep['8_battery_mm3'] = bat

# 9 printability
orient = {'ring': lambda m: m.rotate([180, 0, 0]), 'module': lambda m: m, 'cup': lambda m: m, 'stand': lambda m: m.rotate([90, 0, 0]),
          'pin_R': lambda m: m.rotate([0, 90, 0]), 'plunger_BOOT': lambda m: m.rotate([0, -90, 0]),
          'plunger_RST': lambda m: m.rotate([0, -90, 0]), 'slider': lambda m: m, 'centering': lambda m: m}
pr = {}
for k, f in orient.items():
    m = f(P[k]); bb = m.bounding_box(); m = m.translate([0, 0, -bb[2]])
    t = B.to_trimesh(m); n = t.face_normals; a = t.area_faces; zc = t.triangles_center[:, 2]
    over = (n[:, 2] < -0.72) & (zc > 0.05)
    pr[k] = {'h': round(m.bounding_box()[5], 1), 'overhang_mm2': round(a[over].sum(), 1), 'bed_mm2': round(a[(n[:, 2] < -0.99) & (zc < 0.05)].sum(), 0),
             'overhang_max_z_extent': round(float(np.ptp(zc[over])) if over.any() else 0, 1)}
rep['9_printability'] = pr

json.dump(rep, open(Path(__file__).with_name('verify_report.json'), 'w'), indent=1, default=str)
print(json.dumps(rep, indent=1, default=str))
