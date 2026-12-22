const pi=Math.PI,cos=Math.cos,sin=Math.sin
export function viewer(c){
 const ctx=c.getContext('2d'),$=id=>document.getElementById(id)
 let a=.59,b=.65,z=1,grid=true,dims=true,p,layer='all',tri=[],drag=new Map(),pinch=0,request
 const fmt=n=>String(+n.toFixed(2)).replace('.',',')
 function redraw(){cancelAnimationFrame(request);request=requestAnimationFrame(draw)}
 function setZoom(v){z=Math.max(.35,Math.min(4,v));$('zoom').textContent=Math.round(z*100)+'%';redraw()}
 function angle(){ $('angle').textContent=b===pi/2?'Сверху':b===0?'Спереди':a===.59&&b===.65?'Аксонометрия':'Свободный вид';redraw()}
 function fit(){a=.59;b=.65;angle();setZoom(1)}
 $('angle').onclick=()=>{if(b===pi/2){a=b=0}else if(b===0){fit()}else{a=0;b=pi/2}angle()}
 $('zoom').onclick=()=>setZoom(1);$('plus').onclick=()=>setZoom(z*1.16);$('minus').onclick=()=>setZoom(z/1.16);$('fit').onclick=fit
 $('dims').onclick=()=>{$('dims').classList.toggle('on',dims=!dims);redraw()}
 $('grid').onclick=()=>{$('grid').classList.toggle('on',grid=!grid);redraw()}
 c.onpointerdown=e=>{c.setPointerCapture(e.pointerId);drag.set(e.pointerId,e)}
 c.onpointermove=e=>{let old=drag.get(e.pointerId);if(!old)return;drag.set(e.pointerId,e)
 if(drag.size===2){let [u,v]=drag.values(),d=Math.hypot(u.clientX-v.clientX,u.clientY-v.clientY);if(pinch)setZoom(z*d/pinch);pinch=d;return}
 a+=(e.clientX-old.clientX)*.009;b=Math.min(pi/2,Math.max(-pi/2,b+(e.clientY-old.clientY)*.009));angle()}
 c.onlostpointercapture=c.onpointerup=c.onpointercancel=e=>{drag.delete(e.pointerId);pinch=0}
 c.onwheel=e=>{e.preventDefault();setZoom(z*Math.exp(-e.deltaY*.0012))}
 new ResizeObserver(redraw).observe(c)
 function draw(){
 if(!p)return
 let w=c.clientWidth,h=c.clientHeight;if(!w||!h)return
 let px=Math.min(2.5,Math.max(1.5,devicePixelRatio))
 c.width=w*px;c.height=h*px;ctx.scale(px,px)
 const css=getComputedStyle(document.body),color=k=>css.getPropertyValue('--'+k),accent=color('highlight'),lite=document.body.dataset.mode!=='studio'
 const {L,W,T,D,P}=p,x=L/2,y=W/2,t=T/2,r=D/2,ca=cos(a),sa=sin(a),sb=sin(b),cb=cos(b)
 let sc=Math.min(w*.79/Math.hypot(L,W), (h-160)/(.82*Math.hypot(L,W)+T))*z
 const cx=w/2,cy=h/2+1,pr=(u,v,k=0)=>[cx+sc*(u*ca+v*sa),cy+sc*((u*sa-v*ca)*sb-k*cb)]
 function path(arr,close=false){ctx.beginPath();for(let point of arr)ctx.lineTo(...point);if(close)ctx.closePath()}
 function line(U,V,ink,width=1){path([U,V]);ctx.strokeStyle=ink;ctx.lineWidth=width;ctx.stroke()}
 function grad(U,V,cols){let g=ctx.createLinearGradient(...U,...V);cols.forEach((v,i)=>g.addColorStop(i/(cols.length-1),v));return g}
 if(grid){
 let step=Math.max(1,Math.hypot(L,W)/11),N=Math.min(200,Math.ceil(Math.hypot(w,h)/sc/step/Math.max(.09,Math.abs(sb)))),lim=N*step
 ctx.save();for(let i=-N;i<=N;i++){ctx.globalAlpha=(i%5===0?.46:.23)*Math.min(1,Math.abs(sb)*4)
 line(pr(i*step,-lim,-t),pr(i*step,lim,-t),color('grid'),.8)
 line(pr(-lim,i*step,-t),pr(lim,i*step,-t),color('grid'),.8)}ctx.restore()
 }
 let corners=[[-x,-y],[x,-y],[x,y],[-x,y]],face=corners.map(v=>pr(...v,sb>=0?t:-t))
 ctx.save();ctx.translate(0,12);ctx.shadowBlur=35*px;ctx.shadowColor=lite?'#243f5b50':'#000e';path(corners.map(v=>pr(...v,-Math.sign(sb)*t)),true);ctx.fillStyle=lite?'#263f5630':'#0005';ctx.fill();ctx.restore()
 // Orthographic mesh. Bore walls are drawn first, then the outside walls and the planar cap.
 for(let k=0;k<2;k++)for(let f of tri){
 const [nx,ny,nz]=f.n;if(Math.abs(nz)>.9||(-sa*nx+ca*ny)*cb>=0||f.kind!==k)continue
 let lum=.5+.5*(nx*ca+ny*sa),spec=Math.pow(lum,9)
 let val=k===0?37+lum*71+spec*60:65+lum*72
 let fill=layer==='holes'&&k===0?'#348fff':'rgb('+[val,val+15,val+36].join(',')+')'
 path(f.pts.map(v=>pr(...v)),true);ctx.lineWidth=.85;ctx.strokeStyle=ctx.fillStyle=fill;ctx.stroke();ctx.fill()
 }
 const sideEdge=layer==='base'?accent:'#b7cde0'
 for(let i=0;i<4;i++){let u=corners[i],v=corners[(i+1)%4]
 if((v[1]-u[1])*(-sa)-(u[0]-v[0])*ca>=0)continue
 line(pr(...u,-Math.sign(sb)*t),pr(...v,-Math.sign(sb)*t),'#8da1b7',.85)
 line(pr(...u,t),pr(...u,-t),sideEdge,.9);line(pr(...v,t),pr(...v,-t),sideEdge,.9)}
 const top=Math.sign(sb)*t
 if(Math.abs(sb)>.0001){
 path(face,true)
 const ring=u=>{for(let i=0;i<96;i++){let v=pr(u+cos(i*pi/48)*r,sin(i*pi/48)*r,top);if(!i)ctx.moveTo(...v);else ctx.lineTo(...v)}ctx.closePath()}
 ring(P/2);ring(-P/2)
 ctx.save();ctx.clip('evenodd')
 ctx.fillStyle=grad([cx-sc*x,cy-sc*y*.2],[cx+sc*x,cy+sc*y*.5],layer==='base'?['#629adb','#cbe7ff','#76b2f3']:['#8596a9','#c7d2dd','#eff4f9','#bac8d7','#9aaec3','#c3d0db'])
 ctx.fillRect(0,0,w,h)
 ctx.globalAlpha=.095
 let N=Math.min(2400,Math.ceil(sc*W*3));for(let i=0;i<N;i++){let v=W*(i/N-.5);line(pr(-x,v,top),pr(x,v,top),i%3===0?'#354863':'white',.24+((i*37)%11)*.047)}
 ctx.restore()
 path(face,true);ctx.lineWidth=layer==='base'?2:1.15;ctx.strokeStyle=layer==='base'?accent:'#e5efff';ctx.stroke()
 for(let u of [-P/2,P/2]){ctx.beginPath();ring(u);ctx.lineWidth=layer==='holes'?3:1.25;ctx.strokeStyle=layer==='holes'?'#208cff':'#f1f8ff';ctx.stroke()}
 }
 const font=w<500?12:14
 function label(pos,txt,rot=0){
 ctx.save();ctx.translate(...pos);ctx.rotate(rot);ctx.font='560 '+font+'px Inter, sans-serif';ctx.textAlign='center';ctx.textBaseline='middle'
 let m=ctx.measureText(txt).width+14;ctx.fillStyle=lite?'#e6f0ff':'#142b46';ctx.beginPath();ctx.roundRect(-m/2,-11,m,22,4);ctx.fill();ctx.fillStyle=accent;ctx.fillText(txt,0,1);ctx.restore()
 }
 function dim(U,V,txt){
 let dx=V[0]-U[0],dy=V[1]-U[1],l=Math.hypot(dx,dy);if(l<53)return
 let q=dy/l,s=-dx/l,offset=w<500?21:31
 if((U[0]-cx)*q+(U[1]-cy)*s<0){q=-q;s=-s}
 let off=(u,f)=>[u[0]+q*f,u[1]+s*f],A=off(U,offset),B=off(V,offset)
 line(off(U,4),off(U,offset+7),accent,.85);line(off(V,4),off(V,offset+7),accent,.85);line(A,B,accent,1)
 for(let [x0,y0,j] of [[...A,1],[...B,-1]]){let X=x0+dx/l*7*j,Y=y0+dy/l*7*j;path([[x0,y0],[X+q*2.6,Y+s*2.6],[X-q*2.6,Y-s*2.6]],true);ctx.fillStyle=accent;ctx.fill()}
 let r=Math.atan2(dy,dx);if(r>pi/2||r< -pi/2)r+=pi;label([(A[0]+B[0])/2,(A[1]+B[1])/2],txt,r)}
 if(dims&&Math.abs(sb)>.14){
 if(layer!=='holes'){dim(face[0],face[1],fmt(L));dim(face[1],face[2],fmt(W))}
 else dim(pr(-P/2,0,top),pr(P/2,0,top),fmt(P))
 let u=ca>0?-P/2:P/2,A=pr(u,r*Math.sign(ca*sb),top),B=[A[0]+10,A[1]-Math.min(115,Math.max(47,sc*W*.32))],C=[B[0]+40,B[1]]
 if(B[1]>69){line(A,B,accent,1.3);line(B,C,accent,1.3);ctx.beginPath();ctx.arc(...A,3,0,2*pi);ctx.fillStyle=accent;ctx.fill();label(C,'2 × Ø'+fmt(D))}
 }
 let ox=43,oy=h-63
 if(w<470){ox=29;oy=h-108}
 for(let [txt,d,col] of [['X',[ca,sa*sb],'#ef626d'],['Y',[sa,-ca*sb],lite?'#209d70':'#44d49d'],['Z',[0,-cb],'#549cff']]){
 if(Math.hypot(...d)<.2)continue
 let len=w<470?18:26;line([ox,oy],[ox+len*d[0],oy+len*d[1]],col,1.7)
 ctx.font='600 11px Inter';ctx.textAlign='center';ctx.fillStyle=col;ctx.fillText(txt,ox+(len+9)*d[0],oy+(len+10)*d[1]+4)}
 }
 return {fit,redraw,select(k){layer=k;redraw()},set(model,bytes){
 const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);p=model;tri=[]
 for(let i=84;i<bytes.length;i+=50){let v=j=>[0,4,8].map(o=>d.getFloat32(i+j*12+o,true)),pts=[v(1),v(2),v(3)]
 tri.push({n:v(0),pts,kind:pts.every(([x,y])=>Math.abs(x)<p.L/2-.0001&&Math.abs(y)<p.W/2-.0001)?0:1})}
 redraw()}}
}
