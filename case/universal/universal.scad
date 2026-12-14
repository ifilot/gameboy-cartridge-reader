// Universal | dimensions in mm, base PCB top is Z=0, front points toward -Y.
use <../../pcb/universal/assembly.scad>
part = "assembled"; // [assembled,inside,tray,lid,plain,ink,teal,coral,gold,button,left,right]
slot_top = 39.81;
opening = [64,12];
opening_y = -36;
pilot = 2.6;          // tune for M3 thread-forming screws
slide = 0.30;         // radial plunger clearance, also upright edge clearance
button_height = 5;
rod = 3;              // clear acrylic light pipe
$fn = 48;

roof = slot_top + 0.39;
top = roof + 2.4;
seam = 5.2;
face = -33.975;
back = face + 1.6;
e = 0.02;
navy = "#24334E";
ivory = "#F5EDD9";
teal = "#00BBA7";
coral = "#FF635C";
gold = "#FFB932";
assert(opening[0] < 70 && opening[1] < 16);
assert(slot_top > 38 && slot_top < 42);

module rounded(w,d,r,h) {
    linear_extrude(h) hull()
        for(x=[-1,1],y=[-1,1])
            translate([x*(w/2-r),y*(d/2-r)]) circle(r=r);
}

module shell(z,h,inset=0) {
    translate([51,-36,z]) rounded(108-2*inset,78-2*inset,inset==0 ? 6 : 2.4,h);
}

// 45 degree chamfers grow from the bed on either half.
module outside(z,h,flip=false) {
    hull() {
        translate([51,-36,z+(flip ? h-e : 0)]) rounded(105.6,75.6,4.8,e);
        shell(z+(flip ? 0 : 1.2),h-1.2);
    }
}

module corners() {
    for(x=[4,98],y=[-4,-68]) translate([x,y]) children();
}

module buttons() {
    for(x=[29,73]) translate([x,-65]) children();
}

module tray() {
    difference() {
        union() {
            difference() {
                outside(-8,seam+8);
                shell(-6,seam+6+e,2.1);
                // Open to the seam so the USB plug cutout needs no bridge.
                translate([44,-1.5,-2.8]) cube([16,6,seam+3]);
            }
            corners() translate([0,0,-6-e]) cylinder(d=8.6,h=4.4+e);
        }
        corners() translate([0,0,-9]) {
            cylinder(d=3.5,h=9);
            cylinder(d=6.4,h=3);
        }
    }
}

// One handed foot per lower slot hole. The toe bears on solder mask
// inward of R14/R15. Print flat on the screw exit face.
module foot(right=false) {
    h = slot_top-30;
    difference() {
        union() {
            translate([-3.5,back,h]) cube([10.5,6,8]);
            translate([right ? 2 : -1.5,face,0]) cube([5,7.6,h]);
        }
        translate([0,back-e,h+4]) rotate([-90,0,0]) cylinder(d=pilot,h=6+2*e);
    }
}

// Full-depth webs grow from the roof when the lid is printed face down.
// End inside the 2.1 mm walls and keep the tray seam and plunger flanges free.
rib = 2;
module braces() {
    for(x=[4,98], y=[-4,-68]) {
        translate([x==4 ? -1.5 : x,y-rib/2,seam])
            cube([5.5,rib,roof-seam+e]);
        translate([x-rib/2,y==-4 ? y : -73.5,seam])
            cube([rib,5.5,roof-seam+e]);
    }
    buttons() for(dx=[-3,3])
        translate([dx-rib/2,-8.5,button_height+2.6])
            cube([rib,5,roof-button_height-2.6+e]);
    translate([25-rib/2,-4.5,seam]) cube([rib,6,roof-seam+e]);
}

module guide() {
    for(dy=[-2,2])
        translate([-1.5,face+0.8+dy-rib/2,9]) cube([10,rib,roof-9+e]);
    difference() {
        translate([7.5,face-2.5,9]) cube([5.5,6.6,roof-9+e]);
        translate([11-slide,face-slide,8]) cube([4,1.6+2*slide,roof-8+2*e]);
    }
}

module aperture(margin,h) {
    translate([51,opening_y]) rounded(opening[0]+2*margin,opening[1]+2*margin,1.5+margin,h);
}

module cover() {
    difference() {
        union() {
            difference() {
                outside(seam,top-seam,true);
                shell(seam-e,roof-seam+e,2.1);
            }
            braces();
            corners() cylinder(d=7.6,h=roof+e);
            guide();
            translate([102,0]) mirror([1,0,0]) guide();
            buttons() translate([0,0,button_height+2.6])
                cylinder(d=12,h=roof-button_height-2.6+e);
            translate([25,-7,2]) cylinder(d=7,h=roof-2+e);
        }
        corners() translate([0,0,-e]) cylinder(d=pilot,h=12);
        buttons() cylinder(d=8+2*slide,h=top+1);
        translate([25,-7,0]) cylinder(d=rod+0.4,h=top+1);
        translate([0,0,roof-e]) aperture(0,3);
    }
}

module button() {
    cylinder(d=11,h=2);
    translate([0,0,2-e]) cylinder(d=8,h=top-button_height-1+e);
    translate([0,0,top-button_height+1-e]) cylinder(d1=8,d2=6.8,h=0.6+e);
}

// Flush graphics share the first three 0.2 mm layers of the inverted lid.
module label(s,x,y,size,spacing=1.1) {
    translate([x,y]) linear_extrude(0.6)
        text(s,font="Liberation Sans:style=Bold",size=size,halign="center",valign="center",spacing=spacing,$fn=20);
}

module graphics(which) {
    translate([0,0,top-0.6]) {
        if(which=="ink") {
            label("UNIVERSAL",55,-16,5.1,1.12);
            label("BOOT",29,-55,2.9);
            label("RUN",73,-55,2.9);
            label("CART",35,-7,2.6);
            label("LABEL",51,-48,2.9);
            difference() {
                aperture(1.6,0.6);
                translate([0,0,-e]) aperture(0,1);
            }
            for(x=[11,91],y=[-27:-4:-43]) translate([x,y]) rounded(6,1.6,0.8,0.6);
        }
        if(which=="teal") {
            translate([51,-52]) linear_extrude(0.6) polygon([[-3,0],[3,0],[0,-3]]);
            translate([25,-7]) difference() {
                cylinder(d=6.6,h=0.6);
                translate([0,0,-e]) cylinder(d=rod+0.4,h=1);
            }
        }
        for(i=[0:2]) if(which==["teal","gold","coral"][i])
            translate([20+4.4*i,-16]) linear_extrude(0.6)
                polygon([[-3,-2.6],[0,-2.6],[3,2.6],[0,2.6]]);
        for(i=[0:1]) if(which==["teal","coral"][i])
            translate([29+44*i,-65]) difference() {
                cylinder(d=13,h=0.6);
                translate([0,0,-e]) cylinder(d=8+2*slide,h=1);
            }
    }
}

module lid() {
    difference() {
        cover();
        for(g=["ink","teal","gold","coral"]) graphics(g);
    }
}

module assembly() {
    color(navy) tray();
    electronics(slot_top);
    color(navy) {
        translate([17,0]) foot();
        translate([85,0]) mirror([1,0,0]) foot(true);
    }
    for(i=[0:1]) color(i==0?teal:coral)
        translate([29+44*i,-65,button_height]) button();
    color("#8AFFA2") translate([25,-7,2]) cylinder(d=rod,h=top-2);
    if(part=="assembled") {
        color(ivory) lid();
        color(navy) graphics("ink");
        color(teal) graphics("teal");
        color(coral) graphics("coral");
        color(gold) graphics("gold");
    }
}

if(part=="assembled" || part=="inside") assembly();
else if(part=="tray") translate([-51,36,8]) tray();
else if(part=="button") button();
else if(part=="left" || part=="right")
    scale([part=="left" ? 1 : -1,1,1]) rotate([-90,0,0]) translate([0,-back-6,0]) foot(part=="right");
else rotate([180,0,0]) translate([-51,36,-top]) {
    if(part=="lid") lid();
    else if(part=="plain") cover();
    else graphics(part);
}
