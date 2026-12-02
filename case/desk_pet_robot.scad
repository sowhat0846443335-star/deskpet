// Desk Pet Robot — 3D printable case
// Waveshare ESP32-C6-LCD-1.47(-M) + TTP223 touch + HC-12085 buzzer
// Assembled with M3 heat-set inserts (M3 x L5 x OD4) and M3 x 8 screws.
//
// Coordinate frame (assembled):  X = width (USB-C on +X)   Z = up   Y = depth (face at Y=0, back at +Y)
// Board reference model is placed with: head(X,Y,Z) = (board x, 7 - board z, board y)
//
// Render a single part:  openscad -D 'part="shell"' -o shell.stl desk_pet_robot.scad
// parts: shell | back | clamp_left | clamp_right | plunger | antenna | assembly | print_plate

part = "assembly";

/* ---------- heat-set insert (edit to match yours) ---------- */
insert_od   = 4.0;   // knurl outer diameter
insert_len  = 5.0;   // insert length
insert_hole = insert_od - 0.3;   // melt-in hole: slightly smaller than OD
insert_depth = insert_len + 1.0;
screw_clear = 3.4;   // M3 clearance

/* ---------- main dimensions ---------- */
wall   = 2.4;
in_w   = 58;      // interior X
in_h   = 30;      // interior Z
in_d   = 40;      // interior Y (front inner face -> back opening)
r_out  = 6;       // outer corner radius (XZ)
out_w  = in_w + 2*wall;
out_h  = in_h + 2*wall;
out_d  = in_d + wall;          // shell depth (front wall + interior)
cover_t = 2.4;

/* ---------- board (from reference STL) ---------- */
mod_w = 36.36; mod_h = 20.32;   // display module outline
pocket_clear = 0.45;
pocket_d = 1.0;                 // module sits 1.0 into the front wall
glass_y = wall - pocket_d;      // = 1.4 : display glass plane
win_w = 33.4; win_h = 18.0; win_r = 1.5; win_off_x = 0; win_off_z = 0;

// board z -> head Y
function bz(z) = glass_y + 5.6 - z;
usb_y  = (bz(-0.05) + bz(-3.21)) / 2;     // USB-C centre depth
btn_x  = 11.36;  btn_y = (bz(-0.41) + bz(-1.33)) / 2;
clamp_face_r = bz(-3.21);                 // USB-C shell underside (right clamp)
clamp_face_l = bz(-2.80);                 // left-end components underside

/* ---------- touch sensor TTP223 (14 x 11 x 1.8 PCB) ---------- */
tp_len = 14; tp_w = 11; tp_t = 1.8;
tp_x = -8;                 // centre X on the head top
tp_y0 = 8;                 // front end of the slot
tp_skin = 1.2;             // wall left above the touch pad
tp_clear = 0.35;

/* ---------- buzzer HC-12085 (12 dia x 8.5) ---------- */
bz_d = 12.0; bz_h = 8.5;
bz_x = -4; bz_z = 0;

/* ---------- feet / extras ---------- */
foot_h = 4;

$fn = 64;
eps = 0.01;

// ---------------- helpers ----------------
module rrect_xz(w, h, r, y0, y1) {          // rounded rectangle in XZ, extruded along Y
  hull() for (sx = [-1, 1], sz = [-1, 1])
    translate([sx*(w/2 - r), y0, sz*(h/2 - r)]) rotate([-90, 0, 0]) cylinder(r = r, h = y1 - y0);
}
module ycyl(d, y0, y1, x = 0, z = 0) { translate([x, y0, z]) rotate([-90, 0, 0]) cylinder(d = d, h = y1 - y0); }
module xcyl(d, x0, x1, y = 0, z = 0) { translate([x0, y, z]) rotate([0, 90, 0]) cylinder(d = d, h = x1 - x0); }
module zcyl(d, z0, z1, x = 0, y = 0) { translate([x, y, z0]) cylinder(d = d, h = z1 - z0); }

// corner post positions for the back cover screws
post_pos = [for (sx = [-1, 1], sz = [-1, 1]) [sx*(in_w/2 - 3.5), sz*(in_h/2 - 3.5)]];
post_len = 10;
// clamp bosses
boss_l = [-24, 0];
boss_r = [23.5, 11];
boss_d = insert_od + 4.4;

// ---------------- shell ----------------
module shell() {
  difference() {
    union() {
      // body
      difference() {
        union() {
          // front chamfer 1 mm
          hull() {
            rrect_xz(out_w - 2, out_h - 2, r_out - 1, 0, 1);
            rrect_xz(out_w, out_h, r_out, 1, out_d);
          }
        }
        rrect_xz(in_w, in_h, r_out - wall, wall, out_d + 1);
      }
      // ears (decorative rings on both sides)
      for (s = [-1, 1]) xcyl(18, s > 0 ? out_w/2 - 0.5 : -out_w/2 - 1.6, s > 0 ? out_w/2 + 1.6 : -out_w/2 + 0.5, y = usb_y + 4, z = 0);
      // feet
      for (s = [-1, 1]) translate([s*21 - 6, 3, -out_h/2 - foot_h]) cube([12, out_d - 6, foot_h + 1]);
      // clamp bosses (front wall -> clamp plane)
      ycyl(boss_d, wall - eps, clamp_face_l, boss_l[0], boss_l[1]);
      ycyl(boss_d, wall - eps, clamp_face_r, boss_r[0], boss_r[1]);
      // tie the right boss to the top wall
      translate([boss_r[0] - boss_d/2, wall - eps, boss_r[1]]) cube([boss_d, clamp_face_r - wall, in_h/2 - boss_r[1] + eps]);
      // back-cover screw posts, chamfered underneath so they print face-down without support
      for (p = post_pos) {
        hull() {
          ycyl(boss_d, out_d - post_len, out_d, p[0], p[1]);
          translate([p[0] + sign(p[0])*(boss_d/2) - (p[0] > 0 ? 0.01 : 0), 0, p[1] + sign(p[1])*(boss_d/2)])
            ycyl(0.01, out_d - post_len - boss_d, out_d, 0, 0);
        }
      }
      // touch-sensor slot rails (under the top wall)
      for (s = [-1, 1]) {
        rx = tp_x + s*(tp_w/2 + tp_clear);
        // side wall of the slot
        translate([s > 0 ? rx : rx - 1.2, tp_y0, in_h/2 - (tp_t - tp_skin) - 1.2 - 0.3]) cube([1.2, tp_len + tp_clear + 0.5, (tp_t - tp_skin) + 1.2 + 0.3 + eps]);
        // lip under the PCB edge
        translate([s > 0 ? rx - 0.8 : rx, tp_y0, in_h/2 - (tp_t - tp_skin) - 1.2 - 0.3]) cube([0.8, tp_len + tp_clear + 0.5, 1.2]);
      }
      // front stop for the touch PCB
      translate([tp_x - tp_w/2 - tp_clear, tp_y0 - 1.2, in_h/2 - 2]) cube([tp_w + 2*tp_clear, 1.2, 2 + eps]);
    }
    // display window (chamfered on the outside)
    hull() {
      translate([win_off_x, -1, win_off_z]) rrect_xz(win_w + 2.4, win_h + 2.4, win_r + 1.2, 0, 0.01);
      translate([win_off_x, 0, win_off_z]) rrect_xz(win_w, win_h, win_r, 1.2, 1.21);
    }
    translate([win_off_x, 0, win_off_z]) rrect_xz(win_w, win_h, win_r, 1, wall + 1);
    // module pocket
    translate([-(mod_w + pocket_clear)/2, glass_y, -(mod_h + pocket_clear)/2]) cube([mod_w + pocket_clear, pocket_d + 1, mod_h + pocket_clear]);
    // USB-C opening (right side, through ear)
    hull() for (sz = [-1, 1]) xcyl(8.2, in_w/2 - 1, out_w/2 + 3, usb_y, sz*(13.2 - 8.2)/2);
    // button pin holes (top and bottom)
    for (s = [-1, 1]) zcyl(3.1, s > 0 ? in_h/2 - 1 : -out_h/2 - 1, s > 0 ? out_h/2 + 1 : -in_h/2 + 1, btn_x, btn_y);
    // insert holes
    ycyl(insert_hole, clamp_face_l - insert_depth, clamp_face_l + 1, boss_l[0], boss_l[1]);
    ycyl(insert_hole, clamp_face_r - insert_depth, clamp_face_r + 1, boss_r[0], boss_r[1]);
    for (p = post_pos) ycyl(insert_hole, out_d - insert_depth, out_d + 1, p[0], p[1]);
    // touch pocket into the top wall (leaves tp_skin) + slot
    translate([tp_x - tp_w/2 - tp_clear, tp_y0, in_h/2 - 0.1]) cube([tp_w + 2*tp_clear, tp_len + tp_clear + 0.5, 0.1 + (wall - tp_skin)]);
    // touch target ring engraved on top
    translate([tp_x, tp_y0 + tp_len/2, out_h/2 - 0.4]) difference() { cylinder(d = 11, h = 1); translate([0, 0, -1]) cylinder(d = 9.4, h = 3); }
    translate([tp_x, tp_y0 + tp_len/2, out_h/2 - 0.4]) cylinder(d = 3, h = 1);
    // antenna socket
    zcyl(3.3, out_h/2 - 2, out_h/2 + 1, 18, 20);
  }
}

// ---------------- back cover ----------------
module back_cover() {
  lip = 2.0; lip_t = 1.6; fit = 0.25;
  difference() {
    union() {
      rrect_xz(out_w, out_h, r_out, out_d, out_d + cover_t);
      // locating lip that slides inside the shell
      difference() {
        rrect_xz(in_w - 2*fit, in_h - 2*fit, r_out - wall, out_d - lip, out_d + eps);
        rrect_xz(in_w - 2*fit - 2*lip_t, in_h - 2*fit - 2*lip_t, max(0.5, r_out - wall - lip_t), out_d - lip - 1, out_d + 1);
      }
      // buzzer holder ring
      ycyl(bz_d + 0.3 + 3.2, out_d - 6, out_d + eps, bz_x, bz_z);
    }
    // buzzer pocket + side slot for leads
    ycyl(bz_d + 0.3, out_d - 7, out_d + 0.01, bz_x, bz_z);
    translate([bz_x - 2, out_d - 7, bz_z - bz_d/2 - 3]) cube([4, 6.5, 4]);
    // sound holes
    for (a = [0:60:359]) ycyl(1.6, out_d - 1, out_d + cover_t + 1, bz_x + 3.6*cos(a), bz_z + 3.6*sin(a));
    ycyl(2.0, out_d - 1, out_d + cover_t + 1, bz_x, bz_z);
    // lip clearance around screw posts
    for (p = post_pos) ycyl(boss_d + 0.8, out_d - lip - 1, out_d + eps, p[0], p[1]);
    // screw holes, countersunk on the outside
    for (p = post_pos) {
      ycyl(screw_clear, out_d - 1, out_d + cover_t + 1, p[0], p[1]);
      translate([p[0], out_d + cover_t - 1.6, p[1]]) rotate([-90, 0, 0]) cylinder(d1 = screw_clear, d2 = 6.6, h = 1.61);
    }
    // little "vent smile" for style
    for (i = [-3:3]) ycyl(2.2, out_d - 1, out_d + cover_t + 1, 14 + i*2.6, -9 + 0.35*i*i);
  }
}

// ---------------- board clamps (flat tabs, print flat) ----------------
clamp_t = 3;
module clamp_left_2d() {
  hull() {
    translate(boss_l) circle(d = boss_d);
    translate([-18.0, -7.8]) square([3.0, 15.6]);
  }
}
module clamp_left() {
  difference() {
    union() {
      translate([0, clamp_face_l, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t) clamp_left_2d();
    }
    ycyl(screw_clear, 0, 40, boss_l[0], boss_l[1]);
  }
}
module clamp_right_2d() {
  union() {
    translate([14, -3]) square([5.5, 13]);
    hull() {
      translate(boss_r) circle(d = boss_d);
      translate([14, 7.2]) square([5.5, 2.8]);
    }
  }
}
module clamp_right() {
  difference() {
    translate([0, clamp_face_r, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t) clamp_right_2d();
    ycyl(screw_clear, 0, 40, boss_r[0], boss_r[1]);
  }
}

// ---------------- button plunger (x2) ----------------
gap_btn = in_h/2 - 11.28;     // wall inner face -> button cap
module plunger() {
  // printed upright; head outside, flange inside the case, tip touches the button
  cylinder(d = 2.6, h = 1.0 + wall);                    // shaft through wall (+1 mm proud outside)
  translate([0, 0, 1.0 + wall]) cylinder(d = 4.6, h = 0.8);   // flange (keeps it captive)
  translate([0, 0, 1.0 + wall + 0.8]) cylinder(d = 2.0, h = gap_btn - 0.8 - 0.3);
}

// ---------------- antenna ----------------
module antenna() {
  cylinder(d = 3.0, h = 2.2);             // peg into the top
  translate([0, 0, 2.2]) cylinder(d = 2.4, h = 9);
  translate([0, 0, 2.2 + 9 + 2.2]) sphere(d = 5);
}

// ---------------- reference parts (assembly preview only) ----------------
module ref_board() {
  color("DimGray") multmatrix([[1, 0, 0, 0], [0, 0, -1, glass_y + 5.6], [0, 1, 0, 0]]) import("ref_board.stl");
}
module ref_touch() { color("Red") translate([tp_x - tp_w/2, tp_y0 + 0.2, in_h/2 + (wall - tp_skin) - tp_t]) cube([tp_w, tp_len, tp_t]); }
module ref_buzzer() { color("Black") ycyl(bz_d, out_d - bz_h, out_d, bz_x, bz_z); }

// ---------------- part selector ----------------
if (part == "shell") shell();
else if (part == "back") back_cover();
else if (part == "clamp_left") clamp_left();
else if (part == "clamp_right") clamp_right();
else if (part == "plunger") plunger();
else if (part == "antenna") antenna();
else if (part == "assembly") {
  color("WhiteSmoke") shell();
  color("LightSkyBlue") back_cover();
  color("Orange") { clamp_left(); clamp_right(); }
  color("Orange") for (s = [-1, 1]) translate([btn_x, btn_y, s*(out_h/2 + 1)]) rotate([s > 0 ? 180 : 0, 0, 0]) plunger();
  color("Orange") translate([18, 20, out_h/2 - 2.2]) antenna();
  ref_board(); ref_touch(); ref_buzzer();
}
else if (part == "board_fit") {          // anything here = the board collides with the case
  intersection() { union() { shell(); back_cover(); clamp_left(); clamp_right(); } ref_board(); }
}
