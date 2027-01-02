const settingsCheckLabels={application:'Anwendung',equipment:'Geräte',pause:'Pausenmodus',
 clock:'Uhrzeit',fan:'Lüfter',wifi:'WLAN',sensor_profiles:'I²C-Sensorprofile'};
const optionalSettingsCheckLabels={climate_inputs:'Klimaquellen',targets:'Angezeigte Sollwerte'};
const resetLabels={POWER_ON:'Einschalten',EXTERNAL:'Externer Reset',SOFTWARE:'Software-Neustart',
  PANIC:'Firmware-Absturz',INTERRUPT_WATCHDOG:'Interrupt-Watchdog',TASK_WATCHDOG:'Task-Watchdog',
  WATCHDOG:'Watchdog',DEEP_SLEEP:'Aufwachen aus Tiefschlaf',BROWNOUT:'Versorgungsspannung zu niedrig',
  SDIO:'SDIO-Reset'};
const eventLabels={SOURCE_CHANGED:'Quellenauswahl aktualisiert',NORMAL_CONFLICT:'Mehrere Regeln fordern gleichzeitig Leistung',NORMAL_CONFLICT_ENDED:'Regelkonflikt nicht mehr aktiv',OVERRIDE_ACTIVE:'Lokaler Handbetrieb übernommen',OVERRIDE_ENDED:'Lokaler Handbetrieb beendet',BOOT:'Core gestartet – RAM-Protokoll neu begonnen',CONFIGURATION_SAVED:'Geräte und Regeln gespeichert',PAUSED:'Betrieb pausiert',RELEASED:'Betrieb freigegeben',INPUT_LOST:'Messwert nicht verfügbar',INPUT_RECOVERED:'Messwert wieder verfügbar',BELOW_MINIMUM:'Minimum unterschritten',ABOVE_MAXIMUM:'Maximum überschritten',LIMIT_CLEARED:'Vorherige Grenzwertwarnung beendet',FALLBACK_REQUIRED:'Ersatzverhalten erforderlich; Betrieb gesperrt',FALLBACK_ACTIVE:'Ersatzverhalten aktiv',FALLBACK_ENDED:'Ersatzverhalten nicht mehr erforderlich'};
const eventEnglish={
 types:{NORMAL_CONFLICT:'Multiple rules demand output',NORMAL_CONFLICT_ENDED:'Rule conflict no longer active',OVERRIDE_ACTIVE:'Local manual override applied',OVERRIDE_ENDED:'Local manual override ended',BOOT:'Core started – new RAM log',
  CONFIGURATION_SAVED:'Devices and rules saved',PAUSED:'Operation paused',RELEASED:'Operation released',INPUT_LOST:'Reading unavailable',
  SOURCE_CHANGED:'Source selection changed',INPUT_RECOVERED:'Reading available again',BELOW_MINIMUM:'Below minimum',ABOVE_MAXIMUM:'Above maximum',
  LIMIT_CLEARED:'Limit warning cleared',FALLBACK_REQUIRED:'Fallback required, operation blocked',
  FALLBACK_ACTIVE:'Fallback active',FALLBACK_ENDED:'Fallback no longer required'},
 resets:{POWER_ON:'Power on',EXTERNAL:'External reset',SOFTWARE:'Software restart',PANIC:'Firmware crash',
  INTERRUPT_WATCHDOG:'Interrupt watchdog',TASK_WATCHDOG:'Task watchdog',WATCHDOG:'Watchdog',DEEP_SLEEP:'Wake from deep sleep',
  BROWNOUT:'Supply voltage too low',SDIO:'SDIO reset'},
 quality:{OK:'Valid reading',unknown_sample_time:'Unknown sample time',VALID:'Valid reading',MISSING:'Sensor unavailable',INVALID:'Invalid reading',STALE:'Reading too old'},
 signals:{'climate.temperature_c':'Temperature','climate.humidity_pct':'Relative humidity','climate.pressure_hpa':'Air pressure',
  'climate.co2_ppm':'CO₂','light.lux':'Illuminance','light.uv_index':'UV index','distance.mm':'Distance',[airVpdQuantity]:'Air VPD',
  'climate.dew_point_c':'Dew point','climate.wet_bulb_estimated_c':'Estimated wet-bulb temperature',
  'climate.temperature_difference_k':'Temperature difference','climate.humidity_difference_pp':'Relative humidity difference',
  'climate.co2_difference_ppm':'CO₂ difference','climate.drying_potential_g_kg':'Drying potential',
  'climate.drying_potential_estimated_g_kg':'Estimated drying potential','climate.dew_point_margin_k':'Dew-point margin',
  'climate.leaf_vpd_kpa':'Leaf VPD (measured leaf temperature)','climate.leaf_vpd_estimated_kpa':'Estimated leaf VPD',
  'climate.saturation_vapor_pressure_kpa':'Saturation vapour pressure','climate.vapor_pressure_kpa':'Vapour pressure',
  'climate.absolute_humidity_g_m3':'Absolute humidity'}
};
const eventLanguages={
 de:{locale:'de-DE',source:'Hauptquelle',selection:{primary:'Hauptquelle ausgewählt',fallback:'Ersatzquelle ausgewählt',below_quorum:'Zu wenige gültige Quellen',sample_skew:'Messzeiten liegen zu weit auseinander',disagreement:'Abweichung zu groß'},types:eventLabels,resets:resetLabels,signals:signalNames,
  quality:{...diagnosticLabels,VALID:diagnosticLabels.OK},
  priority:'Priorität',limit:'Grenze',on:'Ein',off:'Aus',unknown:'Unbekannt',percentagePoints:'Prozentpunkte',
  of:' von ',warnings:' Warnungen',entries:' Einträge',older:' ältere Einträge ersetzt',since:'nur seit diesem Neustart',
  emptyCategory:'Keine Ereignisse im ausgewählten Bereich.',emptyWarnings:'Keine Warnungen im Protokoll.',empty:'Noch keine Ereignisse.',
  unknownTime:'Uhrzeit unbekannt',sinceStart:'seit Start',warning:'Warnung',offline:'Board nicht erreichbar. Letzter empfangener Protokollstand.'},
 en:{locale:'en-GB',source:'Primary source',selection:{primary:'Primary source selected',fallback:'Reserve source selected',below_quorum:'Too few valid sources',sample_skew:'Sample times too far apart',disagreement:'Readings disagree'},...eventEnglish,priority:'Priority',limit:'Limit',on:'On',off:'Off',unknown:'Unknown',percentagePoints:'percentage points',
  of:' of ',warnings:' warnings',entries:' entries',older:' older entries replaced',since:'since this restart',
  emptyCategory:'No events in the selected category.',emptyWarnings:'No warnings in the log.',empty:'No events yet.',
  unknownTime:'Time unknown',sinceStart:'since start',warning:'Warning',offline:'Board offline. Showing the last received event log.'}
};
let eventLanguage='de';
const eventChartCaptions={
 title:['Ereignisse im Diagramm','Chart events'],
 markers:['Gepunktete Linien markieren protokollierte Ereignisse.','Dotted lines mark recorded events.'],
 empty:['Keine protokollierten Ereignisse im angezeigten Zeitraum.','No events recorded in this time range.'],
 replaced:['Ältere Einträge wurden möglicherweise bereits überschrieben.','Older events may have been overwritten.'],
 elapsed:['ab Diagrammbeginn','from chart start'],
 invalid:['Keine Messreihe mit gültigen Werten im Diagramm.','No series with valid readings on the chart.']
};
function eventChartText(key){return eventChartCaptions[key][eventLanguage==='en'?1:0];}
function setEventLanguage(language,save=false){
 eventLanguage=language==='en'?'en':'de';
 if(save)syncUiLanguage();
 translateOperation();
 const panel=el('eventHistory');
 panel.lang=eventLanguage;
 el('eventLanguage').value=eventLanguage;
 for(const label of document.querySelectorAll('#eventHistory [data-event-en],#historyLanguages [data-event-en]')){
  if(label.dataset.eventDe===undefined)label.dataset.eventDe=label.textContent;
  label.textContent=eventLanguage==='en'?label.dataset.eventEn:label.dataset.eventDe;
 }
 if(save){try{localStorage.setItem('grova.eventLanguage',eventLanguage);}catch{}}
 const overlay=el('trendEvents');
 overlay.lang=eventLanguage;
 overlay.querySelector('h3').textContent=eventChartText('title');
 if(state&&el('eventHistory').open)drawHistory();
 if(state){renderEvents(state);renderWarnings(state);}
 else if(!el('warningPanel').hidden)renderWarnings();
}
function eventMeasure(value,unit,language){
 const label=unit==='C'?'°C':unit==='pp'?language.percentagePoints:unit;
 return Number(value).toLocaleString(language.locale,{maximumFractionDigits:2})+(label?' '+label:'');
}
function sourceSelectionText(reading,language){
 const {selection_reason:reason,primary_quality:quality}=reading;
 const label=Object.hasOwn(language.selection,reason)?language.selection[reason]:reason;
 if(!quality)return label;
 return label+' · '+language.source+': '+(Object.hasOwn(language.quality,quality)?language.quality[quality]:quality);
}
function eventText(e,language=eventLanguages.de){
 const lookup=(table,id,fallback=id)=>Object.hasOwn(table,id)?table[id]:fallback;
 const parts=[lookup(language.types,e.type)];
 if(e.reset_reason)parts.push(lookup(language.resets,e.reset_reason,language.unknown+' ('+e.reset_reason+')'));
 if(e.selection_reason)parts.push(sourceSelectionText(e,language));
 if(e.input_state)parts.push(lookup(language.quality,e.input_state));
 if(e.name)parts.push(e.name);
 if(e.priority)parts.push(language.priority+' '+e.priority);
 if(e.source)parts.push(lookup(language.signals,e.signal),displaySignalSource(e.source,e.signal));
 if(e.value!==null&&e.value!==undefined)parts.push(eventMeasure(e.value,e.unit,language));
 if(e.limit!==undefined)parts.push(language.limit+': '+eventMeasure(e.limit,e.unit,language));
 if(e.percent!==undefined)parts.push(e.percent===0?language.off:e.percent===100?language.on:eventMeasure(e.percent,'%',language));
 if(e.revision!==undefined)parts.push('Revision '+e.revision);
 return parts.join(' · ');
}
function renderEvents(d){
 const alert=el('overviewAlert');
 const latest=connected&&d.event_log?.events?.find(event=>event.severity==='warning');
 alert.textContent=latest?'#'+latest.sequence+' · '+eventText(latest,eventLanguages[eventLanguage]):'';
 alert.lang=eventLanguage;
 updateWidgetVisibility();
 const list=el('eventList');
 if(currentView!=='history'||!el('eventHistory').open){
  if(list.hasChildNodes())list.replaceChildren();
  delete list.dataset.signature;
  return;
 }
 const log=d.event_log||{events:[],count:0,overwritten:0};
 const language=eventLanguages[eventLanguage];
 const warningsOnly=el('eventWarningsOnly').checked;
 const category=el('eventCategory').value,allCategories=category==='all';
 const events=allCategories&&!warningsOnly?log.events:log.events.filter(e=>
  (allCategories||e.category===category)&&(!warningsOnly||e.severity==='warning'));
 if(connected){
  const selected=!allCategories?events.length+language.of:warningsOnly?events.length+language.warnings+' · ':'';
  const meta=selected+
   log.count+language.entries+(log.overwritten?' · '+log.overwritten+language.older:'')+' · '+language.since;
  if(el('eventMeta').textContent!==meta)el('eventMeta').textContent=meta;
 }else el('eventMeta').textContent=language.offline;
 const signature=JSON.stringify([log,category,warningsOnly,d.schedule_timezone,eventLanguage]);
 if(list.dataset.signature===signature)return;
 list.dataset.signature=signature;
 list.replaceChildren();
 if(!events.length)list.textContent=!allCategories?language.emptyCategory:warningsOnly?language.emptyWarnings:language.empty;
 for(const e of events){
  const box=document.createElement('div'),date=document.createElement('p'),text=document.createElement('p');
  date.className='sub';
  date.textContent='#'+e.sequence+' · '+(e.epoch_s?new Date(e.epoch_s*1000).toLocaleString(language.locale,{
   timeZone:d.schedule_timezone||'Europe/Berlin'
  }):language.unknownTime+' · '+eventMeasure(e.uptime_ms/1000,'s',language)+' '+language.sinceStart);
  text.textContent=(e.severity==='warning'?language.warning+' · ':'')+eventText(e,language);
  box.append(date,text);list.append(box);
 }
}
function downloadEventLog(){if(!state?.event_log)return;const snapshot={cube_id:state.cube_id,firmware_version:state.firmware_version,downloaded_at:new Date().toISOString(),connection_live:connected,...state.event_log};const url=URL.createObjectURL(new Blob([JSON.stringify(snapshot,null,2)],{type:'application/json'})),a=document.createElement('a');a.href=url;a.download='grova-ereignisse.json';document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);}
