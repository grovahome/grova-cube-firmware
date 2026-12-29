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
window.fetch=async(url,opts={})=>{
 const path=String(url).split('?')[0];
 if(!opts.method||opts.method==='GET'){
  if(path==='/api/v1/status')return previewReply(previewState);
  if(path==='/api/v1/history')return previewReply({volatile:true,samples:[],series:[],capacity:120,interval_s:30,max_series:64,omitted:0});
  if(path==='/api/v1/sensors/descriptors'&&previewRange){
   const {cube_id,boot_session_id}=previewState;
   return previewReply({version:1,cube_id,boot_session_id,items:[],
    i2c_drivers:previewSnapshots.drivers});
  }
 }
 if(path!=='/api/v1/control'||opts.method!=='POST')return previewReply({ok:false},404);
 const p=JSON.parse(opts.body);
 let ok=true,message='Vorschau aktualisiert';
 if(p.cmd==='configure_equipment'){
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
function previewPreset(value){
 if(wizard)closeWizard();
 const distance=value==='distance'||value==='mixed';
 previewState=structuredClone(distance?previewSnapshots.blank:previewSnapshots[value]);
 equipmentDirty=false;equipmentRevision=-1;pendingEquipment=null;
 if(previewRange){
  previewRange.disabled=!distance;
  document.getElementById('previewClimate').hidden=value!=='mixed';
  document.getElementById('previewDistanceControls').hidden=previewRange.disabled;
  document.getElementById('previewValue').textContent='–';
  if(distance)previewDistance();
  if(value==='mixed'){
   const source='SHT4x@ch3/0x44';
   const signals=[previewSignal('climate.temperature_c',source,23.5),previewSignal('climate.humidity_pct',source,60)];
   previewState.devices.push({source,channel:3,address:68,type:'SHT4x',ready:true,valid:true,age_ms:0,signals});
   Object.assign(previewState.environment,{temperature_c:23.5,humidity_pct:60,temperature_source:source,humidity_source:source});
  }
 }
 refresh();
}
function previewSignal(id,source,value){
 return Object.assign(previewState.signals.find(s=>s.id===id),{source,age_ms:0,value,valid:true,quality:'OK'});
}
function previewDistance(){
 const value=previewRange.valueAsNumber,source='VL53L0X@ch6/0x29';
 const signal=previewSignal('distance.mm',source,value);
 previewState.devices[0]={source,channel:6,address:41,type:'VL53L0X',ready:true,valid:true,age_ms:0,signals:[signal]};
 previewState.environment.distance_mm=value;
 document.getElementById('previewValue').textContent=value+' mm';
}
async function previewSetup(index=0){
 const target=previewState.devices[index];
 if(!previewRange||previewRange.disabled||!target)return;
 await refresh();
 if(previewState.devices[index]===target)openSensorAssistant(target.source);
}
if(previewRange){
 document.getElementById('previewMode').value='distance';
 previewDistance();
}
document.querySelector('a[href="/wifi"]').addEventListener('click',event=>event.preventDefault());
</script>'''


def preview(blank, example=None, sensor_demo=False):
    if (blank['equipment'] or any(f['enabled'] for f in blank['fan_ports']) or
            not blank['rest_mode']['enabled'] or any(o['percent'] for o in blank['outputs'])):
        raise ValueError('Expected an empty, paused test board')
    snapshots = {'blank': blank}
    options = '<option value="blank">Leeres Board (Erststart)</option>'
    controls = ''
    if example is not None:
        snapshots['example'] = example
        options += '<option value="example">Beispielbelegung laden</option>'
    if sensor_demo:
        if blank['devices'] or not any(s['id'] == 'distance.mm' for s in blank['signals']):
            raise ValueError('Expected an empty Founder fixture with distance support')
        _, low, high = SENSOR_BOUNDS['VL53L0X']
        snapshots['drivers'] = [
            dict(model=name, address=address, signals=signals)
            for name, (addresses, signals) in MODELS.items() for address in addresses
        ]
        options += '<option value="distance" selected>VL53L0X an Anschluss 6</option>'
        if {'climate.temperature_c', 'climate.humidity_pct'} <= {s['id'] for s in blank['signals']}:
            options += '<option value="mixed">VL53L0X (6) und SHT4x (3)</option>'
        controls = f'''<fieldset id="previewDistanceControls" style="border:0;padding:0;min-width:0;margin:0">
<label>Abstand · <output id="previewValue" for="previewMm"></output>
<input id="previewMm" type="range" style="accent-color:var(--accent);padding:0" min="{low}" max="{high}" value="500"
 oninput="previewDistance();refresh()"></label>
<p class="distance-status" data-distance-source="VL53L0X@ch6/0x29" hidden></p>
<button type="button" class="primary" id="previewSetup" onclick="previewSetup()">Sensor einrichten</button>
<button type="button" id="previewClimate" hidden onclick="previewSetup(1)">SHT4x einrichten</button>
<p class="sub">Wähle „Abstand und Füllstand“. Speichere 800 mm für leer und 200 mm für voll.
Für einen geraden Tank kannst du zusätzlich 20 Liter und eine Warnung bei 25 % eintragen.
Bewege dann hier den Regler.</p></fieldset>'''
    banner = f'''<section class="card" id="previewBanner" style="border-color:var(--accent)">
<strong>Offline-Vorschau · Keine Hardware</strong>
<p class="sub">Alle Messwerte sind simuliert. Ausgänge, Verlauf und Netzwerk bleiben inaktiv.</p>
<label>Ansicht<select id="previewMode" onchange="previewPreset(this.value)">{options}</select></label>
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
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    blank = json.loads(args.blank_status.read_text(encoding='utf-8'))
    example = json.loads(args.example_status.read_text(encoding='utf-8')) if args.example_status else None
    html = preview(blank, example, args.sensor_demo)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(html, encoding='utf-8')
    print(args.output)


if __name__ == '__main__':
    main()
