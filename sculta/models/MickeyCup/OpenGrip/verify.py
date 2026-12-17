import numpy as np
from PIL import Image
v=np.fromfile('OpenGrip.stl',dtype=[('n','3f'),('v','3f',(3,)),('s','u2')],offset=84)['v'].reshape(-1,3)
x,y,z=v.T
r=np.hypot(x,y)
for h in [0,118]:
 p=v[abs(z-h)<.01]
 print(h,len(p),p.min(0),p.max(0))
print('hand hole radius',r[z>75].min(),'base hole radius',np.hypot(x+6,y+10)[z<15].min())
for rad in [31,34,36,37]:
 t=np.arctan2(y,x)
 m=(abs(r-rad)<.48)&(abs(z-118)<.05)
 print('support',rad,np.count_nonzero(np.histogram(t[m],bins=36,range=(-np.pi,np.pi))[0]))
bg=Image.new('RGB',(1040,520),'#cad3df')
for i,f in enumerate(('palm','cup')): bg.paste(Image.open(f+'.png'),(i*520,0))
bg.save('compare.png')
