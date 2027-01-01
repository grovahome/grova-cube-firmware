async function repairFanPolicy(fan){
 const button=el('repairFanPolicy'+fan);
 if(button.hidden||button.disabled)return;
 const boot_session_id=state.boot_session_id;
 if(confirm(systemText('confirmFan').replace('{n}',fan)))
  await send({cmd:'repair_fan_policy',confirm:true,fan,boot_session_id});
}
function canResetEquipment(){
 return connected&&!busy&&!pendingEquipment&&!equipmentSaving&&!equipmentDirty&&!wizard&&confirmedPause(state)&&
  state.equipment_settings_ok===true&&state.boot_session_id&&isUint32(state.equipment_revision)&&
  equipmentRevision===state.equipment_revision&&state.equipment_revision<4294967295&&
  (state.equipment?.length||state.fan_ports?.some(f=>f.enabled||f.automation?.rules?.length||f.plan?.enabled));
}
async function resetEquipment(){
 if(!canResetEquipment())return;
 const {boot_session_id,equipment_revision:expected_revision}=state;
 if(!confirm(uiText('resetDevicesConfirm')))return;
 const saved=await send({cmd:'reset_equipment',boot_session_id,expected_revision,confirm:true});
 if(!saved&&!lastCommandUncertain)await refresh();
 if(saved&&connected&&state.boot_session_id===boot_session_id&&state.equipment_revision===expected_revision+1&&
    !state.equipment.length&&!state.fan_ports.some(f=>f.enabled)&&confirmedPause(state))
  uiNote('message','resetDevicesDone');
}
async function resetTargets(){
 if(el('resetTargets').disabled)return;
 const expected_targets={temperature_c:state.targets.temperature_c,humidity_pct:state.targets.humidity_pct};
 const boot_session_id=state.boot_session_id;
 if(confirm(uiText('resetTargetsConfirm')))
  await send({cmd:'reset_climate_targets',confirm:true,boot_session_id,expected_targets});
}
async function repairPumpBudget(){
 if(el('pumpBudgetRepair').disabled)return;
 const revision=state.equipment_revision;
 if(!confirm(uiText('cmdPumpAsk')))return;
 await send({cmd:'repair_pump_budget',confirm:true,boot_session_id:state.boot_session_id,expected_revision:revision});
}
let otaWatch=null,otaWatchMessage='';
function showOtaWatchMessage(key){
 otaWatchMessage=key;
 const note=el('otaWatchStatus'),bar=el('otaBytes');
 if(key!=='watchProgress'){note.textContent=key?bootText(key):'';return;}
 const {locale,of}=eventLanguages[bootLanguage];
 note.textContent=bar.value.toLocaleString(locale)+of+bar.max.toLocaleString(locale)+bootText('written')+'.'+
  (bar.value===bar.max?' '+bootText('watchChecking'):'');
}
function showBootMessage(key){
 const text=document.createElement('span');
 text.dataset.bootMessage=key;
 text.lang=bootLanguage;
 text.textContent=bootText(key);
 el('message').replaceChildren(text);
}
function renderOtaLanguage(){
 const form=el('otaHostnamePanel');
 form.lang=bootLanguage;
 form.querySelector('summary').textContent=bootText('prefixTitle');
 el('otaPrefixLabel').textContent=bootText('prefixLabel');
 el('otaPrefixHelp').textContent=bootText('prefixHelp');
 el('otaPrefixFault').textContent=bootText('prefixFault');
 el('saveOtaPrefix').textContent=bootText('prefixSave');
 const message=el('message').querySelector('[data-boot-message]');
 if(message)showBootMessage(message.dataset.bootMessage);
 const panel=el('otaWatchPanel');
 panel.lang=bootLanguage;
 panel.querySelector('summary').textContent=bootText('watchTitle');
 panel.querySelector('.sub').textContent=bootText('watchHelp');
 el('otaBytes').setAttribute('aria-label',bootText('watchBytes'));
 showOtaWatchMessage(otaWatchMessage);
 gateOtaWatch();
}
function gateOtaWatch(){
 const available=state?.ota_ready===true&&typeof state.boot_session_id==='string'&&/^[0-9a-f]{16}$/.test(state.boot_session_id);
 el('otaWatchPanel').hidden=!available&&!otaWatch&&!el('otaWatchStatus').textContent;
 el('otaWatch').disabled=!otaWatch&&(!available||!connected||coreChanged||!controlCore);
 el('otaWatch').textContent=bootText(otaWatch?'watchStop':'watchStart');
}
async function toggleOtaWatch(){
 if(otaWatch){otaWatch.abort();return;}
 if(el('otaWatch').disabled)return;
 const watch=otaWatch=new AbortController(),boot=state.boot_session_id;
 const bar=el('otaBytes');
 bar.hidden=true;showOtaWatchMessage('watchConnecting');gateOtaWatch();
 let expired=false,ready=false,received=0,total=0,written=0;
 const timer=setTimeout(()=>{expired=true;watch.abort();},125000);
 try{
  const response=await fetch('/api/v1/ota/progress',{cache:'no-store',redirect:'error',signal:watch.signal,
   headers:{'X-GROVA-Core':controlCore}});
  if(response.status===503){showOtaWatchMessage('watchBusy');return;}
  if(!response.ok||response.headers.get('Content-Type')!=='application/x-ndjson')throw Error();
  const reader=response.body.getReader(),decoder=new TextDecoder('utf-8',{fatal:true});
  let buffer='';
  while(true){
   const chunk=await reader.read();
   if(chunk.done||watch.signal.aborted||state?.boot_session_id!==boot||coreChanged)throw Error();
   received+=chunk.value.length;
   if(received>2048)throw Error();
   buffer+=decoder.decode(chunk.value,{stream:true});
   const lines=buffer.split('\n');buffer=lines.pop();
   for(const [index,line] of lines.entries()){
    const event=JSON.parse(line);
    // Flat records contain only fixed names, states, the boot ID and byte counts.
    // JSON.parse alone silently keeps the last value of a repeated key.
    const fields=ready?3:2;
    if(!event||Object.keys(event).length!==fields||line.split(':').length!==fields+1)throw Error();
    if(!ready){
     if(event.state!=='ready'||event.boot!==boot)throw Error();
     ready=true;showOtaWatchMessage('watchWaiting');continue;
    }
    if(event.state==='failed'||event.state==='finished'){
     if(index!==lines.length-1||buffer)throw Error();
     if(event.state==='failed'&&!total&&event.written===0&&event.total===0){
      showOtaWatchMessage('watchFailed');return;
     }
    }
    if(!Number.isSafeInteger(event.written)||event.written<written||!Number.isSafeInteger(event.total)||
       event.total<=0||event.total>16777216||event.written>event.total||(total&&event.total!==total))throw Error();
    if(event.state==='failed'&&total){showOtaWatchMessage('watchFailed');return;}
    if(event.state==='finished'){
     if(!total||written!==total||event.written!==total)throw Error();
     showOtaWatchMessage('watchFinished');return;
    }
    if(event.state!=='progress'||(!total&&event.written!==0)||
       (total&&Math.floor(event.written*10/total)<=Math.floor(written*10/total)))throw Error();
    written=event.written;total=event.total;
    bar.max=total;bar.value=written;bar.hidden=false;
    showOtaWatchMessage('watchProgress');
   }
  }
 }catch{
  showOtaWatchMessage(watch.signal.aborted&&!expired?'watchStopped':'watchInterrupted');
 }finally{
  clearTimeout(timer);watch.abort();otaWatch=null;gateOtaWatch();
 }
}
function gateControls(){
 wizardNotice();
 renderPanelGuide();
 syncPidPreview();
 gatePhaseClock();
 gateUsageMeters();
 gateSettingReview();
 gateHistoryRetention();
 gateOtaWatch();
 gateMqttRestore();
 gateSensorReferences();
 gateRepairs();
 el('downloadDiagnostics').disabled=!connected||!state;
 gateClimateInputs();
 gateNamedClimate();
 gateVirtualBackup();
 gateOutputs();
 const conflict=equipmentConflict(state);
 gateEquipmentEditor(conflict);
 gateDashboardLayout();
 gateResume();
 gateEquipmentWizard(conflict);
 gateEquipmentBackup();
 systemBackup.gate();
 gateScheduleClock();
 updateOnboarding();
}
function gateRepairs(){
 el('resetEquipment').disabled=!canResetEquipment();
 el('resetTargets').disabled=!connected||busy||!confirmedPause(state)||!state?.boot_session_id||
  !Number.isFinite(state?.targets?.temperature_c)||!Number.isFinite(state?.targets?.humidity_pct);
 let fanFault=false;
 for(const fan of [1,2]){
  const button=el('repairFanPolicy'+fan);
  button.hidden=state?.settings_checks?.fan!==false||state?.fan_policy_checks?.['FAN'+fan]!==false;
  button.disabled=button.hidden||!connected||busy||state?.rest_mode?.enabled!==true||!state?.boot_session_id;
  if(!button.hidden)fanFault=true;
 }
 el('fanPolicyRepair').hidden=!fanFault;
 const hostnameAvailable=typeof state?.ota_hostname_prefix==='string';
 el('otaHostnamePanel').hidden=!hostnameAvailable;
 el('otaPrefixFault').hidden=state?.ota_hostname_settings_ok!==false;
 el('saveOtaPrefix').disabled=!hostnameAvailable||!connected||busy||!confirmedPause(state);
 const repair=state?.pump_budget_repair_needed===true;
 el('pumpBudgetRepairPanel').hidden=!repair;
 el('pumpBudgetRepair').disabled=!canConfigure||!repair||!connected||busy||!confirmedPause(state)||!state?.boot_session_id||
  state.time_synced!==true||!isUint32(state.equipment_revision);
}
function currentOutputStatus(){
 return freshSetupStatus()&&state.outputs_ready===true&&/^[0-9a-f]{16}$/.test(state.boot_session_id||'')&&
  isUint32(state.equipment_revision);
}
function canApplyOutput({fan,output,device}){
 if(!canOperate||coreChanged||!connected||state?.rest_mode?.enabled!==false)return false;
 if(output){
  const port=state.outputs.find(o=>o.id===output);
  if(!port?.ready||port.assigned)return false;
  // The voltage control doubles as the only individual OFF button.
  if(port.kind==='0_10v'&&el('value_'+output)?.valueAsNumber===0)return state.outputs_ready===true;
 }
 if(!currentOutputStatus()||((fan||device)&&!state.equipment_settings_ok))return false;
 if(fan&&!state.fan_ports?.[Number(fan)-1]?.enabled)return false;
 if(device){
  const assigned=state.equipment.find(e=>e.id===device);
  if(!assigned||assigned.startup_remaining_ms>0)return false;
  if(assigned.profile==='light_pwm_12v'&&(!state.healthy||assigned.reason==='OUTPUT_INIT'))return false;
 }
 return true;
}
function gateOutputs(){
 for(const button of document.querySelectorAll('[data-energize="1"]')){
  button.disabled=!canApplyOutput(button.dataset);
 }
 for(const button of document.querySelectorAll('[data-output]:not([data-energize="1"])')){
  const port=state?.outputs.find(o=>o.id===button.dataset.output);
  button.disabled=!connected||!canOperate||!!port?.assigned;
 }
}
function gateEquipmentEditor(conflict){
 const blocked=!connected||busy||!!pendingEquipment;
 el('saveEquipment').disabled=blocked||!state?.settings_ok||conflict;
 if(el('portEditorFields'))el('portEditorFields').disabled=blocked;
 el('discardEquipment').disabled=blocked;
 if(conflict&&equipmentDirty&&!pendingEquipment)uiNote('assignmentHelp','edOther');
}
function gateResume(){
 el('rest').disabled=!canOperate||coreChanged||!connected||busy||equipmentSaving||!!pendingEquipment||
  (confirmedPause(state)&&(!state.settings_ok||!currentOutputStatus()));
 const resumeDialog=el('resumeDialog');
 const resumeBootChanged=resumeDialog.open&&resumeDialog.dataset.bootSession!==(state?.boot_session_id||'');
 const resumeChanged=resumeDialog.open&&resumeDialog.dataset.revision!==String(state?.equipment_revision);
 const pauseSaveFailed=state?.pause_save_failed===true;
 el('confirmResume').disabled=el('rest').disabled||!confirmedPause(state)||resumeBootChanged||resumeChanged;
 if(resumeDialog.open&&coreChanged)setResumeNote('blocked');
 else if(resumeDialog.open&&!currentOutputStatus())setResumeNote('unknown');
 else if(pauseSaveFailed)setResumeNote('resave');
 else if(resumeDialog.open&&!confirmedPause(state))setResumeNote('review');
 else if(resumeBootChanged)setResumeNote('reboot');
 else if(resumeChanged)setResumeNote('changed');
 else if(resumeDialog.open&&connected)updateResumeDialog();
}
function gateEquipmentWizard(conflict){
 document.querySelectorAll('[data-add-device]').forEach(b=>b.disabled=!connected||busy||equipmentSaving||!!pendingEquipment||!state?.settings_ok||!state?.equipment_settings_ok||coreChanged);
 el('bulkEquipment').disabled=!connected||busy||equipmentSaving||!!pendingEquipment;
 el('wizardNext').disabled=!connected||!state?.settings_ok||busy||equipmentSaving||!!pendingEquipment||conflict;
 if(wizard?.step==='port'&&connected){
  const choices=el('wizardPorts');
  if(choices.dataset.available!==portChoiceSignature(matchingPorts())){
   choices.replaceChildren();renderWizardChoices(choices);
  }
 }
 for(const choice of el('wizardPorts').querySelectorAll('button'))choice.disabled=!connected||conflict||busy||coreChanged;
 for(const id of ['wizardBack','wizardCancel','wizardRemove'])el(id).disabled=busy||equipmentSaving||!!pendingEquipment;
 if(wizard&&conflict&&!pendingEquipment)uiNote('wizardError','edConflict');
}
function gateEquipmentBackup(){
 el('rtcToggle').disabled=!connected;
 el('saveDisplay').disabled=!connected||busy;
 el('exportConfiguration').disabled=!connected||busy;
 el('backupFile').disabled=busy||!!pendingEquipment;
 const backupCurrent=currentRestoreContext(equipmentBackupContext);
 if(connected&&backupDraft&&!backupCurrent)uiNote('backupPreview','restoreStale');
 invalidateRestoreCheck('equipment');
 el('checkEquipmentBackup').disabled=busy||!!pendingEquipment||!backupDraft||!backupCurrent||restoreCheckPending.equipment;
 el('restoreConfiguration').disabled=el('checkEquipmentBackup').disabled||blockedRestores.has(backupDraft);
}
function gateScheduleClock(){
 const zoneOptions=state?.schedule_timezones||[],zoneSelect=el('scheduleZone');
 el('timezoneControls').hidden=!zoneOptions.length;
 const zoneSignature=JSON.stringify([zoneOptions,state?.schedule_timezone]);
 if(zoneSelect.dataset.signature!==zoneSignature){
  zoneSelect.replaceChildren(...zoneOptions.map(zone=>new Option(zone,zone)));
  zoneSelect.value=state?.schedule_timezone||'';
  zoneSelect.dataset.signature=zoneSignature;
 }
 zoneSelect.disabled=!connected||busy||!zoneOptions.length||state?.rest_mode?.enabled!==true;
 el('saveZone').disabled=zoneSelect.disabled||!/^[0-9a-f]{16}$/.test(state?.boot_session_id||'');
 const manualClockAvailable=connected&&state?.manual_time_available===true;
 el('manualClock').hidden=!manualClockAvailable;
 el('manualClock').disabled=!manualClockAvailable||busy||state?.rest_mode?.enabled!==true||
  !/^[0-9a-f]{16}$/.test(state?.boot_session_id||'');
 const hardwareClockAvailable=manualClockAvailable&&state?.manual_time_rtc_available===true;
 el('manualRtcOption').hidden=!hardwareClockAvailable;
 el('manualRtcWrite').disabled=!hardwareClockAvailable||el('manualClock').disabled;
 if(!hardwareClockAvailable)el('manualRtcWrite').checked=false;
 el('manualClockHint').hidden=!manualClockAvailable||state?.rest_mode?.enabled!==false;
}
let statusRequest;
async function refreshAfterCommand(){
 // A GET already in flight may still contain the state before the command.
 if(statusBusy)await statusRequest;
 // Foreground recovery may already have started the next GET.
 return statusBusy?statusRequest:refresh();
}
async function refresh(){
 if(statusBusy)return false;
 statusBusy=true;
 statusRequest=readStatus();
 return statusRequest;
}
async function readStatus(){
 // A poll already in flight when the POST finishes cannot verify its result.
 const equipmentSave=pendingEquipment?.acknowledged||pendingEquipment?.uncertain?pendingEquipment:null;
 const profileSave=pendingProfileSave;
 const visibilityEpoch=statusVisibilityEpoch,requestWarningEpoch=warningEpoch;
 const commandEpoch=uncertainCommandEpoch;
 try{
 const wasConnected=connected;
 const statusStart=performance.now();
 const {response:r,data:d}=await apiRequest('/api/v1/status?compression=deflate',{cache:'no-store'});
 const statusMs=performance.now()-statusStart;
 if(visibilityEpoch!==statusVisibilityEpoch||commandEpoch!==uncertainCommandEpoch)return false;
 if(!r.ok)throw Error('Status nicht erreichbar');
 if(typeof d?.cube_id!=='string'||!d.cube_id)throw Error('Controllerkennung fehlt');
 updateAccess(r.headers.get('X-GROVA-Role'));
 if(!controlCore)controlCore=d.cube_id;
 else if(controlCore!==d.cube_id)blockChangedCore(d.cube_id);
 const restarted=state&&(state.cube_id!==d.cube_id||d.uptime_s<state.uptime_s||
  (state.boot_session_id&&d.boot_session_id&&state.boot_session_id!==d.boot_session_id));
 if(restarted){
  if(otaWatch)otaWatch.abort();
  el('resetScope').value='';selectResetScope();
  clearRedundancyResult();
  clearSensorReferences();
  seenOverviewSignals.clear();
  rememberedPhysicalSensors.clear();
  ++historySession;
  clearPeriodHistory('');
  openDiagnoses.clear();
  clearHistoryRecipe();
  historyData=null;historyFetchedAt=null;historyPointUptime=null;
  el('trendLiveJson').disabled=true;
  clearClimateScore();syncClimateScore();
  trendAggregate=null;trendAggregateCatalog=null;++trendAggregateRequest;
  trendAggregateBusy=false;trendAggregateAt=-Infinity;
  if(state.cube_id!==d.cube_id){el('trendSeries').replaceChildren();el('trendCompare').value='';el('trendOutput').value='';}
  refreshHistoryComparison();
  historyReceivedAt=null;chartStatusText('restarted');
  drawHistory();refreshHistorySummary();
 }
 if(state?.cube_id!==d.cube_id){
  loadRedundancy(d.cube_id);
  loadHistoryTargets(d.cube_id);
  loadDashboardCards(d.cube_id);
 }
 const historyClockChanged=wasConnected&&!restarted&&
  (state?.schedule_timezone!==d.schedule_timezone||state?.time_synced!==d.time_synced);
 const historyEventsChanged=el('eventHistory').open&&['overview','history'].includes(currentView)&&
  JSON.stringify(state?.event_log)!==JSON.stringify(d.event_log);
 const historyConfigChanged=state?.equipment_revision!==d.equipment_revision||
  state?.equipment_settings_ok!==d.equipment_settings_ok;
 if(restarted||state?.cube_id!==d.cube_id||(d.ota_hostname_settings_ok!==false&&state?.ota_hostname_prefix!==d.ota_hostname_prefix))
  el('otaPrefix').value=d.ota_hostname_prefix||'';
 trackSensorChanges(wasConnected&&!restarted?state:null,d);
 const previous=state;
 state=d;connected=true;setupStatus(requestWarningEpoch===warningEpoch);
 equipmentHistory.observe(previous,d);
 recordSystemMonitor(d,statusMs,restarted||!wasConnected);
 renderUpdateCheck();
 refreshProfileBindingStatus?.();el('signalConnectionNotice').hidden=true;el('sensorConnectionNotice').hidden=true;if(!initialized){buildControls(d);initialized=true;}
 if(el('mqttInputs').open)renderMqttInputs();
 if(restarted||!wasConnected)checkSavedSerials();
 syncClimateScore();
 if(profileSave&&profileSave===pendingProfileSave){
  pendingProfileSave=null;
  profileSave(d);
 }
 el('controllerName').textContent=d.cube_id;
 renderOperationStatus('online');

 renderOverviewMemory(d);
 renderSensors(d);renderVirtualClimate(d.virtual_climate);renderNamedClimate(d.virtual_sensors);renderEquipment(d);refreshSensorOptions();settleEquipment(d,equipmentSave);updateControllerMap();
 renderOutputReadings(d);
 renderFans(d);updateDeviceSummaries(d);
 if(requestWarningEpoch===warningEpoch)renderWarnings(d,true);
 renderEvents(d);
 renderConnectionSettings(d);
 systemDiagnosticsDirty=true;renderSystemDiagnostics();gateControls();
 if(currentView==='settings'&&el('settingSearch').value)refreshSettingMatches();
 if(historyClockChanged)refreshHistoryClock();
 if(['overview','history'].includes(currentView)){
  if(!wasConnected||restarted)refreshHistory();
  else{
   if(historyClockChanged||historyConfigChanged||historyEventsChanged)drawHistory();
   if(historyConfigChanged)refreshHistorySummary();
  }
 }
 return true;
 }catch(e){
  if(visibilityEpoch===statusVisibilityEpoch&&commandEpoch===uncertainCommandEpoch)showOffline();
  return false;
 }finally{
  statusBusy=false;
  if(visibilityEpoch!==statusVisibilityEpoch&&!document.hidden)refresh();
 }}
