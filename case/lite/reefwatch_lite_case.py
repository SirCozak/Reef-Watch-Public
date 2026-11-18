"""
ReefDisplay case for the Waveshare ESP32-S3-Touch-LCD-1.28
Parametric CadQuery model built around Waveshare's official STEP model.

Board frame (from the STEP): x right, y up, z towards the viewer.
  lens:   circle d38.51 centred (0,0), front face z=+2.02
  PCB:    d37.53 (centre y=-0.99), back face z=-2.98, chin down to y=-20.76
  parts:  deepest component z=-6.38; USB-C opening faces -y, x +/-4.79, z -6.23..-2.07
  BOOT / RESET buttons on the back at (-10.95, 10.57) / (10.95, 10.57)

Parts:
  shell.stl        front bezel + side wall (print face-down)
  back_cover.stl   back with button holes, vents, PCB hold-down pins (print outside-face down)
  back_cover_wall.stl  same, thicker, with two keyhole slots for screws (wall / cabinet mount)
  stand.stl        desk stand, 15 deg tilt, cable channel out of the back
Fixings: 3 x M2 x 8 self-tapping (or M2 x 8 machine screws into the plastic).
"""
import math
import cadquery as cq

# ----------------------------------------------------------------- parameters
TOL        = 0.20     # radial clearance around the glass
LENS_D     = 38.51
LENS_FRONT = 2.02
WINDOW_D   = 36.0     # visible opening (lens visible area is 35.67)
LIP        = 1.2      # bezel thickness in front of the glass
OUTER_D    = 47.0
BACK_Z     = -7.0     # inside face of the back cover (deepest part is -6.38)
COVER_T    = 2.0
WALL_COVER_T = 4.0
PCB_BACK   = -2.98
PCB_CY     = -0.99

FRONT_Z = LENS_FRONT + LIP                  # front face of the case
SCREW_R = 21.6                               # screw circle radius (in the side wall)
SCREW_ANG = (90, 210, 330)                   # avoid the USB chin at the bottom
PIN_ANG = (25, 90, 155, 215, 305)            # free spots on the PCB rim (checked against STEP)
PIN_R, PIN_D = 17.9, 1.8

USB_W, USB_H, USB_ZC = 13.5, 8.0, -4.15      # opening for a USB-C plug over-mould
FLAT_Y = -22.0                               # flat on the bottom of the case around the USB socket

def board_pocket(depth_from, depth_to):
    """Cavity for glass + PCB + chin, between two z levels (outline measured from the STEP)."""
    h = depth_from - depth_to
    wp = lambda: cq.Workplane("XY").workplane(offset=depth_to)
    lens = wp().circle(LENS_D / 2 + TOL).extrude(h)
    pcb = wp().center(0, PCB_CY).circle(18.765 + 0.25).extrude(h)
    chin = wp().polyline([(-13.0, -13.6), (13.0, -13.6), (7.6, -21.25), (-7.6, -21.25)]).close().extrude(h)
    return lens.union(pcb).union(chin)

# ------------------------------------------------------------------ shell
def make_shell():
    h = FRONT_Z - BACK_Z
    body = cq.Workplane("XY").workplane(offset=BACK_Z).circle(OUTER_D / 2).extrude(h)
    body = body.edges(">Z").fillet(1.6)
    body = body.cut(board_pocket(LENS_FRONT, BACK_Z - 0.1))
    # viewing window with a 45 deg chamfer
    win = (cq.Workplane("XY").workplane(offset=LENS_FRONT - 0.01)
           .circle(WINDOW_D / 2).workplane(offset=LIP + 0.02).circle(WINDOW_D / 2 + LIP)
           .loft())
    body = body.cut(win)
    # USB-C slot through the bottom wall (open at the back)
    usb = (cq.Workplane("XZ").workplane(offset=0)
           .center(0, ((USB_ZC + USB_H / 2) + (BACK_Z - 0.2)) / 2)
           .rect(USB_W, (USB_ZC + USB_H / 2) - (BACK_Z - 0.2))
           .extrude(30))          # XZ workplane extrudes towards -y
    body = body.cut(usb)
    # flat underside around the USB socket so a chunky plug can reach the receptacle
    body = body.cut(cq.Workplane("XY").workplane(offset=BACK_Z - 1).center(0, FLAT_Y - 10).rect(60, 20).extrude(20))
    # screw pilot holes in the wall (M2 self-tapping)
    for a in SCREW_ANG:
        x, y = SCREW_R * math.cos(math.radians(a)), SCREW_R * math.sin(math.radians(a))
        hole = cq.Workplane("XY").workplane(offset=BACK_Z - 0.1).center(x, y).circle(0.85).extrude(7.5)
        body = body.cut(hole)
    return body

# ------------------------------------------------------------- back cover
def make_cover(thick, keyholes=False):
    z0 = BACK_Z - thick
    cov = cq.Workplane("XY").workplane(offset=z0).circle(OUTER_D / 2).extrude(thick)
    cov = cov.edges("<Z").fillet(1.2)
    # USB notch so the plug clears the cover edge
    notch = (cq.Workplane("XY").workplane(offset=z0 - 0.1)
             .center(0, -OUTER_D / 2).rect(USB_W, 2 * (OUTER_D / 2 - 19.6)).extrude(thick + 0.2))
    cov = cov.cut(notch)
    cov = cov.cut(cq.Workplane("XY").workplane(offset=z0 - 1).center(0, FLAT_Y - 10).rect(60, 20).extrude(thick + 2))
    # screw clearance + countersink from the outside
    for a in SCREW_ANG:
        x, y = SCREW_R * math.cos(math.radians(a)), SCREW_R * math.sin(math.radians(a))
        cov = cov.cut(cq.Workplane("XY").workplane(offset=z0 - 0.1).center(x, y).circle(1.15).extrude(thick + 0.2))
        cov = cov.cut(cq.Workplane("XY").workplane(offset=z0 - 0.01).center(x, y)
                      .circle(2.1).workplane(offset=1.0).circle(1.15).loft())
    # BOOT / RESET access holes (press with a toothpick)
    for x in (-10.95, 10.95):
        cov = cov.cut(cq.Workplane("XY").workplane(offset=z0 - 0.1).center(x, 10.57).circle(1.75).extrude(thick + 0.2))
    # vent slots over the middle of the board
    for i in range(-2, 3):
        cov = cov.cut(cq.Workplane("XY").workplane(offset=z0 - 0.1)
                      .center(i * 4.0, -4.0).slot2D(12.0, 1.6, 90).extrude(thick + 0.2))
    # pins that hold the PCB against the front lip
    for a in PIN_ANG:
        x = PIN_R * math.cos(math.radians(a))
        y = PIN_R * math.sin(math.radians(a)) + PCB_CY
        pin = cq.Workplane("XY").workplane(offset=BACK_Z).center(x, y).circle(PIN_D / 2).extrude((PCB_BACK - 0.02) - BACK_Z)
        cov = cov.union(pin)
    # locating ring that sits inside the pocket, keeps the cover centred
    ring = (cq.Workplane("XY").workplane(offset=BACK_Z).circle(LENS_D / 2 + TOL - 0.25)
            .circle(LENS_D / 2 + TOL - 1.45).extrude(1.2))
    ring = ring.cut(cq.Workplane("XY").workplane(offset=BACK_Z - 0.1).center(0, -15).rect(30, 12).extrude(2))
    cov = cov.union(ring)
    if keyholes:
        # keyhole: screw head enters the round hole, then the case drops 6 mm onto the shank
        for x in (-12.0, 12.0):
            head = cq.Workplane("XY").workplane(offset=z0 - 0.1).center(x, 0.0).circle(4.0).extrude(3.3)
            shank = cq.Workplane("XY").workplane(offset=z0 - 0.1).center(x, 3.0).slot2D(10.0, 4.0, 90).extrude(3.3)
            under = cq.Workplane("XY").workplane(offset=z0 + 1.4).center(x, 3.0).slot2D(14.0, 8.0, 90).extrude(1.8)
            cov = cov.cut(head).cut(shank).cut(under)
    return cov

# ------------------------------------------------------------------ stand
TILT = 15.0          # lean back from vertical
CASE_LIFT = 26.0     # bottom of the case above the desk (room for a straight USB-C plug)

def to_world(wp):
    """Case-local (board) coords -> stand/world coords: X right, Y back, Z up, leaning back by TILT."""
    return wp.rotate((0, 0, 0), (1, 0, 0), 90 - TILT).translate((0, 0, 23.5 * math.cos(math.radians(TILT)) + CASE_LIFT))

def make_stand():
    """Solid block with a seat cut to the exact shape of the (tilted) case.
    The case drops in from above; a low front lip holds the bezel, the back rests on the block."""
    zb = BACK_Z - COVER_T                         # back face of the case (local)
    CL = 0.35                                     # clearance all round
    block = (cq.Workplane("XY").box(60, 40, 50, centered=(True, False, False))
             .translate((0, -16, 0)).edges("|Z").fillet(6))
    block = block.edges(">Z").chamfer(4)
    base = cq.Workplane("XY").box(68, 50, 4, centered=(True, False, False)).translate((0, -20, 0)).edges("|Z").fillet(8)
    st = block.union(base)
    loc = lambda: cq.Workplane("XY")
    # the case itself
    env = loc().workplane(offset=zb - CL).circle(OUTER_D / 2 + CL).extrude(FRONT_Z - zb + 2 * CL)
    # everything in front of the case face, except a low lip that covers only the bezel rim
    front = loc().workplane(offset=FRONT_Z + CL).center(0, 41.5 - 19.0).rect(120, 83).extrude(60)
    # everything above the case so it can be lifted straight out
    above = loc().workplane(offset=zb - CL).center(0, 40).rect(OUTER_D + 2 * CL, 80).extrude(FRONT_Z - zb + 2 * CL)
    # USB plug: straight down out of the socket
    plug = loc().workplane(offset=-9.6).center(0, -23.5 - 30).rect(16.0, 60).extrude(13.5)
    for c in (env, front, above, plug):
        st = st.cut(to_world(c))
    # cable channel along the desk, out of the back
    st = st.cut(cq.Workplane("XY").box(14, 80, 9, centered=(True, False, False)).translate((0, -30, 0)))
    return st

if __name__ == "__main__":
    import os
    out = os.environ.get("OUT", ".")
    shell, cover, cover_w, stand = make_shell(), make_cover(COVER_T), make_cover(WALL_COVER_T, True), make_stand()
    for name, part in (("shell", shell), ("back_cover", cover), ("back_cover_wall", cover_w), ("stand", stand)):
        cq.exporters.export(part, f"{out}/{name}.stl", tolerance=0.02, angularTolerance=0.1)
        cq.exporters.export(part, f"{out}/{name}.step")
    print("exported")
