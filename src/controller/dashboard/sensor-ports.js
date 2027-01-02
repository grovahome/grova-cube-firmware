// Port assignments are observations. The Core cannot rule out an unsupported chip.
function renderSensorPorts(d,missing){
 const panel=el('sensorPorts'),grid=el('sensorPortGrid');
 if(!panel.open)return;
 const mux=d.i2c_root_scan?.mux_state;
 const available=mux?mux==='available':d.mux_present===true;
 const ports=available?Array.from({length:8},()=>[]):[];
 function add(sensor,status){
  const {channel,source,type,address}=sensor;
  if(!Number.isInteger(channel)||!ports[channel])return; // System bus has its own cards.
  const label=source?sourceWithName(source,type+' · '+sensorAddress(address)):'';
  ports[channel].push({source,label,status});
 }
 for(const sensor of d.devices)add(sensor,sensorStatus(sensor));
 for(const s of soilDevices(d))if(ports[s.channel])ports[s.channel].push({label:'Soil · FDC1004',status:'soilRaw'});
 for(const sensor of missing.values())add(sensor,rememberedPhysicalSensors.has(sensor.source)?'removedSensor':'configuredOnly');
 // Leave the buttons in place through ordinary reading and age updates.
 const signature=JSON.stringify([uiLanguage,ports]);
 if(grid.dataset.signature===signature)return;
 grid.dataset.signature=signature;
 const focused=document.activeElement.dataset.portSource;
 el('sensorPortHint').textContent=uiText(available?'sensorPortHelp':'sensorPortsUnavailable');
 grid.replaceChildren();
 let restore;
 for(const [channel,items] of ports.entries()){
  const group=document.createElement('div'),heading=document.createElement('strong');
  heading.textContent=sensorPort({channel});group.append(heading);grid.append(group);
  if(!items.length)items.push({status:'sensorPortEmpty'});
  for(const {source,label,status} of items){
   const note=document.createElement('small');note.textContent=uiText(status);
   if(!source){if(label)note.textContent=label+' · '+note.textContent;group.append(note);continue;}
   const link=button(group,label,()=>{if(freshSetupStatus())openSensor(source);});
   link.type='button';link.dataset.portSource=source;
   link.setAttribute('aria-label',[heading.textContent,label,note.textContent].join(' · '));
   link.append(note);
   if(source===focused)restore=link;
  }
 }
 if(focused)(restore||panel.querySelector('summary')).focus({preventScroll:true});
}
