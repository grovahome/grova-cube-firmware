// Only index navigation labels. Never include credentials, editable values or diagnostic text.
function settingsWords(value){
 return value.normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase()
  .replace(/ß/g,'ss').replace(/[-‑–]/g,'');
}
function settingReachable(node){
 return currentView==='settings'&&!node.closest('[hidden],fieldset:disabled');
}
function jumpToSetting(node){
 if(!settingReachable(node))return refreshSettingMatches();
 el('settingSearch').value='';
 refreshSettingMatches();
 if(node.tagName==='H3')node.tabIndex=-1;
 revealSetting(node);
 node.scrollIntoView({block:'center'});
}
function refreshSettingMatches(){
 const query=el('settingSearch'),list=el('settingResults'),notice=el('settingMatches');
 const words=settingsWords(query.value).trim().split(/\s+/).filter(Boolean);
 if(!words.length||currentView!=='settings'){
  if(list.childElementCount)list.replaceChildren();
  list.hidden=true;
  notice.textContent='';
  return;
 }
 const matches=[];
 for(const label of document.querySelectorAll('#view-settings .card>h3,#view-settings details>summary')){
  if(!settingReachable(label))continue;
  const text=label.textContent.trim();
  const index=settingsWords(text+' '+(label.dataset.find||''));
  if(text&&words.every(word=>index.includes(word)))matches.push({label,text});
 }
 // Status polling may change the available sections. Preserve focus while the result is unchanged.
 const same=matches.length===list.childElementCount&&matches.every(({label,text},i)=>
  list.children[i].destination===label&&list.children[i].textContent===text);
 if(!same){
  list.replaceChildren();
  for(const {label,text} of matches){
   const link=button(list,text,()=>jumpToSetting(label));
   link.type='button';
   link.destination=label;
  }
 }
 list.hidden=!matches.length;
 const message=matches.length?uiFormat('settingCount',{n:matches.length}):uiText('settingNone');
 if(notice.textContent!==message)notice.textContent=message;
}
el('settingSearch').addEventListener('input',refreshSettingMatches);
el('settingSearch').addEventListener('keydown',event=>{
 if(event.isComposing)return;
 if(event.key==='Escape'){
  event.preventDefault();
  event.currentTarget.value='';
  refreshSettingMatches();
 }else if(event.key==='Enter'){
  event.preventDefault();
  refreshSettingMatches();
  const list=el('settingResults');
  if(list.childElementCount===1)list.firstElementChild.click();
  else list.firstElementChild?.focus();
 }
});
