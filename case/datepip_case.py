#!/usr/bin/env python3
# =============================================================================
#  DatePip case — Freenove FNK0104B (ES3C28P) 2.8" ESP32-S3 display
#  Revision: 1.8
#  Copyright (C) 2026 Sean Reigle
#  SPDX-License-Identifier: GPL-3.0-or-later
# -----------------------------------------------------------------------------
#  Parametric model built with manifold3d. Run:
#      pip install manifold3d trimesh numpy
#      python3 datepip_case.py            # writes the STL files next to this script
#
#  Parts
#    datepip_bezel.stl   front frame       print face-down, no supports
#    datepip_back.stl    back shell        print floor-down, no supports
#    datepip_stand.stl   desk stand (20°)  print on its side, no supports
#
#  Hardware: 4 x M3 x 12 mm self-tapping screws, socket-cap (head 5.5 x 3.0)
#  or pan head (5.6 x 2.4). They go in from the back, through the back shell
#  standoffs and the board's corner holes, and self-tap into the bezel
#  bosses, clamping the board between the two parts. The 3.2 mm recesses put
#  a socket-cap head 0.2 mm below the back face (a pan head 0.8 mm).
#
#  Joint: the bezel's inner half-wall stands LIP_H above its outer half-wall,
#  and the back shell's outer half-wall drops down over it (lid-on-box step),
#  so the parts locate before the screws go in and the seam has no straight
#  line of sight inside. LIP_FIT is the total radial play between them.
#
#  Lettering (debossed): "DatePip" on the stand's front face; "datepip.com"
#  and the case revision on the back shell.
#
#  Board data from the manufacturer outline drawing, Figure 5.1 of
#  "ES3C28P&ES3N28P Specification V1.0" (Freenove repo, Datasheet/):
#    PCB 50.00 x 86.00, corner R3.50, holes dia 3.20 on 42.00 x 78.00,
#    hole centres 4.00 from each edge
#    LCD visible area 43.60 x 58.05, 10.96 from the top edge, centred
#    glass/touch panel 50.00 x 69.20, starts 8.22 from the top edge
#    stack: touch 1.00 + glue 0.50 + LCD 2.30 + glue 0.50, PCB 1.60
#    (5.90 front-of-glass to back-of-PCB), back components 4.70 max
#    USB-C centred on the bottom edge; RESET and BOOT 11.56 / 11.57 either
#    side of it (13.43 from the edges); mic at 10.00 / 4.00 (back view)
#
#  Coordinates: "board front view", x 0..50 left to right, y 0..86 from the
#  top edge (mic end) to the bottom edge (USB end), z = depth from the front
#  face of the case, increasing towards the back.
# -----------------------------------------------------------------------------
#  Revision history (most recent first)
#    1.8  2026-12-22  FIX: a screw post broke off while a print was being
#                     cleaned. The 1.7 recess (r3.2) was wider than the post
#                     (r3.0), so each post hung on a 0.5 mm ring. Posts are now
#                     r4.4, joined to both walls at the corner, and solid
#                     around the recess. The recess ceiling is stepped so it
#                     prints as short bridges instead of loops in mid-air
#                     (the "strings"). Recess 3.3 -> 3.2 mm, a whole number of
#                     0.2 mm layers.
#    1.7  2026-12-20  Socket-cap screws sit flush: recess 2.8 -> 3.3 mm deep;
#                     standoff collar r3.9 x 0.8 mm under the floor keeps the
#                     recess closed. Screw grip in the bezel 4.5 -> 5.0 mm.
#    1.6  2026-12-20  BOOT/RESET holes moved 1.0 mm toward the bottom (USB)
#                     edge (y 81.8 -> 82.8) after a test print.
#    1.5  2026-12-20  Fix: back shell STL was turned over with a mirror, which
#                     printed "datepip.com" backwards. Now rotated 180 deg about
#                     Y. Geometry otherwise identical to 1.4.
#    1.4  2026-12-20  Walls 2.0 -> 2.6 mm (lip and skirt halves 0.93 -> 1.23 mm);
#                     outside 54.8 x 90.8 -> 56.0 x 92.0 mm, depth unchanged.
#    1.3  2026-12-20  M3 x 12 pan-head screws (counterbore 1.6 -> 2.8 mm deep,
#                     same thread length in the bezel within 0.7 mm); stepped
#                     lip joint between bezel and back shell; debossed
#                     lettering on the stand front and the back shell.
#    1.2  2026-12-19  GPL-3.0-or-later licence header.
#    1.1  2026-12-19  Renamed DateStamp -> DatePip (file names datepip_*.stl).
#    1.0  2026-12-19  Initial version: bezel, back shell, 20° stand with a
#                     tilted channel (case bottom sits flat, front lip 4 mm).
# =============================================================================
import math
import os

import numpy as np
import trimesh
from manifold3d import CrossSection, JoinType, Manifold
from matplotlib.font_manager import FontProperties
from matplotlib.textpath import TextPath

SEG = 64          # circle resolution
EPS = 0.01

# ---- Board -------------------------------------------------------------------
PCB_W, PCB_H, PCB_R = 50.0, 86.0, 3.5
HOLES = [(4.0, 4.0), (46.0, 4.0), (4.0, 82.0), (46.0, 82.0)]
VA_X0, VA_X1 = 3.20, 46.80            # visible area, x
VA_Y0, VA_Y1 = 10.96, 10.96 + 58.05   # visible area, y
GLASS_STACK = 1.00 + 0.50 + 2.30 + 0.50   # front of touch panel to front of PCB
PCB_T = 1.60
BACK_PARTS = 4.70
USB_X = 25.0
BUTTONS = {"BOOT": (13.43, 82.8), "RESET": (36.57, 82.8)}  # y: 81.8 estimated, +1.0 from a test fit
MIC = (40.0, 4.0)

# ---- Case --------------------------------------------------------------------
CLR = 0.4          # board-to-wall clearance
WALL = 2.6         # 2.6 so each half of the stepped joint is ~1.2 mm (3 lines)
T_PLATE = 2.0      # front plate
GLASS_GAP = 0.3    # plate to glass, so the bezel never presses the glass
WIN_MARGIN = 0.4   # window overlap allowance around the visible area
WIN_CHAMFER = 0.8
COMP_CLEAR = 1.0   # above tallest back component
FLOOR = 3.0
JOINT_GAP = 0.1    # back shell walls stop short so the screws clamp the board

Z_GLASS = T_PLATE + GLASS_GAP          # 2.3  front of touch panel
Z_PCB_F = Z_GLASS + GLASS_STACK        # 6.6  front of PCB
Z_PCB_B = Z_PCB_F + PCB_T              # 8.2  back of PCB
Z_FLOOR = Z_PCB_B + BACK_PARTS + COMP_CLEAR   # 13.9 inside face of the floor
Z_BACK = Z_FLOOR + FLOOR               # 16.9 back face

BOSS_R = 2.7       # fits the 5.6 mm hole pads, clears the glass (starts y 8.22)
PILOT_R = 1.3      # M3 self-tapping into PLA/PETG
PILOT_STOP = 0.8   # leave this much plate in front of the pilot hole
SCREW_CLR_R = 1.7
SCREW_LEN = 12.0   # M3 x 12; socket cap (ISO 4762 head 5.5 x 3.0) or pan (ISO 7045 5.6 x 2.4)
CBORE_R, CBORE_D = 3.2, 3.2
LAYER = 0.2        # print layer height the recess and its bridging steps are cut for
# Screw posts. The board has no parts within 4.7 mm of a hole centre (datasheet
# figure 5.1). Slim next to the board, then a 45 degree flare to full width.
POST_R = 4.4       # reaches the cavity walls (hole centre is 4.4 mm from both)
POST_TIP_R = 3.4
POST_TIP_H = 1.5

LIP_H = 1.5        # height of the locating step
LIP_SPLIT = WALL / 2   # the step sits this far out from the cavity wall (half the wall)
LIP_FIT = 0.15     # total radial play in the step

TEXT_DEPTH = 0.6
CASE_REV = "1.8"

USB_W, USB_H, USB_ZC = 13.5, 7.8, Z_PCB_B + 1.6
BUTTON_HOLE_R = 2.5

OUT_X0, OUT_Y0 = -(CLR + WALL), -(CLR + WALL)
OUT_W, OUT_H = PCB_W + 2 * (CLR + WALL), PCB_H + 2 * (CLR + WALL)
OUT_R = PCB_R + CLR + WALL
CAV_W, CAV_H, CAV_R = PCB_W + 2 * CLR, PCB_H + 2 * CLR, PCB_R + CLR

# ---- Stand -------------------------------------------------------------------
TILT_DEG = 20.0
STAND_W = 70.0     # along the case's long edge; narrower than the case so the
                   # USB plug on the short side is never blocked


def rrect(x0, y0, w, h, r):
    """Rounded rectangle cross-section with its lower-left corner at (x0, y0)."""
    cs = CrossSection.square((w - 2 * r, h - 2 * r)).offset(r, JoinType.Round, quality=SEG)
    return cs.translate((x0 + r, y0 + r))


def slab(cs, z0, z1):
    return cs.extrude(z1 - z0).translate((0, 0, z0))


def cyl(x, y, r, z0, z1):
    return Manifold.cylinder(z1 - z0, r, r, SEG).translate((x, y, z0))


def box(x0, y0, z0, x1, y1, z1):
    return Manifold.cube((x1 - x0, y1 - y0, z1 - z0)).translate((x0, y0, z0))


def ring_cs(off):
    """Board outline grown by `off` (rounded), as a cross-section."""
    return rrect(-off, -off, PCB_W + 2 * off, PCB_H + 2 * off, PCB_R + off)


def text_cs(s, size, bold=True):
    """Text as a cross-section, centred on the origin, reading left to right (+x), up = +y."""
    tp = TextPath((0, 0), s, size=size,
                  prop=FontProperties(family="DejaVu Sans", weight="bold" if bold else "normal"))
    out = CrossSection()
    for poly in tp.to_polygons(closed_only=True):
        pts = [tuple(p) for p in poly]
        a = sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]))
        if a < 0:
            pts = pts[::-1]
        c = CrossSection([pts])
        out = (out - c) + (c - out)          # even-odd: holes in letters
    b = out.bounds()
    return out.translate((-(b[0] + b[2]) / 2, -(b[1] + b[3]) / 2))


def usb_cut(z_lo, z_hi):
    w, h = USB_W, USB_H
    cs = rrect(USB_X - w / 2, 0, w, h, 1.5)               # x, z-plane profile
    m = cs.extrude(WALL + CLR + 4).rotate((90, 0, 0))     # extrude along -y
    m = m.translate((0, PCB_H - 1.0 + WALL + CLR + 4, USB_ZC - h / 2))
    return m ^ box(-10, PCB_H - 2, z_lo, 60, PCB_H + 10, z_hi)


def bezel():
    outer = slab(rrect(OUT_X0, OUT_Y0, OUT_W, OUT_H, OUT_R), 0, Z_PCB_B)
    cavity = slab(rrect(-CLR, -CLR, CAV_W, CAV_H, CAV_R), T_PLATE, Z_PCB_B + EPS)
    part = outer - cavity
    # Step: remove the outer part of the wall above the step height; the inner
    # lip stays full height.
    lip_out = CLR + LIP_SPLIT - LIP_FIT / 2
    step = slab(rrect(OUT_X0 - 1, OUT_Y0 - 1, OUT_W + 2, OUT_H + 2, OUT_R + 1) - ring_cs(lip_out),
                Z_PCB_B - LIP_H, Z_PCB_B + EPS)
    part -= step

    # Window over the visible area with a 45° chamfer toward the viewer.
    x0, x1 = VA_X0 - WIN_MARGIN, VA_X1 + WIN_MARGIN
    y0, y1 = VA_Y0 - WIN_MARGIN, VA_Y1 + WIN_MARGIN
    inner = box(x0, y0, WIN_CHAMFER, x1, y1, T_PLATE + EPS)
    front = box(x0 - WIN_CHAMFER, y0 - WIN_CHAMFER, -EPS, x1 + WIN_CHAMFER, y1 + WIN_CHAMFER, EPS)
    part -= Manifold.batch_hull([inner, front])

    # Screw bosses, tied into the corners, ending at the PCB front face.
    for (hx, hy) in HOLES:
        boss = cyl(hx, hy, BOSS_R, T_PLATE - EPS, Z_PCB_F)
        cx = -CLR if hx < PCB_W / 2 else PCB_W + CLR
        cy = -CLR if hy < PCB_H / 2 else PCB_H + CLR
        tie = box(min(cx, hx), min(cy, hy), T_PLATE - EPS, max(cx, hx), max(cy, hy), Z_PCB_F)
        part += (boss + tie)
        part -= cyl(hx, hy, PILOT_R, PILOT_STOP, Z_PCB_F + EPS)

    part -= cyl(MIC[0], MIC[1], 0.75, -EPS, T_PLATE + EPS)   # microphone port
    part -= usb_cut(0, Z_PCB_B + EPS)
    return part


def back_shell():
    z0 = Z_PCB_B + JOINT_GAP
    z_skirt = Z_PCB_B - LIP_H + JOINT_GAP
    outer = slab(rrect(OUT_X0, OUT_Y0, OUT_W, OUT_H, OUT_R), z0, Z_BACK)
    cavity = slab(rrect(-CLR, -CLR, CAV_W, CAV_H, CAV_R), z0 - EPS, Z_FLOOR)
    part = outer - cavity
    # Skirt: outer half-wall drops over the bezel lip.
    skirt_in = CLR + LIP_SPLIT + LIP_FIT / 2
    part += slab(rrect(OUT_X0, OUT_Y0, OUT_W, OUT_H, OUT_R) - ring_cs(skirt_in), z_skirt, z0 + EPS)

    for (hx, hy) in HOLES:
        z_flare = Z_PCB_B + POST_TIP_H
        z_full = z_flare + (POST_R - POST_TIP_R)
        part += cyl(hx, hy, POST_TIP_R, Z_PCB_B, Z_FLOOR + EPS)
        part += Manifold.cylinder(z_full - z_flare, POST_TIP_R, POST_R, 96).translate((hx, hy, z_flare))
        part += cyl(hx, hy, POST_R, z_full, Z_FLOOR + EPS)
        # Fill between the post and the case corner, so both walls hold it.
        x0, x1 = (-CLR - EPS, hx) if hx < PCB_W / 2 else (hx, PCB_W + CLR + EPS)
        y0, y1 = (-CLR - EPS, hy) if hy < PCB_H / 2 else (hy, PCB_H + CLR + EPS)
        part += box(x0, y0, z_flare, x1, y1, Z_FLOOR + EPS) ^ slab(
            rrect(OUT_X0, OUT_Y0, OUT_W, OUT_H, OUT_R), z_flare - 1, Z_FLOOR + 1)

        # Hole and recess. Printed outside face down, the recess ceiling would
        # be a ring in mid-air. Two extra steps, one layer each, let it bridge:
        # first a slot (bridges run one way), then a square (the other way).
        z_c = Z_BACK - CBORE_D
        r = SCREW_CLR_R
        part -= cyl(hx, hy, r, Z_PCB_B - EPS, Z_BACK + EPS)
        part -= cyl(hx, hy, CBORE_R, z_c, Z_BACK + EPS)
        part -= cyl(hx, hy, CBORE_R, z_c - LAYER, z_c + EPS) ^ box(hx - r, hy - 9, z_c - 1, hx + r, hy + 9, z_c + 1)
        part -= box(hx - r, hy - r, z_c - 2 * LAYER, hx + r, hy + r, z_c + EPS)

    for (bx, by) in BUTTONS.values():
        part -= cyl(bx, by, BUTTON_HOLE_R, Z_FLOOR - EPS, Z_BACK + EPS)

    for i in range(5):                       # vent slots over the ESP32 area
        y = 32 + i * 5
        slot = rrect(USB_X - 11, y - 1, 22, 2, 0.99)
        part -= slab(slot, Z_FLOOR - EPS, Z_BACK + EPS)

    part -= usb_cut(z_skirt - EPS, Z_FLOOR)

    # Lettering on the back face, readable from behind (up = top edge, y = 0).
    for s_, size, cy in (("datepip.com", 5.0, 64.0), ("case " + CASE_REV, 3.5, 72.0)):
        t = text_cs(s_, size).scale((-1, -1)).translate((PCB_W / 2, cy))
        part -= slab(t, Z_BACK - TEXT_DEPTH, Z_BACK + EPS)
    return part


def stand():
    """Side profile (x = depth, y = height) extruded across the case's long edge.

    The case sits in a channel tilted back by TILT_DEG, so its bottom face rests
    flat: the channel floor is perpendicular to the case, the backrest supports
    the case back, and a low front lip (4 mm up the face, inside the 5.2 mm
    bezel border) stops it sliding forward.
    """
    D, H = Z_BACK, OUT_W                         # case thickness, case height in landscape
    th = math.radians(TILT_DEG)
    s, c = math.sin(th), math.cos(th)
    base_t, base_len = 4.0, 62.0
    up = (s, c)                                  # along the case faces, upward
    n = (c, -s)                                  # behind the case back face
    B = (6.0 + D * c, base_t)                    # case back-bottom corner (lowest point)
    F = (B[0] - D * c, B[1] + D * s)             # case front-bottom corner

    def along(p, t, off=0.0):
        return (p[0] + up[0] * t + n[0] * off, p[1] + up[1] * t + n[1] * off)

    R = along(B, 44.0)                           # top of the backrest, on the case back face
    Q = along(B, 44.0, 5.0)                      # backrest thickness 5 mm
    S = along(F, 4.0)                            # top of the front lip, on the case front face
    outline = CrossSection([[(0.0, 0.0), (base_len, 0.0), (base_len, base_t), Q, R, S,
                             (2.0, S[1]), (0.0, S[1] - 2.0)]])

    # The case itself (with 0.3 mm clearance), tilted back about its front-bottom corner.
    clr = 0.3
    case_cs = CrossSection.square((D + 2 * clr, H + 20)).translate((-clr, -clr))
    case_cs = case_cs.rotate(-TILT_DEG).translate(F)

    # Lighten the backrest wedge.
    wedge = CrossSection([[(base_len, base_t), Q, R, B]])
    hollow = wedge.offset(-3.0, JoinType.Miter)

    profile = outline - case_cs - hollow
    profile = profile.offset(-0.6, JoinType.Round, quality=24).offset(0.6, JoinType.Round, quality=24)
    part = profile.extrude(STAND_W)               # profile in XY, width along Z

    # "DatePip" debossed into the front face (x = 0), reading left to right
    # for someone in front of the stand: text u -> +z, v -> +y, depth -> +x.
    face_h = S[1] - 2.0                           # flat part of the front face
    t = text_cs("DatePip", 7.0)
    tb = t.bounds()
    letters = t.extrude(TEXT_DEPTH + EPS).translate((0, 0, -TEXT_DEPTH))   # (u, v, w), w in [-d, eps]
    letters = letters.transform([[0, 0, -1, 0], [0, 1, 0, face_h / 2], [1, 0, 0, STAND_W / 2]])
    return part - letters


def to_trimesh(m):
    mesh = m.to_mesh()
    return trimesh.Trimesh(vertices=np.asarray(mesh.vert_properties)[:, :3],
                           faces=np.asarray(mesh.tri_verts), process=True)


def main(out_dir=None):
    out_dir = out_dir or os.path.dirname(os.path.abspath(__file__))
    parts = {}

    bz = bezel()                                   # face-down already (z = 0 on the bed)
    parts["datepip_bezel.stl"] = bz

    # Turn the back shell over (rotate 180 deg about Y) so its outside face is
    # on the bed. Never mirror() here: a mirror would print the lettering
    # backwards (and any asymmetric feature on the wrong side).
    bk = back_shell().rotate((0, 180, 0))
    bb = bk.bounding_box()
    bk = bk.translate((-(bb[0] + bb[3]) / 2 + PCB_W / 2, 0, -bb[2]))
    parts["datepip_back.stl"] = bk

    st = stand()                                   # profile on the bed
    parts["datepip_stand.stl"] = st

    for name, m in parts.items():
        tm = to_trimesh(m)
        tm.export(os.path.join(out_dir, name))
        bb = m.bounding_box()
        print(f"{name:24s} {bb[3]-bb[0]:6.1f} x {bb[4]-bb[1]:6.1f} x {bb[5]-bb[2]:5.1f} mm  "
              f"{m.volume()/1000:5.1f} cm3  watertight={tm.is_watertight}  genus={m.genus()}")
    return parts


if __name__ == "__main__":
    main()
