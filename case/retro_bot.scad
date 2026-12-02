// Retro TV Bot — clamshell (front + back halves) desk robot
// Waveshare ESP32-C6-LCD-1.47(-M) behind a dark screen bezel, TTP223 under the top,
// HC-12085 buzzer behind the speaker grille in the lower panel, boot feet, antenna.
// Fasteners: M3 x L5 x OD4 heat-set inserts (8) + M3 x 8 screws (8)
//
// Frame: X = width (USB-C on +X), Y = depth (face at Y=0, back at Y=bd), Z = up (bottom of body Z=0)
// Export a part:  openscad -D 'part="front"' -o front.stl retro_bot.scad
// parts: front | back | bezel | clamp_left | clamp_right | plunger_top | plunger_bottom
//        button_x | button_o | foot | antenna | assembly | board_fit

part = "assembly";

/* ---------- inserts ---------- */
insert_od    = 4.0;
insert_len   = 5.0;
insert_hole  = insert_od - 0.3;
insert_depth = insert_len + 1.0;
screw_clear  = 3.4;
boss_d       = insert_od + 4.4;

/* ---------- body ---------- */
bw = 64; bh = 72; bd = 50;     // outer W x H x D
bR = 10;                       // front-view corner radius
bre = 4;                       // radius of the front/back edges
wall = 2.4;
split_y = 26;                  // front half | back half

/* ---------- screen ---------- */
zs = 46;                                   // board / screen centre height
scr_w = 42; scr_h = 28; scr_r = 5;         // opening in the front
bez_w = 47; bez_h = 33; bez_r = 6; bez_t = 1.2;
bez_clear = 0.4;
glass_y = wall + bez_t;                    // display glass sits right behind the bezel (3.6)
win_w = 33.4; win_h = 18.0; win_r = 1.5; win_off_x = 0; win_off_z = 0;
mod_w = 36.36; mod_h = 20.32;

function bz(z) = glass_y + 5.6 - z;        // board z -> Y
usb_y = (bz(-0.05) + bz(-3.21)) / 2;
btn_x = 11.36; btn_y = (bz(-0.41) + bz(-1.33)) / 2; btn_reach = 11.28;
clamp_face_r = bz(-3.21);
clamp_face_l = bz(-2.80);

/* ---------- lower panel ---------- */
btn_cap_x = 17; btn_cap_z = 15; btn_cap_d = 13;
grille_z = 15;
bz_d = 12.0; bz_h = 8.5;

/* ---------- touch ---------- */
tp_len = 14; tp_w = 11; tp_t = 1.8;
tp_x = 0; tp_y0 = 8; tp_skin = 1.2; tp_clear = 0.35;

/* ---------- feet / antenna ---------- */
foot_x = 14; foot_y = 21; leg_d = 11; leg_h = 6; sole_z = -15.6;
ant_y = 38;

$fn = 56;
eps = 0.01;

// ================= helpers =================
module ycyl(d, y0, y1, x = 0, z = 0) { translate([x, y0, z]) rotate([-90, 0, 0]) cylinder(d = d, h = y1 - y0); }
module xcyl(d, x0, x1, y = 0, z = 0) { translate([x0, y, z]) rotate([0, 90, 0]) cylinder(d = d, h = x1 - x0); }
module zcyl(d, z0, z1, x = 0, y = 0) { translate([x, y, z0]) cylinder(d = d, h = z1 - z0); }
module rrect_xz(w, h, r, y0, y1, x = 0, z = 0) {
  hull() for (sx = [-1, 1], sz = [-1, 1]) translate([x + sx*(w/2 - r), y0, z + sz*(h/2 - r)]) rotate([-90, 0, 0]) cylinder(r = r, h = y1 - y0);
}

// rounded box: corner radius R in the XZ view, edge radius re on front/back faces
module puck(R, re, d) {
  rotate([-90, 0, 0]) rotate_extrude($fn = 64) hull() {
    square([0.01, d]);
    translate([R - re, re]) circle(r = re, $fn = 24);
    translate([R - re, d - re]) circle(r = re, $fn = 24);
  }
}
module rbox(w, h, d, R, re, x0, y0, z0) {
  hull() for (x = [x0 + R, x0 + w - R], z = [z0 + R, z0 + h - R]) translate([x, y0, z]) puck(R, re, d);
}
module body_solid() { rbox(bw, bh, bd, bR, bre, -bw/2, 0, 0); }
module body_cavity() { rbox(bw - 2*wall, bh - 2*wall, bd - 2*wall, bR - wall, max(0.6, bre - wall), -bw/2 + wall, wall, wall); }

// ================= layout =================
half_posts = [for (sx = [-1, 1], z = [10, bh - 10]) [sx*22, z]];
post_len = 9;
boss_l = [-26, zs];            // clamp bosses (X, Z)
boss_r = [26, zs + 12];
blk_top = [bh - wall - 8.6, bh - wall];   // top plunger guide block Z range
blk_bot = [wall, 25];                     // bottom plunger guide block Z range

// ================= FRONT HALF =================
module front_features() {
  // bezel locating frame
  difference() {
    rrect_xz(bez_w + bez_clear + 2.4, bez_h + bez_clear + 2.4, bez_r + 1.2, wall - eps, wall + bez_t + 0.8, 0, zs);
    rrect_xz(bez_w + bez_clear, bez_h + bez_clear, bez_r, wall - 1, wall + 3, 0, zs);
  }
  // clamp bosses, tied to the side wall
  hull() { ycyl(boss_d, wall - eps, clamp_face_l, boss_l[0], boss_l[1]); translate([-bw/2, wall - eps, boss_l[1] - boss_d/2]) cube([1, clamp_face_l - wall, boss_d]); }
  hull() { ycyl(boss_d, wall - eps, clamp_face_r, boss_r[0], boss_r[1]); translate([bw/2 - 1, wall - eps, boss_r[1] - boss_d/2]) cube([1, clamp_face_r - wall, boss_d]); }
  // half-joining posts (webbed to the side wall, 45° underneath for face-down printing)
  for (p = half_posts) hull() {
    ycyl(boss_d, split_y - post_len, split_y, p[0], p[1]);
    translate([p[0] + (p[0] > 0 ? 0 : -8), split_y - post_len - 8, p[1] - boss_d/2]) cube([8, post_len + 8, boss_d]);
  }
  // plunger guide blocks (grow from the front wall)
  translate([btn_x - 3, wall - eps, blk_top[0]]) cube([6, btn_y + 3 - wall, blk_top[1] - blk_top[0] + eps]);
  translate([btn_x - 3, wall - eps, blk_bot[0] - eps]) cube([6, btn_y + 3 - wall, blk_bot[1] - blk_bot[0]]);
  // buzzer holder
  ycyl(bz_d + 4, wall - eps, wall + bz_h + 1, 0, grille_z);
  // foot screw pads on the floor
  for (s = [-1, 1]) zcyl(9, wall - eps, wall + 1.6, s*foot_x, foot_y);
  // touch-sensor rails under the top
  tz = bh - wall;
  for (s = [-1, 1]) {
    rx = tp_x + s*(tp_w/2 + tp_clear);
    translate([s > 0 ? rx : rx - 1.2, tp_y0, tz - (tp_t - tp_skin) - 1.5]) cube([1.2, tp_len + tp_clear + 0.5, (tp_t - tp_skin) + 1.5 + 1]);
    translate([s > 0 ? rx - 0.8 : rx, tp_y0, tz - (tp_t - tp_skin) - 1.5]) cube([0.8, tp_len + tp_clear + 0.5, 1.2]);
  }
  translate([tp_x - tp_w/2 - tp_clear, tp_y0 - 1.2, tz - 2]) cube([tp_w + 2*tp_clear, 1.2, 3]);
}

module front_cuts() {
  // screen opening + bezel seat
  rrect_xz(scr_w, scr_h, scr_r, -1, wall + 0.01, 0, zs);
  hull() { rrect_xz(scr_w + 2, scr_h + 2, scr_r + 1, -1, -0.99, 0, zs); rrect_xz(scr_w, scr_h, scr_r, 0.8, 0.81, 0, zs); }
  rrect_xz(bez_w + bez_clear, bez_h + bez_clear, bez_r, wall, wall + bez_t + 0.01, 0, zs);
  // panel groove under the screen
  translate([-bw/2 + 6, -1, 27.4]) cube([bw - 12, 1.8, 1.2]);
  // button-cap holes and speaker slots
  for (s = [-1, 1]) ycyl(btn_cap_d + 0.3, -1, wall + 0.5, s*btn_cap_x, btn_cap_z);
  for (dz = [-4, 0, 4]) hull() for (sx = [-1, 1]) ycyl(1.8, -1, wall + 0.5, sx*6, grille_z + dz);
  ycyl(bz_d + 0.3, wall - 0.01, wall + bz_h + 1.5, 0, grille_z);
  translate([-2, wall + 2, grille_z - bz_d/2 - 3]) cube([4, bz_h + 1, 4]);
  // USB-C opening (right side)
  hull() for (sz = [-1, 1]) xcyl(8.2, 22, bw/2 + 1, usb_y, zs + sz*(13.2 - 8.2)/2);
  // plunger holes (top and bottom, through the guide blocks)
  zcyl(3.1, -1, blk_bot[1] + 0.1, btn_x, btn_y);
  zcyl(3.1, blk_top[0] - 0.1, bh + 1, btn_x, btn_y);
  // insert holes
  ycyl(insert_hole, clamp_face_l - insert_depth, clamp_face_l + 1, boss_l[0], boss_l[1]);
  ycyl(insert_hole, clamp_face_r - insert_depth, clamp_face_r + 1, boss_r[0], boss_r[1]);
  for (p = half_posts) ycyl(insert_hole, split_y - insert_depth, split_y + 1, p[0], p[1]);
  // foot screws + anti-rotation pin holes
  for (s = [-1, 1]) { zcyl(screw_clear, -1, wall + 2, s*foot_x, foot_y); zcyl(3.3, -1, wall - 0.6, s*foot_x, foot_y - 3.2); }
  // touch pocket (1.2 mm skin) and the touch mark on top
  translate([tp_x - tp_w/2 - tp_clear, tp_y0, bh - wall - 0.1]) cube([tp_w + 2*tp_clear, tp_len + tp_clear + 0.5, wall - tp_skin + 0.1]);
  translate([tp_x, tp_y0 + tp_len/2, bh - 0.4]) difference() { cylinder(d = 12, h = 1); translate([0, 0, -1]) cylinder(d = 10.2, h = 3); }
}

module front() {
  difference() {
    intersection() {
      union() {
        difference() { body_solid(); body_cavity(); }
        intersection() { body_solid(); front_features(); }
      }
      translate([-bw, -1, -1]) cube([2*bw, split_y + 1, bh + 2]);
    }
    front_cuts();
  }
}

// ================= BACK HALF =================
module back() {
  lip = 2.5; lip_t = 1.6; fit = 0.25;
  difference() {
    union() {
      intersection() {
        union() {
          difference() { body_solid(); body_cavity(); }
          for (p = half_posts) ycyl(boss_d, split_y, bd, p[0], p[1]);
        }
        body_solid();
        translate([-bw, split_y, -1]) cube([2*bw, bd, bh + 2]);
      }
      // locating lip into the front half
      intersection() {
        difference() {
          rbox(bw - 2*wall - 2*fit, bh - 2*wall - 2*fit, bd, bR - wall - fit, 0.6, -bw/2 + wall + fit, -5, wall + fit);
          rbox(bw - 2*wall - 2*fit - 2*lip_t, bh - 2*wall - 2*fit - 2*lip_t, bd + 10, bR - wall - fit - lip_t, 0.6, -bw/2 + wall + fit + lip_t, -10, wall + fit + lip_t);
        }
        translate([-bw, split_y - lip, -1]) cube([2*bw, lip + eps, bh + 2]);
      }
    }
    for (p = half_posts) {
      ycyl(boss_d + 0.8, split_y - lip - 1, split_y + eps, p[0], p[1]);
      ycyl(screw_clear, split_y - 1, bd + 1, p[0], p[1]);
      ycyl(6.4, split_y + 4, bd + 1, p[0], p[1]);      // counterbore -> M3 x 8
    }
    zcyl(3.3, bh - 2, bh + 1, 0, ant_y);               // antenna socket
    // back vents
    for (dz = [-6, 0, 6]) hull() for (sx = [-1, 1]) ycyl(2.2, bd - wall - 1, bd + 1, sx*10, zs + dz);
  }
}

// ================= SCREEN BEZEL (print in black, face down) =================
module bezel() {
  difference() {
    union() {
      translate([0, 0, 0]) linear_extrude(bez_t) offset(r = bez_r) offset(delta = -bez_r) square([bez_w, bez_h], center = true);
      // corner guides that locate the display module
      for (sx = [-1, 1], sy = [-1, 1]) translate([sx*(mod_w/2 + 0.25), sy*(mod_h/2 + 0.25), bez_t - eps])
        linear_extrude(2) polygon([[0, 0], [sx*1.2, 0], [sx*1.2, sy*1.2], [-sx*5, sy*1.2], [-sx*5, 0]]);
      for (sx = [-1, 1], sy = [-1, 1]) translate([sx*(mod_w/2 + 0.25), sy*(mod_h/2 + 0.25), bez_t - eps])
        linear_extrude(2) polygon([[0, 0], [sx*1.2, 0], [sx*1.2, -sy*5], [0, -sy*5]]);
    }
    translate([win_off_x, win_off_z, -1]) linear_extrude(bez_t + 2) offset(r = win_r) offset(delta = -win_r) square([win_w, win_h], center = true);
    translate([win_off_x, win_off_z, -eps]) linear_extrude(0.6, scale = [win_w/(win_w + 1.2), win_h/(win_h + 1.2)]) offset(r = win_r) offset(delta = -win_r) square([win_w + 1.2, win_h + 1.2], center = true);
  }
}
// bezel in the assembled position (its front face at Y = wall)
module bezel_placed() { translate([0, wall, zs]) rotate([90, 0, 0]) mirror([0, 0, 1]) bezel(); }

// ================= BOARD CLAMPS (board frame: Z relative to zs) =================
clamp_t = 3;
module clamp_left() {
  difference() {
    translate([0, clamp_face_l, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t)
      hull() { translate([boss_l[0], 0]) circle(d = boss_d); translate([-18.0, -7.8]) square([3.0, 15.6]); }
    ycyl(screw_clear, 0, 40, boss_l[0], 0);
  }
}
module clamp_right() {
  rz = boss_r[1] - zs;
  difference() {
    translate([0, clamp_face_r, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t)
      union() {
        translate([14, -3]) square([5.5, 13]);
        hull() { translate([boss_r[0], rz]) circle(d = boss_d); translate([14, 7.2]) square([5.5, 2.8]); }
      }
    ycyl(screw_clear, 0, 40, boss_r[0], rz);
  }
}

// ================= PLUNGERS =================
// top: head outside, shaft through top wall + guide block, flange below the block, tip on the button
module plunger_top() {
  shaft = 1.0 + (bh - blk_top[0]);
  tip = (blk_top[0] - 0.8) - (zs + btn_reach + 0.3);
  cylinder(d = 2.6, h = shaft);
  translate([0, 0, shaft]) cylinder(d = 4.6, h = 0.8);
  translate([0, 0, shaft + 0.8]) cylinder(d = 2.0, h = tip);
}
module plunger_bottom() {
  shaft = 1.0 + blk_bot[1];
  tip = (zs - btn_reach - 0.3) - (blk_bot[1] + 0.8);
  cylinder(d = 2.6, h = shaft);
  translate([0, 0, shaft]) cylinder(d = 4.6, h = 0.8);
  translate([0, 0, shaft + 0.8]) cylinder(d = 2.0, h = tip);
}

// ================= BUTTON CAPS (decorative, glue in) =================
module button_cap(sym = "x") {
  cylinder(d = btn_cap_d, h = wall);                                  // stem in the wall
  translate([0, 0, wall]) cylinder(d1 = btn_cap_d + 3, d2 = btn_cap_d + 1.4, h = 2.2);
  translate([0, 0, wall + 2.2 - eps]) {
    if (sym == "x") for (a = [45, -45]) rotate(a) translate([-4.5, -1.1, 0]) cube([9, 2.2, 0.6]);
    else difference() { cylinder(d = 8.5, h = 0.6); translate([0, 0, -1]) cylinder(d = 5, h = 3); }
  }
}

// ================= FOOT (boot) =================
module foot() {
  difference() {
    union() {
      zcyl(leg_d, -leg_h - 4, 0);
      intersection() {
        hull() {
          translate([0, -4, sole_z + 5]) scale([1, 1, 0.75]) sphere(r = 8);
          translate([0, 4, sole_z + 5]) scale([1, 1, 0.75]) sphere(r = 7);
        }
        translate([-20, -20, sole_z]) cube([40, 40, 20]);
      }
      // anti-rotation pin
      zcyl(3.0, -eps, wall - 0.8, 0, -3.2);
    }
    zcyl(insert_hole, -insert_depth, 1, 0, 0);
  }
}

// ================= ANTENNA =================
module antenna() {
  cylinder(d = 3.0, h = 2.2);
  translate([0, 0, 2.2]) cylinder(d = 5, h = 1.2);
  translate([0, 0, 3.4]) cylinder(d = 2.6, h = 5);
  translate([0, 0, 3.4 + 5 + 2.2]) sphere(d = 5.5);
}

// ================= reference parts =================
module ref_board() {
  color("DimGray") translate([0, 0, zs]) multmatrix([[1, 0, 0, 0], [0, 0, -1, glass_y + 5.6], [0, 1, 0, 0]]) import("ref_board.stl");
}
module ref_touch() { color("Red") translate([tp_x - tp_w/2, tp_y0 + 0.2, bh - tp_skin - tp_t]) cube([tp_w, tp_len, tp_t]); }

if (part == "front") front();
else if (part == "back") back();
else if (part == "bezel") bezel();
else if (part == "clamp_left") clamp_left();
else if (part == "clamp_right") clamp_right();
else if (part == "plunger_top") plunger_top();
else if (part == "plunger_bottom") plunger_bottom();
else if (part == "button_x") button_cap("x");
else if (part == "button_o") button_cap("o");
else if (part == "foot") foot();
else if (part == "antenna") antenna();
else if (part == "assembly") {
  color("Gainsboro") front();
  color("Silver") back();
  color("#222") bezel_placed();
  color("Orange") translate([0, 0, zs]) { clamp_left(); clamp_right(); }
  ref_board(); ref_touch();
  color("Black") ycyl(bz_d, wall, wall + bz_h, 0, grille_z);
  color("RoyalBlue") {
    translate([-btn_cap_x, wall, btn_cap_z]) rotate([90, 0, 0]) button_cap("x");
    translate([btn_cap_x, wall, btn_cap_z]) rotate([90, 0, 0]) button_cap("o");
    for (s = [-1, 1]) translate([s*foot_x, foot_y, 0]) foot();
    translate([0, ant_y, bh - 2.2]) antenna();
  }
}
else if (part == "board_fit") {
  intersection() {
    union() { front(); back(); bezel_placed(); translate([0, 0, zs]) { clamp_left(); clamp_right(); } }
    ref_board();
  }
}
