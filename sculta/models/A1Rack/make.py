from pathlib import Path
v=Path('../A1Linear/viewer.txt').read_text(encoding='utf-8-sig')
v=v[:v.index('<small>')]+'''<small>A1　/　04　独立驱动</small><h2>齿条推铲　<span id="ang"></span></h2>
<canvas id="view"></canvas><input id="slider" type="range" min="0" max="308" value="154" step="0.1">
<button id="park">右侧停车</button> <button id="work">中间</button> <button id="end">左侧出料</button> <button id="topview">俯视</button> <button id="detail">跟随齿轮</button>
<p>拖动滑条查看联动，拖动画面旋转，滚轮缩放。<strong>绿色为齿条，橙色为推杆和小齿轮。</strong>棕色仅代表打印区。展示名义刚体运动，不模拟受力、挠度或整机干涉。</p>
'''+v[v.index('<script>'):]
v=v.replace('uniform vec3 offset,center,angles','uniform vec3 spin,offset,center,angles').replace('v.x+=angles.x;','v.xy=spin.xy+rot(spin.z)*(v.xy-spin.xy);m.xy=rot(spin.z)*m.xy;v.x+=angles.x;')
v=v.replace('[-.09,-.04,.043]','[.282-slider.value/1000,-.067,.061]').replace('275-slider','274-slider').replace('zoom=3.8;yaw=.64;pitch=.55','zoom=5.3;yaw=.14;pitch=-.80')
v=v.replace('g.bindVertexArray(v);g.uniform3fv',"""let gear=n==='Slide_Pinion'||n==='Slide_Dshaft',roll=n.startsWith('Slide_Roller'),i=['Slide_Roller1','Slide_Roller3','Slide_Roller5','Slide_Roller7'].indexOf(n)
g.uniform3f(U('spin'),gear?.282:(i<2?.233:.331),gear?-.068972395:(i%2?-.0238:-.0562),gear?-slider.value*Math.PI/40:roll?(i%2?1:-1)*slider.value/5:0);g.bindVertexArray(v);g.uniform3fv""")
Path('viewer.txt').write_text(v,encoding='utf8')
s=Path('../A1Linear/verify.py').read_text().replace('A1Linear','A1Rack').replace("'Sweep'","'Mid'").replace("'Finish'","'End'").replace('Slide_Lip0','Slide_Arm').replace('Slide_Lip1','Slide_Arm')
Path('verify.py').write_text(s)
