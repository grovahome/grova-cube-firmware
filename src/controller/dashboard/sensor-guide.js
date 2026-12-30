// Driver support comes from the Core's catalogue. Only the latest status can
// tell us which of these drivers has actually identified a connected chip.
let sensorGuideRequest=null;
function gateSensorGuide(fresh){
 const panel=el('sensorGuide');
 panel.lang=uiLanguage;
 if(!panel.open||!fresh||!state?.cube_id||!state.boot_session_id){
  sensorGuideRequest=null;
  if(panel.open)renderSensorGuide();
  return;
 }
 if(currentView!=='sensors')return;
 const request=sensorGuideRequest;
 if(request?.cube!==state.cube_id||request.boot!==state.boot_session_id)loadSensorGuide();
 else renderSensorGuide();
}
async function fetchSensorModels({cube,boot}){
 const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
 if(!response.ok||data?.version!==1||data.cube_id!==cube||data.boot_session_id!==boot||
  !Array.isArray(data.i2c_drivers)||!data.i2c_drivers.length)throw Error();
 const models=new Map(),seen=new Set();
 for(const {model,address,signals} of data.i2c_drivers){
  if(typeof model!=='string'||!/^[A-Za-z0-9]{1,28}$/.test(model)||!Number.isInteger(address)||
   address<8||address>119||!Array.isArray(signals)||!signals.length||
   signals.some(s=>typeof s!=='string'||!s))throw Error();
  const identity=model+'@'+address;
  if(seen.has(identity))throw Error();
  seen.add(identity);
  const key=JSON.stringify([model,signals]);
  if(!models.has(key))models.set(key,{model,signals,addresses:[]});
  models.get(key).addresses.push(sensorAddress(address));
 }
 return [...models.values()];
}
async function loadSensorGuide(){
 if(!freshSetupStatus()||!el('sensorGuide').open)return;
 const request={cube:state.cube_id,boot:state.boot_session_id};
 sensorGuideRequest=request;
 renderSensorGuide();
 try{
  request.models=await fetchSensorModels(request);
 }catch{request.failed=true;}
 if(sensorGuideRequest!==request)return;
 if(!freshSetupStatus()||request.cube!==state.cube_id||request.boot!==state.boot_session_id)
  return gateSensorGuide(freshSetupStatus());
 renderSensorGuide();
}
function guideWords(text){
 return settingsWords(text).replace(/[₂²]/g,'2').trim();
}
function guideIndex(text){
 // Also accept both "sud" and "sued" for a name like "Süd".
 const alias=text.replace(/([äöü])/gi,'$1e');
 return guideWords(alias===text?text:text+' '+alias);
}
function sensorSearchQuery(value){
 return guideWords(value).replace(/\b(?:i2c\s*)?(?:anschluss|port|ch)\s*(\d+)\b/g,'ch$1');
}
function sensorModelTitle(model){
 return model==='SHT4x'?'SHT4x (SHT41)':model;
}
// Always match a name, port and address on the same device. A digit in a
// model name must never be mistaken for a port.
function sensorMatches(words,text,address,device){
 const hex=address.toLowerCase();
 return words.every(word=>{
  if(/^ch\d+$/.test(word))return device&&word==='ch'+device.channel;
  if(hex.includes(word))return true;
  return !word.startsWith('0x')&&(text.includes(word)||device?.location.includes(word));
 });
}
function sensorGuideSources(){
 const models=new Map();
 for(const sensor of state.devices){
  const {type,source,channel,address}=sensor;
  // BME280 and BMP280 share addresses. An ACK or a remembered card alone
  // is insufficient, even when the model looks plausible.
  if(!sensor.ready||!sensorIdentityMatches(sensor))continue;
  const hex=sensorAddress(address),port=sourceWithName(source,sensorPort(sensor));
  const label=port+' · '+hex+' · '+uiText(sensorStatus(sensor));
  if(!models.has(type))models.set(type,[]);
  const signals=(sensor.signals||[]).map(s=>s.id).filter(id=>Object.hasOwn(physicalSignals,id));
  models.get(type).push({source,address:hex,channel,location:guideIndex(port),label,signals});
 }
 return models;
}
// Supplement the search with live profiles only. Keep the driver catalogue
// separate, since its addresses are reserved across every port.
function liveProfileSource(model,d){
 return !Object.hasOwn(driverKit.models,model)&&profilePort(d.channel)&&d.signals.length===1;
}
function guideModels(models,devices){
 const profiles=new Map();
 for(const [model,sources] of devices){
  if(models.some(m=>m.model===model))continue;
  for(const d of sources){
   if(!liveProfileSource(model,d))continue;
   const key=JSON.stringify([model,d.signals]);
   if(!profiles.has(key))profiles.set(key,{model,signals:d.signals,addresses:[],sources:[]});
   const entry=profiles.get(key);
   if(!entry.addresses.includes(d.address))entry.addresses.push(d.address);
   entry.sources.push(d);
  }
 }
 return [...models,...profiles.values()];
}
function renderSensorGuide(){
 if(!freshSetupStatus())sensorGuideRequest=null;
 const request=sensorGuideRequest,list=el('driverMatches'),status=el('driverStatus');
 const query=sensorSearchQuery(el('driverSearch').value);
 const devices=request?.models?sensorGuideSources():new Map();
 // Ignore ordinary changes in values and ages. Preserve keyboard focus if
 // a sensor changes status or disappears while the guide is open.
 const signature=JSON.stringify([uiLanguage,dashboardRole,query,!!request?.models,request?.failed,[...devices]]);
 if(request&&request.signature===signature)return;
 if(request)request.signature=signature;
 const focused=list.contains(document.activeElement)?document.activeElement.dataset.guideSource:null;
 list.replaceChildren();
 el('driverCreate').hidden=el('driverGateway').hidden=true;
 el('driverRetry').hidden=!request?.failed;
 status.hidden=false;
 if(!request?.models){
  status.textContent=uiText(!request?'redOffline':request.failed?'refMissing':'guideLoading');
  if(focused)el('driverSearch').focus({preventScroll:true});
  return;
 }
 const words=query.split(/\s+/);
 let restore;
 for(const {model,signals,addresses,sources} of guideModels(request.models,devices)){
  const title=sensorModelTitle(model);
  const readings=signals.map(uiSignal).join(' · ');
  const text=guideIndex([title,readings,...signals].join(' '));
  const matchesQuery=(address,device)=>sensorMatches(words,text,address,device);
  const detected=(sources||devices.get(model)||[]).filter(d=>addresses.includes(d.address)&&matchesQuery(d.address,d));
  const matches=addresses.filter(address=>matchesQuery(address)||detected.some(d=>d.address===address));
  if(!matches.length)continue;
  const entry=row(list,title+' · '+matches.join(' / '),readings);
  if(!detected.length)continue;
  const actions=document.createElement('span');
  actions.className='actions';
  entry.lastElementChild.append(actions);
  for(const {source,label} of detected){
   const link=button(actions,label,()=>{
    if(sensorGuideRequest===request&&freshSetupStatus()&&link.isConnected)openSensor(source);
   });
   link.type='button';
   link.dataset.guideSource=source;
   link.setAttribute('aria-label',model+' · '+label);
   if(source===focused)restore=link;
  }
 }
 if(focused)(restore||el('driverSearch')).focus({preventScroll:true});
 status.hidden=!!list.childElementCount;
 if(!status.hidden){
  status.textContent=uiText('guideEmpty');
  el('driverCreate').hidden=false;
  el('driverGateway').hidden=!!dashboardRole;
 }
}
