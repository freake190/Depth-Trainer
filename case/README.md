# Case and mount

Made for a Creality K1C in ABS. The settings are in the Orca projects.

| File in `stl/` | What it is |
|---|---|
| Box tub v8, Box lid v7b | Electronics box |
| Button carrier v8, Button caps x3 | Buttons |
| LED diffuser 1.0 mm | White window for the light bar |
| Plate v3 - screw hooks, Screw collars | Mounting plate for 4 suction cups; the box hangs on screws |
| **Dial v3 - suction** | Twist-in holder for any toy with a suction cup. Needs a 99 mm acrylic disc |
| Dial v3 - glitter cap | **Example only.** Clamps one particular toy and may not fit yours |

To make your own cap, measure the toy with a caliper and change the profile `prof_glit` in `toy_base_v3.scad`.

`orca/Depth trainer box.3mf` also still holds the older tub v6, button carrier v4 and 0.7 mm diffuser. Print the versions in the table. `orca/Mounting plate v3.3mf` also holds a second toy-specific cap ("pink cap"); delete that plate unless you want to study it.

## Sources
`toy_base_v2.scad` holds the box, `toy_base_v3.scad` the plate and dials. Keep them together, because v3 includes v2.

    openscad -D 'part="box_tub"' -o tub.stl toy_base_v2.scad
    openscad -D 'part="none"' -D 'part3="board"' -o plate.stl toy_base_v3.scad
