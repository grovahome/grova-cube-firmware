function renderGatewayUnits(){
 const panel=el('gatewayUnits'),signal=el('mqttInputSignal').value;
 panel.hidden=!!dashboardRole||!freshSetupStatus()||!Object.hasOwn(gatewayConversions,signal);
 if(panel.hidden)return;
 const same=panel.dataset.signal===signal;
 if(same&&panel.lang===uiLanguage)return;
 const conversions=gatewayConversions[signal],{unit,min,max,example}=physicalSignals[signal];
 const format=value=>value.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:12,useGrouping:false});
 const details=document.createElement('details'),summary=document.createElement('summary');
 summary.textContent=uiText('gatewayConvert');
 details.open=!!panel.firstElementChild?.open;
 details.append(summary);
 function field(tag,id){
  const label=document.createElement('label'),control=document.createElement(tag);
  label.textContent=uiText(id);
  control.id=id;
  label.append(control);
  details.append(label);
  return control;
 }
 const select=field('select','gatewayInputUnit'),input=field('input','gatewayInputValue');
 for(const name of Object.keys(conversions))select.add(new Option(name==='F'?'°F':name,name));
 if(same)select.value=el(select.id).value;
 input.inputMode='decimal';
 input.maxLength=24;
 input.autocomplete='off';
 if(same&&el(input.id).dataset.edited){
  input.value=el(input.id).value;
  input.dataset.edited='1';
 }
 input.oninput=()=>input.dataset.edited='1';
 input.onkeydown=event=>{if(event.key==='Enter')event.preventDefault();};
 const result=document.createElement('p'),help=document.createElement('small');
 result.setAttribute('role','status');
 function update(){
  const {offset,numerator,denominator}=conversions[select.value];
  if(!input.dataset.edited)input.value=format(example*denominator/numerator+offset);
  const raw=input.value.trim();
  const value=/^-?(?:\d+(?:[.,]\d+)?|[.,]\d+)$/.test(raw)?Number(raw.replace(',','.')):NaN;
  const converted=(value-offset)*numerator/denominator;
  result.textContent=!Number.isFinite(converted)?uiText('gatewayInvalid'):
   converted<min||converted>max?uiFormat('gatewayRange',{min,max,unit:uiUnit(unit)}):
   format(value)+' '+select.selectedOptions[0].text+' → '+format(converted)+' '+uiUnit(unit);
  help.textContent=uiFormat('gatewayHelp',{unit,option:'--input-unit '+select.value});
 }
 details.oninput=update;
 update();
 details.append(result,help);
 panel.dataset.signal=signal;
 panel.lang=uiLanguage;
 panel.replaceChildren(details);
}
