from pathlib import Path
p=Path('build.mjs')
s=p.read_text()
s=s.replace("put('Dshaft',dshaft(1.5,1,10,59)+mv(0,Y,0),metal,true)","")
s=s.replace("return fixed+moving","return fixed+'Slide_Dshaft = '+dshaft(1.5,1,10,59)+rz((x-128)/R/rad)+mv(x,Y,q)+col(metal)+'\\n'+moving")
s=s.replace("'pipe(5,1.5,4)'","'pipe(5,1.7,3.7)'").replace("'pipe(2.45,1.6,3)'","'pipe(2.6,1.65,3)'")
s=s.replace("let arm=b","""print.Roller='pipe(5,1.7,3.7)'
print.Bush='pipe(2.6,1.65,3)'
let arm=b""")
s=s.replace("for(let [n,v] of Object.entries(print))", """print.TrackTest=rail+' | intersect('+b(64,40,22,110,-40,62)+') | rot(180,0,0)'
print.RackTest=strip+' | intersect('+b(64,16,10,110,-55,57)+')'
for(let [n,v] of Object.entries(print))""")
s=s.replace("print.Sled=sled+' | rot(180,0,0)'","print.Sled=sled+' | rot(180,0,0)'")
s+="""run('Drive',pose(128).split('\\n').filter(l=>l.startsWith('Slide_')&&!l.startsWith('Slide_Arm')).reduce((s,l)=>s+l+' | move(-128,40,-65) | rot(150,0,-15)\\n',unit),'png glb')
"""
p.write_text(s)
