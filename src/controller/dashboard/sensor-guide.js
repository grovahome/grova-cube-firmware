// The list describes drivers compiled into this Core, independent of the live inventory.
let sensorGuideRequest=null;
function gateSensorGuide(fresh){
 const panel=el('sensorGuide');
 panel.lang=uiLanguage;
 if(!panel.open||!fresh||!state?.cube_id||!state.boot_session_id){
  sensorGuideRequest=null;
  if(panel.open)renderSensorGuide();
  return;
 }
 const request=sensorGuideRequest;
 if(request?.cube!==state.cube_id||request.boot!==state.boot_session_id)loadSensorGuide();
 else if(request.language!==uiLanguage||request.role!==dashboardRole)renderSensorGuide();
}
async function loadSensorGuide(){
 if(!freshSetupStatus()||!el('sensorGuide').open)return;
 const request={cube:state.cube_id,boot:state.boot_session_id};
 sensorGuideRequest=request;
 renderSensorGuide();
 try{
  const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
  if(sensorGuideRequest!==request)return;
  if(!response.ok||data?.version!==1||data.cube_id!==request.cube||data.boot_session_id!==request.boot||
   !Array.isArray(data.i2c_drivers)||!data.i2c_drivers.length)throw Error();
  const models=new Map();
  for(const {model,address,signals} of data.i2c_drivers){
   if(typeof model!=='string'||!/^[A-Za-z0-9]{1,28}$/.test(model)||!Number.isInteger(address)||
    address<8||address>119||!Array.isArray(signals)||!signals.length||
    signals.some(s=>typeof s!=='string'||!s))throw Error();
   const key=JSON.stringify([model,signals]);
   if(!models.has(key))models.set(key,{model,signals,addresses:[]});
   models.get(key).addresses.push('0x'+address.toString(16).toUpperCase());
  }
  request.models=[...models.values()];
 }catch{request.failed=true;}
 if(sensorGuideRequest!==request)return;
 if(!freshSetupStatus()||request.cube!==state.cube_id||request.boot!==state.boot_session_id)
  return gateSensorGuide(freshSetupStatus());
 renderSensorGuide();
}
function renderSensorGuide(){
 const request=sensorGuideRequest,list=el('driverMatches'),status=el('driverStatus');
 list.replaceChildren();
 el('driverGateway').hidden=true;
 el('driverRetry').hidden=!request?.failed;
 status.hidden=false;
 if(!request){status.textContent=uiText('redOffline');return;}
 request.language=uiLanguage;
 request.role=dashboardRole;
 if(!request.models){
  status.textContent=uiText(request.failed?'refMissing':'guideLoading');
  return;
 }
 const normalize=text=>text.toLowerCase().replaceAll('₂','2').trim();
 const query=normalize(el('driverSearch').value);
 for(const {model,signals,addresses} of request.models){
  const title=model==='SHT4x'?'SHT4x (SHT41)':model;
  const readings=signals.map(uiSignal).join(' · ');
  const ports=addresses.join(' / ');
  if(query&&!normalize([title,readings,ports,...signals].join(' ')).includes(query))continue;
  row(list,title+' · '+ports,readings);
 }
 status.hidden=!!list.childElementCount;
 if(!status.hidden){
  status.textContent=uiText('guideEmpty');
  el('driverGateway').hidden=!!dashboardRole;
 }
}
