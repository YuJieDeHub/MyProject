from PIL import Image
for f in ['front','side','cup','palm','top','lower']:
 im=Image.frombytes('RGBA',(1140,1140),open(f+'.raw','rb').read())
 bg=Image.new('RGB',im.size,'#cad3df')
 bg.paste(im,mask=im.getchannel('A'))
 bg.resize((520,520),Image.Resampling.LANCZOS).save(f+'.png')


