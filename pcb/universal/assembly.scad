// Universal base Rev C / slot Rev B. Dimensions in mm. The origin is the rear left of the
// base component surface. Front is -Y, up is +Z. This is a fit reference.
// Change these two values to match the connectors you buy.
header_height = 2.54;
socket_to_first_row = 12.57;
explode = 0;
$fn = 40;

slot_top = header_height + socket_to_first_row + 24.7 + explode;
// Socket mouth is halfway between the 0.8 mm floor and 3.25 mm lip.
slot_face = 37.785 - 3.81;
mouth_offset = (0.8 + 3.25) / 2;
show_insert = false;
assert(abs(slot_face + mouth_offset - 36) < 0.001);
pcb = [0.05,0.32,0.31];
body = [0.17,0.18,0.21];
metal = [0.73,0.78,0.81];
gold = [0.92,0.65,0.21];

module plate(w,h,xs,ys) {
    color(pcb) difference() {
        translate([0,-h,-1.6]) cube([w,h,1.6]);
        for(x=xs,y=ys) translate([x,-y,-2]) cylinder(d=3.2,h=3);
    }
}

module base() {
    plate(102,72,[4,98],[4,68]);
    color(body) translate([25.6,-39.055,0]) cube([50.8,5.08,header_height]);
    for(i=[0:19],y=[35.245,37.785])
        color(gold) translate([26.87+i*2.54-0.32,-y-0.32,-3])
            cube([0.64,0.64,3+header_height+6]);
    // Envelope approximations for parts relevant to case openings.
    color(metal) translate([47.4,-7.7,0]) cube([9.2,9.2,3.3]);
    // Front BOOT and RUN. Centers are measured from the switch hole pattern.
    for(x=[29,73]) {
        color(body) translate([x-3,-68,0]) cube([6,6,3.3]);
        color(metal) translate([x-3,-68,3.3]) cube([6,6,0.2]);
        color(body) translate([x,-65,3.5]) cylinder(d=3.5,h=1.5);
        for(dx=[-3.25,3.25],dy=[-2.25,2.25])
            color(metal) translate([x+dx-0.15,-65+dy-0.3,-3.5]) cube([0.3,0.6,4.5]);
    }
    color(body) translate([78.73,-25.27,0]) cube([7.62,2.54,2.54]);
    // J4 JST XH. Leave space above this envelope for the cable and plug.
    color([0.92,0.9,0.84]) difference() {
        translate([10.05,-12.4,0]) cube([10.9,5.75,7]);
        translate([10.7,-11.8,1]) cube([9.6,4.55,7]);
    }
    for(x=[13,15.5,18])
        color(gold) translate([x-0.32,-9.32,-3]) cube([0.64,0.64,9]);
    color(body) translate([13.05,-24.45,0]) cube([3.9,4.9,1.75]);
    for(x=[80:2.54:85.1])
        color(gold) translate([x-0.32,-24.32,-3]) cube([0.64,0.64,11.54]);
    color([0.16,0.9,0.48]) translate([24,-7.625,0]) cube([2,1.25,1.1]);
    color(body) {
        translate([47.5,-24.5,0]) cube([7,7,0.9]);
        translate([38.35,-13.65,0]) cube([5.3,5.3,2]);
        for(x=[14,36,58,80]) translate([x-7.7,-54.75,0]) cube([15.4,7.5,2.65]);
        translate([64.05,-10.45,0]) cube([3.9,4.9,1.75]);
        translate([90.05,-40.35,0]) cube([3.9,8.7,1.75]);
    }
}

module upright() {
    plate(80,30,[6,74],[8,26]);
    color(body) translate([14.6,-24.7-socket_to_first_row,0]) cube([50.8,8.51,5.08]);
    for(i=[0:19],j=[0:1]) {
        x=15.87+2.54*i;
        y=-24.7-2.54*j;
        z=3.81-2.54*j;
        color(gold) {
            translate([x-0.3,y-0.3,-2.9]) cube([0.6,0.6,z+3.2]);
            translate([x-0.3,-28.76,z-0.3]) cube([0.6,28.76+y,0.6]);
        }
    }
    // Same geometry as the STEP model on J2.
    translate([40,-12,0]) rotate([0,0,180]) {
        color(body) import("models/Moulding.stl");
        color(metal) import("models/Clips.stl");
        color(metal) import("models/Solder_tails.stl");
        color(gold) import("models/Contact_springs.stl");
    }
}
base();
translate([11,-slot_face,slot_top]) rotate([90,0,0]) upright();

// Thin orientation card only. Do not use this as a cartridge shell envelope.
if (show_insert) translate([51,-36,slot_top]) rotate([90,0,0]) {
    color([0.75,0.78,0.79]) translate([-24,-6,-0.5]) cube([48,38,1]);
    color([0.04,0.25,0.35]) translate([-21,6,0.5]) cube([42,23,0.2]);
    color("white") translate([0,17,0.7]) linear_extrude(0.1)
        text("LABEL",size=5,halign="center",valign="center");
}
