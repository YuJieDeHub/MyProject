function glove(D=82,h=.65,mode=0){
 const {min,max,hypot,atan2,abs,sqrt,cos,sin,PI}=Math
 const blend=(a,b,k)=>min(a,b)-max(k-abs(a-b),0)**2/(4*k)
 const clamp=(a,l,u)=>min(u,max(l,a))
 function field(x,y,z,mode=0){
 let r=sqrt(x*x+y*y),rho=sqrt((x-17)**2+(y+10)**2)
 let base 
 // Eccentric, rolled rim with a broad heel under the arm.
 let ri=sqrt((x+6)**2+(y+10)**2)
 let rim=-blend(80-rho,ri-46,4)
 base=max(-z,-blend(-rim,15-z,9))
 base=max(base,-blend(-rim,z+1,4))
 if(mode==1)return base
 let ax=clamp(atan2(x+65,z-17),1.00,1.62)
 let arm=sqrt((x+65-130*sin(ax))**2+(y+15)**2+(z-17-130*cos(ax))**2)-22.5
 let stem=max(arm,20-z)
 if(z<52&&mode==4)return 99
 if(z<52)return mode==2?stem:mode==3?60:max(-z,min(base,arm))
 let u=(x-43)*.84+(z-91)*.5426,w=-(x-43)*.5426+(z-91)*.84
 let rr=sqrt(u*u+(y+15)**2)
 let cuff=sqrt((rr-24)**2+w*w)-12
 let a=100
 a=blend(a,32*(sqrt(((x-20)/46)**2+((y+32)/36)**2+((z-133)/34)**2)-1),12)
 a=blend(a,25*(sqrt(((x-39)/28)**2+((y+14)/35)**2+((z-130)/35)**2)-1),10)
 let theta=atan2(-x,-y)
 if(theta< -1.5)theta+=2*PI
 let fs=100,groove=0
 for(let j=0;j<3;j++){
   let lo=-.30+j*.05,hi=2.61-j*.19
   let t=clamp(theta,lo,hi)
   let Z=151-26*j+(18-3*j)*sin(t-.15)+6*t
   let slope=(18-3*j)*cos(t-.15)+6
   t=clamp(t+(z-Z)*slope/(2704+slope*slope),lo,hi)
   Z=151-26*j+(18-3*j)*sin(t-.15)+6*t
   let rad=52-j*1.7+2*sin(t)+3*Math.sin(t)**2,thick=16.6-j*.8
   let b=sqrt((x+rad*sin(t))**2+(y+rad*cos(t))**2+((z-Z)*.94)**2)-thick
   // Soft inner folds continue along the finger boundaries.
   let fold=(z-Z+13.5)/4.8
   groove+=3.2*Math.exp(-fold*fold)*clamp((theta+.16)*2,0,1)*clamp((hi-theta)*3,0,1)
   fs=blend(fs,b,2.4)
 }
 a=blend(a,fs,12)
 let t=clamp(atan2(y,x),-.13,1.09)
 let thumb=sqrt((x-56*cos(t))**2+(y-56*sin(t))**2+((z-153-26*sin(t*1.54))*.86)**2)-18
 a=blend(a,thumb,17)
 a=blend(a,22*(sqrt(((x-46)/22)**2+((y-16)/25)**2+((z-144)/36)**2)-1),17)
 
 a=blend(a,max(rr-27,abs(w-12)-12),8)
 a=blend(a,cuff,5)
 // Ring under the cup, open through its centre.
 let seat=-blend(43-r,r-25,3)
 seat=-blend(-seat,10-abs(z-112),6)
 a=blend(a,seat,10)
 let cut=-blend(z-118,D/2+.056*(z-118)+groove-r,2)
 a=-blend(-a,cut,3)
 a=-blend(-a,r-24,6)
 let mark=99
 if(y< -48&&x>-25&&x<50){
  for(let j=0;j<3;j++){
   let dx=x-19+j*8,dz=z-143+j*16,m=.41-j*.11
   let p=clamp((dx-m*dz)/(1+m*m),-13,13)
   mark=min(mark,sqrt((dx-p)**2+(dz+m*p)**2)-3.1)
  }
  a-=1.65*clamp(.5-mark*1.2,0,1)
 }
 if(mode==5)return mark
 if(mode==4)return a
 return min(a,arm)
 }
 if(mode==9)return field
 let N=Math.ceil(214/h),M=N*N,A=new Float32Array(M*Math.ceil(218/h)),B=new Int32Array(A.length)
 let V=[],F=[],steps=[1,N,M],edges=[]
 for(let d of steps)for(let i of [0,1,N,N+1,M,M+1,M+N,M+N+1])if(!(Math.floor(i/d)%N%2))edges.push([i,i+d,d])
 for(let i=0;i<A.length;i++){
  let v=A[i]=field(i%N*h-90.11,Math.floor(i/N)%N*h-103.17,Math.floor(i/M)*h-3.19)
  let n=Math.min(N-1-i%N,Math.floor(Math.abs(v)/(2.5*h))-1)
  if(n>0){A.fill(v,i+1,i+n+1);i+=n}
 }
 let changed=true
 while(changed){
  changed=false
  for(let i=0;i<A.length-M-N-1;i++){
   let s=A[i]<0
   if((A[i+1]<0)==s&&(A[i+N]<0)==s&&(A[i+M]<0)==s)continue
   for(let j=0;j<3;j++){
    let b=steps[j],c=steps[(j+1)%3]
    if((A[i+b]<0)!=s&&(A[i+c]<0)!=s&&(A[i+b+c]<0)==s){
     let u=s?i+b:i,v=s?i+c:i+b+c
     A[A[u]<A[v]?u:v]=-.05*h;changed=true;break
    }
   }
  }
 }
 for(let i=0;i<A.length-M-N-1;i++){
  let s=A[i]<0
  if((A[i+1]<0)==s&&(A[i+N]<0)==s&&(A[i+N+1]<0)==s&&(A[i+M]<0)==s&&(A[i+M+1]<0)==s&&(A[i+M+N]<0)==s&&(A[i+M+N+1]<0)==s)continue
  let x=0,y=0,z=0,n=0
  for(let [p,q,d] of edges){
   let a=A[i+p],b=A[i+q];if((a<0)==(b<0))continue
   let t=a/(a-b);n++
   x+=p%N+(d==1?t:0);y+=Math.floor(p/N)%N+(d==N?t:0);z+=Math.floor(p/M)+(d==M?t:0)
  }
  let u=B[i]=V.length
  V.push([(i%N+x/n)*h-90.11,(Math.floor(i/N)%N+y/n)*h-103.17,Math.max(0,(Math.floor(i/M)+z/n)*h-3.19)])
  for(let j=0;j<3;j++)if((A[i+steps[j]]<0)!=s){
   let b=steps[(j+1)%3],c=steps[(j+2)%3],v=B[i-b],w=B[i-b-c],t=B[i-c]
   if(!s)[v,t]=[t,v]
   F.push([u,v,w],[u,w,t])
  }
 }
 return {V,F}
}
function encode({V,F}){
 let buf=new ArrayBuffer(84+50*F.length),b=new DataView(buf),o=84
 b.setUint32(80,F.length,true)
 for(let [i,j,k] of F){
  let a=V[i],c=V[j],d=V[k],x=c[0]-a[0],y=c[1]-a[1],z=c[2]-a[2],u=d[0]-a[0],v=d[1]-a[1],w=d[2]-a[2]
  let X=y*w-z*v,Y=z*u-x*w,Z=x*v-y*u,L=Math.hypot(X,Y,Z)
  if(!L)throw Error("�����˻���")
  for(let t of [X/L,Y/L,Z/L,...a,...c,...d]){b.setFloat32(o,t,true);o+=4}
  o+=2
 }
 return buf
}

const fs=require('fs')
const mesh=glove(82,+process.argv[2]||.65)
console.log((({V,F})=>{
let E=new Set(),bad=0,vol=0;
for(let [i,j,k] of F){
 for(let a of [i,j,k]){
 let b=a==i?j:a==j?k:i,key=a*V.length+b
 if(E.has(key))bad++
 E.add(key)
 }
 let [x,y,z]=V[i],[a,b,c]=V[j],[d,e,f]=V[k]
 vol+=x*(b*f-c*e)+y*(c*d-a*f)+z*(a*e-b*d)
}
let open=0;for(let u of E)if(!E.has(u%V.length*V.length+Math.floor(u/V.length)))open++
return {bad,open,euler:V.length-E.size/2+F.length,vol:vol/6000}
})(mesh))
fs.writeFileSync("OpenGrip.stl",Buffer.from(encode(mesh)))
let fld=glove(82,1,9)
function draw(yaw,pitch,name,mesh){
 let {V,F}=mesh,S=1140,C=Math.cos(yaw),T=Math.sin(yaw),A=Math.cos(pitch),B=Math.sin(pitch)
 let pts=V.map(([x,y,z])=>{x-=12;let u=T*x+C*y;return [570+4*(C*x-T*y),570-4*(B*u+A*(z-104)),4*(B*(z-104)-A*u)]})
 let depth=new Float32Array(S*S).fill(-999),im={data:new Uint8ClampedArray(S*S*4)}
 for(let [i,j,k] of F){
  let [x,y,z]=pts[i],[a,b,c]=pts[j],[d,e,f]=pts[k]
  let x0=Math.ceil(Math.min(x,a,d)),x1=Math.max(x,a,d),y0=Math.ceil(Math.min(y,b,e)),y1=Math.max(y,b,e)
  a-=x;b-=y;c-=z;d-=x;e-=y;f-=z
  let det=a*e-b*d;if(det>=0)continue
  for(let Y=y0;Y<=y1;Y++)for(let X=x0;X<=x1;X++){
   let m=((X-x)*e-(Y-y)*d)/det,n=((Y-y)*a-(X-x)*b)/det
   if(m>=0&&n>=0&&m+n<=1){let p=Y*S+X;depth[p]=Math.max(depth[p],z+m*c+n*f)}
  }
 }
 for(let p=0;p<depth.length;p++){
  let z=depth[p];if(z<-900)continue
  let x=(depth[p+2]-depth[p-2])/4,y=(depth[p+2*S]-depth[p-2*S])/4
  let light=(.38*x+.71*y+.59)/Math.hypot(1,x,y),oc=0
  for(let t of [10,-10,10*S,-10*S,21,-21,21*S,-21*S])oc+=Math.min(1,Math.max(0,(depth[p+t]-10-z)/38))
  let w=173+82*light-oc*7
  
let U=(p%S-570)/4,H=(570-Math.floor(p/S))/4,Y=B*H-A*z/4
let X=U*C+Y*T+12,yy=-U*T+Y*C,Z=104+A*H+B*z/4
let color=name=='cup'&&Z>118.5&&Math.hypot(X,yy)<(Z<221?36.7+.072*(Z-118):49)?(Z>221?[.97,.94,.87]:[.62,.31,.13]):Z<15.15?[.94,.101,.16]:Z<107&&fld(X,yy,Z,4)>.6||Z>105&&fld(X,yy,Z,5)<0?[.105,.114,.14]:[1,.99,.97]
im.data.set([...color.map(c=>c*w+Math.max(0,light)**12*16),255],p*4)
 }
 fs.writeFileSync(name+'.raw',im.data)
}
draw(.04,.21,'front',mesh);draw(.66,.85,'side',mesh)
draw(2.86,.42,'palm',mesh);draw(3.38,1.04,'top',mesh);draw(2.5,-.39,'lower',mesh)
let cup={V:mesh.V.slice(),F:mesh.F.slice()}
let n=180,b=cup.V.length
for(let [r,z] of [[36,118],[43.4,221],[46,221],[46,225],[43,225],[42,230],[1,230],[0.1,230]]){
 let i=cup.V.length
 for(let k=0;k<n;k++){
 let t=2*Math.PI*k/n;cup.V.push([r*Math.cos(t),r*Math.sin(t),z])
 if(i>b){let p=i+k,q=i+(k+1)%n;cup.F.push([p-n,q-n,p],[p,q-n,q])}
 }
}
draw(.04,.14,'cup',cup)

let colors=Buffer.alloc(mesh.F.length)
for(let i=0;i<mesh.F.length;i++){
 let [a,b,c]=mesh.F[i].map(k=>mesh.V[k])
 let x=(a[0]+b[0]+c[0])/3,y=(a[1]+b[1]+c[1])/3,z=(a[2]+b[2]+c[2])/3
 colors[i]=z<15.12?0:z<107&&fld(x,y,z,4)>.55||z>105&&fld(x,y,z,5)<0?1:2
}
fs.writeFileSync('colors.bin',colors)


