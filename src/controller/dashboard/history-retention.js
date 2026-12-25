
let retentionScope='';
let meterContext='',meterSelection='';
function meterMilli(id){
 const text=el(id).value.trim().replace(',','.');
 if(!/^\d{1,7}(?:\.\d{1,3})?$/.test(text))return 0;
 const n=Math.round(Number(text)*1000);
 return isUint32(n)?n:0;
}
function changeMeterUnit(){
 el('meterRate').value=el('meterLimit').value='';
 gateUsageMeters();
}
function validMeterEstimate(row,load){
 if(!validMeterWindow(row)||!Number.isFinite(row.estimated)||row.estimated<0||!load||
    !['Wh','mL'].includes(row.unit)||row.unit==='mL'&&load.profile!=='pump'||
    ![row.rate_milli,row.threshold_milli].every(n=>isUint32(n)&&n>0))return false;
 const interval=row.unit==='mL'?1000:3600000;
 const amount=row.on_ms/interval*(row.rate_milli/1000);
 // Compare the integer inputs exactly, even when the scaled Wh limit exceeds 2^53.
 const reached=BigInt(row.on_ms)*BigInt(row.rate_milli)>=BigInt(row.threshold_milli)*BigInt(interval);
 return row.threshold_reached===reached&&Math.abs(row.estimated-amount)<=1e-8*amount;
}
function gateUsageMeters(){
 const t=periodText;
 const m=state?.usage_meters,selector=el('meterOutput'),label=el('meterStatus');
 const available=m?.settings_ok===true&&Array.isArray(m.items)&&m.items.length<=3&&
  m.items.every((item,i,items)=>['OUT5_1','OUT12_1','OUT12_2'].includes(item?.output)&&
   items.findIndex(other=>other?.output===item.output)===i);
 const equipment=(state?.equipment||[]).filter(d=>['OUT5_1','OUT12_1','OUT12_2'].includes(d.output));
 const ports=available?[...new Set([...equipment,...m.items].map(d=>d.output))]:[];
 el('usageMeters').hidden=!m||available&&!ports.length;
 const context=JSON.stringify([state?.cube_id,state?.boot_session_id,state?.equipment_revision,m?.revision,ports]);
 if(context!==meterContext){
  meterContext=context;
  const before=selector.value;
  selector.replaceChildren();
  for(const port of ports){
   const option=document.createElement('option');
   option.value=port;
   selector.append(option);
  }
  if(ports.includes(before))selector.value=before;
  meterSelection='';
 }
 for(const option of selector.options){
  const name=equipment.find(d=>d.output===option.value)?.name||t('meterUnassigned');
  const text=option.value+' · '+name;
  if(option.textContent!==text)option.textContent=text;
 }
 const port=selector.value,row=available&&m.items.find(item=>item.output===port);
 const load=equipment.find(d=>d.output===port);
 if(port!==meterSelection){
  meterSelection=port;
  el('meterRate').value=el('meterLimit').value='';
  el('meterUnit').value=load?.profile==='pump'?'mL':'Wh';
 }
 const flow=el('meterUnit').value==='mL';
 el('meterUnit').options[1].disabled=load?.profile!=='pump';
 el('meterRateLabel').textContent=t(flow?'meterRate':'meterPower');
 el('meterLimitLabel').textContent=t('meterAlert')+(flow?'mL':'Wh');
 const ok=available&&!!port&&connected&&!coreChanged&&!busy&&confirmedPause(state)&&!!state.boot_session_id&&
  isUint32(m.revision)&&m.revision!==0xffffffff&&isUint32(state.equipment_revision);
 const estimate=validMeterEstimate(row,load);
 const counting=estimate&&row.state==='counting',saved=estimate&&row.state==='saved';
 el('meterSetup').hidden=!!row||!load;
 el('meterStart').hidden=!!row||!load;
 el('meterStart').disabled=!ok||!!row||!load||flow&&load.profile!=='pump'||!meterMilli('meterRate')||!meterMilli('meterLimit');
 el('meterResume').hidden=!saved;el('meterResume').disabled=!ok||!saved;
 el('meterSave').hidden=!counting;
 el('meterSave').disabled=!ok||!counting||row.on_ms===row.saved_on_ms&&row.starts===row.saved_starts;
 el('meterClear').hidden=!row;el('meterClear').disabled=!ok||!row;
 if(!connected)label.textContent=t('offline');
 else if(!available)label.textContent=t('meterUnreadable');
 else if(!row)label.textContent=t('meterInput');
 else if(!saved&&!counting)label.textContent=t('meterLocked');
 else{
  const number=x=>x.toLocaleString(eventLanguages[periodLanguage].locale,{maximumFractionDigits:3});
  label.textContent=t(saved?'meterSaved':'meterActive')+' · '+number(row.on_ms/1000)+' s · '+
   number(row.starts)+t('meterAmount')+number(row.estimated)+' '+row.unit+t('meterAt')+number(row.rate_milli/1000)+
   (row.unit==='Wh'?' W':' mL/s')+' · '+t('meterAlert')+number(row.threshold_milli/1000)+' '+row.unit+
   (row.threshold_reached?t('meterReached'):'');
 }
}
function meterCommand(action){
 gateUsageMeters();
 const buttons={start:'meterStart',resume:'meterResume',save:'meterSave',clear:'meterClear'};
 if(el(buttons[action]).disabled)return;
 const output=el('meterOutput').value;
 const request={cmd:'usage_meter',action,output,boot_session_id:state.boot_session_id,confirm:true,
  expected_revision:state.usage_meters.revision,expected_equipment_revision:state.equipment_revision};
 if(action==='start')Object.assign(request,{unit:el('meterUnit').value,rate_milli:meterMilli('meterRate'),
  threshold_milli:meterMilli('meterLimit')});
 if(confirm(output+' · '+el(buttons[action]).textContent+periodText('meterConfirm')))return send(request);
}
function gateHistoryRetention(){
 const policy=state?.history_retention,panel=el('historyRetention'),picker=el('retentionLimit');
 const save=el('saveRetention'),status=el('retentionStatus');
 panel.hidden=!policy;
 save.disabled=true;
 picker.disabled=true;
 if(!policy)return;
 const scope=JSON.stringify([state.cube_id,state.boot_session_id,policy.limit,policy.daily,policy.weekly,policy.monthly]);
 if(scope!==retentionScope){
  retentionScope=scope;
  picker.value=policy.limit;
  for(const option of el('trendRange').options){
   if(Object.hasOwn(trendTiers,option.value))option.disabled=policy[option.value]!==true;
  }
  for(const button of el('trendPeriods').children){
   button.disabled=button.dataset.range!=='60'&&policy[button.dataset.range]!==true;
  }
  if(trendHistoryTier()&&policy[trendHistoryTier()]!==true){
   el('trendRange').value='60';
   changeTrendRange();
  }
 }
 const saved=[...picker.options].find(option=>option.value===policy.limit);
 const available=[...picker.options].filter(option=>policy[option.value]===true&&option.value!=='live').map(option=>option.textContent.split(' · ')[0]);
 status.textContent=!connected?periodText('offline'):!saved||!policy.settings_ok?
  periodText('retentionUnknown'):periodText('retentionStored')+saved.textContent+
  periodText('retentionAvailable')+(available.join(', ')||periodText('retentionNone'))+'.';
 picker.disabled=coreChanged||!connected||busy||!state.boot_session_id;
 save.disabled=picker.disabled||!confirmedPause(state)||!picker.value||picker.value===policy.limit;
}
async function saveHistoryRetention(){
 gateHistoryRetention();
 if(el('saveRetention').disabled)return;
 const limit=el('retentionLimit').value,expected_limit=state.history_retention.limit,boot_session_id=state.boot_session_id;
 if(!confirm(periodText('retentionConfirm')))return;
 await send({cmd:'set_history_retention',expected_limit,limit,boot_session_id,confirm:true});
}
function bucketHistoryPath(tier=trendHistoryTier()){
 return '/api/v1/history/'+(['weekly','monthly'].includes(tier)?tier:'daily');
}
function downloadHistoryCsv(buckets){
 const rows=[['uptime_ms','epoch_s','captures','valid','minimum','maximum','mean']];
 for(const bucket of buckets){
  rows.push(rows[0].map(key=>key==='epoch_s'&&bucket.time_consistent!==true?'':Number.isFinite(bucket[key])?bucket[key]:''));
 }
 downloadCsv(rows,'grova-verlauf-'+trendHistoryTier()+'.csv');
}
function downloadCsv(rows,filename){
 const field=value=>typeof value==='string'&&/[,"\r\n]/.test(value)?'"'+value.replaceAll('"','""')+'"':value;
 const csv=rows.map(row=>row.map(field).join(',')).join('\r\n')+'\r\n';
 const url=URL.createObjectURL(new Blob([csv],{type:'text/csv;charset=utf-8'}));
 const link=document.createElement('a');
 link.href=url;
 link.download=filename;
 document.body.append(link);
 link.click();
 link.remove();
 setTimeout(()=>URL.revokeObjectURL(url),1000);
}
