import json,glob
for f in glob.glob('*.log'):
 a,b=json.load(open(f))
 print(f,len(a['parts']),[(v['code'],v['part']) for v in b['findings']][:12])
 assert all(v['watertight'] and v['components']==1 for v in a['parts'].values())
from PIL import Image
a=Image.new('RGB',(1200,400),'white')
for i,n in enumerate(['Linear','Park','Finish']):a.paste(Image.open(n+'.png').resize((400,400)),(i*400,0))
a.save('check.png')
