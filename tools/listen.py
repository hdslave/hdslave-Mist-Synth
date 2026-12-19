"""Assemble an offline player from the panel captures and stereo demo renders."""
import array
import base64
import html
import re
from pathlib import Path
import wave

root = Path(__file__).resolve().parents[1]
build = root / 'build'
patches = re.findall(r'\{"([a-z-]+)",\s*"([^"]+)"', (root/'src/presets.h').read_text())
notes = ['Sixteenth gate','Rising and falling arp','Offbeat bass','Outside-in arp',
         'Triplet chord stabs','Slow swell','Twelve-step filter gate','Fast stereo gate',
         'Octave pairs','Descending triplets','Filter pump','Open saw lead']
assert len(patches) == len(notes)

def data(file, mime):
    return 'data:' + mime + ';base64,' + base64.b64encode(file.read_bytes()).decode('ascii')

tabs = ['Gate','Pulse','Arp','Pads','Play','Saw','Filter','Env','LFO1','LFO2','Echo','Space','Sounds']
images = ''.join(f'<img alt="Blue Hour {name} panel" src="{data(build/(name.lower()+".png"), "image/png")}"'+
                 (' hidden' if i else '')+'>' for i,name in enumerate(tabs + ["guide-"+name for name in tabs[:-1]] + ["xy","xy-arp","xy-tone","xy-hold","guide-xy"]))
buttons = ''.join(f'<button aria-label="{name} page" onclick="showPanel({i})"></button>' for i,name in enumerate(tabs[:-1]))
options = ''.join(f'<option value="{i}">{name}</option>' for i,name in enumerate(tabs+["XY"]))
bank = ''.join(f'<button aria-label="Play {html.escape(name)}" onclick="selectTrack({i},true)"></button>' for i,(_,name) in enumerate(patches))
tracks = []
samples = []
for i, (key,name) in enumerate(patches):
    path = build/(key+'.wav')
    with wave.open(str(path)) as source:
        assert source.getnchannels()==2 and source.getframerate()==44100 and source.getsampwidth()==2
        samples.append(array.array('h',source.readframes(source.getnframes())))
    tracks.append(f'<button onclick="selectTrack({i},true)" aria-pressed="false"><span>{i+1:02}</span><b>{html.escape(name)}</b><small>{notes[i]}</small></button>')
urls = [data(build/(key+'.wav'),'audio/wav') for key,name in patches]
page = '''<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mist · SP-16 sound bank</title>
<style>
@font-face{font-family:Current;src:url(@TYPE@)}
*{box-sizing:border-box}body{background:radial-gradient(ellipse at 22% 10%,#311766,#0a0a2a 65%,#04051a);min-height:100vh;color:#eef5ff;font-family:-apple-system,BlinkMacSystemFont,Arial,sans-serif;margin:0}
main{max-width:840px;margin:auto;padding:26px 30px 30px}
header,.bar,.transport,footer{display:flex;align-items:center;justify-content:space-between;gap:10px}
h1{font-size:31px;letter-spacing:-1px;margin:0 0 4px}p{margin:0;color:#b6c6df;font-size:14px;line-height:1.5}
header{margin-bottom:19px}header span{font-size:12px;font-weight:650;color:#7effe7;letter-spacing:2px}
nav{gap:3px}button{font:inherit;color:inherit;cursor:pointer;background:#17123e;border:1px solid #4e498b;border-radius:5px}
button:hover{background:#3e337b}button:focus-visible{outline:3px solid #ff995c;outline-offset:1px}
button[aria-pressed=true]{background:#2d2172;border-color:#89e6ff}
#panels{position:relative;touch-action:none;user-select:none;box-shadow:0 0 0 2px #6861b8,0 0 32px #7354f440;margin-top:10px}
#xy{position:absolute;top:0;left:44.62%;width:12.3%;height:25.263%}
#modes{position:absolute;left:0;top:25.263%;width:15.385%;bottom:0;display:grid;grid-template-rows:repeat(4,1fr)}
#water,#marker{position:absolute;inset:0;width:100%;height:100%;pointer-events:none}
#panels img{pointer-events:none;width:100%;vertical-align:top}
#panels button{background:transparent;border:none;border-radius:0;padding:0}
#panels button:is(:hover,:focus-visible){box-shadow:inset 0 0 0 2px #94eaff,inset 0 0 25px #8fbaff44;outline:none}
[hidden]{display:none!important}
#tabs,#bank{position:absolute;inset:auto 0 0;display:grid;grid-template-columns:repeat(12,1fr);gap:0;height:14.39%}
#bank{height:74.737%;grid-template-columns:repeat(4,1fr);grid-template-rows:repeat(3,1fr)}
#help{position:absolute;top:0;left:38.1%;width:5.9%;height:25.263%}
#dismiss{position:absolute;top:25.263%;width:100%;height:60.35%;left:0}
#back,#forward{position:absolute;top:0;height:25.263%;width:6.154%}
#back{left:62.051%}#forward{right:0}
#preset{position:absolute;top:0;left:68.205%;width:25.641%;height:25.263%}
select{min-width:125px;color:#c0faff;background:#100d37;border:1px solid #7064aa;font:inherit;border-radius:4px;padding:5px 10px}
label{color:#b6c6df;font-size:14px}
.transport{margin:16px 0;background:#090827;padding:9px 14px;border-radius:7px;border:1px solid #463d89}
audio{width:62%;height:38px;color-scheme:dark}a{color:#94eaff}#now{font-weight:bold;color:#72fff0}
section{display:grid;grid-template-columns:repeat(4,1fr);gap:8px}
section button{display:grid;grid-template-columns:24px 1fr;text-align:left;row-gap:5px;align-items:center;padding:11px 8px 11px 12px;min-height:61px;font-size:15px}
section span{font-size:12px;color:#9bb4df;letter-spacing:.5px}
section button[aria-pressed=true] span{color:#ff94d8}small{grid-column:2;color:#b5d0ee;font-size:12px}
footer{margin-top:16px;font-size:13px}footer p{font-size:13px}
@media(max-width:700px){main{padding:16px}section{grid-template-columns:repeat(2,1fr)}.bar,footer{align-items:flex-start;flex-direction:column}header span{display:none}.transport{flex-wrap:wrap}audio{width:100%}section button{font-size:14px;padding-left:6px;grid-template-columns:20px 1fr}}
</style></head><body><main>
<header><div><h1>Mist</h1><p>12 sounds &nbsp; / &nbsp; 138 BPM &nbsp; / &nbsp; Am · F · C · G</p></div><span>HDSLAVE &nbsp; SP-16</span></header>
<div class="bar"><p>Drag through the water, explore the tabs or tap ? for tips.</p>
<label>View &nbsp; <select id="view" onchange="showPanel(Number(this.value))">@OPTIONS@</select></label></div>
<div id="panels">@IMAGES@
<button id="xy" aria-label="Toggle XY performance" onclick="tips=false;showPanel(view.value==='13'?last:13)"></button>
<button id="help" aria-label="Toggle playing tips" onclick="guide(!tips)"></button>
<button id="dismiss" aria-label="Close playing tips" onclick="guide(false)" hidden></button>
<button id="back" aria-label="Previous demo" onclick="selectTrack((current+11)%12,true)"></button>
<button id="forward" aria-label="Next demo" onclick="selectTrack((current+1)%12,true)"></button>
<button id="preset" aria-label="Toggle sound browser" onclick="showPanel(view.value==='12'?last:12)"></button>
<nav id="tabs" aria-label="Panel pages">@TABS@</nav>
<nav id="bank" aria-label="Play a preset" hidden>@BANK@</nav>
<nav id="modes" aria-label="XY modes" hidden><button aria-label="Both" onclick="selectPad(0)"></button><button aria-label="Arp" onclick="selectPad(1)"></button><button aria-label="Tone" onclick="selectPad(2)"></button><button aria-label="Hold" onclick="keepPad()"></button></nav>
<canvas id="marker" width="780" height="285" aria-hidden="true"></canvas><canvas id="water" width="780" height="285" aria-hidden="true"></canvas></div>
<p id="xyNote" hidden>XY shows the gestures and values. The audio below plays recorded takes.</p>
<div class="transport"><div id="now" aria-live="polite"></div><audio controls preload="metadata"></audio><a id="save">Save WAV</a></div>
<section aria-label="Choose a sound to play">@TRACKS@</section>
<footer><p>Four bars on Dawn pads 01, 02, 04 and 03. Each take includes the effects tail.</p><p>ARMv7 render · 44.1 kHz</p></footer>
</main><script>
const urls=@URLS@;
const audio=document.querySelector('audio'),save=document.getElementById('save');
const view=document.getElementById('view');
let last=0,current=0,tips=false;
function guide(open){
 tips=open;
 showPanel(view.value==='13'?13:last);
}
function showPanel(i){
 view.value=String(i);
 if(i<12)last=i;
 if(i===12)tips=false;
 if(i!==13){point=null;keep=false;dragId=null}
 document.getElementById('xy').hidden=i===12;
 document.getElementById('xyNote').hidden=i!==13;
 document.getElementById('help').hidden=i===12;
 document.getElementById('help').setAttribute('aria-expanded', String(tips));
 document.getElementById('dismiss').hidden=!tips;
 document.getElementById('tabs').hidden=i>=12;
 document.getElementById('bank').hidden=i!==12;
 const pick=i===13?(tips?29:25+padMode):(tips?i+13:i);
 pictures.forEach((b,j)=>b.hidden=j!==pick);
 drawPad();
}
function selectTrack(i,play){
 current=i;
 const buttons=[...document.querySelectorAll('section button')];
 buttons.forEach((b,j)=>b.setAttribute('aria-pressed',String(j===i)));
 const name=buttons[i].querySelector('b').textContent;
 document.getElementById('now').textContent=name;
 save.download='Mist - '+name+'.wav';save.href=urls[i];
 audio.src=urls[i];
 if(play)audio.play().catch(()=>{});
}
// Use the plug-in's baked tip and the same six-point wake. Sample the
// clean capture once per page. Only the moving part goes on the overlay.
const wave=@WAVES@, panel=document.getElementById('panels');
const water=document.getElementById('water').getContext('2d',{willReadFrequently:true});
const still=matchMedia('(prefers-reduced-motion: reduce)');
const tile=water.createImageData(780,285), data=tile.data;
let base,image,old,contact=null,tip,trail=[],moving=false,raf=0,lastFrame=-Infinity;
function plot(x,y,dx,dy,a,r,g,b){
 if(x<0||x>=780||y<0||y>=285||a<4)return;
 const idx=(780*y+x)*4;
 const rgb=base[idx]<<16|base[idx+1]<<8|base[idx+2];
 if((rgb&0xc0c0c0)===0xc0c0c0 || (rgb&0xf0f0f0)===0x70f0f0)return;
 const near=x+dx>=0&&x+dx<780&&y+dy>=0&&y+dy<285?idx+4*(dy*780+dx):idx;
 for(let k=0;k<3;k++){
  const c=(3*base[idx+k]+base[near+k])>>2;
  data[idx+k]=((256-a)*c+a*(k===0?r:k===1?g:b))>>8;
 }
 data[idx+3]=255;
}
function glint([x,y,w],[u,v,z],pink){
 const steep=Math.abs(v-y)>Math.abs(u-x);
 if(steep){[x,y]=[y,x];[u,v]=[v,u]}
 const len=Math.abs(u-x);
 if(!len)return;
 const inv=Math.floor(65536/len),step=x<u?1:-1,dy=(v-y)*inv,dw=(z-w)*inv;
 const r=pink?252:161,g=pink?209:251;
 for(y*=65536,w*=65536;x!==u;x+=step,y+=dy,w+=dw){
  const j=y>>16,light=w>>16,sub=(((y>>8)&255)*light)>>8;
  plot(steep?j:x,steep?x:j,0,0,light-sub,r,g,255);
  plot(steep?j+1:x,steep?x:j+1,0,0,sub,r,g,255);
 }
}
function paintWater(){
 if(old){
  const [x,y,w,h]=old;
  water.clearRect(...old);
  for(let j=y;j<y+h;j++)data.fill(0,4*(j*780+x),4*(j*780+x+w));
  old=null;
 }
 const head=trail[0];
 if(!head)return;
 const frame=moving?wave.taps+head.age:head.age-1;
 if(frame<0)return;
 const visible=panel.querySelector('img:not([hidden])');
 if(!visible.complete||!visible.naturalWidth)return;
 if(visible!==image){
  image=visible;
  water.drawImage(image,0,0,780,285);
  base=water.getImageData(0,0,780,285).data;
  water.clearRect(0,0,780,285);
 }
 const edge=[],round=x=>Math.sign(x)*Math.round(Math.abs(x));
 let left=head.x,right=head.x,top=head.y,bottom=head.y;
 for(let i=0;trail.length>1&&i<trail.length;i++){
  const c=trail[i],a=trail[Math.max(0,i-1)],b=trail[Math.min(trail.length-1,i+1)];
  const dx=5*(b.x-a.x),dy=6*(b.y-a.y),scale=wave.wake[c.age]/Math.sqrt(Math.max(1,dx*dx+dy*dy));
  const nx=round(dy*scale),ny=round(-dx*scale*5/6),light=Math.max(0,244-28*c.age-20*i);
  for(let k=0;k<(i<=3?4:2);k++){
   const sign=k&1?-1:1;
   const p=[c.x+sign*(k<2?nx:Math.trunc(nx*5/8)),c.y+sign*(k<2?ny:Math.trunc(ny*5/8)),k<2?light:Math.max(0,light-110)];
   if(i)glint(edge[k],p,k&1);
   edge[k]=p;
  }
  left=Math.min(left,c.x);right=Math.max(right,c.x);top=Math.min(top,c.y);bottom=Math.max(bottom,c.y);
 }
 const pts=wave.frames[frame];
 for(let i=0;i<pts.length;i+=8)
  plot(head.x+pts[i],head.y+pts[i+1],pts[i+2],pts[i+3],pts[i+4],pts[i+5],pts[i+6],pts[i+7]);
 const pad=moving?36:57;
 left=Math.max(0,left-pad);top=Math.max(0,top-pad);
 old=[left,top,Math.min(780,right+pad+1)-left,Math.min(285,bottom+pad+1)-top];
 water.putImageData(tile,0,0,...old);
}
function tick(now){
 raf=0;
 if(now-lastFrame<32){schedule();return}
 lastFrame=now;
 if(tip){
  const {x,y}=tip,dx=x-anchor.x,dy=y-anchor.y;
  if(dx*dx+dy*dy>=9){
   const steps=1+Math.floor(Math.max(Math.abs(dx),Math.abs(dy))/24);
   const count=Math.min(6,steps);
   trail.length=Math.min(trail.length,6-count);
   for(let i=count-1;i>=0;i--)
    trail.unshift({x:x-Math.trunc(i*dx/steps),y:y-Math.trunc(i*dy/steps),born:now-i*33});
   moving=true;
   anchor=tip;
  }
  tip=null;
 }
 for(let i=0;i<trail.length;i++){
  const c=trail[i];
  c.born=Math.min(c.born,now-i*33);
  c.age=Math.floor((now-c.born)/33);
  if(moving?c.age>=wave.wake.length:c.age>wave.taps){trail.length=i;break}
 }
 paintWater();
 if(trail.length)schedule();
}
function schedule(){if(!raf)raf=requestAnimationFrame(tick)}
let anchor;
function position(e){
 const b=panel.getBoundingClientRect();
 return {x:Math.min(779,Math.max(0,Math.floor(780*(e.clientX-b.left)/b.width))),
         y:Math.min(284,Math.max(0,Math.floor(285*(e.clientY-b.top)/b.height)))};
}
panel.addEventListener('pointerdown',e=>{
 if(still.matches||!e.isPrimary||e.button!==0)return;
 contact=e.pointerId;
 e.target.setPointerCapture(contact);
 anchor=position(e);
 trail=[{...anchor,born:performance.now()}];
 tip=null;moving=false;lastFrame=-Infinity;
 schedule();
});
panel.addEventListener('pointermove',e=>{
 if(e.pointerId!==contact)return;
 tip=position(e);
 schedule();
});
for(const type of ['pointerup','pointercancel','lostpointercapture'])
 panel.addEventListener(type,e=>{if(contact===e.pointerId)contact=null});
// Visual rehearsal of the performance pad. The sound bank remains a
// collection of recordings, independent of the pad's temporary values.
const marker=document.getElementById('marker').getContext('2d');
const pictures=[...document.querySelectorAll('#panels img')];
let padMode=0,keep=false,point=null,dragId=null;
function selectPad(mode){
 if(mode!==padMode)point=null;
 padMode=mode;
 showPanel(13);
}
function keepPad(){
 keep=!keep;
 if(!keep)point=null;
 drawPad();
}
function drawPad(){
 marker.clearRect(0,0,780,285);
 const shown=view.value==='13'&&!tips;
 document.getElementById('modes').hidden=!shown;
 document.querySelectorAll('#modes button').forEach((b,i)=>b.setAttribute('aria-pressed',String(i===3?keep:i===padMode)));
 if(!shown)return;
 if(keep&&pictures[28].naturalWidth)marker.drawImage(pictures[28],0,231,120,54,0,231,120,54);
 if(!point)return;
 const {x,y,lane}=point,up=(243-y)/171;
 const text=(x,w,txt,color,size=21)=>{
  marker.fillStyle='#090627';marker.fillRect(x-w/2,249,w,31);
  marker.font=size+'px Current, sans-serif';marker.textAlign='center';marker.fillStyle=color;
  marker.fillText(txt,x,271,w-4);
 };
 text(318,92,padMode===2?Math.round(100*(x-120)/659)+'%':['1/4','1/8','1/8T','1/16','1/16T','1/32'][lane],'#76fff0');
 text(450,150,keep?'HELD':'LIVE','#76fff0',16);
 text(730,92,Math.round(padMode===1?8+92*up:18+82*up)+'%','#ff7ddd');
 const u=Math.max(134,Math.min(765,x)),v=Math.max(86,Math.min(229,y));
 marker.fillStyle='#76fff0';marker.fillRect(u-14,v,29,1);
 marker.fillStyle='#ff7ddd';marker.fillRect(u,v-14,1,29);
 marker.drawImage(pearl,u-9,v-9,19,19);
 marker.fillStyle='white';marker.fillRect(u-2,v-2,5,5);
}
const pearl=new Image();pearl.src='@PEARL@';
function padMove(e,down){
 const pos=position(e),x=Math.max(120,pos.x),y=Math.min(243,Math.max(72,pos.y));
 let lane=Math.floor((x-120)/110);
 if(!down&&point&&x>=113+110*point.lane&&x<237+110*point.lane)lane=point.lane;
 point={x,y,lane};drawPad();
}
panel.addEventListener('pointerdown',e=>{
 if(!e.isPrimary||e.button!==0||view.value!=='13'||tips)return;
 const {x,y}=position(e);
 if(x<120||y<72||y>=244)return;
 dragId=e.pointerId;
 panel.setPointerCapture(dragId);
 padMove(e,true);
});
panel.addEventListener('pointermove',e=>{if(dragId===e.pointerId)padMove(e,false)});
for(const type of ['pointerup','pointercancel','lostpointercapture'])
 panel.addEventListener(type,e=>{
  if(dragId!==e.pointerId)return;
  dragId=null;
  if(!keep)point=null;
  drawPad();
 });
showPanel(0);selectTrack(0,false);
</script></body></html>'''
(build/'Mist-listen.html').write_text(page.replace('@TYPE@',data(root/'assets/MistCurrent-Regular.ttf','font/ttf')).replace('@PEARL@',data(root/'assets/gel.png','image/png')).replace('@IMAGES@',images).replace('@OPTIONS@',options).replace('@BANK@',bank).replace('@TABS@',buttons).replace('@TRACKS@',''.join(tracks)).replace('@URLS@',str(urls)).replace('@WAVES@',(build/'wave.json').read_text()))
# Four bars per sound. Overlap only the natural tails, then fade the final tail.
order = [0,1,2,3,5]
stride = round(16*60/138*44100)
mix = [0]*(2*stride*(len(order)-1)+len(samples[0]))
for i,index in enumerate(order):
    for j,x in enumerate(samples[index]):
        mix[2*i*stride+j]+=x
for j in range(22050):
    mix[-1-j]=round(mix[-1-j]*j/22050)
assert max(map(abs,mix))<32768
with wave.open(str(build/'Mist-demo.wav'),'wb') as dest:
    dest.setparams((2,2,44100,0,'NONE','not compressed'))
    dest.writeframes(array.array('h',mix).tobytes())
print('Player and medley',len(patches),'sounds,',len(mix)/88200,'seconds')
