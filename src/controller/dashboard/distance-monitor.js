// A local display aid for a downward-looking distance sensor. It never writes to the Core.
const distanceSignal='distance.mm';
let distanceDialog=null;
function distanceKey(source){
 return 'grova.distance-monitor.v1:'+state.cube_id+':'+seriesKey({source,signal:distanceSignal});
}
function distanceBounds(source){
 return ruleLimits(source,distanceSignal)||physicalSignals[distanceSignal];
}
function inDistanceRange(mm,bounds){
 return Number.isFinite(mm)&&mm>=bounds.min&&mm<=bounds.max;
}
function distanceReading(source){
 if(!freshSetupStatus())return null;
 const reading=assistantReading(source,distanceSignal);
 if(reading?.unit!=='mm'||!inDistanceRange(reading.value,distanceBounds(source)))return null;
 return reading.value;
}
function distanceIssue(config,bounds){
 const {empty,full,lowPercent,capacityLitres}=config;
 const outside=['empty','full','minimum'].filter(id=>config[id]!==null&&!inDistanceRange(config[id],bounds));
 if(outside.length)return {message:'distanceBoundsError',fields:outside};
 if((empty===null)!==(full===null))return {message:'distanceOrderError',fields:[empty===null?'empty':'full']};
 if(empty!==null&&empty<=full)return {message:'distanceOrderError',fields:['empty','full']};
 if(empty===null&&(lowPercent!==undefined||capacityLitres!==undefined))
  return {message:'distanceNeedsRange',fields:['empty','full']};
 if(lowPercent!==undefined&&(!Number.isFinite(lowPercent)||lowPercent<0||lowPercent>100))
  return {message:'distanceLowError',fields:['lowPercent']};
 if(capacityLitres!==undefined&&(!Number.isFinite(capacityLitres)||capacityLitres<=0))
  return {message:'distanceCapacityError',fields:['capacityLitres']};
 return null;
}
function validDistanceSettings(config,bounds){
 return !!config&&typeof config==='object'&&!Array.isArray(config)&&
  Object.keys(config).every(key=>['empty','full','minimum','lowPercent','capacityLitres'].includes(key))&&
  (config.empty!==null||config.minimum!==null)&&!distanceIssue(config,bounds);
}
function readDistanceSettings(raw,bounds){
 try{
  const config=JSON.parse(raw);
  if(validDistanceSettings(config,bounds))return config;
 }catch{}
 return null;
}
function showDistanceStatus(note,config,value){
 const parts=[];
 let warning=false,fill='';
 if(Number.isFinite(value)&&config){
  const {empty,full,minimum,lowPercent,capacityLitres}=config;
  if(empty!==null){
   if(value<full||value>empty){
    parts.push(uiText('distanceOutside'));warning=true;
   }else{
    const fraction=(empty-value)/(empty-full),percent=fraction*100;
    fill=percent+'%';
    const level=percent>0&&percent<1?'<1 %':percent>99&&percent<100?'>99 %':uiMeasure(percent,'%');
    parts.push(uiFormat('distanceLevel',{level}));
    if(capacityLitres!==undefined){
     const litres=fraction*capacityLitres;
     parts.push(litres>0&&litres<0.01?'< '+uiMeasure(0.01,'L'):'≈ '+uiMeasure(litres,'L'));
    }
    if(lowPercent!==undefined){
     // Compare the measured height before rounding to the displayed percentage.
     const low=(empty-value)*100<=lowPercent*(empty-full);
     parts.push(uiFormat(low?'distanceLowAlert':'distanceLowLimit',{limit:uiMeasure(lowPercent,'%')}));
     if(low)warning=true;
    }
   }
  }
  if(minimum!==null){
   const low=value<=minimum;
   parts.push(uiFormat(low?'distanceAlert':'distanceThreshold',{limit:uiMeasure(minimum,'mm')}));
   if(low)warning=true;
  }
 }
 note.hidden=!parts.length;
 note.classList.toggle('distance-level',!!fill);
 if(note.style.getPropertyValue('--tank-fill')!==fill)note.style.setProperty('--tank-fill',fill);
 note.classList.toggle('notice',warning);
 const text=parts.join(' · ');
 if(note.textContent!==text)note.textContent=text;
}
function currentDistanceSettings(source){
 if(freshSetupStatus()){
  try{return readDistanceSettings(localStorage.getItem(distanceKey(source)),distanceBounds(source));}catch{}
 }
 return null;
}
function updateDistanceNote(note){
 const source=note.dataset.distanceSource;
 const config=currentDistanceSettings(source);
 showDistanceStatus(note,config,config?distanceReading(source):null);
}
function appendDistanceMonitor(parent,source){
 if(!source)return;
 const note=document.createElement('small');
 note.className='metric-age distance-status';note.dataset.distanceSource=source;
 updateDistanceNote(note);parent.append(note);
}
function gateDistanceMonitor(){
 for(const note of document.querySelectorAll('.distance-status[data-distance-source]'))updateDistanceNote(note);
 distanceDialog?.();
}
function distanceSettingsChanged(){
 gateDistanceMonitor();
 gateSensorSettingsBackup();
 if(sensorAssistant?.selected===distanceSignal)updateSensorAssistant();
}
window.addEventListener('storage',event=>{
 if(!isLocalStorageEvent(event))return;
 if(event.key===null||event.key.startsWith('grova.distance-monitor.v1:'))distanceSettingsChanged();
});
function openDistanceMonitor(source){
 if(distanceDialog||!source||!freshSetupStatus()||!state.cube_id||!state.boot_session_id)return;
 const key=distanceKey(source),boot=state.boot_session_id,bounds=distanceBounds(source);
 let raw,writeFailed=false;
 try{raw=localStorage.getItem(key);}catch{}
 const original=readDistanceSettings(raw,bounds);
 const dialog=document.createElement('dialog'),form=document.createElement('form');
 dialog.className='distance-monitor';dialog.lang=uiLanguage;
 dialog.setAttribute('aria-labelledby','distanceTitle');form.noValidate=true;
 function line(tag,text,style=''){
  const node=document.createElement(tag);node.textContent=text;node.className=style;form.append(node);return node;
 }
 line('h3',uiText('distanceTitle')).id='distanceTitle';
 line('small',displaySignalSource(source,distanceSignal));
 const current=line('p','');
 line('p',uiText('distanceHelp'),'sub');
 function field(id,title,capture,parent=form){
  const label=document.createElement('label'),input=document.createElement('input');
  label.textContent=uiText(title);
  parent.append(label);
  Object.assign(input,{id:'distance-'+id,name:id,type:'number',step:'any',value:original?.[id]??''});
  if(parent===form)Object.assign(input,{min:bounds.min,max:bounds.max});
  label.append(input);
  if(capture){
   const btn=button(form,uiText(capture),()=>{
    const mm=update();
    if(mm!==null){input.value=mm;edited();}
   });
   btn.type='button';captures.push(btn);
  }
  return input;
 }
 const captures=[];
 const empty=field('empty','distanceEmpty','distanceTakeEmpty'),full=field('full','distanceFull','distanceTakeFull');
 const minimum=field('minimum','distanceMinimum');
 const extra=line('details',''),summary=document.createElement('summary');
 summary.textContent=uiText('distanceExtras');extra.append(summary);
 const low=field('lowPercent','distanceLow',null,extra);
 low.min=0;low.max=100;
 const capacity=field('capacityLitres','distanceCapacity',null,extra);
 capacity.min=0;
 const hint=document.createElement('small');
 hint.id='distanceShape';hint.textContent=uiText('distanceShape');
 extra.append(hint);capacity.setAttribute('aria-describedby',hint.id);
 extra.open=!!(low.value||capacity.value);
 const fields=[empty,full,minimum,low,capacity];
 const preview=line('p','');preview.setAttribute('role','status');
 line('small',uiText('distanceLocal'),'sub');
 const error=line('p','','sub');error.id='distanceError';error.setAttribute('role','alert');
 const actions=line('div','','actions');
 const save=button(actions,uiText('vSave'),null);save.className='primary';
 const reset=button(actions,uiText('distanceClear'),()=>{for(const input of fields)input.value='';edited();});
 reset.type='button';
 button(actions,uiText('editCancel'),()=>dialog.close()).type='button';
 const number=input=>input.value||input.validity.badInput?input.valueAsNumber:null;
 function values(){
  // Keep the original three-field storage format when the optional fields are blank.
  const config={empty:number(empty),full:number(full),minimum:number(minimum)};
  const lowPercent=number(low),capacityLitres=number(capacity);
  if(lowPercent!==null)config.lowPercent=lowPercent;
  if(capacityLitres!==null)config.capacityLitres=capacityLitres;
  return config;
 }
 function markFields(problem){
  for(const input of fields){
   const invalid=!!problem?.fields.includes(input.name);
   if(invalid===input.hasAttribute('aria-invalid'))continue;
   if(invalid){
    input.setAttribute('aria-invalid','true');
    input.setAttribute('aria-describedby',input===capacity?error.id+' '+hint.id:error.id);
    if(extra.contains(input))extra.open=true;
   }else{
    input.removeAttribute('aria-invalid');
    if(input===capacity)input.setAttribute('aria-describedby',hint.id);
    else input.removeAttribute('aria-describedby');
   }
  }
 }
 function update(){
  const same=!coreChanged&&state?.boot_session_id===boot&&distanceKey(source)===key;
  const mm=same?distanceReading(source):null;
  let issue='';
  if(!same)issue='distanceChanged';
  else if(mm===null)issue='distanceUnavailable';
  else{
   try{if(localStorage.getItem(key)!==raw)issue='distanceChanged';}
   catch{issue='distanceStorage';}
  }
  for(const btn of captures)btn.disabled=!!issue;
  const config=values(),clear=Object.values(config).every(value=>value===null);
  const problem=issue?null:distanceIssue(config,bounds);
  markFields(problem);
  if(problem)issue=problem.message;
  current.textContent=uiFormat('distanceCurrent',{value:mm===null?'—':uiMeasure(mm,'mm')});
  const message=issue?uiFormat(issue,bounds):writeFailed?uiText('distanceStorage'):'';
  error.hidden=!message;
  if(error.textContent!==message)error.textContent=message;
  showDistanceStatus(preview,issue?null:config,mm);
  reset.disabled=clear;
  save.disabled=!!issue||clear&&!raw;
  save.textContent=uiText(clear&&raw?'distanceRemove':'vSave');
  return captures[0].disabled?null:mm;
 }
 function edited(){writeFailed=false;update();}
 form.oninput=edited;
 form.onsubmit=event=>{
  event.preventDefault();update();
  if(save.disabled)return;
  const config=values();
  try{
   if(config.empty===null&&config.minimum===null)localStorage.removeItem(key);
   else localStorage.setItem(key,JSON.stringify(config));
  }catch{writeFailed=true;update();return;}
  dialog.close();
  distanceSettingsChanged();
 };
 dialog.onclose=()=>{distanceDialog=null;dialog.remove();};
 dialog.append(form);document.body.append(dialog);
 distanceDialog=update;update();dialog.showModal();
}
