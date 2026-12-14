"""Generate GBA-SP.step with CadQuery 2.8. See README for photo references.

Local KiCad model coordinates in mm, before J2's board rotation.
+Y is the solder tail edge. Origin is the footprint center on the PCB.
Dimensions outside the land pattern are estimates, not tooling data.
"""
from pathlib import Path
import cadquery as cq

plastic = cq.Color(0.13, 0.14, 0.17)
tin = cq.Color(0.76, 0.77, 0.78)
gold = cq.Color(0.92, 0.68, 0.27)
assembly = cq.Assembly(name="GBA-SP")


def block(x, y, z, w, d, h):
    return cq.Workplane("XY", origin=(x, y, z)).box(w, d, h, centered=(True, True, False))


def profile(x, width, yz):
    return cq.Workplane("YZ", origin=(x - width / 2, 0, 0)).polyline(yz).close().extrude(width)


def group(name, pieces, color):
    shape = cq.Compound.makeCompound([piece.val() for piece in pieces])
    assert shape.isValid(), name
    assembly.add(shape, name=name, color=color)
    shape.exportStl(str(Path(__file__).with_name(name + ".stl")),
                    tolerance=0.025, angularTolerance=0.35, relative=False)


# Stepped cover, recessed rear band and beveled entry lip.
cover = profile(0, 52.6, [
    (-4.55,3.54), (-4.20,3.25), (-2.4,3.25), (-2.4,0.8), (2,0.8),
    (2,0.3), (8.2,0.3), (8.2,4.55), (3.4,4.55), (2.95,4.2),
    (-4.35,4.2), (-4.55,4.0)
]).edges("|X").fillet(0.07)
for x in (-5.85, 5.85):
    cover = cover.cut(block(x,6.1,4.26,6.2,4.7,1))
housing = [cover]
# Chamfered front corners, breaks for the two stamped hold-down clips.
floor = [(-28.5,2), (28.5,2), (28.5,-5.6), (25.8,-8.3),
         (16,-8.3), (16,-6.7), (10,-6.7), (10,-8.3),
         (-10,-8.3), (-10,-6.7), (-16,-6.7), (-16,-8.3), (-25.8,-8.3), (-28.5,-5.6)]
housing.append(cq.Workplane("XY").polyline(floor).close().extrude(0.8))
for x,w in [(0,20),(-20.9,9.8),(20.9,9.8)]:
    housing.append(profile(x,w,[(-8.3,0.8),(-8.3,1.0),(-8.05,1.3),(-7.3,1.3),(-7.3,0.8)]))
for sign in (-1, 1):
    x = sign*26.95
    end = block(x,2.4,0.8,1.3,9.6,3.75)
    end = end.cut(block(x,3.2,1.25,0.75,9,2.55))
    housing.append(end)
    housing.append(block(sign*28.05,1.1,0.8,0.9,7,3.08))
    housing.append(block(sign*26.95,4.6,0,1.3,5.2,0.8))
    # Locating bosses go through the two 2.2 mm unplated holes.
    housing.append(cq.Workplane("XY", origin=(13*sign,2,-1.2)).circle(1).extrude(1.2)
                   .edges("<Z").chamfer(0.15))
    housing.append(block(sign*13,3,0,3.6,2,0.3))
for i in range(-5,6):
    housing.append(block(4.5*i,5.1,0,0.48,6.2,0.3))
for i in range(33):
    x = (i-16)*1.5
    housing.append(profile(x,0.34,[(-4.52,1.65),(-4.24,1.42),(-2.4,1.42),
                                  (-2.4,3.25),(-4.20,3.25),(-4.52,3.52)]))
    housing.append(block(x,8.35,0.35,0.45,0.3,3.95))
group("Moulding", housing, plastic)

clips = []
for x in (-13,13):
    tab = block(x,-9.6,0,4.3,2.7,0.20).edges("|Z").fillet(0.23)
    hole = cq.Workplane("XY",origin=(x,-9.75,-0.1)).slot2D(3.2,1.08).extrude(0.5)
    clips.append(tab.cut(hole))
    clips.append(profile(x,4.3,[(-8.25,0),(-8.25,0.2),(-7.85,0.8),(-6.7,0.8),
                               (-6.7,0.6),(-7.72,0.6),(-8.11,0)]))
group("Clips", clips, tin)

tails, contacts = [], []
for i in range(32):
    x = 23.25 - 1.5*i
    tails.append(profile(x,0.57,[(8.2,3.93),(8.64,3.93),(8.95,3.62),(8.95,0.49),
                                 (9.21,0.22),(10.92,0.22),(10.92,0),(9.1,0),
                                 (8.72,0.38),(8.72,3.52),(8.53,3.71),(8.2,3.71)])
                 .edges("|X").fillet(0.075))
    tails.append(block(x,8.83,0.68,0.82,0.24,0.8))
    contacts.append(profile(x,0.88,[(-2.4,1.56),(-3.23,1.32),(-3.79,1.43),(-4.1,1.77),
                                    (-4,1.91),(-3.68,1.59),(-3.25,1.5),(-2.4,1.75)])
                    .edges("|X").fillet(0.065))
group("Solder_tails", tails, tin)
group("Contact_springs", contacts, gold)
assembly.export(str(Path(__file__).with_name("GBA-SP.step")))
