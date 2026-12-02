// Desk Mate Robot — rounded head + body, 3D printable
// Head:  Waveshare ESP32-C6-LCD-1.47(-M) behind an oval visor, TTP223 touch under the top of the head
// Body:  HC-12085 buzzer in the belly, side wheels, removable base
// Fasteners: M3 x L5 x OD4 heat-set inserts (10) + M3 screws
//
// Head frame:  X = width (USB-C on +X)   Y = depth (face at Y=0)   Z = up (head centre Z=0)
// Body frame:  X = width   Y = depth (front is -Y)   Z = up (desk at Z=0)
//
// Export a part:  openscad -D 'part="head"' -o head.stl desk_mate_robot.scad
// parts: head | head_back | body | base | wheel | plunger | assembly | board_fit

part = "assembly";

/* ---------- heat-set insert ---------- */
insert_od    = 4.0;
insert_len   = 5.0;
insert_hole  = insert_od - 0.3;
insert_depth = insert_len + 1.0;
screw_clear  = 3.4;
boss_d       = insert_od + 4.4;

/* ---------- head shape: rounded box = hull of 8 spheres ---------- */
hw = 66; hd = 46; hh = 40;        // outer size
hr = 12;                          // corner radius
wall = 2.4;
hcx = hw/2 - hr;                  // sphere centre X  (21)
hcy0 = hr; hcy1 = hd - hr;        // sphere centre Y  (12, 34)
hcz = hh/2 - hr;                  // sphere centre Z  (8)
split_y = 36;                     // head front shell / back cap split

/* ---------- board (from reference STL) ---------- */
mod_w = 36.36; mod_h = 20.32;
pocket_clear = 0.45;
pocket_d = 1.0;
glass_y = wall - pocket_d;        // 1.4
function bz(z) = glass_y + 5.6 - z;           // board z -> head Y
usb_y = (bz(-0.05) + bz(-3.21)) / 2;
btn_x = 11.36;  btn_y = (bz(-0.41) + bz(-1.33)) / 2;  btn_reach = 11.28;
clamp_face_r = bz(-3.21);
clamp_face_l = bz(-2.80);
win_w = 33.4; win_h = 18.0; win_r = 1.5; win_off_x = 0; win_off_z = 0;

/* ---------- visor ---------- */
visor_w = 54; visor_h = 32;       // stadium outline on the face
visor_ring = 2.6;                 // raised ring width
visor_proud = 1.0;                // ring height
visor_recess = 0.6;               // panel inside the ring is sunk this much

/* ---------- ears ---------- */
ear_d = 26; ear_t = 2.5; ear_y = 14;

/* ---------- touch sensor TTP223 ---------- */
tp_len = 14; tp_w = 11; tp_t = 1.8;
tp_x = 0; tp_y0 = 16;
tp_skin = 1.2;
tp_clear = 0.35;

/* ---------- body: squashed ellipsoid ---------- */
bxr = 36; byr = 29; bzr = 20; bzc = 14;   // semi-axes and centre height
b_top = 30;                               // flat top (neck pad)
b_wall = 2.2;
neck_h = 3;                               // spacer ring between body and head
neck_d = 30;
head_z = b_top + neck_h + hh/2;           // head centre height on the body
head_dy = -hd/2;                          // head Y offset on the body (head centred over body)
neck_y = hd/2;                            // head Y of the neck centre (= body Y 0)
neck_screw = [[-14, neck_y], [14, neck_y]];  // head frame (X, Y) of the head<->body screws
wire_hole = 12;

/* ---------- buzzer ---------- */
bz_d = 12.0; bz_h = 8.5; bz_zc = 14;

/* ---------- base / wheels ---------- */
base_t = 2.4;
base_posts = [[-20, -7], [20, -7], [0, 17]];
wheel_d = 30; wheel_w = 9; wheel_y = 6;
wheel_zc = wheel_d/2 - base_t;            // bottom of the wheel = bottom of the base

$fn = 56;
eps = 0.01;

// ================= helpers =================
module ycyl(d, y0, y1, x = 0, z = 0) { translate([x, y0, z]) rotate([-90, 0, 0]) cylinder(d = d, h = y1 - y0); }
module xcyl(d, x0, x1, y = 0, z = 0) { translate([x0, y, z]) rotate([0, 90, 0]) cylinder(d = d, h = x1 - x0); }
module zcyl(d, z0, z1, x = 0, y = 0) { translate([x, y, z0]) cylinder(d = d, h = z1 - z0); }
module stadium_xz(w, h, y0, y1) {      // horizontal pill shape in XZ, extruded along Y
  hull() for (s = [-1, 1]) translate([s*(w/2 - h/2), y0, 0]) rotate([-90, 0, 0]) cylinder(d = h, h = y1 - y0);
}

// rounded head solid, grown or shrunk by g
module head_solid(g = 0) {
  hull() for (sx = [-1, 1], y = [hcy0, hcy1], sz = [-1, 1])
    translate([sx*hcx, y, sz*hcz]) sphere(r = hr + g);
}
// inner surface Z of the head at (x, y) — used for the plunger length
function head_inner_z(x, y) =
  let(dx = max(0, abs(x) - hcx), dy = max(0, hcy0 - y, y - hcy1), rr = hr - wall)
  hcz + sqrt(max(0, rr*rr - dx*dx - dy*dy));
function head_outer_z(x, y) =
  let(dx = max(0, abs(x) - hcx), dy = max(0, hcy0 - y, y - hcy1))
  hcz + sqrt(max(0, hr*hr - dx*dx - dy*dy));

module body_solid(g = 0) {
  translate([0, 0, bzc]) scale([bxr + g, byr + g, bzr + g]) sphere(r = 1, $fn = 120);
}

// ================= HEAD =================
head_posts = [for (sx = [-1, 1], sz = [-1, 1]) [sx*22, sz*7]];
post_len = 9;
boss_l = [-24, 0];
boss_r = [23.5, 11];

module head_features() {
  // clamp bosses (front wall -> clamp plane)
  ycyl(boss_d, wall - 3, clamp_face_l, boss_l[0], boss_l[1]);
  ycyl(boss_d, wall - 3, clamp_face_r, boss_r[0], boss_r[1]);
  translate([boss_r[0] - boss_d/2, wall - 3, boss_r[1]]) cube([boss_d, clamp_face_r - wall + 3, hh/2 - boss_r[1]]);
  // back-cap screw posts with a 45° chamfer underneath (prints face down without support)
  // posts sit beside the side walls; a web ties each one to the wall, chamfered 45° underneath
  for (p = head_posts) hull() {
    ycyl(boss_d, split_y - post_len, split_y, p[0], p[1]);
    translate([p[0] + (p[0] > 0 ? 0 : -11), split_y - post_len - 8, p[1] - boss_d/2]) cube([11, post_len + 8, boss_d]);
  }
  // head<->body bosses on the floor of the head
  for (p = neck_screw) zcyl(boss_d, -hh/2, -hh/2 + wall + 4.6, p[0], p[1]);
  // touch-sensor rails under the top wall
  tz = head_inner_z(tp_x, tp_y0 + 7);          // inner top surface at the sensor
  for (s = [-1, 1]) {
    rx = tp_x + s*(tp_w/2 + tp_clear);
    translate([s > 0 ? rx : rx - 1.2, tp_y0, tz - (tp_t - tp_skin) - 1.5]) cube([1.2, tp_len + tp_clear + 0.5, (tp_t - tp_skin) + 1.5 + 1]);
    translate([s > 0 ? rx - 0.8 : rx, tp_y0, tz - (tp_t - tp_skin) - 1.5]) cube([0.8, tp_len + tp_clear + 0.5, 1.2]);
  }
  translate([tp_x - tp_w/2 - tp_clear, tp_y0 - 1.2, tz - 2]) cube([tp_w + 2*tp_clear, 1.2, 3]);
}

module head_body() {
  // outer shell + visor ring + ears, features clipped to the outside
  difference() {
    union() {
      difference() { head_solid(); head_solid(-wall); }
      intersection() { head_solid(); head_features(); }
      // visor ring follows the curved face, visor_proud mm proud
      intersection() {
        difference() { head_solid(visor_proud); head_solid(-wall); }
        difference() { stadium_xz(visor_w, visor_h, -3, hcy0); stadium_xz(visor_w - 2*visor_ring, visor_h - 2*visor_ring, -4, hcy0 + 1); }
      }
      // ears
      for (s = [-1, 1]) intersection() {
        xcyl(ear_d, s > 0 ? hw/2 - 3 : -hw/2 - ear_t, s > 0 ? hw/2 + ear_t : -hw/2 + 3, ear_y, 0);
        translate([s > 0 ? 0 : -hw, -1, -hh]) cube([hw, hd + 2, 2*hh]);
      }
    }
    // sunk visor panel
    intersection() {
      stadium_xz(visor_w - 2*visor_ring, visor_h - 2*visor_ring, -4, hcy0 + 1);
      difference() { head_solid(1); head_solid(-visor_recess); }
    }
    // display window (outer chamfer) + module pocket
    hull() {
      translate([win_off_x - (win_w + 2)/2, -2, win_off_z - (win_h + 2)/2]) cube([win_w + 2, 0.01, win_h + 2]);
      translate([win_off_x - win_w/2, glass_y - 0.4, win_off_z - win_h/2]) cube([win_w, 0.01, win_h]);
    }
    translate([win_off_x - win_w/2, -1, win_off_z - win_h/2]) cube([win_w, wall + 2, win_h]);
    translate([-(mod_w + pocket_clear)/2, glass_y, -(mod_h + pocket_clear)/2]) cube([mod_w + pocket_clear, pocket_d + 2, mod_h + pocket_clear]);
    // USB-C opening through the right ear
    hull() for (sz = [-1, 1]) xcyl(8.2, hw/2 - 12, hw/2 + ear_t + 1, usb_y, sz*(13.2 - 8.2)/2);
    // button plunger holes (top and bottom)
    zcyl(3.1, -hh/2 - 1, hh/2 + 1, btn_x, btn_y);
    // insert holes
    ycyl(insert_hole, clamp_face_l - insert_depth, clamp_face_l + 1, boss_l[0], boss_l[1]);
    ycyl(insert_hole, clamp_face_r - insert_depth, clamp_face_r + 1, boss_r[0], boss_r[1]);
    for (p = head_posts) ycyl(insert_hole, split_y - insert_depth, split_y + 1, p[0], p[1]);
    for (p = neck_screw) zcyl(insert_hole, -hh/2 - 1, -hh/2 + insert_depth, p[0], p[1]);
    // wire hole to the body
    zcyl(wire_hole, -hh/2 - 1, -hh/2 + wall + 1, 0, neck_y);
    // touch pocket (leaves tp_skin under the finger) + touch mark on top
    tz = head_inner_z(tp_x, tp_y0 + 7);
    translate([tp_x - tp_w/2 - tp_clear, tp_y0, tz - 0.1]) cube([tp_w + 2*tp_clear, tp_len + tp_clear + 0.5, (hh/2 - tp_skin) - tz + 0.1]);
    translate([tp_x, tp_y0 + tp_len/2, hh/2 - 0.4]) difference() { cylinder(d = 12, h = 1); translate([0, 0, -1]) cylinder(d = 10.2, h = 3); }
  }
}

module head() { intersection() { head_body(); translate([-hw, -5, -hh]) cube([2*hw, split_y + 5, 2*hh]); } }

module head_back() {
  lip = 2.5; lip_t = 1.6; fit = 0.25;
  difference() {
    union() {
      intersection() {
        union() {
          difference() { head_solid(); head_solid(-wall); }
          // solid screw columns
          for (p = head_posts) ycyl(boss_d, split_y, hd, p[0], p[1]);
          // ear tails (the ears continue over the split line)
        }
        translate([-hw, split_y, -hh]) cube([2*hw, hd, 2*hh]);
        head_solid();
      }
      // locating lip that slides into the front shell
      intersection() {
        difference() { head_solid(-wall - fit); head_solid(-wall - fit - lip_t); }
        translate([-hw, split_y - lip, -hh]) cube([2*hw, lip + eps, 2*hh]);
      }
    }
    for (p = head_posts) {
      ycyl(boss_d + 0.8, split_y - lip - 1, split_y + eps, p[0], p[1]);   // lip clears the posts
      ycyl(screw_clear, split_y - 1, hd + 1, p[0], p[1]);
      ycyl(6.4, split_y + 4, hd + 1, p[0], p[1]);                         // counterbore: M3 x 8
    }
  }
}

// ================= BOARD CLAMPS =================
clamp_t = 3;
module clamp_left() {
  difference() {
    translate([0, clamp_face_l, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t)
      hull() { translate(boss_l) circle(d = boss_d); translate([-18.0, -7.8]) square([3.0, 15.6]); }
    ycyl(screw_clear, 0, 40, boss_l[0], boss_l[1]);
  }
}
module clamp_right() {
  difference() {
    translate([0, clamp_face_r, 0]) rotate([-90, 0, 0]) mirror([0, 1, 0]) linear_extrude(clamp_t)
      union() {
        translate([14, -3]) square([5.5, 13]);
        hull() { translate(boss_r) circle(d = boss_d); translate([14, 7.2]) square([5.5, 2.8]); }
      }
    ycyl(screw_clear, 0, 40, boss_r[0], boss_r[1]);
  }
}

// ================= PLUNGER (x2, same for top and bottom) =================
pl_wall = head_outer_z(btn_x, btn_y) - head_inner_z(btn_x, btn_y);
pl_gap  = head_inner_z(btn_x, btn_y) - btn_reach;
module plunger() {
  cylinder(d = 2.6, h = 1.0 + pl_wall);
  translate([0, 0, 1.0 + pl_wall]) cylinder(d = 4.6, h = 0.8);
  translate([0, 0, 1.0 + pl_wall + 0.8]) cylinder(d = 2.0, h = pl_gap - 0.8 - 0.3);
}

// ================= BODY =================
function head_to_body(p) = [p[0], p[1] + head_dy];       // head (X,Y) -> body (X,Y)

module body_features() {
  // buzzer holder behind the belly grille
  ycyl(bz_d + 4, -byr - 2, -byr + b_wall + bz_h + 0.5, 0, bz_zc);
  // base screw posts (tied into the wall)
  for (p = base_posts) zcyl(boss_d, 0, 10, p[0], p[1]);
  // wheel axle bosses
  for (s = [-1, 1]) xcyl(12, s > 0 ? bxr - 9 : -bxr - 2, s > 0 ? bxr + 2 : -bxr + 9, wheel_y, wheel_zc + base_t);
}

module body() {
  difference() {
    union() {
      intersection() {
        union() {
          difference() { body_solid(); body_solid(-b_wall); }
          body_features();
        }
        body_solid();
        translate([-50, -50, 0]) cube([100, 100, b_top]);
      }
      // flat top plate
      intersection() { body_solid(); translate([-50, -50, b_top - wall]) cube([100, 100, wall]); }
      // neck spacer ring
      translate([0, head_to_body([0, neck_y])[1], b_top - eps]) cylinder(d = neck_d, h = neck_h + eps);
    }
    // hollow below the top plate
    intersection() { body_solid(-b_wall); translate([-50, -50, -1]) cube([100, 100, b_top - wall + 1]); }
    // keep the buzzer holder / posts / bosses that the hollow cut away
    // (re-added below)
    // neck screws (from inside the body up into the head inserts), wire hole
    for (p = neck_screw) let(q = head_to_body(p)) zcyl(screw_clear, b_top - wall - 1, b_top + neck_h + 1, q[0], q[1]);
    let(q = head_to_body([0, neck_y])) zcyl(wire_hole, b_top - wall - 1, b_top + neck_h + 1, q[0], q[1]);
  }
  // features again (the hollow removed them)
  difference() {
    intersection() {
      body_features();
      body_solid();
      translate([-50, -50, 0]) cube([100, 100, b_top]);
    }
    // buzzer bore + lead slot
    ycyl(bz_d + 0.3, -byr + b_wall - 0.4, -byr + b_wall + bz_h + 1, 0, bz_zc);
    translate([-2, -byr + b_wall + 2, bz_zc - bz_d/2 - 3]) cube([4, bz_h + 2, 4]);
    // insert holes in the base posts
    for (p = base_posts) zcyl(insert_hole, -1, insert_depth, p[0], p[1]);
    // wheel axle sockets
    for (s = [-1, 1]) xcyl(6.3, s > 0 ? bxr - 10 : -bxr - 3, s > 0 ? bxr + 3 : -bxr + 10, wheel_y, wheel_zc + base_t);
  }
}

// belly grille is cut through the finished body
module body_final() {
  difference() {
    body();
    for (a = [0:60:359]) ycyl(1.8, -byr - 3, -byr + b_wall + 0.2, 4*cos(a), bz_zc + 4*sin(a));
    ycyl(2.2, -byr - 3, -byr + b_wall + 0.2, 0, bz_zc);
    for (s = [-1, 1]) xcyl(6.3, s > 0 ? bxr - 10 : -bxr - 3, s > 0 ? bxr + 3 : -bxr + 10, wheel_y, wheel_zc + base_t);
  }
}

// ================= BASE =================
module base() {
  r0 = sqrt(1 - pow(bzc/bzr, 2));     // section of the ellipsoid at z = 0
  difference() {
    hull() {
      translate([0, 0, -base_t + 0.8]) scale([bxr*r0 - 0.3, byr*r0 - 0.3, 1]) cylinder(r = 1, h = base_t - 0.8, $fn = 120);
      translate([0, 0, -base_t]) scale([bxr*r0 - 1.1, byr*r0 - 1.1, 1]) cylinder(r = 1, h = 0.8, $fn = 120);
    }
    for (p = base_posts) {
      zcyl(screw_clear, -base_t - 1, 1, p[0], p[1]);
      translate([p[0], p[1], -base_t - eps]) cylinder(d1 = 6.6, d2 = screw_clear, h = 1.6);
    }
  }
}

// ================= WHEEL =================
module wheel() {
  // rounded tyre, printed outer face down; peg on the inner face
  difference() {
    rotate_extrude($fn = 96) hull() {
      translate([wheel_d/2 - 3.5, 3.5]) circle(r = 3.5);
      translate([wheel_d/2 - 3.5, wheel_w - 3.5]) circle(r = 3.5);
      square([0.1, wheel_w]);
    }
    // decorative hub groove on the outer face
    translate([0, 0, -eps]) difference() { cylinder(d = wheel_d - 7, h = 0.8); cylinder(d = wheel_d - 9, h = 0.8); }
  }
  translate([0, 0, wheel_w - eps]) cylinder(d = 6.0, h = 6);
}

// ================= reference parts =================
module ref_board() {
  color("DimGray") multmatrix([[1, 0, 0, 0], [0, 0, -1, glass_y + 5.6], [0, 1, 0, 0]]) import("ref_board.stl");
}
module ref_touch() {
  tz = head_inner_z(tp_x, tp_y0 + 7);
  color("Red") translate([tp_x - tp_w/2, tp_y0 + 0.2, (hh/2 - tp_skin) - tp_t]) cube([tp_w, tp_len, tp_t]);
}

module head_assembly() {
  color("WhiteSmoke") head();
  color("Gainsboro") head_back();
  color("Orange") { clamp_left(); clamp_right(); }
  ref_board(); ref_touch();
}

if (part == "head") head();
else if (part == "head_back") head_back();
else if (part == "clamp_left") clamp_left();
else if (part == "clamp_right") clamp_right();
else if (part == "plunger") plunger();
else if (part == "body") body_final();
else if (part == "base") base();
else if (part == "wheel") wheel();
else if (part == "assembly") {
  translate([0, head_dy, head_z]) head_assembly();
  color("WhiteSmoke") body_final();
  color("Lavender") base();
  color("Black") ycyl(bz_d, -byr + b_wall, -byr + b_wall + bz_h, 0, bz_zc);
  color("DarkSeaGreen") for (s = [-1, 1])
    translate([s*(bxr - 0.5), wheel_y, wheel_zc + base_t]) rotate([0, s > 0 ? -90 : 90, 0]) translate([0, 0, -wheel_w]) wheel();
}
else if (part == "board_fit") {
  intersection() { union() { head(); head_back(); clamp_left(); clamp_right(); } ref_board(); }
}
