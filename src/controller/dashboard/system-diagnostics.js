let systemDiagnosticsDirty=true;
const systemCaptions={
 board:['Board-ID','Board ID'],
 unknown:['Unbekannt','Unknown'],
 readyLan:['Bereit im Heimnetz','Ready on home network'],
 notReady:['Nicht bereit','Not ready'],
 software:['Softwarestatus','Software status'],
 drivers:['Ausgangstreiber','Output drivers'],
 ready:['Bereit','Ready'],
 initFailed:['Initialisierung fehlgeschlagen','Initialization failed'],
 timeSource:['Zeitquelle','Time source'],
 backup:['Batterieumschaltung','Battery switchover'],
 configured:['Konfiguriert','Configured'],
 notConfigured:['Nicht konfiguriert','Not configured'],
 mux:['I²C-Multiplexer','I²C multiplexer'],
 detected:['Erkannt','Detected'],
 notDetected:['Nicht erkannt','Not detected'],
 scan:['I²C-Root-Scan','I²C root scan'],
 scanPending:['Erster Durchlauf ausstehend','First scan pending'],
 lastScan:['Letzter I²C-Root-Scan','Last I²C root scan'],
 scanErrors:['I²C-Scanfehler (Isolation / Übertragung)','I²C scan errors (isolation / transport)'],
 memory:['Speicher','Memory'],
 settingsFault:['Konfiguration nicht verfügbar','Configuration unavailable'],
 connected:['Verbunden','Connected'],
 disabled:['Deaktiviert','Disabled'],
 resolving:['Broker-Adresse wird ermittelt','Resolving broker address'],
 tcpConnect:['TCP-Verbindung wird aufgebaut','Connecting via TCP'],
 tlsClock:['Warte auf gültige Uhrzeit für TLS','Waiting for a valid clock for TLS'],
 tlsCheck:['TLS-Verbindung wird geprüft','Checking TLS connection'],
 brokerWait:['Warte auf Broker-Antwort','Waiting for broker response'],
 retry:['Getrennt · Neuer Versuch frühestens in ','Disconnected · Next attempt in at least '],
 disconnected:['Getrennt','Disconnected'],
 tlsInit:['TLS konnte nicht initialisiert werden','TLS initialization failed'],
 tlsTimeout:['Zeitlimit beim TLS-Aufbau','TLS connection timed out'],
 tlsFailed:['TLS-Aushandlung fehlgeschlagen','TLS handshake failed'],
 certTrust:['Zertifikatskette nicht vertrauenswürdig','Untrusted certificate chain'],
 certName:['Brokername passt nicht zum Zertifikat','Broker name does not match certificate'],
 certExpired:['Zertifikat abgelaufen','Certificate expired'],
 certFuture:['Zertifikat noch nicht gültig','Certificate not yet valid'],
 tlsError:['Letzter TLS-Fehler','Last TLS error'],
 mqttAttempt:['MQTT-Verbindungsversuch','MQTT connection attempt'],
 mqttReply:['MQTT-Broker-Antwort','MQTT broker response'],
 lastMax:[' (zuletzt / Maximum)',' (latest / maximum)'],
 dns:['MQTT-Adressauflösung (zuletzt / Maximum)','MQTT address lookup (latest / maximum)'],
 tcp:['MQTT-TCP-Aufbau (zuletzt / Maximum)','MQTT TCP connection (latest / maximum)'],
 tls:['MQTT-TLS-Aufbau (zuletzt / Maximum)','MQTT TLS handshake (latest / maximum)'],
 tcpErrors:['MQTT-TCP-Fehler','MQTT TCP failures'],
 mqttStack:['Kleinster freier Stack beim MQTT-Aufbau','Minimum free stack during MQTT connection'],
 transport:['MQTT-Transportfehler (Auflösung / Empfang / Versand)','MQTT transport failures (lookup / receive / send)'],
 mqttRejected:['Abgewiesene MQTT-Empfangspakete','Rejected incoming MQTT packets'],
 sessions:['Aufgebaute MQTT-Sitzungen seit Start','MQTT sessions since boot'],
 httpSlots:['HTTP-Empfang · belegt / gesamt','HTTP input · active / total'],
 including:[' · davon ',' · including '],
 psram:[' im PSRAM',' in PSRAM'],
 httpDone:['HTTP-Empfang · vollständig / abgelehnt','HTTP input · complete / rejected'],
 httpErrors:['HTTP-Empfang · Zeitlimit / Abbruch / Fehler','HTTP input · timeout / disconnect / error'],
 httpTiming:['HTTP-Empfang · längster Schritt / längste Empfangsdauer','HTTP input · longest step / longest receive time'],
 httpIncomplete:['Unvollständige HTTP-Statussendungen seit Start','Incomplete HTTP status responses since boot'],
 header:['HTTP-Kopf','HTTP header'],
 body:['Antwortinhalt','Response body'],
 httpLast:['Letzter unvollständiger HTTP-Statusversand','Last incomplete HTTP status response'],
 of:[' von ',' of '],
 socketBytes:[' Byte an den Socket übergeben',' bytes passed to the socket'],
 httpOthers:['Unvollständige HTTP-Sendungen seit Start (Verlauf / Vorschau / Export)','Incomplete HTTP responses since boot (history / preview / export)'],
 mqttStatus:['MQTT-Status','MQTT status'],
 mqttSignal:['MQTT-Signal','MQTT signal'],
 build:['aufbau (zuletzt / Maximum)',' build (latest / maximum)'],
 send:['versand (zuletzt / Maximum)',' send (latest / maximum)'],
 failures:['fehler (Aufbau / Größe / Versand)',' failures (build / size / send)'],
 compact:['Kompakte MQTT-Statussendungen','Compact MQTT status messages'],
 published:['Erfolgreiche MQTT-Sendungen (Status / virtuelle Signale)','Successful MQTT sends (status / virtual signals)'],
 physical:['Physische Sensoren','Physical sensors'],
 measuring:[' messbereit',' ready'],
 virtual:['Virtuelle Sensoren','Virtual sensors'],
 countConfigured:[' konfiguriert',' configured'],
 missingVirtual:['Fehlende virtuelle Regelquellen','Missing virtual rule inputs'],
 badPhysical:['Ungültige physische Regelquellen','Invalid physical rule inputs'],
 sources:['Regelquellen','Rule inputs'],
 valid:[' gültig · ',' valid · '],
 unavailable:[' nicht nutzbar · ',' unavailable · '],
 pending:[' ohne Prüfergebnis',' pending evaluation'],
 settings:['Konfiguration prüfen','Check configuration'],
 pauseReason:['Freigabe gesperrt','Release blocked'],
 equipment:['Gerätespeicher','Equipment storage'],
 optional:['Optionale Einstellungen prüfen','Check optional settings'],
 uptime:['Betriebszeit','Uptime'],
 loop:['Hauptschleife (zuletzt / Maximum)','Main loop (latest / maximum)'],
 peak:['Längster einzelner Schritt','Longest single step'],
 heapBlock:['Größter freier Heap-Block','Largest free heap block'],
 minHeap:['Niedrigster freier Heap seit Start','Minimum free heap since boot'],
 tasks:['FreeRTOS-Tasks','FreeRTOS tasks'],
 stack:['Kleinster freier Stack der Hauptschleife','Minimum free main loop stack'],
 minPsram:['Niedrigster freier PSRAM seit Start','Minimum free PSRAM since boot'],
 psramBlock:['Größter freier PSRAM-Block','Largest free PSRAM block'],
 signal:['WLAN-Signalstärke','Wi-Fi signal strength'],
 freeHeap:['Freier interner Heap','Free internal heap'],
 freePsram:['Freier PSRAM','Free PSRAM'],
 scanAge:['Vor {age}','{age} ago'],
 noValue:['Kein gültiger Messwert','No valid reading'],
 stage_wifi_ota:['WLAN und OTA','Wi-Fi and OTA'],
 stage_sensors:['Sensoren','Sensors'],
 stage_clock:['Uhrzeit','Clock'],
 stage_display_input:['Anzeige und Eingabe','Display and input'],
 stage_web:['Webserver','Web server'],
 stage_serial:['USB-Seriell','USB serial'],
 stage_mqtt:['MQTT','MQTT'],
 stage_control:['Regelung','Control'],
 mux_unknown:['Buszustand ungeklärt','Bus state unknown'],
 mux_absent:['Direktbus','Direct bus'],
 mux_isolation_required:['Isolation erforderlich','Isolation required'],
 mux_available:['Erkannt','Detected'],
 write_no_socket:['Kein Socket','No socket'],
 write_deadline:['Zeitlimit erreicht','Deadline reached'],
 write_zero_write:['Socket nahm keine Daten an','Socket did not accept data'],
 write_socket_error:['Socketfehler','Socket error'],
 summary:['Diagnose & Ausgangstests','Diagnostics and output tests'],
 download:['Diagnose herunterladen','Download diagnostics'],
 raw:['Sensor-Rohdaten','Raw sensor data'],
 repair:['Die gespeicherten Lüftereinstellungen konnten nicht geladen werden. Pausiere den Betrieb, um den betroffenen Lüfter auf Werkseinstellungen zurückzusetzen.','Could not load saved fan settings. Pause operation to reset the affected fan to factory defaults.'],
 confirmFan:['Lüfter {n} auf Werkseinstellungen zurücksetzen? Der Betrieb bleibt pausiert.','Reset fan {n} to factory defaults? Operation will remain paused.'],
 testTitle:['Freie Ausgänge testen','Test unassigned outputs'],
 testNote:['Nur ohne schutzbedürftige Last testen. Zugeordnete Anschlüsse sind gesperrt. 0–10 V sind Sollwerte, keine Spannungsmessung.',
  'Disconnect sensitive loads before testing. Assigned ports are locked. The 0–10 V values are setpoints. Actual voltage is not measured.'],
 on:['Ein','On'],off:['Aus','Off'],assigned:['Zugeordnet','Assigned'],free:['Frei','Unassigned'],
 setpoint:['{v} V Soll','{v} V setpoint'],voltage:['Sollspannung / V','Voltage setpoint / V'],
 applyVoltage:['Spannung setzen','Set voltage'],
 resetFan:['Lüfter {n} zurücksetzen','Reset fan {n}']
};
function systemText(key,lang=bootLanguage){
 return localizedCaption(systemCaptions,key,lang);
}
function renderSystemLanguage(){
 const tests=el('outputTests');
 tests.lang=bootLanguage;
 tests.querySelector('summary').textContent=systemText('testTitle');
 tests.querySelector('.notice').textContent=systemText('testNote');
 for(const node of tests.querySelectorAll('[data-caption]'))node.textContent=systemText(node.dataset.caption);
 renderOutputReadings(state);
 for(const [id,key] of [['diagnosticsTitle','summary'],['downloadDiagnostics','download'],['rawSensorsTitle','raw'],['fanRepairNote','repair']]){
  el(id).lang=bootLanguage;
  el(id).textContent=systemText(key);
 }
 for(const fan of [1,2]){
  const button=el('repairFanPolicy'+fan);
  button.lang=bootLanguage;
  button.textContent=systemText('resetFan').replace('{n}',fan);
 }
 systemDiagnosticsDirty=true;
 renderSystemDiagnostics();
}
function renderSystemDiagnostics(){
 if(!state||!systemDiagnosticsDirty||currentView!=='settings'||el('system').closest('details:not([open])'))return;
 const d=state,t=systemText,locale=eventLanguages[bootLanguage].locale;
 const n=v=>isUint32(v)?v.toLocaleString(locale):'—';
 const metric=(v,unit)=>v==null?t('noValue'):Number(v).toLocaleString(locale,{maximumFractionDigits:2})+' '+unit;
 el('system').lang=bootLanguage;
 el('system').replaceChildren();
 row(el('system'),t('board'),d.cube_id);
 row(el('system'),'Firmware',d.firmware_version||t('unknown'));
 row(el('system'),'Build',(d.firmware_build_date||'')+' '+(d.firmware_build_time||''));
 row(el('system'),'OTA',d.ota_ready?t('readyLan'):t('notReady'));
 row(el('system'),t('software'),d.warning);
 row(el('system'),t('drivers'),d.outputs_ready?t('ready'):t('initFailed'));
 row(el('system'),t('timeSource'),d.time_source);
 row(el('system'),t('backup'),d.rtc.backup_configured?t('configured'):t('notConfigured'));
 const scan=i2cRootDiagnostics(d.i2c_root_scan);
 row(el('system'),t('mux'),scan?.mux_state?t('mux_'+scan.mux_state):d.mux_present?t('detected'):t('notDetected'));
 if(scan?.completed_count===0)row(el('system'),t('scan'),t('scanPending'));
 else if(Number.isFinite(scan?.inventory_age_ms))row(el('system'),t('lastScan'),
  t('scanAge').replace('{age}',metric(scan.inventory_age_ms/1000,'s')));
 if(scan?.scope_failure_count>0||scan?.transport_failure_count>0){
  row(el('system'),t('scanErrors'),
   (n(scan.scope_failure_count))+' / '+(n(scan.transport_failure_count)));
 }
 row(el('system'),t('memory'),Math.round(d.flash_bytes/1048576)+' MB Flash / '+Math.round(d.psram_bytes/1048576)+' MB PSRAM');
 const mqttTransport=mqttTransportDiagnostics(d.mqtt);
 const mqttStatus=d.mqtt?.settings_ok===false?t('settingsFault'):
  d.mqtt_connected?t('connected'):d.mqtt?.configured===false?t('disabled'):
  mqttTransport?.broker_lookup_pending?t('resolving'):
  mqttTransport?.tcp_connect_pending?t('tcpConnect'):
  d.mqtt?.tls&&d.mqtt.tls_clock_ready===false?t('tlsClock'):
  d.mqtt?.tls_handshake_pending?t('tlsCheck'):
  mqttTransport?.broker_handshake_pending?t('brokerWait'):
  mqttTransport?.retry_remaining_ms>0?t('retry')+n(Math.ceil(mqttTransport.retry_remaining_ms/1000))+' s':t('disconnected');
 row(el('system'),'MQTT',mqttStatus);
 const tlsErrors={SETUP:t('tlsInit'),TIMEOUT:t('tlsTimeout'),
  HANDSHAKE:t('tlsFailed'),CERTIFICATE_TRUST:t('certTrust'),
  HOSTNAME_MISMATCH:t('certName'),CERTIFICATE_EXPIRED:t('certExpired'),
  CERTIFICATE_NOT_YET_VALID:t('certFuture')};
 if(d.mqtt?.tls&&Object.hasOwn(tlsErrors,d.mqtt.tls_last_error))row(el('system'),t('tlsError'),tlsErrors[d.mqtt.tls_last_error]);
 const mqttTiming=mqttConnectTiming(d.mqtt);
 if(mqttTiming){
  const label=mqttTransport?.max_tcp_connect_ms===undefined?t('mqttAttempt'):t('mqttReply');
  row(el('system'),label+t('lastMax'),
   metric(mqttTiming.last_connect_ms,'ms')+' / '+metric(mqttTiming.max_connect_ms,'ms'));
 }
 if(mqttTransport?.max_broker_lookup_ms!==undefined){
  row(el('system'),t('dns'),
   metric(mqttTransport.last_broker_lookup_ms,'ms')+' / '+metric(mqttTransport.max_broker_lookup_ms,'ms'));
 }
 if(mqttTransport?.max_tcp_connect_ms!==undefined){
  row(el('system'),t('tcp'),
   metric(mqttTransport.last_tcp_connect_ms,'ms')+' / '+metric(mqttTransport.max_tcp_connect_ms,'ms'));
 }
 if(mqttTransport?.max_tls_handshake_ms!==undefined){
  row(el('system'),t('tls'),
   metric(mqttTransport.last_tls_handshake_ms,'ms')+' / '+metric(mqttTransport.max_tls_handshake_ms,'ms'));
 }
 if(mqttTransport?.tcp_connect_failures>0)row(el('system'),t('tcpErrors'),n(mqttTransport.tcp_connect_failures));
 if(mqttTransport?.minimum_free_mqtt_connect_stack!==undefined){
  row(el('system'),t('mqttStack'),metric(mqttTransport.minimum_free_mqtt_connect_stack,'B'));
 }
 const transportFailures=mqttTransportFailureKeys.map(key=>mqttTransport?.[key]);
 if(transportFailures.some(value=>value>0)){
  row(el('system'),t('transport'),
   transportFailures.map(n).join(' / '));
 }
 if(mqttTransport?.receive_frame_disconnects>0){
  row(el('system'),t('mqttRejected'),n(mqttTransport.receive_frame_disconnects));
 }
 if(mqttTransport?.session_count>0)row(el('system'),t('sessions'),n(mqttTransport.session_count));
 const incoming=httpInputDiagnostics(d.http_input);
 if(incoming){
  row(el('system'),t('httpSlots'),n(incoming.active)+' / '+n(incoming.slots)+t('including')+n(incoming.external_slots)+t('psram'));
  row(el('system'),t('httpDone'),n(incoming.complete)+' / '+n(incoming.rejected));
  row(el('system'),t('httpErrors'),n(incoming.timeouts)+' / '+n(incoming.disconnected)+' / '+n(incoming.errors));
  row(el('system'),t('httpTiming'),n(incoming.max_step_us)+' µs / '+n(incoming.max_elapsed_ms)+' ms');
 }
 if(isUint32(d.status_http_send_failures)){
  row(el('system'),t('httpIncomplete'),n(d.status_http_send_failures));
 }
 const writeFailure=statusWriteFailure(d.last_status_write_failure);
 if(writeFailure){
  const phase={header:t('header'),body:t('body')}[writeFailure.phase];
  row(el('system'),t('httpLast'),
   t('write_'+writeFailure.reason)+(phase?' · '+phase:'')+' · '+n(writeFailure.accepted_bytes)+
   t('of')+n(writeFailure.requested_bytes)+t('socketBytes'));
 }
 const routeSendFailures=httpRouteSendDiagnostics(d);
 if(routeSendFailures){
  row(el('system'),t('httpOthers'),
   ['history','preview','snapshot'].map(group=>n(routeSendFailures[group])).join(' / '));
 }
 const telemetry=mqttTelemetryDiagnostics(d.mqtt),virtualTelemetry=mqttTelemetryDiagnostics(d.mqtt,true);
 const milliseconds=us=>us===undefined?'—':metric(us/1000,'ms');
 for(const [label,metrics,failurePrefix] of [[t('mqttStatus'),telemetry,'telemetry_'],[t('mqttSignal'),virtualTelemetry,'']]){
  if(!metrics)continue;
  if(metrics.max_build_us!==undefined)row(el('system'),label+t('build'),
   milliseconds(metrics.last_build_us)+' / '+milliseconds(metrics.max_build_us));
  if(metrics.max_send_us!==undefined)row(el('system'),label+t('send'),
   milliseconds(metrics.last_send_us)+' / '+milliseconds(metrics.max_send_us));
  const failures=mqttTelemetryFailureKeys.map(key=>metrics[failurePrefix+key]);
  if(failures.some(value=>value>0))row(el('system'),label+t('failures'),
   failures.map(n).join(' / '));
 }
 if(telemetry?.telemetry_compact_published_count>0){
  row(el('system'),t('compact'),n(telemetry.telemetry_compact_published_count));
 }
 const published=[telemetry?.telemetry_published_count,virtualTelemetry?.virtual_telemetry_published_count];
 if(published.some(value=>value>0)||(d.mqtt?.configured===true&&published.some(value=>value!==undefined))){
  row(el('system'),t('published'),
   published.map(n).join(' / '));
 }
 if(connected)renderBootEvidence(d);
 const counts=sensorCounts(d);
 row(el('system'),t('physical'),counts.physical_ready+' / '+counts.physical_detected+t('measuring'));
 const virtualSensorSettings=d.virtual_sensors;
 if(virtualSensorSettings?.settings_ok===false){
  row(el('system'),t('virtual'),t('settingsFault'));
 }else if(counts.virtual_configured!==null){
  row(el('system'),t('virtual'),counts.virtual_configured+t('countConfigured'));
 }
 if(d.missing_virtual_rule_references>0){
  row(el('system'),t('missingVirtual'),n(d.missing_virtual_rule_references));
 }
 if(d.unsupported_physical_rule_references>0){
  row(el('system'),t('badPhysical'),n(d.unsupported_physical_rule_references));
 }
 const ruleInputs=ruleInputCounts(d);
 if(ruleInputs.valid+ruleInputs.unavailable+ruleInputs.pending){
  row(el('system'),t('sources'),ruleInputs.valid+t('valid')+ruleInputs.unavailable+
   t('unavailable')+ruleInputs.pending+t('pending'));
 }
 const pauseReason=pauseSaveReasonLabel(d,bootLanguage);
 if(pauseReason)row(el('system'),t('pauseReason'),pauseReason);
 const failedSettings=failedSettingsLabels(d,bootLanguage);
 if(d.virtual_sensors?.settings_ok===false)failedSettings.push(t('virtual'));
 if(failedSettings.length)row(el('system'),t('settings'),failedSettings.join(', '));
 for(const hint of equipmentStorageHints(d,bootLanguage))row(el('system'),t('equipment'),hint);
 const optionalFailures=failedOptionalSettingsLabels(d,bootLanguage);
 if(optionalFailures.length)row(el('system'),t('optional'),optionalFailures.join(', '));
 if(Number.isFinite(d.uptime_s)){
  const days=Math.floor(d.uptime_s/86400),hours=Math.floor(d.uptime_s/3600)%24;
  const minutes=Math.floor(d.uptime_s/60)%60;
  const duration=days?n(days)+' d '+hours+' h':hours?hours+' h '+minutes+' min'
   :minutes?minutes+' min':d.uptime_s+' s';
  row(el('system'),t('uptime'),duration);
 }
 if(Number.isFinite(d.loop_timing?.last_us)&&Number.isFinite(d.loop_timing?.max_us)){
  row(el('system'),t('loop'),
   metric(d.loop_timing.last_us/1000,'ms')+' / '+metric(d.loop_timing.max_us/1000,'ms'));
  const [peak]=loopStagePeaks(d.loop_timing).sort((a,b)=>b[1]-a[1]);
  if(peak)row(el('system'),t('peak'),t('stage_'+peak[0])+' · '+metric(peak[1]/1000,'ms'));
 }
 if(Number.isFinite(d.largest_free_heap_block)){
  row(el('system'),t('heapBlock'),metric(d.largest_free_heap_block/1024,'KiB'));
 }
 renderFreeMemory(el('system'),d,bootLanguage);
 if(Number.isFinite(d.minimum_free_heap)){
  row(el('system'),t('minHeap'),metric(d.minimum_free_heap/1024,'KiB'));
 }
 if(isUint32(d.task_count)&&d.task_count>0)row(el('system'),t('tasks'),n(d.task_count));
 if(Number.isFinite(d.minimum_free_loop_stack)){
  row(el('system'),t('stack'),metric(d.minimum_free_loop_stack,'B'));
 }
 for(const [key,label] of [['minimum_free_psram',t('minPsram')],
  ['largest_free_psram_block',t('psramBlock')]]){
  if(Number.isFinite(d[key]))row(el('system'),label,metric(d[key]/1024,'KiB'));
 }
 if(Number.isFinite(d.wifi_rssi_dbm))row(el('system'),t('signal'),metric(d.wifi_rssi_dbm,'dBm'));
 el('devices').textContent=JSON.stringify(d.devices,null,2);
 systemDiagnosticsDirty=false;
}
el('view-settings').addEventListener('toggle',event=>{
 if(event.target.open&&event.target.contains(el('system')))renderSystemDiagnostics();
},true);
function pollStatus(){if(!document.hidden)refresh();}
document.addEventListener('visibilitychange',()=>{
 if(document.hidden)return;
 ++statusVisibilityEpoch;
 interruptRedundancy();connected=false;invalidateWarnings();
 clearBootEvidence();
 clearPeriodHistory('loading');
 trendAggregateAt=-Infinity;
 renderOperationStatus('checking');
 gateControls();
 pollStatus();
});
