// Templates are local chip descriptions. Ports, readings and permission to
// install a profile never travel with a template or its QR code.
const sensorLibrary=(()=>{
 const key='grova.sensor-library.v1',limit=32;
 const format='grova.sensor-library',maxBytes=64*1024;
 const say=(de,en)=>uiLanguage==='de'?de:en;
 const makers={BH1750:'ROHM',TMP102:'Texas Instruments',MCP9808:'Microchip',LM75B:'NXP',
  SHT4x:'Sensirion',SCD41:'Sensirion',AHT20:'ASAIR',BMP280:'Bosch',BME280:'Bosch',
  VEML7700:'Vishay',LTR390:'Lite-On',VL53L0X:'STMicroelectronics'};
 const aliases={'light.lux':'Licht Lux Beleuchtung','distance.mm':'ToF Abstand Distanz Entfernung distance',
  'climate.humidity_pct':'Luftfeuchte Luftfeuchtigkeit','climate.co2_ppm':'CO₂ Kohlendioxid'};
 const makerOf=model=>Object.hasOwn(makers,model)?makers[model]:'';
 // This example is a read-only register profile, not a new firmware protocol.
 const lm75={version:1,model:'LM75B',address:0x4F,signal:'climate.temperature_c',protocol:'register',
  register:0,bytes:2,signed:true,endian:'be',shift:5,scale:0.125,offset:0};
 function node(parent,tag,text='',cls=''){
  const item=document.createElement(tag);
  if(text)item.textContent=text;
  if(cls)item.className=cls;
  parent.append(item);
  return item;
 }
 function action(parent,label,fn,cls=''){
  const b=button(parent,label,()=>{if(b.isConnected)fn();});
  b.type='button';
  b.className=cls;
  return b;
 }
 const valid=(v,len)=>typeof v==='string'&&v.length<=len&&!/[\x00-\x1f\x7f]/.test(v);
 function validEntry(t){
  return t&&Object.keys(t).length===4&&valid(t.name,48)&&!!t.name&&t.name===t.name.trim()&&valid(t.maker,48)&&
   valid(t.note,180)&&!sensorProfileIssue(t.profile);
 }
 const nameKey=t=>t.name.toLowerCase();
 function validList(list){
  return Array.isArray(list)&&list.length<=limit&&list.every(validEntry)&&new Set(list.map(nameKey)).size===list.length;
 }
 function read(){
  const raw=localStorage.getItem(key)??'[]';
  if(raw.length>maxBytes)throw Error();
  const list=JSON.parse(raw);
  if(!validList(list))throw Error();
  return list;
 }
 const unavailable=()=>say('Eigene Vorlagen sind in diesem Browser nicht verfügbar. Verwende eine Profildatei.',
  'Local templates are unavailable in this browser. Use a profile file.');
 let overlay;
 function dismiss(){overlay?.close();}
 function pane(title,hint){
  dismiss();
  const d=overlay=node(document.body,'dialog','','library-dialog');
  d.lang=uiLanguage;
  d.setAttribute('aria-label',title);
  const heading=node(d,'h2',title),intro=node(d,'p',hint,'sub');
  const body=node(d,'div');
  const error=node(d,'p','','library-error');
  error.setAttribute('role','alert');
  action(d,say('Schließen','Close'),()=>d.close(),'library-close');
  d.onclose=()=>{
   if(overlay===d)overlay=null;
   d.remove();
  };
  d.showModal();
  return {d,body,error,heading,intro};
 }
 el('driverWizard').addEventListener('close',dismiss);
 function parseBackup(text){
  const data=JSON.parse(text);
  if(data?.format!==format||data.version!==1||Object.keys(data).length!==3||
     !validList(data.items)||!data.items.length)throw Error();
  // Count keys outside strings, including escaped metadata with literal colons.
  const fields=data.items.reduce((n,t)=>n+4+Object.keys(t.profile).length,3);
  if(text.replace(/"(?:\\.|[^"\\])*"/g,'').split(':').length-1!==fields)throw Error();
  return data.items;
 }
 function planImport(current,items){
  const saved=new Map(current.map(t=>[nameKey(t),t]));
  const reserved=new Set(items.map(nameKey));
  return items.map(t=>{
   let name=t.name;
   for(let n=2;;n++){
    const id=name.toLowerCase(),prior=saved.get(id),copy=name!==t.name;
    if(!prior&&(!copy||!reserved.has(id))){
     reserved.add(id);
     return {entry:{...t,name},copy};
    }
    if(prior&&t.maker===prior.maker&&t.note===prior.note&&sameSensorProfile(t.profile,prior.profile))
     return {entry:prior,duplicate:true};
    // Never overwrite a namesake. Reserve original names before suggesting copies.
    const suffix=' ('+n+')';
    name=t.name.slice(0,48-suffix.length).replace(/[\uD800-\uDBFF]$/,'').trimEnd()+suffix;
   }
  });
 }
 function backup(r){
  if(!profileActive(r)||r.pending)return;
  const {d,body,error,heading,intro}=pane(say('Meine Vorlagen übertragen','Transfer my templates'),
   say('Die Datei enthält Namen, Hersteller, Anschlusshinweise und Profile. Änderungen bleiben in diesem Browser. Der Core bleibt unverändert.',
    'The file includes names, manufacturers, wiring notes and profiles. Changes stay in this browser. The Core stays unchanged.'));
  const active=()=>d.open&&overlay===d&&profileActive(r)&&r.page==='library'&&!r.pending;
  const saveFile=action(body,say('Alle Vorlagen sichern','Back up all templates'),()=>{
   if(!active())return;
   try{
    const items=read();
    if(!items.length||!downloadJson({format,version:1,items},'GROVA-Sensorvorlagen.json',maxBytes))throw Error();
    error.textContent='';
   }catch{error.textContent=unavailable();}
  });
  saveFile.id='libraryExport';
  const input=node(body,'input');
  Object.assign(input,{type:'file',accept:'.json,application/json',hidden:true});
  const load=action(body,say('Vorlagensicherung öffnen','Open template backup'),()=>input.click());
  load.id='libraryRestore';
  const preview=node(body,'div');
  try{saveFile.disabled=!read().length;}
  catch{saveFile.disabled=load.disabled=true;error.textContent=unavailable();}
  input.onchange=async()=>{
   const file=input.files[0];input.value='';
   if(!file||load.disabled||!active())return;
   preview.replaceChildren();error.textContent='';
   load.disabled=true;
   let items;
   try{
    if(file.size>maxBytes)throw Error();
    const text=new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer());
    if(!active())return;
    items=parseBackup(text);
   }catch{
    if(active())error.textContent=say('Datei ungültig oder inkompatibel. Wähle eine GROVA-Vorlagensicherung bis 64 KiB.',
     'Invalid or incompatible file. Choose a GROVA template backup up to 64 KiB.');
    return;
   }finally{load.disabled=false;}
   let current;
   try{current=read();}catch{error.textContent=unavailable();return;}
   const rows=planImport(current,items),space=limit-current.length;
   // Put the preview and its action together on small screens.
   heading.textContent=say('Vorlagen auswählen','Choose templates');
   d.setAttribute('aria-label',heading.textContent);
   saveFile.hidden=intro.hidden=true;
   load.textContent=say('Andere Sicherung öffnen','Open another backup');
   body.prepend(preview);
   const list=node(preview,'div','','library-import-list');
   for(const row of rows){
    const {entry:t,duplicate,copy}=row;
    const label=node(list,'label','','library-choice');
    row.check=Object.assign(node(label,'input'),{type:'checkbox',disabled:!!duplicate||!space,checked:!!space&&!duplicate&&!copy});
    const info=node(label,'span');
    node(info,'strong',t.name);
    node(info,'small',[t.maker,t.profile.model,sensorAddress(t.profile.address),uiSignal(t.profile.signal)].filter(Boolean).join(' · '));
    if(t.note)node(info,'small',t.note);
    node(info,'b',duplicate?say('Bereits vorhanden','Already saved'):copy?
     say('Name belegt · Als Kopie hinzufügen','Name taken · Add as a copy'):say('Neu','New'));
   }
   const status=node(preview,'p','','sub');
   status.setAttribute('role','status');
   const selected=()=>rows.filter(row=>!row.duplicate&&row.check.checked).map(row=>row.entry);
   const apply=action(preview,say('Auswahl hinzufügen','Add selected templates'),()=>{
    if(!active())return;
    const added=selected();
    if(!added.length||added.length>space)return;
    try{
     // Recheck the preview before a single, all-or-nothing browser write.
     if(JSON.stringify(read())!==JSON.stringify(current)){
      preview.replaceChildren();
      error.textContent=say('Vorlagen wurden geändert. Öffne die Sicherung erneut.',
       'Templates changed. Reopen the backup.');
      return;
     }
     localStorage.setItem(key,JSON.stringify([...added,...current]));
    }catch{
     error.textContent=say('Speichern fehlgeschlagen. Prüfe den Browserspeicher.',
      'Save failed. Check browser storage.');
     return;
    }
    d.close();show(r,true);
    el('profileHint').textContent=added.length+say(' hinzugefügt. Bestehende Vorlagen bleiben erhalten.',
     ' added. Existing templates are unchanged.');
   },'primary');
   apply.id='libraryApply';
   function update(){
    const count=selected().length;
    apply.disabled=!count||count>space;
    status.textContent=rows.every(row=>row.duplicate)?say('Alle Vorlagen bereits vorhanden.','All templates already saved.'):
     !space?say('Alle 32 Plätze sind belegt.','All 32 slots are in use.'):
     count+say(' von ',' of ')+rows.length+say(' ausgewählt · ',' selected · ')+space+
      (space===1?say(' Platz frei',' space free'):say(' Plätze frei',' spaces free'))+
      (count>space?say('. Wähle weniger Vorlagen aus.','. Select fewer templates.'):'');
   }
   list.onchange=update;update();d.scrollTop=0;
   heading.tabIndex=-1;heading.focus({preventScroll:true});
  };
 }
 function save(r,p,prior){
  if(!profileActive(r)||sensorProfileIssue(p))return;
  const {d,body,error}=pane(prior?say('Vorlage bearbeiten','Edit template'):say('Vorlage speichern','Save template'),
   say('Nur in diesem Browser. Zum Übertragen das Profil als Datei oder QR-Code teilen.',
    'Saved in this browser only. To transfer the profile, share a file or QR code.'));
  const field=(title,value,maxLength)=>{
   const label=node(body,'label',title);
   return Object.assign(node(label,'input'),{type:'text',value,maxLength,autocomplete:'off'});
  };
  const name=field(say('Name der Vorlage','Template name'),prior?.name??p.model+' · '+sensorAddress(p.address),48);
  const maker=field(say('Hersteller (optional)','Manufacturer (optional)'),prior?.maker??makerOf(p.model),48);
  const note=field(say('Anschlusshinweis (optional)','Wiring note (optional)'),prior?.note??'',180);
  action(body,prior?say('Änderungen speichern','Save changes'):say('Im Browser speichern','Save in browser'),()=>{
   if(!d.open||!profileActive(r))return;
   const entry={name:name.value.trim(),maker:maker.value.trim(),note:note.value.trim(),profile:p};
   if(!validEntry(entry)){name.focus();error.textContent=say('Bitte die Eingaben prüfen.','Check your entries.');return;}
   try{
    const list=read();
    if(prior){
     const index=list.findIndex(t=>JSON.stringify(t)===JSON.stringify(prior));
     if(index<0){error.textContent=say('Vorlage wurde geändert. Bibliothek erneut öffnen.','Template changed. Reopen the library.');return;}
     list.splice(index,1);
    }
    if(list.some(t=>nameKey(t)===nameKey(entry))){
     error.textContent=say('Dieser Name ist vergeben. Bitte einen anderen wählen.','That name is taken. Choose another.');
     return;
    }
    if(list.length>=limit){
     error.textContent=say('32 Vorlagen gespeichert. Entferne zuerst eine Vorlage.','32 templates saved. Remove a template first.');
     return;
    }
    localStorage.setItem(key,JSON.stringify([entry,...list]));
   }catch{error.textContent=unavailable();return;}
   d.close();
   if(prior)show(r);
   const message=say('Unter „Meine Vorlagen“ gespeichert.','Saved under “My templates”.');
   if(prior)el('profileHint').textContent=message;
   else if(!r.test)el('profileFeedback').textContent=message;
   else if(!el('libraryNotice'))node(el('profileFeedback'),'small',' '+message).id='libraryNotice';
  },'primary library-store');
  name.focus();
 }
 function remove(r,t){
  const {d,body,error}=pane(say('Vorlage entfernen?','Remove template?'),
   t.name+' · '+say('Installierte Sensoren auf dem Core bleiben erhalten.','Installed sensors on the Core will stay in place.'));
  action(body,say('Aus diesem Browser entfernen','Remove from this browser'),()=>{
   if(!d.open||!profileActive(r))return;
   try{
    // Re-read before deletion so changes from another tab are preserved.
    const list=read().filter(entry=>JSON.stringify(entry)!==JSON.stringify(t));
    localStorage.setItem(key,JSON.stringify(list));
   }catch{error.textContent=unavailable();return;}
   d.close();
   show(r);
  },'library-confirm');
 }
 function share(r,model,profile){
  if(!profileActive(r)||profile&&sensorProfileIssue(profile))return;
  const {body,error}=pane(model+' · '+say('Teilen','Share'),
   profile?say('Enthält nur die technischen Profildaten. In der Sensordatenbank über „QR-Code lesen“ öffnen.',
    'Contains only technical profile data. Use “Read QR code” in the sensor library to open it.'):
   say('Der QR-Code öffnet das Modell auf einem Core mit passendem Treiber.',
    'This QR code opens the model on a Core with a matching driver.'));
  const text=profile?JSON.stringify(profile):'GROVA:'+model;
  const grid=grovaSensorQR.encode(text,'raw',{ecc:'medium',border:4});
  const qr=node(body,'canvas'),scale=8;
  qr.width=qr.height=grid.length*scale;
  qr.setAttribute('aria-label',model+' QR');
  const ctx=qr.getContext('2d');
  ctx.fillStyle='#fff';ctx.fillRect(0,0,qr.width,qr.height);
  ctx.fillStyle='#000';
  grid.forEach((row,y)=>row.forEach((on,x)=>{if(on)ctx.fillRect(x*scale,y*scale,scale,scale);}));
  action(body,say('QR-Code als PNG speichern','Save QR code as PNG'),()=>{
   qr.toBlob(blob=>{
    if(blob)downloadFile(blob,model+'.png');
    else error.textContent=say('Bild konnte nicht erstellt werden.','Could not create image.');
   });
  },'primary library-png');
  if(profile)action(body,uiText('spExport'),()=>exportSensorProfile(profile),'library-file');
 }
 function actions(parent,r,get){
  const saveButton=action(parent,say('Als Vorlage speichern','Save as template'),()=>save(r,get()),'library-save');
  const shareButton=action(parent,say('Teilen · QR-Code','Share · QR code'),()=>{
   const p=get();share(r,p.model,p);
  },'library-share');
  return [saveButton,shareButton];
 }
 function gate(r,editing,saved){
  if(!r.localActions){
   // The controls live across sessions. Discard old listeners.
   el('profileActions').querySelectorAll('.library-save,.library-share').forEach(b=>b.remove());
   r.localActions=actions(el('profileActions'),r,()=>r.page==='edit'?profileFields(r).profile:r.item.profile);
  }
  for(const b of r.localActions){
   b.hidden=!editing&&!saved;
   b.disabled=editing&&!!r.invalid;
  }
 }
 function select(r,model,p){
  if(!profileActive(r)||r.pending)return;
  if(p){
   if(!sensorProfileIssue(p))showProfileEditor(r,p,undefined,true);
  }else{
   delete driverDraft.runtime;
   el('driverModel').value=model;
   showDriverStep(0);
  }
 }
 async function decode(file){
  if(!file||file.size>6*1024*1024||!['image/png','image/jpeg','image/webp'].includes(file.type))throw Error();
  const img=new Image(),url=URL.createObjectURL(file);
  try{
   img.src=url;
   await img.decode();
   const w=img.naturalWidth,h=img.naturalHeight;
   if(w*h>24000000||!w||!h)throw Error();
   const scale=Math.min(1,1400/Math.max(w,h)),canvas=document.createElement('canvas');
   canvas.width=Math.round(w*scale);canvas.height=Math.round(h*scale);
   const ctx=canvas.getContext('2d');
   ctx.drawImage(img,0,0,canvas.width,canvas.height);
   return grovaSensorQR.decode(ctx.getImageData(0,0,canvas.width,canvas.height));
  }finally{URL.revokeObjectURL(url);}
 }
 function scan(r){
  const {d,body,error}=pane(say('QR-Code lesen','Read QR code'),
   say('Nutze ein Foto, eine Bilddatei oder den Text aus der Kamera-App. Alles bleibt im Browser.',
    'Use a photo, an image file or text from a camera app. Everything stays in this browser.'));
  const bad=say('Kein passendes GROVA-Profil. Bitte Modell und QR-Code prüfen.',
   'No matching GROVA profile. Check the model and QR code.');
  function accept(value){
   if(!d.open||!profileActive(r)||r.pending)return;
   try{
    if(typeof value!=='string'||new Blob([value]).size>2048)throw Error();
    const text=value.trim(),model=text.replace(/^GROVA:/i,'');
    const preset=sensorProfilePreset(model),driver=matchingDriver(model);
    if(driver){d.close();return select(r,driver.model);}
    let p;
    if(preset)p=profileTemplate(preset);
    else if(model.toUpperCase()==='LM75B')p=lm75;
    else{
     p=JSON.parse(text);
     // No valid v1 key or value contains a colon. Reject duplicate keys.
     if(!p||text.split(':').length-1!==Object.keys(p).length)throw Error();
    }
    if(sensorProfileIssue(p))throw Error();
    d.close();
    select(r,p.model,p);
   }catch{error.textContent=bad;}
  }
  function picker(label,camera){
   const input=node(body,'input');
   Object.assign(input,{type:'file',accept:'image/png,image/jpeg,image/webp',hidden:true});
   if(camera)input.setAttribute('capture','environment');
   action(body,label,()=>input.click(),camera?'library-camera':'library-photo');
   input.onchange=async()=>{
    const file=input.files[0];input.value='';
    if(!file)return;
    error.textContent='';
    try{accept(await decode(file));}
    catch{error.textContent=say('QR-Code nicht lesbar. PNG, JPG oder WebP bis 6 MB verwenden und auf den Code zuschneiden.',
     'Cannot read QR code. Use PNG, JPG or WebP up to 6 MB and crop to the code.');}
   };
  }
  picker(say('Foto aufnehmen','Take photo'),true);
  picker(say('Bild auswählen','Choose image'),false);
  const label=node(body,'label',say('QR-Text oder Modell','QR text or model'));
  const input=node(label,'textarea');
  Object.assign(input,{placeholder:'GROVA:BH1750',maxLength:2048,rows:2});
  action(body,say('Prüfen und anzeigen','Check and preview'),()=>accept(input.value),'library-check');
 }
 // A wiring sketch, deliberately without a pin number or wire colour. Module
 // headers vary even for the same chip. Label function rather than pin order.
 function sketch(parent,signals){
  const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
  svg.setAttribute('viewBox','0 0 70 60');
  svg.setAttribute('aria-hidden','true');
  function shape(tag,attributes){
   const part=document.createElementNS(svg.namespaceURI,tag);
   for(const [key,value] of Object.entries(attributes))part.setAttribute(key,value);
   svg.append(part);
  }
  shape('rect',{x:1,y:1,width:68,height:58,rx:9,fill:'#245b50',stroke:'#76ab90'});
  for(const x of [13,28,43,58]){
   shape('path',{d:'M'+x+' 46v-6L35 25',fill:'none',stroke:'#76ab90','stroke-width':1.4});
   shape('circle',{cx:x,cy:48,r:4,fill:'#142a23',stroke:'#eaca78','stroke-width':2.8});
  }
  const lens=signals.includes('distance.mm');
  shape('rect',{x:14,y:10,width:42,height:23,rx:4,fill:'#152123',stroke:'#9ba4a3'});
  if(lens||signals.some(s=>s.startsWith('light.'))){
   for(const x of lens?[25,45]:[35])shape('circle',{cx:x,cy:21,r:6,fill:'#557e8f',stroke:'#c7e4f5'});
  }else{
   shape('rect',{x:24,y:15,width:22,height:13,rx:2,fill:'#a6b0ad'});
   shape('circle',{cx:29,cy:20,r:2,fill:'#283538'});
  }
  parent.append(svg);
 }
 function details(card,model,signals,addresses,p,note){
  const box=node(card,'details');
  node(box,'summary',say('Anschluss & Daten','Wiring & specs'));
  node(box,'strong','I²C · '+addresses);
  if(p?.protocol==='register'){
   node(box,'small','Register '+sensorAddress(p.register)+' · '+p.bytes+' B · '+
    (p.endian==='be'?'Big Endian':'Little Endian')+' · '+(p.signed?say('mit Vorzeichen','signed'):say('ohne Vorzeichen','unsigned')));
   node(box,'small',say('Rechtsverschiebung ','Right shift ')+p.shift+' Bit · × '+p.scale+' + ('+p.offset+')');
  }
  for(const s of signals){
   const v=ruleLimits(model,s)||physicalSignals[s];
   if(v)node(box,'small',uiSignal(s)+' · '+say('GROVA-Bereich ','GROVA range ')+v.min+'…'+v.max+
    (v.unit==='index'?'':' '+uiUnit(v.unit)));
  }
  node(box,'p',say('Strom ausschalten. Nur kompatible I²C-Module mit 3,3-V-Logik verwenden. Pinfolge und Versorgung am Modul prüfen.',
   'Power off. Use compatible I²C modules with 3.3 V logic only. Check the module pin order and supply voltage.'),'sub');
  const pins=node(box,'dl','','library-pins');
  for(const [pin,meaning] of [['VCC',say('Versorgung','Supply')],['GND',say('Masse','Ground')],
   ['SDA',say('Daten','Data')],['SCL',say('Takt','Clock')]]){
   node(pins,'dt',pin);node(pins,'dd',meaning);
  }
  if(note)node(box,'p',note);
  return box;
 }
 function show(r,mine=false){
  profilePage(r,'library',uiText('spLibrary'),say('Modell auswählen oder ein Profil öffnen. Vor dem Einrichten am Core testen.',
   'Choose a model or open a profile. Test it on the Core before installation.'));
  const box=el('profileChoices');
  const label=node(box,'label',say('Hersteller, Modell oder Messgröße','Manufacturer, model or measurement'),'library-search');
  const input=node(label,'input');
  Object.assign(input,{type:'search',id:'librarySearch',placeholder:say('z. B. Bosch, LM75B, Licht','e.g. Bosch, LM75B, light'),maxLength:100});
  const filter=node(box,'select');filter.id='libraryFilter';filter.setAttribute('aria-label',say('Auswahl','Filter'));
  filter.append(new Option(say('Alle Sensoren','All sensors'),''),new Option(say('Meine Vorlagen','My templates'),'mine'),
   new Option(say('Profile zum Einrichten','Installable profiles'),'profile'),new Option(say('Treiber im Core','Built-in drivers'),'auto'));
  if(mine)filter.value='mine';
  const buttons=node(box,'div','','profile-grid');
  action(buttons,say('QR-Code lesen','Read QR code'),()=>scan(r)).id='libraryQR';
  const file=node(box,'input');
  Object.assign(file,{type:'file',accept:'.grovasensor,.json,application/json',hidden:true});
  file.onchange=()=>{
   const f=file.files[0];file.value='';
   if(f&&file.isConnected&&profileActive(r)&&!r.pending)importSensorProfile(r,f);
  };
  action(buttons,uiText('spOpen'),()=>file.click()).id='libraryImport';
  action(box,say('Meine Vorlagen sichern oder laden','Back up or restore my templates'),()=>backup(r)).id='libraryBackup';
  const count=node(box,'small');count.setAttribute('role','status');
  let own=[];
  try{own=read();}catch{node(box,'small',unavailable(),'library-error');}
  const list=node(box,'div','','library-list');
  const entries=[];
  function add(type,model,signals,addresses,p,t){
   const maker=t?.maker||makerOf(model);
   const name=sensorModelTitle(model);
   const readings=signals.map(uiSignal).join(' · ');
   const text=guideIndex([name,t?.name,maker,readings,...signals,...signals.map(s=>aliases[s]),addresses].join(' '));
   const card=node(list,'section','','library-card');
   card.dataset.libraryType=type;
   entries.push({card,type,text});
   const use=action(card,'',()=>select(r,model,p),'library-use');
   if(t)use.dataset.templateName=t.name;
   else if(p)use.dataset.profileModel=model;
   else use.dataset.driverModel=model;
   sketch(use,signals);
   const title=node(use,'span');
   const kind=t?say('Meine Vorlage','My template'):p?say('Profil','Profile'):say('Automatisch','Automatic');
   node(title,'small',[maker,kind].filter(Boolean).join(' · '));
   node(title,'strong',t?t.name+(t.name.includes(name)?'':' · '+name):name);
   node(title,'small',readings);
   node(use,'span','›','library-next').setAttribute('aria-hidden','true');
   const more=details(card,model,signals,addresses,p,t?.note);
   action(more,say('Teilen · QR-Code','Share · QR code'),()=>share(r,model,p),'library-share');
   if(t){
    action(more,say('Vorlage bearbeiten','Edit template'),()=>save(r,p,t),'library-edit');
    action(more,say('Vorlage entfernen','Remove template'),()=>remove(r,t),'library-remove');
   }
  }
  for(const t of own){
   const p=t.profile;
   add('mine',p.model,[p.signal],sensorAddress(p.address),p,t);
  }
  for(const preset of sensorProfileLibrary){
   const p=profileTemplate(preset);
   if(!sensorProfileIssue(p))add('profile',p.model,[p.signal],profileAddresses(preset),p);
  }
  if(!sensorProfileIssue(lm75))add('profile',lm75.model,[lm75.signal],'0x48–0x4F',lm75);
  for(const {model,signals,addresses} of driverDraft.models)add('auto',model,signals,addresses.join(' / '));
  const more=action(box,say('Mehr anzeigen','Show more'),()=>render(shown+4),'library-more');
  const create=action(box,uiText('spCustom'),()=>{
   if(!profileActive(r)||r.pending)return;
   const p=profileTemplate(null),query=input.value.trim();
   if(/^[A-Za-z][A-Za-z0-9]{0,27}$/.test(query)&&!matchingDriver(query)&&!sensorProfilePreset(query))p.model=query;
   showProfileEditor(r,p);
  },'library-create');
  let shown;
  function render(n=4){
   shown=n;
   const words=sensorSearchQuery(input.value).split(/\s+/);
   let total=0;
   for(const {card,type,text} of entries){
    const match=(!filter.value||type===filter.value)&&words.every(w=>text.includes(w));
    card.hidden=!match||++total>shown;
   }
   more.hidden=total<=shown;
   create.hidden=total!==0;
   count.textContent=total?total+' '+say('Treffer',total===1?'match':'matches'):filter.value==='mine'&&!input.value?
    say('Öffne ein Profil und wähle „Als Vorlage speichern“.','Open a profile and choose “Save as template”.'):
    say('Keine Treffer. Suche ändern oder neues Profil anlegen.','No results. Try another search or create a profile.');
  }
  filter.onchange=input.oninput=()=>render();
  render();
 }
 function suggestions(r){
  let own=[];
  try{own=read();}catch{} // A full or disabled browser store must not prevent a bus scan.
  return (channel,address)=>{
   const refinements=own.filter(t=>t.profile.address===address);
   if(address>=0x48&&address<=0x4F&&!refinements.some(t=>sameSensorProfile({...lm75,address},t.profile)))
    refinements.push({name:'LM75B',profile:{...lm75,address}});
   for(const {name,profile:p} of refinements){
    if(sensorProfileIssue(p))continue;
    const b=profileChoice(uiFormat('spMaybe',{model:name}),
     [sensorPort({channel}),sensorAddress(address),name.includes(p.model)?'':p.model,uiSignal(p.signal)].filter(Boolean).join(' · '),()=>{
      r.selection={channel,address};
      showProfileEditor(r,p,channel,true);
     });
    b.dataset.suggestedTemplate=name;
   }
  };
 }
 return {show,suggestions,gate,actions,dismiss};
})();
