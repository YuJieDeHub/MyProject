from pathlib import Path
p=Path('viewer.txt')
s=p.read_text(encoding='utf8').replace('uniform vec3 center,angles','uniform vec3 offset,center,angles').replace('vec3 v=p.xzy','vec3 v=(p+offset).xzy').replace(',o.name]',',o.name,o.translation||[0,0,0]]').replace('[v,i,c,n] of parts){','[v,i,c,n,tr] of parts){g.uniform3fv(U("offset"),tr);')
p.write_text(s,encoding='utf8')
p=Path('verify.py')
s=p.read_text().replace(" m=next(n['mesh'] for n in d['nodes'] if n['name']==name)"," node=next(n for n in d['nodes'] if n['name']==name)\n m=node['mesh']\n tx,ty,tz=node.get('translation',[0,0,0])").replace("a['min'][0],a['max'][0],-a['max'][2],-a['min'][2],a['min'][1],a['max'][1]","a['min'][0]+tx,a['max'][0]+tx,-a['max'][2]-tz,-a['min'][2]-tz,a['min'][1]+ty,a['max'][1]+ty")
p.write_text(s)
