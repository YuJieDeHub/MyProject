import json,glob
from PIL import Image
for f in glob.glob('*.log'):
 a,b=json.load(open(f))
 print(f,len(a['parts']),[i['part'] for i in b['findings'] if i['code']=='PART_INTERSECTION'],[(k,v['components']) for k,v in a['parts'].items() if v['components']>1])
 if len(a['parts'])==1:print(a['parts']['Item']['volume'],b['findings'][:1])
a=Image.new('RGB',(1200,400),'white')
for i,n in enumerate(['A1Rack','Park','End']):a.paste(Image.open(n+'.png').resize((400,400)),(i*400,0))
a.save('check.png')
