import json,math
from shapely.geometry import Polygon
from shapely.affinity import rotate,translate
d=json.load(open('mesh.json')); P=Polygon(d['points']); rack=Polygon(d['rack']);assert P.is_valid and rack.is_valid
for drift in [0,.2,-.2]:
 a=[]
 for i in range(401):
  t=i/100
  p=translate(rotate(P,t*4.5,origin=(0,0)),100+t,d['Y']+drift)
  a.append((p.distance(rack),p.intersection(rack).area))
 print(drift,min(a),max(a))
