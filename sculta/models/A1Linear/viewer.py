from pathlib import Path
import base64,json,struct,glob
s=Path('../A1Sweep/viewer.txt').read_text(encoding='utf-8-sig')
s=s.replace('单臂推铲','直线推铲').replace('01 &','02 &').replace('max="96" value="60"','max="308" value="154"')
s=s[:s.index('<p>')]+'<p>拖动滑条模拟右侧停放至左侧出料，拖动画面旋转，滚轮缩放。<strong>棕色为 256 × 256 mm 有效区，绿色为推面。</strong>仅演示直线行程，未模拟打印机干涉、带轮转动及模型脱落。</p>\n'+s[s.index('<script>'):]
s=s.replace('v.xy=rot(angles.x)*v.xy;m.xy=rot(angles.x)*m.xy;','v.x+=angles.x;').replace('/^(M3x10|Horn25T|Sweep|CenterBolt|Spline)/.test(n)?-slider.value*Math.PI/180','n.startsWith("Slide_")?-slider.value/1000').replace('[0,60,96]','[0,154,308]').replace('[0,.01,.05]','[-.09,-.04,.043]').replace('[.135,.12,.057]','[.128,.09,.057]').replace('zoom*4.25','zoom*3.55').replace('zoom=1.26','zoom=1.08').replace("(90-slider.value)+'°'","'X = '+(275-slider.value)+' mm'").replace('yaw=-.81','yaw=.64')
Path('viewer.txt').write_text(s,encoding='utf8')
