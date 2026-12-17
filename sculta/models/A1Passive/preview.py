from pathlib import Path
import base64,json,struct,glob
s=Path('../A1Linear/viewer.txt').read_text(encoding='utf-8-sig')
s=s[:s.index('<small>')]+'''<small>A1　/　03　机构原理</small><h2>随盘推条　<span id="ang"></span></h2>
<canvas id="view"></canvas><input id="slider" type="range" min="0" max="190" value="0">
<button id="park">初始</button> <button id="work">接触工件</button> <button id="end">移到前缘</button> <button id="topview">俯视</button> <button id="detail">受力位置</button>
<p>拖动滑条查看热床后移。白色为假设的接触面，橙色为推条，绿色为工件。<strong>仅模拟平移到前缘，未验证实际接触或落料。</strong>拖动画面旋转，滚轮缩放。不能用于控制打印机。</p>
'''+s[s.index('<script>'):]
s=s.replace('v.x+=angles.x','v.y+=angles.x').replace('yaw=-.45,pitch=.93','yaw=-.44,pitch=.86').replace('zoom*3.55','zoom*3.9').replace('[-.09,-.04,.043]:[.128,.09,.057]','[.128,.212,.014]:[.128,.128+slider.value*.0005,.01]').replace("'X = '+(275-slider.value)+' mm'","['准备','推条移动','推件至前缘'][slider.value<12?0:slider.value<61?1:2]").replace('n.startsWith("Slide_")?-slider.value/1000:0','(n=="Plate"?+slider.value:n=="Bar"?Math.min(12,+slider.value):n.startsWith("Part")?Math.min(61,+slider.value):0)/1000').replace('[0,154,308]','[0,61,190]').replace('zoom=1.08','zoom=1.01').replace('zoom=3.8;yaw=.64;pitch=.55','zoom=3.6;yaw=1.3;pitch=.26')
Path('A1Passive.html').write_text(s.replace('DATAHERE',base64.b64encode(Path('Start.glb').read_bytes()).decode()),encoding='utf8')
Path('check.js').write_text(s.split('<script>')[1].split('</script>')[0],encoding='utf8')
import numpy as np
for w in [70,150,232]:
 f='Push'+str(w)
 a,b=json.load(open(f+'.log'))
 assert b['clean'] and a['parts']['Bar']['watertight'] and a['parts']['Bar']['components']==1
 t=np.fromfile(f+'.stl',dtype='3f4,(3,3)f4,u2',offset=84)['f1'].reshape(-1,3)
 print(f,t.min(0),t.max(0))
 assert np.allclose(t.max(0)-t.min(0),[w,16,22])
