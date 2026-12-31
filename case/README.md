# 3D-printed case

Case (version 2) with a tilting stand for the **Waveshare ESP32-S3-Touch-LCD-2.1**. It is not designed for the 2.8C board. No part needs supports.

| Path | Contents |
|---|---|
| [`meteoplaneradar-case-a1-pla.3mf`](meteoplaneradar-case-a1-pla.3mf) | Bambu Studio project with every part oriented and all print settings |
| [`stl/`](stl) | The same parts as STL files, already oriented for printing |
| [`source/`](source) | Python model of the case, project generator and fit checks |

## Print with Bambu Studio

The project is set up for a Bambu Lab A1 with a 0.4 mm nozzle and Bambu PLA Basic. Its part and plate names are in Italian.

| Plate | Parts | Notes |
|---|---|---|
| 1 – Black | Fuzzy front ring, button module, BOOT and RST buttons, power slider | 3 mm brim on the buttons and slider only |
| 2 – Orange | Back cover, stand, two pins, centering ring | No brim |
| 3 – Alternative | Smooth front ring | Print it instead of the fuzzy ring if you prefer a smooth surface |

## Print from the STL files

| File | Quantity | Colour | Name in the project |
|---|---|---|---|
| `01-front-ring.stl` | 1 | Black | Anello frontale |
| `02-button-module.stl` | 1 | Black | Modulo tasti |
| `03-boot-button.stl` (short) | 1 | Black | Pulsante BOOT |
| `04-reset-button.stl` (long) | 1 | Black | Pulsante RST |
| `05-power-slider.stl` | 1 | Black | Cursore ON-OFF |
| `06-back-cover.stl` | 1 | Orange | Coperchio posteriore |
| `07-stand.stl` | 1 | Orange | Supporto |
| `08-stand-pin-x2.stl` | **2** | Orange | Perno 1, Perno 2 |
| `09-centering-ring.stl` | 1 | Orange, hidden inside | Anello di centraggio |

The STL files carry no print settings. These are the ones that matter most:

- **Front ring:** 0.16 mm layers, with 0.08 mm for the first 2.24 mm, which form the two front bevels. The fuzzy and smooth rings share the same STL: fuzzy skin is a slicer setting, applied to the outer surface only.
- **Button module:** 0.08 mm layers, classic walls, precise outer wall at 40 mm/s, 100% infill.
- **Buttons and slider:** 0.08 mm layers, 100% infill, 3 mm brim.

## Assembly notes

- The display goes into the front ring from the back.
- The centering ring sits on the board's 4.0 mm standoffs.
- The power slider goes into the slot in the button module **from the inside**. Its fork finds the switch lever on the board.
- The back cover locks into the front ring with a twist.

## Source

The scripts need Python with `numpy`, `manifold3d` and `trimesh`. Dimensions are at the top of `case_model.py`.

- `verify.py` checks fit, clearances and assembly, and rewrites `verify_report.json`.
- `check_slider.py` prints the power slider checks saved in `slider_report.txt`.
- `make_3mf.py` writes a new Bambu Studio project: `FINAL_ALL=1 python3 make_3mf.py output.3mf`. Plate thumbnails are not included.
