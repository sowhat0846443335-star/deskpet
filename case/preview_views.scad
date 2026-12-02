use <desk_pet_robot.scad>
view = "front";
module parts(cover=true) {
  color("WhiteSmoke") shell();
  if (cover) color("LightSkyBlue") back_cover();
  color("Orange") { clamp_left(); clamp_right(); }
  color("DimGray") multmatrix([[1,0,0,0],[0,0,-1,7],[0,1,0,0]]) import("ref_board.stl");
  color("Red") translate([-8-5.5, 8.2, 16.2-1.8]) cube([11,14,1.8]);
  color("Black") translate([-4, 40-8.5, 0]) rotate([-90,0,0]) cylinder(d=12, h=8.5);
  color("Orange") translate([18, 20, 17.4-2.2]) { cylinder(d=3,h=2.2); translate([0,0,2.2]) cylinder(d=2.4,h=9); translate([0,0,13.4]) sphere(d=5,$fn=32); }
}
if (view == "front") parts();
else if (view == "inside") parts(false);
else if (view == "section") difference() { parts(); translate([-50,-5,-50]) cube([100,60,50]); }
if (view == "touchsec") difference() { parts(); translate([-8,-10,-50]) cube([100,80,100]); }
