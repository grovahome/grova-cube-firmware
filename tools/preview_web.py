"""Build a self-contained offline dashboard preview from synthetic status data."""
import argparse
import json
from pathlib import Path

from embed_dashboard import read_dashboard
from founder_sensor_contract import SENSOR_BOUNDS
from sensor_inventory import MODELS


MOCK = r'''<script>
const previewSnapshots=JSON.parse(document.getElementById('previewData').textContent);
let previewState=structuredClone(previewSnapshots.blank);
const previewRange=document.getElementById('previewMm');
const previewReply=(data,status=200)=>new Response(JSON.stringify(data),{status,headers:{'Content-Type':'application/json'}});
const previewStart=performance.now(),pressureToggle=document.getElementById('previewPressure');
pressureToggle.checked=location.hash==='#systemwarnung';
const previewDay=location.hash==='#verlauf';
function previewLog(){
 const rows=Array.from({length:288},(_,i)=>[300*i,22+Math.round(11*Math.sin(i/9)),18+Math.round(8*Math.sin(i/7)),
  455+Math.round(32*Math.cos(i/11)),190000+Math.round(2800*Math.cos(i/3)),6291456+Math.round(55000*Math.cos(i/12))]);
 for(let i=216;i<=218;i++)rows[i][1]=96;
 const incident={flags:4,peak_us:32000,sample:rows[216],before:rows.slice(209,216)};
 return {version:1,cube_id:previewState.cube_id,boot_session_id:previewState.boot_session_id,rows,revision:289,incident};
}
// The dashboard's own status polls collect the trend. Extra reads within one
// three-second window see the same sample, even after a sensor adjustment.
function previewStatus(){
 const previewPressure=pressureToggle.checked;
 const period=3000,ms=period+100+Math.floor(performance.now()-previewStart);
 const sample=Math.floor(ms/period),a=Math.sin((sample-1)*1.3),b=Math.sin((sample-1)*.8);
 return {...previewState,uptime_s:Math.floor(ms/1000)+(previewDay?86100:0),
  ...(location.hash==='#selbsttest'?{firmware_ota:{running_slot:'ota_1',state:'valid',acceptance:'accepted'},
    update_self_test:{image:true,settings:true,pause:true,drivers:true,idle:true,confirmed:true}}:{}),
  free_heap:(previewPressure?45000:195000)+Math.round(a*3200),
  minimum_free_heap:previewPressure?38000:164000,largest_free_heap_block:previewPressure?24576:122880,
  flash_bytes:16777216,psram_bytes:8388608,free_psram:6291456+Math.round(b*98304),
  minimum_free_psram:5242880,largest_free_psram_block:4718592,
  loop_timing:{...previewState.loop_timing,last_us:6500+Math.round(b*2500),max_us:28500},
  system_monitor:{
   ...(previewDay?{log_revision:289,log_up:86100,log_warnings:0,incident_up:64800}:{}),
   sample_id:sample>>>0,sample_ms:period,sample_age_ms:ms%period,
   cpu_pct:[(previewPressure?97:17)+Math.round(a*(previewPressure?2:9)),29+Math.round(b*14)],
   chip_c:((previewPressure?770:472)+Math.round(b*12))/10,
   heap_bytes:315392,app_bytes:1868208,slot_bytes:6553600,loop_peak_us:18250+Math.round(a*4200)
  }};
}
window.fetch=async(url,opts={})=>{
 const path=String(url).split('?')[0];
 if(!opts.method||opts.method==='GET'){
  if(path==='/api/v1/status')return previewReply(previewStatus());
  if(path==='/api/v1/history/system'&&previewDay)return previewReply(previewLog());
  if(path==='/api/v1/configuration'){
   const {equipment,fan_ports,hardware_profile,equipment_revision:revision}=previewState;
   return previewReply({format:'grova-core-equipment',hardware_profile,version:1,configuration:{schema:10,revision,equipment,fan_ports}});
  }
  if(path==='/api/v1/virtual-sensors/configuration')return previewReply({format:'grova-virtual-climate',
   version:1,controller:previewState.cube_id.slice(11),next_id:1,items:[]});
  if(path==='/api/v1/dashboard/layout')return previewReply({version:1,revision:0,layout:null});
  if(path==='/api/v1/history')return previewReply({volatile:true,samples:[],series:[],capacity:120,interval_s:30,max_series:64,omitted:0});
  if(path==='/api/v1/sensors/descriptors'){
   const {cube_id,boot_session_id}=previewState;
   return previewReply({version:1,cube_id,boot_session_id,items:[],max_sample_age_ms:10000,
    display_offsets:{revision:0,items:[],settings_ok:true},
    i2c_drivers:previewSnapshots.drivers,sensor_profiles:previewProfiles});
  }
 }
 if(path==='/api/v1/configuration/restore/preview'&&opts.method==='POST'){
  const {backup,expected_revision}=JSON.parse(opts.body);
  return previewReply({valid:expected_revision===previewState.equipment_revision&&!equipmentBackupIssue(backup),
   scope:'equipment',expected_revision,boot_session_id:previewState.boot_session_id});
 }
 if(path!=='/api/v1/control'||opts.method!=='POST')return previewReply({ok:false},404);
 const p=JSON.parse(opts.body);
 let ok=true,message='Vorschau aktualisiert';
 if(p.cmd==='sensor_profile')ok=previewProfileAction(p);
 else if(p.cmd==='restore_equipment'){
  ok=previewState.rest_mode.enabled&&p.expected_revision===previewState.equipment_revision&&
   p.expected_dependency_revision===previewState.virtual_sensors.revision&&p.boot_session_id===previewState.boot_session_id&&
   !equipmentBackupIssue(p.backup);
  if(ok){
   const {equipment,fan_ports}=p.backup.configuration;
   previewState.equipment=equipment.map(e=>({...e,applied_percent:0,requested_percent:0,remaining_ms:0,reason:'REST'}));
   previewState.fan_ports=fan_ports;previewState.equipment_revision++;
   for(const o of previewState.outputs)o.assigned=equipment.some(e=>e.output===o.id||e.power_output===o.id);
  }
 }
 else if(p.cmd==='configure_equipment'){
  if(p.expected_revision!==previewState.equipment_revision){ok=false;message='Belegung veraltet';}
  else{
   previewState.equipment=p.equipment.map(e=>({...e,max_runtime_ms:e.max_runtime_ms||0,
    startup_remaining_ms:0,remaining_ms:0,applied_percent:0,requested_percent:0,reason:'REST'}));
   previewState.fan_ports=p.fan_ports;
   previewState.equipment_revision++;
   if(p.start_plans)previewState.rest_mode.enabled=false;
   for(const o of previewState.outputs)o.assigned=p.equipment.some(e=>e.output===o.id||e.power_output===o.id);
  }
 }else if(p.cmd==='set_rest_mode')previewState.rest_mode.enabled=p.enabled;
 else if(p.cmd==='stop_all')previewState.rest_mode.enabled=true;
 else{ok=false;message='Diese Vorschau führt keine Gerätebefehle aus.';}
 return previewReply({ok,message});
};
// The offline demo owns an in-memory rack of example modules. Trial readings
// stay outside the device list until the matching profile is confirmed.
const previewRack=[
 {channel:4,address:35,protocol:'bh1750',value:640},
 {channel:5,address:72,protocol:'tmp102',value:23.5},
 {channel:2,address:24,protocol:'mcp9808',value:21.25},
 {channel:7,address:79,protocol:'register',value:22.5}
];
const previewProfiles={capacity:4,ready:true,revision:0,items:[],job:{id:0,state:'idle'}};
let previewTrial;
function previewProfileAction({action,id,profile,channel,source,boot_session_id,expected_revision}){
 const data=previewProfiles;
 if(boot_session_id!==previewState.boot_session_id||!previewState.rest_mode.enabled||
    expected_revision!==data.revision)return false;
 const free=chip=>!data.items.some(e=>e.channel===chip.channel&&e.profile.address===chip.address);
 if(action==='scan'){
  data.job={id,state:'done',found:previewRack.filter(free).map(({channel,address})=>({channel,address}))};
  return true;
 }
 if(action==='test'){
  const chip=previewRack.find(c=>c.channel===channel&&c.address===profile.address&&c.protocol===profile.protocol&&free(c));
  const match=chip&&(chip.protocol!=='register'||(profile.register===0&&profile.bytes===2&&profile.endian==='be'));
  const value=match&&chip.protocol==='register'?((0x1680>>profile.shift)*profile.scale+profile.offset):chip?.value;
  data.job=match&&Number.isFinite(value)?{id,state:'done',value}:{id,state:'error'};
  previewTrial={channel,profile,at:Date.now()};
  return true;
 }
 if(action==='save'){
  if(data.job.id!==id||data.job.state!=='done'||!Number.isFinite(data.job.value)||
    data.items.length>=data.capacity||previewTrial?.channel!==channel||Date.now()-previewTrial.at>120000||
    JSON.stringify(previewTrial.profile)!==JSON.stringify(profile))return false;
  const {address,model:type,signal}=profile;
  source=type+'@ch'+channel+'/'+sensorAddress(address);
  const entry={...previewState.signals.find(s=>s.id===signal),source,valid:true,quality:'OK',age_ms:0,value:data.job.value};
  previewState.devices.push({source,type,address,channel,valid:true,ready:true,age_ms:0,signals:[entry]});
  data.items.push({source,channel,profile});
 }else if(action==='remove'){
  if(!data.items.some(e=>e.source===source))return false;
  data.items=data.items.filter(e=>e.source!==source);
  previewState.devices=previewState.devices.filter(e=>e.source!==source);
 }else return false;
 data.revision++;data.job={id:0,state:'idle'};
 return true;
}
function previewPreset(value){
 Object.assign(previewProfiles,{items:[],job:{id:0,state:'idle'},revision:previewProfiles.revision+1});
 if(wizard)closeWizard();
 previewState=structuredClone(previewSnapshots[value]||previewSnapshots.blank);
 equipmentDirty=false;equipmentRevision=-1;pendingEquipment=null;
 if(previewRange)previewSensors(value);
 refresh();
}
function previewSensors(value){
 const replacing=value==='replacement',starter=value==='starter',climate=value==='mixed'||starter||replacing;
 const distance=value==='distance'||climate;
 document.getElementById('previewBlocked').checked=false;
 document.getElementById('previewClimate').hidden=!climate;
 document.getElementById('previewLight').hidden=!starter;
 document.getElementById('previewReplace').hidden=!replacing;
 document.getElementById('previewDistanceControls').hidden=!distance;
 document.getElementById('previewValue').textContent='–';
 if(distance)previewDistance();
 if(climate){
  const source=previewSensor('SHT4x',3,{'climate.temperature_c':23.5,'climate.humidity_pct':60});
  Object.assign(previewState.environment,{temperature_source:source,humidity_source:source});
  if(replacing){
   const spare=structuredClone(previewState.devices[1]);
   spare.channel=0;
   spare.source=source.replace('@ch3/','@ch0/');
   for(const signal of spare.signals){
    signal.source=spare.source;
    if(signal.id==='climate.temperature_c')signal.value=22.1;
   }
   previewState.devices.push(spare);
   Object.assign(previewState.fan_ports[0],{enabled:true,name:'Abluft',mode:'automatic',
    automation:{fallback_percent:20,rules:[{source,signal:'climate.temperature_c',target:24,
     band:4,hysteresis:.5,delay_s:5,direction:'lower'}]}});
  }
 }
 if(starter)previewSensor('VEML7700',1,{'light.lux':640});
}
function previewSensor(type,channel,values){
 const {address}=previewSnapshots.drivers.find(driver=>driver.model===type);
 const source=type+'@ch'+channel+'/0x'+address.toString(16).toUpperCase().padStart(2,'0');
 const signals=Object.entries(values).map(([id,value])=>{
  previewState.environment[id.split('.')[1]]=value;
  return previewSignal(id,source,value);
 });
 previewState.devices.push({source,channel,address,type,ready:true,valid:true,age_ms:0,signals});
 return source;
}
function previewSignal(id,source,value){
 return Object.assign(previewState.signals.find(s=>s.id===id),{source,age_ms:0,value,valid:true,quality:'OK'});
}
function previewDistance(){
 const valid=!document.getElementById('previewBlocked').checked;
 const value=valid?previewRange.valueAsNumber:null,source='VL53L0X@ch6/0x29';
 const signal=previewSignal('distance.mm',source,value);
 if(!valid)Object.assign(signal,{valid:false,quality:'INVALID'});
 previewState.devices[0]={source,channel:6,address:41,type:'VL53L0X',ready:true,valid,age_ms:0,
  reading_issue:valid?undefined:'invalid_range',signals:[signal]};
 previewState.environment.distance_mm=value;
 previewRange.disabled=document.getElementById('previewTank').disabled=!valid;
 document.getElementById('previewValue').textContent=valid?value+' mm':'Keine Messung';
}
function previewTank(){
 if(distanceDialog||!previewState.devices[0]?.valid)return;
 openDistanceMonitor(previewState.devices[0].source);
 // Only suggest an example in an empty draft. The regular dialog owns validation and saving.
 const form=document.querySelector('dialog.distance-monitor[open] form');
 if(!form||[...form.querySelectorAll('input')].some(field=>field.value))return;
 for(const [id,value] of Object.entries({empty:800,full:200,lowPercent:25,capacityLitres:20}))
  form.elements['distance-'+id].value=value;
 form.querySelector('details').open=true;
 form.dispatchEvent(new Event('input'));
}
async function previewSetup(index=0){
 const target=previewState.devices[index];
 if(!previewRange||document.getElementById('previewDistanceControls').hidden||!target)return;
 await refresh();
 if(previewState.devices[index]===target)openSensorAssistant(target.source);
}
async function previewReplacement(){
 await (statusRequest||refresh());
 showView('sensors');
 document.querySelector('#sensorList [data-replace-source="'+previewState.devices[1]?.source+'"]')?.click();
}
if(previewRange){
 const mode=document.getElementById('previewMode');
 mode.value=location.hash==='#sensorwechsel'&&mode.querySelector('[value="replacement"]')?'replacement':previewSnapshots.start;
 previewSensors(mode.value);
}
const previewLabel=document.createElement('p');
previewLabel.className='sub';
previewLabel.lang='de';
function previewMonitorLabel(){
 previewLabel.textContent='Offline-Demo · Simulierte Systemwerte · '+(pressureToggle.checked?'Anhaltend hohe Last':'Normalbetrieb');
}
previewMonitorLabel();
pressureToggle.onchange=()=>{previewMonitorLabel();refresh();};
document.getElementById('systemMonitorTitle').after(previewLabel);
function previewMonitor(){
 if(uiLanguage!=='de')setUiLanguage('de');
 openSetting('systemMonitorTitle');
 el('systemMonitor').scrollIntoView();
}
const previewLinks={
 '#scan':async()=>{showView('sensors');await openDriverWizard();await openSensorProfiles('scan');},
 '#verlauf':()=>{
  previewMonitor();
  // Opening the monitor queues a toggle event. Build its children before navigating.
  renderSystemMonitor();
  const log=el('monitorLong');
  if(log){log.open=true;log.scrollIntoView();}
 },
 '#sicherung':()=>openSetting('systemExport'),
 '#selbsttest':()=>openSetting('updateTitle'),
 '#systemmonitor':previewMonitor,
 '#systemwarnung':previewMonitor,
 '#sensorwechsel':previewReplacement,
 '#eigener-sensor':()=>{showView('sensors');openDriverWizard();},
 '#bibliothek':()=>{showView('sensors');openDriverWizard('','library');},
 '#assistent':()=>openGoalSetup(),
 '#simulation':()=>openTwin(),
 '#tank':()=>{showView('sensors');previewTank();},
 '#tagesbericht':()=>{showView('history');el('dailyReport').open=true;renderDailyReport();el('dailyReport').scrollIntoView();},
 '#bausteine':()=>{
  showView('manage');
  const source=previewState.devices.find(d=>d.type==='SHT4x')?.source;
  if(source)openRuleBlocks('FAN1',{join:'and',blocks:[
   {source,signal:'climate.temperature_c',op:'gt',value:22},
   {source,signal:'climate.humidity_pct',op:'gt',value:55}
  ],thenPercent:80,elsePercent:30,fallbackPercent:0});
 }
};
if(Object.hasOwn(previewLinks,location.hash))window.addEventListener('load',async()=>{
 await (statusRequest||refresh());
 previewLinks[location.hash]?.();
});
document.querySelector('a[href="/wifi"]').addEventListener('click',event=>event.preventDefault());
</script>'''


def preview(blank, example=None, sensor_demo=False, starter_kit=False):
    if (blank['equipment'] or any(f['enabled'] for f in blank['fan_ports']) or
            not blank['rest_mode']['enabled'] or any(o['percent'] for o in blank['outputs'])):
        raise ValueError('Expected an empty, paused test board')
    snapshots = {'blank': blank, 'drivers': [
        dict(model=name, address=address, signals=signals)
        for name, (addresses, signals) in MODELS.items() for address in addresses
    ]}
    options = '<option value="blank">Leeres Board (Erststart)</option>'
    controls = ''
    if example is not None:
        snapshots['example'] = example
        options += '<option value="example">Beispielbelegung laden</option>'
    if sensor_demo or starter_kit:
        signals = {s['id'] for s in blank['signals']}
        if blank['devices'] or 'distance.mm' not in signals:
            raise ValueError('Expected an empty Founder fixture with distance support')
        _, low, high = SENSOR_BOUNDS['VL53L0X']
        climate = {'climate.temperature_c', 'climate.humidity_pct'} <= signals
        starter = climate and 'light.lux' in signals
        if starter_kit and not starter:
            raise ValueError('Starter kit requires temperature, humidity and light support')
        snapshots['start'] = 'starter' if starter_kit else 'distance'
        options += '<option value="distance">VL53L0X an Anschluss 6</option>'
        if climate:
            options += '<option value="mixed">VL53L0X (6) und SHT4x (3)</option>'
            options += '<option value="replacement">Sensorwechsel · Abluft mit zwei SHT4x</option>'
        if starter:
            options += '<option value="starter">Starter-Set · Klima, Licht und Abstand</option>'
        controls = f'''<fieldset id="previewDistanceControls" style="border:0;padding:0;min-width:0;margin:0">
<label>Abstand · <output id="previewValue" for="previewMm"></output>
<input id="previewMm" type="range" style="accent-color:var(--accent);padding:0" min="{low}" max="{high}" value="500"
 oninput="previewDistance();refresh()"></label>
<p class="distance-status" data-distance-source="VL53L0X@ch6/0x29" hidden></p>
<div class="actions">
<button type="button" class="primary" id="previewTank" onclick="previewTank()">Tankbeispiel öffnen</button>
<button type="button" id="previewSetup" onclick="previewSetup()">Sensor einrichten</button>
<button type="button" id="previewClimate" hidden onclick="previewSetup(1)">SHT4x einrichten</button>
<button type="button" id="previewLight" hidden onclick="previewSetup(2)">VEML7700 einrichten</button>
<button type="button" id="previewReplace" hidden onclick="previewReplacement()">Sensor wechseln</button>
</div>
<p class="sub">Speichere das 20-Liter-Beispiel und schiebe den Regler auf 650 mm. Bei 25 % erscheint die Warnung.
Bereits gespeicherte Tankwerte haben Vorrang.</p>
<label class="port-toggle"><input type="checkbox" id="previewBlocked" onchange="previewDistance();refresh()">
Messausfall des VL53L0X simulieren</label></fieldset>'''
    examples = ''
    if starter_kit:
        examples = '<div class="actions">' + ''.join(
            f"""<button type="button" onclick="location.hash='#{key}';location.reload()">{title}</button>"""
            for key, title in [('scan', 'Sensor erkennen'), ('sensorwechsel', 'Wechsel und Rückgängig'),
                               ('sicherung', 'Systemsicherung'), ('verlauf', '24 Stunden und Vorfall'),
                               ('selbsttest', 'Update-Selbsttest')]) + '</div>'
        examples += '<p class="sub">Jedes Beispiel lädt die Vorschau neu und verwirft simulierte Geräteänderungen.</p>'
    banner = f'''<section class="card" id="previewBanner" style="border-color:var(--accent)">
<strong>Offline-Vorschau · Keine Hardware</strong>
<p class="sub">Alle Messwerte und Prüfberichte sind simuliert. Die Vorschau steuert keine Hardware und stellt keine Netzwerkverbindung her.</p>
{examples}
<label>Ansicht<select id="previewMode" onchange="previewPreset(this.value)">{options}</select></label>
<div class="actions">
<button id="previewMonitorOpen" type="button" onclick="previewMonitor()">Systemmonitor öffnen</button>
<label class="port-toggle"><input type="checkbox" id="previewPressure">Hohe Last simulieren</label>
</div>
{controls}</section>'''
    # A fixture string must never terminate the inline script.
    data = json.dumps(snapshots, ensure_ascii=True, allow_nan=False).replace('<', r'\u003c')
    mock = '<script id="previewData" type="application/json">' + data + '</script>' + MOCK
    html = read_dashboard()
    start = html.index('>', html.index('id="appContent"')) + 1
    html = html[:start] + banner + html[start:]
    policy = """<meta http-equiv="Content-Security-Policy" content="connect-src 'none'; form-action 'none'; base-uri 'none'; object-src 'none'">"""
    return html.replace('<head>', '<head>' + policy, 1).replace('<script>', mock + '<script>', 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--blank-status', type=Path, required=True)
    parser.add_argument('--example-status', type=Path)
    parser.add_argument('--sensor-demo', action='store_true', help='Start with an adjustable VL53L0X reading')
    parser.add_argument('--starter-kit', action='store_true', help='Start the sensor demo with VL53L0X, SHT4x and VEML7700')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    blank = json.loads(args.blank_status.read_text(encoding='utf-8'))
    example = json.loads(args.example_status.read_text(encoding='utf-8')) if args.example_status else None
    html = preview(blank, example, args.sensor_demo, args.starter_kit)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(html, encoding='utf-8')
    print(args.output)


if __name__ == '__main__':
    main()
