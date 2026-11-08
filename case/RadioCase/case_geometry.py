"""Truck Radio dash case: every dimension and every solid, in one place.

Both builders read this file:
  - RadioCase.py      (Fusion 360 script -> native, editable bodies)
  - ../preview.py     (manifold3d -> STLs, fit checks, preview renders)
so the two can never disagree. Edit a number here, then re-run whichever you need.

Units: mm. Axes, looking at the dash from the driver's seat:
  x = right, y = up, z = toward you (out of the dash).
  z = 0 is the FRONT face of the dash panel; everything behind the dash has z < 0.

Layout (front to back):
  bezel ring on the dash face (covers the glass edge, 4 hidden M3 screws from behind)
  | dash panel | spacer ring | housing flange (clamps the glass rim through a gasket)
  screen -> deck (4 posts on the screen's M2 holes) -> radio board -> DAC -> back cover
The back cover carries the radio board and the DAC, so all the wiring is done on the bench.
"""

# ----------------------------------------------------------------------------- dash
DASH_T = 1.5          # dash sheet thickness
DASH_CUT_D = 98.4     # round cutout in the dash (3-7/8" hole saw = 98.4 mm)
DASH_HOLE_D = 3.5     # 4 small holes for the bezel screws

# ----------------------------------------------------------------------------- screen
# Waveshare ESP32-S3-Touch-LCD-2.8C. Official outline drawing + your caliper numbers.
GLASS_D = 95.86       # round cover glass (drawing: 95.86 +/- 0.15)
GLASS_T = 2.0         # cover-glass thickness at the rim            <-- MEASURE
VIEW_D = 70.13        # active display area
LCD_D = 76.0          # LCD module behind the glass (from the drawing)
SCREEN_T = 10.0       # glass front to the tallest part on the back of the board
PCB_BACK = 7.0        # glass front to the BACK face of the board at the M2 holes  <-- MEASURE
FPC_W = 36.0          # flex tab at 6 o'clock that runs out to the glass edge
# M2 holes, centre of the glass = (0, 0). x: your 59 / 35 mm spacings.
# y: drawing (holes 20.36 / 61.06 mm below the board's top edge, board centred on the glass).
SCREEN_HOLES = [(-29.5, 12.64), (29.5, 12.64), (-17.5, -28.06), (17.5, -28.06)]

GASKET_T = 1.0        # foam / TPU ring between the glass rim and the housing
SQUEEZE = 0.3         # how much the gasket is compressed when the screws are tight

# ----------------------------------------------------------------------------- fasteners
SCREW_R = 53.5        # bezel screws: radius from the screen centre (at 0/90/180/270 deg)
M3_CLEAR = 3.4
INSERT_D = 4.0        # M3 heat-set insert hole (use 4.2 for "Ruthex"-style 4.6 OD inserts)
INSERT_DEPTH = 5.0
BEZEL_INSERT_DEPTH = 4.0   # short M3 inserts in the bezel (1 mm of skin left on the face)
M2_CLEAR = 2.4
M2_HEAD_D = 4.4
M2_HEAD_T = 1.6

# ----------------------------------------------------------------------------- bezel
BEZEL_OD = 114.0
BEZEL_T = 5.0
BEZEL_OPEN_D = 72.0   # a hair bigger than the 70.13 mm active area
BEZEL_EDGE_T = 1.0    # thickness at the inner (sight) edge
BEZEL_FLAT_R = 46.0   # the cone from the sight edge reaches full height here
BEZEL_ROUND = 2.0     # outer edge rounding

# ----------------------------------------------------------------------------- housing
FLANGE_T = 4.0
LCD_BORE_D = 80.0     # clears the LCD module; the flange face around it holds the glass rim
BODY = 86.0           # outside of the rounded-square body behind the flange
BODY_R = 10.0
WALL = 2.4
CABLE_GAP = 6.0       # behind the screen for its 12-pin cable plug
DECK_T = 3.0
DECK_HOLE_D = 50.0    # big centre hole in the deck for cables
DECK_COL_XY = (36.0, 32.0)  # 4 columns that hold the deck, at (+/-x, +/-y)
DECK_COL_D = 8.0
POST_D = 5.5          # posts that land on the screen's M2 holes
POST_GAP = 0.3        # posts stop this far short of the board (no pressure on the PCB)
BOSS_XY = (30.0, 38.6)  # back-cover screw bosses, merged into the top and bottom walls
BOSS_D = 7.0

# ----------------------------------------------------------------------------- radio board
RADIO_L, RADIO_W, RADIO_T = 78.0, 63.0, 21.0   # 78 runs left-right
RADIO_HOLES = (72.0, 57.0)                     # 4 corners, 3 mm in from every edge
RADIO_BELOW = 3.0     # solder joints / pins under the board (part of the 21 mm)
RADIO_GAP = 3.0       # deck to the tallest part on the radio board
RADIO_COL_D = 6.0

# ----------------------------------------------------------------------------- DAC
DAC_S, DAC_T = 48.0, 16.0
DAC_HOLES = 42.0      # 3 mm in from every edge
DAC_BELOW = 2.0
DAC_Y = -15.5         # pushed toward the bottom wall so the jacks reach the opening
DAC_GAP = 2.0         # under the radio board
DAC_STANDOFF = 4.0
DAC_STANDOFF_D = 6.0
JACK_SLOT_W = 42.0    # opening in the bottom wall for the RCA / 3.5 mm jacks

COVER_T = 2.5
WIRE_HOLE_D = 14.0    # power + encoder wires (use a grommet)
WIRE_HOLE_XY = (0.0, 24.0)

TEMPLATE_X = 160.0    # the dash drilling template is laid out beside the assembly

# ============================================================================= derived Z
Z_GLASS_BACK = -GLASS_T
Z_CLAMP = -(GLASS_T + GASKET_T - SQUEEZE)      # where the housing face meets the gasket
SPACER_T = round(-Z_CLAMP - DASH_T, 3)         # >0: flat spacer ring behind the dash
if SPACER_T >= 0.4:
    Z_HF = Z_CLAMP                              # housing front face
    SHIM_T = 0.0
elif SPACER_T > -0.4:
    Z_HF, SPACER_T, SHIM_T = -DASH_T, 0.0, 0.0  # close enough: the gasket takes it up
else:
    Z_HF, SHIM_T = -DASH_T, -SPACER_T           # thick dash: shim ring sits in the dash hole
    SPACER_T = 0.0
Z_HB = Z_HF - FLANGE_T                          # back of the flange
Z_DECK_F = -(SCREEN_T + CABLE_GAP)
Z_DECK_B = Z_DECK_F - DECK_T
Z_RADIO_TOP = Z_DECK_B - RADIO_GAP
Z_RADIO_MOUNT = Z_RADIO_TOP - (RADIO_T - RADIO_BELOW)
Z_RADIO_BOT = Z_RADIO_MOUNT - RADIO_BELOW
Z_DAC_TOP = Z_RADIO_BOT - DAC_GAP
Z_DAC_MOUNT = Z_DAC_TOP - (DAC_T - DAC_BELOW)
Z_COVER_IN = min(Z_DAC_MOUNT - DAC_STANDOFF, Z_DAC_MOUNT - DAC_BELOW - 1.0)
Z_COVER_OUT = Z_COVER_IN - COVER_T
Z_POST_TIP = -(PCB_BACK + POST_GAP)
assert Z_DECK_F < Z_HB - 1, "deck would hit the flange: increase CABLE_GAP"

# ============================================================================= shapes
# ('circle', x, y, d) | ('rect', x0, y0, x1, y1) | ('rrect', cx, cy, w, h, r)
# A prism op extrudes the UNION of its shapes from z0 to z1 (z0 < z1):
#   ('new' | 'join' | 'cut', [shapes], z0, z1)
# A revolve op spins a closed (r, z) outline around the z axis into a new body:
#   ('revolve', [(r, z), ...])
E = 0.2  # overshoot so cuts never leave a zero-thickness skin


def circ(x, y, d):
    return ('circle', float(x), float(y), float(d))


def quad(points_xy, d):
    """The same circle at (+/-x, +/-y)."""
    x, y = points_xy
    return [circ(sx * x, sy * y, d) for sx in (-1, 1) for sy in (-1, 1)]


def screw_ring(d, cx=0.0):
    return [circ(cx + SCREW_R * c, SCREW_R * s, d) for c, s in ((1, 0), (0, 1), (-1, 0), (0, -1))]


def rrect(w, h, r, cx=0.0, cy=0.0):
    return ('rrect', float(cx), float(cy), float(w), float(h), float(r))


def bezel_outline():
    ri, ro = BEZEL_OPEN_D / 2, BEZEL_OD / 2
    pts = [(ri, 0.0), (ro, 0.0), (ro, BEZEL_T - BEZEL_ROUND)]
    import math
    n = 8  # quarter-round approximated with 8 segments
    cx, cz = ro - BEZEL_ROUND, BEZEL_T - BEZEL_ROUND
    for i in range(1, n):
        a = math.radians(90.0 * i / n)
        pts.append((cx + BEZEL_ROUND * math.cos(a), cz + BEZEL_ROUND * math.sin(a)))
    pts += [(ro - BEZEL_ROUND, BEZEL_T), (BEZEL_FLAT_R, BEZEL_T), (ri, BEZEL_EDGE_T)]
    return [(round(r, 4), round(z, 4)) for r, z in pts]


FPC_NOTCH = ('rect', -FPC_W / 2, -(GLASS_D / 2 - 0.3), FPC_W / 2, -(LCD_BORE_D / 2 - 6.0))


def parts():
    """Printed parts, in assembled position."""
    inner = BODY - 2 * WALL
    bx, by = BOSS_XY
    out = []

    out.append(dict(name='Bezel', color=(0.80, 0.80, 0.82), ops=[
        ('revolve', bezel_outline()),
        ('cut', screw_ring(INSERT_D), -E, BEZEL_INSERT_DEPTH),
    ]))

    if SPACER_T > 0:
        out.append(dict(name='Spacer ring', color=(0.25, 0.25, 0.25), ops=[
            ('new', [circ(0, 0, BEZEL_OD)], Z_HF, -DASH_T),
            ('cut', [circ(0, 0, GLASS_D + 1.7)], Z_HF - E, -DASH_T + E),
            ('cut', screw_ring(M3_CLEAR), Z_HF - E, -DASH_T + E),
        ]))
    if SHIM_T > 0:
        out.append(dict(name='Shim ring', color=(0.25, 0.25, 0.25), ops=[
            ('new', [circ(0, 0, GLASS_D - 0.4)], Z_CLAMP - SHIM_T, Z_CLAMP),
            ('cut', [circ(0, 0, LCD_BORE_D + 1)], Z_CLAMP - SHIM_T - E, Z_CLAMP + E),
            ('cut', [FPC_NOTCH], Z_CLAMP - SHIM_T - E, Z_CLAMP + E),
        ]))

    out.append(dict(name='Gasket (TPU or foam)', color=(0.1, 0.1, 0.1), ops=[
        ('new', [circ(0, 0, GLASS_D - 0.4)], Z_GLASS_BACK - GASKET_T, Z_GLASS_BACK),
        ('cut', [circ(0, 0, LCD_BORE_D + 1)], Z_GLASS_BACK - GASKET_T - E, Z_GLASS_BACK + E),
        ('cut', [FPC_NOTCH], Z_GLASS_BACK - GASKET_T - E, Z_GLASS_BACK + E),
    ]))

    out.append(dict(name='Housing', color=(0.18, 0.18, 0.2), ops=[
        ('new', [circ(0, 0, BEZEL_OD)], Z_HB, Z_HF),
        ('join', [rrect(BODY, BODY, BODY_R)], Z_COVER_IN, Z_HB),
        ('cut', [rrect(inner, inner, BODY_R - WALL)], Z_COVER_IN - E, Z_HB),
        ('cut', [circ(0, 0, LCD_BORE_D)], Z_HB - E, Z_HF + E),
        ('cut', [FPC_NOTCH], Z_HB - E, Z_HF + E),
        ('cut', screw_ring(M3_CLEAR), Z_HB - E, Z_HF + E),
        # deck columns (sit on the flange) and cover bosses (merged into the walls)
        ('join', quad(DECK_COL_XY, DECK_COL_D), Z_DECK_F, Z_HB),
        ('join', quad(BOSS_XY, BOSS_D), Z_COVER_IN, Z_HB),
        ('cut', quad(DECK_COL_XY, INSERT_D), Z_DECK_F - E, Z_DECK_F + INSERT_DEPTH),
        ('cut', quad(BOSS_XY, INSERT_D), Z_COVER_IN - E, Z_COVER_IN + INSERT_DEPTH),
        # opening in the bottom wall for the DAC's jacks (open to the back edge)
        ('cut', [('rect', -JACK_SLOT_W / 2, -BODY / 2 - 1, JACK_SLOT_W / 2, -inner / 2 + 1)],
         Z_COVER_IN - E, Z_DAC_TOP + 1.0),
    ]))

    deck_side = inner - 0.8
    out.append(dict(name='Deck', color=(0.35, 0.35, 0.38), ops=[
        ('new', [rrect(deck_side, deck_side, BODY_R - WALL - 0.4)], Z_DECK_B, Z_DECK_F),
        ('cut', [circ(0, 0, DECK_HOLE_D)], Z_DECK_B - E, Z_DECK_F + E),
        ('cut', quad(BOSS_XY, BOSS_D + 0.8), Z_DECK_B - E, Z_DECK_F + E),
        ('cut', quad(DECK_COL_XY, M3_CLEAR), Z_DECK_B - E, Z_DECK_F + E),
        ('join', [circ(x, y, POST_D) for x, y in SCREEN_HOLES], Z_DECK_F, Z_POST_TIP),
        ('cut', [circ(x, y, M2_CLEAR) for x, y in SCREEN_HOLES], Z_DECK_B - E, Z_POST_TIP + E),
        ('cut', [circ(x, y, M2_HEAD_D) for x, y in SCREEN_HOLES], Z_DECK_B - E, Z_DECK_B + M2_HEAD_T),
    ]))

    rx, ry = RADIO_HOLES[0] / 2, RADIO_HOLES[1] / 2
    dh = DAC_HOLES / 2
    dac_pts = [(sx * dh, DAC_Y + sy * dh) for sx in (-1, 1) for sy in (-1, 1)]
    out.append(dict(name='Back cover', color=(0.30, 0.30, 0.33), ops=[
        ('new', [rrect(BODY, BODY, BODY_R)], Z_COVER_OUT, Z_COVER_IN),
        ('join', quad((rx, ry), RADIO_COL_D), Z_COVER_IN, Z_RADIO_MOUNT),
        ('join', [circ(x, y, DAC_STANDOFF_D) for x, y in dac_pts], Z_COVER_IN, Z_DAC_MOUNT),
        ('cut', quad((rx, ry), INSERT_D), Z_RADIO_MOUNT - INSERT_DEPTH, Z_RADIO_MOUNT + E),
        ('cut', [circ(x, y, INSERT_D) for x, y in dac_pts], Z_DAC_MOUNT - INSERT_DEPTH, Z_DAC_MOUNT + E),
        ('cut', quad(BOSS_XY, M3_CLEAR), Z_COVER_OUT - E, Z_COVER_IN + E),
        ('cut', [circ(*WIRE_HOLE_XY, WIRE_HOLE_D)], Z_COVER_OUT - E, Z_COVER_IN + E),
    ]))

    tx = TEMPLATE_X
    out.append(dict(name='Dash drilling template', color=(0.9, 0.75, 0.2), ops=[
        ('new', [circ(tx, 0, BEZEL_OD + 10)], 0.0, 1.2),
        ('cut', [circ(tx, 0, DASH_CUT_D)], -E, 1.2 + E),
        ('cut', screw_ring(DASH_HOLE_D, cx=tx), -E, 1.2 + E),
        ('cut', [('rect', tx - 2, BEZEL_OD / 2 + 1, tx + 2, BEZEL_OD / 2 + 6)], -E, 1.2 + E),  # "up" mark
    ]))
    return out


def references():
    """Stand-ins for the bought parts (not printed): used for fit checks and in Fusion."""
    rl, rw = RADIO_L / 2, RADIO_W / 2
    ds = DAC_S / 2
    hole_keep = [circ(x, y, 7.0) for x, y in SCREEN_HOLES]
    return [
        dict(name='REF dash panel', color=(0.55, 0.12, 0.1), ops=[
            ('new', [('rect', -85, -75, 85, 75)], -DASH_T, 0.0),
            ('cut', [circ(0, 0, DASH_CUT_D)], -DASH_T - E, E),
            ('cut', screw_ring(DASH_HOLE_D), -DASH_T - E, E),
        ]),
        dict(name='REF screen glass', color=(0.05, 0.05, 0.08), ops=[
            ('new', [circ(0, 0, GLASS_D)], Z_GLASS_BACK, 0.0),
        ]),
        dict(name='REF screen LCD + board', color=(0.1, 0.25, 0.55), ops=[
            ('new', [circ(0, 0, LCD_D)], -(PCB_BACK - 1.6), Z_GLASS_BACK),
            ('join', [('rect', -FPC_W / 2 + 2, -44.0, FPC_W / 2 - 2, -30)], -(PCB_BACK - 1.6), Z_GLASS_BACK),
            ('join', [circ(0, 0, 66.0)], -PCB_BACK, -(PCB_BACK - 1.6)),
            ('cut', [('rect', -40, -40, 40, -32.34)], -PCB_BACK - E, -(PCB_BACK - 1.6) + E),
            # parts on the back of the board, keeping clear of the M2 holes
            ('join', [circ(0, 0, 60.0)], -SCREEN_T, -PCB_BACK),
            ('cut', hole_keep, -SCREEN_T - E, -PCB_BACK),
        ]),
        dict(name='REF radio board', color=(0.1, 0.45, 0.2), ops=[
            ('new', [('rect', -rl, -rw, rl, rw)], Z_RADIO_MOUNT, Z_RADIO_MOUNT + 1.6),
            ('cut', quad((RADIO_HOLES[0] / 2, RADIO_HOLES[1] / 2), 3.2), Z_RADIO_MOUNT - E, Z_RADIO_MOUNT + 1.6 + E),
            ('join', [('rect', -rl + 6, -rw + 4, rl - 6, rw - 4)], Z_RADIO_MOUNT + 1.6, Z_RADIO_TOP),
            ('join', [('rect', -rl + 6, -rw + 4, rl - 6, rw - 4)], Z_RADIO_BOT, Z_RADIO_MOUNT),
            ('cut', quad((RADIO_HOLES[0] / 2, RADIO_HOLES[1] / 2), 7.0), Z_RADIO_BOT - E, Z_RADIO_MOUNT),
        ]),
        dict(name='REF DAC', color=(0.55, 0.1, 0.45), ops=[
            ('new', [('rect', -ds, DAC_Y - ds, ds, DAC_Y + ds)], Z_DAC_MOUNT, Z_DAC_MOUNT + 1.6),
            ('cut', [circ(sx * DAC_HOLES / 2, DAC_Y + sy * DAC_HOLES / 2, 3.2) for sx in (-1, 1) for sy in (-1, 1)],
             Z_DAC_MOUNT - E, Z_DAC_MOUNT + 1.6 + E),
            ('join', [('rect', -ds + 5, DAC_Y - ds + 5, ds - 5, DAC_Y + ds - 5)], Z_DAC_MOUNT + 1.6, Z_DAC_TOP),
            # jacks along the bottom edge
            ('join', [('rect', -18, DAC_Y - ds, 18, DAC_Y - ds + 14)], Z_DAC_MOUNT + 1.6, Z_DAC_MOUNT + 13.0),
            ('join', [('rect', -ds + 4, DAC_Y - ds + 4, ds - 4, DAC_Y + ds - 4)], Z_DAC_MOUNT - DAC_BELOW, Z_DAC_MOUNT),
            ('cut', [circ(sx * DAC_HOLES / 2, DAC_Y + sy * DAC_HOLES / 2, 7.0) for sx in (-1, 1) for sy in (-1, 1)],
             Z_DAC_MOUNT - DAC_BELOW - E, Z_DAC_MOUNT),
        ]),
    ]


def summary():
    return {
        'spacer ring thickness': SPACER_T,
        'shim ring thickness': SHIM_T,
        'housing front face z': Z_HF,
        'depth behind dash face': -Z_COVER_OUT,
        'depth behind dash back (what must fit in the dash)': -Z_COVER_OUT - DASH_T,
        'body outside': BODY,
        'bezel OD': BEZEL_OD,
    }
