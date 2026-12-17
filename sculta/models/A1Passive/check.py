import json,glob
from PIL import Image
for f in glob.glob('*.log'):
 a,b=json.load(open(f))
 v=a['parts']['Bar']
 print(f,v['components'],v['volume']*.00124,str(b['findings'])[:220])
a=Image.new('RGB',(1200,400),'white')
for i,n in enumerate(['Push150','Start','Push']):a.paste(Image.open(n+'.png').resize((400,400)),(i*400,0))
a.save('check.png')
