// Robot V3 — rounded-cube desk companion (front + back halves)
// Waveshare ESP32-C6-LCD-1.47(-M): screen behind a two-tone frame, powered through the board's own USB-C
// (side port with a guide channel). TTP223 inside a raised touch cap on top. HC-12085 buzzer behind
// the front grille. USB power only.
// Fasteners: M3 x L5 x OD4 heat-set inserts (6) + M3 x 8 screws (6)
//
// Frame: X = width (USB-C on +X), Y = depth (face at Y=0), Z = up (bottom Z=0)
// Export: openscad -D 'part="front"' -o front.stl robot_v3.scad
// parts: front | back | bezel | touch_cap | clamp_left | clamp_right | plunger_top | plunger_bottom
//        button_x | button_o | assembly | board_fit

part = "assembly";

/* ---------- inserts ---------- */
insert_od    = 4.0;
insert_len   = 5.0;
insert_hole  = insert_od - 0.3;
insert_depth = insert_len + 1.0;
screw_clear  = 3.4;
boss_d       = insert_od + 4.4;

/* ---------- body: rounded cube = hull of 8 spheres ---------- */
bw = 72; bd = 66; bh = 72;
bR = 10;
wall = 2.4;
split_y = 52;                       // front half | back half

/* ---------- screen ---------- */
zs = 44;                            // board / screen centre height
scr_w = 50; scr_h = 34; scr_r = 8;  // opening in the front (blue frame shows here)
frame_w = 3;                        // visible frame width
bez_w = 56; bez_h = 40; bez_r = 10; bez_t = 1.2;
fit = 0.3;
glass_y = wall + bez_t;             // 3.6
win_w = 33.4; win_h = 18.0; win_r = 1.5; win_off_x = 0; win_off_z = 0;
mod_w = 36.36; mod_h = 20.32;

function bz(z) = glass_y + 5.6 - z;
usb_y = (bz(-0.05) + bz(-3.21)) / 2;
btn_x = 11.36; btn_y = (bz(-0.41) + bz(-1.33)) / 2; btn_reach = 11.28;
clamp_face_r = bz(-3.21);
clamp_face_l = bz(-2.80);

/* ---------- USB-C channel ---------- */
usb_in_z = 13.4; usb_in_y = 8.6;    // fits a 12.3 x 6.5 mm plug overmould
usb_x0 = 26;                        // channel starts here (board USB end is at X 19.8)

/* ---------- lower panel ---------- */
cap_x = 20; cap_z = 14; cap_d = 14;
grille_z = 14;
bz_d = 12.0; bz_h = 8.5;

/* ---------- touch cap ---------- */
tc_y = 33; tc_d = 36; tc_hole = 30; tc_proud = 3;
tp_len = 14; tp_w = 11; tp_t = 1.8; tp_skin = 1.2; tp_clear = 0.35;

$fn = 56;
eps = 0.01;

// ================= helpers =================
module ycyl(d, y0, y1, x = 0, z = 0) { translate([x, y0, z]) rotate([-90, 0, 0]) cylinder(d = d, h = y1 - y0); }
module xcyl(d, x0, x1, y = 0, z = 0) { translate([x0, y, z]) rotate([0, 90, 0]) cylinder(d = d, h = x1 - x0); }
module zcyl(d, z0, z1, x = 0, y = 0) { translate([x, y, z0]) cylinder(d = d, h = z1 - z0); }
module rrect_xz(w, h, r, y0, y1, x = 0, z = 0) {
  hull() for (sx = [-1, 1], sz = [-1, 1]) translate([x + sx*(w/2 - r), y0, z + sz*(h/2 - r)]) rotate([-90, 0, 0]) cylinder(r = r, h = y1 - y0);
}
module rrect2(w, h, r) { offset(r = r) offset(delta = -r) square([w, h], center = true); }

module body_solid(g = 0) {
  hull() for (x = [-bw/2 + bR, bw/2 - bR], y = [bR, bd - bR], z = [bR, bh - bR]) translate([x, y, z]) sphere(r = bR + g, $fn = 48);
}

// ================= layout =================
half_posts = [for (sx = [-1, 1], z = [15, 57]) [sx*22, z]];
post_len = 9;
boss_l = [-30, zs];
boss_r = [30, zs + 15];
blk_top = [bh - wall - 8.6, bh - wall];
blk_bot = [wall, 25];
feet_pos = [[-22, 14], [22, 14], [-22, 46], [22, 46]];

// ================= FRONT HALF =================
module front_features() {
  // bezel seat frame
  difference() {
    rrect_xz(bez_w + fit + 2.4, bez_h + fit + 2.4, bez_r + 1.2, wall - eps, wall + bez_t + 0.8, 0, zs);
    rrect_xz(bez_w + fit, bez_h + fit, bez_r, wall - 1, wall + 3, 0, zs);
  }
  // clamp bosses tied to the side walls
  hull() { ycyl(boss_d, wall - eps, clamp_face_l, boss_l[0], boss_l[1]); translate([-bw/2, wall - eps, boss_l[1] - boss_d/2]) cube([1, clamp_face_l - wall, boss_d]); }
  hull() { ycyl(boss_d, wall - eps, clamp_face_r, boss_r[0], boss_r[1]); translate([bw/2 - 1, wall - eps, boss_r[1] - boss_d/2]) cube([1, clamp_face_r - wall, boss_d]); }
  // half-joining posts, webbed to the side walls, 45° underneath (face-down printing)
  for (p = half_posts) hull() {
    ycyl(boss_d, split_y - post_len, split_y, p[0], p[1]);
    translate([p[0] + (p[0] > 0 ? 0 : -14), split_y - post_len - 10, p[1] - boss_d/2]) cube([14, post_len + 10, boss_d]);
  }
  // plunger guide blocks
  translate([btn_x - 3, wall - eps, blk_top[0]]) cube([6, btn_y + 3 - wall, blk_top[1] - blk_top[0] + eps]);
  translate([btn_x - 3, wall - eps, blk_bot[0] - eps]) cube([6, btn_y + 3 - wall, blk_bot[1] - blk_bot[0]]);
  // buzzer holder
  ycyl(bz_d + 4, wall - eps, wall + bz_h + 1, 0, grille_z);
  // USB-C guide channel walls
  translate([usb_x0, usb_y - usb_in_y/2 - 1.2, zs - usb_in_z/2 - 1.2]) cube([bw/2 - usb_x0, usb_in_y + 2.4, usb_in_z + 2.4]);
}

module front_cuts() {
  // screen opening (the bezel frame fills it flush)
  rrect_xz(scr_w, scr_h, scr_r, -1, wall + 0.01, 0, zs);
  rrect_xz(bez_w + fit, bez_h + fit, bez_r, wall, wall + bez_t + 0.01, 0, zs);
  // lower panel: button-cap holes, grille slots, buzzer bore
  for (s = [-1, 1]) ycyl(cap_d + 0.3, -1, wall + 0.5, s*cap_x, cap_z);
  for (dz = [-4, 0, 4]) hull() for (sx = [-1, 1]) ycyl(2.0, -1, wall + 0.5, sx*7, grille_z + dz);
  ycyl(bz_d + 0.3, wall - 0.01, wall + bz_h + 1.5, 0, grille_z);
  translate([-2, wall + 2, grille_z - bz_d/2 - 3]) cube([4, bz_h + 1, 4]);
  // USB-C channel + chamfered mouth
  translate([usb_x0 - 1, usb_y - usb_in_y/2, zs - usb_in_z/2]) cube([bw/2 - usb_x0 + 3, usb_in_y, usb_in_z]);
  hull() {
    translate([bw/2 - 1.2, usb_y - usb_in_y/2, zs - usb_in_z/2]) cube([0.01, usb_in_y, usb_in_z]);
    translate([bw/2 + 0.5, usb_y - usb_in_y/2 - 1.6, zs - usb_in_z/2 - 1.6]) cube([0.01, usb_in_y + 3.2, usb_in_z + 3.2]);
  }
  // side accent grooves (both sides)
  for (s = [-1, 1], dz = [0, 6, 12]) hull() for (y = [30, 46]) xcyl(3, s > 0 ? bw/2 - 0.8 : -bw/2 - 1, s > 0 ? bw/2 + 1 : -bw/2 + 0.8, y, 46 + dz);
  // plunger holes
  zcyl(3.1, -1, blk_bot[1] + 0.1, btn_x, btn_y);
  zcyl(3.1, blk_top[0] - 0.1, bh + 1, btn_x, btn_y);
  // insert holes
  ycyl(insert_hole, clamp_face_l - insert_depth, clamp_face_l + 1, boss_l[0], boss_l[1]);
  ycyl(insert_hole, clamp_face_r - insert_depth, clamp_face_r + 1, boss_r[0], boss_r[1]);
  for (p = half_posts) ycyl(insert_hole, split_y - insert_depth, split_y + 1, p[0], p[1]);
  // touch cap hole
  zcyl(tc_hole, bh - wall - 1, bh + 1, 0, tc_y);
  // rubber-foot recesses
  for (p = feet_pos) zcyl(8.5, -1, 1, p[0], p[1]);
}

module front() {
  difference() {
    intersection() {
      union() {
        difference() { body_solid(); body_solid(-wall); }
        intersection() { body_solid(); front_features(); }
      }
      translate([-bw, -1, -1]) cube([2*bw, split_y + 1, bh + 2]);
    }
    front_cuts();
  }
}

// ================= BACK HALF =================
module back() {
  lip = 2.5; lip_t = 1.6; lfit = 0.25;
  difference() {
    union() {
      intersection() {
        union() {
          difference() { body_solid(); body_solid(-wall); }
          for (p = half_posts) ycyl(boss_d, split_y, bd, p[0], p[1]);
        }
        body_solid();
        translate([-bw, split_y, -1]) cube([2*bw, bd, bh + 2]);
      }
      intersection() {
        difference() { body_solid(-wall - lfit); body_solid(-wall - lfit - lip_t); }
        translate([-bw, split_y - lip, -1]) cube([2*bw, lip + eps, bh + 2]);
      }
    }
    for (p = half_posts) {
      ycyl(boss_d + 0.8, split_y - lip - 1, split_y + eps, p[0], p[1]);
      ycyl(screw_clear, split_y - 1, bd + 1, p[0], p[1]);
      ycyl(6.4, split_y + 4, bd + 1, p[0], p[1]);
    }
    for (dz = [-6, 0, 6]) hull() for (sx = [-1, 1]) ycyl(2.4, bd - wall - 1, bd + 1, sx*12, 36 + dz);
  }
}

// ================= SCREEN FRAME / BEZEL =================
// Printed face down. Layers 0 - 2.4 mm are the visible frame ring: change filament at 2.4 mm
// (blue ring -> black panel) for the two-tone look.
module bezel() {
  difference() {
    union() {
      // frame ring that fills the front opening flush with the face
      translate([0, 0, 0]) linear_extrude(wall) difference() { rrect2(scr_w - 2*fit, scr_h - 2*fit, scr_r - fit); rrect2(scr_w - 2*frame_w, scr_h - 2*frame_w, max(1, scr_r - frame_w)); }
      // plate behind the front wall
      translate([0, 0, wall]) linear_extrude(bez_t) rrect2(bez_w, bez_h, bez_r);
      // corner guides for the display module
      for (sx = [-1, 1], sy = [-1, 1]) translate([sx*(mod_w/2 + 0.25), sy*(mod_h/2 + 0.25), wall + bez_t - eps]) {
        linear_extrude(2) polygon([[0, 0], [sx*1.2, 0], [sx*1.2, sy*1.2], [-sx*5, sy*1.2], [-sx*5, 0]]);
        linear_extrude(2) polygon([[0, 0], [sx*1.2, 0], [sx*1.2, -sy*5], [0, -sy*5]]);
      }
    }
    translate([win_off_x, win_off_z, -1]) linear_extrude(wall + bez_t + 2) rrect2(win_w, win_h, win_r);
  }
}
module bezel_placed() { translate([0, 0, zs]) rotate([90, 0, 0]) mirror([0, 0, 1]) bezel(); }

// ================= TOUCH CAP (TTP223 inside) =================
// Printed top face down. The TTP223 sits in the pocket underneath, pad up, with 1.2 mm of plastic above it.
module touch_cap() {
  depth = wall + tc_proud;               // total height
  difference() {
    union() {
      translate([0, 0, wall]) hull() { cylinder(d = tc_d, h = tc_proud - 0.8); cylinder(d = tc_d - 1.6, h = tc_proud); }
      cylinder(d = tc_hole - 0.3, h = wall + eps);
    }
    // TTP223 pocket from below (leaves tp_skin)
    translate([-(tp_w + 2*tp_clear)/2, -(tp_len + 2*tp_clear)/2, -1]) cube([tp_w + 2*tp_clear, tp_len + 2*tp_clear, depth - tp_skin + 1]);
    // ring groove + touch dot on top
    translate([0, 0, depth - 0.5]) difference() { cylinder(d = tc_d - 5, h = 1); cylinder(d = tc_d - 7, h = 1); }
    translate([0, 0, depth - 0.5]) for (r = [5, 8.5]) difference() {
      cylinder(r = r + 0.6, h = 1); cylinder(r = r - 0.6, h = 1);
      translate([-20, -20, -1]) cube([40, 20, 3]);           // arcs: upper half only
    }
    translate([0, 0, depth - 0.5]) cylinder(d = 3, h = 1);
  }
}

// ================= BOARD CLAMPS (board frame: Z relative to zs) =================
clamp_t = 3;
module clamp_left() {
  difference() {
    translate([0, clamp_face_l, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t)
      hull() { translate([boss_l[0], 0]) circle(d = boss_d - 1.6); translate([-18.0, -7.8]) square([3.0, 15.6]); }
    ycyl(screw_clear, 0, 40, boss_l[0], 0);
  }
}
module clamp_right() {
  rz = boss_r[1] - zs;
  difference() {
    translate([0, clamp_face_r, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t)
      union() {
        translate([14, -3]) square([5.5, 13]);
        hull() { translate([boss_r[0], rz]) circle(d = boss_d - 1.6); translate([14, 7.2]) square([5.5, 2.8]); }
      }
    ycyl(screw_clear, 0, 40, boss_r[0], rz);
  }
}

// ================= PLUNGERS =================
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

// ================= BUTTON CAPS (decorative) =================
module button_cap(sym = "x") {
  cylinder(d = cap_d, h = wall);
  translate([0, 0, wall]) cylinder(d1 = cap_d + 3, d2 = cap_d + 1.4, h = 2.4);
  translate([0, 0, wall + 2.4 - eps]) {
    if (sym == "x") for (a = [45, -45]) rotate(a) translate([-4.6, -1.2, 0]) cube([9.2, 2.4, 0.8]);
    else difference() { cylinder(d = 9, h = 0.8); translate([0, 0, -1]) cylinder(d = 5.2, h = 3); }
  }
}

// ================= reference =================
module ref_board() {
  color("DimGray") translate([0, 0, zs]) multmatrix([[1, 0, 0, 0], [0, 0, -1, glass_y + 5.6], [0, 1, 0, 0]]) import("ref_board.stl");
}

if (part == "front") front();
else if (part == "back") back();
else if (part == "bezel") bezel();
else if (part == "touch_cap") touch_cap();
else if (part == "clamp_left") clamp_left();
else if (part == "clamp_right") clamp_right();
else if (part == "plunger_top") plunger_top();
else if (part == "plunger_bottom") plunger_bottom();
else if (part == "button_x") button_cap("x");
else if (part == "button_o") button_cap("o");
else if (part == "assembly") {
  color("#EFE6D6") front();
  color("#E6DCCB") back();
  color("#1E3FD8") bezel_placed();
  color("#111") translate([0, glass_y - 0.05, zs]) rotate([-90, 0, 0]) linear_extrude(0.05) rrect2(scr_w - 2*frame_w - 0.2, scr_h - 2*frame_w - 0.2, 4);
  color("#1E3FD8") translate([0, tc_y, bh - wall]) touch_cap();
  color("Red") translate([-tp_w/2, tc_y - tp_len/2, bh + tc_proud - tp_skin - tp_t]) cube([tp_w, tp_len, tp_t]);
  color("Orange") translate([0, 0, zs]) { clamp_left(); clamp_right(); }
  ref_board();
  color("Black") ycyl(bz_d, wall, wall + bz_h, 0, grille_z);
  color("#1E3FD8") {
    translate([-cap_x, wall, cap_z]) rotate([90, 0, 0]) button_cap("x");
    translate([cap_x, wall, cap_z]) rotate([90, 0, 0]) button_cap("o");
  }
}
else if (part == "board_fit") {
  intersection() {
    union() { front(); back(); bezel_placed(); translate([0, tc_y, bh - wall]) touch_cap(); translate([0, 0, zs]) { clamp_left(); clamp_right(); } }
    ref_board();
  }
}
