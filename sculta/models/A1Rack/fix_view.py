from pathlib import Path
import base64
p=Path('viewer.txt')
s=p.read_text(encoding='utf-8-sig').replace('[v,i,c,n,tr]','[v,indices,c,n,tr]').replace('i.count,i.componentType','indices.count,indices.componentType')
s=s.replace('<canvas id="view"></canvas>','''<div id="stage" style="height:61vh;position:relative"><img id="poster" alt="齿条推铲装配预览" style="width:100%;height:100%;object-fit:contain" src="data:image/png;base64,'''+base64.b64encode(Path('A1Rack.png').read_bytes()).decode()+'''"><canvas id="view" style="position:absolute;inset:0;visibility:hidden"></canvas></div>''')
s=s.replace('<script>','''<script>
(()=>{
const [view,slider,ang,park,work,end,topview,detail,poster]=['view','slider','ang','park','work','end','topview','detail','poster'].map(id=>document.getElementById(id))
function fallback(){
 view.style.visibility="hidden";poster.style.visibility="visible"
 document.querySelector("p").textContent="当前为静态预览。可用按钮查看不同位置，或在支持 WebGL 2 的浏览器里旋转模型。"
 const pics=['PARKPIC','MIDPIC','ENDPIC','DRIVEPIC']
 const show=i=>poster.src="data:image/png;base64,"+pics[i]
 ;[park,work,end,topview,detail].forEach((b,i)=>b.onclick=()=>{if(i<3)slider.value=i*154;show(i===3?1:i===4?3:i)})
 slider.oninput=()=>show(Math.round(slider.value/154));window.onresize=null
}
try{''')
s=s.replace('g.linkProgram(prog);','g.linkProgram(prog);if(!g.getProgramParameter(prog,g.LINK_STATUS))throw Error(g.getProgramInfoLog(prog));')
s=s.replace('g.drawElements(g.TRIANGLES,indices.count,indices.componentType,0)}}','''g.drawElements(g.TRIANGLES,indices.count,indices.componentType,0)}
if(g.getError()!==g.NO_ERROR)throw Error('GPU draw failed')
poster.style.visibility='hidden';view.style.visibility='visible'}''')
s=s.replace('</script>',"""view.addEventListener('webglcontextlost',fallback)
}catch(e){console.error(e);fallback()}
})()
</script>""").replace('274-slider.value','(274-slider.value).toFixed(1)')
for n in ['Park','Mid','End','Drive']:
 s=s.replace(n.upper()+'PIC',base64.b64encode(Path(n+'.png').read_bytes()).decode())
p.write_text(s,encoding='utf8')
