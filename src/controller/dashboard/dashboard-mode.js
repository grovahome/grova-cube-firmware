// Simplify navigation only. Open forms, alerts, permissions and safety controls
// keep their normal behavior. Search can still reveal a closed expert section.
const dashboardMode=(()=>{
 const key='grova.display-mode.v1',t=studioText;
 let simple=false;
 try{simple=localStorage.getItem(key)==='simple';}catch{}
 const bar=el('modeBar'),select=el('displayMode');
 const groups=[
  ['manage','bulkPanel','Weitere Werkzeuge für Anschlüsse','More port tools'],
  ['sensors','sensorExpert','Erweiterte Sensorfunktionen','Advanced sensor tools'],
  ['history','historyTools','Analyse und eigene Messgrößen','Analysis and custom measurements'],
  ['settings','historyLanguages','Weitere Einstellungen','More settings']
 ];
 for(const [area,id] of groups){
  const b=document.createElement('button');
  b.id='more-'+area;b.type='button';b.hidden=true;
  b.onclick=()=>{
   const region=el('view-'+area);
   const expanded=region.classList.toggle('show-tools');
   b.setAttribute('aria-expanded',String(expanded));
   render();
  };
  el(id).before(b);
 }
 function render(){
  document.body.classList.toggle('simple-view',simple);
  bar.querySelector('span').textContent=t('Bedienung','Interface');
  select.options[0].textContent=t('Einfach','Simple');
  select.options[1].textContent=t('Erweiterte Ansicht','Advanced view');
  select.value=simple?'simple':'advanced';
  el('modeHelp').textContent=t('Einfach bündelt zusätzliche Werkzeuge. Warnungen und Bedienrechte bleiben gleich.',
   'Simple groups extra tools. Warnings and permissions stay the same.');
  for(const [area,,de,en] of groups){
   const b=el('more-'+area),open=el('view-'+area).classList.contains('show-tools');
   b.hidden=!simple;
   b.textContent=(open?'− ':'+ ')+t(de,en);
   b.setAttribute('aria-expanded',String(open));
  }
 }
 select.onchange=()=>{
  simple=select.value==='simple';
  for(const [area] of groups)el('view-'+area).classList.remove('show-tools');
  try{localStorage.setItem(key,select.value);}catch{}
  render();
 };
 return {render};
})();
