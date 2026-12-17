p='build.mjs'
s=open(p).read().replace('t+3.6','t+3.7').replace('Z+9.4','Z+9.5').replace('2.99,5.7','2.95,5.7').replace('cut(c(1.5,8,0,0,h+40))','cut(c(1.56,8,0,0,h+40))').replace("servo+col(black)","servo+cut(c(1.56,5,0,0,h+37))+col(black)").replace('1.49,7,0,0,Z-5.3','1.49,6,0,0,Z-5.3').replace('2.75,2.5,0,0,Z-.65','2.75,2.5,0,0,Z-1.05').replace('cut(c(3,10,0,0,Z-3))','cut(c(3.04,10,0,0,Z-3))+cut(c(3.3,3,0,0,Z-.8))')
s=s.replace('1.24,12','1.25,12').replace("let horn=", """arm+=add(b(208,3,4.5,124,-10.4,9.75)+rnd(1))
let horn=""")
s=s.replace("run('01_Tower'", """run('03_TestFit','units("mm")\\nGauge = '+tower+' | intersect('+b(40,70,5,0,10,t-2)+') | move(0,0,'+(4.5-t)+')\\n','stl')
run('04_Shim1mm','units("mm")\\nShim = '+tower+' | intersect('+b(60,90,2,0,10,0)+')\\n','stl')
run('01_Tower'""")
s+="""run('Drive',fixed+mobile.replace(arm,arm+' | intersect('+b(52,40,28,10,0,5)+')'),'png')
"""
open(p,'w').write(s)
