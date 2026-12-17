function glove(D=88,h=0.65){
 const {min,max,sqrt,cos,sin,PI}=Math
 const blend=(a,b,k)=>min(a,b)-max(k-Math.abs(a-b),0)**2/(4*k)
 const fingers=[[40,60,15,8],[81,74,16,3],[122,65,16,-1],[-38,50,18,-14]].map(([angle,H,w,l])=>{
  let path=[[l,35,17,1.2],[l*.65,49,24,1.1],[l*.35,58,H*.62,1],[0,61,H*.85,.98],[-l*.25,58,H,1]].map(([a,d,z,r])=>{
   a=(a+angle)*PI/180;return [cos(a)*d,sin(a)*d,z,r*w]})
  return path.slice(1).map((p,i)=>[...path[i],...p.map((v,j)=>v-path[i][j])])
 })
 function field(x,y,z){
  let r=sqrt(x*x+y*y)
  let a=24*(sqrt((x/61)**2+(y/56)**2+((z-15)/24)**2)-1)
  a=blend(a,23*(sqrt(((x+9)/52)**2+((y+31)/36)**2+((z-21)/23)**2)-1),11)
  a=blend(a,20*(sqrt((x/43)**2+((y+52)/27)**2+((z-15)/20)**2)-1),9)
  let cuff=sqrt((sqrt((x/1.18)**2+((z-10)/.72)**2)-31)**2+(y+66)**2)-11
  a=blend(a,cuff,5)
  for(let f of fingers){
   let b=200
   for(let [u,v,w,R,i,j,k,s] of f){
    let X=x-u,Y=y-v,Z=z-w,t=min(1,max(0,(X*i+Y*j+Z*k)/(i*i+j*j+k*k)))
    b=min(b,sqrt((X-i*t)**2+(Y-j*t)**2+(Z-k*t)**2)-R-s*t)
   }
   a=blend(a,b,8)
  }
  let cut=-blend(26-z,D/2+.07*(z-26)-r,2)
  return max(-z,-blend(-a,cut,3))
 }
 let N=Math.ceil(180/h),M=N*N,A=new Float32Array(M*Math.ceil(110/h)),B=new Int32Array(A.length)
 let V=[],F=[],steps=[1,N,M],edges=[]
 for(let d of steps)for(let i of [0,1,N,N+1,M,M+1,M+N,M+N+1])if(!(Math.floor(i/d)%N%2))edges.push([i,i+d,d])
 for(let i=0;i<A.length;i++){
  let v=A[i]=field(i%N*h-90.11,Math.floor(i/N)%N*h-90.17,Math.floor(i/M)*h-3.19)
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
  V.push([(i%N+x/n)*h-90.11,(Math.floor(i/N)%N+y/n)*h-90.17,Math.max(0,(Math.floor(i/M)+z/n)*h-3.19)])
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
  if(!L)throw Error("存在退化面")
  for(let t of [X/L,Y/L,Z/L,...a,...c,...d]){b.setFloat32(o,t,true);o+=4}
  o+=2
 }
 return buf
}
const g=glove(+(process.argv[2]||88))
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
})(g))
require('fs').writeFileSync('MickeyCup.stl',Buffer.from(encode(g)))
