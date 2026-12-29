// Assemble aliases, exact physical sources, remote readings and user-defined values
// once. The settings chooser also needs the sources currently hidden on the overview.
function overviewReadings(d){
 const positions=new Map((dashboardCardOrder.length?dashboardCardOrder:['climate.temperature_c','climate.humidity_pct','climate.co2_ppm','light.lux']).map((id,index)=>[id,index]));
 const virtualSignals=(d.virtual_sensors?.items||[]).flatMap(item=>
  (item.signals||[]).map(reading=>({...reading,source:item.source,quantity:reading.id,
   id:seriesKey({source:item.source,signal:reading.id}),exact:true,valid:reading.quality==='OK',
   label:item.name+' · '+uiSignal(reading.id)})));
 const physicalSignals=d.devices.flatMap(device=>(device.source?device.signals||[]:[]).map(reading=>({
  ...reading,source:device.source,quantity:reading.id,id:seriesKey({source:device.source,signal:reading.id}),exact:true,
  label:physicalCardLabel(reading.id,device.source)
 })));
 const externalSignals=mqttSensorSignals(d);
 const detectedKeys=new Set([...physicalSignals,...externalSignals].map(signal=>signal.id));
 const sourceCounts=new Map();
 for(const {quantity} of physicalSignals)sourceCounts.set(quantity,(sourceCounts.get(quantity)||0)+1);
 for(const key of visibleSourceCards){
  if(detectedKeys.has(key)||key.startsWith('virtual/'))continue;
  const [source,quantity]=key.split('|');
  if(!source||!quantity)continue;
  const signals=source.startsWith('mqtt/')?externalSignals:physicalSignals;
  signals.push({id:key,source,quantity,exact:true,valid:false,label:physicalCardLabel(quantity,source)});
 }
 const signals=[...d.signals,...physicalSignals,...externalSignals,...virtualSignals].sort((a,b)=>(positions.get(a.id)??Infinity)-(positions.get(b.id)??Infinity));
 return {signals,sourceCounts,hasSources:!!(physicalSignals.length||externalSignals.length||virtualSignals.length)};
}
function resolveOverviewReading(alias,devices){
 const pinned=!alias.exact&&dashboardCardSources.get(alias.id);
 const device=devices.get(pinned||alias.source);
 let reading=alias;
 if(pinned){
  const sample=device?.signals?.find(item=>item.id===alias.id);
  // Never inherit quality or age from the automatic source when a card is pinned.
  reading={...alias,...sample,source:pinned,valid:sample?.valid===true,age_ms:sample?.age_ms,quality:sample?.quality};
 }
 if(device?.binding_required)return {...reading,valid:false,quality:'MISSING'};
 if(reading.valid&&physicalReadingExpired(device||{},reading))
  return {...reading,valid:false,quality:'STALE'};
 return reading;
}
function overviewOrigin(signal,valid,counts,climate){
 if(!signal.source)return '';
 const bound=signal.id==='climate.humidity_pct'?climate?.humidity_source:
  signal.id==='climate.temperature_c'?climate?.temperature_source:null;
 return (bound&&bound!==signal.source)||(valid&&!signal.exact&&(counts.get(signal.id)>1||localSensorName(signal.source)))?
  sensorName(signal.source):'';
}
function makeReadingCard(titleText,signal,key,origin,valid,trendVisible){
 const box=document.createElement('article'),title=document.createElement('h3'),value=document.createElement('p');
 title.textContent=titleText;
 value.className='metric';
 box.append(title,value);
 if(valid){
  const unit=document.createElement('small');
  unit.textContent=' '+uiUnit(signal.unit);
  box.metricText=document.createTextNode('');
  value.append(box.metricText,unit);
 }else{
  value.textContent='—';
  const note=document.createElement('small');
  note.className='metric-age';
  note.textContent=signal.quality==='STALE'?uiText('stale'):uiText('missing');
  box.append(note);
 }
 if(origin){
  const label=document.createElement('small');
  label.className='metric-age';
  label.textContent=origin;
  box.append(label);
 }
 if(!key)return box;
 if((signal.quantity||signal.id)===distanceSignal)appendDistanceMonitor(box,signal.source);
 box.historyLink=sensorHistoryLink(key,titleText);
 box.append(box.historyLink);
 if(!valid)return box;
 const target=document.createElement('small');
 target.className='metric-age';
 target.dataset.target=key;
 target.dataset.unit=signal.unit;
 target.hidden=true;
 box.targetLabel=target;
 box.append(target);
 if(trendVisible){
  const trend=document.createElement('small'),caption=document.createElement('span'),curve=document.createElement('canvas');
  trend.className='metric-age metric-trend';
  trend.dataset.trend=key;
  trend.hidden=true;
  curve.width=144;curve.height=22;
  curve.setAttribute('aria-hidden','true');
  trend.append(caption,curve);
  box.append(trend);
 }
 return box;
}
function visibleReadings(signals,sourceCounts,devices){
 const cards=[],chosen=new Map();
 let shared=false;
 for(const alias of signals){
  if(alias.exact&&!visibleSourceCards.has(alias.id))continue;
  const signal=resolveOverviewReading(alias,devices);
  const valid=signal.quality!=='STALE'&&signal.valid&&Number.isFinite(signal.value);
  if(valid||signal.quality==='STALE'||alias.exact||dashboardCardSources.has(alias.id)||
    dashboardCardOrder.includes(signal.id)||sourceCounts.has(alias.id))seenOverviewSignals.add(signal.id);
  if(!seenOverviewSignals.has(signal.id)||hiddenOverviewSignals.has(signal.id))continue;
  const key=signal.source?seriesKey({source:signal.source,signal:signal.quantity||signal.id}):null;
  const card={signal,valid,key,wide:wideOverviewSignals.has(signal.id)};
  // An automatic card can follow the same physical reading that the user pinned.
  // Keep the first position, the exact sample and label, and either width request.
  if(key&&visibleSourceCards.has(key)){
   const first=chosen.get(key);
   if(first){
    if(alias.exact){first.signal=signal;first.valid=valid;}
    first.wide=first.wide||card.wide;
    shared=true;
    continue;
   }
   chosen.set(key,card);
  }
  cards.push(card);
 }
 el('sharedCardHint').hidden=!shared;
 return cards;
}
function renderReadingCards(d){
 const cards=el('signals');
 const {signals,sourceCounts,hasSources}=overviewReadings(d);
 const devices=new Map(d.devices.filter(device=>device.source).map(device=>[device.source,device]));
 const focusedSeries=cards.contains(document.activeElement)?document.activeElement.dataset.series:undefined;
 const trendVisible=!hiddenOverviewSignals.has('widget.metrics')&&!hiddenOverviewSignals.has('widget.trends');
 const historyByKey=liveHistoryByKey();
 let index=0,focusTarget;
 for(const {signal,valid,key,wide} of visibleReadings(signals,sourceCounts,devices)){
  const title=signal.label||uiSignal(signal.id);
  const origin=overviewOrigin(signal,valid,sourceCounts,d.virtual_climate);
  // Values and target comparisons change independently of the card structure.
  const shape=JSON.stringify([d.cube_id,d.boot_session_id,uiLanguage,signal.id,key,title,origin,signal.unit,
   !!valid,signal.quality==='STALE',trendVisible]);
  const previous=cards.children[index++];
  let box=previous;
  if(previous?.cardShape!==shape){
   box=makeReadingCard(title,signal,key,origin,valid,trendVisible);
   box.cardShape=shape;
   if(previous)previous.replaceWith(box);
   else if(cards.childElementCount)cards.append(box);
   else cards.replaceChildren(box);
  }
  const style=wide?'card card-wide':'card';
  if(box.className!==style)box.className=style;
  if(valid){
   const text=signal.value.toLocaleString(eventLanguages[uiLanguage].locale,{maximumFractionDigits:1});
   if(box.metricText.data!==text)box.metricText.data=text;
   if(box.targetLabel&&box.targetLabel.dataset.value!==String(signal.value))box.targetLabel.dataset.value=signal.value;
  }
  if(box.historyLink){
   box.historyLink.hidden=!historyByKey.has(key);
   if(!box.historyLink.hidden&&key===focusedSeries)focusTarget=box.historyLink;
  }
 }
 while(cards.childElementCount>index)cards.lastElementChild.remove();
 if(!index){
  const message=uiText(seenOverviewSignals.size||hasSources?'noCards':'noReadings');
  if(cards.textContent!==message)cards.textContent=message;
 }
 updateCardTrends(historyByKey);
 el('moreSignals').hidden=index<=4;
 updateCardTargets();
 if(focusTarget&&focusTarget!==document.activeElement)focusTarget.focus({preventScroll:true});
 renderDashboardChoices(signals,d.devices);
}
