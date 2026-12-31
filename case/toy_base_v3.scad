// Toy base v3 - sleek: one rounded body, round twist-lock (bayonet) inserts, floating edge.
// Suction-only wall mount (4 x 53 mm mushroom-head cups). Box from v2 is unchanged.
include <toy_base_v2.scad>      // v2 params, box, helpers (run with -D part="none")

board_t = 6.8;                   // v2 was 6: gives the cup heads (~2.9 mm + 3 mm neck) ~0.9 mm clearance behind the dial
disc_d = 99.2;                   // acrylic disc measured 99 mm; pocket is +0.6 = 99.8
disc_t = 1.8;                    // acrylic disc measured 1.6-1.7 mm + glue film
part3   = "assembly";            // board | ins_suction | ins_cap0 | ins_cap1 | assembly | assembly_cap
boss_od = 124;                   // round holder
hold_id = 106;                   // recess for the inserts
ins_od  = hold_id - 0.8;
rec_d   = 9;                     // recess depth
dial_h  = 9;  dial_od = 118;     // raised grip dial: rests on the holder rim, covers the lug slots
ins_h   = rec_d + dial_h;        // total insert height
taper   = 4;                     // back face inset (floating look)
lug_n = 3;  lug_w = 14;  lug_r = 2.2;  lug_h = 2.6;  lug_z = 1.4;   // insert lugs (z from insert back)
grv_h = 3.25;  grv_r = lug_r + 0.4;  grv_turn = 35;                   // holder groove
lug_R = ins_od/2 + lug_r;  grv_R = hold_id/2 + grv_r;
click = 0.45;            // detent interference (0.35 on the first test print)
cup_dx_top = 33;         // upper cups closer in so they stay hidden behind the narrower top
neck_pinch = 0.55;       // slot bumps per side: 8.9 -> 7.8 mm for the 8.4 mm neck, so the plate can't ride up off the cups
ent_w = lug_w + 1.2;                                                  // entry slot width

module outline2d() hull() {
  translate([0, boss_cy]) circle(d = boss_od + 12);
  translate([0, box_cy + 4]) offset(r = 16) square([box_w - 14, box_h - 18], center = true);
}
module arc_seg(r_in, r_out, a0, a1) {   // annular sector in 2D
  intersection() {
    difference() { circle(r = r_out); circle(r = r_in); }
    polygon([[0, 0], for (a = [a0 : (a1 - a0)/12 : a1]) (r_out + 5) * [cos(a), sin(a)]]);
  }
}
module board3() {
  difference() {
    union() {
      hull() {   // floating edge: back smaller than front, soft front chamfer
        linear_extrude(0.01) offset(-taper) outline2d();
        translate([0, 0, board_t - 1.6]) linear_extrude(0.01) outline2d();
        translate([0, 0, board_t - 0.01]) linear_extrude(0.01) offset(-1.6) outline2d();
      }
      translate([0, boss_cy, board_t - 0.01]) hull() {   // round holder, sloped sides
        cylinder(d = boss_od + 4, h = 0.01);
        translate([0, 0, rec_d - 1.6]) cylinder(d = boss_od, h = 0.01);
        translate([0, 0, rec_d - 0.01]) cylinder(d = boss_od - 3.2, h = 0.01);
      }
      // box hooks are now separate screw-on parts (see box_hook), see the holes below
    }
    translate([0, boss_cy, board_t]) {
      cylinder(d = hold_id, h = rec_d + 1);                                   // recess
      translate([0, 0, rec_d - 0.6]) cylinder(d1 = hold_id, d2 = hold_id + 1.6, h = 0.61);   // lead-in
      for (i = [0 : lug_n - 1]) rotate(90 + i * 360/lug_n) {
        // entry slot from the top down to the groove
        translate([0, 0, lug_z - 0.4]) linear_extrude(rec_d) arc_seg(hold_id/2 - 1, hold_id/2 + grv_r, -ent_w/(PI*hold_id)*180, ent_w/(PI*hold_id)*180);
        // groove: turn clockwise to lock; 45 deg roof prints clean and carries the pull
        ga = ent_w/(PI*hold_id)*180;
        rotate(-ga - grv_turn) rotate_extrude(angle = 2*ga + grv_turn) polygon([[hold_id/2 - 1, lug_z - 0.4], [grv_R, lug_z - 0.4],
          [grv_R, lug_z + 2.1 + lug_R - grv_R], [hold_id/2 - 1, lug_z + 2.1 + lug_R - hold_id/2 + 1]]);
      }
    }
    // detent bumps are added below (union after difference)
    // box hook screws: 3.6 x 13 washer-head self-tappers from the FRONT, the 9.2 mm head is the hook (tip cut flush at the back)
    for (sx = [-1, 1]) translate([sx*stud_dx, box_cy + 9, -1]) cylinder(d = 2.9, h = board_t + 2, $fn = 32);
    // position marks on the rim: wide = locked, narrow = open (35 deg up)
    translate([0, boss_cy, board_t]) { rotate(0) translate([59.8, -1.3, 6.8]) cube([5, 2.6, 5]); rotate(grv_turn) translate([59.8, -0.6, 6.8]) cube([5, 1.2, 5]); }
    // wall suction-cup keyholes: head enters, board slides down, neck snaps past two bumps
    for (sx = [-1, 1], k = [0, 1]) translate([sx*(k ? cup_dx_top : cup_dx), k ? box_cy : boss_cy, 0]) {
      translate([0, -cup_travel, -1]) cylinder(d = cup_head_d, h = board_t + 2);
      difference() {
        union() { translate([-cup_neck_d/2, -cup_travel, -1]) cube([cup_neck_d, cup_travel, board_t + 2]); cylinder(d = cup_neck_d, h = board_t + 2); }
        for (e = [-1, 1]) translate([e*(cup_neck_d/2 + 1.6 - neck_pinch), -2.8, -2]) cylinder(r = 1.6, h = cup_web + 2, $fn = 32);
      }
      translate([0, 0, cup_web]) hull() { cylinder(d = cup_head_d, h = board_t); translate([0, -cup_travel, 0]) cylinder(d = cup_head_d, h = board_t); }
    }
  }
  // detent: small bump in each groove, just before the locked position
  translate([0, boss_cy, board_t]) for (i = [0 : lug_n - 1]) rotate(90 + i * 360/lug_n - grv_turn + 9)
    translate([hold_id/2 + grv_r - 0.01, 0, lug_z + 0.45]) rotate([0, -90, 0]) cylinder(r1 = 1.4, r2 = 0.6, h = (hold_id/2 + grv_r) - (ins_od/2 + lug_r) + click, $fn = 24);
}
// click ridge: last ~2.4 mm of each lug stands 0.3 mm proud, so the dial snaps over the plate's bump right at the end of the turn
lug_ridge = 0.45;           // 0.3 on the caps was "almost there"
module lug_ridges() for (i = [0 : lug_n - 1]) rotate(90 + i * 360/lug_n - grv_turn) {
  la = lug_w/(PI*ins_od)*180;
  pt = [[la - 5.4, 0], [la - 2.9, 1], [la - 0.6, 1], [la, 0.2], [la, -3], [la - 5.4, -3]];
  hull() {
    translate([0, 0, lug_z]) linear_extrude(1.5) polygon([for (q = pt) (lug_R + max(q[1], -3)*(q[1] > 0 ? lug_ridge : 0.4)) * [cos(q[0]), sin(q[0])]]);
    translate([0, 0, lug_z]) linear_extrude(1.8) polygon([for (q = pt) (lug_R + min(q[1], 0)*0.4) * [cos(q[0]), sin(q[0])]]);
  }
}
module lugs() for (i = [0 : lug_n - 1]) rotate(90 + i * 360/lug_n - grv_turn) {
  la = lug_w/(PI*ins_od)*180;
  rotate(-la) rotate_extrude(angle = 2*la) polygon([[ins_od/2 - 1, lug_z], [lug_R, lug_z], [lug_R, lug_z + 1.8], [ins_od/2 - 1, lug_z + 1.8 + lug_R - ins_od/2 + 1]]);
}
module dial2d() difference() {          // 12 finger scallops
  circle(d = dial_od);
  for (i = [0:11]) rotate(15 + i*30) translate([dial_od/2 + 7.6, 0]) circle(r = 10.5);
}
module insert_body() difference() { insert_raw(); translate([52.8, 0, ins_h - 0.6]) cylinder(d = 2.6, h = 1, $fn = 32); }
module insert_raw() {
  translate([0, 0, 0.2]) cylinder(d = ins_od, h = rec_d);
  translate([0, 0, rec_d]) hull() {
    linear_extrude(0.01) circle(d = dial_od - 8);
    linear_extrude(dial_h - 0.01) circle(d = dial_od - 8);
  }
  translate([0, 0, rec_d]) linear_extrude(dial_h - 1.4) dial2d();
  for (k = [0:3]) translate([0, 0, ins_h - 1.4 + k*0.35]) linear_extrude(0.351) offset(delta = -0.35*(k + 1)) dial2d();
  lugs();
  lug_ridges();
}
// suction insert: 100 x 2 mm acrylic disc glued into the raised face
module ins_suction() difference() {
  insert_body();
  translate([0, 0, ins_h - disc_t]) cylinder(d = disc_d + 0.6, h = disc_t + 1);
}
// clamp caps, shaped to the measured toys. [r, z] profiles of the space removed, z from the pocket floor.
// pink: base 84 mm, domed, 13 mm tall at the neck; neck 37.5; head 39
prof_pink = [[0,-1],[43,-1],[43,5],[37,9.4],[26,12.1],[21,12.7],[19.6,13.6],[19.6,ins_h-1.5],[21.1,ins_h+0.01],[21.1,ins_h+1],[0,ins_h+1]];
// glitter: base 62 x 10 mm; groove 36.5 mm; shaft 44 mm. A 3 mm lip sits in the groove, then opens for the shaft
// (glitter re-measured from the level photo: rim 8.3 mm thick (caliper), flat to r 28, then a ~7 mm radius curve up into the 36.5 mm neck)
g_rim = 7.8;  g_R = 7;  g_n = 18.25;     // clamp height (0.5 under the rim for squeeze), curve radius, neck radius
g_hole = 19.1;  g_a = acos((g_n + g_R - g_hole)/g_R);
prof_glit = concat([[0,-1],[31.8,-1],[31.8,g_rim]],
  [for (k = [0 : 12]) let (a = 90 - (90 - g_a)*k/12) [g_n + g_R - g_R*cos(a), g_rim + g_R - g_R*sin(a)]],
  [[g_hole,14.6],[22.8,17.4],[23.2,ins_h+0.01],[23.2,ins_h+1],[0,ins_h+1]]);
module ins_cap_p(prof) difference() { insert_body(); rotate_extrude() polygon(prof); }
// toy stand-ins for the section views
// pink: three-lobed "clover" base, measured from the bottom + level photos (84 mm across two lobes).
// Six-lobe pocket = clover + clover turned 180, so the curve can point up or down (every 60 deg).
p_a = 28.5;  p_r = 16.9;  p_cl = 1.6;  p_logo = 32;      // lobe centre, lobe radius, side clearance, logo badge position
p_ridge = [[25.6,12.65],[28.6,11.85],[32,10.85],[35.4,9.95],[37.2,9.3],[40,8.05],[43,6.65],[44.4,5.65],[45.4,4.35]];   // lobe ridge height
p_sq = 0.45;                                              // ceiling under the ridge, for a light squeeze
prof_clover = concat([[0,-1],[48,-1],[48,3]], [for (k = [len(p_ridge)-1 : -1 : 0]) [p_ridge[k][0], p_ridge[k][1] - p_sq]],
  [[23.2,13.3],[21.5,14.4],[20.4,15.6],[20.4,17.4],[21,ins_h+0.01],[21,ins_h+1],[0,ins_h+1]]);
module clover2d(o = 0, n = 6) { circle(r = 26.4 + o, $fn = 96); for (k = [0 : n-1]) rotate(90 + k*360/n) hull() { translate([p_a, 0]) circle(r = p_r + o, $fn = 96); circle(r = 12); } }
module ins_clover() difference() {
  insert_body();
  intersection() { rotate_extrude() polygon(prof_clover); union() { translate([0,0,-1]) linear_extrude(ins_h + 3) offset(-4) offset(4) clover2d(p_cl); } }
  for (k = [0 : 5]) intersection() { rotate(90 + k*60) translate([p_logo, 0, 6]) cylinder(d = 13.5, h = 9.2, $fn = 48); translate([0,0,1.7]) rotate_extrude() polygon(prof_clover); }   // room for the raised badge
}
module toy_pink() rotate_extrude() polygon([[0,0],[42,0],[42,4],[36.5,9.3],[26,12.2],[20.5,13],[18.75,15],[18.75,60],[0,60]]);
module toy_glit() rotate_extrude() polygon(concat([[0,0],[31,0],[29.6,5.6],[28.3,8.3]],
  [for (k = [0 : 12]) let (a = 90 - 90*k/12) [25.25 - 7*cos(a), 15.3 - 7*sin(a)]], [[18.25,18.2],[21.3,18.2],[21.8,18.8],[21.8,60],[0,60]]));
module box3() translate([0, box_cy, board_t + 0.2]) { color("#2b2b2b") box_tub(); color("#333") box_lid(); }

if (part3 == "board") board3();
if (part3 == "ins_suction") ins_suction();
if (part3 == "ins_cap0") ins_clover();
if (part3 == "ins_cap1") ins_cap_p(prof_glit);
if (part3 == "assembly") {
  color("#2a2a2a") board3();
  color("#3d3d3d") translate([0, boss_cy, board_t]) rotate(-0) ins_suction();
  color("LightCyan", 0.85) translate([0, boss_cy, board_t + ins_h - disc_t + 0.05]) cylinder(d = disc_d, h = disc_t);
  box3();
}
if (part3 == "assembly_cap") {
  color("#2a2a2a") board3();
  color("#3d3d3d") translate([0, boss_cy, board_t]) ins_cap_p(prof_pink);
  box3();
}

// lock test: just the ring wall + a thin insert ring
if (part3 == "test_ring") translate([0,0,-board_t+2]) intersection() {
  translate([0,-boss_cy,0]) board3();
  translate([0,0,board_t-2]) difference() { cylinder(d = boss_od + 4, h = 40); translate([0,0,-1]) cylinder(d = hold_id - 6, h = 42); }
}
if (part3 == "test_insert") difference() { insert_body(); translate([0,0,-1]) cylinder(d = ins_od - 7, h = 40); }
if (part3 == "sec_pink" || part3 == "sec_glit") difference() {
  union() {
    color("#4a6fa5") translate([0,0,-board_t]) intersection() { translate([0,-boss_cy,0]) board3(); cylinder(d=140,h=40); }
    if (part3 == "sec_pink") { color("#dddddd") ins_cap_p(prof_pink); color("#d050b0") toy_pink(); }
    else { color("#dddddd") ins_cap_p(prof_glit); color("#a060d0") toy_glit(); }
  }
  translate([-200,-400,-50]) cube(400);
}

if (part3 == "test_cup") translate([-34, -165, 0]) intersection() { board3(); translate([23, 146, -1]) cube([22, 36, 20]); }   // quick suction-cup clip test

// screw-on box hook: replaces the printed pin. Shank 5.3 x 2.95 leaves ~0.1 mm play on the tub's 3.0 mm rails (was ~0.5)
module box_hook(pilot, dot = 0) translate([0, 0, 7.25]) rotate([180, 0, 0]) difference() {
  union() { cylinder(d = 5.3, h = 2.96, $fn = 48); translate([0,0,2.95]) cylinder(d1 = 5.3, d2 = 9.5, h = 2.11, $fn = 48); translate([0,0,5.05]) cylinder(d = 9.5, h = 2.2, $fn = 48); }
  translate([0,0,-1]) cylinder(d = pilot, h = 6.8, $fn = 24);
  if (dot) translate([0,0,6.65]) cylinder(d = 2.5, h = 1, $fn = 24);
}
if (part3 == "hooks") for (k = [0:2]) { translate([k*16 - 16, -8, 0]) box_hook(2.6); translate([k*16 - 16, 8, 0]) box_hook(1.7, 1); }   // front row M3, back row (dot on the head) M2

// collars for the washer-head screws: 5.3 mm fills the tub's 5.6 mm slot; three heights to pick the snuggest (box rail is 3.0)
if (part3 == "collars") for (k = [0:2], m = [0:1]) translate([k*14 - 14, m*14 - 7, 0]) difference() { cylinder(d = 5.3, h = [3.0, 3.2, 3.4][k], $fn = 48); translate([0,0,-1]) cylinder(d = 3.9, h = 6, $fn = 32); }

// suction dial printed face down: peel-out grid under the disc pocket (0.2 mm gap to the pocket floor), no slicer support needed
if (part3 == "suction_print") {
  translate([0, 0, ins_h]) rotate([180, 0, 0]) ins_suction();
  linear_extrude(disc_t - 0.2) intersection() {
    circle(d = disc_d + 0.6 - 1.0, $fn = 180);
    rotate(90) union() { difference() { circle(d = 200); circle(d = disc_d + 0.6 - 2.8, $fn = 180); } for (x = [-51 : 3 : 51]) translate([x - 0.45, -60]) square([0.9, 120]); for (y = [-30, 0, 30]) translate([-60, y - 0.45]) square([120, 0.9]); }
  }
}
