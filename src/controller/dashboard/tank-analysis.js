// The calibration spans the entire usable depth. A horizontal cylinder needs
// the area of its filled circular segment, not a linear height-to-volume ratio.
function tankReading(config,mm){
 if(!config||!Number.isFinite(mm))return null;
 const {empty,full,shape,capacityLitres}=config;
 if(!Number.isFinite(empty)||!Number.isFinite(full)||empty<=full||mm<full||mm>empty||
    (shape!==undefined&&shape!=='horizontal')||
    (capacityLitres!==undefined&&(!Number.isFinite(capacityLitres)||capacityLitres<=0)))return null;
 let fraction=(empty-mm)/(empty-full);
 if(shape==='horizontal'){
  const x=1-2*fraction;
  fraction=(Math.acos(x)-x*Math.sqrt(1-x*x))/Math.PI;
 }
 return {percent:fraction*100,litres:capacityLitres===undefined?null:fraction*capacityLitres};
}
function tankShapeTitle(){
 return studioText('Liegender Zylinder','Horizontal cylinder');
}
function reportTankSamples(){
 const sources=new Set();
 for(const device of state.devices||[]){
  if(device.source&&device.signals?.some(r=>r.id===distanceSignal))sources.add(device.source);
 }
 for(const input of mqttSensorSignals(state))if(input.quantity===distanceSignal)sources.add(input.source);
 const tanks=[];
 for(const source of sources){
  const config=currentDistanceSettings(source);
  if(!config||config.empty===null)continue;
  const {empty,full,shape,capacityLitres}=config;
  // Keep the original reading and calibration together. Warning settings
  // are intentionally absent, as they do not affect the volume.
  tanks.push([source,empty,full,shape||null,capacityLitres??null,distanceReading(source)]);
 }
 return tanks;
}
function tankSample(row,source){
 const sample=row?.tanks.find(s=>s[0]===source);
 if(!sample)return null;
 const [,empty,full,shape,capacity,mm]=sample;
 const config={empty,full,shape:shape??undefined,capacityLitres:capacity??undefined};
 const level=tankReading(config,mm);
 return level&&{...level,capacity,key:JSON.stringify(sample.slice(0,5))};
}
// Integrate net draw over uninterrupted runs rather than summing every
// negative step. Otherwise a noisy probe slowly "uses" water while idle.
function analyseTank(rows,source,start,end){
 const samples=rows.map(row=>tankSample(row,source));
 let observed=0,used=0,added=0,lost=0,refills=0,losses=0,spikes=0,pending=false;
 let first=null,last=null,low=null,rising=null,latest=null,from=null,until=null;
 const calibrations=new Set();
 function closeRun(final=last){
  if(first&&first.percent-final.percent>=0.5)used+=first.litres-final.litres;
  first=last=low=rising=null;
 }
 for(let i=0;i<rows.length;i++){
  const row=rows[i],here=samples[i],before=samples[i-1];
  if(row.at<start||row.at>end)continue;
  latest=here;
  if(here)calibrations.add(here.key);
  // A change across midnight has no reliable allocation between days.
  const seconds=reportInterval(rows[i-1],row,start,end);
  if(!seconds||rows[i-1].at<start||!before||!here||before.key!==here.key||!here.capacity){
   closeRun();continue;
  }
  const jump=here.percent-before.percent;
  if(jump>=5||jump<=-10){
   const next=samples[i+1];
   // A large step must persist into a second independent reading. Do not
   // treat the return from a single bad sample as another event.
   if(next?.key!==here.key||!reportInterval(row,rows[i+1],0,Infinity)){
    closeRun();pending=true;
    continue;
   }
   if((next.percent-before.percent)*Math.sign(jump)<Math.abs(jump)/2){
    closeRun();spikes++;
    samples[i]=null;
    continue;
   }
   if(jump<0){
    closeRun();losses++;lost+=before.litres-here.litres;
    continue;
   }
  }
  observed+=seconds;
  from??=rows[i-1].at;
  until=row.at;
  // A slow refill may span many intervals. Count it once, from the
  // preceding low point until the level starts falling again.
  if(rising){
   if(here.percent>=rising.percent-0.5){
    if(here.percent>rising.percent){added+=here.litres-rising.litres;rising=here;}
    continue;
   }
   first=low=rising;rising=null;
  }
  first??=before;low??=before;last=here;
  if(here.percent<low.percent)low=here;
  if(here.percent-low.percent>=5){
   refills++;added+=here.litres-low.litres;
   closeRun(low);rising=here;
  }
 }
 closeRun();
 const changed=calibrations.size>1;
 const rate=!changed&&observed>=21600&&observed>=0.75*(until-from)?used*(86400/observed):null;
 const days=rate>0&&latest?.litres!=null&&!pending&&!losses&&end-until<=reportStep+60?latest.litres/rate:null;
 return {observed,used,added,lost,refills,losses,spikes,pending,changed,rate,days,latest};
}
function tankReportLines(tank){
 const t=studioText,m=uiMeasure,lines=[];
 if(tank.rate!==null){
  lines.push('≈ '+m(tank.rate,t('L/Tag','L/day'))+
   (tank.days===null?'':' · '+t('reicht für etwa ','about ')+m(tank.days,t('Tage','days'))+t('',' left')));
 }
 if(tank.refills)lines.push(t('Nachfüllungen','Refills')+' × '+tank.refills+' · +'+m(tank.added,'L'));
 if(tank.losses)lines.push(t('Ungewöhnlicher Verlust','Unusual loss')+' × '+tank.losses+' · −'+m(tank.lost,'L'));
 if(tank.spikes)lines.push(t('Unplausible Sprünge','Implausible jumps')+' × '+tank.spikes);
 if(tank.changed)lines.push(t('Kalibrierung geändert','Calibration changed'));
 if(tank.pending)lines.push(t('Sprung noch unbestätigt','Unconfirmed jump'));
 return lines;
}
