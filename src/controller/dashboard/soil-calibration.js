// Never bind a profile to an unlabelled board by port alone. Its saved
// draft needs explicit selection on each connection and tab reload.
const soilCalibration=(()=>{
 let draft=null;
 const temporary=new Map(),indices=[0,1,2,3];
 const code=n=>Number.isInteger(n)&&n>=0&&n<=31;
 function profileOK(p){
  return typeof p?.substrate==='string'&&p.substrate.trim()&&new TextEncoder().encode(p.substrate).length<=32&&
   Number.isInteger(p.mask)&&p.mask>0&&p.mask<=15&&[p.dry,p.wet,p.capdac].every(a=>Array.isArray(a)&&a.length===4)&&
   indices.every(i=>!(p.mask&(1<<i))||code(p.capdac[i])&&p.dry[i]!==p.wet[i]&&
    [p.dry[i],p.wet[i]].every(v=>Number.isFinite(v)&&Math.abs(v-3.125*p.capdac[i])<15));
 }
 function describe(s){
  const e=s.eeprom||{},blank=e.state==='blank'&&e.id==='blank'&&e.a==='blank'&&e.b==='blank';
  const known=e.id==='valid'&&e.hardware===2&&/^[\da-f]{16}$/i.test(e.serial)&&!/^(?:0{16}|f{16})$/i.test(e.serial);
  const base=known&&e.state==='valid'&&profileOK(e.profile)?e.profile:null;
  const eligible=isUint32(s.instance)&&s.instance>0&&(blank||known&&(!!base||e.state==='empty'));
  const location=state.cube_id+':'+(blank?'port'+s.channel:e.serial);
  const storage='grova.soil.v1:'+location;
  const binding=JSON.stringify([e.hardware,e.generation,base]);
  const session=JSON.stringify([location,state.boot_session_id,s.channel,s.instance,binding]);
  let raw=null,saved=null;
  if(eligible)try{
   raw=localStorage.getItem(storage);
   const record=JSON.parse(raw);
   if(record?.binding===binding&&profileOK(record.profile)&&record.profile.mask===15)saved=record.profile;
  }catch{}
  const own=eligible&&(!blank||temporary.get(session)===raw)?saved:null;
  const profile=own||base;
  const note=profile?(own?'soilOwn':profile.factory?'soilFactory':'soilAuto'):
   eligible?'soilNoProfile':e.state==='reading'?'soilReading':e.state==='io_error'?'soilMemoryFault':'soilUnverified';
  return {session,binding,storage,eligible,blank,base,profile,saved,raw,own,note};
 }
 function snapshot(s){
  const zones=indices.map(i=>s.zones.find(z=>z?.zone===i+1));
  const values=zones.map(z=>s.status!=='stale'&&Number.isFinite(z?.pf)&&isUint32(z.age_ms)&&measurementCurrent(z.age_ms)?z.pf:null);
  const caps=zones.map(z=>z?.capdac),status=s.status==='ok'&&values.includes(null)?'stale':s.status;
  const e=s.eeprom?describe(s):null;
  const fresh=status==='ok'&&isUint32(s.sample_ms)&&s.zones.length===4&&caps.every(code)&&
   values.every((v,i)=>Math.abs(v-caps[i]*3.125)<15)&&Math.max(...zones.map(z=>z.age_ms))-Math.min(...zones.map(z=>z.age_ms))<=2000;
  const p=e?.profile;
  const mismatch=p&&fresh&&caps.some((n,i)=>(p.mask&(1<<i))&&p.capdac[i]!==n);
  const relative=values.map((v,i)=>{
   if(!p||!fresh||mismatch||!(p.mask&(1<<i)))return null;
   const percent=100*(v-p.dry[i])/(p.wet[i]-p.dry[i]);
   return Number.isFinite(percent)?percent:null;
  });
  return {channel:s.channel,status,values,caps,time:s.sample_ms,e,fresh,mismatch,relative};
 }
 function caption(s){
  const e=s.e;
  if(!e)return uiText('soilRaw');
  const name=uiText(e.note)+(e.profile?' · '+e.profile.substrate:'');
  return name+(s.mismatch?' · '+uiText('soilRangeMismatch'):'');
 }
 const bound=v=>Math.min(100,Math.max(0,v));
 function paint(card,s){
  const ok=s.status==='ok';
  const key=ok?'sensorReady':s.status==='stale'?'stale':s.status==='saturated'?'soilLimit':
   s.status==='ranging'?'soilRange':'waitReading';
  sensorHeading(card,{channel:s.channel,source:true,address:80,type:'FDC1004'},'Soil',uiText(key),ok,true);
  const calibrated=s.relative.filter(Number.isFinite);
  if(calibrated.length){
   const summary=document.createElement('div');
   summary.className='soil-avg';
   summary.textContent=calibrated.length===4?uiFormat('soilMean',{mean:uiMeasure(Math.round(calibrated.reduce((a,b)=>a+bound(b),0)/4),'%')}):uiText('soilRelative');
   card.append(summary);
  }
  for(let i=3;i>=0;i--){
   const pf=s.values[i],v=s.relative[i],raw=pf===null?'—':uiMeasure(pf,'pF');
   const title='Z0'+(i+1)+(i===3?' · '+uiText('soilTop'):i===0?' · '+uiText('soilBottom'):'');
   const node=row(card,title,v===null?raw:uiMeasure(Math.round(bound(v)),'%'));
   node.classList.add('sensor-reading');
   if(v!==null){
    const info=document.createElement('small');
    info.className='soil-detail';info.textContent=raw;
    node.lastChild.append(info);
   }
  }
  const note=document.createElement('small');
  note.textContent=caption(s)+(calibrated.some(v=>v!==bound(v))?' · '+uiText('soilOutside'):'');
  card.append(note);
  if(!s.e)return;
  const cta=button(card,uiText(!s.e.eligible?'soilCheck':s.e.profile?'soilChange':'soilStart'),()=>open(s.channel));
  cta.dataset.soilCalibrate=s.channel;
  cta.type='button';
  cta.setAttribute('aria-haspopup','dialog');
  if(s.e.eligible&&!s.e.profile)cta.className='primary';
 }
 function current(channel){
  const s=freshSetupStatus()&&soilDevices(state).find(s=>s.channel===channel);
  return s?snapshot(s):null;
 }
 function open(channel){
  const s=current(channel);
  if(!s?.e)return;
  const dialog=el('soilDialog'),e=s.e;
  draft={channel,session:e.session,raw:e.raw};
  el('soilSubstrate').value=e.profile?.substrate||'';
  el('soilContext').textContent=sensorPort(s)+' · '+caption(s);
  el('soilClose').onclick=()=>dialog.close();
  dialog.onclose=()=>{if(!dialog.open)draft=null;};
  el('soilDry').onclick=()=>start('dry');
  el('soilWet').onclick=()=>start('wet');
  el('soilSave').onclick=()=>save('apply');
  el('soilReset').onclick=()=>save('reset');
  el('soilRecall').onclick=()=>save('recall');
  update(s);dialog.showModal();
 }
 function valid(d,s){
  if(!s?.e||d.session!==s.e.session||d.raw!==s.e.raw)d.invalid=true;
  return !d.invalid&&s.e.eligible;
 }
 function start(phase){
  const d=draft,s=current(d.channel);
  if(!valid(d,s)||!s.fresh||d.batch||phase==='wet'&&!d.dry)return update(s);
  if(phase==='dry')d.dry=null;
  d.wet=null;d.issue='';
  d.batch={phase,last:s.time,caps:s.caps,rows:[]};
  update(s);
 }
 function collect(d,s){
  const b=d.batch;
  if(!s.fresh||s.caps.some((v,i)=>v!==b.caps[i]||d.dry&&v!==d.dry.caps[i])){
   d.batch=null;d.dry=null;d.issue=uiText(!s.fresh?'soilWait':'soilDac');return;
  }
  const elapsed=(s.time-b.last)>>>0;
  if(!elapsed)return;
  if(elapsed>10000){d.batch=null;d.issue=uiText('soilWait');return;}
  b.last=s.time;b.rows.push(s.values);
  if(b.rows.length<5)return;
  const sorted=indices.map(i=>b.rows.map(a=>a[i]).sort((a,b)=>a-b));
  d[b.phase]={caps:b.caps,values:sorted.map(a=>a[2]),noise:sorted.map(a=>a[4]-a[0])};
  d.batch=null;
  if(d.wet){
   const bad=indices.find(i=>Math.abs(d.wet.values[i]-d.dry.values[i])<=2*Math.max(d.wet.noise[i],d.dry.noise[i]));
   if(bad!==undefined){
    d.wet=null;d.issue=uiFormat('soilNoise',{zone:'Z0'+(bad+1)});
   }
  }
 }
 function update(s){
  const d=draft;
  if(!d)return;
  const usable=valid(d,s);
  el('soilForm').hidden=!usable;
  const notice=el('soilNotice');
  if(!usable){
   d.batch=null;
   notice.textContent=d.invalid?uiText('soilChanged'):'';
   return;
  }
  const e=s.e;
  if(d.batch)collect(d,s);
  const mismatch=d.dry&&s.fresh&&s.caps.some((n,i)=>n!==d.dry.caps[i]);
  if(mismatch){d.dry=null;d.wet=null;d.issue=uiText('soilDac');}
  const locked=!!d.batch||!s.fresh;
  const step=d.wet?3:d.dry?2:1;
  el('soilStep').textContent=uiFormat('soilStep',{n:step});
  el('soilGuide').textContent=uiText(['soilDryGuide','soilWetGuide','soilReviewGuide'][step-1]);
  el('soilScope').textContent=uiText(e.blank?'soilTemporary':'soilStorage')+
   (e.saved&&!e.own?' '+uiText('soilConfirmPort'):'');
  const reset=el('soilReset'),recall=el('soilRecall'),dry=el('soilDry'),wet=el('soilWet'),apply=el('soilSave');
  reset.hidden=!e.own||!!d.batch;
  reset.textContent=uiText(e.base?'soilFromSensor':'soilResetLocal');
  recall.hidden=!e.saved||!!e.own||!!d.batch;
  recall.textContent=uiFormat('soilRecall',{name:e.saved?.substrate});
  recall.disabled=locked||!!e.saved&&s.caps.some((c,i)=>e.saved.capdac[i]!==c);
  dry.disabled=wet.disabled=apply.disabled=locked;
  dry.textContent=uiText(d.dry?'soilDryAgain':'soilDry');
  wet.textContent=uiText(d.wet?'soilWetAgain':'soilWet');
  dry.className=d.dry?'':'primary';wet.className=d.wet?'':'primary';
  wet.hidden=!d.dry;apply.hidden=!d.wet;
  notice.textContent=d.batch?uiFormat('soilCollect',{n:d.batch.rows.length}):!s.fresh?uiText('soilWait'):d.issue||'';
  const review=el('soilReview');
  review.replaceChildren();
  if(d.wet){
   const header=document.createElement('small');
   header.textContent=uiText('soilPair');review.append(header);
   for(let i=3;i>=0;i--)row(review,'Z0'+(i+1),uiMeasure(d.dry.values[i])+' → '+uiMeasure(d.wet.values[i]));
  }
 }
 function save(mode){
  const d=draft,s=current(d.channel);
  if(!valid(d,s)||d.batch||!s.fresh&&mode!=='reset')return update(s);
  const e=s.e;
  const p=mode==='recall'?e.saved:mode==='apply'&&d.dry&&d.wet?
   {substrate:el('soilSubstrate').value.trim(),mask:15,dry:d.dry.values,wet:d.wet.values,capdac:d.dry.caps}:null;
  if(mode!=='reset'){
   if(!profileOK(p)){
    d.issue=uiText('soilNameNeeded');el('soilSubstrate').focus();return update(s);
   }
   if(s.caps.some((c,i)=>p.capdac[i]!==c)){d.issue=uiText('soilDac');return update(s);}
  }
  try{
   const raw=p?JSON.stringify({binding:e.binding,profile:p}):null;
   if(localStorage.getItem(e.storage)!==e.raw){d.invalid=true;return update(s);}
   if(raw)localStorage.setItem(e.storage,raw);
   else localStorage.removeItem(e.storage);
   if(e.blank&&raw)temporary.set(e.session,raw);
   else temporary.delete(e.session);
  }catch{d.issue=uiText('soilStoreError');return update(s);}
  el('soilDialog').close();draft=null;
  renderSoil(freshSetupStatus());
 }
 function render(fresh){
  const entries=fresh?soilDevices(state).map(snapshot):[];
  for(const k of temporary.keys())if(!entries.some(s=>s.e?.session===k&&s.e?.eligible))temporary.delete(k);
  if(draft)update(entries.find(s=>s.channel===draft.channel));
  for(const container of [el('soilList'),el('soilOverview')]){
   container.hidden=!entries.length;
   const wanted=new Set(entries.map(s=>s.channel));
   for(const card of [...container.children])if(!wanted.has(Number(card.dataset.channel)))card.remove();
   for(const s of entries){
    let card=container.querySelector('[data-channel="'+s.channel+'"]');
    if(!card){
     card=document.createElement('article');card.tabIndex=-1;
     card.dataset.channel=s.channel;container.append(card);
    }
    const sig=JSON.stringify([uiLanguage,s.status,s.values,s.relative,s.e?.note,s.e?.profile,s.mismatch]);
    if(card.soilSignature===sig)continue;
    const focused=card.contains(document.activeElement)&&card!==document.activeElement;
    card.soilSignature=sig;card.replaceChildren();paint(card,s);
    if(focused)card.querySelector('button')?.focus({preventScroll:true});
   }
  }
 }
 return {render};
})();
function renderSoil(fresh){soilCalibration.render(fresh);}
