"""Truck Radio dash case: every dimension and every solid, in one place.

Both builders read this file:
  - RadioCase.py      (Fusion 360 script -> native, editable bodies, saved + exported)
  - ../preview.py     (manifold3d -> STLs, fit checks, preview renders)
so the two can never disagree. Edit a number here, then re-run whichever you need.

Units: mm. Axes, looking at the dash from the driver's seat:
  x = right, y = up, z = toward you (out of the dash).
  z = 0 is the FRONT face of the dash panel; everything behind the dash has z < 0.

Layout (front to back):
  5 mm trim bezel in the 75 mm dash hole (covers the cut edge and the step down to the glass)
  | dash | front gasket | screen glass (behind the dash, bigger than the hole)
  housing: open-fronted box that bears on the back of the dash, held by two welded studs
           (one each side, outside the case, band-strap style) through ears on its front flange
  deck: screwed to the screen's M2 threaded posts and to 4 columns in the housing
  back cover: radio board on tall columns, DAC behind it, Deutsch 4-pin bulkhead, wire hole
"""

# ----------------------------------------------------------------------------- dash
DASH_T = 1.5          # dash sheet thickness                                <-- MEASURE
DASH_CUT_D = 75.0     # round hole in the dash

# ----------------------------------------------------------------------------- screen
# Waveshare ESP32-S3-Touch-LCD-2.8C (official outline drawing + your measurements)
GLASS_D = 95.86       # round cover glass
GLASS_T = 1.0         # measured
VIEW_D = 70.13        # active display area
LCD_D = 76.0          # LCD module behind the glass
POST_H = 9.0          # back of the glass to the top of the M2 threaded posts (measured)
FPC_W = 36.0          # flex tab at 6 o'clock behind the glass
# M2 posts, centre of the glass = (0, 0)
SCREEN_HOLES = [(-29.5, 12.64), (29.5, 12.64), (-17.5, -28.06), (17.5, -28.06)]

FRONT_GASKET_T = 1.0  # foam ring between the back of the dash and the glass
FRONT_GASKET_ID = 76.5
SQUEEZE = 0.3

# ----------------------------------------------------------------------------- bezel (trim ring)
BEZEL_ID = 71.0       # sight line: just outside the 70.13 mm picture
BEZEL_OD = 81.0       # 5 mm wide ring, laps 3 mm over the dash face
BEZEL_H = 2.0         # how far it stands proud of the dash
BEZEL_CHAMFER = 0.8
SLEEVE_CLEAR = 0.2    # sleeve OD = hole - this (diametral)
SLEEVE_GAP = 0.1      # sleeve stops this far short of the glass

# ----------------------------------------------------------------------------- fasteners
M3_CLEAR = 3.4
INSERT_D = 4.0        # M3 heat-set insert hole
INSERT_DEPTH = 5.0
M2_CLEAR = 2.4
M2_HEAD_D = 4.4
M2_HEAD_T = 1.6

# ----------------------------------------------------------------------------- housing
BOX = 102.0           # outside of the box (inside 97.2 clears the 95.86 glass)
BOX_R = 10.0
WALL = 2.4
FLANGE = 110.0        # front flange that bears on the back of the dash
FLANGE_R = 14.0
FLANGE_T = 4.0
STUD_X = 60.0         # welded studs at (+/-STUD_X, 0): 120 mm apart
STUD_HOLE_D = 6.6     # M6 / 1/4" studs                                    <-- CONFIRM
EAR_T = 6.0
EAR_W = 20.0
WELD_RELIEF_D = 12.0  # counterbore in the ear's front face so it sits over the weld
WELD_RELIEF_T = 1.5
DECK_T = 3.0
DECK_HOLE_D = 56.0    # centre hole for the screen's 12-pin cable
DECK_COL_XY = (43.0, 43.0)
DECK_COL_D = 10.0
BOSS_XY = (30.0, 46.6)  # back-cover screw bosses, merged into the top and bottom walls
BOSS_D = 7.0

# ----------------------------------------------------------------------------- radio board
RADIO_L, RADIO_W, RADIO_T = 78.0, 63.0, 21.0   # 78 runs left-right
RADIO_HOLES = (72.0, 57.0)                     # 4 corners, 3 mm in from every edge
RADIO_Y = -8.0        # moved down to leave room for the Deutsch connector above it
RADIO_BELOW = 3.0
RADIO_GAP = 3.0       # deck to the tallest part on the radio board
RADIO_COL_D = 6.0

# ----------------------------------------------------------------------------- DAC
DAC_S, DAC_T = 48.0, 16.0
DAC_HOLES = 42.0
DAC_BELOW = 2.0
DAC_Y = -23.5         # down against the bottom wall so the jacks reach the opening
DAC_GAP = 2.0
DAC_STANDOFF = 4.0
DAC_STANDOFF_D = 6.0
JACK_SLOT_W = 42.0

# ----------------------------------------------------------------------------- back cover
COVER_T = 2.5
WIRE_HOLE_D = 14.0    # knob wires (grommet)
WIRE_HOLE_XY = (0.0, 13.0)
# Deutsch DT 4-pin flange receptacle, through the back cover, pointing back
DT_XY = (0.0, 33.0)          # low enough that the top nuts clear the housing wall
DT_FLANGE = (41.0, 32.0)      # long side runs left-right
DT_BODY = (20.0, 17.0)        # the part that goes through the panel
DT_BODY_DEPTH = 24.0          # how far it reaches in past the flange
DT_HOLE_INSET = 4.0           # 4 holes, one per corner, 4 mm in from both edges
DT_HOLE_D = 3.4               #                                             <-- CONFIRM
DT_CUT_CLEAR = 0.6

TEMPLATE_X = 175.0    # the dash template is laid out beside the assembly

# ============================================================================= derived Z
Z_DASH_B = -DASH_T
Z_GLASS_F = Z_DASH_B - (FRONT_GASKET_T - SQUEEZE)
Z_GLASS_B = Z_GLASS_F - GLASS_T
Z_POST_TOP = Z_GLASS_B - POST_H
Z_HF = Z_DASH_B                          # housing front (bears on the dash)
Z_FLANGE_B = Z_HF - FLANGE_T
Z_DECK_F = Z_POST_TOP                    # deck sits on the screen's posts
Z_DECK_B = Z_DECK_F - DECK_T
Z_RADIO_TOP = Z_DECK_B - RADIO_GAP
Z_RADIO_MOUNT = Z_RADIO_TOP - (RADIO_T - RADIO_BELOW)
Z_RADIO_BOT = Z_RADIO_MOUNT - RADIO_BELOW
Z_DAC_TOP = Z_RADIO_BOT - DAC_GAP
Z_DAC_MOUNT = Z_DAC_TOP - (DAC_T - DAC_BELOW)
Z_COVER_IN = min(Z_DAC_MOUNT - DAC_STANDOFF, Z_DAC_MOUNT - DAC_BELOW - 1.0)
Z_COVER_OUT = Z_COVER_IN - COVER_T

# ============================================================================= shapes
# ('circle', x, y, d) | ('rect', x0, y0, x1, y1) | ('rrect', cx, cy, w, h, r)
# A prism op extrudes the UNION of its shapes from z0 to z1 (z0 < z1):
#   ('new' | 'join' | 'cut', [shapes], z0, z1)
# A revolve op spins a closed (r, z) outline around the z axis into a new body:
#   ('revolve', [(r, z), ...])
E = 0.2  # overshoot so cuts never leave a zero-thickness skin


def circ(x, y, d):
    return ('circle', float(x), float(y), float(d))


def rect_c(cx, cy, w, h):
    return ('rect', cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2)


def quad(points_xy, d, cy=0.0):
    x, y = points_xy
    return [circ(sx * x, cy + sy * y, d) for sx in (-1, 1) for sy in (-1, 1)]


def rrect(w, h, r, cx=0.0, cy=0.0):
    return ('rrect', float(cx), float(cy), float(w), float(h), float(r))


def bezel_outline():
    ri, ro = BEZEL_ID / 2, BEZEL_OD / 2
    rs = (DASH_CUT_D - SLEEVE_CLEAR) / 2
    zs = Z_GLASS_F + SLEEVE_GAP
    c = BEZEL_CHAMFER
    return [(ri, zs), (rs, zs), (rs, 0.0), (ro, 0.0), (ro, BEZEL_H - c), (ro - c, BEZEL_H),
            (ri + c, BEZEL_H), (ri, BEZEL_H - c)]


def dt_holes():
    x, y = DT_XY
    hx, hy = DT_FLANGE[0] / 2 - DT_HOLE_INSET, DT_FLANGE[1] / 2 - DT_HOLE_INSET
    return [circ(x + sx * hx, y + sy * hy, DT_HOLE_D) for sx in (-1, 1) for sy in (-1, 1)]


def parts():
    """Printed parts, in assembled position."""
    inner = BOX - 2 * WALL
    out = []

    out.append(dict(name='Bezel', color=(0.80, 0.80, 0.82), ops=[
        ('revolve', bezel_outline()),
    ]))

    out.append(dict(name='Front gasket (foam or TPU)', color=(0.1, 0.1, 0.1), ops=[
        ('new', [circ(0, 0, GLASS_D - 0.4)], Z_DASH_B - FRONT_GASKET_T, Z_DASH_B),
        ('cut', [circ(0, 0, FRONT_GASKET_ID)], Z_DASH_B - FRONT_GASKET_T - E, Z_DASH_B + E),
    ]))

    ears = []
    for s in (-1, 1):
        ears.append(('rect', min(s * (BOX / 2 - 1), s * STUD_X), -EAR_W / 2,
                     max(s * (BOX / 2 - 1), s * STUD_X), EAR_W / 2))
        ears.append(circ(s * STUD_X, 0, EAR_W))
    studs = [circ(-STUD_X, 0, STUD_HOLE_D), circ(STUD_X, 0, STUD_HOLE_D)]
    relief = [circ(-STUD_X, 0, WELD_RELIEF_D), circ(STUD_X, 0, WELD_RELIEF_D)]
    out.append(dict(name='Housing', color=(0.18, 0.18, 0.2), ops=[
        ('new', [rrect(FLANGE, FLANGE, FLANGE_R)], Z_FLANGE_B, Z_HF),
        ('join', [rrect(BOX, BOX, BOX_R)], Z_COVER_IN, Z_FLANGE_B),
        ('join', ears, Z_HF - EAR_T, Z_HF),
        ('cut', [rrect(inner, inner, BOX_R - WALL)], Z_COVER_IN - E, Z_HF + E),
        ('cut', studs, Z_HF - EAR_T - E, Z_HF + E),
        ('cut', relief, Z_HF - WELD_RELIEF_T, Z_HF + E),
        ('join', quad(DECK_COL_XY, DECK_COL_D), Z_DECK_F, Z_HF),
        ('join', quad(BOSS_XY, BOSS_D), Z_COVER_IN, Z_HF),
        ('cut', quad(DECK_COL_XY, INSERT_D), Z_DECK_F - E, Z_DECK_F + INSERT_DEPTH),
        ('cut', quad(BOSS_XY, INSERT_D), Z_COVER_IN - E, Z_COVER_IN + INSERT_DEPTH),
        # opening in the bottom wall for the DAC's jacks (open to the back edge)
        ('cut', [('rect', -JACK_SLOT_W / 2, -BOX / 2 - 1, JACK_SLOT_W / 2, -inner / 2 + 1)],
         Z_COVER_IN - E, Z_DAC_TOP + 1.0),
    ]))

    deck_side = inner - 0.8
    out.append(dict(name='Deck', color=(0.35, 0.35, 0.38), ops=[
        ('new', [rrect(deck_side, deck_side, BOX_R - WALL - 0.4)], Z_DECK_B, Z_DECK_F),
        ('cut', [circ(0, 0, DECK_HOLE_D)], Z_DECK_B - E, Z_DECK_F + E),
        ('cut', quad(BOSS_XY, BOSS_D + 0.8), Z_DECK_B - E, Z_DECK_F + E),
        ('cut', quad(DECK_COL_XY, M3_CLEAR), Z_DECK_B - E, Z_DECK_F + E),
        ('cut', [circ(x, y, M2_CLEAR) for x, y in SCREEN_HOLES], Z_DECK_B - E, Z_DECK_F + E),
        ('cut', [circ(x, y, M2_HEAD_D) for x, y in SCREEN_HOLES], Z_DECK_B - E, Z_DECK_B + M2_HEAD_T),
    ]))

    rx, ry = RADIO_HOLES[0] / 2, RADIO_HOLES[1] / 2
    dh = DAC_HOLES / 2
    dac_pts = [(sx * dh, DAC_Y + sy * dh) for sx in (-1, 1) for sy in (-1, 1)]
    dtw, dth = DT_BODY
    out.append(dict(name='Back cover', color=(0.30, 0.30, 0.33), ops=[
        ('new', [rrect(BOX, BOX, BOX_R)], Z_COVER_OUT, Z_COVER_IN),
        ('join', quad((rx, ry), RADIO_COL_D, cy=RADIO_Y), Z_COVER_IN, Z_RADIO_MOUNT),
        ('join', [circ(x, y, DAC_STANDOFF_D) for x, y in dac_pts], Z_COVER_IN, Z_DAC_MOUNT),
        ('cut', quad((rx, ry), INSERT_D, cy=RADIO_Y), Z_RADIO_MOUNT - INSERT_DEPTH, Z_RADIO_MOUNT + E),
        ('cut', [circ(x, y, INSERT_D) for x, y in dac_pts], Z_DAC_MOUNT - INSERT_DEPTH, Z_DAC_MOUNT + E),
        ('cut', quad(BOSS_XY, M3_CLEAR), Z_COVER_OUT - E, Z_COVER_IN + E),
        ('cut', [circ(*WIRE_HOLE_XY, WIRE_HOLE_D)], Z_COVER_OUT - E, Z_COVER_IN + E),
        ('cut', [rect_c(DT_XY[0], DT_XY[1], dtw + DT_CUT_CLEAR, dth + DT_CUT_CLEAR)],
         Z_COVER_OUT - E, Z_COVER_IN + E),
        ('cut', dt_holes(), Z_COVER_OUT - E, Z_COVER_IN + E),
    ]))

    tx = TEMPLATE_X
    th = BOX - 10
    out.append(dict(name='Dash template', color=(0.9, 0.75, 0.2), ops=[
        ('new', [rrect(2 * STUD_X + 20, th, 8, cx=tx)], 0.0, 1.2),
        ('cut', [circ(tx, 0, DASH_CUT_D)], -E, 1.2 + E),
        ('cut', [circ(tx - STUD_X, 0, 3.0), circ(tx + STUD_X, 0, 3.0)], -E, 1.2 + E),  # stud centres
        ('cut', [('rect', tx - 2, th / 2 - 5, tx + 2, th / 2 + 1)], -E, 1.2 + E),        # 12 o'clock
    ]))
    return out


def references():
    """Stand-ins for the bought parts (not printed): used for fit checks and in Fusion."""
    rl, rw = RADIO_L / 2, RADIO_W / 2
    ds = DAC_S / 2
    z_lcd_b = Z_GLASS_B - 3.0
    z_pcb_b = z_lcd_b - 1.6
    fw, fh = DT_FLANGE
    bw, bh = DT_BODY
    return [
        dict(name='REF dash panel', color=(0.55, 0.12, 0.1), ops=[
            ('new', [('rect', -95, -70, 95, 70)], Z_DASH_B, 0.0),
            ('cut', [circ(0, 0, DASH_CUT_D)], Z_DASH_B - E, E),
        ]),
        dict(name='REF welded studs', color=(0.6, 0.6, 0.6), ops=[
            ('new', [circ(-STUD_X, 0, 6.0), circ(STUD_X, 0, 6.0)], Z_HF - EAR_T - 10.0, Z_DASH_B),
        ]),
        dict(name='REF screen glass', color=(0.05, 0.05, 0.08), ops=[
            ('new', [circ(0, 0, GLASS_D)], Z_GLASS_B, Z_GLASS_F),
        ]),
        dict(name='REF screen LCD + board', color=(0.1, 0.25, 0.55), ops=[
            ('new', [circ(0, 0, LCD_D)], z_lcd_b, Z_GLASS_B),
            ('join', [('rect', -FPC_W / 2 + 2, -44.0, FPC_W / 2 - 2, -30)], z_lcd_b, Z_GLASS_B),
            ('join', [circ(0, 0, 66.0)], z_pcb_b, z_lcd_b),
            ('cut', [('rect', -40, -40, 40, -32.34)], z_pcb_b - E, z_lcd_b + E),
            # parts on the back of the board stay 1 mm under the post tops and clear of the posts
            ('join', [circ(0, 0, 60.0)], Z_POST_TOP + 1.0, z_pcb_b),
            ('cut', [circ(x, y, 7.0) for x, y in SCREEN_HOLES], Z_POST_TOP + 1.0 - E, z_pcb_b),
            ('join', [circ(x, y, 4.0) for x, y in SCREEN_HOLES], Z_POST_TOP, z_pcb_b),
        ]),
        dict(name='REF radio board', color=(0.1, 0.45, 0.2), ops=[
            ('new', [('rect', -rl, RADIO_Y - rw, rl, RADIO_Y + rw)], Z_RADIO_MOUNT, Z_RADIO_MOUNT + 1.6),
            ('cut', quad((RADIO_HOLES[0] / 2, RADIO_HOLES[1] / 2), 3.2, cy=RADIO_Y),
             Z_RADIO_MOUNT - E, Z_RADIO_MOUNT + 1.6 + E),
            ('join', [('rect', -rl + 6, RADIO_Y - rw + 4, rl - 6, RADIO_Y + rw - 4)], Z_RADIO_MOUNT + 1.6, Z_RADIO_TOP),
            ('join', [('rect', -rl + 6, RADIO_Y - rw + 4, rl - 6, RADIO_Y + rw - 4)], Z_RADIO_BOT, Z_RADIO_MOUNT),
            ('cut', quad((RADIO_HOLES[0] / 2, RADIO_HOLES[1] / 2), 7.0, cy=RADIO_Y), Z_RADIO_BOT - E, Z_RADIO_MOUNT),
        ]),
        dict(name='REF DAC', color=(0.55, 0.1, 0.45), ops=[
            ('new', [('rect', -ds, DAC_Y - ds, ds, DAC_Y + ds)], Z_DAC_MOUNT, Z_DAC_MOUNT + 1.6),
            ('cut', [circ(sx * DAC_HOLES / 2, DAC_Y + sy * DAC_HOLES / 2, 3.2) for sx in (-1, 1) for sy in (-1, 1)],
             Z_DAC_MOUNT - E, Z_DAC_MOUNT + 1.6 + E),
            ('join', [('rect', -ds + 5, DAC_Y - ds + 5, ds - 5, DAC_Y + ds - 5)], Z_DAC_MOUNT + 1.6, Z_DAC_TOP),
            ('join', [('rect', -18, DAC_Y - ds, 18, DAC_Y - ds + 14)], Z_DAC_MOUNT + 1.6, Z_DAC_MOUNT + 13.0),
            ('join', [('rect', -ds + 4, DAC_Y - ds + 4, ds - 4, DAC_Y + ds - 4)], Z_DAC_MOUNT - DAC_BELOW, Z_DAC_MOUNT),
            ('cut', [circ(sx * DAC_HOLES / 2, DAC_Y + sy * DAC_HOLES / 2, 7.0) for sx in (-1, 1) for sy in (-1, 1)],
             Z_DAC_MOUNT - DAC_BELOW - E, Z_DAC_MOUNT),
        ]),
        dict(name='REF Deutsch 4-pin receptacle', color=(0.15, 0.15, 0.15), ops=[
            ('new', [rect_c(DT_XY[0], DT_XY[1], fw, fh)], Z_COVER_OUT - 2.0, Z_COVER_OUT),
            ('cut', dt_holes(), Z_COVER_OUT - 2.0 - E, Z_COVER_OUT + E),
            ('join', [rect_c(DT_XY[0], DT_XY[1], bw, bh)], Z_COVER_OUT, Z_COVER_OUT + DT_BODY_DEPTH),
        ]),
    ]


def summary():
    return {
        'glass front z': Z_GLASS_F,
        'screen post tops z': Z_POST_TOP,
        'depth behind dash back': round(-Z_COVER_OUT - DASH_T, 2),
        'box outside': BOX,
        'flange outside': FLANGE,
        'stud spacing': 2 * STUD_X,
        'bezel': '%g mm ring, %g mm wide, %g mm proud' % (BEZEL_OD, (BEZEL_OD - BEZEL_ID) / 2, BEZEL_H),
    }
