from pathlib import Path
src=Path('../A1Rack')
s=(src/'build.mjs').read_text(encoding='utf-8-sig')
s=s.replace('let y=-16+28*j','if(j>=3 && j<=5)continue\n let y=-16+28*j')
s=s.replace("put('Arm',arm,orange,true);print.Arm=arm+rz(45)", """// Two flush laps. The shoulders get 0.25 mm relief, the mating plane bears directly.
let root=arm+' | intersect('+b(24,180,20,0,36,85.5)+')'+cut(b(20,50,10,0,110.75,90.5))
let tip=arm+' | intersect('+b(24,180,20,0,176,85.5)+')'+cut(b(20,50,10,0,101.25,80.5))
for(let y of [94,118]){
 root+=cut(c(1.27,11,0,y,82))
 tip+=cut(c(1.7,12,0,y,89))+cut(c(3.15,5,0,y,92.1))
 put('LapBolt'+y,c(1.24,10,0,y,84.6)+add(c(2.75,3,0,y,91.1))+cut('cyl(1.44,2,segs=6,at=(0,'+y+',92))'),black,true)
}
put('ArmRoot',root,orange,true);put('ArmTip',tip,'0.96,0.32,0.05',true)
print.ArmRoot=root;print.ArmTip=tip+' | rot(0,180,0)'
""")
s=s.replace("&&!l.startsWith('Slide_Arm')","&&!l.startsWith('Slide_Arm')&&!l.startsWith('Slide_LapBolt')")
s+="""
function plate(n,items){
 let code=unit
 for(let [i,[key,x,y,angle=0]] of items.entries()){
  code+=key+'_'+(i+1)+' = '+print[key]+rz(angle)+' | align(x,center,'+x+') | align(y,center,'+y+') | align_z0(0)'+col(key.startsWith('Arm')?orange:key==='Rack'?mint:blue)+'\\n'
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
run('Joint',unit+'Root = '+sampleA+col(orange)+'\\nTip = '+sampleB+mv(0,0,21)+col('0.96,0.32,0.05')+'\\n'+moving.split('\\n').filter(l=>l.startsWith('LapBolt')).map(l=>l+mv(0,0,39)).join('\\n')+'\\n','png glb')
"""
Path('build.mjs').write_text(s)
v=(src/'verify.py').read_text().replace("bbox(n,'Slide_Arm'),bbox(n,'Slide_Arm')","bbox(n,'Slide_ArmRoot'),bbox(n,'Slide_ArmTip')").replace("'Slide_Arm'","'Slide_ArmRoot'").replace("bbox('Mid','Slide_ArmRoot')[3]","bbox('Mid','Slide_ArmTip')[3]")
Path('verify.py').write_text(v)
