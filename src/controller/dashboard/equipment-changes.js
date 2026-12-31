// A revision alone could be another browser's save. Match the submitted configuration
// against status fields, ignoring runtime-only fields and firmware defaults.
function confirmedEquipmentPause(d){
 return confirmedPause(d)&&d.pause_save_failed===false&&d.schedule_resume_pending===false&&d.schedule_run_enabled===false&&
  d.settings_ok===true&&d.equipment_settings_ok===true&&
  d.equipment.every(e=>e.applied_percent===0)&&d.outputs.every(o=>o.percent===0)&&
  d.fan_ports.every((_,i)=>d['fan'+(i+1)]?.current_pct===0);
}
// Project both the request and status onto saved fields. The controller adds
// defaults and a runtime since_token to timed plans, plus live telemetry.
function savedDevice(row){
 const {since_token,...plan}=row.plan||{};
 const automation={fallback_percent:0,demand_policy:'highest',rules:[],...row.automation};
 if(row.max_runtime_ms){
  automation.pulse_ms??=Math.min(1000,row.max_runtime_ms);
  automation.cooldown_s??=3600;
 }
 return {
  name:row.name,profile:row.profile,output:row.output,voltage:row.voltage,zone:row.zone,
  power_output:row.power_output,power_voltage:row.power_voltage,enabled:row.enabled,
  max_runtime_ms:row.max_runtime_ms??0,max_daily_runtime_ms:row.max_daily_runtime_ms??0,
  mode:row.mode??(plan.enabled?'scheduled':'manual'),fan_role:row.fan_role??'circulation',
  continue_on_clock_loss:row.continue_on_clock_loss??false,
  plan:{enabled:false,slots:[],catch_up_minutes:0,...plan},automation
 };
}
function sameConfiguration(a,b){
 if(a===b)return true;
 if(typeof a==='number'&&typeof b==='number'&&(!Number.isInteger(a)||!Number.isInteger(b)))return Math.fround(a)===Math.fround(b);
 return !!a&&!!b&&typeof a==='object'&&typeof b==='object'&&Array.isArray(a)===Array.isArray(b)&&
  Object.keys(a).length===Object.keys(b).length&&Object.keys(a).every(k=>Object.hasOwn(b,k)&&sameConfiguration(a[k],b[k]));
}
function equipmentReadback(d,pending){
 const {equipment,fan_ports}=pending.payload;
 const matches=(row,current)=>!!current&&sameConfiguration(savedDevice(row),savedDevice(current));
 return !coreChanged&&d.cube_id===pending.cube&&!!pending.boot&&d.boot_session_id===pending.boot&&
  isUint32(d.equipment_revision)&&d.equipment_revision===pending.expected+1&&
  (!pending.restore||d.virtual_sensors?.revision===pending.dependency)&&confirmedEquipmentPause(d)&&
  equipment.length===d.equipment.length&&equipment.every(row=>matches(row,d.equipment.find(e=>e.id===row.id)))&&
  fan_ports.length===d.fan_ports.length&&fan_ports.every((row,i)=>matches(row,d.fan_ports[i]));
}
function settleEquipment(d,pending){
 if(!pending||pending!==pendingEquipment)return;
 pendingEquipment=null;
 if(!equipmentReadback(d,pending)){
  const key=pending.boot!==d.boot_session_id?'edUnknown':'edUnconfirmed';
  if(pending.wizard)uiNote('wizardError',key);
  if(pending.restore)uiNote('backupPreview',key);
  uiNote('message',key);
  return;
 }
 if(pending.restore&&!pending.undo){
  backupDraft=null;equipmentBackupContext=null;el('backupFile').value='';
  el('backupDetails').hidden=true;el('backupItems').replaceChildren();
  uiNote('backupPreview','restoreDevicesDone');
 }
 const completed=wizard;
 if(pending.wizard)closeWizard();
 if(!pending.restore||!equipmentDirty)buildEquipmentEditor(d);
 if(pending.wizard){
  el('message').replaceChildren();
  const receipt=el('wizardReceipt');
  const device=portDevice(completed.id);
  const profile=completed.id.startsWith('FAN')?'fan_pwm':device?.profile;
  const task=Object.values(setupTasks).find(item=>item.profiles.includes(profile));
  const title=el('receiptTitle'),pause=document.createElement('span');
  title.replaceChildren();
  const label=document.createElement('strong');
  translatedNote(label,()=>completed.editing||!task?uiText('wConfirmed'):
   uiFormat('wComplete',{device:uiText(task.title)}));
  title.append(label,editorCaption(pause,'wStillPaused'));
  receipt.dataset.revision=String(d.equipment_revision);
  receipt.dataset.boot=d.boot_session_id;
  if(location.hash==='#onboarding')history.replaceState(null,'',location.pathname+location.search);
  receipt.hidden=false;
  updateOnboarding();
  el('receiptOverview').focus({preventScroll:true});
  window.scrollTo(0,0);
 }else uiNote('message','edConfirmed');
}
async function submitEquipment(request,context,reviewed=false){
 const restore=request.cmd==='restore_equipment';
 if(!reviewed&&!reviewRules(restore?request.backup.configuration:request))return false;
 pendingEquipment={request,restore,undo:context.undo,cube:context.cube,boot:context.boot,expected:request.expected_revision,
  dependency:request.expected_dependency_revision,wizard:!restore&&!!wizard,
  payload:restore?request.backup.configuration:request};
 if(await send(request))return true;
 if(lastCommandUncertain)pendingEquipment.uncertain=true;
 else{pendingEquipment=null;await refresh();}
 return false;
}
