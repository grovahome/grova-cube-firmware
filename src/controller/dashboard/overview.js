const seenOverviewSignals=new Set(),hiddenOverviewSignals=new Set(),wideOverviewSignals=new Set();
const rememberedPhysicalSensors=new Map();
let dashboardCardOrder=[];
const dashboardCardSources=new Map(),visibleSourceCards=new Set();
function dashboardCardsStorageKey(cubeId){return 'grova.dashboard.hidden-signals.v1:'+cubeId;}
let loadedLayout=null;
function dashboardLayoutChanged(){
 try{return !!state?.cube_id&&localStorage.getItem(dashboardCardsStorageKey(state.cube_id))!==loadedLayout;}
 catch{return false;} // The normal save path reports session-only storage.
}
function useStoredLayout(value){
 loadedLayout=value;
 let saved;
 try{saved=JSON.parse(value);}catch{} // Fall back to the default layout.
 applyDashboardCards(saved);
}
function loadDashboardCards(cubeId){
 let value=null;
 try{if(cubeId)value=localStorage.getItem(dashboardCardsStorageKey(cubeId));}catch{}
 useStoredLayout(value);
 layoutNote('');
 el('dashboardLayoutFile').value='';
 clearDashboardBackup();
}
function applyDashboardCards(saved){
 visibleSourceCards.clear();
 hiddenOverviewSignals.clear();wideOverviewSignals.clear();
 dashboardCardOrder=[];dashboardCardSources.clear();
  const hidden=Array.isArray(saved)?saved:saved?.hidden;
  if(Array.isArray(hidden))for(const id of hidden.slice(0,64)){
   if(typeof id==='string'&&id.length<=100)hiddenOverviewSignals.add(id);
  }
  if(Array.isArray(saved?.wide))for(const id of saved.wide.slice(0,512)){
   if(typeof id==='string'&&id.length<=100)wideOverviewSignals.add(id);
  }
  const sourceCards=saved?.sourceCards??saved?.virtual;
  if(Array.isArray(sourceCards))for(const id of sourceCards.slice(0,512)){
   if(typeof id==='string'&&id.length<=100)visibleSourceCards.add(id);
  }
  if(Array.isArray(saved?.sources))for(const entry of saved.sources.slice(0,64)){
   if(Array.isArray(entry)&&entry.length===2&&entry.every(value=>typeof value==='string'&&value.length<=80)){
    dashboardCardSources.set(...entry);
   }
  }
  if(Array.isArray(saved?.order)){
   dashboardCardOrder=[...new Set(saved.order.slice(0,512).filter(id=>typeof id==='string'&&id.length<=100))];
  }
}
function dashboardCardLayout(){
 return {hidden:[...hiddenOverviewSignals],order:[...dashboardCardOrder],wide:[...wideOverviewSignals],
  sources:[...dashboardCardSources],sourceCards:[...visibleSourceCards]};
}
function validDashboardLayout(layout){
 const id=(value,max)=>typeof value==='string'&&value.length>0&&value.length<=max&&
  !/[^a-zA-Z0-9_.@/|\-]/.test(value);
 const keys=['hidden','order','wide','sourceCards','sources'];
 if(!layout||Object.keys(layout).length!==keys.length||!keys.every(key=>Array.isArray(layout[key])))return false;
 for(const [key,limit] of [['hidden',64],['order',512],['wide',512],['sourceCards',512]]){
  if(layout[key].length>limit||!layout[key].every(value=>id(value,100)))return false;
 }
 return layout.sources.length<=64&&layout.sources.every(entry=>
  Array.isArray(entry)&&entry.length===2&&entry.every(value=>id(value,80)));
}
const dashboardBackupLimit=12288;
let dashboardBackup=null,dashboardBackupGeneration=0;
function clearDashboardBackup(){
 dashboardBackupGeneration++;
 dashboardBackup=null;
 el('dashboardBackupStatus').textContent='';
 el('applyDashboardBackup').disabled=true;
 el('checkDashboardBackup').disabled=true;
}
function exportDashboardLayout(){
 const layout=dashboardCardLayout(),status=el('dashboardBackupStatus');
 const backup={format:'grova-dashboard-layout',version:1,layout};
 if(!validDashboardLayout(layout)||new TextEncoder().encode(JSON.stringify(backup)).byteLength>dashboardBackupLimit){
  uiNote(status,'layoutBackupLarge');
  return;
 }
 downloadJson(backup,'grova-dashboard-layout.json',dashboardBackupLimit,0);
 uiNote(status,'layoutBackupDone');
}
async function previewDashboardLayout(file){
 clearDashboardBackup();
 if(!file||!state?.cube_id)return;
 const generation=dashboardBackupGeneration,status=el('dashboardBackupStatus');
 try{
  if(file.size>dashboardBackupLimit)return uiNote(status,'layoutBackupFileSize');
  const bytes=await file.arrayBuffer();
  if(generation!==dashboardBackupGeneration)return;
  const saved=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
  if(saved?.format!=='grova-dashboard-layout'||saved.version!==1||
     Object.keys(saved).length!==3||!validDashboardLayout(saved.layout)){
   return uiNote(status,'layoutBackupBad');
  }
  dashboardBackup=saved.layout;
  uiNote(status,'layoutBackupInfo',{cards:saved.layout.sourceCards.length,
   hidden:saved.layout.hidden.length,sources:saved.layout.sources.length});
  el('applyDashboardBackup').disabled=false;
  gateDashboardLayout();
 }catch{
  if(generation===dashboardBackupGeneration)uiNote(status,'layoutBackupBad');
 }
}
async function checkDashboardBackup(){
 if(!connected||busy||dashboardLayoutBusy||!dashboardBackup)return;
 const backup=dashboardBackup,generation=dashboardBackupGeneration;
 const {cube_id,boot_session_id}=state,label=el('dashboardBackupStatus');
 const current=()=>connected&&state?.cube_id===cube_id&&state.boot_session_id===boot_session_id&&
  generation===dashboardBackupGeneration&&backup===dashboardBackup;
 dashboardLayoutBusy=true;gateDashboardLayout();
 try{
  const snapshot=await apiRequest('/api/v1/dashboard/layout',{cache:'no-store'});
  if(!current())return;
  const revision=snapshot.data.revision;
  if(!snapshot.response.ok||!isUint32(revision))throw Error();
  const {response,data}=await apiRequest('/api/v1/configuration/restore/preview',{method:'POST',
   headers:{'Content-Type':'application/json'},body:JSON.stringify({expected_revision:revision,
    backup:{format:'grova-dashboard-layout',version:1,layout:backup}})});
  if(!current())return;
  if(!response.ok||data.valid!==true||data.scope!=='dashboard_layout'||data.expected_revision!==revision||
    data.boot_session_id!==boot_session_id)throw Error();
  if(restoreSpaceProblem(data,label,backup))return;
  uiNote(label,'layoutBackupChecked',{revision});
 }catch{if(current())uiNote(label,'restoreFailed');}
 finally{dashboardLayoutBusy=false;gateDashboardLayout();}
}
function restoreDashboardLayout(){
 if(!dashboardBackup||!state?.cube_id)return;
 const issue=replaceDashboardLayout(dashboardBackup);
 if(el('dashboardCardChoices').childElementCount)refreshDashboardEditor();
 if(issue==='layoutUpdated')return uiNote('dashboardBackupStatus',issue);
 clearDashboardBackup();
 el('dashboardLayoutFile').value='';
 uiNote('dashboardBackupStatus',issue?'layoutBackupUnsaved':'layoutBackupApplied');
}
// A storage event can arrive after a click. Check the actual value immediately
// before writing and discard only this attempted edit if another tab got there first.
function storeDashboardLayout(write=true){
 if(!state?.cube_id)return 'noStorage';
 try{
  const key=dashboardCardsStorageKey(state.cube_id),previous=localStorage.getItem(key);
  if(previous!==loadedLayout){
   useStoredLayout(previous);
   return 'layoutUpdated';
  }
  if(write){
   const value=JSON.stringify(dashboardCardLayout());
   if(value!==loadedLayout)localStorage.setItem(key,value);
   loadedLayout=value;
  }
  return '';
 }catch{return 'noStorage';}
}
function redrawDashboardLayout(sources){
 renderSensors(state);
 if(sources){
  renderNamedClimate(state.virtual_sensors);
  updateSensorAssistant();
 }
}
function saveDashboardCards(sources=false){
 const issue=storeDashboardLayout();
 layoutNote(issue);
 redrawDashboardLayout(sources||issue==='layoutUpdated');
 return issue;
}
function replaceDashboardLayout(layout){
 applyDashboardCards(layout);
 return saveDashboardCards(true);
}
let dashboardLayoutBusy=false;
function selectResetScope(){
 const scope=el('resetScope').value;
 for(const panel of el('resetPanel').querySelectorAll('[data-reset]'))panel.hidden=panel.dataset.reset!==scope;
 layoutNote('',el('resetLayoutStatus'));
}
function gateDashboardLayout(){
 const disabled=!connected||busy||dashboardLayoutBusy;
 el('checkDashboardBackup').disabled=disabled||!dashboardBackup;
 for(const id of ['loadSharedDashboard','saveSharedDashboard'])el(id).disabled=disabled;
 for(const id of ['resetSharedDashboard','resetSystemDashboard'])el(id).disabled=disabled||!state?.boot_session_id||coreChanged;
 el('resetFields').disabled=coreChanged||dashboardLayoutBusy||busy;
}
async function syncDashboardLayout(action,status=el('dashboardLayoutStatus')){
 if(!connected||!state||busy||dashboardLayoutBusy)return;
 if(action==='reset'&&(!state.boot_session_id||!confirm(uiText('confirmLayout'))))return;
 const note=key=>layoutNote(key,status);
 const {cube_id,boot_session_id}=state;
 const layout=action==='reset'?undefined:dashboardCardLayout();
 dashboardLayoutBusy=true;
 gateDashboardLayout();
 note(action==='load'?'loading':'updating');
 try{
  const {response,data}=await apiRequest('/api/v1/dashboard/layout',{cache:'no-store'});
  if(!connected||state?.cube_id!==cube_id||state.boot_session_id!==boot_session_id){
   throw Error(uiText('changed'));
  }
  if(!response.ok||data.version!==1||!isUint32(data.revision))throw Error(uiText('unavailable'));
  // Compare the live cards, including edits that could not be saved in browser storage.
  if(layout&&JSON.stringify(dashboardCardLayout())!==JSON.stringify(layout))return note('planKeep');
  if(action==='save'&&storeDashboardLayout(false)==='layoutUpdated'){
   redrawDashboardLayout(true);
   return note('layoutUpdated');
  }
  if(action!=='load'){
   const cmd=action==='reset'?'reset_dashboard_layout':'set_dashboard_layout';
   const ok=await send({cmd,layout,expected_layout_revision:data.revision,boot_session_id,confirm:action==='reset'?true:undefined});
   if(ok)note(action==='reset'?'layoutReset':'layoutSaved');
   else{note('');status.textContent=el('message').textContent;}
  }else if(data.layout===null){
   note('emptyLayout');
  }else{
   if(!validDashboardLayout(data.layout)){
    throw Error(uiText('invalidLayout'));
   }
   note(replaceDashboardLayout(data.layout)||'loaded');
  }
 }catch(error){note('');status.textContent=error.message;}
 finally{dashboardLayoutBusy=false;gateDashboardLayout();}
}
function setSourceCards(keys,show,plan=null){
 // A multi-signal sensor is one layout edit, with a single save and redraw.
 if(show&&new Set([...visibleSourceCards,...keys]).size>512){
  layoutNote('layoutBackupLarge');
  return 'layoutBackupLarge';
 }
 if(plan){
  if(plan.first){
   const order=[...new Set([...keys,...dashboardCardOrder])];
   if(order.length>512)return 'layoutBackupLarge';
   dashboardCardOrder=order;
  }
  hiddenOverviewSignals.delete('widget.metrics');
 }
 for(const key of keys){
  if(show){visibleSourceCards.add(key);hiddenOverviewSignals.delete(key);}
  else visibleSourceCards.delete(key);
 }
 return saveDashboardCards(true);
}
function toggleDashboardCard(key){
 return setSourceCards([key],!visibleSourceCards.has(key));
}
function dashboardCardToggle(parent,key,title){
 const shown=visibleSourceCards.has(key);
 const toggle=button(parent,shown?uiText('removeCard'):uiText('addCard'),()=>{
  const issue=toggleDashboardCard(key);
  if(issue)uiNote('message',issue);
 });
 toggle.className='dashboard-card-toggle';
 toggle.dataset.cardKey=key;
 toggle.setAttribute('aria-label',toggle.textContent+': '+title);
 return toggle;
}
function resetDashboardCards(){
 replaceDashboardLayout(null);
 el('dashboardCardSearch').focus();
}
function filterDashboardChoices(){
 const terms=el('dashboardCardSearch').value.trim().toLocaleLowerCase(eventLanguages[uiLanguage].locale).split(/\s+/).filter(Boolean);
 const choices=el('dashboardCardChoices').children,hits=[];
 for(const [index,item] of Array.from(choices).entries()){
  item.hidden=!terms.every(term=>item.dataset.searchLabel.includes(term));
  if(!item.hidden)hits.push(index);
 }
 // Neighbouring search hits can be several places apart in the full order.
 for(const [position,index] of hits.entries()){
  for(const move of choices[index].querySelectorAll('[data-move]')){
   move.targetIndex=hits[position+Number(move.dataset.move)];
   move.disabled=move.targetIndex===undefined;
  }
 }
 el('dashboardCardSearchEmpty').hidden=!!hits.length||!terms.length;
}
// Only panels registered by the embedded page can become layout controls.
const overviewWidgets=[...document.querySelectorAll('#view-overview [data-layout-widget]')].map(panel=>({
 id:panel.dataset.layoutWidget,label:panel.querySelector('h3').textContent,panel,
 content:panel.querySelector('[data-widget-content]')
}));
overviewWidgets.splice(1,0,{id:'widget.trends',label:'Mini-Verläufe'});
function validEquipmentZone(row,fan=false){
 return row?.mode==='automatic'&&(!fan||row.enabled===true)&&typeof row.zone==='string'&&
  /^[a-z][a-z0-9-]{0,47}$/.test(row.zone);
}
function renderStoredZones(){
 const list=el('overviewZones');
 for(const item of list.querySelectorAll('[data-stored-zone]'))item.remove();
 if(!connected||state?.equipment_settings_ok!==true)return;
 const zones=new Map();
 function add(row,fan){
  if(!validEquipmentZone(row,fan))return;
  if(!zones.has(row.zone))zones.set(row.zone,[]);
  const report=row.automation_status,demand=report?.demand_percent;
  const status=state.rest_mode?.enabled?uiText('paused'):report?.execution_block!=='NONE'?uiText('blocked'):
   Number.isFinite(demand)&&demand>=0&&demand<=100?uiText('demand')+uiMeasure(demand,'%'):uiText('unknownDemand');
  zones.get(row.zone).push(row.name+' ('+status+')');
 }
 for(const row of state.equipment||[])add(row,false);
 for(const row of state.fan_ports||[])add(row,true);
 for(const [zone,members] of zones){
  const item=document.createElement('li');
  item.dataset.storedZone=zone;
  item.textContent=uiText('stored')+zone+' · '+members.join(', ');
  list.append(item);
 }
}
function updateWidgetVisibility(){
 renderStoredZones();
 for(const {id,panel,content} of overviewWidgets){
  if(panel)panel.hidden=hiddenOverviewSignals.has(id)||!!(content&&!content.hasChildNodes());
 }
 const details=el('overviewDetails');
 details.hidden=!details.querySelector('[data-layout-widget]:not([hidden])');
}
function clearProfileWidgets(){
 el('overviewProfile').replaceChildren();
 el('overviewZones').replaceChildren();
 updateWidgetVisibility();
}
function renderFreeMemory(target,d,lang='de'){
 for(const [field,label] of [['free_heap','freeHeap'],['free_psram','freePsram']]){
  if(isUint32(d[field]))row(target,systemText(label,lang),
   (d[field]/1024).toLocaleString(eventLanguages[lang].locale,{maximumFractionDigits:2})+' KiB');
 }
}
function uiSignal(id){
 const names=eventLanguages[uiLanguage].signals;
 return Object.hasOwn(names,id)?names[id]:id||uiText('reading');
}
function uiUnit(unit){
 return unit==='C'?'°C':unit==='pp'?eventLanguages[uiLanguage].percentagePoints:unit;
}
function uiMeasure(value,unit=''){
 return Number(value).toLocaleString(eventLanguages[uiLanguage].locale,{maximumFractionDigits:2})+
  (unit?' '+uiUnit(unit):'');
}
function layoutNote(key,status=el('dashboardLayoutStatus')){
 status.dataset.layoutNote=key;
 status.textContent=key?uiText(key):'';
}
function renderOverviewMemory(d){
 const resources=el('overviewResources');
 resources.replaceChildren();
 renderFreeMemory(resources,d,uiLanguage);
 if(!resources.childElementCount)resources.textContent=uiText('noMemory');
}
function uiFragment(key){
 const span=document.createElement('span');
 span.dataset.ui=key;
 span.textContent=uiText(key);
 return span;
}
function renderOverviewLanguage(){
 renderMeasurementOptions();
 for(const node of document.querySelectorAll('[data-ui]')){
  node.lang=uiLanguage;
  node.textContent=uiText(node.dataset.ui);
 }
 for(const id of ['dashboardSettings','signals','virtualClimate','overviewResources','overviewProfile','overviewZones','moreSignals'])
  el(id).lang=uiLanguage;
 for(const widget of overviewWidgets)
  widget.label=widget.panel?widget.panel.querySelector('h3').textContent:uiText('mini');
 el('dashboardWidgetChoices').replaceChildren();
 el('moreSignals').textContent=uiText(el('signals').classList.contains('expanded')?'less':'more');
 const note=el('dashboardLayoutStatus');
 if(note.dataset.layoutNote)layoutNote(note.dataset.layoutNote);
 if(state){
  renderOverviewMemory(state);
  renderReadingCards(state);
  renderVirtualClimate(state.virtual_climate);
 }
}
function renderOverviewWidgets(){
 const choices=el('dashboardWidgetChoices');
 if(!choices.childElementCount){
  for(const widget of overviewWidgets){
   const label=document.createElement('label'),input=document.createElement('input');
   input.type='checkbox';input.value=widget.id;
   input.onchange=()=>{
    if(input.checked)hiddenOverviewSignals.delete(input.value);
    else if(hiddenOverviewSignals.size<64)hiddenOverviewSignals.add(input.value);
    else{input.checked=true;layoutNote('limit');return;}
    saveDashboardCards();
   };
   label.append(input,' '+widget.label);
   choices.append(label);
  }
 }
 for(const [i,widget] of overviewWidgets.entries()){
  const input=choices.children[i].firstElementChild,checked=!hiddenOverviewSignals.has(widget.id);
  if(input.checked!==checked)input.checked=checked;
 }
}
function refreshDashboardEditor(){
 renderDashboardChoices(overviewReadings(state,true).signals,state.devices);
}
function openDashboardSettings(){
 if(!state)return;
 refreshDashboardEditor();
 el('dashboardSettings').showModal();
 el('dashboardCardSearch').focus();
}
function renderDashboardChoices(signals,devices){
 const choices=el('dashboardCardChoices');
 const available=signals.filter(signal=>signal.exact||seenOverviewSignals.has(signal.id)||
  hiddenOverviewSignals.has(signal.id)||dashboardCardSources.has(signal.id));
 const ids=available.map(signal=>signal.id);
 const labels=available.map(signal=>signal.label||uiSignal(signal.id));
 const visible=id=>id.includes('|')?visibleSourceCards.has(id):!hiddenOverviewSignals.has(id);
 renderOverviewWidgets();
 el('resetDashboardCards').disabled=!(hiddenOverviewSignals.size||wideOverviewSignals.size||dashboardCardOrder.length||dashboardCardSources.size||visibleSourceCards.size);
 // Only aliases can have a source selector. Index the ports once, even on a
 // fully populated bus with many individually addressable cards.
 const sourcesBySignal=new Map();
 for(const device of devices){
  if(!device.source)continue;
  const label=physicalSourceLabel(device.source);
  for(const {id} of device.signals||[]){
   if(!sourcesBySignal.has(id))sourcesBySignal.set(id,[]);
   sourcesBySignal.get(id).push([device.source,label]);
  }
 }
 const sourceOptions=ids.map(id=>{
  const options=sourcesBySignal.get(id)||[];
  const pinned=dashboardCardSources.get(id);
  if(pinned&&!options.some(([source])=>source===pinned))options.push([pinned,displaySignalSource(pinned)+uiText('undetected')]);
  return options;
 });
 const signature=JSON.stringify([uiLanguage,ids,labels,sourceOptions]);
 if(choices.dataset.signature===signature){
  for(const input of choices.querySelectorAll('input')){
   const checked=input.dataset.width?wideOverviewSignals.has(input.value):visible(input.value);
   if(input.checked!==checked)input.checked=checked;
  }
  for(const select of choices.querySelectorAll('select')){
   const value=dashboardCardSources.get(select.dataset.signal)||'';
   if(select.value!==value)select.value=value;
  }
  return;
 }
 choices.dataset.signature=signature;
 choices.replaceChildren();
 for(const [index,id] of ids.entries()){
  const item=document.createElement('div');item.className='actions';
  item.dataset.searchLabel=labels[index].toLocaleLowerCase(eventLanguages[uiLanguage].locale);
  const label=document.createElement('label'),input=document.createElement('input');
  const exact=available[index].exact;
  input.type='checkbox';input.value=id;input.checked=visible(id);
  input.onchange=()=>{
   if(exact){
    if(input.checked)visibleSourceCards.add(id);
    else visibleSourceCards.delete(id);
   }else if(input.checked)hiddenOverviewSignals.delete(id);
   else hiddenOverviewSignals.add(id);
   saveDashboardCards(exact);
  };
  label.append(input,' '+labels[index]);
  item.append(label);
  for(const [offset,text] of [[-1,uiText('moveUp')],[1,uiText('moveDown')]]){
   const move=button(item,text,()=>{
    const next=move.targetIndex;
    if(next===undefined||item.hidden||!item.isConnected)return;
    // Keep the slots of hidden and temporarily disconnected sources intact.
    const order=[...new Set([...dashboardCardOrder,...ids])];
    if(order.length>512)return layoutNote('layoutBackupLarge');
    const from=order.indexOf(id),to=order.indexOf(ids[next]);
    [order[from],order[to]]=[order[to],order[from]];
    dashboardCardOrder=order;
    if(saveDashboardCards()==='layoutUpdated')return;
    choices.children[next]?.querySelector('input').focus();
   });
   move.dataset.move=offset;
   move.setAttribute('aria-label',text+': '+labels[index]);
  }
  const widthLabel=document.createElement('label'),widthInput=document.createElement('input');
  widthInput.type='checkbox';widthInput.value=id;widthInput.dataset.width='wide';
  widthInput.checked=wideOverviewSignals.has(id);
  widthInput.onchange=()=>{
   if(widthInput.checked)wideOverviewSignals.add(id);
   else wideOverviewSignals.delete(id);
   saveDashboardCards();
  };
  widthInput.setAttribute('aria-label',uiText('wide')+': '+labels[index]);
  widthLabel.append(widthInput,' '+uiText('wide'));
  item.append(widthLabel);
  if(sourceOptions[index].length){
   const sourceLabel=document.createElement('label'),select=document.createElement('select');
   sourceLabel.textContent=uiText('source');
   select.dataset.signal=id;
   select.setAttribute('aria-label',uiText('source')+': '+(uiSignal(id)));
   select.add(new Option(uiText('automatic'),''));
   for(const [source,text] of sourceOptions[index])select.add(new Option(text,source));
   select.value=dashboardCardSources.get(id)||'';
   select.onchange=()=>{
    if(select.value)dashboardCardSources.set(id,select.value);
    else dashboardCardSources.delete(id);
    saveDashboardCards();
   };
   sourceLabel.append(select);
   item.append(sourceLabel);
  }
  choices.append(item);
 }
 filterDashboardChoices();
}
function physicalSourceLabel(source,quantity){
 const sensor=parseSensorSource(source);
 const location=sensor?sensor.type+' · '+sensorPort(sensor)+' · '+sensorAddress(sensor.address):source;
 return sourceWithName(source,location,quantity);
}
function physicalCardLabel(quantity,source){
 return uiSignal(quantity)+' · '+physicalSourceLabel(source,quantity);
}
function toggleMoreSignals(){
 const expanded=el('signals').classList.toggle('expanded');
 el('moreSignals').setAttribute('aria-expanded',String(expanded));
 el('moreSignals').textContent=expanded?uiText('less'):uiText('more');
}
