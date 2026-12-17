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
const cy=(r,l,x,y,z)=>'cyl('+[r,l]+',axis=y,at=('+[x,y,z]+'))'
const L=-92,R=348,r=40/Math.PI,A=Z-35,B=A+r,blue='0.12,0.32,0.49'
const write=(n,v,k)=>n+' = '+v+col(k)+'\n'
let fix='units("mm")\n',mov='',out={}
function part(n,v,k,move=false,stl=false){
 if(move)mov+=write('Slide_'+n,v,k);else fix+=write(n,v,k)
 if(stl)out[n]=v
}
let beam=b(380,20,20,128,-38,Z-31),rail=b(400,12,8,128,-38,Z-17)
for(let x=-47;x<=303;x+=25){
 rail+=cut(c(1.8,10,x,-38,Z-17))+cut(c(3.1,5,x,-38,Z-14.8))
 beam+=cut(c(1.3,10,x,-38,Z-25))
 part('RailBolt'+(x+47),c(1.29,9,x,-38,Z-21.8)+add(c(2.8,3,x,-38,Z-15.8)),black)
}
for(let side of [-1,1]){
 let X=128+220*side,P=128+176*side,m=side<0
 let base=b(66,58,5,128+202*side,-43,2.5)+rnd(4)+add(b(28,33,Z-44,P,-41.5,(Z-38)/2))+add(b(62,4,Z-10,128+204*side,-59,(Z-10)/2))
 for(let y of [-62,-24])base+=cut(c(2.3,8,128+226*side,y,2.5))
 let motor=cy(18.5,22,X,-46,A+7)
 if(m){
 base+=cut(cy(6.6,8,X,-59,A))
 for(let j=0;j<6;j++){
 let x=X+15.5*Math.sin(j*Math.PI/3),z=A+7+15.5*Math.cos(j*Math.PI/3)
 base+=cut(cy(1.75,7,x,-59,z))+cut(cy(3.05,2.5,x,-60.25,z));motor+=cut(cy(1.4,6,x,-55,z))
 part('MotorBolt'+j,cy(1.39,6,x,-56,z)+add(cy(2.75,1.7,x,-59.85,z)),metal)
 }
 part('Gear37',motor,metal);part('BLDC3650',cy(17.85,50,X,-10,A+7),black)
 part('MotorCap',cy(16,3,X,16.5,A+7),blue)
 part('Output',cy(3,12,X,-63,A),metal)
 }else{
 base+=cut(b(9,8,5.3,X,-59,A))
 part('Axle',cy(2.5,17,X,-62.5,A)+add(cy(4,2,X,-72,A)),metal)
 part('Nut',cy(4.5,3,X,-55.5,A)+cut(cy(2.51,5,X,-55.5,A)),black)
 }
 for(let x of [P-7,P+7]){
 base+=cut(c(2.2,Z-38,x,-38,(Z-41)/2))+cut(c(4,Z-45,x,-38,(Z-49)/2))
 beam+=cut(c(1.7,9,x,-38,Z-37))
 part('FootBolt'+(x+100),c(1.69,12,x,-38,Z-43)+add(c(3.5,3,x,-38,Z-50.5)),metal)
 }
 part(m?'MotorStand':'IdlerStand',base,blue,false,true)
 part(m?'GT2_40T':'Idler40',cy(r-.7,7.8,X,-65,A)+add(cy(14,1,X,-69.3,A))+cut(cy(m?3.03:2.52,12,X,-65,A)),mint)
}
part('Crossbeam',beam,metal);part('MGN12',rail,black)
let loop=rr=>b(440,6,2*rr,128,-65,A)+add(cy(rr,6,L,-65,A))+add(cy(rr,6,R,-65,A))
part('GT2_960',loop(r+.7)+cut('('+loop(r-.7)+' | scale(1,1.1,1) | move(0,6.5,0))'),black)
let block=b(45.4,27,10,0,-38,Z-13)+cut(b(48,12.2,7,0,-38,Z-16.3))
let seat=b(40,58,8,0,-49,Z-4)+rnd(3)+add(b(28,14,Z-B-1.2,0,-65,(Z- B-1.2)/2+B+.7))
let jaw=b(28,14,5,0,-65,B-3.2)
for(let x of [-10,10]){
 for(let y of [-48,-28]){
 block+=cut(c(1.3,5,x,y,Z-9.8));seat+=cut(c(1.7,10,x,y,Z-4))+cut(c(3.1,4,x,y,Z-1.5))
 part('GuideBolt'+(x+20)+'_'+(-y),c(1.28,8,x,y,Z-7.5)+add(c(2.75,3,x,y,Z-2)),metal,true)
 }
 for(let y of [-70,-60]){
 jaw+=cut(c(1.3,7,x,y,B-3.2));seat+=cut(c(1.05,28,x,y,Z-12))
 part('ClampBolt'+(x+20)+'_'+(-y),c(1.04,14,x,y,B+1.3)+add(c(1.95,2,x,y,B-6.7)),metal,true)
 }
}
let tube=b(10,320,15,0,105,Z+7.5)+cut(b(7,324,12,0,105,Z+7.5))
for(let y of [-48,-28]){
 tube+=cut(c(2.15,18,0,y,Z+7.5));seat+=cut(c(1.7,7,0,y,Z-3))
 part('TubeBolt'+(-y),c(1.69,20,0,y,Z+5)+add(c(3.5,3,0,y,Z+16.5)),black,true)
}
part('Block',block,black,true);part('Saddle',seat,orange,true,true);part('Jaw',jaw,blue,true,true)
part('Aluminium',tube,orange,true)
for(let j=0;j<2;j++)part('Lip'+j,b(2,135,15,-6,62.5+135*j,Z+7.5),mint,true,true)
let bed=write('EffectiveArea',b(256,256,8,128,128,H-4)+rnd(3),'0.48,0.40,0.29')
const pose=x=>fix+mov.trim().split('\n').map(l=>l+' | move('+x+',0,0)').join('\n')+'\n'
run('Linear',pose(128),'glb png step')
for(let [n,x] of [['Park',282],['Sweep',128],['Finish',-26]])run(n,pose(x)+bed,'glb png','top')
for(let [n,v] of Object.entries(out))run(n,'units("mm")\nItem = '+v+' | align_z0(0)\n','stl')
function run(name,src,formats,view='iso'){
 let s=eng.createSession(); save(name+'.sculta',src)
 try{let o=s.eval(src,{strict:true});save(name+'.log',JSON.stringify([o,s.lint({includeRawBox:false})]))
 for(let f of formats.split(' '))save(name+'.'+f,f=='png'?s.exportScenePngBytes(900,view):f=='stl'?s.exportBytes(f):s.exportSceneBytes(f))
 console.log(name,'OK')}finally{s.free()}
}


