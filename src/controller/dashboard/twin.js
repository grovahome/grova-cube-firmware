// The simulator has no device or network transport. All inputs are snapshots.
// A calendar, windows of historical samples and unrecognised operators are
// deliberately unknown unless they can be resolved from one simulated day.
function twinWindow(minute,start,end){
 return start<end?minute>=start&&minute<end:minute>=start||minute<end;
}
function twinCondition(node,rules,values,minute){
 if(!node||node.median_samples||node.lookback_minutes)return null;
 const op=node.op;
 if(op==='time_window')return (node.weekdays??127)===127&&Number.isInteger(minute)?
  twinWindow(minute,node.start_minute,node.end_minute):null;
 if(['and','or','not'].includes(op)){
  if(!node.args?.length)return null;
  const args=node.args.map(n=>twinCondition(n,rules,values,minute));
  if(op==='not')return args.length===1&&args[0]!==null?!args[0]:null;
  const decisive=op==='or';
  return args.includes(decisive)?decisive:args.includes(null)?null:!decisive;
 }
 const input=values[node.rule],valid=Number.isFinite(input);
 if(op==='is_valid')return valid;
 if(op==='is_invalid')return !valid;
 if(!valid)return null;
 const value=Math.fround(input),target=rules[node.rule]?.target;
 const tolerance=rhs=>1e-6*Math.max(1,Math.abs(value),Math.abs(rhs));
 if(op==='above_target'||op==='below_target')return !Number.isFinite(target)?null:
  op==='above_target'?value>Math.fround(target):value<Math.fround(target);
 if(op==='within'||op==='outside'){
  const lower=Math.fround(node.lower),upper=Math.fround(node.upper);
  const inside=value>=lower-tolerance(lower)&&value<=upper+tolerance(upper);
  return op==='within'?inside:!inside;
 }
 const right=node.right_rule!==undefined?values[node.right_rule]:
   node.right_target_rule!==undefined?rules[node.right_target_rule]?.target:node.value;
 if(!Number.isFinite(right))return null;
 const rhs=Math.fround(right)+Math.fround(node.offset??0),delta=value-rhs,eps=tolerance(rhs);
 return ({gt:delta>eps,ge:delta>=-eps,lt:delta< -eps,le:delta<=eps,eq:Math.abs(delta)<=eps,ne:Math.abs(delta)>eps})[op]??null;
}
function twinRule(rule,value,memory,second,analog){
 const diff=rule.direction==='raise'?rule.target-value:value-rule.target;
 const h=rule.hysteresis||0,previous=memory.zone||0;
 let zone=0;
 if(value<rule.minimum+(previous===-2?h:0))zone=-2;
 else if(value>rule.maximum-(previous===2?h:0))zone=2;
 else if(diff>(previous===1?0:h))zone=1;
 if(memory.pending!==zone){memory.pending=zone;memory.since=second;}
 if(second-memory.since>=(rule.delay_s||0))memory.zone=zone;
 const active=memory.zone||0;
 const action=active===-2?rule.below_percent:active===2?rule.above_percent:null;
 const demand=percent=>action!=null?{percent:action,limit:true}:{percent};
 if(rule.curve?.length){
  if(memory.input===undefined||Math.abs(value-memory.input)>=(rule.curve_hysteresis||0))memory.input=value;
  const x=memory.input,points=rule.curve;
  const i=points.findIndex(p=>x<=p.input);
  let desired;
  if(i<1)desired=points.at(i).percent;
  else{
   const a=points[i-1],b=points[i];
   desired=a.percent+(b.percent-a.percent)*(x-a.input)/(b.input-a.input);
  }
  if(memory.output!==undefined&&rule.curve_slew_pct_s){
   const delta=rule.curve_slew_pct_s*(second-memory.updated);
   desired=Math.max(memory.output-delta,Math.min(memory.output+delta,desired));
  }
  memory.updated=second;memory.output=desired;
  return demand(Math.round(desired));
 }
 return demand(active&&diff>0?(analog?Math.min(100,Math.max(1,Math.ceil(100*diff/rule.band))):100):0);
}
function twinDemand(device,values,minute,memory){
 const cfg=device.automation,policy=cfg.demand_policy||'highest';
 if(cfg.rules.some(r=>r.source_policy)||!cfg.rules.length)return [0,'unsupported'];
 if(values.some(v=>!Number.isFinite(v))){
  memory.rules=[];
  return [cfg.fallback_percent||0,'missing'];
 }
 const when=cfg.condition?twinCondition(cfg.condition,cfg.rules,values,minute):true;
 if(policy==='branches')return when===null||!cfg.condition?[0,'unsupported']:
  when?[cfg.then_percent,'then']:[cfg.else_percent,'else'];
 // Each minute is held constant. Evaluate at both ends for delays and ramp limits.
 const results=cfg.rules.map((r,i)=>{
  const m=memory.rules[i]??={};
  twinRule(r,values[i],m,minute*60,device.analog);
  return twinRule(r,values[i],m,minute*60+59,device.analog);
 });
 const limit=results.find(r=>r.limit);
 if(limit)return [limit.percent,'limit'];
 if(when===null)return [0,'unsupported'];
 if(!when)return [0,'condition'];
 const demands=results.map(x=>x.percent),positive=demands.filter(Boolean);
 if(policy==='exclusive'&&positive.length>1)return [0,'conflict'];
 if(!['exclusive','priority','lowest','highest'].includes(policy))return [0,'unsupported'];
 return [policy==='lowest'?Math.min(...demands):policy==='highest'?Math.max(...demands):positive[0]||0,'rule'];
}
function twinSlot(plan,minute,timed){
 if(!plan?.enabled)return null;
 if(plan.interval){
  const item=plan.interval,period=item.every_minutes,anchor=item.anchor_minute;
  if(!period||anchor>=1440)return null;
  // Daily anchors restart. Before today's first slot use yesterday's last.
  const last=anchor+Math.floor(((minute<anchor?1439:minute)-anchor)/period)*period;
  const elapsed=(minute+1440-last)%1440;
  return (timed?elapsed===0:elapsed<item.duration_minutes)?item:null;
 }
 return plan.slots?.find(s=>timed?s.start_minute===minute:twinWindow(minute,s.start_minute,s.end_minute));
}
function twinOutput(device,inputs,minute,memory,power,reboot){
 if(power!=='on'){
  memory.rules=[];
  return {percent:0,reason:power};
 }
 let percent=0,reason='manual',pulse=0;
 if(device.mode==='automatic'&&device.automation?.rules){
  const values=device.automation.rules.map(r=>inputs[seriesKey(r)]);
  [percent,reason]=twinDemand(device,values,minute,memory);
  if(device.timed&&percent)pulse=device.automation.pulse_ms;
 }else if(device.plan?.enabled){
  const slot=twinSlot(device.plan,minute,device.timed);
  reason='plan';percent=slot?(slot.percent??100):0;
  pulse=slot?.runtime_ms||0;
 }
 if(device.timed&&percent){
  if(!pulse||pulse>device.max_runtime_ms||memory.used+pulse>(device.max_daily_runtime_ms??Infinity))
   return {percent:0,reason:'budget'};
  if((minute>=reboot&&minute<reboot+device.lock)||minute<memory.next)return {percent:0,reason:'lock'};
  memory.used+=pulse;
  if(device.mode==='automatic')memory.next=minute+Math.ceil((device.automation.cooldown_s||0)/60);
  return {percent:100,reason,pulse};
 }
 return {percent,reason};
}
function twinSnapshot(data,goals){
 const devices=[...data.equipment,...data.fan_ports.flatMap((f,i)=>f.enabled?[{...f,output:'FAN'+(i+1),profile:'fan_pwm'}]:[])]
  .map(d=>{
   const profile=data.device_catalog.find(p=>p.id===d.profile);
   return {...d,analog:d.profile==='fan_pwm'||profile?.connection==='0_10v',timed:!!profile?.timed,
    lock:Math.ceil((profile?.startup_lock_ms||0)/60000)};
  });
 const sources=new Map();
 function add(source,signal){
  const key=seriesKey({source,signal});
  if(sources.has(key))return;
  const sample=assistantReading(source,signal),value=liveBlockValue(key);
  const tank=signal===goalSignals.tank?currentDistanceSettings(source):null;
  sources.set(key,{key,source,signal,base:Number.isFinite(value)?value:null,unit:sample?.unit||physicalSignals[signal]?.unit||ruleLimits(source,signal)?.unit||'',
   tank:tank?.empty!=null?tank:null,goal:goals.find(g=>g.source===source&&goalSignals[g.id]===signal)});
 }
 for(const d of devices)for(const r of d.automation?.rules||[])add(r.source,r.signal);
 for(const g of goals)add(g.source,goalSignals[g.id]);
 for(const [key,,valid] of sensorOptions(false))if(valid&&Object.values(goalSignals).includes(signalOf(key)))add(...key.split('|'));
 return structuredClone({devices,sources:[...sources.values()]});
}
function twinExample(){
 const t=studioText,source='SHT4x',temperature={source,signal:goalSignals.temp},humidity={source,signal:goalSignals.humidity};
 return {sources:[
  {...temperature,base:23,unit:'C',goal:{min:22,max:26}},
  {...humidity,base:58,unit:'%',goal:{min:45,max:65}},
  {source:'VL53L0X',signal:goalSignals.tank,base:212,unit:'mm',tank:{full:100,empty:500,capacityLitres:20,lowPercent:20}}
 ].map(s=>({...s,key:seriesKey(s)})),devices:[
  {name:t('Abluft','Exhaust'),output:'FAN1',profile:'fan_pwm',mode:'automatic',analog:true,automation:{
   fallback_percent:25,rules:[{...temperature,target:24,band:2},{...humidity,target:60,band:10}]}},
  {name:t('Licht','Light'),output:'OUT12_1',profile:'light_switch',mode:'scheduled',plan:{enabled:true,slots:[{start_minute:360,end_minute:1200,percent:100}]}},
  {name:t('Pumpe','Pump'),output:'OUT5_1',profile:'pump',mode:'scheduled',timed:true,lock:10,max_runtime_ms:1000,max_daily_runtime_ms:3000,
   plan:{enabled:true,slots:[420,780,1140].map(start_minute=>({start_minute,runtime_ms:1000}))}}
 ]};
}
function twinDay(model,options){
 const {scenario,start,failed,release}=options;
 const memory=model.devices.map(()=>({rules:[],used:0,next:0}));
 const frames=[],events=[],issues=new Set(),minutes=model.devices.map(()=>0);
 const reboot=scenario==='power'?start+15:-Infinity;
 for(let minute=0;minute<1440;minute++){
  const elapsed=minute-start,progress=Math.min(1,Math.max(0,elapsed/60));
  const power=scenario!=='power'||elapsed<0?'on':elapsed<15?'outage':release&&elapsed>=30?'on':'pause';
  const inputs=Object.create(null),alarms=[];
  for(const s of model.sources){
   const temp=s.signal===goalSignals.temp,humid=s.signal===goalSignals.humidity;
   let v=s.base;
   if(scenario==='sensor'&&s.source===failed&&elapsed>=0&&elapsed<120)v=null;
   if(v!=null){
    if(temp)v+=Math.sin(minute*Math.PI/720)*2+(scenario==='heat'?progress*9:0);
    if(humid)v=Math.min(100,Math.max(0,v-Math.sin(minute*Math.PI/720)*4+(scenario==='humid'?progress*30:0)));
    if(s.tank&&scenario==='tank')v+=(s.tank.empty-v)*progress;
    v=Math.fround(v);
   }
   inputs[s.key]=v;
   if(v===null)alarms.push([s,'missing']);
   else if(s.tank){
    const fill=tankReading(s.tank,v);
    if(!fill)alarms.push([s,'range']);
    else if(fill.percent<=(s.tank.lowPercent??0))alarms.push([s,'low']);
   }else if(s.goal&&(v<s.goal.min||v>s.goal.max))alarms.push([s,'range']);
  }
  const outputs=model.devices.map((d,i)=>twinOutput(d,inputs,minute,memory[i],power,reboot));
  const previous=frames.at(-1);
  if(!previous||power!==previous.power)events.push({minute,reason:power});
  for(const [s,reason] of alarms){
   if(!previous?.alarms.some(([last,r])=>s===last&&r===reason))events.push({minute,source:s,reason});
  }
  for(const [s] of previous?.alarms||[])if(!alarms.some(([current])=>current===s))events.push({minute,source:s,reason:'clear'});
  outputs.forEach((value,i)=>{
   const last=previous?.outputs[i];
   if(value.reason==='unsupported')issues.add(model.devices[i].output);
   if(value.percent>0)minutes[i]+=value.pulse?value.pulse/60000:1;
   if(!last||last.reason!==value.reason||!!last.percent!==!!value.percent||value.pulse)
    events.push({minute,device:model.devices[i],...value});
  });
  frames.push({minute,power,inputs,alarms,outputs});
 }
 return {frames,events,minutes,issues:[...issues]};
}
function twinCaption(code){
 const captions={
  on:['Im Betrieb','Running'],outage:['Stromausfall','Power failure'],pause:['Neustart · pausiert','Reboot · paused'],
  plan:['Zeitplan','Schedule'],manual:['Handbetrieb · aus','Manual · off'],clear:['Wieder im Bereich','Recovered'],
  then:['Dann','Then'],else:['Sonst','Else'],condition:['Bedingung falsch','Condition false'],rule:['Regel','Rule'],
  limit:['Grenzaktion','Limit action'],missing:['Messwert fehlt','Missing reading'],low:['Tank niedrig','Tank low'],
  unsupported:['Nicht modelliert · aus','Not modeled · off'],range:['Außerhalb des Bereichs','Outside range'],
  budget:['Laufzeitgrenze','Runtime limit'],lock:['Startsperre','Start lock'],conflict:['Konflikt','Conflict']
 };
 return studioText(...captions[code]);
}
function twinPercent(output){
 return output.pulse?uiMeasure(output.pulse/1000,'s'):uiMeasure(output.percent,'%');
}
function openTwin(draft=null,goals=null){
 if(el('digitalTwin'))return;
 const t=studioText,dialog=studioPanel('digitalTwin',t('Digitaler Zwilling','Digital twin'));
 const snapshot=draft||freshSetupStatus()&&state;
 const own=snapshot?twinSnapshot(snapshot,goals||readGoalWatch()):null;
 studioItem(dialog,'p',t('24 Stunden im Browser · rein virtuell. Kein Befehl geht an den Core.',
  '24 hours in the browser · virtual only. No commands are sent to the Core.'),'sub');
 const setup=studioItem(dialog,'div','','studio-pair');
 const options=[['example',t('Beispielanlage','Example system')]];
 if(own)options.unshift(['own',draft?t('Mein Entwurf','My draft'):t('Meine Anlage · Momentaufnahme','My system · snapshot')]);
 const plant=studioSelect(setup,'twinPlant',t('Anlage','System'),options,draft||own?.devices.length?'own':'example');
 const scenario=studioSelect(setup,'twinScenario',t('Szenario','Scenario'),[],'');
 const adjust=studioItem(dialog,'div','','studio-pair');
 const start=studioSelect(adjust,'twinStart',t('Beginn der Störung','Incident starts'),
  Array.from({length:24},(_,i)=>[String(i*60),timeText(i*60)]),'480');
 const failed=studioSelect(adjust,'twinFailure',t('Sensor fehlt 2 h','Sensor lost for 2 h'),[],'');
 const release=studioSelect(adjust,'twinRelease',t('Nach 15 min ohne Strom','After 15 min without power'),[
  ['no',t('Pausiert bleiben','Stay paused')],['yes',t('Nach weiteren 15 min freigeben','Resume after another 15 min')]],'no');
 const inputDetails=studioItem(dialog,'details','','twin-settings');
 studioItem(inputDetails,'summary',t('Startwerte anpassen','Adjust starting values'));
 const sliders=studioItem(inputDetails,'div','','studio-grid');
 const scene=studioItem(dialog,'div','','twin-scene');
 const head=studioItem(scene,'div','','studio-head');
 const clock=studioItem(head,'strong'),power=studioItem(head,'span');
 const readings=studioItem(scene,'div','','twin-grid'),outputs=studioItem(scene,'div','','twin-grid');
 const warning=studioItem(scene,'div','','notice');
 const controls=studioItem(dialog,'div','','studio-actions');
 const play=studioButton(controls,'twinPlay','',()=>timer?stop():run(),'primary');
 studioButton(controls,'twinStep','+ 15 min',()=>{stop();seek(Math.min(1439,index+15));});
 studioButton(controls,'twinReset',t('Zum Anfang','Rewind'),()=>{stop();seek(0);});
 const seekBar=studioItem(dialog,'input');Object.assign(seekBar,{type:'range',min:0,max:1439,step:1,id:'twinSeek'});
 seekBar.setAttribute('aria-label',t('Uhrzeit im Zeitraffer','Time in simulation'));
 seekBar.oninput=()=>{stop();seek(seekBar.valueAsNumber);};
 const tracks=studioItem(dialog,'div','','twin-tracks');
 const labels=studioItem(dialog,'div','','studio-head sub');
 for(const hour of ['00','06','12','18','24'])studioItem(labels,'small',hour);
 const summary=studioItem(dialog,'p','','sub');summary.id='twinTotal';
 const log=studioItem(dialog,'details');
 const logTitle=studioItem(log,'summary'),list=studioItem(log,'div','','twin-log');
 const notes=studioItem(dialog,'details');studioItem(notes,'summary',t('Annahmen und Grenzen','Assumptions and limits'));
 studioItem(notes,'p',t('Modelltag ab 00 Uhr im freigegebenen Betrieb. Manuelle Ausgänge bleiben aus. Temperaturen schwanken um ±2 °C, Feuchte um ±4 Prozentpunkte. Störungen steigen innerhalb einer Stunde. Die Ausgänge verändern die Messkurven nicht. Ein leerer Tank schaltet eine Pumpe nicht von selbst ab.',
  'Model day from midnight with operation enabled. Manual outputs stay off. Temperatures vary by ±2 °C and humidity by ±4 points. Disturbances ramp up over one hour. Outputs do not affect readings. An empty tank does not automatically stop a pump.'),'sub');
 studioItem(notes,'p',t('Minutenschritte mit Schätzwerten für Verzögerungen, Impulse und Laufzeiten. Ohne bisherige Tageslaufzeiten, reale Verriegelungen oder Rückmeldungen. Quellenverbünde und nicht auswertbare Zeit- oder Verlaufsbedingungen werden als nicht modelliert angezeigt. Keine Freigabeprüfung.',
  'Minute steps approximate delays, pulses and run time. Prior usage, real interlocks and feedback are excluded. Source policies and unresolved calendar or historical conditions are marked as not modeled. This is not a safety check.'),'sub');
 let model,day,timer,index=0,sensors,actors;
 function stop(){
  clearInterval(timer);timer=null;play.textContent=t('Abspielen','Play');
 }
 function run(){
  if(index>=1439)seek(0);
  play.textContent=t('Pause','Pause');
  timer=setInterval(()=>{seek(Math.min(1439,index+5));if(index>=1439)stop();},80);
 }
 function seek(next){
  index=next;seekBar.value=next;
  const frame=day.frames[next];
  clock.textContent=timeText(next);seekBar.setAttribute('aria-valuetext',clock.textContent);
  power.textContent=twinCaption(frame.power);scene.dataset.power=frame.power;
  tracks.style.setProperty('--position',(100*next/1439)+'%');
  for(const [i,s] of model.sources.entries()){
   const value=frame.inputs[s.key],fill=tankReading(s.tank,value);
   const item=sensors[i];
   item.value.textContent=value===null?'—':fill?uiMeasure(fill.percent,'%'):uiMeasure(value,s.unit);
   item.detail.textContent=fill?.litres!=null?uiMeasure(fill.litres,'L')+' · '+s.source:s.source;
   item.meter.hidden=!fill;item.meter.value=fill?.percent||0;
   item.box.classList.toggle('twin-alarm',frame.alarms.some(([source])=>source===s));
  }
  for(const [i,result] of frame.outputs.entries()){
   const item=actors[i];
   item.value.textContent=twinPercent(result);
   item.detail.textContent=twinCaption(result.reason);
   item.meter.value=result.percent;
   item.box.classList.toggle('twin-active',result.percent>0);
  }
  const lines=frame.alarms.map(([s,reason])=>uiSignal(s.signal)+' · '+twinCaption(reason));
  if(day.issues.length)lines.push(day.issues.join(', ')+' · '+twinCaption('unsupported'));
  warning.hidden=!lines.length;warning.textContent=lines.join(' / ');
 }
 function drawTrack(name,values,lo,hi,unit='%'){
  const host=studioItem(tracks,'div','','twin-track');
  const title=studioItem(host,'div','','studio-head');
  studioItem(title,'small',name);
  studioItem(title,'small',lo===hi?uiMeasure(hi,unit):uiMeasure(lo,unit)+' – '+uiMeasure(hi,unit),'sub');
  host.onclick=event=>{
   const rect=host.getBoundingClientRect();
   stop();seek(Math.max(0,Math.min(1439,Math.round((event.clientX-rect.left)*1439/rect.width))));
  };
  const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
  svg.setAttribute('viewBox','0 0 1439 40');svg.setAttribute('preserveAspectRatio','none');
  svg.setAttribute('aria-hidden','true');
  const path=document.createElementNS(svg.namespaceURI,'path');
  let points='',active=false;
  for(let i=0;i<values.length;i++){
   const v=values[i];
   if(v==null){active=false;continue;}
   if(active&&v===values[i-1]&&v===values[i+1])continue;
   points+=(active?'L':'M')+i+' '+Math.round(38-36*(v-lo)/(hi-lo||1));active=true;
  }
  path.setAttribute('d',points);svg.append(path);host.append(svg);
 }
 function recalculate(jump=false){
  stop();
  const mode=scenario.value;
  start.parentElement.hidden=mode==='normal';
  failed.parentElement.hidden=mode!=='sensor';release.parentElement.hidden=mode!=='power';
  day=twinDay(model,{scenario:mode,start:Number(start.value),failed:failed.value,release:release.value==='yes'});
  tracks.replaceChildren();
  for(const s of model.sources.slice(0,4)){
   const values=day.frames.map(f=>f.inputs[s.key]),valid=values.filter(Number.isFinite);
   if(valid.length)drawTrack(uiSignal(s.signal)+' · '+s.source,values,Math.min(...valid),Math.max(...valid),s.unit);
  }
  model.devices.forEach((d,i)=>drawTrack(d.name+' · '+d.output,day.frames.map(f=>f.outputs[i].percent),0,100));
  summary.textContent=model.devices.length?t('Am Tag eingeschaltet · ','Daily time on · ')+model.devices.map((d,i)=>
   d.name+' '+(d.timed?uiMeasure(day.minutes[i]*60,'s'):uiMeasure(day.minutes[i],'min'))).join(' / '):
   t('Keine Geräte zugeordnet. In der Beispielanlage kannst du Ausgänge testen.','No devices assigned. Try the example system to test outputs.');
  logTitle.textContent=t('Ereignisse und Schaltgründe','Events and switching reasons')+' · '+day.events.length;
  list.replaceChildren();
  // Bound the DOM even with rapid schedules. All transitions remain reachable.
  let page=0;
  function showEvents(){
   list.replaceChildren();
   if(page)studioButton(list,'twinPrevEvents',t('Zurück','Back'),()=>{page--;showEvents();});
   for(const e of day.events.slice(page*40,(page+1)*40)){
    const label=e.device?e.device.name+' · '+twinPercent(e)+' · ':e.source?e.source.source+' · '+uiSignal(e.source.signal)+' · ':'';
    const b=button(list,timeText(e.minute)+' · '+label+twinCaption(e.reason),()=>{stop();seek(e.minute);scene.scrollIntoView({block:'nearest'});});
    b.type='button';
   }
   if((page+1)*40<day.events.length)studioButton(list,'twinMoreEvents',t('Weitere Ereignisse','More events'),()=>{page++;showEvents();});
   list.scrollTop=0;
  }
  showEvents();
  seek(jump?mode==='normal'?0:Math.min(1439,Number(start.value)+(['sensor','power'].includes(mode)?0:60)):index);
 }
 function card(parent,label,info,icon){
  const box=studioItem(parent,'div','','twin-card');
  const glyph=document.createElementNS('http://www.w3.org/2000/svg','svg');
  glyph.setAttribute('viewBox','0 0 24 24');glyph.setAttribute('aria-hidden','true');
  const path=document.createElementNS(glyph.namespaceURI,'path');
  const paths={
   temperature:'M9 14V5a3 3 0 0 1 6 0v9a5 5 0 1 1-6 0 M12 9v9 M18 6h3 M18 10h2',
   water:'M12 2C10 6 5 10 5 15a7 7 0 0 0 14 0C19 10 14 6 12 2Z M9 15q0 3 3 3',
   tank:'M4 3h16v18H4Z M4 12q4-3 8 0t8 0 M7 16h3',
   fan:'M12 10a2 2 0 1 0 .1 0 M11 10C4 8 7 1 13 3Q17 4 13 10 M14 12C20 7 25 15 19 18Q16 20 13 14 M10 13C12 21 3 23 3 16Q3 12 10 11',
   light:'M9 17q0-2-2-4a7 7 0 1 1 10 0q-2 2-2 4H9Z M10 21h4',
   other:'M2 12h5l4-8 3 16 3-8h5'
  };
  path.setAttribute('d',paths[icon]||paths.other);
  glyph.append(path);box.append(glyph);
  studioItem(box,'small',label);
  const value=studioItem(box,'strong'),detail=studioItem(box,'small',info);
  const meter=studioItem(box,'progress');meter.max=100;meter.setAttribute('aria-label',label);
  return {box,value,detail,meter};
 }
 function load(){
  model=plant.value==='own'?structuredClone(own):twinExample();
  const signals=model.sources.map(s=>s.signal);
  scenario.replaceChildren(new Option(t('Normaler Tag','Normal day'),'normal'));
  if(signals.includes(goalSignals.temp))scenario.add(new Option(t('Temperatur steigt','Temperature rises'),'heat'));
  if(signals.includes(goalSignals.humidity))scenario.add(new Option(t('Luftfeuchte steigt','Humidity rises'),'humid'));
  if(model.sources.some(s=>s.tank))scenario.add(new Option(t('Tank läuft leer','Tank empties'),'tank'));
  if(signals.length)scenario.add(new Option(t('Sensorausfall','Sensor failure'),'sensor'));
  scenario.add(new Option(t('Stromausfall und Neustart','Power loss and reboot'),'power'));
  failed.replaceChildren();
  for(const source of new Set(model.sources.map(s=>s.source)))failed.add(new Option(source,source));
  readings.replaceChildren();outputs.replaceChildren();sliders.replaceChildren();
  sensors=model.sources.map((s,i)=>{
   const bounds=s.tank?{min:s.tank.full,max:s.tank.empty}:physicalSignals[s.signal]||{min:-1e9,max:1e9};
   const input=numberField(sliders,'twinInput'+i,uiSignal(s.signal)+' · '+s.source+' · '+uiUnit(s.unit),s.base??'',bounds.min,bounds.max,'any');
   input.onchange=()=>{
    if(!input.reportValidity()){input.value=s.base??'';return;}
    s.base=input.value===''?null:input.valueAsNumber;recalculate();
   };
   const icon=s.tank?'tank':s.signal===goalSignals.temp?'temperature':s.signal===goalSignals.humidity?'water':'other';
   return card(readings,s.tank?goalLabel('tank'):uiSignal(s.signal),s.source,icon);
  });
  actors=model.devices.map(d=>card(outputs,d.name+' · '+d.output,'',d.timed?'water':d.profile?.split('_')[0]));
  inputDetails.hidden=!signals.length;
  release.value='no';recalculate(true);
 }
 plant.onchange=load;
 for(const field of [scenario,start,failed,release])field.onchange=()=>recalculate(true);
 dialog.addEventListener('close',stop,{once:true});
 dialog.showModal();load();
}
