# Reef Watch Pro case – printing & assembly

Designed around Waveshare's official STEP model of the ESP32-S3-Touch-LCD-7 (touch version) and checked
against it: no part of the case, hatch or cover touches the panel, PCB or components.

## Parts

| File | Print orientation | Notes |
|---|---|---|
| `case.stl` | Back face down (as exported) | 198 × 116 × 22 mm. No supports needed. |
| `hatch.stl` | Outer face down (as exported) | 40 × 17 × 7 mm. Service hatch for the BOOT/RESET buttons and the slide switch. |
| `usb_cover.stl` | Outer face down (as exported) | 50 × 43 × 10 mm. Cover for the back USB window, with cable notch. |
| `stand.stl` | Base down (as exported) | 150 × 95 × 67 mm. No supports needed. |

`reefwatch_pro_all_parts.stl` has all four parts laid out, already in print orientation, on one 256 × 256 mm
plate (Bambu P1S / X1 / A1). Bambu Studio imports it as one object: right-click → **Split → To objects** if you want
per-part settings.

Both covers have a 1.2 mm lip that sits flush in a recess round their opening, so they can't be pushed in, and two
clips that stop them coming out. Reprint the case together with the covers: older cases don't have the recesses.

STEP versions are included for editing. None of the parts need supports.

## Suggested settings (Bambu P1S)
- PETG (or PLA if it won't sit near the tank's heat or lights), 0.2 mm layers
- 3 walls, 15–20 % infill
- No brim needed (the case prints fine without one)

## Hardware
- **4 × M3 × 14 button head (ISO 7380) screws**, stainless. Pan head also fits; button heads sit almost flush.
  - Do **not** use longer screws. They thread into the panel's 1.7 mm metal back plate and the LCD sits about
    3 mm behind it: 14 mm goes fully through the plate and stops ~0.9 mm short of the LCD; 16 mm would press on it.
  - 12 mm barely catches the thread.
- 4 × 10 mm self-adhesive rubber bumpers for the stand.

## Assembly
1. Lay the case face up and drop the panel in, glass up. The glass sits flush with the rim on a 2.5 mm ledge.
2. Turn it over and fit the 4 screws through the back into the panel's M3 bosses. Snug only – the thread is thin
   sheet metal and strips easily.
3. **USB cable:** plug the USB-C cable in through the window on the back (either port). Lay the cable in the
   notch on the bottom edge of the USB cover and press the cover into the window until both clips click. The
   cover traps the cable so a tug won't pull the plug out. For a second cable, cut the two 1 mm tabs holding the
   blank next to the notch.
4. **Service hatch:** press the hatch into the window in the bottom edge of the case until both clips click.
5. Stick the bumpers into the recesses under the stand and drop the case into the cradle (screen tilts back 15°).
   The cable runs down between the two rear arms.

## Service access
- **BOOT / RESET buttons and slide switch:** lift the case out of the stand. With the hatch fitted, press the
  buttons through the two holes with a paperclip and move the switch through the slot with a toothpick. To take
  the hatch off, put a fingernail or small screwdriver in the slot in the case at the hatch's right-hand end
  (under its lip) and lever it out.
- **TF card:** take the USB cover off the same way, using the slot in the case at its top edge; the card slot is
  behind it.

## Dimensions used (from the STEP)
- Glass 192.96 × 110.76 mm, R7.88 corners, 1.0 mm thick
- Panel bosses at (−61.6, ±32.9) and (64.6, ±32.9) mm from the glass centre, 7.66 mm behind the glass front
- Deepest component 17.6 mm behind the glass front; case inside depth 18.6 mm
- USB-C sockets at the PCB's left edge (seen from the back), plugs go in sideways along the board
- Push buttons and slide switch on the PCB's bottom edge, facing down
