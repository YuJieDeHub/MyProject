import fs from 'node:fs'
import {loadSculta} from '../../lib/index.mjs'
process.chdir(new URL('.',import.meta.url).pathname.replace(/^\/(.:)/,'$1'))
const H=Number(process.argv[2]||75), gap=Number(process.argv[3]||2)
const h=H+gap-44.5,t=h+26.8,Z=H+gap
if(h<9)throw Error("Raise the printer or redesign tower")
const eng=await loadSculta(),save=fs.writeFileSync
const b=(x,y,z,X,Y,Z)=>'box('+[x,y,z]+',at=('+[X,Y,Z]+'))',c=(r,l,x,y,z)=>'cyl('+[r,l]+',at=('+[x,y,z]+'))'
const add=x=>' | add('+x+')',cut=x=>' | cut('+x+')',rnd=r=>' | bevel(vertical,'+r+',segs=4)',col=s=>' | color('+s+')'
const black='0.13,0.17,0.22',metal='0.65,0.72,0.78',mint='0.03,0.67,0.59',white='0.85,0.89,0.92',orange='1,0.46,0.08'
let tower=b(56,84,5,0,10,2.5)+rnd(7)+add(b(32,63,t-4,0,10.45,(t+4)/2)+rnd(4))+cut(b(21.8,42.2,t,0,10.45,t/2+6))+cut(b(8,16,t,0,-16,t/2+9))
let servo=b(20,40.9,35,0,10.45,h+17.5)+rnd(1.5)+add(b(20,54,2.6,0,10.45,t+1.3))+add(c(9.8,3,0,0,h+35.5))
let screws='',i=0
for(let x of [-5,5])for(let y of [-14.05,34.95]){
 tower+=cut(c(1.25,14,x,y,t-6));servo+=cut(c(1.8,5,x,y,t+1))
 screws+='Ear_ST3_'+(++i)+' = '+c(1.25,12,x,y,t-3.4)+add(c(2.75,2.2,x,y,t+3.7))+cut(b(3.5,.8,1.4,x,y,t+4.6))+col(metal)+'\n'
}
for(let x of [-21,21])for(let y of [-20,40])tower+=cut(c(2.3,8,x,y,2.5))
let arm='extrude2d([(0,-12),(24,-12),(226,-12),(231,-20),(237,-20),(239,-18),(239,4),(236,7),(24,12),(0,12)],0,8)'+add(c(12,8,0,0,4))+cut(c(3.5,12,0,0,4))
for(let j=0;j<7;j++)arm+=cut(b(23,14-j*.8,12,35+j*28,-.3-j*.33,4)+rnd(3))
arm+=add(b(208,3,4.5,124,-10.4,9.75)+rnd(1))
let horn=c(10,3,0,0,Z-1.5)+add(c(5,4,0,0,Z-4.0))+cut(c(3.04,10,0,0,Z-3))+add(c(3.5,1,0,0,Z-.5))+cut(c(1.6,3,0,0,Z-.5))
let moving=''
for(let [x,y] of [[7,0],[-7,0],[0,7],[0,-7]]){
 arm+=cut(c(1.7,12,x,y,4));horn+=cut(c(1.5,5,x,y,Z-1.5))
 moving+='M3x10_'+(++i)+' = '+c(1.49,10,x,y,Z+3)+add(c(2.7,3,x,y,Z+9.5))+cut('cyl(1.45,2,segs=6,at=('+[x,y,Z+10.3]+'))')+col(black)+'\n'
}
const base='units("mm")\nTower = '+tower+col(white)+'\n'
const fixed=base+'MG996R = '+servo+cut(c(1.56,5,0,0,h+37))+col(black)+'\n'+screws+
'Spline = '+c(2.95,5.7,0,0,h+39.85)+cut(c(1.56,8,0,0,h+40))+col(metal)+'\nCenterBolt = '+c(1.49,8,0,0,Z-4)+add(c(3.1,2.5,0,0,Z+1.25))+col(metal)+'\n'+
'MountTape = '+b(1,20,16,-16.5,10,22)+col(black)+'\nESP32C3_SuperMini = '+b(1.6,22.5,18,-17.8,10,22)+col('0.08,0.31,0.36')+'\nUSB_C = '+b(3.2,7,9,-20.2,1,22)+col(metal)+'\nMCU = '+b(1.4,5,5,-19.3,12,22)+col(black)+'\n'
const mobile='Sweep = '+arm+' | move(0,0,'+Z+')'+col(orange)+'\nHorn25T = '+horn+col(mint)+'\n'+moving
const pose=a=>fixed+mobile.trim().split('\n').map(l=>l+' | rot(0,0,'+a+')').join('\n')+'\n'
const bed='BedReference = '+b(256,256,9,174,143,H-5.5)+rnd(4)+col(black)+'\nPrintArea = '+b(256,256,1,174,143,H-.5)+rnd(4)+col('0.53,0.43,0.28')+'\nTarget = '+b(60,60,.2,149,80,H+.1)+rnd(4)+col(mint)+'\n'
function run(name,src,formats,view='iso'){
 let s=eng.createSession(); save(name+'.sculta',src)
 try{let o=s.eval(src,{strict:true});save(name+'.log',JSON.stringify([o,s.lint({includeRawBox:false})]))
 for(let f of formats.split(' '))save(name+'.'+f,f=='png'?s.exportScenePngBytes(900,view):f=='stl'?s.exportBytes(f):s.exportSceneBytes(f))
 console.log(name,'OK')}finally{s.free()}
}
run('03_TestFit','units("mm")\nGauge = '+tower+' | intersect('+b(40,70,5,0,10,t-2)+') | move(0,0,'+(4.5-t)+')\n','stl')
run('04_Shim1mm','units("mm")\nShim = '+tower+' | intersect('+b(60,90,2,0,10,0)+')\n','stl')
run('01_Tower',base,'stl')
run('02_Sweep','units("mm")\nSweep = '+arm+col(orange)+'\n','stl')
run('A1Sweep',pose(18),'glb png step')
run('Park',pose(90)+bed,'glb png','top')
run('Work',pose(30)+bed,'glb png','top')
run('End',pose(-6)+bed,'glb png','top')
run('Drive',fixed+mobile.replace(arm,arm+' | intersect('+b(52,40,28,10,0,5)+')'),'png')

