# Dash case

A 3D-printed case for the round screen, the radio board and the DAC:

- The screen glass sits **behind** the dash, under a 75 mm hole.
- A 5 mm trim bezel covers the cut edge of the hole and the step down to the glass.
- The case is held by two studs welded to the back of the dash, one on each side, outside the
  case, like a band-strap mount.
- Power comes in through a Deutsch DT 4-pin bulkhead on the back cover.
- The two knobs mount in the dash separately and are wired back to the case.

![section](preview/section.png)

| File | What it is |
|---|---|
| `RadioCase/case_geometry.py` | **Every dimension and every solid.** Edit numbers here. |
| `RadioCase/RadioCase.py` | Fusion 360 script. It builds native bodies, one component per part, plus see-through reference parts. It saves to the Fusion project **Truck Radio** and exports `fusion/*.f3d`, `fusion/*.step` and view images. |
| `preview.py` | Builds the same geometry without Fusion. It writes `stl/*.stl`, checks every part against the screen, boards, dash, studs and connector for overlaps, and renders `preview/*.png`. |
| `stl/` | Ready-to-print STLs, already turned to the print orientation below. |
| `fusion/` | Written by the Fusion script: `.f3d` (open in Fusion), `.step` (any CAD), views, `run_log.txt`. |

## Running it in Fusion 360

1. Open **Utilities → Add-Ins → Scripts and Add-Ins** (Shift+S).
2. Go to **Scripts → RadioCase**.
3. Press **Run**.

The script builds the model and saves it to the **Truck Radio** project. A launcher in
`%APPDATA%\Autodesk\Autodesk Fusion 360\API\Scripts\RadioCase` runs the copy in this folder. After
editing `case_geometry.py`, run it again. Each run saves a new design (`… v2`, `… v3`).

Hands-off run: `%APPDATA%\Autodesk\Autodesk Fusion 360\API\AddIns\RadioCaseOnce` is an add-in that
runs the script once at Fusion start-up with no message boxes, then turns itself off. To use it
again, set `"runOnStartup": true` in its manifest and restart Fusion. The result is in
`fusion/run_log.txt`.

To rebuild the STLs and recheck the fit without Fusion: `python case/preview.py`

## How it goes together (front to back)

1. **Dash:**
   - Cut a **75 mm** hole.
   - Weld two studs to the **back** of the dash, **120 mm apart** on the hole's horizontal
     centreline (60 mm each side). M6 or 1/4" studs fit the 6.6 mm ear holes.
   - Print the **dash template** to mark the hole and both stud centres. Its notch marks 12 o'clock.
2. **Bezel:**
   - 81 mm across, 5 mm wide, 2 mm proud of the dash.
   - Its sleeve fills the hole down to the glass, so the cut steel edge never shows.
   - The sight line is 71 mm, just outside the 70.13 mm picture.
   - Hold it in with a few drops of CA or epoxy, or a ring of thin VHB under the lip.
3. **Front gasket:** 1 mm foam (or TPU) between the back of the dash and the glass.
4. **Screen:** fastened to the **deck** with 4 × M2 × 5 screws into its threaded posts. The flex
   tab goes at 6 o'clock.
5. **Housing:**
   - An open-fronted box. Its front flange bears on the back of the dash.
   - The two ears go over the studs. Nuts pull the flange tight.
   - Each ear has a 12 mm relief on its face so it sits flat over the weld.
   - The screen and deck go in from the back and screw to 4 columns.
6. **Back cover:**
   - Carries the **radio board** on 4 tall columns and the **DAC** behind it, jacks facing down
     through the opening in the bottom wall.
   - Has the **Deutsch 4-pin** bulkhead (20.6 × 17.6 cut-out, 4 corner holes 33 × 24 mm) and a
     14 mm hole for the knob wires (use a grommet).
   - Wire it all on the bench, then screw the cover on.

To flash the display: take the back cover off, unscrew the deck, and slide the screen out the
back. Plug into the **UART** port.

## Hardware

| Qty | Part |
|---|---|
| 2 | studs welded to the dash, nuts + washers |
| 16 | M3 heat-set inserts (4.0 mm hole, 5 mm deep): deck columns, cover bosses, radio and DAC standoffs |
| 16 | M3 × 6: deck, back cover, radio board, DAC |
| 4 | M2 × 5: screen posts |
| 4 | M3 × 10 + nuts: Deutsch flange |
| 1 | Deutsch DT 4-pin flange receptacle |
| 1 | 1 mm foam ring (OD 95.5, ID 76.5), or print the TPU gasket |
| 1 | grommet for a 14 mm hole |

## Printing

PETG or ASA. PLA softens in a closed truck in summer. 0.2 mm layers, 4 walls.

| Part | Face on the bed | Notes |
|---|---|---|
| Bezel | front (flat face) | small part, print slow; paint or foil it |
| Housing | front flange | no supports |
| Deck, back cover, gasket, template | flat side | no supports |

## Sizes

- **Behind the dash:**
  - 102 × 102 mm box, 60 mm deep.
  - 110 mm flange, with ears reaching 70 mm each side of centre.
  - Allow for the Deutsch plug and its wires behind the cover.
- **On the dash face:** an 81 mm ring, 2 mm proud.

## Measurements still assumed

These are set in `case_geometry.py`:

| Name | Assumed | What it is |
|---|---|---|
| `DASH_T` | 1.5 | Dash sheet thickness. |
| `STUD_HOLE_D` | 6.6 | Stud size (M6 or 1/4"). |
| `DT_HOLE_D` | 3.4 | Deutsch flange hole size (4 holes, 4 mm in from both edges at each corner). |
| `RADIO_BELOW` | 3.0 | Pins and solder under the radio board (part of its 21 mm). |
| `INSERT_D` | 4.0 | Radio board and DAC holes assumed M3. |
| DAC jacks | one 48 mm edge, facing down | If they're on another edge, move the jack opening. |
