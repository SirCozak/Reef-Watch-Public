# ReefDisplay case: print and assembly notes

Designed around Waveshare's official 3D model of the ESP32-S3-Touch-LCD-1.28. Every part was checked
against that model: zero overlap with the board, and the hold-down pins land on bare PCB edge.

## Parts (all PLA or PETG, 0.2 mm layers, 15 % infill, 3 walls)

| File | Orientation on the plate | Supports |
|---|---|---|
| `shell.stl` | Front (window side) **down** | None (the USB slot bridges 13.5 mm) |
| `back_cover.stl` | Flat outside face **down**, pins pointing up | None |
| `stand.stl` | Base **down** | Tree supports for the curved seat only (Bambu Studio: "tree(auto)", "support on build plate only") |
| `back_cover_wall.stl` | Use this instead of `back_cover` for wall or cabinet mounting (two keyholes, 24 mm apart) | None |

PETG is the better choice next to an aquarium: it copes with warmth and humidity. The case is not waterproof,
so keep it away from splashes.

## Assembly
1. Drop the board into the shell, screen first. The USB-C socket goes in the slot at the bottom.
2. Fit the back cover. The ring on its inside centres it, and the five little pins press the board against the front lip.
3. Fix it with **3 × M2 × 8 self-tapping screws** (or M2 × 8 machine screws, which cut their own thread in the plastic).
4. BOOT / RESET can be pressed through the two small holes with a toothpick.
5. Plug in the USB-C cable, feed it down through the stand's slot, and sit the case in the stand. It drops in from above;
   the low front lip holds the bezel. The cable runs out of the back along the desk.

A straight USB-C plug up to ~13 mm wide × 8 mm thick fits. A right-angle cable also works well with the stand.

## Changing the design
`reefdisplay_case.py` is the parametric CadQuery source. Tilt, clearances, wall thickness and the window
size are constants at the top. Run `python reefdisplay_case.py` to regenerate the STL and STEP files.
