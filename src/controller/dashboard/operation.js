
const operationLabels={
 nextTitle:['Nächste Aktion','Next action'],nextLabel:['Nächste geplante Aktion','Next scheduled action'],
 noSchedule:['Keine geplante Aktion in den nächsten 24 Stunden.','No scheduled action in the next 24 hours.'],
 invalidNext:['Nächste Aktion nicht prüfbar.','Cannot verify the next action.'],
 scheduleWait:['Wiederanlauf ausstehend','Restart pending'],schedulesPaused:['Zeitpläne pausiert.','Schedules paused.'],
 clockWait:['Warte auf gültige Uhrzeit.','Waiting for a valid clock.'],
 today:['Heute','Today'],tomorrow:['Morgen','Tomorrow'],afterTomorrow:['Übermorgen','Day after tomorrow'],
 pulse:['Impuls','Pulse'],on:['Ein','On'],off:['Aus','Off'],
 safety:['Ausgangssicherheit','Output safety'],connecting:['Verbindung wird hergestellt …','Connecting …'],
 loading:['Verbinden …','Connecting …'],pending:['Ausgangszustand wird geladen','Loading output state'],
 checking:['Boardstatus wird geprüft …','Checking controller status …'],
 unreachable:['Board nicht erreichbar','Controller unavailable'],unknown:['Ausgangszustand unbekannt','Output state unknown'],
 last:['Angezeigte Werte sind zuletzt empfangen. Verbindung prüfen.','Showing the last readings. Check the connection.'],
 direct:['Direkt verbunden','Direct connection'],wifi:['WLAN verbunden','Wi-Fi connected'],
 disconnected:['WLAN nicht verbunden','Wi-Fi disconnected'],unhealthy:['Online · Board prüfen','Online · Check controller'],
 retry:['Pause erneut speichern','Save pause again'],resume:['Betrieb fortsetzen','Resume operation'],pause:['Alles pausieren','Pause all'],
 paused:['Ausgänge pausiert','Outputs paused'],restarting:['Ausgänge pausiert · Wiederanlauf ausstehend','Outputs paused · Restart pending'],
 notReady:['Ausgangstreiber nicht bereit','Output drivers unavailable'],settings:['Einstellungen prüfen','Check settings'],
 manualOnly:['Manuell freigegeben · Zeitpläne pausiert','Manual control enabled · Schedules paused'],
 automatic:['Automatik freigegeben','Automation enabled'],manual:['Manuelle Bedienung freigegeben','Manual control enabled'],
 failed:['Die Pause konnte nicht vollständig gespeichert werden.','Pause could not be fully saved.'],
 title:['Betrieb fortsetzen?','Resume operation?'],cancel:['Abbrechen','Cancel'],confirm:['Betrieb freigeben','Enable operation'],
 locked:['Gesperrt','Locked'],release:['Ausgänge freigeben','Enable outputs'],
 autoInfo:['Diese Geräte können je nach Zeitplan oder Messwert anlaufen.','These devices may start in response to a schedule or sensor reading.'],
 manualInfo:['Die Ausgänge werden für die manuelle Bedienung freigegeben.','Outputs will be available for manual control.'],
 resave:['Schließe den Dialog und speichere die Pause erneut.','Close the dialog and save the pause again.'],
 review:['Schließe den Dialog und prüfe den Betriebszustand erneut.','Close the dialog and check the operating state again.'],
 reboot:['Der Core wurde neu gestartet. Schließe den Dialog und prüfe die Freigabe erneut.','The Core restarted. Close the dialog and review the release again.'],
 changed:['Die Belegung wurde geändert. Schließe den Dialog und prüfe die Freigabe erneut.','Assignments changed. Close the dialog and review the release again.'],
 blocked:['Core gewechselt. Prüfe die Adresse und lade die Seite neu.','The Core changed. Check the address and reload the page.'],
 mismatch:['Anderer Core unter dieser Adresse','Different Core at this address'],
 idHelp:['Die Gerätekennung hat sich geändert. Steuerbefehle sind in diesem Fenster gesperrt. Prüfe die Adresse und die Kennung am Gerät. Beim Neuladen gehen offene Entwürfe verloren.',
  'The controller ID changed. Commands are blocked in this window. Check the address and ID on the device. Reloading will discard unsaved drafts.'],
 reload:['Seite neu laden','Reload page'],previous:['Bisher','Previous'],reply:['Antwort','Response'],different:['abweichende Kennung','different ID']
};
const pauseSaveReasonLabels={
 RECOVERY_INHERITED:['Beim Start wurde eine Freigabesperre erkannt.','A restart block was detected at startup.'],
 RECOVERY_CURRENT:['Ein Speicherfehler seit dem Start sperrt die Freigabe.','A storage fault since startup is blocking release.'],
 REST_INVALID:['Der Pauseneintrag ist ungültig oder unbestätigt.','The pause record is invalid or unconfirmed.'],
 INTENT_INVALID:['Die Betriebsvorgabe ist ungültig oder unbestätigt.','The operation intent is invalid or unconfirmed.'],
 FAN_SAVE:['Das Speichern des Lüfterstopps wurde nicht bestätigt.','Saving the fan stop was not confirmed.'],
 SAVE_UNCONFIRMED:['Das Speichern der Pause wurde nicht bestätigt.','Saving the pause was not confirmed.']
};
function pauseSaveReasonLabel(d,lang=eventLanguage){
 const key=d.pause_save_reason;
 return d.pause_save_failed===true&&typeof key==='string'&&Object.hasOwn(pauseSaveReasonLabels,key)
  ?pauseSaveReasonLabels[key][lang==='en'?1:0]:null;
}
function operationText(key){
 return operationLabels[Object.hasOwn(operationLabels,key)?key:'unknown'][eventLanguage==='en'?1:0];
}
let operationPhase='loading',resumeNote='',changedCoreId='';
function setResumeNote(key){
 resumeNote=key;
 el('resumeDescription').textContent=operationText(key);
}
function translateOperation(){
 const t=operationText;
 const preview=el('nextAction').parentElement;
 preview.lang=eventLanguage;
 preview.setAttribute('aria-label',t('nextLabel'));
 preview.querySelector('h3').textContent=t('nextTitle');
 for(const node of [document.querySelector('header'),el('resumeDialog'),el('coreChange')])node.lang=eventLanguage;
 el('operationState').setAttribute('aria-label',t('safety'));
 el('resumeTitle').textContent=t('title');
 el('resumeDialog').querySelector('[value="cancel"]').textContent=t('cancel');
 el('confirmResume').textContent=t('confirm');
 if(resumeNote)setResumeNote(resumeNote);
 el('coreChange').querySelector('h2').textContent=t('mismatch');
 el('coreChange').querySelector('p').textContent=t('idHelp');
 el('coreChange').querySelector('button').textContent=t('reload');
 if(coreChanged)showChangedCoreIds();
 renderOperationStatus(operationPhase);
}
function showChangedCoreIds(){
 const t=operationText;
 el('changedCoreIds').textContent=t('previous')+' · '+controlCore+' · '+t('reply')+' · '+(changedCoreId||t('different'));
}
function renderOperationStatus(phase){
 operationPhase=phase;
 const d=state,t=operationText;
 renderNextAction(phase==='online'?d:null);
 if(phase!=='online'||!d){
  el('connection').textContent=t(phase==='offline'?'unreachable':phase==='checking'?'checking':'connecting');
  el('boardHealth').textContent=phase==='offline'?'Offline':t('loading');
  el('lockState').textContent=t(phase==='loading'?'pending':'unknown');
  el('lockHelp').textContent=phase==='offline'?t('last'):'';
  el('rest').textContent=t(phase==='loading'?'release':'locked');
  delete el('operationState').dataset.paused;
  return;
 }
 el('connection').textContent=d.wifi_direct?t('direct')+' · '+d.ip:d.wifi_connected?t('wifi')+' · '+d.ip:t('disconnected');
 el('boardHealth').textContent=d.healthy?'Online':t('unhealthy');
 el('rest').textContent=t(d.pause_save_failed===true?'retry':confirmedPause(d)?'resume':'pause');
 const automatic=[...d.equipment.filter(e=>e.enabled!==false),...(d.fan_ports||[]).filter(f=>f.enabled)].some(e=>e.mode==='automatic'||e.plan?.enabled);
 el('lockState').textContent=t(d.rest_mode.enabled?(d.schedule_resume_pending?'restarting':'paused'):
  !d.outputs_ready?'notReady':!d.settings_ok||!d.equipment_settings_ok?'settings':
  d.schedule_run_enabled===false?'manualOnly':automatic?'automatic':'manual');
 el('operationState').dataset.paused=String(d.rest_mode.enabled);
 el('lockHelp').textContent=coreChanged?t('blocked'):d.pause_save_failed===true?pauseSaveReasonLabel(d)||t('failed'):'';
}
function confirmedPause(d){
 return d?.rest_mode?.enabled===true&&d.pause_save_failed!==true&&
  d.schedule_resume_pending!==true&&d.schedule_run_enabled!==true;
}
function toggleRest(){
 gateResume();
 if(!state||el('rest').disabled)return;
 if(!confirmedPause(state)){send({cmd:'set_rest_mode',enabled:true});return;}
 const dialog=el('resumeDialog');
 dialog.dataset.revision=String(state.equipment_revision);
 dialog.dataset.bootSession=state.boot_session_id;
 updateResumeDialog();
 el('confirmResume').disabled=false;
 dialog.showModal();
}
// A sensor-only installation is a browser preference for one Core, never a controller command.
const setupFreshMs=9000; // Three status polling intervals.
let monitorCore='',setupReceivedAt=-Infinity,setupExpiry;
function isMonitor(){
 if(!state)return false;
 if(monitorCore===state.cube_id)return true;
 try{return localStorage.getItem('grova.monitor.'+state.cube_id)==='1';}catch{return false;}
}
function useAsMonitor(){
 if(!freshSetupStatus()||!unusedCore(state))return;
 monitorCore=state.cube_id;
 try{localStorage.setItem('grova.monitor.'+monitorCore,'1');}catch{}
 closeOnboarding();
}
// A Core identity change locks setup until reload, even with fresh readings.
function freshReadingStatus(){
 return connected&&state&&performance.now()-setupReceivedAt<setupFreshMs;
}
function freshSetupStatus(){
 return !coreChanged&&freshReadingStatus();
}
function emptyCoreSetup(d){
 return d.healthy===true&&d.settings_ok===true&&d.equipment_settings_ok===true&&d.outputs_ready===true&&
  d.rest_mode?.enabled===true&&d.pause_save_failed===false&&d.schedule_resume_pending===false&&d.schedule_run_enabled===false&&
  d.output_roles_assigned===false&&d.equipment_revision===0&&Array.isArray(d.equipment)&&!d.equipment.length&&
  d.fan_ports?.length===2&&d.fan_ports.every(f=>f.enabled===false)&&
  d.outputs?.length===5&&d.outputs.every(o=>o.assigned===false&&o.ready===true)&&
  Array.isArray(d.devices)&&Array.isArray(d.signals)&&!!d.boot_session_id;
}
function unusedCore(d){
 return emptyCoreSetup(d)&&!d.signals.some(r=>r.quality==='STALE')&&d.devices.every(s=>sensorStatus(s)==='sensorReady');
}
function expireSetupStatus(){
 gateOutputs();
 gateResume();
 updateOnboarding();
}
function setupStatus(received){
 setupReceivedAt=received?performance.now():-Infinity;
 clearTimeout(setupExpiry);
 clearTimeout(measurementTimer);
 measurementExpiry=Infinity;
 if(received)setupExpiry=setTimeout(expireSetupStatus,setupFreshMs+50);
 else expireSetupStatus();
}
for(const type of ['online','offline'])window.addEventListener(type,()=>setupStatus(false));
function openOnboarding(){
 if(!freshSetupStatus()||!confirmedPause(state))return;
 showView('overview');
 if(currentView!=='overview')return;
 history.replaceState(null,'',location.pathname+location.search+'#onboarding');
 updateOnboarding();
 el('onboardingTitle').focus();
}
function closeOnboarding(){
 if(location.hash==='#onboarding')history.replaceState(null,'',location.pathname+location.search);
 showView('overview');
 el('appContent').focus({preventScroll:true});
}
function openSetting(field){
 showView('settings');
 if(currentView!=='settings')return;
 revealSetting(el(field));
}
function revealSetting(target){
 for(let parent=target.parentElement;parent;parent=parent.parentElement){
  if(parent.tagName==='DETAILS')parent.open=true;
 }
 // The native toggle event runs later. Present current permissions, broker
 // status and file controls before moving focus into the opened form.
 if(el('mqttInputs').contains(target))renderMqttInputs();
 target.focus();
}
function updateOnboarding(){
 updateClimateHelp();
 const panel=el('onboarding'),fresh=freshSetupStatus();
 // Paired firmware reports a role on every status and never subscribes to unsigned inputs.
 el('addMqttSensor').hidden=!fresh||!!dashboardRole;
 el('mqttInputForm').hidden=el('mqttRestoreControls').hidden=!!dashboardRole||!controlCore;
 if(!fresh){
  if(!el('mqttSensorPanel').hidden){
   el('mqttSensorPanel').hidden=true;
   renderReadingCards(state);
  }
  if(el('mqttInputs').open)previewMqttInput();
 }
 if(state&&!freshReadingStatus()){
  disconnectedDevices();
  el('signalConnectionNotice').hidden=el('signals').childElementCount===0;
  el('sensorConnectionNotice').textContent=sensorOfflineText();
  el('sensorConnectionNotice').hidden=false;
 }
 const receipt=el('wizardReceipt');
 if(!fresh||!confirmedEquipmentPause(state)||receipt.dataset.boot!==state.boot_session_id||wizard||bulkOpen||currentView!=='manage'||
    receipt.dataset.revision!==String(state.equipment_revision))receipt.hidden=true;
 const unused=fresh&&unusedCore(state),monitor=unused&&isMonitor();
 if(location.hash==='#onboarding'&&connected&&state?.rest_mode?.enabled===false){
  history.replaceState(null,'',location.pathname+location.search);
 }
 panel.hidden=!canConfigure||location.hash!=='#onboarding'||!fresh||!confirmedPause(state)||!!wizard;
 const intro=el('setupIntro');
 intro.hidden=!unused||monitor||!panel.hidden||!!wizard||!!soilDevices(state).length;
 renderSoil(fresh);
 renderSensorCount(fresh);
 updateSensorPlan(fresh,!intro.hidden);
 el('sensorPorts').hidden=!fresh;
 gateSensorGuide(fresh);
 gateDriverWizard();
 sensorReplacement.gate();
 equipmentHistory.render();
 gateSensorSettingsBackup();
 gateDistanceMonitor();
 gateSystemMonitor();
 gateSensorHealth();
 renderSensorChange(fresh,!intro.hidden);
 updateBindingReview();
 updateSensorAssistant();
 el('rest').hidden=!!(!panel.hidden||!receipt.hidden||wizard&&confirmedPause(state)||unused&&currentView!=='settings');
 el('manageActions').querySelector('[data-add-device]').hidden=!panel.hidden||!receipt.hidden;
 el('systemSetup').hidden=!panel.hidden;
 el('emptyEquipment').hidden=!fresh||!state.equipment_settings_ok||!state.equipment_revision||!!state.equipment.length||
  !!state.fan_ports?.some(f=>f.enabled);
 el('deviceState').hidden=!!(unused&&el('pumpBudgetRepairPanel').hidden&&el('fanPolicyRepair').hidden);
 el('systemSetup').disabled=!fresh||!confirmedPause(state)||busy||equipmentSaving||!!pendingEquipment;
 el('setupNote').hidden=!fresh||confirmedPause(state);
 el('onboardingMonitor').hidden=!unused;
 if(!intro.hidden){
  const sensors=state.devices;
  const more=el('setupSensors');
  more.hidden=!sensors.length;
  el('setupNoSensors').hidden=!!sensors.length;
  if(sensors.length){
   more.querySelector('strong').textContent=sensors.length+' '+uiText(sensors.length===1?'sensorFound':'sensorsFound')+' ›';
   const summary=more.querySelector('span');
   summary.hidden=sensors.length>1&&sensors.length<=4;
   if(!summary.hidden)summary.textContent=[...new Set(sensors.flatMap(sensorQuantities))].join(' · ');
  }
 }
 if(panel.hidden)return;
 const hasEquipment=state.equipment.length>0||state.fan_ports?.some(f=>f.enabled);
 const chooseClock=state.time_synced===false&&!el('manualClock').disabled;
 el('onboardingStep').textContent=uiText(hasEquipment?'assigned':'begin');
 el('onboardingProfile').hidden=!hasEquipment;
 el('onboardingProfile').disabled=busy||equipmentSaving||!!pendingEquipment;
 el('onboardingReview').hidden=!hasEquipment;
 el('onboardingReview').disabled=el('rest').disabled||!confirmedPause(state);
 el('onboardingTime').hidden=!chooseClock;
}
async function saveOtaHostname(){
 if(el('saveOtaPrefix').disabled)return;
 await send({cmd:'set_ota_hostname',prefix:el('otaPrefix').value,boot_session_id:state.boot_session_id});
}
async function saveScheduleZone(){
 if(el('saveZone').disabled)return;
 const timezone=el('scheduleZone').value,boot_session_id=state.boot_session_id;
 if(timezone&&confirm(uiText('confirmZone').replace('{zone}',timezone))){
  await send({cmd:'set_schedule_timezone',timezone,boot_session_id});
 }
}
async function useBrowserTime(){
 if(el('manualClock').disabled)return;
 const boot_session_id=state.boot_session_id;
 const writeRtc=!el('manualRtcWrite').disabled&&el('manualRtcWrite').checked;
 // A slow confirmation gets a new preview. Never write an unseen timestamp.
 for(let attempt=0;attempt<2;attempt++){
  const epoch_s=Math.floor(Date.now()/1000);
  const date=new Date(epoch_s*1000).toLocaleString(eventLanguages[uiLanguage].locale,{timeZone:state.schedule_timezone||'Europe/Berlin'});
  if(!confirm(uiText(writeRtc?'confirmRtc':'confirmTime').replace('{date}',date)))return;
  if(el('manualClock').disabled||state.boot_session_id!==boot_session_id||
     writeRtc&&el('manualRtcWrite').disabled)break;
  const age=Math.floor(Date.now()/1000)-epoch_s;
  if(age<0||age>5)continue;
  const request={cmd:'set_manual_time',epoch_s,boot_session_id};
  if(writeRtc)request.write_rtc=true;
  if(await send(request))uiNote('message',writeRtc?'setRtc':'setTime');
  return;
 }
 uiNote('message','timeExpired');
}
function updateResumeDialog(){
 const devices=[...state.equipment,...(state.fan_ports||[]).filter(f=>f.enabled)]
  .filter(e=>e.enabled!==false&&(e.plan?.enabled||e.mode==='automatic')).map(e=>{
   const profile=e.profile?setupProfile(e.profile):{connection:'pwm'};
   const info=e.mode==='automatic'?uiText('edAutomatic')+' · '+automationInfo(e):
    uiText('wSchedule')+(profile&&(e.plan.interval||e.plan.slots?.length)?' · '+planText(e,profile):'');
   return e.name+' · '+info;
  });
 const list=el('resumeDevices'),signature=JSON.stringify(devices);
 if(list.dataset.signature!==signature){
  list.dataset.signature=signature;list.replaceChildren();
  for(const text of devices){const item=document.createElement('li');item.textContent=text;list.append(item);}
 }
 setResumeNote(devices.length?'autoInfo':'manualInfo');
}
function resumeOperation(){
 const dialog=el('resumeDialog');
 gateResume();
 if(!dialog.open||el('confirmResume').disabled)return;
 const payload={cmd:'set_rest_mode',enabled:false,expected_revision:Number(dialog.dataset.revision),
  boot_session_id:dialog.dataset.bootSession};
 dialog.close();
 send(payload);
}
