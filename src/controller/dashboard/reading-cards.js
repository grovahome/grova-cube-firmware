// Count every physical reading for source attribution. Only the layout
// editor needs a card description for readings that were never pinned.
function overviewReadings(d,editing){
 const positions=new Map((dashboardCardOrder.length?dashboardCardOrder:['climate.temperature_c','climate.humidity_pct','climate.co2_ppm','light.lux']).map((id,index)=>[id,index]));
 const signals=[...d.signals],sourceCounts=new Map(),devices=new Map();
 const missing=new Set(visibleSourceCards);
 for(const device of d.devices){
  const source=device.source;
  if(!source)continue;
  devices.set(source,device);
  for(const reading of device.signals||[]){
   const quantity=reading.id;
   sourceCounts.set(quantity,(sourceCounts.get(quantity)||0)+1);
   if(!editing&&!missing.size)continue;
   const id=seriesKey({source,signal:quantity});
   const pinned=missing.delete(id);
   if(editing||pinned)signals.push({...reading,source,quantity,id,exact:true,label:physicalCardLabel(quantity,source)});
  }
 }
 const external=mqttSensorSignals(d);
 for(const input of external)missing.delete(input.id);
 for(const id of missing){
  if(id.startsWith('virtual/'))continue;
  const [source,quantity]=id.split('|');
  if(!source||!quantity)continue;
  const group=source.startsWith('mqtt/')?external:signals;
  group.push({id,source,quantity,exact:true,valid:false,label:physicalCardLabel(quantity,source)});
 }
 signals.push(...external);
 let hasSources=!!(sourceCounts.size||external.length);
 for(const {source,name,signals:readings} of d.virtual_sensors?.items||[]){
  if(!readings?.length)continue;
  hasSources=true;
  if(!editing&&!visibleSourceCards.size)continue;
  for(const reading of readings){
   const quantity=reading.id,id=seriesKey({source,signal:quantity});
   if(editing||visibleSourceCards.has(id))signals.push({...reading,source,quantity,id,exact:true,
    valid:reading.quality==='OK',label:name+' · '+uiSignal(quantity)});
  }
 }
 signals.sort((a,b)=>(positions.get(a.id)??Infinity)-(positions.get(b.id)??Infinity));
 return {signals,sourceCounts,devices,hasSources};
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
 const editing=el('dashboardSettings').open;
 const {signals,sourceCounts,devices,hasSources}=overviewReadings(d,editing);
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
 updateWidgetVisibility();
 el('editLayout').hidden=!signals.length&&!overviewWidgets.length;
 if(editing)renderDashboardChoices(signals,d.devices);
}
