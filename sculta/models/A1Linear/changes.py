from pathlib import Path
p=Path('build.mjs')
s=p.read_text().replace("base+=cut(cy(1.75,7,x,-59,z));motor+=cut(cy(1.4,6,x,-55,z))","""base+=cut(cy(1.75,7,x,-59,z))+cut(cy(3.05,2.5,x,-60.25,z));motor+=cut(cy(1.4,6,x,-55,z))
 part('MotorBolt'+j,cy(1.39,6,x,-56,z)+add(cy(2.75,1.7,x,-59.85,z)),metal)""")
s=s.replace("base+=cut(cy(2.6,8,X,-59,A))","base+=cut(b(9,8,5.3,X,-59,A))")
s=s.replace("run('Linear'","run('Linear'")
p.write_text(s)
