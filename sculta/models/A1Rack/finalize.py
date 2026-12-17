from pathlib import Path
p=Path('build.mjs')
s=p.read_text().replace("const bed=", """const stop=b(5,22,6,0,-40,73)
print.Stop=stop
put('StopL',stop+mv(-89.5,0,q),orange)
put('StopR',stop+mv(345.5,0,q),orange)
const bed=""")
s+="""run('FitKit',unit+'Rail = '+print.TrackTest+' | align_z0(0) | move(18,82,0)\\nRack = '+print.RackTest+' | align_z0(0) | move(18,152,0)\\nPinion = '+pin+' | align_z0(0) | move(112,164,0)\\nRoller = '+print.Roller+' | align_z0(0) | move(144,164,0)\\nBush = '+print.Bush+' | align_z0(0) | move(161,164,0)\\n','3mf png','top')
"""
p.write_text(s)
