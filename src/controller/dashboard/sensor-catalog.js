// The current Core owns built-in drivers and reserved addresses. The browser
// adds labels and portable profile presets. The physical signal contract
// supplies units and bounds. No address alone identifies a particular chip.
const driverInfo={
 SHT4x:{maker:'Sensirion',alias:'SHT41',reference:true},SCD41:{maker:'Sensirion',reference:true},
 AHT20:{maker:'ASAIR'},BMP280:{maker:'Bosch'},BME280:{maker:'Bosch'},
 VEML7700:{maker:'Vishay'},LTR390:{maker:'Lite-On'},VL53L0X:{maker:'STMicroelectronics'}
};
const signalAliases={'light.lux':'Licht Lux Beleuchtung','distance.mm':'ToF Abstand Distanz Entfernung distance',
 'climate.humidity_pct':'Luftfeuchte Luftfeuchtigkeit','climate.co2_ppm':'CO₂ Kohlendioxid'};
const sensorProfileLibrary=[
 {model:'BH1750',maker:'ROHM',protocol:'bh1750',signal:'light.lux',addresses:[0x23,0x5C]},
 {model:'TMP102',maker:'Texas Instruments',protocol:'tmp102',signal:'climate.temperature_c',addresses:[0x48,0x49,0x4A,0x4B]},
 {model:'MCP9808',maker:'Microchip',protocol:'mcp9808',signal:'climate.temperature_c',
  addresses:[0x18,0x19,0x1A,0x1B,0x1C,0x1D,0x1E,0x1F]},
 {model:'LM75B',maker:'NXP',protocol:'register',signal:'climate.temperature_c',
  addresses:[0x48,0x49,0x4A,0x4B,0x4C,0x4D,0x4E,0x4F],defaultAddress:0x4F,
  decoder:{register:0,bytes:2,signed:true,endian:'be',shift:5,scale:0.125,offset:0}}
];
function sensorMetadata(model){
 return Object.hasOwn(driverInfo,model)?driverInfo[model]:sensorProfilePreset(model)||{};
}
function makerOf(model){return sensorMetadata(model).maker||'';}
function sensorModelTitle(model){
 const alias=sensorMetadata(model).alias;
 return alias?model+' ('+alias+')':model;
}
function sensorSearchText(model,signals,extra=[]){
 return guideIndex([sensorModelTitle(model),makerOf(model),...signals.map(uiSignal),...signals,
  ...signals.map(s=>signalAliases[s]),...extra].join(' '));
}
function sensorLimits(model,signal){return ruleLimits(model,signal)||physicalSignals[signal];}
function modelMatches(model,input){
 return model.toLowerCase()===input||sensorMetadata(model).alias?.toLowerCase()===input;
}
function matchingDriver(model,models=driverDraft?.models||[]){
 const lower=model.toLowerCase();
 return models.find(item=>modelMatches(item.model,lower));
}
function builtInModel(model){
 const lower=model.toLowerCase();
 return Object.keys(driverKit.models).some(name=>modelMatches(name,lower));
}
function driverAddressIssue(address,models=driverDraft?.models||[]){
 if(!Number.isInteger(address)||address<8||address>119)return uiText('driverAddressError');
 const hex=sensorAddress(address),reserved=driverKit.reserved[address];
 if(reserved)return uiFormat('driverReserved',{address:hex,
  owner:reserved==='I²C multiplexer'?uiText('driverMultiplexer'):reserved});
 const owners=new Set(models.filter(d=>d.addresses.includes(hex)).map(d=>d.model));
 for(const [name,addresses] of Object.entries(driverKit.models))if(addresses.includes(address))owners.add(name);
 return owners.size?uiFormat('driverOccupied',{address:hex,owner:[...owners].join(', ')}):'';
}
function driverNameTaken(name){
 const lower=name.toLowerCase();
 return driverKit.blocked.includes(lower)||builtInModel(name);
}
function sensorProfilePreset(model){
 return sensorProfileLibrary.find(p=>p.model.toLowerCase()===model?.toLowerCase());
}
function profileTemplate(p,address){
 return p?{version:1,model:p.model,protocol:p.protocol,signal:p.signal,address:address??p.defaultAddress??p.addresses[0],...p.decoder}:
  {version:1,model:el('driverModel').value.trim(),protocol:'register',signal:'climate.temperature_c',
   address,register:0,bytes:2,signed:false,endian:'be',shift:0,scale:1,offset:0};
}
function profileAddresses(p){
 return p.addresses.length>2?sensorAddress(p.addresses[0])+'–'+sensorAddress(p.addresses.at(-1)):
  p.addresses.map(sensorAddress).join(' / ');
}
function sensorProfileIssue(p,models=driverDraft?.models||[]){
 const bad=uiText('spFileError');
 if(!p||p.version!==1||typeof p.model!=='string'||typeof p.signal!=='string'||
    !Object.hasOwn(physicalSignals,p.signal))return bad;
 if(!/^[A-Za-z][A-Za-z0-9]{0,27}$/.test(p.model))return uiText('driverModelError');
 const preset=sensorProfilePreset(p.model);
 if(p.protocol!=='register'){
  if(Object.keys(p).length!==5||preset?.model!==p.model||p.protocol!==preset.protocol||
    p.signal!==preset.signal)return bad;
  if(!preset.addresses.includes(p.address))
   return uiFormat('spAddressError',{model:p.model,addresses:profileAddresses(preset)});
 }else{
  // A register preset is a suggestion. Previously saved addresses, units
  // and calibration settings remain editable, just as on the Core.
  if((preset&&preset.protocol!=='register')||matchingDriver(p.model,models)||builtInModel(p.model))return uiText('driverTaken');
  if(Object.keys(p).length!==12||typeof p.signed!=='boolean'||!['le','be'].includes(p.endian))return bad;
  if(![1,2].includes(p.bytes)||!Number.isInteger(p.register)||p.register<0||p.register>255||
    !Number.isInteger(p.shift)||p.shift<0||p.shift>=8*p.bytes)return uiText('spRegisterError');
  if(!Number.isFinite(p.scale)||!Number.isFinite(p.offset)||!Math.fround(p.scale)||
    (p.offset!==0&&!Math.fround(p.offset))||
    Math.abs(p.scale)>1e6||Math.abs(p.offset)>1e6)return uiText('spNumberError');
 }
 return driverAddressIssue(p.address,models);
}
// A named copy of a preset is one technical choice. Preserve its title,
// and keep genuinely different calibration/decoder settings distinct.
function profileSuggestions(address,templates){
 const result=[];
 function offer(profile,name,description,personal=false){
  if(sensorProfileIssue(profile)||result.some(entry=>sameSensorProfile(entry.profile,profile)))return;
  result.push({profile,name,description,personal});
 }
 for(const t of templates)if(t.profile.address===address)
  offer(t.profile,t.name,[t.profile.model,t.maker,t.note].filter(Boolean).join(' · '),true);
 for(const preset of sensorProfileLibrary)if(preset.addresses.includes(address))
  offer(profileTemplate(preset,address),preset.model,preset.maker);
 return result;
}
