from pathlib import Path
import numpy as np
import trimesh as t
from itertools import combinations
import zipfile
root=Path(__file__).parent
files=sorted((root/'stl').glob('*.stl'))
assert len(files)==8, "missing print parts"
for f in files:
    m=t.load(f)
    assert m.is_volume and len(m.split(only_watertight=False))==1, f
    assert abs(m.bounds[0,2])<0.001 and max(m.extents)<180, f
    assert m.area_faces[m.triangles[:,:,2].max(axis=1)<0.001].sum()>20, f
scene=t.load(root/'epaper-weather-station.glb')
assert np.allclose(scene.extents,[.100,.110*np.cos(np.deg2rad(13)),.074],atol=.00005)
for a,b in combinations(scene.dump(),2):
    if (np.minimum(a.bounds[1],b.bounds[1])-np.maximum(a.bounds[0],b.bounds[0])>0.00001).all():
        overlap=a.copy().apply_scale(1000).intersection(b.copy().apply_scale(1000))
        assert overlap.is_empty or abs(np.linalg.det(overlap.triangles).sum()/6)<.01
for f in root.glob('*.3mf'):
    with zipfile.ZipFile(f) as z:
        assert not z.testzip()
print('Validated', len(files),'parts and assembly')


import xml.etree.ElementTree as ET
seen=[]
for f in (root/'Controls.3mf',root/'B_body.3mf'):
    with zipfile.ZipFile(f) as z:
        doc=ET.fromstring(z.read('3D/3dmodel.model'))
    for obj in doc.findall('.//{*}object'):
        name=obj.get('name')
        seen.append(name)
        points=np.array([[float(v.get(k)) for k in 'xyz'] for v in obj.findall('.//{*}vertex')])
        faces=[[int(v.get(k)) for k in ('v1','v2','v3')] for v in obj.findall('.//{*}triangle')]
        model=t.Trimesh(points,faces)
        ref=t.load(root/'stl'/(name+'.stl'))
        assert model.is_volume and np.isclose(model.volume,ref.volume,rtol=1e-5),name
assert sorted(seen)==[p.stem for p in files]
print('All 3MF objects match STL volumes.')
# Probe finished meshes in assembly coordinates using their original mm vertices.
body=scene.geometry['03_base']
for x,z in [(14,16.65),(35,16.65)]:
    assert body.contains([[x,73.6,z+2.2],[x+4.45,73.6,z+1.55]]).all(), 'oversized USB opening'
    assert not body.contains([[x,73.6,z],[x+4.45,73.6,z]]).any()
for x in (1,99):
    assert not body.contains([[x,44,12],[x,51,12]]).any()
    assert body.contains([[x,46,12],[x,53,12]]).all()
lid=scene.geometry['04_floor']
assert not lid.contains([[11,54,1],[32,46,1]]).any()
def local_point(x,q,v):
    a=np.deg2rad(13)
    return [x,q*np.cos(a)+v*np.sin(a),v*np.cos(a)-q*np.sin(a)]
for name,x in [('06_graph',39),('07_weather',61)]:
    cap=scene.geometry[name]
    assert not cap.contains([local_point(x+5.68,.7,15.68)])[0]
    assert cap.contains([local_point(x+5.68,.7,10)])[0]
for name,q in [('01_front',1),('02_back',8)]:
    assert not scene.geometry[name].contains([local_point(.25,q,109.75)])[0]
print('Checked ports, cooling slots, keys and top corners')

assert abs(body.bounds[1,2]-24.6)<.01
face=scene.geometry['01_front']
for v in [28.2,92.0]:
    assert not face.contains([local_point(50,.7,v)])[0]
assert face.contains([local_point(50,.7,97)])[0]
assert abs(lid.bounds[0,0]-2.15)<.01
for name,q in [('01_front',5),('02_back',8)]:
    points=[local_point(x,q,v) for x in (1.85,98.15) for v in (36,98)]
    assert scene.geometry[name].contains(points).all(), name+' has screw holes in bonding strips'
