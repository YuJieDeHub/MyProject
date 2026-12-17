
const raw=Uint8Array.from(atob("DATAHERE"),v=>v.charCodeAt(0)),l=new DataView(raw.buffer).getUint32(12,true),d=JSON.parse(new TextDecoder().decode(raw.slice(20,20+l))),g=view.getContext('webgl2')
if(!g){document.querySelector('p').textContent='需要启用 WebGL 2，或打开压缩包中的 PNG 预览。';throw Error('WebGL2')}
let prog=g.createProgram()
function shader(t,s){let a=g.createShader(t);g.shaderSource(a,s);g.compileShader(a);if(!g.getShaderParameter(a,g.COMPILE_STATUS))throw Error(g.getShaderInfoLog(a));g.attachShader(prog,a)}
shader(g.VERTEX_SHADER,`#version 300 es
layout(location=0) in vec3 p;layout(location=1) in vec3 n;
uniform vec3 offset,center,angles;uniform vec2 scale;uniform vec3 tint;out vec3 col;
mat2 rot(float a){return mat2(cos(a),sin(a),-sin(a),cos(a));}
void main(){vec3 v=(p+offset).xzy*vec3(1, -1,1);vec3 m=n.xzy*vec3(1,-1,1);
v.y+=angles.x;v-=center;
v.xy=rot(angles.y)*v.xy;v.yz=rot(angles.z)*v.yz;
gl_Position=vec4(v.x*scale.x,v.z*scale.y,v.y,1.);
col=tint*(0.60+0.48*max(0.,dot(m,normalize(vec3(-.4,-.55,1.)))));}`)
shader(g.FRAGMENT_SHADER,`#version 300 es
precision highp float;in vec3 col;out vec4 outColor;void main(){outColor=vec4(col,1.);}`)
g.linkProgram(prog);g.useProgram(prog);g.enable(g.DEPTH_TEST)
function buf(i,t){let a=d.accessors[i],b=d.bufferViews[a.bufferView],k=28+l+(b.byteOffset||0);g.bindBuffer(t,g.createBuffer());g.bufferData(t,raw.subarray(k,k+b.byteLength),g.STATIC_DRAW);return a}
let parts=d.nodes.map(o=>{let p=d.meshes[o.mesh].primitives[0],vao=g.createVertexArray();g.bindVertexArray(vao);[p.attributes.POSITION,p.attributes.NORMAL].forEach((v,i)=>{buf(v,g.ARRAY_BUFFER);g.enableVertexAttribArray(i);g.vertexAttribPointer(i,3,g.FLOAT,false,0,0)});return [vao,buf(p.indices,g.ELEMENT_ARRAY_BUFFER),d.materials[p.material].pbrMetallicRoughness.baseColorFactor.slice(0,3).map(x=>x**(1/2.2)),o.name,o.translation||[0,0,0]]})
let yaw=-.44,pitch=.86,zoom=1,closeup=false,U=n=>g.getUniformLocation(prog,n)
function draw(){let w=view.width=view.clientWidth*2,h=view.height=view.clientHeight*2,k=Math.min(w,h)*zoom*3.9;g.viewport(0,0,w,h);g.clear(g.COLOR_BUFFER_BIT|g.DEPTH_BUFFER_BIT);g.uniform2f(U('scale'),k/w,k/h);g.uniform3fv(U('center'),closeup?[.128,.212,.014]:[.128,.128+slider.value*.0005,.01]);ang.textContent=['准备','推条移动','推件至前缘'][slider.value<12?0:slider.value<61?1:2]
for(let [v,i,c,n,tr] of parts){g.uniform3fv(U("offset"),tr);g.bindVertexArray(v);g.uniform3fv(U('tint'),c);g.uniform3f(U('angles'),(n=="Plate"?+slider.value:n=="Bar"?Math.min(12,+slider.value):n.startsWith("Part")?Math.min(61,+slider.value):0)/1000,yaw,pitch);g.drawElements(g.TRIANGLES,i.count,i.componentType,0)}}
view.onpointerdown=e=>view.setPointerCapture(e.pointerId);view.onpointermove=e=>{if(view.hasPointerCapture(e.pointerId)){yaw+=e.movementX*.01;pitch=Math.min(1.571,Math.max(-1.5,pitch-e.movementY*.01));draw()}}
view.onwheel=e=>{e.preventDefault();zoom=Math.min(10,Math.max(.4,zoom*Math.exp(-e.deltaY*.001)));draw()}
slider.oninput=window.onresize=draw;[park,work,end].forEach((b,i)=>b.onclick=()=>{slider.value=[0,61,190][i];draw()})
topview.onclick=()=>{closeup=false;zoom=1.01;yaw=0;pitch=Math.PI/2;draw()};detail.onclick=()=>{closeup=true;zoom=3.6;yaw=1.3;pitch=.26;draw()};draw()
