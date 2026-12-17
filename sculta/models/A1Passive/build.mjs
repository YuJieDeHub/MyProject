import fs from 'node:fs'
import {loadSculta} from '../../lib/index.mjs'
process.chdir(new URL('.',import.meta.url).pathname.replace(/^\/(.:)/,'$1'))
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


const units='units("mm")\n'
function bar(w){
 const n=2*Math.round(w/46),d=(w-3)/n
 let a=b(w,16,4,0,8,2)+rnd(1.4)
 for(let i=0;i<n;i++){
  let x=-w/2+1.5+d*i
  for(let k=0;k<2;k++){
   let pts=[[0,1.45],[d-2.6,1.45],[0,13.0]].map(([u,v])=>[x+(k?d-u:u),i%2?16-(k?16-v:v):(k?16-v:v)])
   if(i%2)pts.reverse()
   a+=cut('extrude2d('+JSON.stringify(pts.map(([u,v])=>'('+[u,v]+')')).replaceAll('"','')+',-1,5)')
  }
 }
 a+=add(b(36,1.6,19,0,15.2,12.5))
 for(let x of [-16,0,16])a+=add('extrude2d([(0.4,3.6),(14.8,3.6),(14.8,21.8),(13.7,21.8),(0.4,5)],-0.8,0.8) | rot(90,0,90) | move('+x+',0,0)')
 return a
}
for(let w of [70,150,232])run('Push'+w,units+'Bar = '+bar(w)+col(orange)+'\n','stl step png glb')
function scene(t){
 const part=(n,v,k)=>n+' = '+v+col(k)+'\n'
 const f=Math.min(195,207-t),y=248-t
 let src=units+part('Plate',b(256,256,7,128,128,-3.5)+rnd(5),'0.39,0.34,0.29')+part('Bar',bar(150)+' | move(128,'+f+',0)',orange)
 src+=part('HeadRef',b(50,50,36,128,y,30)+rnd(5),white)+part('NozzleRef','cone(0.5,3.2,6,at=(128,'+y+',9))',metal)
 for(let x of [85,171])src+=part('Part'+x,b(40,40,16,x,Math.min(126,f-20),8)+rnd(6)+cut(c(11,20,x,Math.min(126,f-20),8)),mint)
 return src
}
for(let [name,t] of [['Start',0],['Push',110],['Edge',190]])run(name,scene(t),'png glb','top')
run('Trial70',units+'Bar = '+bar(70)+' | move(128,195,0)'+col(orange)+'\nSample = '+b(32,32,12,128,125,6)+rnd(5)+cut(c(11,16,128,125,6))+col(mint)+'\n','3mf png','top')
