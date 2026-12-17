from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED
r=Path('../A1Rack/Readme.md').read_text(encoding='utf-8-sig')
r=r.replace('04 ｜','04 分体版 ｜').replace('推杆已旋转45°，切片排版后复核避让区。','两段推杆按平面朝下排版，尖端段的沉孔朝下。').replace('Arm ×1','ArmRoot ×1，ArmTip ×1').replace('M3×12×2','M3×12×2，接头另用 M3×10×2')
r='''# 标准 A1 分体打印
建议先用 Test_Joint.3mf 试配。正式件只需各打印一份 Plate1_Long.3mf（6件）和 Plate2_Base.3mf（15件）。FitKit.3mf 和接头试片均为选打。3MF 只含几何，不含机器预设和打印指令。Bambu Studio 选择标准 A1、实际板材和耗材，按层打印，保留当前平放方向。检查支撑、擦线、避让区和裙边。第 2 盘滑座卡脚和底脚开窗上沿检查支撑。装配 STEP、GLB 和网页仅供查看，不能整机切片。
## 推杆接头
见 Joint.png。两段各178 × 16 × 15 mm，纵向重叠40 mm，肩部各留0.25 mm避让。靠滑座的 ArmRoot 下半搭接，ArmTip 上半搭接。打印时尖端段翻面，装配时把大沉孔翻到上面。孔距24 mm。先用试片开 M3 螺纹（下片预孔直径2.54），从上片直径3.4通孔穿入两颗 M3×10 内六角圆柱头螺钉，头径不大于6、高不大于3。上片沉孔深3.4 mm，名义下片咬合5.9 mm，螺钉末端距底面1.6 mm。勿与推杆根部的 M3×12 混用。靠直尺对齐推面，交替轻拧。不得有突出底面的螺钉、毛刺或台阶。先验证接头抗弯及臂端离板间隙，不能依赖标称间隙。
两段导轨和两段齿条各220 mm，原方案即为分段件，保留中脚支撑。正式 3MF 和独立 STL 二选一，避免重复打印。
'''+r
Path('Readme.md').write_text(r,encoding='utf8')
with ZipFile('A1RackSplit.zip','w',ZIP_DEFLATED) as z:
 for f in Path('.').iterdir():
  if f.suffix in ['.3mf','.stl','.sculta','.step','.html','.glb','.md','.mjs'] or f.name in ['A1Rack.png','Drive.png','Joint.png','Plate1_Long.png','Plate2_Base.png','Test_Joint.png','verify.py','plates.py','viewer.txt','mesh.json']: z.write(f)
with ZipFile('A1RackSplit.zip') as z:assert z.testzip()==None
from PIL import Image
Image.open('newview.png').resize((486,360)).save('mini.png')

