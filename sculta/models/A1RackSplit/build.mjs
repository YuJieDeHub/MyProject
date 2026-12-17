import fs from 'node:fs'
import {loadSculta} from '../../lib/index.mjs'
process.chdir(new URL('.',import.meta.url).pathname.replace(/^\/(.:)/,'$1'))
const H=Number(process.argv[2]||75), gap=Number(process.argv[3]||3)
const h=H+gap-44.5,t=h+26.8,Z=H+gap
if(h<9)throw Error("Raise the printer or redesign tower")
const eng=await loadSculta(),save=fs.writeFileSync
const b=(x,y,z,X,Y,Z)=>'box('+[x,y,z]+',at=('+[X,Y,Z]+'))',c=(r,l,x,y,z)=>'cyl('+[r,l]+',at=('+[x,y,z]+'))'
const add=x=>' | add('+x+')',cut=x=>' | cut('+x+')',rnd=r=>' | bevel(vertical,'+r+',segs=4)',col=s=>' | color('+s+')'
const black='0.13,0.17,0.22',metal='0.65,0.72,0.78',mint='0.03,0.67,0.59',white='0.85,0.89,0.92',orange='1,0.46,0.08'
function run(name,src,formats,view='iso'){
 let s=eng.createSession(); save(name+'.sculta',src)
 try{let o=s.eval(src,{strict:true});save(name+'.log',JSON.stringify([o,s.lint({includeRawBox:false})]))
 for(let f of formats.split(' '))save(name+'.'+f,f=='png'?s.exportScenePngBytes(900,view):f=='stl'?s.exportBytes(f):s.exportSceneBytes(f))
 console.log(name,'OK')}finally{s.free()}
}



const unit='units("mm")\n',blue='0.12,0.32,0.49',pi=Math.PI,rad=pi/180,ang=20*rad,p=4,R=40/pi,m=p/pi,Y=-56-R-.24,q=Z-78
const fmt=x=>+x.toFixed(6),poly=(v,a,b)=>'extrude2d(['+v.map(([x,y])=>'('+fmt(x)+','+fmt(y)+')').join(',')+'],'+a+','+b+')'
const mv=(x,y,z)=>' | move('+[x,y,z]+')',rz=a=>' | rot(0,0,'+a+')'
let fixed=unit,moving='',print={},idx=0
function put(name,v,color,dynamic=false){let k=name+' = '+v+col(color)+'\n';if(dynamic)moving+=k;else fixed+=k}
function bolt(x,y,z,l,rr=1.45,head=2.75,up=false){
 put('Screw'+(++idx),c(rr,l,x,y,z+l/2)+add(c(head,2,x,y,up?z+l+1:z-1)),metal,true)
}
const rack=[[0,-51],[0,-54.4]]
for(let j=0;j<55;j++){
 let x=2+j*p
 for(let [s,a] of [[-1,-1.6],[-1,1.2],[1,1.2],[1,-1.6]])rack.push([x+s*(.91-a*Math.tan(ang)),-56-a])
}
rack.push([220,-54.4],[220,-51])
let rail=b(220,22,15,110,-40,62.5)+cut(b(222,10.5,3,110,-40,55.5))
let strip=poly(rack,55,60)
for(let [j,x] of [-92,128].entries()){
 put('Track'+j,rail+mv(x,0,q),blue)
 put('Rack'+j,strip+mv(x,0,q),mint)
}
print.Track=rail+' | rot(180,0,0)';print.Rack=strip
let foot=b(52,54,5,0,-40,2.5)+rnd(5)+add(b(46,10,53+q,0,-40,(60+q)/2))
for(let u of [-1,1]){
 foot+=cut(c(2.3,8,0,-40+u*19,2.5))
 for(let s of [-1,1])foot+=add(b(5,32,7,16*s,-40,7.5))
}
foot+=cut(b(29,15,28,0,-40,31)+rnd(3))
print.Stand=foot
for(let [j,x] of [-66,128,322].entries())put('Stand'+j,foot+mv(x,0,0),blue)
let sled=b(118,48,8,0,-40,74)+rnd(4)+add(b(26,26,8,0,Y+3,74)+rnd(4))+add(b(19,17,12,0,Y,67)+rnd(2))
sled+=cut(b(12.5,10.55,22,0,Y,75))+cut(c(2.8,6,0,Y,62))
for(let x of [-4.5,4.5])sled+=cut(c(.95,6,x,Y,62))+cut(c(1.8,2.2,x,Y,61.6))
for(let u of [-1,1]){
 let x=u*49
 for(let s of [-1,1]){
 let y=-40+16.2*s
 sled+=cut(c(1.27,9,x,y,73.5))
 put('Roller'+(++idx),'pipe(5,1.7,3.7)'+mv(x,y,65),metal,true)
 put('Bush'+idx,'pipe(2.6,1.65,3)'+mv(x,y,68.5),black,true)
 bolt(x,y,63,14,1.24,2.45)
 }
 let xx=30*u
 sled+=add(b(10,4,22,xx,-61.8,61))+add(b(10,17,4.7,xx,-55.3,52.35))
}
print.Roller='pipe(5,1.7,3.7)'
print.Bush='pipe(2.6,1.65,3)'
let arm=b(16,316,15,0,106,85.5)+rnd(2)
for(let j=0;j<10;j++){
 if(j>=3 && j<=5)continue
 let y=-16+28*j
 for(let k=0;k<2;k++){
 let pts=[[-6,0],[6,0],[-6,22]].map(([a,v])=>[k?-a:a,y+(k?25-v:v)])
 arm+=cut(poly(pts,76,95))
 }
}
for(let y of [-45,-27]){
 arm+=cut(c(1.72,18,0,y,85.5))+cut(c(3.15,11,0,y,89.5))
 sled+=cut(c(1.27,7,0,y,75.5))
 bolt(0,y,72,12,1.24,2.7,true)
}
// Two flush laps. The shoulders get 0.25 mm relief, the mating plane bears directly.
let root=arm+' | intersect('+b(24,180,20,0,36,85.5)+')'+cut(b(20,50,10,0,110.75,90.5))
let tip=arm+' | intersect('+b(24,180,20,0,176,85.5)+')'+cut(b(20,50,10,0,101.25,80.5))
for(let y of [94,118]){
 root+=cut(c(1.27,11,0,y,82))
 tip+=cut(c(1.7,12,0,y,89))+cut(c(3.15,5,0,y,92.1))
 put('LapBolt'+y,c(1.24,10,0,y,84.6)+add(c(2.75,3,0,y,91.1))+cut('cyl(1.44,2,segs=6,at=(0,'+y+',92))'),black,true)
}
put('ArmRoot',root,orange,true);put('ArmTip',tip,'0.96,0.32,0.05',true)
print.ArmRoot=root;print.ArmTip=tip+' | rot(0,180,0)'

put('Sled',sled,white,true);print.Sled=sled+' | rot(180,0,0)'
let motor=b(12,10,9,0,Y,68.5)
for(let x of [-4.5,4.5]){
 motor+=cut(c(.79,3,x,Y,65))
 put('M16_'+(++idx),c(.76,3,x,Y,64.2)+add(c(1.48,1.35,x,Y,62.025)),metal,true)
}
put('N20gear',motor,'0.82,0.60,0.24',true)
put('N20case',b(12,10,15,0,Y,80.5)+rnd(3),metal,true)
put('N20cap',b(12,10,1.6,0,Y,88.8)+rnd(3),black,true)
let dshaft=(r,f,h,z)=>'('+c(r,h,0,0,z)+cut(b(4,5,h+2,2+f,0,z))+')'

let points=[],rb=R*Math.cos(ang),inv=a=>Math.tan(a)-a
for(let i=0;i<20;i++)for(let s of [-1,1])for(let j=0;j<=8;j++){
 let k=s<0?j:8-j,r=k==0?R-1.25*m:rb+(R+m-rb)*(k-1)/7
 let t=i*pi/10+s*(pi/40+inv(ang)-inv(Math.acos(Math.min(1,rb/r))))
 points.push([r*Math.cos(t),r*Math.sin(t)])
}
let pin=poly(points,55,60)+cut(dshaft(1.56,1.05,8,57))
print.Pinion=pin
save('mesh.json',JSON.stringify({rack,points,Y}))
function pose(x){return fixed+'Slide_Dshaft = '+dshaft(1.5,1,10,59)+rz((x-128)/R/rad)+mv(x,Y,q)+col(metal)+'\n'+moving.trim().split('\n').map(l=>'Slide_'+l+mv(x,0,q)).join('\n')+'\nSlide_Pinion = '+pin+rz((x-128)/R/rad)+mv(x,Y,q)+col(orange)+'\n'}
const stop=b(5,22,6,0,-40,73)
print.Stop=stop
put('StopL',stop+mv(-89.5,0,q),orange)
put('StopR',stop+mv(345.5,0,q),orange)
const bed='Plate = '+b(256,256,7,128,128,H-3.5)+rnd(4)+col('0.50,0.42,0.30')+'\n'
print.TrackTest=rail+' | intersect('+b(64,40,22,110,-40,62)+') | rot(180,0,0)'
print.RackTest=strip+' | intersect('+b(64,16,10,110,-55,57)+')'
for(let [n,v] of Object.entries(print))run(n,unit+'Item = '+v+' | align_z0(0)\n','stl')
run('A1Rack',pose(128),'glb png step')
for(let [name,x] of [['Park',282],['Mid',128],['End',-26]])run(name,pose(x)+bed,'glb png','top')
run('Drive',pose(128).split('\n').filter(l=>l.startsWith('Slide_')&&!l.startsWith('Slide_Arm')&&!l.startsWith('Slide_LapBolt')).reduce((s,l)=>s+l+' | move(-128,40,-65) | rot(150,0,-15)\n',unit),'png glb')
run('FitKit',unit+'Rail = '+print.TrackTest+' | align_z0(0) | move(18,82,0)\nRack = '+print.RackTest+' | align_z0(0) | move(18,152,0)\nPinion = '+pin+' | align_z0(0) | move(112,164,0)\nRoller = '+print.Roller+' | align_z0(0) | move(144,164,0)\nBush = '+print.Bush+' | align_z0(0) | move(161,164,0)\n','3mf png','top')

function plate(n,items){
 let code=unit
 for(let [i,[key,x,y,angle=0]] of items.entries()){
  code+=key+'_'+(i+1)+' = '+print[key]+rz(angle)+' | align(x,center,'+x+') | align(y,center,'+y+') | align_z0(0)'+col(key.startsWith('Arm')?orange:key==='Rack'?mint:blue)+'\n'
 }
 run(n,code,'3mf png','top')
}
plate('Plate1_Long',[['Track',128,42],['Track',128,78],['Rack',128,109],['Rack',128,133],['ArmRoot',128,166,-90],['ArmTip',128,202,-90]])
let small=[['Stand',56,54],['Stand',128,54],['Stand',200,54],['Sled',91,132],['Pinion',198,132],['Stop',194,200],['Stop',215,200]]
for(let i=0;i<4;i++)small.push(['Roller',50+32*i,192],['Bush',50+32*i,216])
plate('Plate2_Base',small)
const sampleA=root+' | intersect('+b(20,54,18,0,100,85.5)+')',sampleB=tip+' | intersect('+b(20,54,18,0,112,85.5)+')'
print.LapA=sampleA;print.LapB=sampleB+' | rot(0,180,0)'
plate('Test_Joint',[['LapA',110,128],['LapB',146,128]])
run('Joint',unit+'Root = '+sampleA+col(orange)+'\nTip = '+sampleB+mv(0,0,21)+col('0.96,0.32,0.05')+'\n'+moving.split('\n').filter(l=>l.startsWith('LapBolt')).map(l=>l+mv(0,0,39)).join('\n')+'\n','png glb')
