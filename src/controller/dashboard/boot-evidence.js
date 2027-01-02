function sensorCounts(d){
 const records=items=>Array.isArray(items)?items.filter(item=>item&&typeof item==='object'&&!Array.isArray(item)):[];
 const devices=records(d.devices),virtual=d.virtual_sensors;
 return {
  physical_detected:devices.length,
  physical_ready:devices.filter(sensor=>sensor.valid===true).length,
  virtual_configured:virtual?.settings_ok!==false&&Array.isArray(virtual?.items)?records(virtual.items).length:null
 };
}
function ruleInputCounts(d){
 const ruleInputs={valid:0,unavailable:0,pending:0};
 for(const devices of [d.equipment,d.fan_ports]){
  if(!Array.isArray(devices))continue;
  for(const device of devices){
   if(!device||device.enabled!==true||device.mode!=='automatic'||!Array.isArray(device.automation?.rules))continue;
   for(const [index,rule] of device.automation.rules.entries()){
    if(!rule||typeof rule!=='object'||Array.isArray(rule))continue;
    const input=device.automation_status?.rules?.[index]?.input_state;
    if(input==='OK')++ruleInputs.valid;
    else if(['MISSING','STALE','INVALID'].includes(input))++ruleInputs.unavailable;
    else ++ruleInputs.pending;
   }
  }
 }
 return ruleInputs;
}
function imageDigest(value){
 return typeof value==='string'&&value.length===64&&!/[^0-9a-f]/i.test(value)&&!/^0+$/.test(value)?value:null;
}
const bootCaptions={
 language:['Sprache für Diagnose, Timer und Update','Diagnostics, timer and update language'],
 hostname:['OTA-Hostname','OTA hostname'],
 prefixTitle:['Lokaler OTA-Hostname','Local OTA hostname'],
 prefixLabel:['Namenspräfix','Name prefix'],
 prefixHelp:['Kleinbuchstaben, Ziffern und Bindestriche. Leer lassen für GROVA. Die eindeutige Boardkennung folgt automatisch. Wirksam ab dem nächsten Neustart.',
  'Use lowercase letters, digits and hyphens. Leave blank for GROVA. The unique board ID is added automatically. Takes effect at the next restart.'],
 prefixFault:['Das gespeicherte Präfix ist unbestätigt. Der aktuelle OTA-Hostname bleibt bis zum Neustart aktiv. Prüfe das Präfix und speichere es in Pause erneut.',
  'The saved prefix is unconfirmed. The current OTA hostname stays active until restart. Check the prefix and save it again in Pause.'],
 prefixSave:['Namen speichern','Save name'],
 prefixSaved:['Name für den nächsten Neustart gespeichert.','Name saved for the next restart.'],
 prefixRejected:['Speichern abgelehnt. Pause, Präfix und Speicher prüfen.','Save rejected. Check Pause, prefix and storage.'],
 commandUncertain:['Antwort fehlt. Ausführung unklar. Keine automatische Wiederholung.','No response. Command status unknown. No automatic retry.'],
 fanRestored:['Lüfter zurückgesetzt. Der Betrieb bleibt pausiert.','Fan reset. Operation remains paused.'],
 fanRejected:['Pause, Start und betroffenen Lüfter prüfen.','Check Pause, boot session and affected fan.'],
 fanStorage:['Pause oder Lüftereinstellungen konnten nicht gespeichert werden.','Could not save Pause or fan settings.'],
 testAccepted:['Testbefehl angenommen.','Test command accepted.'],
 downloadLimit:['Diagnosedaten überschreiten das Downloadlimit von 4.096 Byte.','Diagnostics exceed the download limit of 4,096 bytes.'],
 watchTitle:['OTA-Übertragung beobachten','Monitor OTA transfer'],
 watchHelp:['Vor dem Update öffnen. Die Anzeige wartet bis zu zwei Minuten. Die Übertragung wird separat gestartet.',
  'Open before updating. The monitor waits up to two minutes. Start the transfer separately.'],
 watchStart:['Anzeige starten','Start monitoring'],
 watchStop:['Anzeige beenden','Stop monitoring'],
 watchBytes:['Übertragene Firmware','Firmware transferred'],
 watchConnecting:['Verbindung wird aufgebaut…','Connecting…'],
 watchBusy:['Anzeige belegt oder OTA nicht verfügbar.','Monitor busy or OTA unavailable.'],
 watchWaiting:['Warte auf OTA-Übertragung…','Waiting for OTA transfer…'],
 watchChecking:['Abschluss wird geprüft.','Checking completion.'],
 watchFailed:['Übertragung fehlgeschlagen. OTA-Diagnose prüfen.','Transfer failed. Check OTA diagnostics.'],
 watchFinished:['Übertragung abgeschlossen. Nach dem Neustart Firmware und Boot-Status prüfen.',
  'Transfer complete. After restart, check the firmware and boot status.'],
 watchInterrupted:['Anzeige unterbrochen. Update-Status am Core prüfen.','Monitoring interrupted. Check update status on the Core.'],
 watchStopped:['Anzeige beendet.','Monitoring stopped.'],
 resumeWait:['Automatischer Wiederanlauf wartet','Automatic restart pending'],
 cutoff:['Digitale Zeitabschaltungen','Timed digital cutoffs'],
 timerLag:['Firmware-Timerverzögerung (zuletzt / Maximum)','Firmware timer lag (last / peak)'],
 portLag:['Abschaltungen / letzte Timerverzögerung','Cutoffs / last timer lag'],
 invalidTimer:['Nicht prüfbar','Cannot verify'],
 offline:['Keine aktuellen Startdaten verfügbar.','Current boot data unavailable.'],
 reset:['Letzte Neustartursache','Last reset reason'],
 slot:['Startpartition (SDK)','Boot slot (SDK)'],
 valid:['gültig','valid'],invalid:['ungültig','invalid'],aborted:['abgebrochen','aborted'],
 fresh:['neu','new'],pending:['Prüfung offen','Verification pending'],absent:['ohne Eintrag','no entry'],
 check:['Startprüfung','Boot check'],accepted:['Anwendung akzeptiert','Application accepted'],
 unspecified:['Keine Angabe zur Annahme','Acceptance not reported'],
 confirmationUnknown:['Startbestätigung nicht prüfbar','Cannot verify boot confirmation'],
 stateUnknown:['Status unbekannt','Status unknown'],safetyFailed:['Startprüfung fehlgeschlagen','Boot check failed'],
 confirmationFailed:['Bestätigung fehlgeschlagen','Confirmation failed'],
 rollback:['Update-Rückkehr','Update rollback'],
 rollbackReturned:['Update fehlgeschlagen. Vorherige Firmware gestartet.','Update failed. Previous firmware started.'],
 rollbackUnavailable:['Rückkehr nicht bestätigt. Ausgänge gesperrt.','Rollback unconfirmed. Outputs blocked.'],
 rollbackFailed:['Rückkehr fehlgeschlagen. Ausgänge gesperrt.','Rollback failed. Outputs blocked.'],
 elf:['Firmware-Fingerabdruck (ELF SHA-256)','Firmware fingerprint (ELF SHA-256)'],
 image:['Laufendes Image (SHA-256)','Running image (SHA-256)'],
 unavailable:['Nicht verfügbar','Unavailable'],nvs:['NVS beim Start','NVS at boot'],
 used:['belegt','used'],free:['frei','free'],total:['gesamt','total'],spaces:['Namensräume','namespaces'],
 records:['Lokale Datensätze','Local records'],stored:['gespeichert','saved'],empty:['leer','empty'],
 unreadable:['Nicht lesbar','Unreadable'],phase:['Phasenzeit','Phase time'],meters:['Verbrauchszähler','Usage meters'],
 unchecked:['Stand nicht prüfbar','Cannot verify progress'],dirty:['Ungespeicherte Änderungen','Unsaved changes'],
 saved:['Gespeichert','Saved'],noPlan:['Kein Plan','No plan'],counting:['Zählt noch','Still counting'],
 noMeters:['Keine Zähler','No meters'],failed:['Letzter OTA-Abbruch','Last OTA failure'],
 pumps:['Pumpenschutz im Speicher','Pump protection records'],
 manual_events:['Manuelle Starts','Manual starts'],scheduled_runs:['Zeitplan und Sensorstarts','Scheduled and sensor starts'],
 pump_budget:['Tagesbudget','Daily budget'],unused:['Unbenutzt','Unused'],
 pumpUnknown:['Pumpenschutz im Speicher nicht prüfbar. Vor dem Update die Einträge prüfen.',
  'Cannot verify pump protection records. Check them before updating.'],
 planReader:['Update und Wiederherstellung benötigen Firmware mit Unterstützung für Schema 3. Die Gerätesicherung enthält diese Einträge nicht.',
  'Both the update and the recovery image must support schema 3. The equipment backup excludes these records.'],
 pause:['Pause oder Gerätespeicher nicht bestätigt','Pause or device storage unconfirmed'],
 target:['Nur Anwendungsupdates zulässig','Only application updates are allowed'],
 rejected:['Founder-Firmware konnte nicht bestätigt werden','Could not verify Founder firmware'],
 auth:['Authentifizierung fehlgeschlagen','Authentication failed'],
 begin:['Update konnte nicht gestartet werden','Could not start update'],
 connect:['Verbindung fehlgeschlagen','Connection failed'],
 receive:['Empfang fehlgeschlagen','Receive failed'],
 end:['Update-Abschluss fehlgeschlagen','Update finalization failed'],
 otherError:['Unbekannter Fehler','Unknown error'],
 failures:['OTA-Fehler seit Start','OTA failures since boot'],
 failureUnknown:['Fehlerangaben zum Update nicht prüfbar','Cannot verify OTA failure details'],
 transfer:['Letzter fehlgeschlagener OTA-Transfer','Last failed OTA transfer'],
 written:[' Bytes geschrieben',' bytes written'],
 note:['Für die Update-Abnahme neuen Start, Image, Konfiguration und Pause separat vergleichen.',
  'To verify an update, check the new boot, running image, configuration and Pause separately.']
};
let bootLanguage='de';
function localizedCaption(catalog,key,lang){
 const pair=Object.hasOwn(catalog,key)&&catalog[key];
 return pair?.[lang==='en'?1:0]||pair?.[0]||eventLanguages[lang].unknown;
}
function bootText(key){return localizedCaption(bootCaptions,key,bootLanguage);}
function clearBootEvidence(){
 renderOutputReadings(state);
 el('bootEvidence')?.remove();
 el('bootUnavailable').hidden=false;
}
function setBootLanguage(value,save=false){
 bootLanguage=value==='en'?'en':'de';
 if(save)syncUiLanguage();
 el('bootLanguage').value=bootLanguage;
 el('bootLanguageBar').lang=bootLanguage;
 el('bootLanguageLabel').textContent=bootText('language');
 el('bootUnavailable').textContent=bootText('offline');
 renderOtaLanguage();
 renderSystemLanguage();
 if(save){try{localStorage.setItem('grova.bootLanguage',bootLanguage);}catch{}}
}
function validMeterWindow(item){
 if(!validCommandUsage(item)||item.starts===0xffffffff||
    !validCommandUsage({starts:item.saved_starts,on_ms:item.saved_on_ms})||
    item.on_ms<item.saved_on_ms||item.starts<item.saved_starts)return false;
 // A new window always starts with the digital output off.
 if(item.state==='saved')return item.on_ms===item.saved_on_ms&&item.starts===item.saved_starts;
 return item.state==='counting'&&(item.on_ms===item.saved_on_ms||item.starts>item.saved_starts);
}
function localProgress(section,record,phase){
 const unknown=bootText('unchecked'),changed=bootText('dirty'),saved=bootText('saved');
 if(!record||section?.settings_ok!==true||section.revision!==record[0])return unknown;
 if(phase){
  const p=section;
  if(p.count===0)return ['armed','counting','unsaved','active_s','saved_active_s'].some(k=>Object.hasOwn(p,k))?
   unknown:bootText('noPlan');
  if(!p.revision||!isUint32(p.count)||p.count>16||!isUint32(p.active_s)||!isUint32(p.saved_active_s)||
     typeof p.unsaved!=='boolean'||typeof p.counting!=='boolean'||typeof p.armed!=='boolean')return unknown;
  if(p.counting)return bootText('counting');
  return p.unsaved||p.active_s!==p.saved_active_s?changed:saved;
 }
 const meters=section.items;
 if(!Array.isArray(meters)||meters.length>3)return unknown;
 if(!meters.length)return bootText('noMeters');
 const available=new Set(['OUT12_1','OUT5_1','OUT12_2']);
 let dirty=false;
 for(const item of meters){
  if(!section.revision||!available.delete(item?.output)||!validMeterWindow(item))return unknown;
  if(item.on_ms!==item.saved_on_ms||item.starts!==item.saved_starts)dirty=true;
 }
 return dirty?changed:saved;
}
function renderPumpRecords(panel,d){
 if(!Object.hasOwn(d,'pump_records'))return;
 const records=d.pump_records,checks=d.equipment_storage_checks;
 const schemas={manual_events:[0,1],scheduled_runs:[0,2,3],pump_budget:[0,1]};
 const fields=Object.keys(schemas);
 const readable=key=>checks===undefined||(checks&&typeof checks==='object'&&!Array.isArray(checks)&&
  (!Object.hasOwn(checks,key)||checks[key]===true));
 const valid=records&&typeof records==='object'&&Object.keys(records).length===fields.length&&
  readable('storage')&&fields.every(key=>{
   const pair=records[key];
   return readable(key)&&Array.isArray(pair)&&pair.length===2&&pair.every(isUint32)&&
    schemas[key].includes(pair[0])&&(pair[0]!==0||pair[1]===0);
  });
 const heading=document.createElement('h4');
 heading.textContent=bootText('pumps');
 panel.append(heading);
 if(valid){
  for(const key of fields){
   const schema=records[key][0];
   row(panel,bootText(key),schema?'Schema '+schema:bootText('unused'));
  }
  if(records.scheduled_runs[0]!==3)return;
 }
 const note=document.createElement('p');
 note.className='notice';
 note.textContent=bootText(valid?'planReader':'pumpUnknown');
 panel.append(note);
}
function renderOtaFailure(panel,d,language,number){
 const t=bootText,count=d.ota_failure_count,progress=d.ota_last_failed_transfer;
 const phase=d.ota_last_error,known=new Map([['PAUSE','pause'],['TARGET','target'],['IMAGE','rejected'],
  ['AUTH','auth'],['BEGIN','begin'],['CONNECT','connect'],['RECEIVE','receive'],['END','end'],['UNKNOWN','otherError']]);
 const reported=Object.hasOwn(d,'ota_last_error'),counted=Object.hasOwn(d,'ota_failure_count');
 if((reported&&!known.has(phase))||(counted&&(!isUint32(count)||(count>0)!==reported))||
    (Object.hasOwn(d,'ota_last_failed_transfer')&&(
     !counted||!['CONNECT','RECEIVE','END','IMAGE'].includes(phase)||
     !isUint32(progress?.written_bytes)||!isUint32(progress?.total_bytes)||!progress.total_bytes||
     progress.written_bytes>progress.total_bytes||(phase==='CONNECT'&&progress.written_bytes!==0)||
     (phase==='IMAGE'&&progress.written_bytes!==progress.total_bytes)))){
  row(panel,t('failed'),t('failureUnknown'));
  return;
 }
 if(counted&&count)row(panel,t('failures'),number(count));
 if(reported)row(panel,t('failed'),t(known.get(phase)));
 if(progress)row(panel,t('transfer'),number(progress.written_bytes)+language.of+number(progress.total_bytes)+t('written'));
}
function renderBootEvidence(d){
 const panel=document.createElement('div');
 panel.id='bootEvidence';
 panel.lang=bootLanguage;
 const language=eventLanguages[bootLanguage],t=bootText;
 const number=n=>n.toLocaleString(language.locale);
 if(d.reset_reason)row(panel,t('reset'),Object.hasOwn(language.resets,d.reset_reason)?
  language.resets[d.reset_reason]:language.unknown);
 if(d.ota_ready===true&&typeof d.ota_hostname==='string'&&/^(?:GROVA|[a-z0-9](?:[a-z0-9-]{0,22}[a-z0-9])?)-[0-9A-F]{12}$/.test(d.ota_hostname)){
  row(panel,t('hostname'),d.ota_hostname+'.local');
 }
 const ota=d.firmware_ota,slot=ota?.running_slot,validSlot=['ota_0','ota_1'].includes(slot);
 const states=new Map([['valid','valid'],['invalid','invalid'],['aborted','aborted'],
  ['new','fresh'],['pending_verify','pending'],['not_recorded','absent']]);
 const acceptance=new Map([['pending','pending'],['state_unavailable','stateUnknown'],
  ['safety_failed','safetyFailed'],['confirmation_failed','confirmationFailed']]);
 row(panel,t('slot'),validSlot?slot+' · '+t(states.get(ota.state)):language.unknown);
 let confirmation='unspecified';
 if(ota&&Object.hasOwn(ota,'sdk_only'))confirmation='confirmationUnknown';
 else if(ota&&Object.hasOwn(ota,'acceptance')){
  confirmation=validSlot&&ota.state==='valid'&&ota.acceptance==='accepted'?'accepted':
   acceptance.get(ota.acceptance)||'confirmationUnknown';
 }
 row(panel,t('check'),t(confirmation));
 const recovery=new Map([['returned','rollbackReturned'],['unavailable','rollbackUnavailable'],
  ['request_failed','rollbackFailed']]);
 if(recovery.has(d.ota_rollback)){
  const returned=d.ota_rollback==='returned';
  const consistent=returned?validSlot&&ota.state==='valid'&&confirmation==='unspecified':
   ['stateUnknown','safetyFailed','confirmationFailed'].includes(confirmation);
  row(panel,t('rollback'),consistent?t(recovery.get(d.ota_rollback)):t('confirmationUnknown'));
 }
 const elf=imageDigest(d.firmware_elf_sha256);
 if(elf)row(panel,t('elf'),elf);
 row(panel,t('image'),imageDigest(d.firmware_image_sha256)||t('unavailable'));
 const n=d.boot_nvs;
 const known=n&&[n.used_entries,n.free_entries,n.total_entries,n.namespace_count].every(isUint32)&&
  n.total_entries>0&&n.namespace_count<=n.used_entries&&n.used_entries+n.free_entries<=n.total_entries;
 row(panel,t('nvs'),known?number(n.used_entries)+' '+t('used')+' · '+number(n.free_entries)+' '+t('free')+' · '+
  number(n.total_entries)+' '+t('total')+' · '+number(n.namespace_count)+' '+t('spaces'):t('unavailable'));
 const keys=['profile_phase','usage_meters','sensor_offsets'];
 if(Object.hasOwn(d.settings_checks||{},'sensor_profiles')||Object.hasOwn(d.local_records||{},'sensor_profiles'))
  keys.push('sensor_profiles');
 const records=keys.map(key=>d.local_records?.[key]).map(pair=>Array.isArray(pair)&&pair.length===2&&
  pair.every(isUint32)&&(pair[0]||!pair[1])?pair:null);
 const saved=records.filter(pair=>pair?.[0]).length;
 row(panel,t('records'),records.every(Boolean)?saved+' '+t('stored')+' · '+(keys.length-saved)+' '+t('empty'):t('unreadable'));
 row(panel,t('phase'),localProgress(d.profile_phase,records[0],true));
 row(panel,t('meters'),localProgress(d.usage_meters,records[1],false));
 renderPumpRecords(panel,d);
 const blocker=scheduleResumeBlockerLabel(d);
 if(blocker)row(panel,t('resumeWait'),blocker);
 const timer=statusCutoffDiagnostics(d);
 if(timer){
  row(panel,t('cutoff'),number(timer.deadline_count));
  if(timer.deadline_count)row(panel,t('timerLag'),number(timer.last_lag_us)+' µs / '+number(timer.max_lag_us)+' µs');
  for(const [id,port] of Object.entries(timer.outputs||{}))
   row(panel,id+' · '+t('portLag'),number(port.deadline_count)+' / '+number(port.last_lag_us)+' µs');
 }else if(Object.hasOwn(d,'timed_digital_cutoff')){
  row(panel,t('cutoff'),t('invalidTimer'));
 }
 renderOtaFailure(panel,d,language,number);
 const note=document.createElement('p');
 note.className='sub';
 note.textContent=t('note');
 panel.append(note);
 el('bootUnavailable').hidden=true;
 el('bootEvidence')?.remove();
 el('system').prepend(panel);
}
