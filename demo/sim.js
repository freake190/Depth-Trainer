// A pretend box: answers what the page asks, so the real page runs without hardware.
{
const base={target:80,minSt:30,reps:20,limit:0,holdGoal:30,maxHold:10,bpm:40,penalty:2,zapType:0,zapPower:1,zapLen:5,rwMode:1,rwEvery:5,rwPower:40,rwLen:10};
const G={bright:15,sound:1,outX:0,outI:0,direct:2,rwSig:5},P=[{...base},{...base,target:60}],names=['Player 1','Player 2'];
const clear={t:0,strokes:0,good:0,best:0,onBeat:0,hold:0,deep:0,depth:0,paused:0,warn:0,coming:0,count:0,win:0,stp:0,rw:0,cd:0,breathe:0,ph:0,streak:0};
let B={who:0,rv:1,screen:'menu',mode:1,cs:-1,csT:0,...clear},peak=88,len=2000;
const p=()=>P[B.who],rnd=(a,b)=>a+Math.random()*(b-a);
const reward=()=>{B.rw=p().rwLen*100},end=w=>{B.win=w;B.screen='result';B.warn=0;B.depth=0};
const next=()=>{B.ph=0;len=B.mode==3?60000/p().bpm:B.mode==2?rnd(6500,9000):rnd(1700,2500);peak=Math.random()<.14?p().target-rnd(8,22):Math.min(99,p().target+rnd(3,16))};
function warn(){if(!p().penalty||B.warn||B.cd>0||B.count>=5)return false;B.warn=3000;return true}
function stroke(){
  B.strokes++;const ok=peak>=p().target;
  if(ok){B.good++;B.streak++}else B.streak=0;
  if(B.mode==3&&Math.random()<.88)B.onBeat++;
  if(ok&&(p().rwMode==1||p().rwMode==2&&B.streak%p().rwEvery==0))reward();
  if(!ok&&p().penalty==2&&B.mode)warn();
  if(B.mode==1&&B.good>=p().reps){if(p().rwMode==3)reward();end(1)}
}
let was=Date.now();
function tick(){
  const n=Date.now(),dt=Math.min(300,n-was);was=n;
  B.cd=Math.max(0,B.cd-dt);B.rw=Math.max(0,B.rw-dt);
  if(B.warn){B.warn-=dt;if(B.warn<=0){B.warn=0;B.cd=30000;B.count++}}
  if(B.screen=='calib'&&(B.cs==1||B.cs==3)&&(B.csT-=dt)<=0)B.cs++;
  if(B.screen!='session'||B.paused)return;
  B.t+=dt;B.ph+=dt/len;
  if(B.ph>=1){stroke();next();if(B.screen!='session')return}
  const s=Math.sin(Math.PI*B.ph);B.depth=Math.round(peak*(B.mode==2?Math.min(1,s*2.2):s*s));B.best=Math.max(B.best,B.depth);
  if(B.depth>=p().target){B.hold+=dt;B.deep+=dt}else B.deep=0;
  B.breathe=B.mode==2&&B.deep>p().maxHold*1000?1:0;
  if(B.mode==2&&B.hold>=p().holdGoal*1000){reward();end(1)}
  else if(B.mode&&p().limit&&B.t>=p().limit*60000)end(0);
}
const state=()=>{const s=p();return{screen:B.screen,mode:B.mode,depth:B.depth,strokes:B.strokes,good:B.good,best:B.best,onBeat:B.onBeat,elapsed:B.t,hold:B.hold,breathe:B.breathe,paused:B.paused,warning:B.warn?1:0,wl:B.warn,cd:Math.ceil(B.cd/1000),rwo:B.rw?1:0,win:B.win,stp:B.stp,
  target:s.target,reps:s.reps,holdGoal:s.holdGoal,bpm:s.bpm,calibrated:1,vbat:3.95,ox:G.outX?5:0,oi:G.outI?4:0,od:[0,1,8][G.direct],sb:77,be:0,os:'ready',osc:200,rdy:1,rs:-58,so:1,cs:B.cs,cl:Math.ceil(B.csT/1000),mm:B.cs==2?96:214,tp:214,bs:96,cv:1,rv:B.rv,mem:88,wd:0,wr:0,ti:0,ta:0,dn:0,df:0,lk:0}};
function command(q){
  const c=q.get('c'),m=+q.get('m');
  if(c=='start'){B={...B,...clear,screen:'session',mode:m};next()}
  if(c=='stop'){B.warn=0;B.rw=0;if(B.screen=='session'){B.stp=1;end(0)}}
  if(c=='done'){B.screen='menu'}
  if(c=='pause')B.paused^=1;
  if(c=='mercy')B.warn=0;
  if(c=='penalty'&&!B.warn){if(B.cd>0)return'Too soon after the last one. Try again in '+Math.ceil(B.cd/1000)+' s';if(!warn())return'No more penalties in this session'}
  if(c=='reward')reward();
  if(c=='rtest'&&!G.direct&&!G.outX&&!G.outI)return'No toy is ready yet. See Connect';
  if(c=='sfpair')return'This is a demo. Pairing needs the real box';
  if(c=='cal'){B.screen='calib';B.cs=0}
  if(c=='calnext'){if(B.cs==4){B.screen='menu';B.cs=-1}else{B.cs++;B.csT=3000}}
  if(c=='calstop'){B.screen='menu';B.cs=-1}
  if(c=='who'){B.who=m;B.rv++}
  return'ok'
}
window.fetch=async(u,o={})=>{
  await new Promise(r=>setTimeout(r,rnd(8,30)));
  const url=new URL(u,'https://demo.invalid');let t='';
  if(url.pathname=='/state')t=JSON.stringify(state());
  else if(url.pathname=='/cmd')t=command(url.searchParams);
  else if(url.pathname=='/config')t='This is a demo. Nothing was saved';
  else if(o.method=='POST'){for(const[k,v]of o.body)(k in base?p():G)[k]=+v;B.rv++;t='Saved'}
  else t=JSON.stringify({...p(),...G,ssid:'Home WiFi',toy:'',sid:'',who:B.who,rv:B.rv,names,fw:'v1.1.4 (Public)',rr:''});
  return{text:async()=>t,json:async()=>JSON.parse(t)}
};
window.EventSource=class{constructor(){this.i=setInterval(()=>{tick();this.onmessage&&this.onmessage({data:JSON.stringify(state())})},80)}close(){clearInterval(this.i)}};
}
