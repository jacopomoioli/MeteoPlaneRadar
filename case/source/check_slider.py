"""v6 slider checks: knob following along the travel, protrusion vs the round surface, lost motion
(knob held, every tilt around many pivots), funnel catch range."""
import sys, math, numpy as np
import case_model as B
P = B.build_all(); ys = B.SW_KNOB_Y
iv = lambda a, b: (a ^ b).volume()
crop = B.box(26, 47, ys - 14, ys + 9, -9, 1)
bd = B.board_model()
knob = B.box(31.9, 34.8, ys - 0.75, ys + 0.75, -3.45, -2.75)
bd_nk = bd - B.box(31.95, 35, ys - 0.8, ys + 0.8, -3.5, -2.7)
others = (P['module'] + P['ring'] + P['centering'] + P['plunger_RST'] + P['plunger_BOOT'] + bd_nk + P['cup']) ^ crop
t = 0.0; DV = np.array(B.slider_dir())
out = {}
# 1 along the whole travel: slider vs everything; knob moved by the slider (its Y follows), fork must not hit it
worst = 0; kgap = []
for s in np.arange(B.S_MIN, B.S_MAX + 1e-6, 0.1):
    sl = B.slider(s=s)
    worst = max(worst, iv(sl, others))
    k = knob.translate([0, DV[1] * s, 0])
    kgap.append(iv(sl, k))
out['slider vs case/board over the full travel (mm3)'] = round(worst, 4)
out['fork vs knob following the travel (mm3)'] = round(max(kgap), 4)
# 2 protrusion of the grip tip above the round surface R40.5 at every position
SL0 = B.slider(); mv = np.array(SL0.to_mesh().vert_properties)[:, :3]
tip = mv[np.argmax(mv @ np.array([math.cos(t), math.sin(t), 0]))]
pr = [round(float(tip[0] - math.sqrt(B.R_OUT ** 2 - (tip[1] + s) ** 2)), 3) for s in (B.S_MIN, -1.3, 0, B.S_MAX)]
out['grip protrusion above the surface at s=min,-1.3,0,max (mm)'] = pr
# same measure for the v5 slider (moved along Y) for comparison
pr5 = [round(float(np.hypot(42.2, ys + d)) - B.R_OUT, 3) for d in (-2.45, -1.2, 0, 1.75)]
out['v5 protrusion for comparison (mm)'] = pr5
# 3 lost motion: knob held, search tilts of the slider (about Z and about the travel axis) around pivots
OB = (P['module'] + bd + P['ring']) ^ crop
assert iv(SL0, OB) < 2e-4
F = tip - np.array([math.cos(t), math.sin(t), 0]) * 0.8; F[2] = B.SW_ZB + 1.5
def mv_(m, ax, piv, th):
    return m.translate(list(-piv)).rotate(list(np.array(ax) * th)).translate(list(piv))
def rot(p, ax, th):
    th = math.radians(th); ax = np.array(ax, float); ax /= np.linalg.norm(ax)
    return p * math.cos(th) + np.cross(ax, p) * math.sin(th) + ax * (ax @ p) * (1 - math.cos(th))
best = (0, None)
DU = np.array([math.cos(t), math.sin(t), 0])
piv_list = [(np.array([0, 0, 1]), np.array([u, ys + v, B.SW_ZB + 1.5])) for u in np.arange(31, 44, 1.0) for v in np.arange(-7, 5.1, 1.0)]
piv_list += [(DV, np.array([38, ys, z])) for z in np.arange(-8, 1.1, 1.0)]
for ax, piv in piv_list:
    for sg in (1, -1):
        lo, hi = 0.0, 8.0
        if iv(mv_(SL0, ax, piv, sg * hi), OB) < 2e-4: lo = hi
        else:
            for _ in range(9):
                mid = (lo + hi) / 2
                if iv(mv_(SL0, ax, piv, sg * mid), OB) < 2e-4: lo = mid
                else: hi = mid
        dF = rot(F - piv, ax, sg * lo) + piv - F
        d = abs(dF @ DV)
        if d > best[0]: best = (d, (tuple(np.round(ax, 2)), tuple(np.round(piv, 1)), round(sg * lo, 2)))
# pure translation along the travel with the knob held
tr = 0
while tr < 1 and iv(SL0.translate(list(DV * (tr + 0.01))), OB) < 2e-4: tr += 0.01
out['grip travel with the knob held: pure sliding (mm)'] = round(tr, 2)
out['grip travel with the knob held: worst tilt (mm)'] = round(best[0], 2)
out['worst tilt detail'] = str(best[1])
# 4 funnel: largest knob offset that still lands on the lead-in (not on the flat prong top)
out['funnel catch range (mm, either side)'] = round(0.84 + 0.5 - 0.75, 2)
for k, v in out.items(): print(k, ':', v)
