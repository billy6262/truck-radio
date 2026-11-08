# Dash case

A 3D-printed case that puts the round screen in a cutout in the dash. The radio board and the
DAC are stacked behind the screen. The two knobs mount in the dash separately and are wired
back to the case.

![section](preview/section.png)

| File | What it is |
|---|---|
| `RadioCase/case_geometry.py` | **Every dimension and every solid.** Edit numbers here. |
| `RadioCase/RadioCase.py` | Fusion 360 script that builds native, editable bodies (one component per part, plus see-through reference parts). |
| `preview.py` | Builds the same geometry without Fusion: writes `stl/*.stl`, checks every part against the screen, the boards and the dash for overlaps, and renders `preview/*.png`. |
| `stl/` | Ready-to-print STLs, already turned to the print orientation in the table below. |

Both builders read `case_geometry.py`, so the STLs and the Fusion model always match.

## Running it in Fusion 360

The script is installed as **Utilities → Add-Ins → Scripts and Add-Ins → Scripts → RadioCase**
(a small launcher in `%APPDATA%\Autodesk\Autodesk Fusion 360\API\Scripts\RadioCase` runs the copy
in this folder). Press **Run**. Each run opens a new design, so nothing is overwritten. After
editing `case_geometry.py`, run it again.

To rebuild the STLs and recheck the fit: `python case/preview.py`

## How it goes together (front to back)

1. **Dash:** cut a 98.4 mm hole (a 3-7/8" hole saw) and drill 4 × 3.5 mm holes. Print the
   **drilling template** and trace it; its notch marks 12 o'clock.
2. **Bezel** on the dash face. It covers the glass edge and leaves a 72 mm window over the
   70.13 mm picture. Four short M3 heat-set inserts in its back take the screws, so none show from the front.
3. **Spacer ring** (1.2 mm) behind the dash. It makes up the difference between the glass
   thickness and the dash thickness. `case_geometry.py` sizes it, or swaps it for a shim ring if
   the dash is thicker than the glass.
4. **Screen**, glass rim against the bezel and the flex tab at 6 o'clock. Behind the rim goes a
   1 mm **gasket**: printed TPU, or cut from 1 mm foam tape.
5. **Housing**. Its flange clamps the glass rim through the gasket and the dash between itself
   and the bezel. Use 4 × M3 × 8 screws from behind into the bezel.
6. **Deck**, screwed to 4 columns in the housing. Its 4 posts land on the screen's M2 holes,
   0.3 mm short of the board, so the screen can't be pushed back. If those holes turn out to be
   threaded, M2 screws through the posts will bolt the screen down too.
7. **Back cover**, carrying the **radio board** (up front, on 4 tall columns) and the **DAC**
   (behind it, on short standoffs, jacks facing down). Wire everything on the bench, then fit
   the cover into the housing. The DAC jacks come out through the opening in the bottom wall, and the
   power and knob wires come through the 14 mm hole (use a grommet).

To flash the display: remove the 4 bezel screws and the screen comes out the front on its
cable. Plug into the **UART** port.

## Hardware

| Qty | Part |
|---|---|
| 4 | M3 heat-set inserts, **short** (≤ 4 mm), for the bezel |
| 16 | M3 heat-set inserts (4.0 mm hole, 5 mm deep): deck columns, cover bosses, radio and DAC standoffs |
| 4 | M3 × 8: bezel |
| 16 | M3 × 6: deck, back cover, radio board, DAC |
| 1 | 1 mm foam ring (OD 95.5, ID 81), or print the TPU gasket |
| 1 | grommet for a 14 mm hole |

## Printing

PETG or ASA. PLA softens in a closed truck in summer. 0.2 mm layers, 4 walls.

| Part | Face on the bed | Notes |
|---|---|---|
| Bezel | back (flat side) | no supports; paint or wrap it for the chrome look |
| Spacer ring, gasket, template | either | flat |
| Housing | **front flange** | no supports |
| Deck | back (posts up) | no supports |
| Back cover | outside face | no supports |

## Sizes

- Behind the dash: 86 × 86 mm, 64 mm deep (plus wiring).
- On the dash face: a 114 mm ring standing 5 mm proud.

## Measurements still assumed

These are set in `case_geometry.py`. Measure them and change them if they differ:

| Name | Assumed | What it is |
|---|---|---|
| `GLASS_T` | 2.0 | Thickness of the screen's glass at its outer edge. |
| `PCB_BACK` | 7.0 | Glass front to the back face of the blue board, at an M2 hole. |
| `DASH_T` | 1.5 | Dash sheet thickness. |
| `RADIO_BELOW` | 3.0 | How far pins and solder stick out under the radio board (part of its 21 mm). |
| `INSERT_D` | 4.0 | Radio board and DAC holes assumed M3. |
| DAC jacks | one 48 mm edge, facing down | If they're on another edge, move the opening (`JACK_SLOT_W` cut in the Housing ops). |
