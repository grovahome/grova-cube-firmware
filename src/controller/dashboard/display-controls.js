// Shared caption IDs and display spellings are checked against panel_labels.h.
const panelCaptions={
 "Back": ["Back","Zurueck"],
 "Climate": ["Climate","Klima"],
 "Operation": ["Operation","Betrieb"],
 "Devices": ["Devices","Geraete"],
 "Settings": ["Settings","Optionen"],
 "Service": ["Service","Service"],
 "Language": ["Language","Sprache"],
 "IdleMode": ["Idle Mode","Ruhemodus"],
 "Brightness": ["Brightness","Helligkeit"],
 "Network": ["Network","Netzwerk"],
 "IdlePages": ["Idle Pages","Ruheseiten"],
 "Menu": ["Menu","Menue"],
 "Resume": ["Resume","Fortsetzen"],
 "PauseAll": ["Pause all","Alle Pause"],
 "Cancel": ["Cancel","Abbruch"],
 "Confirm": ["Confirm","Bestaetige"],
 "Warning": ["Warning","Warnung"]
};
function panelWord(key,lang){
 const pair=Object.hasOwn(panelCaptions,key)?panelCaptions[key]:null;
 return pair?.[lang==='de'?1:0]||pair?.[0]||(lang==='en'?'Unknown':'Unbekannt');
}
function renderPanelGuide(save=false){
 const lang=el('panelGuideLocale').value==='en'?'en':'de',english=lang==='en';
 if(save){try{localStorage.setItem('grova.panelGuideLocale',lang);}catch{}}
 if(save)syncUiLanguage();
 if(!el('panelGuide').open)return;
 const current=connected&&state?.oled_present?state.oled_language:null;
 const known=current==='de'||current==='en',body=el('panelGuideBody');
 const signature=lang+'-'+(known?current:'unknown');
 if(body.dataset.signature===signature)return;
 body.lang=lang;body.dataset.signature=signature;
 el('panelLocale').textContent=known?(english?'Display language · ':'Displaysprache · ')+(current==='de'?'Deutsch':'English'):
  (english?'Display language unavailable.':'Displaysprache unbekannt.');
 const path=locale=>['Menu','Settings','Language'].map(id=>panelWord(id,locale)).join(' → ');
 const route=known?path(current):path('en')+' / '+path('de');
 el('panelSteps').textContent=english?'On the Core, turn to select and press to open '+route+
  '. Press to save the language. Hold to return home. This guide only changes in this browser.':
  'Am Core durch Drehen auswählen und durch Drücken öffnen. '+route+
  '. Sprache mit einem Druck speichern. Gedrückt halten für die Startseite. Die Anleitung gilt nur für diesen Browser.';
 el('panelWordsTitle').textContent=english?'Display labels in English and German':'Menübegriffe auf Deutsch und Englisch';
 const other=english?'de':'en',words=el('panelWords');words.replaceChildren();
 for(const id of Object.keys(panelCaptions)){
  const row=document.createElement('li'),translation=document.createElement('span');
  translation.lang=other;translation.textContent=panelWord(id,other);
  row.append(panelWord(id,lang)+' · ',translation);words.append(row);
 }
}
function updateDisplayOffset(reset){
 const profile=el('displayController').selectedOptions[0],offset=el('displayOffset');
 offset.max=profile.dataset.max;
 if(reset)offset.value=profile.dataset.offset;
}
function saveDisplay(){
 send({cmd:'set_display_config',controller:el('displayController').value,rotation:Number(el('displayRotation').value),offset:Number(el('displayOffset').value)});
}
function renderOutputReadings(d){
 for(const output of d?.outputs||[]){
  const live=el('live_'+output.id);
  if(!live)continue;
  const voltage=output.voltage_setpoint;
  const value=output.kind==='switch'?systemText(output.percent>0?'on':'off'):
   Number.isFinite(voltage)?systemText('setpoint').replace('{v}',voltage.toLocaleString(
    eventLanguages[bootLanguage].locale,{minimumFractionDigits:2,maximumFractionDigits:2})):systemText('noValue');
  live.textContent=connected?systemText(output.assigned?'assigned':'free')+' · '+value:systemText('unknown');
 }
}
function buildControls(d){
 for(const o of d.outputs){
  const box=document.createElement('div'),title=document.createElement('label'),live=document.createElement('p');
  title.textContent=o.id;
  live.id='live_'+o.id;
  live.className='sub';
  box.append(title,live);
  function control(key,payload,energize){
   const b=button(box,systemText(key),()=>{
    const request={cmd:'test_output',output:o.id,...payload()};
    if(request.state||request.percent>0)request.boot_session_id=state.boot_session_id;
    return send(request);
   },energize);
   b.dataset.output=o.id;
   b.dataset.caption=key;
  }
  if(o.kind==='switch'){
   for(const on of [true,false])control(on?'on':'off',()=>({state:on}),on);
  }else{
   const input=numberField(box,'value_'+o.id,'',0,0,10,.1);
   input.addEventListener('input',gateOutputs);
   const label=document.createElement('span');
   label.dataset.caption='voltage';
   label.textContent=systemText('voltage');
   input.before(label);
   control('applyVoltage',()=>({percent:Number(input.value)*10}),true);
  }
  el('outputs').append(box);
 }

 el('displayController').value=(d.display.controller||'SSD1317').toLowerCase();updateDisplayOffset(false);
 el('displayRotation').value=d.display.rotation;el('displayOffset').value=d.display.offset;
 el('mqttHost').value=d.mqtt.host||'';el('mqttPort').value=d.mqtt.port||1883;el('mqttUser').value=d.mqtt.user||'';
 el('mqttTls').checked=d.mqtt.tls===true;mqttTlsChanged(false);
}
function renderNextAction(d){
 const t=operationText,out=el('nextAction');
 if(!d){
  out.textContent=operationPhase==='offline'?t('unreachable')+'.':t(operationPhase==='checking'?'checking':'connecting');
  return;
 }
 out.textContent=d.schedule_resume_pending?t('scheduleWait'):
  d.rest_mode.enabled||d.schedule_run_enabled===false?t('schedulesPaused'):
  !d.time_synced?t('clockWait'):nextActionText(d);
}
function validScheduleChange(next,days,pulse,variable){
 return [0,1,2].includes(days)&&Number.isInteger(next?.minute)&&next.minute>=0&&next.minute<1440&&
  Number.isInteger(next.percent)&&next.percent>=0&&next.percent<=100&&
  (!pulse||(!variable&&next.percent===100))&&(variable||next.percent===0||next.percent===100);
}
function nextActionText(d){
 const t=operationText;
 if(!Object.hasOwn(d,'next_action'))return t('noSchedule');
 const next=d.next_action;
 if(typeof next?.name!=='string'||!next.name.trim()||typeof next.tomorrow!=='boolean'||
    typeof next.pulse!=='boolean'||typeof next.variable!=='boolean')return t('invalidNext');
 const days=Object.hasOwn(next,'days_ahead')?next.days_ahead:Number(next.tomorrow);
 if(!validScheduleChange(next,days,next.pulse,next.variable)||next.tomorrow!==(days===1))return t('invalidNext');
 const demand=next.pulse?t('pulse'):next.percent===0?t('off'):next.variable?next.percent+' %':t('on');
 return t(['today','tomorrow','afterTomorrow'][days])+' '+timeText(next.minute)+' · '+next.name+' · '+demand;
}
// Use the same Core calendar, locks and consumed start times as the overview.
// A device name can occur more than once, so match its physical output.
function nextPlanAction(d,port,p){
 if(!d.time_synced||!d.epoch_s)return deviceText('clockWait');
 const changes=d.schedule_changes;
 if(!changes||typeof changes!=='object'||Array.isArray(changes))return operationText('invalidNext');
 if(!Object.hasOwn(changes,port))return operationText('noSchedule');
 const next=changes[port],days=next?.days_ahead,variable=['0_10v','pwm'].includes(p.connection);
 if(!validScheduleChange(next,days,p.timed,variable)||
    (p.timed&&(!Number.isInteger(next.runtime_ms)||next.runtime_ms<1||next.runtime_ms>p.max_runtime_ms))||
    (!p.timed&&next.runtime_ms!==undefined))return operationText('invalidNext');
 const day=deviceText(['today','tomorrow','afterTomorrow'][days]);
 const label=p.timed?deviceText('pulse')+' · '+deviceNumber(next.runtime_ms/1000)+' s':
  next.percent===0?deviceText('off'):variable?next.percent+' %':deviceText('on');
 return deviceText('next')+day+' '+timeText(next.minute)+' · '+label;
}
function overrideText(seconds){return deviceText('override',Math.ceil(seconds/60));}
