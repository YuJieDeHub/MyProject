import numpy as np,zipfile,xml.etree.ElementTree as ET
a=np.fromfile('SolidBase.stl',dtype=[('n','3f'),('v','3f',(3,)),('s','u2')],offset=84)
v,f=np.unique(a['v'].reshape(-1,3),axis=0,return_inverse=True)
f=f.reshape(-1,3)
print(np.ptp(v,axis=0),len(v),len(f))
edges=np.vstack([f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]])
assert len(np.unique(edges,axis=0))==len(edges)
assert np.all(np.unique(np.sort(edges,axis=1),axis=0,return_counts=True)[1]==2)
assert np.ptp(v,axis=0).max()<256
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
assert connected_components(coo_matrix((np.ones(len(edges)),edges.T)),directed=False)[0]==1
print('limits',v.min(0),v.max(0))
col=np.fromfile('colors.bin',dtype='u1')
assert len(col)==len(f)
print('colors',np.bincount(col))
x,y,z=v.T
r=np.hypot(x,y)
print('seat',z[(r<36)&(z>116)].min(),z[(r<36)&(z>116)].max())
sel=z>119
print('clearance',np.min(r[sel]-36-.072*(z[sel]-118)))
assert np.min(r[sel]-36-.072*(z[sel]-118))>2
with zipfile.ZipFile('SolidBase.3mf','w',zipfile.ZIP_DEFLATED) as z:
 z.writestr('[Content_Types].xml','<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>')
 z.writestr('_rels/.rels','<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
 z.writestr('3D/3dmodel.model','<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02"><resources><basematerials id="2"><base name="Red" displaycolor="#D01D29"/><base name="Black" displaycolor="#1A1C21"/><base name="White" displaycolor="#FFFBF4"/></basematerials><object id="1" pid="2" pindex="2" type="model" name="Solid Base 82"><mesh><vertices>'+''.join('<vertex x="%.7f" y="%.7f" z="%.7f"/>'%tuple(p) for p in v)+'</vertices><triangles>'+''.join('<triangle v1="%d" v2="%d" v3="%d" pid="2" p1="%d"/>'%(*t,k) for t,k in zip(f,col))+'</triangles></mesh></object></resources><build><item objectid="1" transform="1 0 0 0 1 0 0 0 1 110 138 0"/></build></model>')
with zipfile.ZipFile('SolidBase.3mf') as z:
 assert z.testzip()==None
 for path in z.namelist():ET.fromstring(z.read(path))


