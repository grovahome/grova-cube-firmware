function mqttConnectTiming(mqtt){
 const last=mqtt?.last_connect_ms,max=mqtt?.max_connect_ms;
 if(!Number.isSafeInteger(last)||!Number.isSafeInteger(max)||last<0||max<last)return null;
 return {last_connect_ms:last,max_connect_ms:max};
}
const mqttTransportFailureKeys=['broker_lookup_failures','receive_budget_disconnects','transport_write_failures'];
const isUint32=value=>Number.isInteger(value)&&value>=0&&value<=0xffffffff;
const httpDiagnosticRoutes={
 history:['live','daily','weekly','monthly','summary','sensor_series','system'],
 preview:['automation_saved','automation_draft','profile_bindings','profile_import','climate_score','restore','sensor_redundancy','history_recipe','pid'],
 snapshot:['events','signals','equipment_configuration','virtual_sensor_configuration','dashboard_layout','memory_blocks','sensor_descriptors']
};
const statusWriteReasons=['no_socket','deadline','zero_write','socket_error'];
function httpInputDiagnostics(value){
 const fields=['slots','external_slots','active','max_active','complete','rejected','idle','timeouts','disconnected','errors','max_elapsed_ms','max_step_us'];
 if(!fields.every(key=>isUint32(value?.[key]))||value.slots>2||value.external_slots>value.slots||
    value.active>value.max_active||value.max_active>value.slots)return null;
 return Object.fromEntries(fields.map(key=>[key,value[key]]));
}
function statusWriteFailure(value){
 if(typeof value?.reason!=='string'||!statusWriteReasons.includes(value.reason)||
    !isUint32(value.requested_bytes)||!isUint32(value.accepted_bytes)||value.accepted_bytes>=value.requested_bytes)return null;
 const result={reason:value.reason,requested_bytes:value.requested_bytes,accepted_bytes:value.accepted_bytes};
 if(['header','body'].includes(value.phase))result.phase=value.phase;
 return result;
}
function httpRouteSendDiagnostics(status){
 const totals={};
 for(const [group,routes] of Object.entries(httpDiagnosticRoutes)){
  const timings=status[group+'_http_timing'];
  if(!timings||typeof timings!=='object'||Array.isArray(timings))continue;
  const observed=routes.filter(route=>Object.hasOwn(timings,route)).map(route=>timings[route]);
  if(observed.length&&observed.every(timing=>isUint32(timing?.send_failure_count)&&
      isUint32(timing.response_count)&&timing.send_failure_count<=timing.response_count)){
   totals[group]=observed.reduce((sum,timing)=>sum+timing.send_failure_count,0);
  }
 }
 return Object.keys(totals).length?totals:null;
}
function cutoffCounters(cutoff){
 const count=cutoff?.deadline_count,last=cutoff?.last_lag_us,max=cutoff?.max_lag_us;
 if(!isUint32(count)||count===0xffffffff||!isUint32(last)||!isUint32(max)||max<last||
    (!count&&max)||(count===1&&last!==max))return null;
 return {deadline_count:count,last_lag_us:last,max_lag_us:max};
}
function statusCutoffDiagnostics(d){
 const timer=timedCutoffDiagnostics(d.timed_digital_cutoff);
 if(!timer?.deadline_count)return timer;
 // Old snapshots can lack usage. Check every supplied digital start
 // count before displaying the corresponding expiration totals.
 let starts=0,complete=true;
 for(const id of ['OUT12_1','OUT5_1','OUT12_2']){
  const rows=Array.isArray(d.outputs)?d.outputs.filter(row=>row?.id===id):[];
  if(rows.length>1)return null;
  const row=rows[0];
  if(!row||!Object.hasOwn(row,'commanded_usage_since_boot')){complete=false;continue;}
  const usage=row.commanded_usage_since_boot;
  if(!validCommandUsage(usage)||timer.outputs?.[id]?.deadline_count>usage.starts)return null;
  starts+=usage.starts;
 }
 return complete&&timer.deadline_count>starts?null:timer;
}
function timedCutoffDiagnostics(cutoff){
 const total=cutoffCounters(cutoff);
 if(!total)return null;
 // Earlier builds report only the aggregate. A supplied breakdown
 // must explain the whole snapshot before it can be shown or exported.
 if(!Object.hasOwn(cutoff,'outputs'))return total;
 const ports=cutoff.outputs;
 if(!ports||typeof ports!=='object'||Array.isArray(ports))return null;
 let count=0,peak=0,latest=total.deadline_count===0;
 for(const [id,raw] of Object.entries(ports)){
  if(!['OUT12_1','OUT5_1','OUT12_2'].includes(id))return null;
  const port=cutoffCounters(raw);
  if(!port?.deadline_count)return null;
  count+=port.deadline_count;
  peak=Math.max(peak,port.max_lag_us);
  if(port.last_lag_us===total.last_lag_us)latest=true;
  (total.outputs??={})[id]=port;
 }
 if(count!==total.deadline_count||peak!==total.max_lag_us||!latest)return null;
 return total;
}
function mqttTransportDiagnostics(mqtt){
 const values={};
 if(isUint32(mqtt?.retry_remaining_ms)&&mqtt.retry_remaining_ms<=300000)values.retry_remaining_ms=mqtt.retry_remaining_ms;
 for(const key of ['broker_lookup_pending','tcp_connect_pending','broker_handshake_pending','tls_handshake_pending','tls_clock_ready']){
  if(typeof mqtt?.[key]==='boolean')values[key]=mqtt[key];
 }
 for(const phase of ['broker_lookup','tcp_connect','tls_handshake']){
  const lastKey='last_'+phase+'_ms',maxKey='max_'+phase+'_ms';
  const last=mqtt?.[lastKey],max=mqtt?.[maxKey];
  if(isUint32(last)&&isUint32(max)&&max>=last){
   values[lastKey]=last;
   values[maxKey]=max;
  }
 }
 for(const key of [...mqttTransportFailureKeys,'tcp_connect_failures','tls_failures','minimum_free_mqtt_connect_stack',
  'receive_frame_disconnects','session_count']){
  if(isUint32(mqtt?.[key]))values[key]=mqtt[key];
 }
 return Object.keys(values).length?values:null;
}
const mqttTelemetryFailureKeys=['build_failures','oversize_skips','publish_failures'];
function mqttTelemetryDiagnostics(mqtt,virtual=false){
 const values={};
 const timing=virtual?mqtt?.virtual_telemetry_timing:mqtt?.telemetry_timing;
 for(const [lastKey,maxKey] of [['last_build_us','max_build_us'],['last_send_us','max_send_us'],['last_bytes','max_bytes']]){
  const last=timing?.[lastKey],max=timing?.[maxKey];
  if(!isUint32(max)||(isUint32(last)&&last>max))continue;
  values[maxKey]=max;
  if(isUint32(last))values[lastKey]=last;
 }
 const failureSource=virtual?timing:mqtt;
 for(const field of mqttTelemetryFailureKeys){
  const key=virtual?field:'telemetry_'+field;
  if(isUint32(failureSource?.[key]))values[key]=failureSource[key];
 }
 const publishKey=virtual?'virtual_telemetry_published_count':'telemetry_published_count';
 if(isUint32(mqtt?.[publishKey]))values[publishKey]=mqtt[publishKey];
 const compact=mqtt?.telemetry_compact_published_count;
 if(!virtual&&isUint32(compact)&&compact<=values.telemetry_published_count){
  values.telemetry_compact_published_count=compact;
 }
 return Object.keys(values).length?values:null;
}
const muxStates=['unknown','absent','isolation_required','available'];
const scheduleResumeBlockerLabels={
 NO_AUTOMATION:['Keine aktive Automatisierung','No active automation'],
 WAIT_TIME:['Uhrzeit fehlt','Clock unavailable'],OUTPUT_TEST:['Ausgangstest aktiv','Output test active'],
 STORAGE:['Einstellungen oder Speicher prüfen','Check settings or storage'],
 OUTPUT_INIT:['Ausgangstreiber nicht bereit','Output drivers unavailable'],
 OTA:['Ausgänge nach Firmwareupdate gesperrt','Outputs locked after firmware update'],
 SETUP:['WLAN-Einrichtung aktiv','Wi-Fi setup active']};
function scheduleResumeBlockerLabel(d,lang=bootLanguage){
 const key=d.schedule_resume_blocker;
 return d.schedule_resume_pending===true&&typeof key==='string'&&Object.hasOwn(scheduleResumeBlockerLabels,key)
  ?scheduleResumeBlockerLabels[key][lang==='en'?1:0]:null;
}
function i2cRootDiagnostics(scan){
 const values={};
 if(typeof scan?.mux_state==='string'&&muxStates.includes(scan.mux_state))values.mux_state=scan.mux_state;
 for(const key of ['completed_count','scope_failure_count','transport_failure_count','inventory_age_ms']){
  const value=scan?.[key];
  if(Number.isInteger(value)&&value>=0&&value<=0xffffffff)values[key]=value;
 }
 if(scan?.inventory_age_ms===null&&values.completed_count===0)values.inventory_age_ms=null;
 return Object.keys(values).length?values:null;
}
function validCommandUsage(value){
 return Number.isSafeInteger(value?.on_ms)&&value.on_ms>=0&&isUint32(value.starts)&&
  (value.on_ms===0||value.starts>0);
}
function diagnosticCommandUsage(d){
 const usage={};
 function add(id,row){
  const value=row?.commanded_usage_since_boot;
  if(validCommandUsage(value))
   usage[id]={on_ms:value.on_ms,starts:value.starts};
 }
 for(const id of ['OUT12_1','OUT5_1','OUT12_2','0_10V_OUT_1','0_10V_OUT_2']){
  const rows=Array.isArray(d.outputs)?d.outputs.filter(row=>row?.id===id):[];
  if(rows.length===1)add(id,rows[0]);
 }
 add('FAN1',d.fan1);add('FAN2',d.fan2);
 return usage;
}
function downloadDiagnostics(){
 if(!connected||!state)return;
 const snapshot={format:'grova-diagnostics',version:1,paused:state.rest_mode?.enabled===true};
 const counter=value=>Number.isSafeInteger(value)&&value>=0;
 const counters=['uptime_s','free_heap','minimum_free_heap','largest_free_heap_block','minimum_free_loop_stack',
  'flash_bytes','psram_bytes','free_psram','minimum_free_psram','largest_free_psram_block',
  'missing_virtual_rule_references','unsupported_physical_rule_references'];
 for(const key of counters)if(counter(state[key]))snapshot[key]=state[key];
 if(isUint32(state.task_count)&&state.task_count>0)snapshot.task_count=state.task_count;
 const incoming=httpInputDiagnostics(state.http_input);
 if(incoming)snapshot.http_input=incoming;
 if(isUint32(state.status_http_send_failures))snapshot.status_http_send_failures=state.status_http_send_failures;
 const writeFailure=statusWriteFailure(state.last_status_write_failure);
 if(writeFailure)snapshot.last_status_write_failure=writeFailure;
 const routeSendFailures=httpRouteSendDiagnostics(state);
 if(routeSendFailures)snapshot.http_route_send_failures=routeSendFailures;
 const flags=['healthy','settings_ok','outputs_ready','equipment_settings_ok','oled_present','mux_present',
  'time_synced','wifi_connected','mqtt_connected','pause_save_failed'];
 for(const key of flags)if(typeof state[key]==='boolean')snapshot[key]=state[key];
 const identifiers={
  firmware_build_env:['grova_founder_s3'],hardware_profile:['grova_founder_s3'],
  reset_reason:[...Object.keys(resetLabels),'UNKNOWN'],
  warning:['OK','SETTINGS','OUTPUT_INIT','FAN_FAULT','RESUME_FAILED','PAUSE_SAVE_FAILED','OTA_BOOT'],
  time_source:['none','rtc','ntp','system','manual']
 };
 for(const [key,values] of Object.entries(identifiers))if(values.includes(state[key]))snapshot[key]=state[key];
 const buildFields={
  firmware_version:/^(?:founder-dev\.\d{8}\.\d{1,10}|v\d{1,5}\.\d{1,5}\.\d{1,5})$/,
  firmware_build_date:/^(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [ 0-3]\d \d{4}$/,
  firmware_build_time:/^\d{2}:\d{2}:\d{2}$/
 };
 for(const [key,pattern] of Object.entries(buildFields)){
  const value=state[key];
  if(typeof value==='string'&&value.length<=31&&value===value.trim()&&pattern.test(value))snapshot[key]=value;
 }
 const rssi=state.wifi_rssi_dbm;
 if(Number.isInteger(rssi)&&rssi>=-127&&rssi<0)snapshot.wifi_rssi_dbm=rssi;
 const fingerprint=imageDigest(state.firmware_elf_sha256);
 if(fingerprint)snapshot.firmware_elf_sha256=fingerprint;
 if(state.settings_checks){
  snapshot.settings_checks={};
  for(const key of Object.keys(settingsCheckLabels)){
   const value=state.settings_checks[key];
   if(typeof value==='boolean')snapshot.settings_checks[key]=value;
  }
 }
 const equipmentChecks=['storage','configuration','manual_events','scheduled_runs','pump_budget']
  .filter(key=>typeof state.equipment_storage_checks?.[key]==='boolean')
  .map(key=>[key,state.equipment_storage_checks[key]]);
 if(equipmentChecks.length)snapshot.equipment_storage_checks=Object.fromEntries(equipmentChecks);
 const optionalChecks=Object.keys(optionalSettingsCheckLabels)
  .filter(key=>typeof state.optional_settings_checks?.[key]==='boolean')
  .map(key=>[key,state.optional_settings_checks[key]]);
 if(optionalChecks.length)snapshot.optional_settings_checks=Object.fromEntries(optionalChecks);
 snapshot.sensors=sensorCounts(state);
 const scan=i2cRootDiagnostics(state.i2c_root_scan);
 if(scan)snapshot.i2c_root_scan=scan;
 snapshot.rule_inputs=ruleInputCounts(state);
 const virtualSettingsOk=state.virtual_sensors?.settings_ok;
 if(typeof virtualSettingsOk==='boolean')snapshot.virtual_sensor_settings_ok=virtualSettingsOk;
 const mqttSettingsOk=state.mqtt?.settings_ok;
 if(typeof mqttSettingsOk==='boolean')snapshot.mqtt_settings_ok=mqttSettingsOk;
 const mqttTiming=mqttConnectTiming(state.mqtt);
 if(mqttTiming)snapshot.mqtt_connect=mqttTiming;
 const mqttTelemetry=mqttTelemetryDiagnostics(state.mqtt);
 if(mqttTelemetry)snapshot.mqtt_telemetry=mqttTelemetry;
 const mqttVirtualTelemetry=mqttTelemetryDiagnostics(state.mqtt,true);
 if(mqttVirtualTelemetry)snapshot.mqtt_virtual_telemetry=mqttVirtualTelemetry;
 const mqttTransport=mqttTransportDiagnostics(state.mqtt);
 if(mqttTransport)snapshot.mqtt_transport=mqttTransport;
 if(pauseSaveReasonLabel(state))snapshot.pause_save_reason=state.pause_save_reason;
 if(scheduleResumeBlockerLabel(state))snapshot.schedule_resume_blocker=state.schedule_resume_blocker;
 const timedCutoff=statusCutoffDiagnostics(state);
 if(timedCutoff)snapshot.timed_digital_cutoff=timedCutoff;
 if(counter(state.loop_timing?.last_us)&&counter(state.loop_timing?.max_us)&&
    state.loop_timing.max_us>=state.loop_timing.last_us){
  snapshot.loop_timing={last_us:state.loop_timing.last_us,max_us:state.loop_timing.max_us};
  const peaks=loopStagePeaks(state.loop_timing).filter(([,us])=>counter(us));
  if(peaks.length)snapshot.loop_timing.max_stage_us=Object.fromEntries(peaks);
 }
 const usage=diagnosticCommandUsage(state);
 if(Object.keys(usage).length)snapshot.commanded_usage_since_boot=usage;
 if(!downloadJson(snapshot,'grova-diagnose.json',4096,0))showBootMessage('downloadLimit');
}
async function downloadConfiguration(){
 if(!connected||busy)return;
 try{
  const {response,data}=await apiRequest('/api/v1/configuration',{cache:'no-store'});
  if(!response.ok||data.format!=='grova-core-equipment')throw Error();
  downloadRestoreFile(data,'grova-geraete-regeln.json');
  uiNote('message','restoreDownloaded');
 }catch{uiNote('message','restoreUnavailable');}
}
