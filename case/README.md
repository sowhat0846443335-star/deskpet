# Desk Mate Robot — 3D printed case

A rounded head on a round body, with wheels on both sides.
- Head: the ESP32-C6-LCD-1.47 screen sits behind an oval visor, and the touch sensor is under the top of the head.
- Body: the buzzer sits in the belly.

Size: about 90 x 58 x 75 mm (W x D x H, including wheels).
Source file: `desk_mate_robot.scad` (OpenSCAD). Every size can be changed at the top of the file.
STL files are in `stl_mate/`. The older box-head version is `desk_pet_robot.scad` / `stl/`.

## Parts
| STL | Qty | How to print | Suggested colour |
|---|---|---|---|
| `head.stl` | 1 | Face down (visor on the bed), with tree supports under the curved front edge | White |
| `head_back.stl` | 1 | Open side up, with supports | White |
| `body.stl` | 1 | Open bottom on the bed, no supports | White |
| `base.stl` | 1 | Flat | Lavender |
| `wheel.stl` | 2 | Outer face down | Mint green |
| `clamp_left.stl`, `clamp_right.stl` | 1 each | Flat | Any |
| `plunger.stl` | 2 | Standing upright | Any |

PLA/PETG, 0.2 mm layers, 3-4 perimeters, 15-20% infill.

## Hardware: M3 x L5 x OD4 inserts (11) and M3 screws
| Location | Inserts | Screws |
|---|---|---|
| Board clamps in the head | 2 | M3 x 8 x 2 |
| Head back cover | 4 | M3 x 8 x 4 (counterbored) |
| Head to body (bottom of the head) | 2 | M3 x 10 x 2 (driven up from inside the body) |
| Base | 3 | M3 x 8 countersunk x 3 |

The insert holes are 3.7 mm. If your inserts are OD 5 mm, set `insert_od = 5.0` and export again.

## Assembly
1. Use a soldering iron at 200-220 °C to press in all 11 inserts.
2. **Head**
   1. Drop the 2 plungers into the holes on the top and bottom of the head from the inside. They press the BOOT/RESET buttons.
   2. Push the board face-first into the pocket behind the visor, with the USB-C port toward the right ear.
   3. Screw on clamp_left and clamp_right.
   4. Slide the TTP223 into the slot under the top of the head, touch pad up and pins toward the back. The skin above it is only 1.2 mm, so it senses through the plastic. The circle on top marks where to touch.
3. **Body**: press the buzzer into the holder behind the belly holes, sound hole facing out.
4. Route the buzzer wires up through the neck hole into the head.
   - Touch I/O -> GPIO 4
   - Buzzer + -> GPIO 3
   - 3V3 / GND
5. Stand the head on the neck ring and fasten it with 2 x M3 x 10 driven up from inside the body.
6. Close the head back cover (4 x M3 x 8) and the base (3 x M3 x 8).
7. Press the wheels into the side sockets, with a drop of glue if needed.
8. The USB-C cable plugs in through the right ear.

## Notes
- The board position comes from the reference model, and the design has been checked for collisions with it. Both clamps press on the board.
- The display window (33.4 x 18 mm) is a best estimate of the active area. If it clips the picture, adjust `win_w`, `win_h`, `win_off_x`, `win_off_z`.
- The bottom button plunger sits in the gap between the head and body. Press it with a toothpick.
- Board reference model: "ESP32-C6-LCD-1.47 Reference CAD Model" by x_giedrius_x (CC BY-NC-SA 4.0). It is used only to check fit.

---

# Retro TV Bot (`retro_bot.scad`, `stl_retro/`) — clamshell front/back

A square TV-shaped body with a dark screen bezel, a lower panel with a speaker grille and two round X / O buttons, boot feet and an antenna.
Size: 64 x 50 x 72 mm body (about 88 mm tall including feet and antenna).

| STL | Qty | Print | Suggested colour |
|---|---|---|---|
| `front.stl` | 1 | Face down, no supports | Light grey |
| `back.stl` | 1 | Back face down, no supports | Light grey |
| `bezel.stl` | 1 | Face down | Black |
| `button_x.stl`, `button_o.stl` | 1 each | Symbol side up | Blue |
| `foot.stl` | 2 | Sole down | Blue |
| `antenna.stl` | 1 | Standing upright | Blue |
| `clamp_left.stl`, `clamp_right.stl` | 1 each | Flat | Any |
| `plunger_top.stl`, `plunger_bottom.stl` | 1 each | Lying flat | Any |

Hardware:
- **8 x M3x5x4 inserts**: 2 for the board clamps, 4 for the half joint, 2 in the top of the feet.
- **8 x M3 x 8 screws**.

Assembly:
1. Press in all inserts: 6 in the front half, 1 in the top of each foot.
2. Fit the feet onto the underside of the front half. Each foot has a pin against rotation and is screwed down from inside, 2 x M3 x 8.
3. Drop in the plungers:
   - `plunger_top` goes down from the top hole, through its guide block.
   - `plunger_bottom` goes up from the bottom hole.
4. Put the bezel in from the inside, face down. Then put the board in face first so it sits between the bezel's corner guides, with USB-C toward the right side. Screw on the 2 clamps.
5. Slide the TTP223 into the slot under the top, pad up and pins toward the back. Press the buzzer into its holder behind the grille.
6. Wire it: Touch I/O -> GPIO 4, buzzer + -> GPIO 3, 3V3 / GND.
7. Close the back half with 4 x M3 x 8 (counterbored), then glue in the button caps and the antenna.

Checked: no collisions with the board model. The bezel touches the display face, and both clamps press the board from behind.

---

# Robot V3 (`robot_v3.scad`, `stl_v3/`) — rounded cube, front + back halves, USB power through the board

Size: 72 x 66 x 72 mm (+3 mm for the touch cap). No battery. Power comes in through **the board's own USB-C**, via a guide channel in the right side.
The USB-C port is at screen height (that is where it sits on the board).

| STL | Qty | Print | Colour |
|---|---|---|---|
| `front.stl` | 1 | Face down, tree supports only around the rounded edge at the bed | Cream |
| `back.stl` | 1 | Back face down | Cream |
| `bezel.stl` | 1 | Face down. **Change filament at 2.4 mm**: blue for the frame ring, then black for the screen panel | Blue -> Black |
| `touch_cap.stl` | 1 | Top face down | Blue |
| `button_x.stl`, `button_o.stl` | 1 each | Symbol up | Blue |
| `clamp_left.stl`, `clamp_right.stl` | 1 each | Flat | Any |
| `plunger_top.stl`, `plunger_bottom.stl` | 1 each | Lying flat | Any |

Hardware:
- **6 x M3x5x4 inserts**: 2 for the board clamps, 4 for the half joint.
- **6 x M3 x 8 screws**.
- Optional: 4 x 8 mm rubber bumpers for the recesses under the body.

Assembly:
1. Press the 6 inserts into the front half.
2. Drop in the plungers: `plunger_top` from the top hole, `plunger_bottom` from the bottom hole.
3. Put the bezel in from the inside, frame ring forward through the screen opening. Then put the board in face first between the bezel's corner guides, with USB-C toward the side channel. Screw on the 2 clamps.
4. Put the TTP223 into the pocket under the touch cap, pad up, with a piece of tape. Push the cap into the round hole on top, with glue if needed. Its pins hang down into the body.
5. Press the buzzer into its holder behind the grille, then glue in the X / O caps.
6. Wire it: Touch I/O -> GPIO 4, buzzer + -> GPIO 3, 3V3 / GND.
7. Close the back half with 4 x M3 x 8.

Checked: no collisions with the board model. The bezel touches the display face, both clamps press the board, and the clamps don't hit the case.
