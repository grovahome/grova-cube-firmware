function uiFormat(key,values){
 return uiText(key).replace(/\{(\w+)\}/g,(_,field)=>values[field]??'');
}
function translatedNote(target,render){
 const node=typeof target==='string'?el(target):target;
 const note=document.createElement('span');
 note.dataset.uiNote='';
 note.translateNote=()=>{
  note.lang=uiLanguage;
  note.textContent=render();
 };
 note.translateNote();
 node.replaceChildren(note);
}
function uiNote(target,key,values={}){
 translatedNote(target,()=>uiFormat(key,values));
}
function deviceProfileLabel(id){
 const labels={switch:'Switched load',pump:'DC pump',valve_pulse:'Normally closed solenoid valve',
  light_switch:'DC light (on/off)',light_pwm_12v:'12 V LED (PWM-rated)',light_0_10v:'Light with 0–10 V control input',
  fan_switch:'DC fan (on/off, no tachometer)',fan_0_10v:'Fan with 0–10 V control input'};
 if(uiLanguage==='en')return Object.hasOwn(labels,id)?labels[id]:id;
 return state.device_catalog.find(p=>p.id===id)?.label||id;
}
function renderBackupItems(){
 const items=el('backupItems');
 items.replaceChildren();
 if(!backupDraft)return;
 const {equipment,fan_ports}=backupDraft.configuration;
 const add=(e,description)=>row(items,e.name+(e.zone?' · Zone '+e.zone:''),
  description+' · '+deviceText(e.mode==='automatic'?'automatic':e.plan?.enabled?'scheduled':'manual'));
 for(const e of equipment){
  const port=state.output_capabilities.find(p=>p.id===e.output);
  add(e,(port?portLabel(port,uiLanguage==='en'?'Output':'Ausgang'):e.output)+' · '+deviceProfileLabel(e.profile));
 }
 for(const [n,fan] of fan_ports.entries())if(fan.enabled)add(fan,(uiLanguage==='en'?'PWM fan ':'PWM-Lüfter ')+(n+1));
}
function equipmentBackupIssue(b){
 const c=b?.configuration;
 if(b?.format!=='grova-core-equipment'||b.version!==1||b.hardware_profile!==state?.hardware_profile||
    ![1,2,3,4,5,6,7,8,9,10].includes(c?.schema)||!Array.isArray(c.equipment)||c.equipment.length>5||
    !Array.isArray(c.fan_ports)||c.fan_ports.length!==2)return 'restoreHardware';
 const rows=[...c.equipment,...c.fan_ports];
 if(!rows.every(e=>e&&typeof e==='object'&&typeof e.name==='string'&&
    (e.automation==null||Array.isArray(e.automation.rules)&&e.automation.rules.length<=6))||
    !c.equipment.every(e=>typeof e.output==='string'&&typeof e.profile==='string')||
    !c.fan_ports.every(e=>typeof e.enabled==='boolean'))return 'restoreStructure';
 if(rows.some(({automation:a})=>a?.demand_policy==='branches'?
    c.schema!==10||!a.rules.length||!a.condition||a.then_percent===a.else_percent||
     [a.then_percent,a.else_percent,a.fallback_percent].some(p=>!isUint32(p)||p>100):
    a&&(Object.hasOwn(a,'then_percent')||Object.hasOwn(a,'else_percent'))))return 'restoreStructure';
 if([c.equipment,c.fan_ports].some((entries,n)=>entries.some(item=>'zone'in item&&
    (c.schema<9||!validEquipmentZone(item,n===1)))))return 'restoreZone';
 return '';
}
async function previewConfiguration(file){
 el('equipmentBackupCheck').textContent='';
 const generation=++backupLoadSerial,context=restoreContext();
 el('backupDetails').hidden=true;
 el('backupItems').replaceChildren();
 backupDraft=null;
 equipmentBackupContext=null;
 gateControls();
 const status=(key,values)=>uiNote('backupPreview',key,values);
 if(!file)return status('noBackup');
 if(file.size>restoreFileKiB*1024)return status('restoreLarge',{size:restoreFileKiB});
 status('restoreRead');
 try{
  const text=await file.text();
  if(generation!==backupLoadSerial)return;
  const b=JSON.parse(text),c=b?.configuration;
  const issue=equipmentBackupIssue(b);
  if(issue)return status(issue);
  const rows=[...c.equipment,...c.fan_ports];
  if(!currentRestoreContext(context))return status('restoreStale');
  if(!fitsRestoreRequest(b,context,false))return status('restoreRequestLarge',{size:restoreRequestKiB});
  backupDraft=b;
  equipmentBackupContext=context;
  renderBackupItems();
  el('backupDetails').hidden=false;
  status('restoreEquipmentInfo',{name:file.name,devices:c.equipment.length,fans:c.fan_ports.filter(f=>f.enabled).length,
   rules:rows.reduce((n,e)=>n+(e.automation?.rules?.length||0),0)});
 }catch{
  if(generation!==backupLoadSerial)return;
  backupDraft=null;
  equipmentBackupContext=null;
  el('backupDetails').hidden=true;
  status('restoreBadFile');
 }
 gateControls();
}
async function restoreConfiguration(){
 if(el('restoreConfiguration').disabled||!backupDraft||!currentRestoreContext(equipmentBackupContext))return;
 await submitEquipment(restoreCommand(backupDraft,equipmentBackupContext,false),equipmentBackupContext);
 gateControls();
}
