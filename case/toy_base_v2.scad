// Toy base v2 - R+D style: slim backboard with a flush slide-in holder,
// plus a rounded electronics box hanging on hidden keyhole studs.
// Units: mm. Print in PETG.

// ---------- toys: [name, A cup/flare diameter, B cup height, C shaft diameter] ----------
toys = [
  ["85mm cup, 35.5mm shaft", 85.0, 11.5, 35.5],
  ["65mm cup, 45.5mm shaft", 65.0,  9.5, 45.5]
];

// ---------- backboard ----------
board_w = 140;  board_h = 206;  board_t = 6;  board_r = 22;  edge_ch = 1.2;
boss_w  = 124;  boss_r  = 18;   boss_cy = 70;              // holder boss, centred on the toy
pocket_d = 91;  pocket_depth = 16;                          // cup pocket
plate_t  = 5;                                               // slide-in plate thickness
dt_front = 104; dt_back = 112;                              // dovetail plate width at front / back face
dt_clear = 0.35;
stop_h   = 6;                                               // solid stop below the plate
slot_w   = 56;                                              // open slot (max shaft + margin)
bump_r   = 0.9;  bump_pos = [[-44, 50], [44, 50]];          // detents, relative to boss centre

// mushroom-head suction cups (53 mm cup, 13.7 mm head, 8.4 mm neck, ~3 mm neck length)
cup_dx = 38;  cup_head_d = 14.4;  cup_neck_d = 8.9;  cup_web = 2.6;  cup_travel = 10;
key_pos  = [[0, 12], [0, 182]];                             // wall-screw keyholes (back)

// ---------- electronics box (outer shell; interior layout comes with the part measurements) ----------
box_w = 104;  box_h = 58;  box_d = 48;  box_r = 9;   // v8: 13 mm deeper for the plug-in carrier board (lid unchanged)
dz = box_d - 30;   // extra depth for the plug-in connector stacks (23 mm + margin)
box_cy = boss_cy + boss_w/2 + 6 + box_h/2;                  // sits just above the holder
stud_dx = 18;  stud_d = 5;  stud_head_d = 9.5;  stud_len = 3.2;  stud_head = 2.2;
wall = 2.2;

adapter_clear = 1.0;  cup_clear = 1.2;  face_min = 2.4;
$fn = 96;

// ---------- helpers ----------
module rrect(w, h, r) { offset(r) offset(-r) square([w, h], center = true); }
module u_slot_down(w, len) { union() { circle(d = w); translate([-w/2, -len]) square([w, len]); } }
module rounded_box(w, h, d, r) {
  hull() for (x = [-1, 1], y = [-1, 1], z = [0, 1])
    translate([x*(w/2 - r), y*(h/2 - r), z ? d - r : r]) sphere(r);
}
boss_h = pocket_depth + plate_t;

// dovetail plate outline in the XZ plane, extruded along Y
module dovetail_bar(len, cl = 0) {
  rotate([-90, 0, 0]) linear_extrude(len)
    polygon([[-(dt_back - cl)/2, 0], [(dt_back - cl)/2, 0], [(dt_front - cl)/2, -plate_t], [-(dt_front - cl)/2, -plate_t]]);
}

// ---------- part: backboard ----------
module backboard() {
  difference() {
    union() {
      // board with chamfered front edge
      hull() {
        linear_extrude(board_t - edge_ch) translate([0, board_h/2]) rrect(board_w, board_h, board_r);
        linear_extrude(board_t) translate([0, board_h/2]) rrect(board_w - 2*edge_ch, board_h - 2*edge_ch, board_r - edge_ch);
      }
      // holder boss with soft top edge
      translate([0, boss_cy, board_t]) hull() {
        linear_extrude(boss_h - 1.5) rrect(boss_w, boss_w, boss_r);
        linear_extrude(boss_h) rrect(boss_w - 3, boss_w - 3, boss_r - 1.5);
      }
      // detent bumps on the channel floor (plates have matching dimples)
      for (p = bump_pos) translate([p[0], boss_cy + p[1], board_t + pocket_depth])
        intersection() { sphere(bump_r); cylinder(r = bump_r, h = bump_r); }
      // keyhole studs for the electronics box (cone under the head prints without support)
      for (sx = [-1, 1]) translate([sx*stud_dx, box_cy + 9, board_t]) {
        cylinder(d = stud_d, h = stud_len);
        translate([0, 0, stud_len]) cylinder(d1 = stud_d, d2 = stud_head_d, h = (stud_head_d - stud_d)/2);
        translate([0, 0, stud_len + (stud_head_d - stud_d)/2]) cylinder(d = stud_head_d, h = stud_head);
      }
    }
    // cup pocket
    translate([0, boss_cy, board_t]) cylinder(d = pocket_d, h = pocket_depth + 1);
    // dovetail channel for the plate, open at the top
    translate([0, boss_cy - boss_w/2 + stop_h, board_t + pocket_depth]) dovetail_bar(boss_w);
    // suction-cup holes
    // suction-cup keyholes: head enters below, board slides down so the neck locks in the slot.
    // The head cavity opens on the front, hidden under the adapter and behind the box.
    for (sx = [-1, 1], cy = [boss_cy, box_cy]) translate([sx*cup_dx, cy, 0]) {
      translate([0, -cup_travel, -1]) cylinder(d = cup_head_d, h = board_t + 2);
      translate([-cup_neck_d/2, -cup_travel, -1]) cube([cup_neck_d, cup_travel, board_t + 2]);
      cylinder(d = cup_neck_d, h = board_t + 2);
      translate([0, 0, cup_web]) hull() { cylinder(d = cup_head_d, h = board_t); translate([0, -cup_travel, 0]) cylinder(d = cup_head_d, h = board_t); }
    }
    // wall keyhole on the back (screw head 8 mm, shank 4 mm)
    for (p = key_pos) translate([p[0], p[1], -0.01]) {
      cylinder(d = 8.6, h = 2.4);
      translate([-2.2, 0, 0]) cube([4.4, 10, 2.4]);
      translate([0, 10, 0]) cylinder(d = 4.4, h = 2.4);
      translate([-4.3, 0, 1.4]) cube([8.6, 10, 1.0]);
    }
  }
}

// ---------- part: slide-in clamp plate (open slot at the bottom) ----------
plate_len = boss_w - stop_h - 0.3;
module clamp_plate() {
  difference() {
    dovetail_bar(plate_len, dt_clear);
    for (p = bump_pos) translate([p[0], p[1] - (-boss_w/2 + stop_h), 0]) sphere(bump_r + 0.15);
    // shaft slot, centred on the pocket, open towards the bottom edge
    translate([0, boss_w/2 - stop_h, -1]) linear_extrude(plate_t + 2) u_slot_down(slot_w, boss_w);
    // finger pull at the top edge
    translate([0, plate_len, plate_t]) scale([1, 0.6, 0.5]) sphere(9);
  }
}

// ---------- part: slide-in suction plate (holds a 100 x 3 mm smooth disc) ----------
// suction_mode = "disc": recess for a glued 100 x 2 mm acrylic/glass/mirror disc (print back face down)
// suction_mode = "printed": solid face, print FRONT face down on a smooth bed so it comes out glossy
suction_mode = "disc";
disc_d = 100;  disc_t = 2;   // 10 cm craft acrylic discs and acrylic mirrors are usually 2 mm
module suction_plate() {
  difference() {
    dovetail_bar(plate_len, dt_clear);
    for (p = bump_pos) translate([p[0], p[1] - (-boss_w/2 + stop_h), 0]) sphere(bump_r + 0.15);
    if (suction_mode == "disc")
      translate([0, boss_w/2 - stop_h, plate_t - disc_t]) cylinder(d = disc_d + 0.6, h = disc_t + 1);
    translate([0, plate_len, plate_t]) scale([1, 0.6, 0.5]) sphere(9);
  }
}

// ---------- part: per-toy adapter ----------
module toy_adapter(A, B, C) {
  od = pocket_d - adapter_clear;  total = pocket_depth - 0.4;  face = total - B;
  assert(A + cup_clear <= od - 3, "Cup/flare too wide");
  assert(face >= face_min, "Cup/flare too tall");
  assert(C <= slot_w - 2, "Shaft too wide");
  difference() {
    cylinder(d = od, h = total);
    translate([0, 0, face]) cylinder(d = A + cup_clear, h = B + 1);
    translate([0, 0, -1]) linear_extrude(total + 2) u_slot_down(C, od);
    translate([0, 0, -0.01]) cylinder(d1 = C + 2, d2 = C, h = 1);
  }
}

// ---------- part: electronics box (tub + front lid) ----------
// Box-local coords: x/y centred on the box, z = 0 at the back (against the board), z = box_d at the face.
// Measured parts (mm): ESP32-C3 23.5x18.1x3.9 | TP4056 26.5x17x4 (+1.8 USB-C) | battery 32.6x19.9x5.6
// OLED 0.91" 38.4x12.2x3.9 (glass 32.0) | GY-530 24.6x10.6x3.1 | buzzer D22.6x11.5 (ears 34.7, snip them)
// slide switch 12.9x6.6x6.1, lever to 11.4 | tact switch 6x6x5.4 | LED bar 55x10x3.2 (assumed)
in_w = box_w - 2*wall;  in_h = box_h - 2*wall;  in_d = box_d - 2*wall;  in_r = box_r - wall;
split_z = box_d - box_r;           // tub / lid joint, where the side walls stop being vertical
lip_h = 1.6;  fit = 0.25;
k45 = box_r*(sqrt(2) - 1);

// layout (box-local x, y)
oled_c = [0, 14.75];   oled_mod = [38.4, 12.2];  oled_win = [25.5, 9];  oled_win_dx = 0;   // v7b: datasheet: active 22.38x5.52, offset 0.71 (x) and 1.08 (y) from module centre; window covers it either way round
led_c  = [0, 2];    led_bar = [55.0, 10.2];   led_win = [50, 4];   diff_t = 0.8;   led_win_dy = 1.45;  // LEDs sit 1.45 mm off-centre (LED edge up)
sens_c = [0, -14];  sens_so = 0.6;  sens_brd = [24.6, 10.6];  sens_hole_dx = 10;   sens_chip_dy = -2.1; sens_ap = [7, 4.5];
btn_x  = [-11, 0, 11];  btn_z = 13 + dz;  btn_hole = 7.0;  cap_d = 6.6;  cap_fl = 9.0;   // btn_z: flange top stays below the rim ledge
brk_post_x = 5.5;  brk_post_z = 6.8 + dz;  brk_y = 18.2;  brk_t = 1.6;  brk_w = 29.6;  brk_z = [4.5 + dz, 17.2 + dz];   // tact: base to stem top 6.0 (datasheet)
car_px = 4.1;  car_pz = 3.2;  car_pw = 1.0;  car_ph = 2.6;   // pocket half-sizes (x, z), wall, wall height
car_post_d = 4.4;
usb_open = [9.6, 3.8];   // v8: TP4056 turned 90 deg, its USB-C now comes out of the bottom wall
tp_rect = [31.5, -25.3, 48.5, 1.2];  tp_z = 8;   // x0, y0, x1, y1 (17 x 26.5, USB end at y0)
tp_usb = [(31.5 + 48.5)/2, 8 + 1.2 + 1.6];        // x, z of its USB-C centre
bat_rect = [5.0, -16.3, 24.9, 16.3];  bat_z = 10.5 + 1.6 + 1.0;   // on the carrier (1 mm foam tape), standing lengthwise
// v8 carrier: full 5x7 cm perfboard (70 x 50) flat at the back, component side to the front; battery taped on top of it (columns Q-X), TP4056 on the floor to its right
car_x0 = -40;  car_y0 = -25;  car_w = 70;  car_h = 50;  car_t = 1.6;
car_z = 10.5;                      // board underside: clears the keyhole stud heads (z 7.65) plus wires on the back
colA_x = car_x0 + 5.8;  row1_y = car_y0 + 3.4;   // hole grid, 2.54 pitch; row 1 at the bottom
function hx(c) = colA_x + c*2.54;  function hy(r) = row1_y + (r - 1)*2.54;   // c: 0 = A
car_holes = [for (x = [2.5, car_w - 2.5], y = [2.5, car_h - 2.5]) [car_x0 + x, car_y0 + y]];   // 4 x M2 screw posts
car_rests = [];
esp_cx = (hx(2) + hx(8))/2;        // ESP on female headers in columns C and I, rows 1-8, USB towards the bottom wall
esp_z  = car_z + car_t + 8.3;      // ESP board underside (8.3 mm female headers)
esp_usb = [esp_cx, esp_z + 1.0 + 1.6];   // x, z of the USB-C centre
hub_rect = [-48, 4, -21, 21];  hub_z = 9;     // above the keyhole stud head (reaches z 7.65), +1 mm for solder tips under the board     // perfboard hub ~25 x 17, moved left to clear the OLED plug
sw_c = [-12, 15.5 + dz];  sw_body = [13.0, 6.7];  sw_clr = 0.8;  sw_wall = 1.0;  sw_slot = [7.4, 4.4];   // lever 3.8 x 3.8 + full travel   // right wall (y, z); sw_wall = wall left in front of the switch
bz_c = [-12, 14 + dz];  bz_d = 22.6;  bz_gap = 2.6;                     // buzzer fires through the left wall
scr_x = 30;  scr_z = split_z - 3.5;   // screws go through the tub's flat bottom wall into lid tabs                                         // lid screws, from underneath
tng_x = 35;                                                        // top snap tongues

module print_clip(w, h, d, r) {   // trims rounded edges so nothing overhangs more than 45 deg at back or face
  kk = r*(sqrt(2) - 1);
  hull() {
    linear_extrude(0.01) offset(r = kk) square([w - 2*r, h - 2*r], center = true);
    translate([0, 0, d/2]) linear_extrude(0.01) offset(r = kk + d/2) square([w - 2*r, h - 2*r], center = true);
    translate([0, 0, d - 0.01]) linear_extrude(0.01) offset(r = kk) square([w - 2*r, h - 2*r], center = true);
  }
}
// back and face edges: small steep chamfer (prints clean, ~31 deg from vertical); vertical corners stay rounded
box_ech = 1.5;  box_ecv = 2.5;
module rrect2(w, h, r) { offset(r = r) square([w - 2*r, h - 2*r], center = true); }
module ch_box(w, h, d, r, ch = box_ech, cv = box_ecv) {
  hull() {
    linear_extrude(0.01) rrect2(w - 2*ch, h - 2*ch, max(r - ch, 0.5));
    translate([0, 0, cv]) linear_extrude(d - 2*cv) rrect2(w, h, r);
    translate([0, 0, d - 0.01]) linear_extrude(0.01) rrect2(w - 2*ch, h - 2*ch, max(r - ch, 0.5));
  }
}
module outer_shape() { ch_box(box_w, box_h, box_d, box_r); }
module cavity(s = 0) { translate([0, 0, wall + s]) ch_box(in_w - 2*s, in_h - 2*s, in_d - 2*s, in_r - s); }
module shell() { difference() { outer_shape(); cavity(); } }
module in_tub() { intersection() { children(); translate([-100, -100, -1]) cube([200, 200, split_z + 1]); } }
module in_lid() { intersection() { children(); translate([-100, -100, split_z]) cube([200, 200, 50]); } }

// ----- tub: back + sides, prints back-down -----
module box_tub() {
  difference() {
    union() {
      in_tub() shell();
      // alignment lip around the joint, carried by a stepped ledge so it is never floating
      intersection() {
        translate([-100, -100, split_z - 0.01]) cube([200, 200, lip_h]);
        difference() { cavity(fit); cavity(fit + 1.1); }
      }
      intersection() {
        translate([-100, -100, split_z - 1.4]) cube([200, 200, 1.41]);
        difference() { cavity(-0.3); cavity(fit + 1.1); }
      }
      intersection() {
        translate([-100, -100, split_z - 2.8]) cube([200, 200, 1.41]);
        difference() { cavity(-0.3); cavity(0.7); }
      }
      // keyhole rails: thicken the back along each slot so the stud head locks with ~0.2 mm play
      for (sx = [-1, 1], side = [-1, 1]) translate([sx*stud_dx + side*((stud_d + 0.6)/2 + 1.1), 8, wall]) cube([2.2, 7, 2*(stud_len - 0.2 - wall)], center = true);
      // battery and charger pads (lift them above the keyhole stud heads)
      // v8 carrier board: two M2 screw posts at its left mounting holes, two rest pads under the cut right edge
      for (p = car_holes) translate([p[0], p[1], 1]) difference() { cylinder(d = 5, h = car_z - 1); translate([0, 0, 1.5]) cylinder(d = 1.7, h = car_z); }
      for (p = car_rests) translate([p[0], p[1], 1]) cylinder(d = 4, h = car_z - 1);
      for (p = [[tp_rect[0] + 3, tp_rect[1] + 6], [tp_rect[2] - 3, tp_rect[1] + 6], [tp_rect[0] + 3, tp_rect[3] - 3], [tp_rect[2] - 3, tp_rect[3] - 3]])
        translate([p[0], p[1], 1]) cylinder(d = 5, h = tp_z - 1);
      // slide-switch pocket on the right wall
      translate([in_w/2 - 2.2, sw_c[0], sw_c[1]]) difference() {   // block overlaps 0.6 into the wall so it fuses cleanly
        hull() {
          cube([5.6, sw_body[0] + sw_clr + 2.8, sw_body[1] + sw_clr + 2.8], center = true);
          translate([2.8 - 0.01, 0, -(sw_body[1] + sw_clr + 2.8)/2 - 6]) cube([0.02, sw_body[0] + sw_clr + 2.8, 0.02], center = true);   // slope a bit steeper than 45 deg
        }
        cube([6.8, sw_body[0] + sw_clr, sw_body[1] + sw_clr], center = true);
      }
      // buzzer cradle (half sleeve on the left wall, tub side of the joint)
      intersection() {
        translate([-in_w/2 + 0.01, bz_c[0], bz_c[1]]) rotate([0, 90, 0]) difference() {
          union() {
            cylinder(d = bz_d + 2.8, h = 9);
            translate([0, -(bz_d + 2.8)/2, 0]) cube([bz_c[1], bz_d + 2.8, 9]);   // solid below the centre, to the floor (stops short of the carrier edge)
          }
          translate([0, 0, -1]) cylinder(d = bz_d + 0.5, h = 20);
        }
        cavity();
        translate([-100, -100, -1]) cube([200, 200, split_z - 0.6]);
      }
    }
    // keyholes: enter at the big hole, box drops down onto the studs
    for (sx = [-1, 1]) translate([sx*stud_dx, 0, -1]) {
      cylinder(d = stud_head_d + 0.8, h = wall + 2);
      translate([-(stud_d + 0.6)/2, 0, 0]) cube([stud_d + 0.6, 9, wall + 2]);
    }
    // button holes in the top wall
    for (bx = btn_x) translate([bx, box_h/2 - wall - 1, btn_z]) rotate([-90, 0, 0]) cylinder(d = btn_hole, h = wall + 2);
    // button carrier screws: countersunk M2 from outside through the top wall into the carrier posts
    for (sx = [-1, 1]) translate([sx*brk_post_x, box_h/2 + 1, brk_post_z]) rotate([90, 0, 0]) {
      cylinder(d = 2.3, h = wall + 2);
      cylinder(d1 = 6, d2 = 2.3, h = 1 + 1.9);
    }
    // USB-C opening, recessed outside so the plug seats fully
    translate([tp_usb[0], -box_h/2 + wall + 1, tp_usb[1]]) rotate([90, 0, 0]) {
      linear_extrude(wall + 2) offset(1.2) square([usb_open[0] - 2.4, usb_open[1] - 2.4], center = true);
      translate([0, 0, 1 + wall - 0.8]) linear_extrude(2) offset(2.5) square([12.6 - 5, 7.2 - 5], center = true);
    }
    // v8: no opening for the ESP's own USB: it stays inside (dual-power safety). Update over WiFi, or open the lid.
    // keep the switch pocket clear of the rim ledge
    // switch recess: clears the rim ledge and thins the wall to sw_wall so the lever sticks out further
    translate([in_w/2 - 6, sw_c[0] - (sw_body[0] + sw_clr)/2 - 0.03, sw_c[1] - (sw_body[1] + sw_clr)/2 - 0.03]) cube([6 + wall - sw_wall, sw_body[0] + sw_clr + 0.06, sw_body[1] + sw_clr + 0.06]);
    // slide-switch lever slot
    translate([box_w/2 - wall - 1, sw_c[0], sw_c[1]]) cube([2*(wall + 2), sw_slot[0], sw_slot[1]], center = true);
    // buzzer grille in the left wall
    for (i = [-2:2], j = [-2:2]) let(y = i*2.6 + (j % 2 == 0 ? 0 : 1.3), z = j*2.25)
      if (y*y + z*z <= 5.2*5.2) translate([-box_w/2 - 1, bz_c[0] + y, bz_c[1] + z]) rotate([0, 90, 0]) cylinder(d = 1.6, h = wall + 2, $fn = 16);
    // lid screws: countersunk M2 through the tub's bottom wall, into tabs hanging from the lid
    for (sx = [-1, 1]) translate([sx*scr_x, -box_h/2 - 1, scr_z]) rotate([-90, 0, 0]) {
      cylinder(d = 2.3, h = 8);
      cylinder(d1 = 6, d2 = 2.3, h = 1 + 1.9);
    }
    // notch the lip where the lid tabs pass
    for (sx = [-1, 1]) translate([sx*scr_x - 4.6, -in_h/2 - 0.01, split_z - 3]) cube([9.2, 5.5, lip_h + 4]);
    // grooves for the lid's snap tongues
    for (sx = [-1, 1]) translate([sx*tng_x - 4.5, in_h/2 - 0.1, split_z - 6.8]) cube([9, 1.1, 3.2]);   // covers the whole bump
    // notch the lip where the tongues pass
    for (sx = [-1, 1]) translate([sx*tng_x - 5, in_h/2 - 2.5, split_z - 3]) cube([10, 2.5 + 0.01, lip_h + 4]);
  }
}

// ----- lid: the front face, prints face-down -----
module box_lid() {
  fz = box_d - wall;   // inner face plane
  difference() {
    union() {
      in_lid() shell();
      // OLED pocket ridges
      translate([oled_c[0], oled_c[1], fz - 2.2]) linear_extrude(2.21) difference() {
        offset(1.4) square([oled_mod[0] + 0.8, oled_mod[1] + 0.6], center = true);
        square([oled_mod[0] + 0.8, oled_mod[1] + 0.6], center = true);
      }
      // LED bar pocket ridges
      translate([led_c[0], led_c[1], fz - 2.8]) linear_extrude(2.81) difference() {
        offset(1.4) square(led_bar, center = true);
        square(led_bar, center = true);
      }
      // sensor standoffs + heat-stake pins (GY-530 holes are ~3 mm)
      for (sx = [-1, 1]) translate([sens_c[0] + sx*sens_hole_dx, sens_c[1], fz - sens_so]) {
        cylinder(d = 4.5, h = sens_so + 0.01);
        translate([0, 0, -3]) cylinder(d = 2.6, h = 3.01, $fn = 24);
      }
      // screw tabs hanging down into the tub (bottom wall side)
      for (sx = [-1, 1]) intersection() {   // runs up into the face so it prints supported
        translate([sx*scr_x - 4, -in_h/2 + 0.3, scr_z - 3.5]) cube([8, 4.3, box_d - wall - (scr_z - 3.5) + 0.01]);
        outer_shape();
      }
      // snap tongues that hook into the tub's top wall
      for (sx = [-1, 1]) translate([sx*tng_x, 0, 0]) {
        intersection() {   // root fused into the lid wall and face so the tongue is never floating
          translate([-4, in_h/2 - 1.6, split_z + lip_h]) cube([8, 1.6 + wall, box_d - wall - (split_z + lip_h) + 0.5]);
          outer_shape();
        }
        translate([-4, in_h/2 - 1.4, split_z - 6.5]) cube([8, 1.2, 6.5 + lip_h + 0.5]);
        hull() {   // ramped bump
          translate([-4, in_h/2 - 0.3, split_z - 5.6]) cube([8, 0.01, 1.6]);
          translate([-4, in_h/2 - 0.3, split_z - 6.5]) cube([8, 0.8, 0.6]);
          translate([-4, in_h/2 - 0.3, split_z - 4.0]) cube([8, 0.01, 0.01]);
        }
      }
    }
    // OLED window, chamfered outward
    translate([oled_c[0] + oled_win_dx, oled_c[1], fz - 0.01]) hull() {
      linear_extrude(0.01) square(oled_win, center = true);
      translate([0, 0, wall + 0.02]) linear_extrude(0.01) square([oled_win[0] + 2*wall, oled_win[1] + 2*wall], center = true);
    }
    // LED slot + rebate for a 0.8 mm white diffuser strip
    translate([led_c[0], led_c[1] + led_win_dy, fz - 1]) linear_extrude(wall + 2) offset(1) square([led_win[0] - 2, led_win[1] - 2], center = true);
    translate([led_c[0], led_c[1] + led_win_dy, fz - diff_t]) linear_extrude(diff_t + 0.4) square([led_bar[0] - 1, 7], center = true);
    // sensor aperture: open, no plastic in front of the lens
    translate([sens_c[0], sens_c[1] + sens_chip_dy, fz - 0.01]) hull() {
      linear_extrude(0.01) offset(1) square([sens_ap[0] - 2, sens_ap[1] - 2], center = true);
      translate([0, 0, wall + 0.02]) linear_extrude(0.01) offset(1) square([sens_ap[0] - 2 + 2*wall, sens_ap[1] - 2 + 2*wall], center = true);
    }
    // grooves for the header solder tips on the front of the OLED and sensor boards
    translate([oled_c[0], oled_c[1] + oled_mod[1]/2 - 0.3, fz + 0.3]) cube([oled_mod[0] + 1, 1.6, 0.62], center = true);   // relief: OLED edge vs inner corner curve
    translate([oled_c[0] - oled_mod[0]/2 + 1.3, oled_c[1], fz + 0.5]) cube([3.6, 11.5, 1.02], center = true);
    for (sy = [-1, 1]) translate([sens_c[0], sens_c[1] + sy*(sens_brd[1]/2 - 1.3), fz + 0.5]) cube([17, 3, 1.02], center = true);
    // pilots for the M2 screws coming through the tub wall
    for (sx = [-1, 1]) translate([sx*scr_x, -in_h/2 - 0.1, scr_z]) rotate([-90, 0, 0]) cylinder(d = 1.7, h = 5);
  }
}

// ----- small parts -----
module button_cap() {   // print flange-down
  cylinder(d = cap_fl, h = 1.0);
  cylinder(d = cap_d, h = 1.0 + wall + 1.2);
}
// button carrier (prints flat, plate down). Local coords: x = box x, y = box z, z = height above the plate.
// Each 6x6 tact switch drops into a pocket; legs (wires already soldered) pass through the floor windows.
// Two posts reach the top wall; M2 screws come in from outside.
module button_bracket() {
  post_h = in_h/2 - (brk_y + brk_t);   // plate front to the top wall's inner face
  difference() {
    union() {
      translate([-(11 + car_px + car_pw), brk_z[0], 0]) cube([2*(11 + car_px + car_pw), brk_z[1] - brk_z[0], brk_t]);
      for (bx = btn_x) translate([bx, btn_z, 0]) difference() {
        translate([-car_px - car_pw, -car_pz - car_pw, 0]) cube([2*(car_px + car_pw), 2*(car_pz + car_pw), brk_t + car_ph]);
        translate([-car_px, -car_pz, brk_t]) cube([2*car_px, 2*car_pz, 10]);
      }
      for (sx = [-1, 1]) translate([sx*brk_post_x, brk_post_z, 0]) cylinder(d = car_post_d, h = brk_t + post_h - 0.1);
    }
    // leg windows under each pocket (2.2 x 6.4 each side)
    for (bx = btn_x, lx = [-1, 1]) translate([bx + lx*3.2 - 1.1, btn_z - car_pz, -1]) cube([2.2, 2*car_pz, 10]);
    // pilot holes for the M2 screws
    for (sx = [-1, 1]) translate([sx*brk_post_x, brk_post_z, 1.5]) cylinder(d = 1.7, h = 20);
  }
}
module diffuser_strip() { linear_extrude(diff_t - 0.1) square([led_bar[0] - 1.4, 6.6], center = true); }

// ----- preview dummies for the electronics -----
module box_parts_preview() {
  fz = box_d - wall;
  color("#1d6fd8") translate([oled_c[0] - oled_mod[0]/2, oled_c[1] - oled_mod[1]/2, fz - 3.9]) cube([oled_mod[0], oled_mod[1], 3.88]);
  color("#222") translate([oled_c[0] - oled_mod[0]/2 + 6.4, oled_c[1] - 5.6, fz - 1.4]) cube([32 - 0.4, 11.2, 1.38]);
  color("#e0e0e0") translate([led_c[0] - led_bar[0]/2 + 0.3, led_c[1] - led_bar[1]/2 + 0.3, fz - 2.8 - 0.4]) cube([led_bar[0] - 0.6, led_bar[1] - 0.6, 2.8]);
  color("#6b3fa0") translate([sens_c[0] - sens_brd[0]/2, sens_c[1] - sens_brd[1]/2, fz - sens_so - 1.0]) cube([sens_brd[0], sens_brd[1], 1.0]);
  // v8 carrier board, ESP on female headers, male headers with Dupont plugs
  color("#1f7a3a") translate([car_x0, car_y0, car_z]) cube([car_w, car_h, car_t]);
  for (c = [2, 8]) color("#111") translate([hx(c) - 1.27, hy(1) - 1.27, car_z + car_t]) cube([2.54, 8*2.54, 8.3]);
  color("#222") translate([esp_cx - 9, hy(1) - 3.6, esp_z]) cube([18, 22.5, 1.0]);
  color("#bbb") translate([esp_cx - 4.5, hy(1) - 3.9, esp_z + 1]) cube([9, 7.4, 3.2]);
  for (g = [[15, 4], [13, 4], [11, 4], [9, 3]]) color("#333") translate([hx(9) - 1.27, hy(g[0]) - 1.27, car_z + car_t]) cube([g[1]*2.54, 2.54, 14.5]);
  color("#333") translate([hx(14) - 1.27, hy(9) - 1.27, car_z + car_t]) cube([2*2.54, 2.54, 14.5]);
  color("#2a7a2a") translate([tp_rect[0], tp_rect[1], tp_z]) cube([17, 26.5, 1.2]);
  color("#bbb") translate([tp_usb[0] - 4.5, tp_rect[1] - 1.8, tp_z + 1.2]) cube([9, 10.8, 3]);
  color("#c8a000") translate([bat_rect[0], bat_rect[1], bat_z]) cube([19.9, 32.6, 5.6]);
  color("#333") translate([-in_w/2 + bz_gap, bz_c[0], bz_c[1]]) rotate([0, 90, 0]) cylinder(d = bz_d, h = 11.5);
  color("#999") translate([in_w/2 - 6.1, sw_c[0] - sw_body[0]/2, sw_c[1] - sw_body[1]/2]) cube([6.1, sw_body[0], sw_body[1]]);
  for (bx = btn_x) color("#444") translate([bx - 3, brk_y + brk_t, btn_z - 3]) cube([6, 3.5, 6]);
  color("#777") translate([0, brk_y, 0]) multmatrix([[1,0,0,0],[0,0,1,0],[0,1,0,0]]) button_bracket();
  for (bx = btn_x) color("#ddd") translate([bx, in_h/2 - 1.0, btn_z]) rotate([-90, 0, 0]) button_cap();
}
module box_shell() { box_tub(); box_lid(); }
module box_front_preview() {}

// ---------- render selector ----------
part = "assembly";  // board | clamp | suction | adapter0 | adapter1 | box | assembly | assembly_suction

if (part == "board") backboard();
if (part == "clamp") clamp_plate();
if (part == "suction") suction_plate();
if (part == "adapter0") toy_adapter(toys[0][1], toys[0][2], toys[0][3]);
if (part == "adapter1") toy_adapter(toys[1][1], toys[1][2], toys[1][3]);
if (part == "box") box_shell();
if (part == "box_tub") box_tub();
if (part == "box_lid") translate([0, 0, box_d]) mirror([0, 0, 1]) box_lid();   // face down
if (part == "button_caps") for (i = [0:2]) translate([i*12, 0, 0]) button_cap();
if (part == "button_bracket") button_bracket();
if (part == "diffuser") diffuser_strip();
if (part == "box_inside") { color("#3a3a3a") box_tub(); box_parts_preview(); }
if (part == "box_closed") { color("#2b2b2b") box_tub(); color("#333") box_lid(); }
module box_in_place() {
  translate([0, box_cy, board_t + 0.2]) { color("#2b2b2b") box_tub(); color("#333") box_lid(); }
}
module plate_in_place() { translate([0, boss_cy - boss_w/2 + stop_h + 0.15, board_t + pocket_depth + 0.4]) children(); }
if (part == "assembly") {
  color("#3a3a3a") backboard();
  color("#555") plate_in_place() clamp_plate();
  color("#777") translate([0, boss_cy, board_t + pocket_depth]) mirror([0, 0, 1]) toy_adapter(toys[1][1], toys[1][2], toys[1][3]);
  box_in_place();
}
if (part == "assembly_suction") {
  color("#3a3a3a") backboard();
  color("#555") plate_in_place() suction_plate();
  color("LightCyan", 0.85) translate([0, boss_cy, board_t + boss_h - disc_t + 0.6]) cylinder(d = disc_d, h = disc_t);
  box_in_place();
}

// ---------- placed parts for an assembled view (export each, then merge) ----------
module at_box() { translate([0, box_cy, board_t + 0.2]) children(); }
if (part == "pl_board")    backboard();
if (part == "pl_plate")    plate_in_place() clamp_plate();
if (part == "pl_adapter")  translate([0, boss_cy, board_t + pocket_depth]) mirror([0, 0, 1]) toy_adapter(toys[1][1], toys[1][2], toys[1][3]);
if (part == "pl_tub")      at_box() box_tub();
if (part == "pl_lid")      at_box() box_lid();
if (part == "pl_caps")     at_box() for (bx = btn_x) translate([bx, in_h/2 - 1.0, btn_z]) rotate([-90, 0, 0]) button_cap();
if (part == "pl_diffuser") at_box() translate([led_c[0], led_c[1] + led_win_dy, box_d - wall - diff_t + 0.05]) diffuser_strip();
