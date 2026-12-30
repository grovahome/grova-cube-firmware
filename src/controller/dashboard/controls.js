const el=id=>document.getElementById(id);
function isLocalStorageEvent(event){
 // Accessing the browser's storage object can itself throw when persistence is disabled.
 try{return event.storageArea===localStorage;}catch{return false;}
}
let selectedConnector='all', currentView='overview', bulkOpen=false, wizard=null, equipmentSaving=false;
let state=null,initialized=false,busy=false,connected=false,equipmentRevision=-1,equipmentDirty=false;
let equipmentBoot='',equipmentStale=false;
function equipmentConflict(d){
 if(!d||equipmentRevision<0)return false;
 if(!d.boot_session_id||d.boot_session_id!==equipmentBoot||d.equipment_revision!==equipmentRevision||
    !isUint32(d.equipment_revision)||coreChanged)equipmentStale=true;
 return equipmentStale;
}
let pendingEquipment=null,statusBusy=false,lastCommandUncertain=false;
let controlCore=null,coreChanged=false;
function blockChangedCore(current){
 coreChanged=true;
 el('coreChange').hidden=false;
 changedCoreId=current;showChangedCoreIds();
 el('message').textContent=operationText('blocked');
}
let statusVisibilityEpoch=0,uncertainCommandEpoch=0;
let backupDraft=null,equipmentBackupContext=null,backupLoadSerial=0,historyData=null,historyBusy=false,historyFetchedAt=null,historySession=0;
const airVpdQuantity='climate.air_vpd_kpa';
const signalNames={'climate.saturation_vapor_pressure_kpa':'Sättigungsdampfdruck','climate.vapor_pressure_kpa':'Wasserdampfpartialdruck',[airVpdQuantity]:'Luft-VPD','climate.dew_point_c':'Taupunkt','climate.wet_bulb_estimated_c':'Feuchtkugeltemperatur (geschätzt)','climate.temperature_difference_k':'Temperaturdifferenz','climate.humidity_difference_pp':'Feuchtedifferenz (relativ)','climate.co2_difference_ppm':'CO₂-Differenz','climate.drying_potential_g_kg':'Trocknungspotenzial','climate.drying_potential_estimated_g_kg':'Trocknungspotenzial (geschätzt)','climate.dew_point_margin_k':'Taupunktabstand','climate.leaf_vpd_kpa':'Blatt-VPD (gemessene Blatttemperatur)','climate.leaf_vpd_estimated_kpa':'Blatt-VPD (geschätzt)','climate.absolute_humidity_g_m3':'Absolute Luftfeuchtigkeit','climate.temperature_c':'Temperatur','climate.humidity_pct':'Luftfeuchtigkeit','climate.pressure_hpa':'Luftdruck','climate.co2_ppm':'CO₂','light.lux':'Helligkeit','light.uv_index':'UV-Index','distance.mm':'Abstand'};
const pumpBlockReasons={
 PUMP_CLOCK_REVERSED:'Uhrzeit liegt vor dem letzten Pumpeneintrag',
 PUMP_INPUT_CHANGED:'Messwert bei Pumpenstart veraltet oder geändert. Impuls entfällt.',
 PUMP_TIME_CHANGED:'Uhrzeit oder Budgettag beim Pumpenstart nicht mehr gültig. Impuls entfällt.',
 PUMP_COOLDOWN:'Mindestpause der Pumpe aktiv',
 PUMP_MINUTE_USED:'Diese oder eine spätere lokale Minute ist bereits verbucht',
 PUMP_DAILY_LIMIT:'Tageslimit reicht für diesen Pumpenimpuls nicht aus',PUMP_BUDGET_STORAGE:'Tageslimit: Speicher nicht verfügbar',PUMP_BUDGET_CLOCK:'Tageslimit: gültige UTC-Zeit erforderlich'};
const reasons={...pumpBlockReasons,MANUAL_OVERRIDE:'Lokaler Handbetrieb hat Vorrang',REST:'Ausgänge gesperrt',OTA:'Firmware-Update',STORAGE:'Speicher prüfen',OUTPUT_INIT:'Ausgang nicht bereit',MANUAL:'Manuelle Bedienung',RUNTIME_COMPLETE:'Laufzeit beendet',SCHEDULE:'Zeitplan aktiv',WAIT_TIME:'Warte auf gültige Uhrzeit',OFF:'Aus',FAULT:'Fehler',AUTO:'Vorhandene Regel aktiv'};
function showView(view){
 if(view!==currentView&&(pendingEquipment||equipmentSaving)&&wizard)return;
 if(view!==currentView&&wizard){if(equipmentDirty&&!confirm(uiText('discard')))return;cancelWizard(false);}
 // Re-selecting a tab must also bring the shared safety banners back into view.
 window.scrollTo(0,0);
 if(el('dashboardSettings').open)el('dashboardSettings').close();
 currentView=view;
 for(const name of ['overview','manage','sensors','history','settings']){
  el('view-'+name).hidden=name!==view;
  el('nav-'+name).setAttribute('aria-current',name===view?'page':'false');
 }
 if(view==='sensors'&&state)renderSensorList(state,sensorInventory);
 updateOnboarding();
 if(['overview','history'].includes(view)&&connected)refreshHistory();
 if(state)renderEvents(state);
 if(view==='settings')renderSystemDiagnostics();
 refreshSettingMatches();
 if(view==='history')drawHistory();
}
const row=(parent,name,value)=>{const d=document.createElement('div');d.className='row';const a=document.createElement('span'),b=document.createElement('span');a.textContent=name;b.textContent=value;d.append(a,b);parent.append(d);return d;};
function button(parent,text,handler,energize=false){const b=document.createElement('button');b.textContent=text;b.onclick=handler;if(energize)b.dataset.energize='1';parent.append(b);return b;}
function operatingPanel(box){const details=document.createElement('details'),summary=document.createElement('summary');deviceLabel(summary,'operate');details.append(summary);box.append(details);return details;}
function numberField(parent,id,label,value,min,max,step=1){const l=document.createElement('label');l.textContent=label;const input=document.createElement('input');Object.assign(input,{id,type:'number',value,min,max,step});l.append(input);parent.append(l);return input;}
async function apiRequest(url,options={}){
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),5000);
 try{const response=await fetch(url,{...options,signal:controller.signal});const data=await response.json();return {response,data};}finally{clearTimeout(timer);}
}
function showOffline(){
 clearSpikeReview();
 disconnectedDevices();
const wasConnected=connected;connected=false;refreshProfileBindingStatus?.();
 clearBootEvidence();
 el('overviewAlert').replaceChildren();
 updateWidgetVisibility();
 if(wasConnected)interruptRedundancy();
 if(wasConnected){
  ++historySession;++trendAggregateRequest;
  trendAggregateBusy=false;
 }
 clearPeriodHistory('offline');
 trendAggregateAt=-Infinity;
 if(wasConnected&&el('climateScore').open){clearClimateScore('toolOffline');syncClimateScore();}
 if(wasConnected&&el('historyRecipe').open)clearHistoryRecipe('toolOffline');
 if(wasConnected&&['overview','history'].includes(currentView)){drawHistory();refreshHistorySummary();}
 const sensorNotice=el('sensorConnectionNotice');
 sensorNotice.textContent=sensorOfflineText();
 sensorNotice.hidden=false;historyFetchedAt=null;updateCardTrends();el('signalConnectionNotice').hidden=el('signals').childElementCount===0;renderOperationStatus('offline');invalidateWarnings();el('eventMeta').textContent=eventLanguages[eventLanguage].offline;chartStatusText('offline');gateControls();}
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
 if(pending.restore){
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
// The controller authorizes every request. This hint only gates the dashboard.
// A disabled fieldset preserves the independent safety checks on its children.
let dashboardRole='',canConfigure=true,canOperate=true;
function renderAccess(){
 const notice=el('accessNotice');
 const text=dashboardRole?uiText('access_'+dashboardRole):'';
 if(notice.textContent!==text)notice.textContent=text;
 notice.hidden=!dashboardRole;
}
function updateAccess(header){
 // A standard Core sends no role. Once paired, unexpected replies allow viewing only.
 if(header===null&&!dashboardRole)return;
 const role=['admin','operator'].includes(header)?header:'viewer';
 if(role===dashboardRole)return;
 dashboardRole=role;
 canConfigure=role==='admin';
 canOperate=role!=='viewer';
 el('deviceControls').disabled=!canOperate;
 for(const group of document.querySelectorAll('fieldset[data-admin]'))group.disabled=!canConfigure;
 document.querySelector('a[href="/wifi"]').hidden=!canConfigure;
 renderAccess();
}
function commandFailure(code,detail){
 const categories={
  ACCESS_REQUIRED:'cmdSignIn',ACCESS_ROLE:'cmdRole',
  BOOT_SESSION_INVALID:'cmdSession',BOOT_SESSION_REQUIRED:'cmdSession',CONTROL_CHANGED:'cmdSession',
  EQUIPMENT_REVISION:'cmdSession',RESTORE_CONTEXT:'cmdSession',CONTROL_INTERLOCK:'cmdInterlock',
  PAUSE_REQUIRED:'cmdInterlock',SETTINGS_STORAGE:'cmdStorage',RESTORE_SPACE:'cmdStorage',
  TIMEZONE_STORAGE:'cmdStorage',CLOCK_UNAVAILABLE:'cmdClock',TIMEZONE_INVALID:'cmdClock',
  SIGNAL_UNAVAILABLE:'cmdSignal',COMMAND_DEADLINE:'cmdDuplicate',COMMAND_DUPLICATE:'cmdDuplicate',
  COMMAND_EXPIRED:'cmdDuplicate',COMMAND_ID:'cmdDuplicate',COMMAND_RESERVATION:'cmdDuplicate'
 };
 const key=Object.hasOwn(categories,code)?categories[code]:'cmdRejected';
 const suffix=typeof code==='string'&&/^[A-Z][A-Z0-9_]{0,47}$/.test(code)?' ('+code+')':'';
 translatedNote('message',()=>uiText(key)+suffix);
 if(typeof detail==='string'&&detail.trim()){
  const details=document.createElement('details'),summary=document.createElement('summary');
  editorCaption(summary,'cmdDetails');
  details.append(summary,document.createTextNode(detail.slice(0,256)));
  el('message').append(details);
 }
}
const operatorCommands=['set_rest_mode','stop_all','set_device','run_device','stop_device','set_fan_manual','apply_actions'];
async function send(payload,{requireReadback=false}={}){lastCommandUncertain=false;
 if(!canOperate||(!canConfigure&&!operatorCommands.includes(payload.cmd))){
  commandFailure('ACCESS_ROLE');return false;
 }
 const diagnostics=['set_ota_hostname','repair_fan_policy','test_output'].includes(payload.cmd);
 if(coreChanged){el('coreChange').scrollIntoView({block:'start'});return false;}
 if(!controlCore||!connected){uiNote('message','cmdNoCore');return false;}
 if(busy){uiNote('message','cmdBusy');return false;}
 busy=true;gateControls();let acknowledged=false;
 try{const {response:r,data:result}=await apiRequest('/api/v1/control',{method:'POST',headers:{'Content-Type':'application/json','X-GROVA-Local-Request':'1','X-GROVA-Core':controlCore},body:JSON.stringify(payload)});acknowledged=typeof result.ok==='boolean';if(!acknowledged)throw Error('Ungültige Antwort');if(result.error==='CORE_CHANGED'){blockChangedCore();return false;}if(!r.ok||!result.ok)throw Object.assign(Error('Rejected'),{code:result.error,detail:result.message});
  if(pendingEquipment?.request===payload)pendingEquipment.acknowledged=true;
  if(payload.cmd==='set_ota_hostname')showBootMessage('prefixSaved');
  else if(payload.cmd==='repair_fan_policy')showBootMessage('fanRestored');
  else if(payload.cmd==='test_output')showBootMessage('testAccepted');
  else uiNote('message',['configure_equipment','restore_equipment'].includes(payload.cmd)?'cmdWait':payload.cmd==='stop_all'?'cmdStop':
   payload.cmd==='set_rest_mode'?(payload.enabled?'cmdPause':'cmdResume'):'cmdSaved');
  const refreshed=await refreshAfterCommand();
  return !requireReadback||refreshed;
 }catch(e){if(!acknowledged){
  ++uncertainCommandEpoch;
  lastCommandUncertain=true;showOffline();
  if(diagnostics)showBootMessage('commandUncertain');else uiNote('message','cmdUncertain');
 }else{
  if(payload.cmd==='set_ota_hostname'&&e.code==='OTA_HOSTNAME')showBootMessage('prefixRejected');
  else if(payload.cmd==='repair_fan_policy'&&e.code==='FAN_POLICY_REPAIR')showBootMessage('fanRejected');
  else if(payload.cmd==='repair_fan_policy'&&e.code==='SETTINGS_STORAGE')showBootMessage('fanStorage');
  else commandFailure(e.code,e.detail);
  if(payload.cmd==='stop_all'||payload.cmd==='set_ota_hostname'||(payload.cmd==='set_rest_mode'&&payload.enabled===true))await refresh();
 }return false;}finally{busy=false;gateControls();}}
