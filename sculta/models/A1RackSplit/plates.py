from pathlib import Path
from zipfile import ZipFile
from xml.etree import ElementTree as E
from itertools import combinations
import numpy as np,json
for fn,count in [('Plate1_Long',6),('Plate2_Base',15),('Test_Joint',2),('FitKit',5)]:
 z=ZipFile(fn+'.3mf')
 assert z.testzip()==None
 doc=E.fromstring(z.read('3D/3dmodel.model'))
 assert doc.get('unit')=='millimeter'
 bounds=[]
 for item in doc.findall('.//{*}item'):
  obj=doc.find('.//{*}object[@id="'+item.get('objectid')+'"]')
  a=np.array([[float(v.get(k)) for k in 'xyz'] for v in obj.findall('.//{*}vertex')])
  if item.get('transform'):
   a=np.c_[a,np.ones(len(a))]@np.fromstring(item.get('transform'),sep=' ').reshape(4,3)
  lo,hi=a.min(0),a.max(0)
  assert abs(lo[2])<.001 and np.all(lo[:2]>=10) and np.all(hi<=246)
  bounds.append((lo,hi))
 assert len(bounds)==count
 dist=min(max(np.maximum(a-d,c-b)[:2]) for (a,b),(c,d) in combinations(bounds,2))
 assert dist>=5
 print(fn,len(bounds),'gap',dist,'edge',min(min(min(a[:2]),min(256-b[:2])) for a,b in bounds))
for f in Path('.').glob('*.log'):
 a,b=json.loads(f.read_text())
 assert all(v['components']==1 and v['watertight'] for v in a['parts'].values())
 assert not any(i['code']=='PART_INTERSECTION' for i in b['findings'])
