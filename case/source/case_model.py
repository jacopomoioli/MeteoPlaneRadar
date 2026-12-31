"""
v2 - Case + tilt stand for Waveshare ESP32-S3-Touch-LCD-2.1
(front ring + back cup + U stand with pins).

Architecture
  * RING (front, black, fixed): holds the display (inserted from the back, glass against the lip),
    has the USB-C / microSD openings, and a notch where the BUTTON MODULE slides in from the back.
  * BUTTON MODULE (black): wall segment carrying the BOOT/RST plungers and the ON/OFF slider.
  * CUP (back, orange): twist-lock bayonet into the ring (replaces the magnets), posts that push the
    board standoffs forward (glass clamped against the lip), battery space, pivot pads.
  * STAND (orange) + 2 PINS: U-shaped yoke.

DEVICE FRAME: looking at the screen, X right, Y up, Z towards the viewer. Glass front at Z=3.4.
"""
import math, numpy as np
from manifold3d import Manifold, CrossSection, OpType

SEG, SEG_S = 192, 48
ADD = OpType.Add

# ---------------------------------------------------------------- board (Waveshare STEP)
G_R, G_Z0, G_Z1 = 37.5, 2.7, 3.4
VIEW_R = 26.94
STACK_R = 35.5
STANDOFFS = [(29.55, 13.65), (-29.55, 13.65), (18.05, -27.05), (-18.05, -27.05)]
STANDOFF_TIP_Z = -6.1
BTN = {'BOOT': 8.1, 'RST': 0.5}
BTN_Z, BTN_TIP_X = -3.05, 34.0
SW_KNOB_Y, SW_TRAVEL = -6.3, 1.75
USB = {'USB': (-45.0, +0.95), 'UART': (-135.0, -0.92)}
USB_FACE_U, USB_ZC = 36.57, -3.77
SD_ANG, SD_FACE_U = 135.0, 34.82
USB_W, USB_H = 13.8 - 2.0, 8.85 - 2.0   # USB-C openings (1 mm smaller per side than v2a)

# ---------------------------------------------------------------- main dimensions
R_OUT = 40.5          # ring + cup outer radius (D81)
R_BORE = 37.85        # ring bore: the D75 glass passes through it from the back
LIP_R = VIEW_R + 3.0  # lip opening: 3 mm of black border left around the visible display
Z_LIP0 = G_Z1         # lip underside = glass front
LIP_EDGE = 1.0        # vertical inner edge of the lip
CREST_H = 2.0         # 45 deg bevels up to a flat crest
Z_J = -11.5           # ring back face / joint with the cup
Z_NOTCH = -0.3        # front end of the button-module notch
NOTCH_A, NOTCH_B = -20.0, 18.0
Z_BACK = -25.5        # cup back face
FLOOR = 2.0
Z_P = (Z_J + Z_BACK) / 2   # pivot at mid height of the cup
# bayonet (lugs on the cup spigot, L-grooves in the ring wall)
SPIG_R0, SPIG_R1, SPIG_TOP = 35.5, 37.65, -8.4
N_LUG, LUG_W, TWIST, LUG_ANG0 = 3, 10.0, 30.0, 60.0
LUG_ZA, LUG_ZB, LUG_DR = -10.6, -8.95, 0.8
GR_R0, GR_R1, GR_ZTOP = 37.7, 38.6, -8.6
PRELOAD, BUMP, CLEAR = 0.10, 0.30, -0.40
JOINT_GAP = 0.2       # ring back face to cup shoulder (so the posts take the clamp load)
# stand
PAD_R, PAD_X = 6.75, 41.5
PIN_D, PIN_HOLE_D_ARM = 5.0, 5.4
ARM_T, ARM_T_BASE, ARM_HW, PRELOAD_ARM = 5.0, 9.0, 9.5, 0.4
H_PIVOT, BASE_T = 55.0, 5.5
N_DET = 36


# ================================================================ helpers
def cyl(r, z0, z1, seg=SEG):
    return Manifold.cylinder(z1 - z0, r, r, seg).translate([0, 0, z0])

def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])

def revolve(pts, deg=360.0, start=0.0, seg=SEG):
    m = CrossSection([pts]).revolve(seg, deg)
    return m.rotate([0, 0, start]) if start else m

def polar(m, ang):
    return m.rotate([0, 0, ang])

def ubox(ang, u0, u1, t0, t1, z0, z1):
    return polar(box(u0, u1, t0, t1, z0, z1), ang)

def rrect(w, h, r):
    r = min(r, w / 2 - 1e-3, h / 2 - 1e-3)
    c = CrossSection.circle(r, SEG_S)
    pts = [(-w/2 + r, -h/2 + r), (w/2 - r, -h/2 + r), (w/2 - r, h/2 - r), (-w/2 + r, h/2 - r)]
    return CrossSection.batch_hull([c.translate(p) for p in pts])

def along_x(m):
    return m.rotate([0, 90, 0])

def teardrop_cs(r, up=(0, 1)):
    c = CrossSection.circle(r, SEG_S)
    tip = CrossSection.square([0.01, 0.01], True).translate([up[0] * r * 1.414, up[1] * r * 1.414])
    return CrossSection.batch_hull([c, tip])

def hole_x(d, x0, x1, y, z, tear=True):
    cs = teardrop_cs(d / 2, (0, 1)) if tear else CrossSection.circle(d / 2, SEG_S)
    M = np.array([[0, 0, 1, x0], [1, 0, 0, y], [0, 1, 0, z]], float)
    return cs.extrude(x1 - x0).transform(M)

def hole_u(ang, cs, u0, u1, tc, zc):
    """extrude a (t,z) section along u (radial direction 'ang')"""
    M = np.array([[0, 0, 1, u0], [1, 0, 0, tc], [0, 1, 0, zc]], float)
    return polar(cs.extrude(u1 - u0).transform(M), ang)

def diamond_prism(length, half_diag):
    s = half_diag * math.sqrt(2)
    return Manifold.cube([s, length, s], True).rotate([0, 45, 0])

def sector(r0, r1, a0, a1, z0, z1):
    return revolve([(r0, z0), (r1, z0), (r1, z1), (r0, z1)], a1 - a0, a0, seg=720)

def lug_angles():
    return [LUG_ANG0 + i * 360.0 / N_LUG for i in range(N_LUG)]


# ================================================================ BOARD MODEL (for checks)
def board_model():
    p = [cyl(G_R, G_Z0, G_Z1), cyl(STACK_R, -0.5, G_Z0),
         cyl(STACK_R, -2.1, -0.5) ^ box(-33, 33, -30.2, 34, -3, 1),
         box(-11.4, 14.9, -33.0, -28.0, -4.04, 1.2)]
    for y in BTN.values():
        p += [box(30.34, 33.9, y - 2.35, y + 2.35, -4.0, -1.7), box(33.9, BTN_TIP_X, y - 0.9, y + 0.9, -3.41, -2.69)]
    p += [box(29.44, 31.9, -11.95, -2.7, -4.11, -1.4),
          box(31.9, 34.8, SW_KNOB_Y - 0.75, SW_KNOB_Y + 0.75, -3.45, -2.75)]
    for ang, tc in USB.values():
        p.append(ubox(ang, USB_FACE_U - 7.35, USB_FACE_U, tc - 4.47, tc + 4.47, -5.35, -2.19))
    p.append(ubox(SD_ANG, SD_FACE_U - 15.1, SD_FACE_U, -8.1, 6.68, -3.95, -1.5))
    p += [box(-33, -27.8, 1.16, 7.51, -5.15, -2.05), box(-33, -27.8, -7.76, -1.41, -5.15, -2.05),
          ubox(45, 29.0, 33.6, -7.2, 7.2, -5.23, -2.05), box(17.4, 25.0, 6.0, 11.2, -5.4, -2.0),
          cyl(30.0, -5.5, -2.1) ^ box(-26, 26, -24, 26, -6, 0)]
    for (x, y) in STANDOFFS:
        p.append(cyl(2.0, STANDOFF_TIP_Z, -2.1, SEG_S).translate([x, y, 0]))   # measured D4.0
    return Manifold.batch_boolean(p, ADD)


# ================================================================ RING (front, fixed)
def delta_at(beta, a):
    x = beta - (a - LUG_W / 2)
    if x >= 0: return PRELOAD
    if x >= -2.0: return BUMP
    if x >= -12.0: return CLEAR + (BUMP - CLEAR) * (x + 12.0) / 10.0
    return CLEAR

def ring():
    zt = Z_LIP0 + LIP_EDGE                 # top of the inner lip edge
    zc = zt + CREST_H                      # crest height
    prof = [(R_BORE, Z_J), (R_OUT - 0.4, Z_J), (R_OUT, Z_J + 0.4), (R_OUT, zt),
            (R_OUT - CREST_H, zc), (LIP_R + CREST_H, zc), (LIP_R, zt), (LIP_R, Z_LIP0), (R_BORE, Z_LIP0)]
    r = revolve(prof, start=0.937)
    cuts = []
    # ---- bayonet L-grooves (cam profile in 1-degree slices) + axial entries open to the back face
    for a in lug_angles():
        b0, b1 = a - TWIST - LUG_W / 2 - 1.0, a + LUG_W / 2 + 1.0
        for i in range(int(round(b1 - b0))):
            beta = b0 + i + 0.5
            d = delta_at(beta, a)
            zw = lambda rr: LUG_ZA + (rr - SPIG_R1) + d       # retaining wall surface (45 deg)
            r0, r1 = GR_R0 - 0.013 * (i % 2), GR_R1 + 0.013 * (i % 2)     # avoid coplanar slice walls
            pts = [(r0, zw(r0)), (r1, zw(r1)), (r1, GR_ZTOP + 0.013 * (i % 2)), (r0, GR_ZTOP + 0.013 * (i % 2))]
            cuts.append(revolve(pts, 1.02, b0 + i - 0.01, seg=360))
        e = a - TWIST
        cuts.append(revolve([(GR_R0, Z_J - 0.2), (GR_R1, Z_J - 0.2), (GR_R1, GR_ZTOP), (GR_R0, GR_ZTOP)],
                            LUG_W + 2.0, e - LUG_W / 2 - 1.0, seg=360))
    # ---- USB-C openings (overmold size) with an outer chamfer
    for ang, tc in USB.values():
        cuts.append(hole_u(ang, rrect(USB_W, USB_H, 0.8), 30.0, 45.0, tc, USB_ZC))
        ch = Manifold.batch_hull([hole_u(ang, rrect(USB_W, USB_H, 0.8), R_OUT - 0.9, R_OUT - 0.89, tc, USB_ZC),
                                  hole_u(ang, rrect(USB_W + 2, USB_H + 2, 1.8), R_OUT + 0.11, R_OUT + 0.12, tc, USB_ZC)])
        cuts.append(ch)
    # ---- microSD slot + finger scoop
    cuts.append(ubox(SD_ANG, 33.0, 45.0, -7.0, 5.6, -4.25, -1.75))
    cuts.append(Manifold.batch_hull([ubox(SD_ANG, 38.9, 39.0, -7.2, 5.8, -5.0, -1.0),
                                     ubox(SD_ANG, R_OUT + 0.3, R_OUT + 0.4, -9.4, 8.0, -6.8, 0.6)]))
    # ---- notch for the button module (open to the back) + tongue grooves on both sides
    cuts.append(sector(R_BORE - 0.5, R_OUT + 1, NOTCH_A, NOTCH_B, Z_J - 1, Z_NOTCH))
    dA = math.degrees(1.2 / 39.0)
    cuts.append(sector(38.55, 39.75, NOTCH_A - dA, NOTCH_A + 0.01, Z_J - 1, Z_NOTCH))
    cuts.append(sector(38.55, 39.75, NOTCH_B - 0.01, NOTCH_B + dA, Z_J - 1, Z_NOTCH))
    # ---- alignment marks near the back edge: line = locked, dot = insert position of the cup mark
    cuts.append(polar(box(R_OUT - 0.5, R_OUT + 1, -0.4, 0.4, Z_J + 0.6, Z_J + 3.0), LUG_ANG0))
    cuts.append(polar(Manifold.sphere(0.9, 24).translate([R_OUT, 0, Z_J + 1.8]), LUG_ANG0 - TWIST))
    return r - Manifold.batch_boolean(cuts, ADD)


# ================================================================ BUTTON MODULE (slides into the notch)
MOD_GAP_DEG = math.degrees(0.15 / 39.0)

# --- button plungers (v3: slightly bigger shaft, bigger head) ---
PL_D, PL_HOLE = 3.55, 3.8            # plunger shaft / hole diameter
PL_HW, PL_HH = 2.4, 2.3             # plunger head half-width (Y) / half-height (Z)
# --- slide switch (v3: flat guided slider + separate cap) ---
SW_T = 1.6                          # slider travel each side of the knob position (switch travel ~1.5 mm)
SKID_GAP, PLATE_GAP = 0.1, 0.08       # v5 sandwich clearances (housing face / module inner face)
SKID_YN, SKID_YP, PLATE_YN = 5.5, 2.7, 4.2
SW_TN = 2.6                         # v5: longer travel toward OFF (-Y): knob sits at the ON end
SW_ZB = -5.0                        # common bottom plane of the slider (prints flat)
X_IN_FLAT, X_OUT_FLAT = 36.6, 39.0  # flat inner track / flat outer recess of the module in the slider zone
STEM_HW, PLATE_HW = 2.5, 2.6         # v4: long stem = prismatic guide in the slot (no separate cap)
STEM_H = 3.0
REC_Z0, REC_Z1 = -6.0, -1.4         # outer recess (cap guide) height
CAP_HL = 2.5                        # (recess sizing) half-length of the outer grip along Y
# --- centering ring (sits on the 4 M2 standoffs, keyed to the button module; the cup slides on it) ---
WR_T = 0.6                          # thin plate lying on the cup collar, in the free band in front of it
WR_R0, WR_R1 = 30.2, 36.9           # plate radii
WR_SLEEVE_ID, WR_SLEEVE_OD, WR_WRAP = 4.3, 6.1, 1.1   # standoffs measured D4.0 (STEP said 3.5)
WR_Z0 = STANDOFF_TIP_Z              # plate back face = standoff tips = cup collar top (no extra thickness)
WR_TAB_Y, WR_TAB_HW, WR_TAB_R = 0.5, 1.5, 38.75

def plunger_head_x(y):
    yc = abs(y) + PL_HW
    return math.sqrt(R_BORE ** 2 - yc ** 2) - 0.05

def _yz_slab(cs, x0, x1, ys, zc):
    """extrude a (Y,Z) cross-section along +X between x0 and x1"""
    M = np.array([[0, 0, 1, x0], [1, 0, 0, ys], [0, 1, 0, zc]], float)
    return cs.extrude(x1 - x0).transform(M)

def button_module():
    a0, a1 = NOTCH_A + MOD_GAP_DEG, NOTCH_B - MOD_GAP_DEG
    m = sector(R_BORE, R_OUT, a0, a1, Z_J, Z_NOTCH - 0.1)
    dA = math.degrees(1.0 / 39.0)
    m += sector(38.7, 39.6, a0 - dA, a0 + 0.2, Z_J, Z_NOTCH - 0.1)
    m += sector(38.7, 39.6, a1 - 0.2, a1 + dA, Z_J, Z_NOTCH - 0.1)
    for y in BTN.values():
        m -= hole_x(PL_HOLE, 30.0, 45.0, y, BTN_Z, tear=False)
    ys = SW_KNOB_Y
    y0, y1 = ys - SW_TN - PLATE_YN - 0.45, -2.25          # flat zone (stays clear of the RST head)
    # flat inner track: fill the curved inner face up to X_IN_FLAT, and cut it back where it is deeper
    m += box(X_IN_FLAT, R_BORE + 0.3, y0, y1, SW_ZB, -0.6) ^ sector(30, R_OUT, a0, a1, Z_J, Z_NOTCH - 0.1)
    m -= box(30.0, X_IN_FLAT, y0, y1, SW_ZB, -0.6)
    # axial channel that keys the centering ring (open to the back end of the module)
    m -= box(30.0, WR_TAB_R + 0.15, WR_TAB_Y - WR_TAB_HW - 0.2, WR_TAB_Y + WR_TAB_HW + 0.2, Z_J - 1, WR_Z0 + WR_T + 0.1)
    # flat outer recess = guide for the cap (walls top/bottom guide it in Z)
    ra, rb = ys - SW_TN - CAP_HL - 0.3, ys + SW_T + CAP_HL + 0.12
    rw, rh, ryc, rzc = rb - ra, REC_Z1 - REC_Z0, (ra + rb) / 2, (REC_Z0 + REC_Z1) / 2
    m -= _yz_slab(rrect(rw, rh, 1.0), X_OUT_FLAT, 45.0, ryc, rzc)              # rounded corners
    m -= Manifold.batch_hull([_yz_slab(rrect(rw, rh, 1.0), 39.9, 39.91, ryc, rzc),   # small flare at the rim
                              _yz_slab(rrect(rw + 0.7, rh + 0.7, 1.35), 40.6, 45.0, ryc, rzc)])
    # slot for the stem
    m -= box(30.0, 45.0, ys - SW_TN - STEM_HW - 0.15, ys + SW_T + STEM_HW + 0.15, SW_ZB - 0.1, SW_ZB + STEM_H + 0.1)
    return m

def plunger(y):
    x_out = math.sqrt(R_OUT ** 2 - y ** 2) + 1.0
    xh = plunger_head_x(y)
    head = box(BTN_TIP_X + 0.25, xh, y - PL_HW, y + PL_HW, BTN_Z - PL_HH, BTN_Z + PL_HH)
    r = PL_D / 2
    shaft = along_x(cyl(r, 0, x_out - xh + 0.05, SEG_S)).translate([xh - 0.05, y, BTN_Z])
    tip = along_x(Manifold.cylinder(0.5, r, r - 0.5, SEG_S)).translate([x_out, y, BTN_Z])
    return head + shaft + tip

def slider(ys=SW_KNOB_Y, s=0.0):
    """v8 (= v5 + floorless funnel fork + low grip) one-piece slider, held between TWO parallel flat faces so it cannot pivot about the knob:
    - inside: a wide skid slides on the flat metal face of the switch housing (X 31.9)
    - outside: a wide plate slides on the flat inner face of the module (X_IN_FLAT)
    + tight fork on the knob, long stem in the slot, outer grip. Inserted from inside."""
    zb = SW_ZB
    FX0, FW = 31.9 + SKID_GAP, 0.84
    fork = (box(FX0, 35.6, ys - 2.2, ys + SKID_YP, zb, -2.3) + box(FX0, 34.4, ys - SKID_YN, ys - 2.0, zb, -2.3)
            + box(FX0, 35.6, ys - 2.2, ys - 2.0, zb, -2.3)) - box(FX0 - 0.1, 35.0, ys - FW, ys + FW, zb - 0.1, -2.0)
    for sgn in (-1, 1):   # v8: floorless notch + wide lead-in funnel (finds the knob blind, ~0.6 mm off)
        fork -= Manifold.batch_hull([box(FX0 - 0.1, 35.0, ys + sgn * FW - 0.01, ys + sgn * FW + 0.01, -2.9, -2.89),
                                     box(FX0 - 0.1, 35.0, ys + sgn * (FW + 0.5) - 0.01, ys + sgn * (FW + 0.5) + 0.01, -2.31, -2.0),
                                     box(FX0 - 0.1, 35.0, ys + sgn * FW - 0.01, ys + sgn * FW + 0.01, -2.31, -2.0)])
    plate = box(35.45, X_IN_FLAT - PLATE_GAP, ys - PLATE_YN, ys + PLATE_HW, zb, -0.9)
    x_out = X_OUT_FLAT + 0.6
    stem = box(35.5, x_out, ys - STEM_HW, ys + STEM_HW, zb, zb + STEM_H)
    gx1, gx2 = 40.3, 40.9      # v8: low grip, ~1.0 mm above the surface at ON, ~1.4 at OFF
    grip = Manifold.batch_hull([box(x_out - 0.01, x_out, ys - STEM_HW, ys + STEM_HW, zb, zb + STEM_H),
                                box(gx1, gx1 + 0.01, ys - STEM_HW + 0.4, ys + STEM_HW - 0.4, zb, zb + STEM_H - 0.3)])
    ridge = Manifold.batch_hull([box(gx1, gx1 + 0.01, ys - 1.2, ys + 1.2, zb, zb + STEM_H - 0.3),
                                 box(gx2, gx2 + 0.01, ys - 0.6, ys + 0.6, zb, zb + STEM_H - 0.6)])
    m = fork + plate + stem + grip + ridge
    return m.translate([0, s, 0]) if s else m

def slider_dir():
    return (0.0, 1.0, 0.0)

S_MIN, S_MAX = -2.25, 0.3            # knob ON (toward the buttons) -> OFF



def centering_ring():
    """thin ring lying on the cup collar: its sleeves wrap the 4 standoffs (display always centred and
    aligned) and its tab is keyed in the button module, so twisting the back cover cannot move the display.
    The standoff tips still rest directly on the collar through the sleeves -> no extra thickness."""
    z0, z1 = WR_Z0, WR_Z0 + WR_T
    r = cyl(WR_R1, z0, z1) - cyl(WR_R0, z0 - 1, z1 + 1)
    for (x, y) in STANDOFFS:
        r += cyl(WR_SLEEVE_OD / 2, z0, z0 + WR_WRAP, SEG_S).translate([x, y, 0])
    for (x, y) in STANDOFFS:
        r -= cyl(WR_SLEEVE_ID / 2, z0 - 1, z0 + WR_WRAP + 1, SEG_S).translate([x, y, 0])
    r += box(WR_R1 - 0.5, WR_TAB_R, WR_TAB_Y - WR_TAB_HW, WR_TAB_Y + WR_TAB_HW, z0, z1)
    for ang, tc in USB.values():      # notch the two lower sleeves where they would touch the USB-C bodies
        r -= ubox(ang, USB_FACE_U - 7.35 - 0.3, USB_FACE_U + 0.5, tc - 4.47 - 0.3, tc + 4.47 + 0.3, -5.35 - 0.25, 0)
    return r


# ================================================================ CUP (back, twist-lock)
def lug(ang):
    pts = [(SPIG_R1 - 0.25, LUG_ZA - 0.25), (SPIG_R1, LUG_ZA), (SPIG_R1 + LUG_DR, LUG_ZA + LUG_DR),
           (SPIG_R1 + LUG_DR, LUG_ZB), (SPIG_R1 - 0.25, LUG_ZB)]
    return revolve(pts, LUG_W, ang - LUG_W / 2, seg=360)

def pivot_pad(s):
    pad = along_x(cyl(PAD_R, 0, PAD_X - 37.0)).translate([37.0, 0, Z_P])
    g = []
    for k in range(N_DET):
        d = diamond_prism(3.9, 0.45).translate([0, 2.85 + 1.95, 0]).rotate([k * 360.0 / N_DET, 0, 0])
        g.append(d.translate([PAD_X, 0, Z_P]))
    pad -= Manifold.batch_boolean(g, ADD)
    return pad if s > 0 else pad.mirror([1, 0, 0])

COLLAR_R0, COLLAR_R1, COLLAR_TOP = 31.25, 36.2, STANDOFF_TIP_Z   # annular collar: pushes all 4 standoffs (they lie on R32.55)

def cup():
    zs = Z_J - JOINT_GAP
    outer = revolve([(0, Z_BACK), (R_OUT - 1.0, Z_BACK), (R_OUT, Z_BACK + 1.0), (R_OUT, zs - 0.4), (R_OUT - 0.4, zs),
                     (SPIG_R1, zs), (SPIG_R1, SPIG_TOP), (COLLAR_R1, SPIG_TOP), (COLLAR_R1, COLLAR_TOP), (0, COLLAR_TOP)], start=0.937)
    for a in lug_angles():
        outer += lug(a)
    outer += pivot_pad(1) + pivot_pad(-1)
    z1 = COLLAR_TOP - 0.5 - (SPIG_R0 - COLLAR_R0)          # 45 deg underside of the collar (printable)
    cav = revolve([(0, Z_BACK + FLOOR), (SPIG_R0, Z_BACK + FLOOR), (SPIG_R0, z1), (COLLAR_R0, COLLAR_TOP - 0.5),
                   (COLLAR_R0, COLLAR_TOP + 1), (0, COLLAR_TOP + 1)], start=0.937)
    c = outer - cav
    for s in (1, -1):
        h = hole_x(PIN_D, PAD_X - 5.0, PAD_X + 1, 0, Z_P)
        c -= h if s > 0 else h.mirror([1, 0, 0])
    zf = Z_BACK + FLOOR - 0.05
    # battery rails (up to 52 x 42 mm)
    for s in (1, -1):
        c += box(-16, 16, s * 21.0 + (0 if s > 0 else -1.2), s * 21.0 + (1.2 if s > 0 else 0), zf, zf + 1.55)
    # back vents
    for k in range(24):
        a = math.radians(k * 15 + 7.5)
        c -= cyl(1.1, Z_BACK - 1, Z_BACK + FLOOR + 1, 24).translate([31.0 * math.cos(a), 31.0 * math.sin(a), 0])
    # alignment mark (line) on the cup, at the lug that matches the ring marks
    c -= polar(box(R_OUT - 0.5, R_OUT + 1, -0.4, 0.4, zs - 2.6, zs - 0.6), LUG_ANG0)
    return c


# ================================================================ STAND + PINS (U yoke)
def pin(s=1):
    x_tip, x_head = PAD_X - 5.0, PAD_X + ARM_T + 0.7
    shaft = along_x(cyl(PIN_D / 2, 0.5, x_head - x_tip + 0.05, SEG_S)) + along_x(Manifold.cylinder(0.5, PIN_D / 2 - 0.5, PIN_D / 2, SEG_S))
    head = revolve([(0, 0), (5.0, 0), (5.0, 0.8), (4.0, 2.0), (0, 2.0)], seg=SEG_S)   # rounded-ish knob
    head = along_x(head).translate([x_head - x_tip, 0, 0])
    p = (shaft + head).translate([x_tip, 0, Z_P])
    return p if s > 0 else p.mirror([1, 0, 0])

def oct_cs(w, h, c):
    """rectangle w x h with 45deg corner chamfers c, centred"""
    return CrossSection([[(-w/2 + c, -h/2), (w/2 - c, -h/2), (w/2, -h/2 + c), (w/2, h/2 - c),
                          (w/2 - c, h/2), (-w/2 + c, h/2), (-w/2, h/2 - c), (-w/2, -h/2 + c)]])

def stand():
    y_top = -H_PIVOT
    x_in = PAD_X - PRELOAD_ARM
    x_out_base = x_in + ARM_T_BASE
    # base plate: chamfered (octagonal edge), rounded corners in plan
    zc0, zc1 = Z_P - 17.0, Z_P + 33.0
    L = 2 * x_out_base
    bot = rrect(L, zc1 - zc0, 9.0).extrude(BASE_T - 1.5).transform(
        np.array([[1, 0, 0, 0], [0, 0, 1, y_top - BASE_T], [0, 1, 0, (zc0 + zc1) / 2]], float))
    top = rrect(L - 3.0, zc1 - zc0 - 3.0, 7.5).extrude(0.01).transform(
        np.array([[1, 0, 0, 0], [0, 0, 1, y_top - 0.01], [0, 1, 0, (zc0 + zc1) / 2]], float))
    base = Manifold.batch_hull([bot, top])
    for fx in (-L / 2 + 10, L / 2 - 10):
        for fz in (zc0 + 8, zc1 - 8):
            base -= Manifold.cylinder(1.0, 4.2, 4.2, SEG_S).rotate([90, 0, 0]).translate([fx, y_top - BASE_T + 1.0, fz])
    parts = [base]
    for s in (1, -1):
        # arm: chamfered 19 mm wide bar, 5 mm thick at the pivot, flaring outwards to 9 mm at the base
        # build by hulling thin slices along Y
        sl = []
        for (yy, t) in ((0.0, ARM_T), (-22.0, ARM_T), (y_top - 1.0, ARM_T_BASE)):
            cs = oct_cs(ARM_HW * 2, t, 1.5).translate([Z_P, x_in + t / 2])
            sl.append(cs.extrude(0.01).transform(np.array([[0, 1, 0, 0], [0, 0, 1, yy], [1, 0, 0, 0]], float)))
        arm = Manifold.batch_hull(sl[:2]) + Manifold.batch_hull(sl[1:])
        # rounded end around the pivot
        endc = CrossSection.circle(ARM_HW, SEG_S).translate([Z_P, 0])
        cap = endc.extrude(ARM_T).transform(np.array([[0, 0, 1, x_in], [0, 1, 0, 0], [1, 0, 0, 0]], float))
        cap = cap ^ box(x_in - 1, x_in + ARM_T + 1, 0, 20, -60, 30)
        arm += cap
        # foot fillet into the base
        fil = CrossSection([[(x_in - 4.0, y_top), (x_in + 0.5, y_top), (x_in + 0.5, y_top + 6.0)]]).extrude(ARM_HW * 2 - 3)
        arm += fil.translate([0, 0, Z_P - ARM_HW + 1.5])
        # pivot hole (teardrop up while printing) and detent ridges
        cs = teardrop_cs(PIN_HOLE_D_ARM / 2, (1, 0))
        arm -= cs.extrude(ARM_T + 2).transform(np.array([[0, 0, 1, x_in - 1], [1, 0, 0, 0], [0, 1, 0, Z_P]], float))
        for (r0, r1, sgn) in ((2.95, 6.0, 1), (2.95, 6.6, -1)):
            arm += diamond_prism(r1 - r0, 0.40).translate([x_in, sgn * (r0 + r1) / 2, Z_P])
        parts.append(arm if s > 0 else arm.mirror([1, 0, 0]))
    return Manifold.batch_boolean(parts, ADD)


# ================================================================ export helpers
def to_trimesh(m):
    import trimesh
    mm = m.to_mesh()
    return trimesh.Trimesh(np.asarray(mm.vert_properties)[:, :3], np.asarray(mm.tri_verts), process=False)

def build_all():
    return {'ring': ring(), 'module': button_module(), 'cup': cup(), 'stand': stand(),
            'pin_R': pin(1), 'pin_L': pin(-1),
            'plunger_BOOT': plunger(BTN['BOOT']), 'plunger_RST': plunger(BTN['RST']), 'slider': slider(), 'centering': centering_ring()}

if __name__ == '__main__':
    import time; t = time.time()
    P = build_all()
    for k, v in P.items():
        print(k, v.status(), 'vol %.0f' % v.volume(), 'bbox', np.round(v.bounding_box(), 2), 'genus', v.genus())
    print('Z_P', Z_P, 'LIP_R', LIP_R, 't=%.1fs' % (time.time() - t))
