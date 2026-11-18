"""
Reef Watch Pro case for the Waveshare ESP32-S3-Touch-LCD-7 (touch version, 192.96 x 110.76 mm glass).
Parametric CadQuery model built around Waveshare's official STEP model (ESP32-S3-Touch-LCD-7.zip).

Panel frame (from the STEP): x along the long edge, z up, y towards the viewer.
  cover glass: 192.96 x 110.76, R7.88 corners, centred x=0, z=+1.02; front face y=+0.80, back face y=-0.20
  LCD module:  x -80.35..83.65, z -46.42..51.80 (sits behind the glass border band)
  back plate:  4 x M3 bosses at (-61.6, +-32.9) and (64.6, +-32.9), boss faces y=-7.66
  PCB:         x -55.1..50.9, z -46.3..26.7, deepest parts (PH2.0 headers) y=-17.60
  USB-C x2:    on the PCB edge at x=-55, z -15.3..9.4, plugs go in along +x (from the -x side)

Parts:
  case.stl   one-piece tray: the panel drops in from the front, glass sits flush on a 2.5 mm ledge,
             4 x M3 x 14 button-head screws (no longer: the LCD is ~3 mm behind the boss thread) from the back into the panel's own bosses. Back window gives access to
             both USB-C ports and the TF card; vent slots at the top. Print back-down, no supports.
  hatch.stl  service hatch for the bottom of the case: covers the BOOT and RESET buttons and the slide switch on the
             PCB's bottom edge. Snaps in (two clips), prises out at the notch. Pin holes / slot let you press the
             buttons and move the switch with it fitted. Print outer face down.
  usb_cover.stl  snap-in cover for the back USB window: plug the cable in, lay it in the notch on the cover's
             bottom edge, press the cover on (it traps the cable). A second notch is a snap-out blank for the other
             port. Two clips catch small blocks moulded inside the case. Print outer face down.
  stand.stl  landscape desk stand, 15 deg tilt; the case drops into a cradle; two rear arms leave the
             USB window and cable free. Print base-down.
"""
import math
import cadquery as cq

# ---------------------------------------------------------------- panel data (STEP)
GLASS_W, GLASS_H, GLASS_R = 192.96, 110.76, 7.88
GLASS_CZ = 1.02                     # glass centre (z)
GLASS_FRONT, GLASS_BACK = 0.80, -0.20
LCD = (-80.35, 83.65, -46.42, 51.80)
BOSSES = [(-61.6, 32.9), (-61.6, -32.9), (64.6, 32.9), (64.6, -32.9)]
BOSS_FACE = -7.66
DEEPEST = -17.60

# ---------------------------------------------------------------- case parameters
TOL      = 0.25      # clearance around the glass
LEDGE    = 2.5       # glass support band
WALL     = 2.4
BACK_T   = 2.4
BACK_IN  = DEEPEST - 1.0              # inside face of the back wall
BACK_OUT = BACK_IN - BACK_T
PILLAR_D = 8.0
SCREW_CLR, HEAD_D, HEAD_DEPTH = 3.4, 6.2, 1.4
WINDOW = (-93.0, -46.0, -26.0, 14.0)  # back window x0,x1,z0,z1 (both USB-C ports; clear of the pillar at z=-32.9)
# Service hatch in the bottom wall, under the PCB's bottom edge (from the STEP: push buttons at x -10.03..-3.93 and
# 1.07..7.17, slide switch at x 10.26..19.26, all y -12.9..-6.35, facing down with their actuators at z -46.9)
HATCH_X = (-14.0, 23.0)
HATCH_Y = (BACK_IN, -2.2)       # keeps 2 mm of wall behind the glass so the glass ledge stays whole
HATCH_CLR = 0.2
BTN_X = (-6.98, 4.12)            # button centres
SW_X = (10.26, 19.26)            # slide switch length (slot)
ACT_Y = -9.6                     # actuator line (centre of the parts' depth)
# USB window cover (from the STEP: both USB-C sockets at x -55.1..-47.5, y -12.6..-8.4, z -15.3..-5.7 and -0.2..9.4;
# nothing of the panel inside x < -55 between the back wall and the back plate at y -7.7)
USB_CLR = 0.2
USB_NOTCH_W, USB_NOTCH_D = 5.0, 5.0            # cable notch width / height (USB-C cables are 3-4.5 mm)
USB_NOTCH_X = -86.0                            # open notch (just past the plug's tail)
USB_BLANK_X = -77.0                            # snap-out blank for a second cable
USB_CLIPS = ((-75.0, "top"), (-67.0, "bottom"))  # clip centres (bottom one clear of the pillar at x -61.6)
CLIP_ARM_T, CLIP_ARM_W, CLIP_ARM_L, CLIP_HOOK = 1.2, 8.0, 8.0, 0.8
# Both covers have a 1.2 mm flange that sits flush in a rebate round the window, so they can't be pushed in;
# the clips (steep catch faces) stop them coming out. Prise slots in the case let a fingernail get under the flange.
FL_T, FL_R = 1.2, 1.5            # flange thickness, how far the rebate extends past the window
CATCH_RUN = 0.35                 # catch face: rises the full hook height over this run (~24 deg) - holds, still prises out
VENTS_X = (-38.0, 38.0)
VENTS_Z = (30.0, 46.0)

OUT_W = GLASS_W + 2 * (TOL + WALL)
OUT_H = GLASS_H + 2 * (TOL + WALL)
OUT_R = GLASS_R + TOL + WALL


def rrect(w, h, r, y0, y1, cz=GLASS_CZ):
    """Rounded rectangle in the XZ plane, extruded along y from y0 (back) to y1 (front)."""
    return (cq.Workplane("XZ", origin=(0, y1, 0)).center(0, cz)
            .sketch().rect(w, h).vertices().fillet(r).finalize()
            .extrude(y1 - y0))   # XZ normal is -y, so extruding goes from y1 back to y0


def make_case():
    body = rrect(OUT_W, OUT_H, OUT_R, BACK_OUT, GLASS_FRONT)
    body = body.faces(">Y").edges().fillet(1.2)
    body = body.faces("<Y").edges().fillet(2.0)
    # glass pocket (flush with the front rim)
    body = body.cut(rrect(GLASS_W + 2 * TOL, GLASS_H + 2 * TOL, GLASS_R + TOL, GLASS_BACK, GLASS_FRONT + 0.1))
    # cavity behind the ledge
    cw, ch = GLASS_W - 2 * LEDGE, GLASS_H - 2 * LEDGE
    body = body.cut(rrect(cw, ch, GLASS_R - LEDGE, BACK_IN, GLASS_BACK + 0.01))
    # mounting pillars from the back wall up to the panel bosses (0.1 mm gap)
    ph = (BOSS_FACE - 0.1) - BACK_IN
    for (x, z) in BOSSES:
        p = (cq.Workplane("XZ", origin=(0, BOSS_FACE - 0.1, 0)).center(x, z)
             .circle(PILLAR_D / 2).extrude(ph + 0.5))
        body = body.union(p)
    for (x, z) in BOSSES:
        hole = (cq.Workplane("XZ", origin=(0, BOSS_FACE + 1, 0)).center(x, z)
                .circle(SCREW_CLR / 2).extrude(BOSS_FACE + 1 - BACK_OUT + 1))
        head = (cq.Workplane("XZ", origin=(0, BACK_OUT + HEAD_DEPTH, 0)).center(x, z)
                .circle(HEAD_D / 2).extrude(HEAD_DEPTH + 1))
        body = body.cut(hole).cut(head)
    # back window for USB-C plugs and the TF card
    x0, x1, z0, z1 = WINDOW
    win = (cq.Workplane("XZ", origin=(0, BACK_IN + 0.5, 0)).center((x0 + x1) / 2, (z0 + z1) / 2)
           .sketch().rect(x1 - x0, z1 - z0).vertices().fillet(4).finalize().extrude(BACK_T + 2))
    body = body.cut(win)
    # catch blocks inside the back wall for the USB cover clips (their front faces are what the hooks snap behind)
    for (cx, edge) in USB_CLIPS:
        za, zb2 = (z1, z1 + 3.0) if edge == "top" else (z0 - 2.5, z0)
        blk = (cq.Workplane("XY").box(CLIP_ARM_W + 1.0, CLIP_ARM_L - 1.2, zb2 - za, centered=False)
               .translate((cx - (CLIP_ARM_W + 1.0) / 2, BACK_IN - 0.01, za)))
        body = body.union(blk)
    # vent slots near the top of the back
    n = 12
    pitch = (VENTS_X[1] - VENTS_X[0]) / (n - 1)
    for i in range(n):
        x = VENTS_X[0] + i * pitch
        slot = (cq.Workplane("XZ", origin=(0, BACK_IN + 0.5, 0)).center(x, sum(VENTS_Z) / 2)
                .slot2D(VENTS_Z[1] - VENTS_Z[0], 3.0, angle=90).extrude(BACK_T + 2))
        body = body.cut(slot)
    # service hatch window in the bottom wall, with its flange rebate (not on the back-wall side)
    body = body.cut(hatch_window())
    hx0, hx1 = HATCH_X[0] - FL_R, HATCH_X[1] + FL_R
    hy0, hy1 = HATCH_Y[0], HATCH_Y[1] + 1.2
    body = body.cut(cq.Workplane("XY").box(hx1 - hx0, hy1 - hy0, FL_T + 1, centered=False).translate((hx0, hy0, bottom_z() - 1)))
    body = body.cut(cq.Workplane("XY").box(2.7, 8.0, 1.8 + 1, centered=False)          # prise slot at the +x end
                    .translate((hx1 - 1.2, ACT_Y - 4.0, bottom_z() - 1)))
    # USB window flange rebate and prise slot (top edge)
    rb = (cq.Workplane("XZ", origin=(0, BACK_OUT + FL_T, 0)).center((x0 + x1) / 2, (z0 + z1) / 2)
          .sketch().rect(x1 - x0 + 2 * FL_R, z1 - z0 + 2 * FL_R).vertices().fillet(4 + FL_R).finalize().extrude(FL_T + 1))
    body = body.cut(rb)
    body = body.cut(cq.Workplane("XY").box(8.0, 1.8 + 1, 2.7, centered=False).translate((-61.0, BACK_OUT - 1, z1 + FL_R - 1.2)))
    return body


def bottom_z():
    return GLASS_CZ - OUT_H / 2                 # outside face of the bottom wall


def cavity_floor_z():
    return GLASS_CZ - (GLASS_H - 2 * LEDGE) / 2  # inside face of the bottom wall (behind the ledge)


def hatch_window():
    x0, x1 = HATCH_X; y0, y1 = HATCH_Y
    z0, z1 = bottom_z() - 1, cavity_floor_z() + 0.5
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def make_hatch():
    """Removable plate that fills the window: outer face flush with the case bottom, two snap clips at the ends
    that catch the inside edge of the wall, pin holes for the two buttons and a slot for the slide switch."""
    c = HATCH_CLR
    x0, x1 = HATCH_X[0] + c, HATCH_X[1] - c
    y0, y1 = HATCH_Y[0] + c, HATCH_Y[1] - c
    zb, zf = bottom_z(), cavity_floor_z()
    plate_t = 2.4
    h = cq.Workplane("XY").box(x1 - x0, y1 - y0, plate_t, centered=False).translate((x0, y0, zb))
    # flange in the rebate (x ends and front edge; the back edge is against the back wall)
    fx0, fx1 = HATCH_X[0] - FL_R + c, HATCH_X[1] + FL_R - c
    fy1 = HATCH_Y[1] + 1.2 - c
    h = h.union(cq.Workplane("XY").box(fx1 - fx0, fy1 - y0, FL_T, centered=False).translate((fx0, y0, zb)))
    # side skirts along the long edges (stiffness + keeps it square in the window)
    for (ya, yb) in ((y0, y0 + 1.2), (y1 - 1.2, y1)):
        h = h.union(cq.Workplane("XY").box(x1 - x0 - 6, yb - ya, zf - zb - 0.3, centered=False).translate((x0 + 3, ya, zb)))
    # snap clips at both ends: 1.0 mm arms rising past the inside face of the wall, hook 0.7 mm over its edge
    arm_t, arm_w, hook = 1.0, 8.0, 0.8
    yc = (y0 + y1) / 2
    for side in (-1, 1):
        xo = x0 if side < 0 else x1                     # outer face of the arm, against the window end wall
        xa = xo if side < 0 else xo - arm_t
        top = zf + 1.6
        arm = cq.Workplane("XY").box(arm_t, arm_w, top - (zb + plate_t), centered=False).translate((xa, yc - arm_w / 2, zb + plate_t))
        # hook: wedge sticking out past the window edge, bevelled both ways (snaps in, pulls out)
        hk = (cq.Workplane("XZ", origin=(0, yc + arm_w / 2, 0))
              .polyline([(xo, zf + 0.05), (xo + side * hook, zf + 0.05 + CATCH_RUN), (xo, top)]).close().extrude(arm_w))
        h = h.union(arm).union(hk)
    # pin holes (paperclip) for the buttons, slot for the switch, prise notch on the front edge
    for bx in BTN_X:
        h = h.cut(cq.Workplane("XY").center(bx, ACT_Y).circle(1.3).extrude(plate_t + 1).translate((0, 0, zb - 0.5)))
    sx0, sx1 = SW_X
    h = h.cut(cq.Workplane("XY").center((sx0 + sx1) / 2, ACT_Y).slot2D(sx1 - sx0 + 1.0, 2.6).extrude(plate_t + 1).translate((0, 0, zb - 0.5)))
    return h


def _u(xc, z_edge, w, d, y0, y1):
    """U-shaped notch open at z_edge (going up +z), width w, height d, through y0..y1."""
    r = w / 2
    box = cq.Workplane("XY").box(w, y1 - y0, d - r + 1.0, centered=False).translate((xc - r, y0, z_edge - 1.0))
    cyl = cq.Workplane("XZ", origin=(0, y1, 0)).center(xc, z_edge + d - r).circle(r).extrude(y1 - y0)
    return box.union(cyl)


def make_usb_cover():
    """Plate that fills the back USB window, outer face flush with the back. Clips at the top and bottom edges snap
    behind the catch blocks; the cable leaves through the notch in the bottom edge."""
    c = USB_CLR
    x0, x1, z0, z1 = WINDOW
    y0, y1 = BACK_OUT, BACK_IN
    cov = (cq.Workplane("XZ", origin=(0, y1, 0)).center((x0 + x1) / 2, (z0 + z1) / 2)
           .sketch().rect(x1 - x0 - 2 * c, z1 - z0 - 2 * c).vertices().fillet(4 - c).finalize().extrude(y1 - y0))
    # stiffening rim on the inside (keeps the thin plate flat), clear of the clips
    rim_t, rim_h = 1.2, 2.0
    inner = (cq.Workplane("XZ", origin=(0, y1 + rim_h, 0)).center((x0 + x1) / 2, (z0 + z1) / 2)
             .sketch().rect(x1 - x0 - 2 * c, z1 - z0 - 2 * c).vertices().fillet(4 - c)
             .reset().rect(x1 - x0 - 2 * c - 2 * rim_t, z1 - z0 - 2 * c - 2 * rim_t, mode="s").finalize().extrude(rim_h))
    for (cx, edge) in USB_CLIPS:      # gaps in the rim for the clip arms
        inner = inner.cut(cq.Workplane("XY").box(CLIP_ARM_W + 2.0, rim_h + 1, 4.0, centered=(True, False, True))
                          .translate((cx, y1 - 0.5, z1 - c if edge == "top" else z0 + c)))
    # and none where the PCB's top-left connector (x -54.5..-49.5, z from 12.6, down to y -17.6) sits behind the window
    inner = inner.cut(cq.Workplane("XY").box(12.0, rim_h + 1, 8.0, centered=False).translate((-57.0, y1 - 0.5, 9.0)))
    cov = cov.union(inner)
    fl = (cq.Workplane("XZ", origin=(0, y0 + FL_T, 0)).center((x0 + x1) / 2, (z0 + z1) / 2)
          .sketch().rect(x1 - x0 + 2 * (FL_R - c), z1 - z0 + 2 * (FL_R - c)).vertices().fillet(4 + FL_R - c).finalize().extrude(FL_T))
    cov = cov.union(fl)
    # clips: arms run into the case along +y, hooks at the tips snap behind the catch blocks
    for (cx, edge) in USB_CLIPS:
        s = 1 if edge == "top" else -1
        ze = (z1 - c) if edge == "top" else (z0 + c)        # outer face of the arm = cover edge
        za = ze - CLIP_ARM_T if s > 0 else ze
        arm = (cq.Workplane("XY").box(CLIP_ARM_W, CLIP_ARM_L, CLIP_ARM_T, centered=False)
               .translate((cx - CLIP_ARM_W / 2, y1 - 0.01, za)))
        yt = y1 + CLIP_ARM_L                                # arm tip
        yc = y1 + CLIP_ARM_L - 1.2 + 0.1                    # catch face of the block (+0.1 clearance)
        hk = (cq.Workplane("YZ", origin=(cx - CLIP_ARM_W / 2, 0, 0))
              .polyline([(yc, ze), (yc + CATCH_RUN, ze + s * CLIP_HOOK), (yt - 0.2, ze + s * CLIP_HOOK), (yt, ze)]).close()
              .extrude(CLIP_ARM_W))
        cov = cov.union(arm).union(hk)
    # cable notch (open) and snap-out blank in the bottom edge
    ze = z0
    fz = ze - FL_R + c                                      # bottom edge of the flange
    def down(xc, w, ya, yb):                                # carry a notch down through the flange
        return cq.Workplane("XY").box(w, yb - ya, ze - fz + 2, centered=(True, False, False)).translate((xc, ya, fz - 1))
    cov = cov.cut(_u(USB_NOTCH_X, ze, USB_NOTCH_W, USB_NOTCH_D, y0 - 1, y1 + rim_h + 1)).cut(down(USB_NOTCH_X, USB_NOTCH_W, y0 - 1, y1 + 1))
    kerf = (_u(USB_BLANK_X, ze, USB_NOTCH_W, USB_NOTCH_D, y0 - 1, y1 + rim_h + 1).union(down(USB_BLANK_X, USB_NOTCH_W, y0 - 1, y1 + 1))
            .cut(_u(USB_BLANK_X, ze, USB_NOTCH_W - 1.0, USB_NOTCH_D - 0.5, y0 - 2, y1 + rim_h + 2))
            .cut(down(USB_BLANK_X, USB_NOTCH_W - 1.0, y0 - 2, y1 + 2)))
    kerf = kerf.cut(cq.Workplane("XY").box(20, 20, 1.0 + 1, centered=(True, True, False)).translate((USB_BLANK_X, (y0 + y1) / 2, fz - 1.0)))
    cov = cov.cut(kerf)                                     # two 1 mm bridges at the edge hold the blank
    # also cut the rim across the notches so the cable lies flat
    for xn in (USB_NOTCH_X, USB_BLANK_X):
        cov = cov.cut(cq.Workplane("XY").box(USB_NOTCH_W + 2, rim_h + 1, 4, centered=(True, False, False))
                      .translate((xn, y1, ze - 1)))
    return cov


# ---------------------------------------------------------------- stand
TILT = 15.0
STAND_W = 150.0
BASE_D, BASE_T = 95.0, 4.0
CASE_D = GLASS_FRONT - BACK_OUT          # case depth
LIP_H, ARM_H = 5.0, 62.0
GAP = 0.5


def make_stand():
    """Built in its own frame: x along the width (same as the panel x), y forward (towards viewer), z up.
    The case leans back by TILT, pivoting on its front-bottom edge, which sits at (y=0, z=z_seat)."""
    t = math.radians(TILT)
    z_seat = BASE_T + CASE_D * math.sin(t) + 3.0     # keeps the case's back-bottom corner above the base

    def slab(th, h, y_off, x_w=STAND_W, x_c=0.0, z_off=0.0):
        """Plate parallel to the tilted case: thickness th (along the case normal), height h (along the case)."""
        s = cq.Workplane("XY").box(x_w, th, h, centered=(True, False, False))
        s = s.translate((x_c, y_off, z_off)).rotate((0, 0, 0), (1, 0, 0), TILT)   # top leans back (-y)
        return s.translate((0, 0, z_seat))

    base = (cq.Workplane("XY").box(STAND_W, BASE_D, BASE_T, centered=(True, False, False))
            .translate((0, -BASE_D + 22, 0)).edges("|Z").fillet(6))
    # pedestal under the cradle, clipped at the table
    ped = slab(CASE_D + 2 * GAP + 6.0, 40.0, -(CASE_D + GAP + 3.0), z_off=-40.0)
    ped = ped.intersect(cq.Workplane("XY").box(STAND_W, 400, 200, centered=(True, True, False)))
    front = slab(3.0, LIP_H, GAP)
    stand = base.union(ped).union(front)
    for xc in (-22.0, 52.0):          # rear arms, clear of the USB window (panel x -93..-46)
        stand = stand.union(slab(3.0, ARM_H, -(CASE_D + GAP + 3.0), x_w=14.0, x_c=xc))
    # remove anything that would hit the (tilted) case
    case_box = (cq.Workplane("XY").box(STAND_W + 20, CASE_D + 2 * GAP, 300, centered=(True, False, False))
                .translate((0, -(CASE_D + GAP), 0)).rotate((0, 0, 0), (1, 0, 0), TILT).translate((0, 0, z_seat)))
    stand = stand.cut(case_box)
    # rubber-foot recesses (10 mm self-adhesive bumpers)
    for x in (-60, 60):
        for y in (-BASE_D + 32, 12):
            stand = stand.cut(cq.Workplane("XY").center(x, y).circle(5.2).extrude(1.0))
    return stand


def case_in_stand(case):
    """Place the case (panel frame) into the stand frame, for renders and checks."""
    t = math.radians(TILT)
    z_seat = BASE_T + CASE_D * math.sin(t) + 3.0
    bottom = GLASS_CZ - OUT_H / 2
    return (case.translate((0, -GLASS_FRONT, -bottom))
                .rotate((0, 0, 0), (1, 0, 0), TILT).translate((0, 0, z_seat)))


if __name__ == "__main__":
    import sys
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    case = make_case()
    stand = make_stand()
    cq.exporters.export(case, f"{out}/case.step")
    cq.exporters.export(stand, f"{out}/stand.step")
    hatch = make_hatch()
    cq.exporters.export(hatch, f"{out}/hatch.step")
    hb = hatch.val().BoundingBox()
    cq.exporters.export(hatch.translate((0, 0, -hb.zmin)), f"{out}/hatch.stl", tolerance=0.05, angularTolerance=0.2)   # outer face down
    usb = make_usb_cover()
    cq.exporters.export(usb, f"{out}/usb_cover.step")
    usb_p = usb.rotate((0, 0, 0), (1, 0, 0), 90)        # outer (back) face down
    ub = usb_p.val().BoundingBox()
    cq.exporters.export(usb_p.translate((0, 0, -ub.zmin)), f"{out}/usb_cover.stl", tolerance=0.05, angularTolerance=0.2)
    # print orientation: case back-down, stand base-down
    case_print = case.rotate((0, 0, 0), (1, 0, 0), 90)   # back wall down
    bb = case_print.val().BoundingBox()
    case_print = case_print.translate((0, 0, -bb.zmin))
    cq.exporters.export(case_print, f"{out}/case.stl", tolerance=0.05, angularTolerance=0.2)
    cq.exporters.export(stand, f"{out}/stand.stl", tolerance=0.05, angularTolerance=0.2)
    print("case", case.val().BoundingBox().xlen, case.val().BoundingBox().ylen, case.val().BoundingBox().zlen)
    print("stand", stand.val().BoundingBox().xlen, stand.val().BoundingBox().ylen, stand.val().BoundingBox().zlen)
