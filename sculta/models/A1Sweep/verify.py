import base64,json,struct,glob
s=open('viewer.txt',encoding='utf-8-sig').read()
open('A1Sweep.html','w',encoding='utf8').write(s.replace('DATAHERE',base64.b64encode(open('Park.glb','rb').read()).decode()))
open('check.js','w',encoding='utf8').write(s.split('<script>')[1].split('</script>')[0])
for f in glob.glob('*.stl'):
 import numpy as np
 a=np.fromfile(f,dtype='3f4,(3,3)f4,u2',offset=84)['f1'].reshape(-1,3)
 print(f,a.max(0)-a.min(0),a.min(0)[2])
for f in glob.glob('*.glb'):
 data=open(f,'rb').read();l=struct.unpack_from('<I',data,12)[0];d=json.loads(data[20:20+l]);assert len(data)==struct.unpack_from('<I',data,8)[0];print(f,len(d['nodes']))
