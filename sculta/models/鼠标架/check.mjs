import {readFileSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
const read=f=>readFileSync(f,'utf8')
const s=read('rack.sculta'), m=read('mouse.txt')
function check(dx,angle,lift){
 const move='rot(0,'+angle+',0) | move('+dx+',-0.02,'+(0.03+lift)+')'
 const log=execFileSync(process.execPath,['../../bin/sculta.mjs','eval','--strict','--scene'],{input:s+m.replaceAll('move(0,-0.02,0.03)',move),encoding:'utf8'})
 console.log(dx,angle,lift,log.match(/rack, mouse\): (\w+)/)[1])
}
for(const lift of [0,5,15,30,45,60,80]) check(0,0,lift)
for(const dx of [-2,-1,1,2])check(dx,0,0)
for(const a of [-5,-3,-2,2,3,5]){
 const t=Math.abs(a)*Math.PI/180
 const lift=(23.763+8.745*.74)*Math.sin(t)+0.05
 check(0,a,lift)
}
