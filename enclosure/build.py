"""ePaper Weather Station B.07. Coordinates in mm. X right, Y rear, Z up.
Panel parts use X, depth normal to panel, distance up its face.
Run python build.py, then python check.py.
"""
from pathlib import Path
from math import sin,cos,tan,radians,hypot,atan2,degrees
from itertools import combinations
import numpy as np
import manifold3d as md
import trimesh as tm

OUT=Path(__file__).resolve().parent
STL=OUT/'stl'
STL.mkdir(exist_ok=True)
A=13
C,S,T=cos(radians(A)),sin(radians(A)),tan(radians(A))
KEY=5.0  # switch body rear to stem tip
USB_W,USB_H,USB_D=9.0,3.3,6.5
PCB_W,PCB_H=91.8,89.8
M=md.Manifold
WHITE=[232,236,240,255]
DARK=[70,85,93,255]
def box(x,y,z,X,Y,Z):
    assert X>x and Y>y and Z>z
    return M.cube((X-x,Y-y,Z-z)).translate((x,y,z))
def prism(x,X,yz):
    return M.hull_points([(a,y,z) for a in (x,X) for y,z in yz])
def pin(x,y,z,Z,r):
    return M.cylinder(Z-z,r,circular_segments=40).translate((x,y,z))
def round_xz(x,z,w,h,r,y,Y):
    # Vertical wall profile, extruded along the normal.
    points=[]
    for a,b in ((-1,-1),(-1,1),(1,-1),(1,1)):
        for t in np.linspace(0,np.pi/2,13):
            for d in (y,Y):
                points.append((x+a*(w/2-r+r*cos(t)),d,z+b*(h/2-r+r*sin(t))))
    return M.hull_points(points)

def panel_outline(y,Y):
    return round_xz(50,53,100,114,2.4,y,Y)^box(-1,y-1,0,101,Y+1,111)

PORT_Z=16.65
def port(x,y,Y,clearance=.24):
    return round_xz(x,PORT_Z,USB_W+2*clearance,USB_H+2*clearance,
                    1.3+clearance,y,Y)

def tilt(part):
    return part.rotate((-A,0,0))
def mesh(part):
    raw=part.to_mesh()
    return tm.Trimesh(raw.vert_properties[:,:3],raw.tri_verts)
def floor(part):
    return part.translate([-p for p in part.bounding_box()[:3]])
parts={}
printable={}
colors={}
def add(name,solid,turn=(0,0,0),color=WHITE,angled=False):
    real=tilt(solid) if angled else solid
    assert real.status()==md.Error.NoError and len(real.decompose())==1,name
    parts[name]=real
    colors[name]=color
    printable[name]=floor(solid.rotate(turn))

# Front print bed faces the desk user. All panel mounting features use the same local datum.
def lower_cutoff(z):
    return prism(-2,102,[(q,v) for q in (-2,20) for v in (-20,z/C+q*T)])
front=panel_outline(0,7.2)-box(3.65,1.4,-1,96.35,8,108.4)
front-=lower_cutoff(0)
# Inverted board, FPC above, contact row below. Datum from the STEP and photo.
H=24.6
def peg(x,v,q,Q,r):
    return pin(0,0,q,Q,r).rotate((-90,0,0)).translate((x,0,v))
holes=[(x,v) for x in (6.9,93.1) for v in (21.2,105.4)]
board=box(4.1,1.4,18.4,95.9,4.6,108.2)
front-=box(6.8,-1,27.2,93.2,2,93)
for x,v in holes:
    board-=peg(x,v,0,6,1.6)+peg(x,v,0,2.55,2.15)
    front+=peg(x,v,1,5.25,1.3)
    front+=peg(x,v,1,2.55,2.1)
# Two pairs of ears share common bearing planes and screw axes.
def ear(x,start):
    return box(x-3.8,start,9.6,x+3.8,18,13.6)-pin(x,14,9,14,1.15)
for x in (16,84):
    front+=ear(x,1)
for x in (26,74):
    front+=peg(x,11.6,1,3.8,1.05)
centres=(39,61)
for x in centres:
    front-=round_xz(x,10,12.4,12.4,2.65,-1,2)
add('01_front',front,(90,0,0),angled=True)
back=panel_outline(7.2,8.8)
for x in (4,93.6):
    back+=box(x,4.8,32,x+2.4,7.4,107)
for x,v in holes:
    back-=peg(x,v,4,6,1.65)
back-=lower_cutoff(H)
back-=box(39,7,23,61,9,28)
back-=box(34,7,28,66,7.7,108)
add('02_back',back,(-90,0,0),angled=True)

# Base roof on bed, open to underside. Screw pillars intersect side walls/dividers.
def wedge(x,X,z,Z):
    return prism(x,X,[(7.2/C+k*T,k) for k in (z,Z)]+[(74,k) for k in (z,Z)])
shell=wedge(0,100,0,H)-box(2,-1,-1,98,72,H-2)
shell-=tilt(box(34,7,17,66,10,33))
for x in (16,26,74,84):
    boss=box(x-4,9.9,13.6,x+4,18.2,32)-pin(x,14,13,22,.85)
    shell+=tilt(boss)^box(0,0,0,100,74,24)
bosses=[(6,20),(94,20),(48,67),(77,67)]
for x in (48,77):
    shell+=box(x-.9,27,3,x+.9,73,24)
    shell-=box(x-2,30,2,x+2,37,10)
for x,y in bosses:
    shell+=box(x-4.5,y-4.5,3,x+4.5,y+4.5,24)
    shell-=pin(x,y,2,13,.85)
# Two narrow side vents per zone, plus a pair by the converter.
for y in (43,50):
    shell-=box(97,y,5,101,y+2,20)
for y in (29,36,43,50,57):
    shell-=box(-1,y,5,3,y+2,20)
for x in range(55,71,3):
    shell-=box(x,44,21,x+1.6,60,30)
# ESP mounting strips and end stop, PCB facing down. Open sides for solder.
for x in (9,16):
    shell+=box(x,49,20,x+3,72,24)
shell+=box(10,45.5,17,18,47.8,24)
# Allow adjustment for the overhang of the ESP connector.
shell-=box(4,71,13,24,73,21)
for x in (14,35):
    shell-=port(x,70,75)
# Open saddle and two pillars capture the metal plug under a removable clamp.
stop=74.2-USB_D
shell+=box(25,stop,14.4,43.4,72,24)-box(30.25,stop-1,12,39.75,73,18.5)
for x in (27.7,41.6):
    shell-=pin(x,69.8,13,22,.85)
add('03_base',shell,(180,0,0))

# Flush removable floor with screw counterbores. Narrow nose clears front rails.
lid=box(2.15,8.8,.4,97.85,71.85,3)+box(3.85,2.4,.4,96.15,10,3)
for x,y in bosses:
    lid-=pin(x,y,0,4,1.2)+pin(x,y,0,1.65,2.25)
# Landing pads for thin insulating mounting tape. Gaps accept leads.
def cradle(x,y,w,h):
    p=box(x,y,3,x+w,y+h,4.6)
    for X in (x-.4-1.3,x+w+.4):
        for Y in (y+2,y+h-6):
            p+=box(X,Y,3,X+1.3,Y+4,6.6)
    return p
lid+=cradle(25,27,20,33.5)
lid+=cradle(55.75,39,13.5,22)
lid+=cradle(80,37,15.5,25.5)
for x in (6,10,14,18):
    lid-=box(x,48,0,x+2,64,5)
for x in (27,31,35,39):
    lid-=box(x,36,0,x+2,52,5)
for x in (55,61,67,84,89):
    lid-=box(x,41,0,x+2,54,5)
add('04_floor',lid)

# Removable switch bar. Leads exit upward through channels on both sides.
rear=2.8+KEY
bar=box(22,1.7,5.4,78,9.3,16)
for x in (26,74):
    bar+=ear(x,8)
    bar-=peg(x,11.6,1,5,1.35)
for x in centres:
    bar-=box(x-7.7,1,2,x+7.7,3.1,18.6)
    bar-=box(x-3.25,2,6.75,x+3.25,rear,13.25)
    for X in (x-2.5,x+2.5):
        bar-=box(X-1.1,rear-1,8,X+1.1,10,19)
add('05_keybar',bar,(90,0,0),angled=True)

# Rounded line ends keep the pictograms readable with a 0.4 mm nozzle.
def dot(x,z,r):
    return pin(0,0,-.6,.2,r).rotate((90,0,0)).translate((x,0,z))
def stroke(points,r=.4):
    discs=[dot(x,z,r) for x,z in points]
    return M.batch_boolean([M.batch_hull([a,b]) for a,b in zip(discs,discs[1:])],md.OpType.Add)
def chart():
    line=[(-2.2,-.8),(-.4,1.3),(1.3,.1),(3.4,2.9)]
    result=stroke([(-3.65,3.3),(-3.65,-3.3),(3.75,-3.3)])+stroke(line)
    for x,z in line:
        result+=dot(x,z,.62)
    return result
def weather():
    def outline(inset):
        shape=box(-2.3,-.2,-1+inset,2.15,.6,1)
        for x,z,r in [(-2.3,.85,1.84),(-.15,1.55,2.54),(2.15,1,1.99)]:
            shape+=dot(x,z,r-inset)
        return shape
    result=outline(0)-outline(.82).scale((1,2,1))
    for x in (-2.1,0,2.1):
        result+=stroke([(x+.35,-2.15),(x-.25,-3.55 if x==0 else -3.2)],.38)
    return result
for x,name,icon in [(39,'06_graph',chart()),(61,'07_weather',weather())]:
    cap=round_xz(x,10,11.7,11.7,2.3,.1,1.8)+box(x-7.2,1.6,3.9,x+7.2,2.6,17.2)
    add(name,cap-icon.translate((x,0,10)),(-90,0,0),angled=True)

# Clamp carries two bearing lands and a rear stop split around the solder tails.
keeper=box(25,65.9,12.2,43.4,72,14.4)-box(30,65,11,40,70.6,15)
for x in (27.7,41.6):
    keeper-=pin(x,69.8,12,15,1.15)
for x in (30.65,38.05):
    keeper+=box(x,70.6,14, x+1.3,72,15.0)
for x in (29.3,38.1):
    keeper+=box(x,65.9,12.2,x+2.6,stop,17.8)
add('08_usb_seat',keeper)
def check_pair(name,a,b):
    v=(a^b).volume()
    assert v<.001,(name,v)
for i,j in combinations(parts,2):
    check_pair((i,j),parts[i],parts[j])
# Nominal envelopes. No electronic models are exported for printing.
components={
 'WeAct':tilt(board),
 'DC':box(25,27,5.1,45,60.5,11),
 'SCD40':box(55.75,39,5.1,69.25,61,17.1),
 'DHT':box(80.2,37,5.1,95.3,62.1,12.8),
 'ESP':box(5,48,18.3,23,71.5,19.5)+port(14,65,74.2,0),
 'Power':port(35,stop,74.2,0)}
for x in centres:
    components['Switch'+str(x)]=tilt(box(x-3,rear-3.5,7,x+3,rear,13)+box(x-1.5,2.8,8.5,x+1.5,rear,11.5))
for name,c in components.items():
    for key,p in {**parts,**components}.items():
        if name!=key:
            check_pair((name,key),c,p)
# Centre bundle and the panel connector at the lower end.
for key in ('01_front','02_back','03_base','05_keybar'):
    check_pair('plug '+key,parts[key],tilt(box(41,4.6,20,59,9.8,27)))
# Check the vertical removal of the floor with its three modules mounted.
mobile=['04_floor','DC','SCD40','DHT']
all_solids={**parts,**components}
for key in mobile:
    obj=all_solids[key]
    for name,p in all_solids.items():
        if name in mobile:
            continue
        for dz in range(1,21):
            check_pair('floor travel '+name,obj.translate((0,0,-dz)),p)
for key in ('06_graph','07_weather'):
    pressed=parts[key].translate((0,.45*C,-.45*S))
    for other in ('01_front','05_keybar','04_floor'):
        check_pair((key,other,'pressed'),pressed,parts[other])
for dy in range(1,9):
    check_pair('board onto pins',parts['01_front'],tilt(board.translate((0,dy,0))))
# Screw heads, shank clearance and tool approach with floor off.
for x in (16,26,74,84):
    driver=tilt(pin(x,14,-26,9.6,2)+pin(x,14,9.6,13.6,1))
    for k,obj in parts.items():
        if k!='04_floor':
            check_pair(('driver',x,k),driver,obj)
    check_pair('head to lid',tilt(pin(x,14,8,9.6,2)),lid)
for x in (27.7,41.6):
    check_pair('clamp access',pin(x,69.8,-20,12.2,1.9),shell)
    check_pair('clamp screw head',pin(x,69.8,10.6,12.2,1.9),lid)
# Approach the base along the normal, as an assembled panel with bar.
for d in range(1,26):
    for k in ('01_front','02_back','05_keybar','WeAct'):
        check_pair(('dock',d,k),all_solids[k].translate((0,-C*d,S*d)),shell)
for name,p in printable.items():
    m=mesh(p)
    assert m.is_volume and len(m.split(only_watertight=False))==1,name
    m.export(STL/(name+'.stl'))
    print(name,m.extents.round(2))
scene=tm.Scene()
for name,solid in parts.items():
    m=mesh(solid)
    m.visual.face_colors=colors[name]
    scene.add_geometry(m,geom_name=name)
scene.apply_transform(tm.transformations.rotation_matrix(-np.pi/2,[1,0,0]))
scene.apply_scale(.001)
scene.export(OUT/'epaper-weather-station.glb')

# Portable 3MF using only the core specification, no printer-specific G-code.
import zipfile
import xml.etree.ElementTree as ET
def plate(name,layout):
    doc=ET.Element('model',unit='millimeter',xmlns='http://schemas.microsoft.com/3dmanufacturing/core/2015/02')
    resources=ET.SubElement(doc,'resources')
    build=ET.SubElement(doc,'build')
    bounds=[]
    for idx,x,y in layout:
        key=list(printable)[idx-1]
        m=mesh(printable[key])
        w,h,_=m.extents
        assert x+w<=249 and y+h<=249
        for a,b,c,d in bounds:
            assert x>=c+5 or y>=d+5 or x+w+5<=a or y+h+5<=b
        bounds.append((x,y,x+w,y+h))
        obj=ET.SubElement(resources,'object',id=str(idx),name=key,type='model')
        geo=ET.SubElement(obj,'mesh')
        verts=ET.SubElement(geo,'vertices')
        for v in m.vertices:
            ET.SubElement(verts,'vertex',**dict(zip('xyz',map(lambda z:'%.6f'%z,v))))
        tris=ET.SubElement(geo,'triangles')
        for f in m.faces:
            ET.SubElement(tris,'triangle',**dict(zip(('v1','v2','v3'),map(str,f))))
        ET.SubElement(build,'item',objectid=str(idx),transform=f'1 0 0 0 1 0 0 0 1 {x} {y} 0')
    with zipfile.ZipFile(OUT/(name+'.3mf'),'w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('[Content_Types].xml','<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>')
        z.writestr('_rels/.rels','<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
        z.writestr('3D/3dmodel.model',ET.tostring(doc,encoding='utf-8',xml_declaration=True))

plate('Controls',[(5,125,150),(6,125,175),(7,149,175),(8,173,175)])
plate('B_body',[(1,20,30),(2,134,30),(3,20,153),(4,134,153)])

# Inspection only. Solid component envelopes are intentionally not on either plate.
exploded=tm.Scene()
offsets=[(0,-29,0),(0,15,12),(0,0,0),(0,0,-36),(0,-5,-9),
         (0,-21,-7),(0,-21,-7),(0,15,0),(0,8,0)]
for i,(key,obj) in enumerate({**parts,**components}.items()):
    if i<len(parts):
        offset=offsets[i]
        color=WHITE if i not in (4,7,8) else [142,170,184,255]
    else:
        offset={'WeAct':(0,-9,4),'ESP':(0,0,0),'Power':(0,15,0)}.get(key,(0,-5,-9) if key.startswith('Switch') else (0,0,-36))
        color={'WeAct':[175,192,185,255],'SCD40':[148,110,183,255],'DC':[51,143,118,255],'DHT':[111,174,208,255]}.get(key,DARK)
    model=mesh(obj.translate(offset))
    model.visual.face_colors=color
    exploded.add_geometry(model,geom_name=key)
exploded.apply_transform(tm.transformations.rotation_matrix(-np.pi/2,[1,0,0]))
exploded.apply_scale(.001)
exploded.export(OUT/'Exploded.glb')
