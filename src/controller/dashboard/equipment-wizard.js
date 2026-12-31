
const setupTasks={
 pump:{title:'edPump',profiles:['pump']},
 light:{title:'edLight',profiles:['light_switch','light_0_10v','light_pwm_12v']},
 fan:{title:'edFan',profiles:['fan_switch','fan_0_10v','fan_pwm']},
 valve:{title:'edValve',profiles:['valve_pulse']}
};
const setupControls={
 light_switch:'wSwitched',fan_switch:'wSwitched',light_0_10v:'wAnalog',fan_0_10v:'wAnalog',
 fan_pwm:'wPwmControl',light_pwm_12v:'edLedPwm'
};
function supportsProfile(profile,port){
 return profile.connection==='led_pwm_12v'?
  port.kind==='dc_switch'&&port.supply_voltage===12&&port.led_pwm_12v===true:profile.connection===port.kind;
}
function setupProfile(id){
 return state.device_catalog.find(p=>p.id===id);
}
function supportedTasks(task){
 return setupTasks[task].profiles.filter(id=>!wizard?.sensorDraft||id!=='light_pwm_12v').filter(id=>id==='fan_pwm'?state.fan_ports?.length===2:
  setupProfile(id)&&orderedPorts(state).some(port=>supportsProfile(setupProfile(id),port)));
}
function compatiblePorts(){
 const {profile,voltage}=wizard;
 if(profile==='fan_pwm')return ['FAN1','FAN2'];
 const p=setupProfile(profile);
 return orderedPorts(state).filter(c=>p&&supportsProfile(p,c)&&
  (p.connection!=='dc_switch'||c.supply_voltage===voltage)).map(c=>c.id);
}
function matchingPorts(){
 const free=new Set(availablePorts());
 return compatiblePorts().filter(id=>free.has(id)&&(wizard.profile==='fan_pwm'
  ?state.fan_ports[Number(id.at(-1))-1]?.enabled===false
  :state.outputs.some(o=>o.id===id&&o.ready===true&&o.assigned===false)));
}
function portChoiceSignature(ports){
 return JSON.stringify(ports.length?ports:compatiblePorts().map(id=>{
  const owner=portDevice(id);
  return [id,owner?.name,owner?.power_output];
 }));
}
function wizardQuestions(){
 const {task,profile}=wizard;
 const steps=['task'];
 if(!task)return steps;
 if(task==='light'||task==='fan')steps.push('control');
 if(setupProfile(profile)?.connection==='dc_switch')steps.push('voltage');
 return [...steps,'port'];
}
function answerWizard(answer){
 if(!wizard||!connected||equipmentConflict(state))return;
 const {step}=wizard;
 if(answer==='unknown'){
  uiNote('wizardError',step==='voltage'?'wCheckVoltage':'wCheckControl');
  return;
 }
 if(step==='task'){
  wizard.task=answer;
  wizard.profile=['pump','valve'].includes(answer)?setupTasks[answer].profiles[0]:null;
  wizard.voltage=null;
 }else if(step==='control'){
  wizard.profile=answer;
  wizard.voltage=null;
 }else if(step==='voltage')wizard.voltage=Number(answer);
 const steps=wizardQuestions();
 wizard.step=steps[steps.indexOf(step)+1];
 renderWizard();
}
function renderWizardChoices(choices){
 const {step,task}=wizard;
 const option=(value,key)=>{
  const b=button(choices,'',()=>answerWizard(value));
  b.type='button';b.dataset.answer=value;
  editorCaption(b,key);
 };
 if(step==='task'){
  for(const [id,item] of Object.entries(setupTasks))if(supportedTasks(id).length)option(id,item.title);
 }else if(step==='control'){
  for(const profile of supportedTasks(task))option(profile,setupControls[profile]);
  option('unknown','wUnknown');
 }else if(step==='voltage'){
  option('5','w5V');option('12','w12V');option('unknown','wUnknown');
 }else{
  const ports=matchingPorts();
  choices.dataset.available=portChoiceSignature(ports);
  for(const port of ports){
   const c=state.output_capabilities.find(c=>c.id===port);
   addPortLink(choices,port,'','',false,()=>chooseWizardPort(port));
   const link=choices.lastElementChild;
   translatedNote(link.querySelector('strong'),()=>mapPortName(port));
   uiNote(link.querySelector('small'),!c?'wFanPort':c.kind==='dc_switch'?'wSupply':'wSignal',{v:c?.supply_voltage});
  }
  editorCaption(el('wizardBack'),ports.length?'editBack':'wChange');
  if(!ports.length){
   uiNote(choices,'wNoMatch');
   for(const id of compatiblePorts()){
    const owner=portDevice(id),reason=document.createElement('p');
    translatedNote(reason,()=>uiFormat(!owner?.name?'wUnavailable':owner.power_output===id?'wPowerUsed':'wUsed',
     {port:mapPortName(id),name:owner?.name}));
    choices.append(reason);
   }
   return;
  }
  const note=document.createElement('p');note.className='sub';
  choices.append(editorCaption(note,'wElectrical'));
 }
}
const wizardLabels={task:'wTask',control:'wControlType',voltage:'wVoltage',port:'wPort',identity:'wIdentity',mode:'wMode',details:'wDetails',review:'wReview'};
function wizardNotice(){
 const node=el('wizardPauseNotice');
 if(node&&wizard?.step==='review'){
  editorCaption(node,confirmedPause(state)?'wPause':'wWillPause');
  wizard.reviewReadings?.();
 }
}
function wizardSteps(){
 const id=wizard.id;
 const questions=wizard.entry==='choose'?wizardQuestions():[];
 if(!id)return questions;
 const start=wizard.entry==='quick'?[]:[...questions,'identity'];
 const mode=el('port_'+id+'_mode')?.value;
 const needsDetails=mode!=='manual'||!el('port_'+id+'_role').parentElement.hidden;
 return [...start,'mode',...(needsDetails?['details']:[]),'review'];
}
function openBulk(){
 if(!state||equipmentSaving||pendingEquipment||wizard)return;
 bulkOpen=!bulkOpen;
 editorCaption(el('bulkEquipment'),bulkOpen?'editClose':'editPorts');
 el('bulkSelect').hidden=!bulkOpen;
 el('assignmentCard').hidden=!bulkOpen;
 if(bulkOpen)selectConnector('all');
}
function startWizard(id,replaceRules=false){
 if(!canConfigure)return;
 if(!connected||!state?.settings_ok||busy||pendingEquipment||equipmentSaving)return;
 const existing=id&&portDevice(id);
 if(coreChanged||!state.equipment_settings_ok||id&&!existing&&!availablePorts().includes(id))return;
 if(wizard||equipmentDirty){if(!confirm(uiText('discard')))return;}
 if(wizard)closeWizard();
 if(bulkOpen)openBulk();
 buildEquipmentEditor(state,replaceRules?id:null);
 showView('manage');
 wizard={id:null,step:id?'port':'task',entry:id?'direct':'choose',editing:!!existing,removing:false,replaceRules};
 if(id)chooseWizardPort(id);
 else {equipmentDirty=true;renderWizard();}
}
// The draft follows the normal editor validation, review and explicit save.
function prepareSensorRule(){
 const id='port_'+wizard.id;
 const mode=el(id+'_mode');
 mode.value='automatic';
 mode.onchange();
 operationEditors[id].addRule({...wizard.sensorDraft,target:''});
}
function chooseWizardPort(id){
 if(!wizard||!connected||equipmentConflict(state)||(!wizard.editing&&!availablePorts().includes(id)))return;
 if(wizard.entry==='choose'&&!matchingPorts().includes(id))return;
 // Back to the port question keeps the current fields until a different choice is made.
 const previous=wizard.previousPort;
 if(previous&&previous.id===id&&previous.profile===wizard.profile){
  wizard.id=id;
 }else{
  if(previous){
   if(!discardDraftCondition())return;
   buildEquipmentEditor(state);
  }
  wizard.id=id;
  const toggle=el('port_'+id+'_active');
  if(!toggle.checked){toggle.checked=true;toggle.onchange();}
  if(wizard.entry==='choose'&&wizard.profile!=='fan_pwm'){
   const profile=el('port_'+id+'_profile');
   profile.value=wizard.profile;
   profile.onchange();
   profile.disabled=true;
  }
  if(wizard.sensorDraft)prepareSensorRule();
 }
 wizard.previousPort=null;
 if(wizard.entry==='direct'&&!wizard.editing&&/^FAN[12]$/.test(id))wizard.entry='quick';
 wizard.step=wizard.entry==='quick'?'mode':'identity';
 equipmentDirty=true;
 renderWizard();
}
function closeWizard(){
 wizard=null;delete document.body.dataset.choosingDevice;delete document.body.dataset.wizardStep;delete document.body.dataset.wizardQuick;
 for(const id of ['wizardHeader','wizardProgress','wizardPorts','wizardReview','wizardActions','assignmentCard'])el(id).hidden=true;
 el('wizardError').textContent='';el('wizardIdentityHint').textContent='';
 el('wizardReview').replaceChildren();el('wizardPorts').replaceChildren();
}
function cancelWizard(focus=true){
 if(!wizard||pendingEquipment||equipmentSaving)return;
 closeWizard();buildEquipmentEditor(state);
 if(focus)el('view-manage').querySelector('[data-add-device]:enabled, .device-links button')?.focus();
}
function renderWizard(){
 const {id,step,editing,removing}=wizard,steps=wizardSteps();
 const position=steps.indexOf(step)+1;
 document.body.dataset.wizardStep=step;document.body.dataset.wizardQuick=String(wizard.entry==='quick');
 if(step==='details'){
  for(const limits of el('port_'+id+'_fields').querySelectorAll('.rule-limits:not([data-wizard-ready])')){
   limits.open=false;limits.dataset.wizardReady='1';
  }
 }
 selectConnector(id||'all');
 for(const key of ['assignmentCard','wizardHeader','wizardProgress','wizardActions'])el(key).hidden=false;
 el('assignment').open=true;
 const choosing=!id;
 document.body.toggleAttribute('data-choosing-device',choosing);
 const question=step==='voltage'&&wizard.task==='pump'?'wPumpVoltage':wizardLabels[step];
 editorCaption(el('wizardTitle'),choosing?question:removing?'editRemove':editing?'wEdit':'wAdd');
 const task=wizard.task,voltage=wizard.voltage;
 const draft=wizard.sensorDraft;
 translatedNote('wizardCaption',()=> (draft&&step!=='review'?uiFormat('assistantDraft',
  {name:uiSignal(draft.signal)+' · '+sourceWithName(draft.source,draft.source,draft.signal)})+' ':'')+(choosing?(task?uiText(setupTasks[task].title):uiText('wAdd'))+
  (step==='port'&&voltage?' · '+voltage+' V':''):(step==='review'?'':mapPortName(id)+' · ')+uiText(wizardLabels[step]))+
  (position>0?' · '+uiFormat(choosing||steps.length===1?'wStep':'wSteps',{n:position,total:steps.length}):''));
 const progress=el('wizardProgress');progress.hidden=choosing;progress.replaceChildren();
 for(let i=0;i<steps.length;i++){const bar=document.createElement('span');if(i<position)bar.className='done';progress.append(bar);}
 const choices=el('wizardPorts');choices.hidden=!choosing;choices.replaceChildren();
 editorCaption(el('wizardBack'),'editBack');
 if(choosing)renderWizardChoices(choices);
 const existing=id?portDevice(id):null;
 translatedNote('wizardIdentityHint',()=>existing?.power_output?
  uiFormat('wExisting',{port:mapPortName(existing.power_output)}):id?.startsWith('0_10V')?uiText('editAnalog'):'');
 el('wizardBack').hidden=position<=1||removing;
 el('wizardNext').hidden=choosing;
 editorCaption(el('wizardNext'),step==='review'?'editSave':'wNext');
 el('wizardRemove').hidden=!editing||step!=='identity';
 el('wizardReview').hidden=step!=='review';
 el('wizardError').textContent='';
 gateControls();
 const card=el('assignmentCard');
 card.scrollIntoView({block:'nearest'});
 const focus=choosing?choices.querySelector('button')||el('wizardBack'):step==='review'?el('wizardNext'):
  [...card.querySelectorAll('input,select,button')].find(node=>node!==el('wizardNext')&&!node.disabled&&node.getClientRects().length&&node.closest('.port'));
 focus?.focus({preventScroll:true});
}
function describeWizard(payload){
 const id=wizard.id,review=el('wizardReview'),isFan=/^FAN[12]$/.test(id);
 review.replaceChildren();
 wizard.preview=null;
 wizard.reviewReadings=null;
 const p=document.createElement('p');p.className='notice';
 p.id='wizardPauseNotice';review.append(p);wizardNotice();
 const issues=ruleFindings(payload);
 if(issues.length){
  const notice=document.createElement('div');notice.className='notice';review.append(notice);
  translatedNote(notice,()=>ruleFindings(payload).join(' · '));
 }
 if(wizard.removing){
  const removed=document.createElement('p');
  translatedNote(removed,()=>uiFormat('wRemoved',{name:portDevice(id)?.name||mapPortName(id)}));
  review.append(removed,p);return;
 }
 const device=isFan?payload.fan_ports[Number(id.slice(-1))-1]:payload.equipment.find(e=>e.output===id);
 const profile=isFan?{connection:'pwm',label:'PWM-Lüfter'}:state.device_catalog.find(p=>p.id===device.profile);
 const list=document.createElement('dl');
 function field(key,value,index){
  const term=document.createElement('dt'),description=document.createElement('dd');
  translatedNote(term,()=>uiText(key)+(index===undefined?'':' '+(index+1)));
  translatedNote(description,value);
  list.append(term,description);
 }
 field('vName',()=>device.name);
 field('wPortName',()=>mapPortName(id));
 field('wType',()=>isFan?uiText('wFan'):deviceProfileLabel(device.profile));
 field('edMode',()=>uiText(device.mode==='automatic'?'edAutomatic':device.plan.enabled?'wSchedule':'edManual'));
 if(device.plan.enabled){
  field('wSchedule',()=>planText(device,profile));
  if(profile.timed)field('schedCatch',()=>{
   const minutes=device.plan.catch_up_minutes;
   return minutes>1?uiFormat('schedDelay',{minutes}):uiText(minutes?'schedOne':'schedSkip');
  });
 }else if(device.mode==='automatic'){
  for(const [index,rule] of device.automation.rules.entries()){
   field('wRule',()=>describeRule(rule,device,profile,index),index);
  }
  field('wDemand',()=>device.automation.demand_policy==='branches'?blockSummary(device,profile):policySummary(device.automation));
  field('wMissing',()=>profile.timed?uiText('wNoPulse'):deviceNumber(device.automation.fallback_percent)+' %');
  if(!profile.timed)field('wClock',()=>uiText(device.continue_on_clock_loss?'wContinue':'wStop'));
 }
 if(profile.timed){
  field('wMax',()=>deviceNumber(device.max_runtime_ms/1000)+' s');
  if(device.max_daily_runtime_ms)field('wDaily',()=>deviceNumber(device.max_daily_runtime_ms/1000)+' s');
 }
 review.prepend(list);
 if(!wizard.editing){
  const note=document.createElement('p');note.className='sub';
  review.append(editorCaption(note,'wElectrical'));
 }
 if(device.mode==='automatic'){
  if(wizard.replaceRules){
   const note=document.createElement('p');note.className='notice';
   review.append(editorCaption(note,'assistantReplaceRules'));
   const reason=assistantAppendBlock(portDevice(wizard.id));
   if(reason)review.append(editorCaption(document.createElement('p'),reason));
  }
  if(wizard.sensorDraft){
   const missing=document.createElement('p');missing.className='notice';
   review.append(missing);
   wizard.reviewReadings=()=>{
    const text=missingRuleReadings(device.automation.rules);
    missing.hidden=!text;
    missing.textContent=text;
   };
   wizard.reviewReadings();
  }
  const slot=isFan?4+Number(id.slice(-1)):Number(device.id.slice(3))-1;
  wizard.preview=automationPreviewPanel(review,slot,device,profile,payload,wizard.conditionDraft);
 }
}
// Conditions store positional rule references. Never silently retarget a condition
// when its source is changed, a rule is removed, or two priorities are swapped.
function draftBindings(){
 return [...el('port_'+wizard.id+'_sensor_rules').children].map(row=>({
  key:row.draftKey,source:row.querySelector('.rule-source').value
 }));
}
function discardDraftCondition(){
 if(wizard.conditionDraft?.value&&!confirm(uiText('condDiscardDraft')))return false;
 wizard.conditionDraft=null;
 return true;
}
function rebindDraftCondition(){
 const draft=wizard.conditionDraft;
 if(!draft?.value)return true;
 if(el('port_'+wizard.id+'_mode').value!=='automatic')return discardDraftCondition();
 const bindings=draftBindings();
 const indices=draft.bindings.map(old=>bindings.findIndex(row=>row.key===old.key&&row.source===old.source));
 function rebind(node){
  for(const field of ['rule','right_rule','right_target_rule']){
   if(node[field]===undefined)continue;
   // A missing rule stays unselected. Keep all other operands and branches.
   node[field]=indices[node[field]]??-1;
   if(node[field]<0)draft.open=true;
  }
  node.args?.forEach(rebind);
 }
 rebind(draft.value);
 draft.bindings=bindings;
 return true;
}
function advanceWizard(delta){
 if(!wizard||busy||pendingEquipment||equipmentSaving||(delta>0&&el('wizardNext').disabled))return;
 const steps=wizardSteps(),index=steps.indexOf(wizard.step);
 if(delta<0){
  const condition=wizard.step==='review'&&wizard.preview?.condition;
  if(condition){
   const mode=condition.mode();
   try{
    wizard.conditionDraft={mode,open:condition.panel.open,bindings:draftBindings(),
     value:mode==='off'?undefined:condition.read()};
   }catch(e){condition.panel.open=true;showEditorError('wizardError',e);return;}
   wizard.preview=null;
  }
  wizard.step=steps[index-1];
  if(wizard.step==='port'&&wizard.id){
   wizard.previousPort={id:wizard.id,profile:wizard.profile};
   wizard.id=null;
  }
  renderWizard();return;
 }
 if(wizard.step==='review'){saveEquipment();return;}
 const id='port_'+wizard.id;
 if(wizard.step==='identity'||(wizard.step==='mode'&&wizard.entry==='quick')){
  const name=el(id+'_name').value,profile=el(id+'_profile');
  if((profile&&!profile.value)||!name.trim()||new TextEncoder().encode(name).length>39){
   uiNote('wizardError','wInvalid');return;
  }
 }
 if(wizard.step==='mode'&&!el(id+'_mode').value){uiNote('wizardError','wPickMode');return;}
 const next=steps[index+1];
 let payload;
 if(next==='review'){
  try{payload=equipmentPayload();}
  catch(e){showEditorError('wizardError',e);return;}
  if(!rebindDraftCondition())return;
 }
 wizard.step=next;
 renderWizard();
 if(payload)describeWizard(payload);
}
function removeWizardDevice(){
 if(!wizard?.editing||pendingEquipment||equipmentSaving)return;
 wizard.removing=true;
 const toggle=el('port_'+wizard.id+'_active');
 toggle.checked=false;toggle.onchange();
 wizard.step='review';renderWizard();
 try{describeWizard(equipmentPayload());}
 catch(e){showEditorError('wizardError',e);el('wizardNext').disabled=true;}
}

function eventId(){const a=new Uint32Array(4);crypto.getRandomValues(a);return Array.from(a,v=>v.toString(16).padStart(8,'0')).join('');}
