// The Core checks isolated spikes only across five consecutive valid samples.
// Only a full, gap-free window can support a note about unchanged readings.
function sensorHealthNotes(data){
 const {samples_valid:valid,samples_expected:expected,spikes,unit}=data;
 const notes=[uiFormat('healthCoverage',{valid,expected})];
 if(!data.complete_window)notes.push(uiText('healthStarting'));
 else if(valid<expected||spikes.checked<expected-4)notes.push(uiText('healthGaps'));
 if(spikes.count){
  const {value,baseline}=spikes.latest;
  notes.push(uiFormat('healthSpikes',{count:spikes.count,value:uiMeasure(value,unit),baseline:uiMeasure(baseline,unit)}));
 }else if(!spikes.checked)notes.push(uiText('healthShort'));
 else if(data.complete_window&&valid===expected&&spikes.checked===expected-4&&
         Number.isFinite(data.minimum)&&data.minimum===data.maximum&&data.standard_deviation===0)
  notes.push(uiFormat('healthFlat',{value:uiMeasure(data.minimum,unit)}));
 else notes.push(uiText('healthQuiet'));
 return notes;
}
let sensorHealthUpdate=null;
function gateSensorHealth(){
 sensorHealthUpdate?.();
}
function openSensorHealth(source,signal){
 if(sensorHealthUpdate||!assistantReading(source,signal)||!state.cube_id||!state.boot_session_id)return;
 const {unit,band}=physicalSignals[signal],cube=state.cube_id,boot=state.boot_session_id;
 const query=new URLSearchParams({source,signal,minutes:'15',identity:'1',spike_delta:band});
 const dialog=document.createElement('dialog'),title=document.createElement('h3'),label=document.createElement('small');
 const result=document.createElement('div'),actions=document.createElement('div');
 dialog.className='sensor-health';dialog.lang=uiLanguage;
 title.id='sensorHealthTitle';title.textContent=uiText('healthTitle');
 dialog.setAttribute('aria-labelledby',title.id);
 label.textContent=uiSignal(signal)+' · '+displaySignalSource(source,signal);
 result.setAttribute('role','status');
 actions.className='actions';
 const reload=button(actions,uiText('refReload'),load);
 button(actions,uiText('healthClose'),()=>dialog.close()).autofocus=true;
 dialog.append(title,label,result,actions);
 document.body.append(dialog);
 let updated=-Infinity;
 function current(){
  return dialog.open&&['overview','sensors'].includes(currentView)&&state?.cube_id===cube&&
   state.boot_session_id===boot&&!!assistantReading(source,signal);
 }
 async function load(){
  if(!current()||reload.getAttribute('aria-disabled')==='true')return;
  reload.setAttribute('aria-disabled','true');
  result.setAttribute('aria-busy','true');
  result.textContent=uiText('healthLoading');
  let reply;
  try{reply=await readHistory('sensorHealth','/api/v1/history/summary?'+query,current);}catch{}
  if(!current()){dialog.close();return;}
  updated=performance.now();
  reload.removeAttribute('aria-disabled');
  result.removeAttribute('aria-busy');
  const data=reply?.data;
  if(!reply?.response.ok||!data?.capture||!data.current||typeof data.complete_window!=='boolean'||
     !validAnalysisResponse(data,{source,signal,unit},query)){
   result.textContent=uiText('healthUnavailable');return;
  }
  result.replaceChildren(...sensorHealthNotes(data).map(text=>{
   const note=document.createElement('p');note.textContent=text;return note;
  }));
 }
 sensorHealthUpdate=()=>{
  if(!current())dialog.close();
  else if(performance.now()-updated>=30000)load();
 };
 dialog.onclose=()=>{sensorHealthUpdate=null;dialog.remove();};
 dialog.showModal();
 load();
}
