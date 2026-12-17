import base64,json,struct,glob
s=open('viewer.txt',encoding='utf-8-sig').read()
open('A1Linear.html','w',encoding='utf8').write(s.replace('DATAHERE',base64.b64encode(open('Park.glb','rb').read()).decode()))
open('check.js','w',encoding='utf8').write(s.split('<script>')[1].split('</script>')[0])
for f in glob.glob('*.stl'):
 import numpy as np
 a=np.fromfile(f,dtype='3f4,(3,3)f4,u2',offset=84)['f1'].reshape(-1,3)
 print(f,a.max(0)-a.min(0),a.min(0)[2])
for f in glob.glob('*.glb'):
 data=open(f,'rb').read();l=struct.unpack_from('<I',data,12)[0];d=json.loads(data[20:20+l]);assert len(data)==struct.unpack_from('<I',data,8)[0];print(f,len(d['nodes']))

def bbox(file,name):
 data=open(file+'.glb','rb').read()
 d=json.loads(data[20:20+struct.unpack_from('<I',data,12)[0]])
 node=next(n for n in d['nodes'] if n['name']==name)
 m=node['mesh']
 tx,ty,tz=node.get('translation',[0,0,0])
 a=d['accessors'][d['meshes'][m]['primitives'][0]['attributes']['POSITION']]
 return [round(x*1000,3) for x in (a['min'][0]+tx,a['max'][0]+tx,-a['max'][2]-tz,-a['min'][2]-tz,a['min'][1]+ty,a['max'][1]+ty)]
for n in ['Park','Sweep','Finish']:
 a,b=json.load(open(n+'.log'))
 assert not any(i['code']=='PART_INTERSECTION' for i in b['findings'])
 assert all(v['watertight'] and v['components']==1 for v in a['parts'].values())
 print(n,bbox(n,'Slide_Lip0'),bbox(n,'Slide_Lip1'))
assert bbox('Park','Slide_Lip0')[0]>256 and bbox('Finish','Slide_Lip0')[0]<0
assert bbox('Sweep','Slide_Lip0')[2]<0 and bbox('Sweep','Slide_Lip1')[3]>256
