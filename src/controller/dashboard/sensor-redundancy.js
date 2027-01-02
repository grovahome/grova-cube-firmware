let redundancyRequest=0;
let confirmedRedundancy=null,previousRedundancy=null;
function clearRedundancyResult(){
 ++redundancyRequest;confirmedRedundancy=null;previousRedundancy=null;
 el('redundancyResult').textContent='';el('rememberRedundancy').disabled=true;
 el('redundancyChanges').replaceChildren();
}
function redundancyKey(board){return 'grova.redundancy.preview.v1:'+board;}
let savedRedundancy=null,serialCheck=0;
async function redundancySerials(board,boot,sources){
 const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
 if(!response.ok||data?.version!==1||data.cube_id!==board||data.boot_session_id!==boot||!Array.isArray(data.items))
  throw Error('Seriennummern nicht verfügbar.');
 return sources.map(source=>{
  const rows=data.items.filter(d=>d?.source===source);
  const serial=rows.length===1?rows[0].serial_hex:null;
  return typeof serial==='string'&&/^(?:[0-9a-f]{8}|[0-9a-f]{12})$/i.test(serial)?serial.toUpperCase():null;
 });
}
async function checkSavedSerials(){
 const request=++serialCheck,saved=savedRedundancy,label=el('redundancyIdentity');
 label.textContent='';
 if(!el('sensorRedundancy').open||!saved?.serials?.some(Boolean))return;
 const board=state?.cube_id,boot=state?.boot_session_id;
 const current=()=>request===serialCheck&&connected&&state?.cube_id===board&&state?.boot_session_id===boot;
 if(!connected)return;
 try{
  const now=await redundancySerials(board,boot,saved.sources);
  if(!current())return;
  translatedNote(label,()=>saved.sources.map((source,i)=>{
   if(!saved.serials[i]||now[i]===saved.serials[i])return '';
   return source+' · '+(!now[i]?uiText('redNoSerial'):uiFormat('redChanged',{saved:saved.serials[i],now:now[i]}));
  }).filter(Boolean).join(' '));
 }catch{if(current())uiNote(label,'redUnavailableSerial');}
}
function loadRedundancy(board){
 const controls=['redundancySignal','redundancyPrimary','redundancyFallback','redundancyQuorum','redundancySpread'];
 savedRedundancy=null;++serialCheck;el('redundancyIdentity').textContent='';
 let values=['climate.temperature_c','','',1,''],saved=false;
 try{
  const p=JSON.parse(localStorage.getItem(redundancyKey(board)));
  if(p&&Array.from(el(controls[0]).options).some(o=>o.value===p.signal)&&
     Array.isArray(p.sources)&&p.sources.length===2&&p.sources[0]!==p.sources[1]&&
     p.sources.every(s=>typeof s==='string'&&s.length>0&&s.length<40)&&
     [1,2].includes(p.quorum)&&Number.isFinite(p.max_spread)&&p.max_spread>=0){
   values=[p.signal,...p.sources,p.quorum,p.max_spread];saved=true;
   if(Array.isArray(p.serials)&&p.serials.length===2&&p.serials.every(v=>v===null||
      (typeof v==='string'&&/^(?:[0-9A-F]{8}|[0-9A-F]{12})$/.test(v))))savedRedundancy=p;
  }
 }catch(e){}
 controls.forEach((id,i)=>el(id).value=values[i]);
 el('forgetRedundancy').disabled=!saved;
 if(saved)uiNote('redundancyStorage','redLoaded');else el('redundancyStorage').textContent='';
 clearRedundancyResult();
}
async function rememberRedundancy(){
 if(!connected||!confirmedRedundancy||confirmedRedundancy.board!==state?.cube_id)return;
 const confirmed=confirmedRedundancy,boot=state.boot_session_id;
 let serials;
 try{serials=await redundancySerials(confirmed.board,boot,confirmed.policy.sources);}
 catch(e){
  if(confirmed===confirmedRedundancy)uiNote('redundancyStorage','redNoSave');
  return;
 }
 if(!connected||confirmed!==confirmedRedundancy||boot!==state.boot_session_id)return;
 const saved={...confirmed.policy,serials:serials.map((serial,i)=>serial||
  savedRedundancy?.serials[savedRedundancy.sources.indexOf(confirmed.policy.sources[i])]||null)};
 try{
  localStorage.setItem(redundancyKey(state.cube_id),JSON.stringify(saved));
  savedRedundancy=saved;checkSavedSerials();
  el('forgetRedundancy').disabled=false;uiNote('redundancyStorage','redStored');
 }catch{uiNote('redundancyStorage','redStorage');}
}
function forgetRedundancy(){
 if(!state?.cube_id)return;
 try{
  localStorage.removeItem(redundancyKey(state.cube_id));
  savedRedundancy=null;checkSavedSerials();
  el('forgetRedundancy').disabled=true;uiNote('redundancyStorage','redDeleted');
 }catch{uiNote('redundancyStorage','redStorage');}
}
function noteRedundancy(decision){
 const list=el('redundancyChanges');
 const prior=previousRedundancy;previousRedundancy=decision;
 if(JSON.stringify(prior)===JSON.stringify(decision)&&list.childElementCount)return;
 const row=document.createElement('li'),date=new Date();
 translatedNote(row,()=>date.toLocaleTimeString(eventLanguages[uiLanguage].locale)+' · '+
  (decision===null?uiText('redUnavailable'):(prior===null?uiText('redInitial'):redundancyDecision(prior)+' → ')+
   redundancyDecision(decision)));
 list.prepend(row);if(list.childElementCount>12)list.lastElementChild.remove();
}
function interruptRedundancy(){
 ++serialCheck;el('redundancyIdentity').textContent='';
 ++redundancyRequest;confirmedRedundancy=null;el('rememberRedundancy').disabled=true;
 if(el('redundancyChanges').childElementCount){
  noteRedundancy(null);uiNote('redundancyResult','redBroken');
 }
}
function refreshRedundancySources(){
 const signal=el('redundancySignal').value,list=el('redundancySources');
 list.replaceChildren();
 for(const device of state?.devices||[]){
  if(device.source&&device.signals?.some(s=>s.id===signal))list.append(new Option(device.source));
 }
}
function validateRedundancy(data,policy){
 const rows=data.observations;
 if(data.quorum!==policy.quorum||!Array.isArray(rows)||rows.length!==policy.sources.length||
    !rows.every((row,i)=>row?.source===policy.sources[i]&&['OK','MISSING','STALE','INVALID'].includes(row.quality)))
  throw Error('redOrder');
 const fresh=rows.filter(row=>row.quality==='OK'&&row.timing!=='unknown_sample_time');
 if(fresh.length!==data.valid_sources||fresh.some(row=>!isUint32(row.age_ms)||row.age_ms>=10000||
    row.timing!==undefined||!Number.isFinite(row.value)))throw Error('redAge');
 const ages=fresh.map(row=>row.age_ms),values=fresh.map(row=>row.value);
 const skew=fresh.length?Math.max(...ages)-Math.min(...ages):undefined;
 if(data.sample_skew_ms!==skew||data.max_sample_skew_ms!==2000)throw Error('redSkewError');
 // ArduinoJson exports the measurements and their difference at different precision.
 if(values.length){
  const spread=Math.max(...values)-Math.min(...values);
  const tolerance=values.length>1?1.1e-6*Math.max(...values.map(Math.abs)):0;
  if(!Number.isFinite(data.spread)||data.spread<0||Math.abs(data.spread-spread)>tolerance)throw Error('redMismatch');
 }else if(Object.hasOwn(data,'spread'))throw Error('redMismatch');
 const selected=fresh[0],reason=fresh.length<policy.quorum?'below_quorum':
  skew>data.max_sample_skew_ms?'sample_skew':data.spread>policy.max_spread?'disagreement':
  selected===rows[0]?'primary':'fallback';
 const accepted=reason==='primary'||reason==='fallback';
 if(data.state!==reason||(accepted?
    data.selected_source!==selected.source||data.value!==selected.value:
    Object.hasOwn(data,'selected_source')||Object.hasOwn(data,'value')))throw Error('redMismatch');
}
function redundancyDecision(decision){
 const [key,source]=decision;
 return uiText(key)+(source?' · '+source:'');
}
function redundancySummary(data,policy,key){
 const m=n=>n.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:7});
 return redundancyDecision([key,data.selected_source])+(data.selected_source?uiText('redSelected')+m(data.value):'')+
  uiFormat('redCount',{n:data.valid_sources,total:policy.sources.length})+
  (Number.isFinite(data.spread)?uiText('redDifference')+m(data.spread):'')+
  (data.valid_sources>1?uiFormat('redTiming',{distance:m(data.sample_skew_ms)+' ms',limit:m(data.max_sample_skew_ms)+' ms'}):'');
}
async function previewRedundancy(){
 const result=el('redundancyResult'),request=++redundancyRequest,board=state?.cube_id,boot=state?.boot_session_id;
 const sources=[el('redundancyPrimary').value.trim(),el('redundancyFallback').value.trim()];
 const policy={signal:el('redundancySignal').value,sources,quorum:Number(el('redundancyQuorum').value),
  max_spread:Number(el('redundancySpread').value)};
 confirmedRedundancy=null;el('rememberRedundancy').disabled=true;
 if(!connected||!boot||!board){uiNote(result,'redOffline');noteRedundancy(null);return;}
 if(!sources.every(Boolean)||sources[0]===sources[1]){uiNote(result,'redDistinct');return;}
 if(!achievableQuorum(policy)){uiNote(result,'rQuorumTime');return;}
 const current=()=>request===redundancyRequest&&connected&&board===state?.cube_id&&boot===state.boot_session_id;
 try{
  const {response,data}=await apiRequest('/api/v1/sensors/redundancy/preview',{method:'POST',
   headers:{'Content-Type':'application/json'},body:JSON.stringify(policy)});
  if(!current())return;
  const labels={primary:'redPrimary',fallback:'redFallback',below_quorum:'redBelow',
   disagreement:'redDisagree',sample_skew:'redSkew'};
  if(!response.ok||data?.cube_id!==board||data.boot_session_id!==boot||data.signal!==policy.signal||!Object.hasOwn(labels,data.state))
   throw Error('redInvalid');
  validateRedundancy(data,policy);
  const key=labels[data.state];
  translatedNote(result,()=>redundancySummary(data,policy,key));
  confirmedRedundancy={board,policy};el('rememberRedundancy').disabled=false;
  noteRedundancy([key,data.selected_source]);
 }catch(error){
  if(current()){
   uiNote(result,['redOrder','redAge','redSkewError','redMismatch'].includes(error.message)?error.message:'redInvalid');
   noteRedundancy(null);
  }
 }
}
