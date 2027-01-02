#include <Arduino.h>
#include <WiFi.h>
#include "modules/wifi_web.h"
#include "modules/wifi_ota.h"
#include "modules/request_origin.h"

static const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title data-en="GROVA Wi-Fi setup">GROVA WLAN einrichten</title><style>
*{box-sizing:border-box}[hidden]{display:none!important}
:root{color-scheme:light dark;--bg:light-dark(#f4f6f2,#141b17);--panel:light-dark(#fff,#1c2620);--line:light-dark(#d5e0d5,#38473c);--text:light-dark(#17251c,#eaf1e9);--muted:light-dark(#526357,#acbdb0);--accent:light-dark(#245e47,#a8dcb8);--on-accent:light-dark(#fff,#142c1d)}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.5 system-ui,sans-serif}
main{max-width:560px;margin:20px auto;padding:16px}h1{font-size:29px;letter-spacing:-.04em;margin:8px 0 4px}h2{font-size:20px;margin:0 0 9px}
p,small{color:var(--muted)}small{display:block}label{display:block;margin:12px 0 4px}
input,select,button{font:inherit;padding:9px 11px;border-radius:9px;border:1px solid var(--line);background:var(--panel);color:inherit;min-height:44px}
input,select{width:100%;min-width:0}button{margin-top:12px;cursor:pointer}button:disabled{opacity:.55;cursor:default}
button.primary{background:var(--accent);color:var(--on-accent);border-color:var(--accent);font-weight:650}
a{color:var(--accent)}.card{padding:16px;border:1px solid var(--line);border-radius:14px;background:var(--panel)}
#addressPanel{margin:16px 0;overflow-wrap:anywhere}#addressPanel summary{cursor:pointer;font-weight:600}#addressPanel button{max-width:100%}#message{padding:0;white-space:pre-line;overflow-wrap:anywhere}#step{color:var(--accent);margin:14px 0 7px}#selectedNetwork{overflow-wrap:anywhere}
.actions{display:flex;flex-wrap:wrap;gap:9px}
#setupHeader{display:flex;align-items:center;justify-content:space-between;gap:10px;flex-wrap:wrap}
#setupLanguage{width:auto}
</style><main><div id="setupHeader"><small>GROVA CORE</small>
<select id="setupLanguage" aria-label="Sprache / Language"><option value="de" lang="de">Deutsch</option><option value="en" lang="en">English</option></select></div>
<h1 data-en="Set up Wi-Fi">WLAN einrichten</h1>
<p data-en="Connect your Core to a 2.4 GHz network. Controls stay local.">Verbinde den Core mit deinem 2,4-GHz-WLAN. Die Bedienung bleibt lokal.</p>
<p id="step"></p><section class="card">
<p id="message" role="status">Status wird geladen …</p>
<section id="directChoice" hidden><h2 data-en="Connect directly">Direkt verbinden</h2>
<p data-en="Use the Core over its own GROVA network. Outputs stay paused until you enable them.">Bediene den Core über sein GROVA-WLAN. Die Ausgänge bleiben bis zur Freigabe pausiert.</p>
<button id="directStart" type="button" data-en="Start direct mode">Direktmodus starten</button></section>
<form id="wifiForm"><div id="keyGroup" hidden><label for="key" data-en="GROVA network password">Passwort des GROVA-WLANs</label>
<input id="key" type="password" maxlength="12" autocomplete="off"></div>
<details id="addressPanel" hidden><summary data-en="IPv4 address on your home network">IPv4-Adresse im Heimnetz</summary>
<p id="addressInfo"></p>
<section id="addressFields" hidden>
<small>Nur in Pause. Wähle eine freie private Adresse außerhalb des DHCP-Bereichs. Das Netz 192.168.4.0/24 bleibt für die Einrichtung reserviert.</small>
<label for="stationIp">Feste IPv4-Adresse</label><input id="stationIp" inputmode="decimal" maxlength="15" placeholder="192.168.1.20">
<label for="stationMask">Netzmaske</label><input id="stationMask" inputmode="decimal" maxlength="15" value="255.255.255.0">
<label for="stationGateway">Gateway</label><input id="stationGateway" inputmode="decimal" maxlength="15" placeholder="192.168.1.1">
<label for="stationDns">DNS-Server</label><input id="stationDns" inputmode="decimal" maxlength="15" placeholder="192.168.1.1">
<div class="actions"><button id="tryAddress" type="button" disabled data-en="Test address">Adresse testen</button>
<button id="useDhcp" type="button" hidden disabled data-en="Switch back to DHCP">DHCP wieder aktivieren</button></div>
</section>
<button id="confirmAddress" type="button" hidden disabled data-en="Save static address">Feste Adresse speichern</button>
<p id="addressResult" role="status"></p><a id="addressLink" hidden rel="noreferrer"></a>
</details>
<section id="networkStep"><h2 data-en="Choose a network">WLAN auswählen</h2>
<button id="scan" type="button" data-en="Scan for networks">WLAN-Netzwerke suchen</button>
<label for="networks" data-en="Available networks">Gefundene Netzwerke</label><select id="networks"><option value="">Netzwerk auswählen</option></select>
<label for="ssid" data-en="Network name">WLAN-Name</label><input id="ssid" autocomplete="off" aria-describedby="ssidHelp" required>
<small id="ssidHelp" data-en="For a hidden network, enter the name manually.">Ein verstecktes Netzwerk kannst du von Hand eintragen.</small>
<button id="next" class="primary" type="button" data-en="Next">Weiter</button></section>
<section id="passwordStep" hidden><h2 data-en="Check connection">Verbindung prüfen</h2><p id="selectedNetwork"></p>
<label for="password" data-en="Wi-Fi password">Passwort deines WLANs</label><input id="password" type="password" maxlength="64" autocomplete="new-password">
<small data-en="Leave blank for an open network. If the test fails, the Core keeps its previous credentials.">Bei einem offenen Netzwerk bleibt das Feld leer. Bei einem Fehler bleiben die bisherigen Zugangsdaten erhalten.</small>
<div class="actions"><button type="button" id="back" data-en="Back">Zurück</button><button id="save" class="primary" type="submit" disabled>Prüfen und speichern</button></div></section></form>
<section id="resultStep" hidden><h2 data-en="Open Core">Core öffnen</h2><p id="destination"></p><a id="appLink" hidden data-en="Open local dashboard">Lokale Weboberfläche öffnen</a></section>
</section><p><a href="/" id="returnLink" hidden data-en="Back to the local dashboard">Zurück zur lokalen Weboberfläche</a></p></main>
<script>
const el=id=>document.getElementById(id);
let stage=1,busy=false,scanning=false,storageReady=false,refreshing=false,connectedIp='',pendingSsid='',attemptAt=0;
let directIp='',directAvailable=false,directBusy=false,pendingOnboarding=false;
let submitting=false,attemptGeneration=0,pendingAttempt='';
const expectedDevice=new URLSearchParams(location.hash.slice(1)).get('station');
let needsKey=false,station=null,addressBusy=false,addressLeft=false,wrongDevice=false;
const setupText={
 empty:["",""],
 step:["Schritt {0} von 3","Step {0} of 3"],
 loading:["Status wird geladen …","Loading status …"],
 save:["Prüfen und speichern","Test and save"],
 saving:["Verbindung wird geprüft …","Checking connection …"],
 choose:["Netzwerk auswählen","Choose a network"],
 address_driver:["Netzwerkeinstellung fehlgeschlagen. Prüfe die Adresse am Core.","Network setup failed. Check the address on the Core."],
 address_timeout:["Adressversuch abgebrochen. Prüfe die aktuelle IP am Core.","The address trial ended. Check the current address on the Core."],
 connection_failed:["Verbindung fehlgeschlagen. Prüfe WLAN-Name, Passwort und Reichweite.","Connection failed. Check the network name, password and signal."],
 storage_failed:["Speichern fehlgeschlagen. Bisherige Zugangsdaten bleiben erhalten.","Saving failed. Your previous credentials are still in use."],
 storage_unavailable:["Gerätespeicher nicht verfügbar.","Device storage unavailable."],
 rest_storage_failed:["Pause konnte nicht gespeichert werden. Bitte erneut versuchen.","The Core could not save Pause. Try again."],
 saved_credentials_invalid:["Gespeicherte WLAN-Daten sind ungültig.","The saved Wi-Fi credentials are invalid."],
 setup_ap_failed:["Das GROVA-WLAN konnte nicht gestartet werden.","The Core could not start its GROVA network."],
 radio201:["Das WLAN wurde nicht gefunden.","Network not found."],
 radio202:["Die Anmeldung wurde abgelehnt. Prüfe das Passwort.","Sign-in failed. Check the password."],
 radio203:["Der Router hat die Verbindung abgelehnt.","The router refused the connection."],
 radio204:["Der WLAN-Schlüsselaustausch hat zu lange gedauert.","Wi-Fi key exchange timed out."],
 radio15:["Der WLAN-Schlüsselaustausch ist fehlgeschlagen.","Wi-Fi key exchange failed."],
 failed:["Anfrage fehlgeschlagen. Prüfe den Status am Core.","Request failed. Check the status on the Core."],
 timeout:["Keine Antwort vom Core. Prüfe die Verbindung zum GROVA-WLAN.","No reply from the Core. Check your connection to its GROVA network."],
 addressLink:["Core unter {0} öffnen","Open Core at {0}"],
 directAddress:["Öffne zum Ändern die IP-Adresse direkt.","Open the IP address directly to make changes."],
 trial:["Noch {0} s. Prüfe die Kennung am Gerät. Bestätige die neue Adresse mit dem GROVA-Passwort.","{0} s left. Check the ID on the device. Confirm the new address with the GROVA password."],
 uncertain:["Speicherstand unbestätigt.","Saved settings unconfirmed."],
 fixed:["Feste Adresse gespeichert.","Static address saved."],
 auto:["Automatische Vergabe über DHCP.","Automatic address via DHCP."],
 pause:["Betrieb pausieren und laufende Tests beenden. Danach die Seite neu laden.","Pause operation and end active tests. Then reload this page."],
 enterKey:["GROVA-Passwort vom Display eingeben.","Enter the GROVA password shown on the display."],
 fourAddresses:["Vier vollständige IPv4-Adressen eintragen.","Enter four complete IPv4 addresses."],
 tryIp:["{0} für zwei Minuten testen? Bestätige die Adresse anschließend über den neuen Link.","Test {0} for two minutes? Use the new link to confirm the address."],
 saveIp:["{0} dauerhaft für {1} speichern?","Save {0} as the static address for {1}?"],
 dhcp:["Feste Adresse aufheben und DHCP verwenden? Die neue Adresse steht am Display.","Remove the static address and use DHCP? Check the display for the new address."],
 sending:["Anfrage läuft …","Sending request …"],
 confirmed:["Feste Adresse gespeichert. Der Betrieb bleibt pausiert.","Static address saved. Operation stays paused."],
 confirmSoon:["Neue Adresse in wenigen Sekunden öffnen und innerhalb von zwei Minuten bestätigen. Sonst wechselt der Core zurück.","Open the new address in a few seconds and confirm within two minutes. Otherwise the Core will switch back."],
 dhcpActive:["DHCP aktiviert. Öffne die neue Adresse vom Display.","DHCP enabled. Open the new address shown on the display."],
 lost:["Antwort fehlt. Prüfe zuerst die IP am Gerät und den Speicherstand. Die Anfrage wird nicht wiederholt.","No reply. Check the address and saved settings on the device first. This request will not be repeated."],
 wrongDevice:["Andere Gerätekennung. Prüfe die Adresse am Core, bevor du ein Passwort eingibst.","Different device ID. Check the address on the Core before entering a password."],
 connected:["Verbunden mit {0}. Die WLAN-Daten wurden gespeichert.","Connected to {0}. Wi-Fi settings saved."],
 open:["Öffne den Core im gewählten WLAN.","Open the Core on the selected network."],
 switchNetwork:["Wechsle mit deinem Handy ins gewählte WLAN. Öffne den Core anschließend über den Link.","Join the selected network on your phone. Then use the link to open the Core."],
 app:["Core öffnen · {0}","Open Core · {0}"],
 testingAddress:["Der Core testet eine feste Adresse.","The Core is testing a static address."],
 testing:["Der Core prüft die Verbindung. Bleib im GROVA-WLAN, bis der Test abgeschlossen ist.","Stay on the GROVA network while the Core checks the connection."],
 unconfirmed:["Keine neue Verbindung bestätigt. Du kannst den Test erneut starten.","No new connection confirmed. You can run the test again."],
 direct:["Der Direktmodus ist aktiv. Hier kannst du ein Heim-WLAN hinzufügen.","Direct mode is active. You can add a home network here."],
 current:["Aktuelles WLAN: {0}","Current network: {0}"],
 prompt:["Wähle dein WLAN oder gib den Namen ein.","Choose a network or enter its name."],
 rejoin:["Wechsle ins gewählte WLAN und öffne den Core unter {0}.","Join the selected network and open the Core at {0}."],
 pending:["Der Core prüft weiter. Verbinde dich bei Bedarf erneut mit dem GROVA-WLAN.","The test is still running. Reconnect to the GROVA network if needed."],
 offline:["Core nicht erreichbar. Prüfe die WLAN-Verbindung.","Core unreachable. Check your Wi-Fi connection."],
 directSaved:["Direktmodus gespeichert. Die Ausgänge sind pausiert.","Direct mode saved. Outputs are paused."],
 directStay:["Bleib mit dem GROVA-WLAN verbunden und öffne den Core.","Stay on the GROVA network and open the Core."],
 directLost:["Antwort fehlt. Prüfe den Direktmodus am Core unter {0}.","No reply. Check direct mode on the Core at {0}."],
 scanTimeout:["Die WLAN-Suche dauert zu lange. Bitte erneut suchen.","Scan timed out. Scan again."],
 scanFailed:["WLAN-Suche fehlgeschlagen. Bitte erneut suchen.","Scan failed. Scan again."],
 networks:["Wähle ein gefundenes WLAN.","Select an available network."],
 noNetworks:["Keine Netzwerke gefunden. Gib den WLAN-Namen von Hand ein.","No networks found. Enter the network name manually."],
 scanning:["Suche nach 2,4-GHz-Netzwerken …","Scanning for 2.4 GHz networks …"],
 ssidLength:["Der WLAN-Name darf maximal 32 UTF-8-Bytes haben.","The network name must fit in 32 UTF-8 bytes."],
 selected:["Gewähltes WLAN: {0}","Selected network: {0}"],
 checking:["Der Core prüft die Verbindung. Das kann bis zu 30 Sekunden dauern.","The Core is checking the connection. This can take up to 30 seconds."],
 missing:["Antwort fehlt. Der Core könnte bereits prüfen. Der Verbindungsstatus wird weiter abgefragt.","No reply. The test may have started. This page will keep checking the connection status."],
 WIFI_DIRECT_ADDRESS:["Öffne die IP-Adresse des Core direkt.","Open the IP address of the Core directly."],
 REQUEST_ORIGIN:["Bitte die GROVA-Einrichtungsseite direkt öffnen.","Open the GROVA setup page directly."],
 WIFI_SETUP_REQUEST:["Bitte die GROVA-Einrichtungsseite neu laden.","Reload the GROVA setup page."],
 WIFI_SETUP_THROTTLED:["Zu viele Versuche. Bitte 30 Sekunden warten.","Too many attempts. Wait 30 seconds."],
 WIFI_SETUP_KEY:["Setup-Passwort vom OLED eingeben (System-Seite).","Enter the setup password from the System screen on the OLED."],
 WIFI_SETUP_REJECTED:["Prüfe Zugangsdaten und Speicher. Warte, bis die laufende Prüfung beendet ist.","Check credentials and storage. Wait for any active test or scan to finish."],
 WIFI_ADDRESS_INTERFACE:["Aktuelle WLAN-IP des Core direkt öffnen.","Open the current Wi-Fi IP address directly."],
 WIFI_ADDRESS_INVALID:["Private IP, Netzmaske, Gateway und DNS prüfen.","Check the private IP, subnet mask, gateway and DNS."],
 WIFI_ADDRESS_REJECTED:["Adresse abgelehnt. Gerät, Pause, laufenden Versuch und Speicher prüfen.","Address rejected. Check device, Pause, active trial and storage."],
 WIFI_DIRECT_INTERFACE:["Mit dem GROVA-WLAN verbinden.","Join the GROVA network."],
 WIFI_DIRECT_UNAVAILABLE:["Direktmodus derzeit nicht verfügbar.","Direct mode is unavailable."],
 WIFI_SCAN_UNAVAILABLE:["Suche oder Verbindungsversuch läuft. Warte vor der nächsten Suche.","A scan or connection test may be running. Wait before scanning again."],
};
let locale='de';
const bindings=new Map();
function tr(key,...values){
 const pair=Object.hasOwn(setupText,key)?setupText[key]:setupText.failed;
 const text=locale==='en'&&pair[1]!==undefined?pair[1]:pair[0];
 return text.replace(/\{(\d+)\}/g,(_,index)=>String(values[index]??''));
}
function say(id,key,...values){
 bindings.set(id,[key,...values]);
 el(id).textContent=tr(key,...values);
}
for(const [id,label] of Object.entries({stationIp:'Static IPv4 address',stationMask:'Subnet mask',stationDns:'DNS server'})){
 el(id).labels[0].dataset.en=label;
}
const reserved=el('addressFields').querySelector('small');
const subnet=reserved.textContent.match(/[0-9.]+\/\d+/)?.[0];
reserved.dataset.en='Only in Pause. Choose an unused private address outside the DHCP range. Keep the setup network'+(subnet?' '+subnet:'')+' reserved.';
const labels=[...document.querySelectorAll('[data-en]')].map(node=>[node,node.textContent]);
function setLanguage(value,save=false){
 locale=value==='en'?'en':'de';
 document.documentElement.lang=locale;
 el('setupLanguage').value=locale;
 for(const [node,de] of labels)node.textContent=locale==='en'?node.dataset.en:de;
 for(const [id,phrase] of bindings)el(id).textContent=tr(...phrase);
 el('networks').options[0].textContent=tr('choose');
 if(station&&!addressLeft)addressInfo(station);
 if(save){try{localStorage.setItem('grova.setupLanguage',locale);}catch{}}
}
el('setupLanguage').onchange=event=>setLanguage(event.target.value,true);
function setupFailure(code,rejected=false){
 const error=Error(code);
 error.setupCode=code;
 error.rejected=rejected;
 return error;
}
function statusError(error,reason){
 if(error==='connection_failed'&&[201,202,203,204,15].includes(reason))return 'radio'+reason;
 return ['address_driver','address_timeout','connection_failed','storage_failed','storage_unavailable',
  'rest_storage_failed','saved_credentials_invalid','setup_ap_failed'].includes(error)?error:'failed';
}
function addressInfo(s){
 const hint=location.hostname!==s.ip?tr('directAddress'):
  s.address_trial?tr('trial',s.address_remaining_s):
  tr(s.address_settings_ok===false?'uncertain':s.static_saved?'fixed':'auto')+
  (s.address_available?'':' '+tr('pause'));
 el('addressInfo').textContent=s.setup_ssid+' · '+s.ip+' · '+hint;
}
function controls(){
 const pending=busy||directBusy||addressBusy||addressLeft||wrongDevice;
 el('scan').disabled=pending||scanning;el('next').disabled=pending||scanning;
 el('save').disabled=pending||scanning||!storageReady;el('back').disabled=pending;
 el('directChoice').hidden=stage!==1||!directAvailable;
 el('directStart').disabled=pending||scanning||!storageReady;
 el('wifiForm').hidden=stage===3||wrongDevice;
 el('networkStep').hidden=stage!==1||Boolean(station?.address_trial)||addressLeft;
 el('addressPanel').hidden=!station||stage!==1;
 el('keyGroup').hidden=addressLeft||!needsKey;
 el('step').hidden=wrongDevice||addressLeft||Boolean(station?.address_trial);
 el('tryAddress').disabled=pending||scanning||station?.address_available!==true;
 el('useDhcp').disabled=el('tryAddress').disabled;
 el('confirmAddress').disabled=addressBusy||wrongDevice||addressLeft||station?.address_ready!==true;
 el('passwordStep').hidden=stage!==2;el('resultStep').hidden=stage!==3;
 say('step','step',stage);
 say('save',busy?'saving':'save');
}
async function api(path,options={}){
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),8000);
 try{
  const response=await fetch(path,{...options,signal:controller.signal,cache:'no-store',headers:{'X-GROVA-Setup-Request':'1',...(options.method==='POST'||path.endsWith('/scan')?{'X-GROVA-Setup-Key':el('key').value}:{}),...options.headers}});
  const data=await response.json();
  if(!response.ok){
   const code=data?.error;
   if(typeof code==='string'&&/^(?:WIFI_|REQUEST_ORIGIN$)/.test(code)&&Object.hasOwn(setupText,code))throw setupFailure(code,true);
   throw setupFailure(path.endsWith('/address')?'WIFI_ADDRESS_REJECTED':'failed',true);
  }
  return data;
 }catch(e){if(e.name==='AbortError')throw setupFailure('timeout');throw e;}
 finally{clearTimeout(timer);}
}
function ipv4(value){
 return typeof value==='string'&&/^(?:\d{1,3}\.){3}\d{1,3}$/.test(value)&&value.split('.').every(n=>String(Number(n))===n&&Number(n)<=255);
}
function stationLink(ip){
 if(!ipv4(ip))return;
 const link=el('addressLink');
 link.href=location.protocol+'//'+ip+'/wifi#station='+station.setup_ssid;
 say('addressLink','addressLink',ip);
 link.hidden=false;
}
function renderAddress(s){
 if(addressBusy||addressLeft)return;
 const previous=station;
 station=s.requires_key&&typeof s.static_saved==='boolean'&&/^GROVA-[0-9A-F]{12}$/.test(s.setup_ssid)&&ipv4(s.ip)?s:null;
 if(!station)return;
 const trial=Boolean(s.address_trial),literal=location.hostname===s.ip;
 const panel=el('addressPanel');
 if((trial&&!previous?.address_trial)||(!previous&&expectedDevice))panel.open=true;
 el('addressFields').hidden=trial||!literal;
 el('useDhcp').hidden=!s.static_saved&&s.address_settings_ok===true;
 el('confirmAddress').hidden=!trial||!literal;
 el('addressLink').hidden=true;
 addressInfo(s);
 if(!literal)stationLink(s.ip);
}
async function changeAddress(action){
 if(!station||addressBusy||addressLeft||wrongDevice||location.hostname!==station.ip)return;
 const key=el('key');
 if(!key.value){say('addressResult','enterKey');key.focus();return;}
 const fields={action,device:station.setup_ssid};
 if(action==='try'){
  if(el('tryAddress').disabled)return;
  Object.assign(fields,{ip:el('stationIp').value,mask:el('stationMask').value,gateway:el('stationGateway').value,dns:el('stationDns').value});
  if(![fields.ip,fields.mask,fields.gateway,fields.dns].every(ipv4)){say('addressResult','fourAddresses');return;}
  if(!confirm(tr('tryIp',fields.ip)))return;
 }else if(action==='confirm'){
  if(!station.address_trial||el('confirmAddress').disabled)return;
  fields.trial=station.address_trial;
  if(!confirm(tr('saveIp',station.ip,station.setup_ssid)))return;
 }else{
  if(el('useDhcp').disabled||el('useDhcp').hidden||!confirm(tr('dhcp')))return;
  fields.confirm='1';
 }
 addressBusy=true;controls();say('addressResult','sending');
 try{
  await api('/api/v1/wifi/address',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(fields)});
  if(action==='confirm'){
   say('addressResult','confirmed');
  }else{
   addressLeft=true;
   el('addressFields').hidden=true;
   el('returnLink').hidden=true;
   el('addressInfo').textContent=station.setup_ssid;
   say('addressResult',action==='try'?'confirmSoon':'dhcpActive');
   if(action==='try')stationLink(fields.ip);
  }
 }catch(e){
  say('addressResult',e.rejected?e.setupCode:'lost');
 }finally{
  key.value='';addressBusy=false;controls();
  if(!addressLeft)await refresh();
 }
}
el('addressFields').oninput=()=>{if(!addressBusy)say('addressResult','empty');};
el('tryAddress').onclick=()=>changeAddress('try');
el('confirmAddress').onclick=()=>changeAddress('confirm');
el('useDhcp').onclick=()=>changeAddress('dhcp');
async function refresh(){
 if(refreshing||submitting||directBusy||addressBusy||addressLeft||wrongDevice)return;
 const generation=attemptGeneration;
 refreshing=true;
 try{
  const s=await api('/api/v1/wifi');
  if(generation!==attemptGeneration||addressBusy||addressLeft)return;
  if((expectedDevice&&s.setup_ssid!==expectedDevice)||(station&&station.setup_ssid!==s.setup_ssid)){
   wrongDevice=true;el('key').value='';el('returnLink').hidden=true;
   say('message','wrongDevice');
   return;
  }
  renderAddress(s);
  directIp=ipv4(s.setup_ip)?s.setup_ip:'';
  directAvailable=s.direct_available===true&&Boolean(directIp);
  storageReady=s.storage_ready;needsKey=s.requires_key;el('key').required=s.requires_key;
  el('returnLink').hidden=stage===3||!(s.direct===true||(s.connected&&s.requires_key));
  busy=s.testing;
  if(pendingSsid&&s.connected===true&&s.testing===false&&s.state==='saved'){
   if(!pendingAttempt||s.attempt!==pendingAttempt||s.ssid!==pendingSsid||!ipv4(s.ip)){
    pendingSsid='';say('message','unconfirmed');return;
   }
   pendingSsid='';connectedIp=s.ip;stage=3;el('password').value='';el('returnLink').hidden=true;
   say('message','connected',s.ssid);
   say('destination',s.requires_key?'open':'switchNetwork');
   el('appLink').href=location.protocol+'//'+connectedIp+'/'+(pendingOnboarding?'#onboarding':'');say('appLink','app',connectedIp);el('appLink').hidden=false;
  }else if(s.error){
   pendingSsid='';
   say('message',statusError(s.error,s.disconnect_reason));
  }else if(s.address_trial){
   say('message','testingAddress');
  }else if(s.testing){
   say('message','testing');
  }else if(pendingSsid&&Date.now()-attemptAt<12000){
   busy=true;
  }else if(pendingSsid){
   pendingSsid='';say('message','unconfirmed');
  }else if(!scanning&&stage===1){
   say('message',s.direct?'direct':s.connected?'current':'prompt',s.ssid);
  }
 }catch(e){
  if(generation!==attemptGeneration)return;
  if(station)station.address_ready=station.address_available=false;
  if(connectedIp){say('message','rejoin',connectedIp);}
  else{
   if(pendingSsid&&Date.now()-attemptAt>=45000){pendingSsid='';busy=false;}
   say('message',pendingSsid?'pending':'offline');
  }
 }finally{refreshing=false;controls();}
}
el('directStart').onclick=async()=>{
 if(!directAvailable||busy||directBusy||scanning||!storageReady)return;
 directBusy=true;controls();
 const address=directIp;
 try{
  await api('/api/v1/wifi/direct',{method:'POST'});
  stage=3;el('returnLink').hidden=true;
  say('message','directSaved');
  say('destination','directStay');
  el('appLink').href=location.protocol+'//'+address+'/#onboarding';say('appLink','app',address);el('appLink').hidden=false;
 }catch(e){
  say('message',e.rejected?e.setupCode:'directLost',address);
 }finally{directBusy=false;controls();}
};
async function scanResults(started){
 if(Date.now()-started>25000)throw setupFailure('scanTimeout');
 const data=await api('/api/v1/wifi/scan');
 if(data.scanning){await new Promise(resolve=>setTimeout(resolve,1000));return scanResults(started);}
 if(data.error)throw setupFailure('scanFailed');
 const list=el('networks'),seen=new Set();
 list.replaceChildren(new Option(tr('choose'),''));
 for(const n of data.networks){if(seen.has(n.ssid))continue;seen.add(n.ssid);list.add(new Option(n.ssid,n.ssid));}
 say('message',seen.size?'networks':'noNetworks');
}
el('scan').onclick=async()=>{
 if(busy||directBusy||scanning||!el('key').reportValidity())return;
 scanning=true;controls();say('message','scanning');
 try{await api('/api/v1/wifi/scan',{method:'POST'});await scanResults(Date.now());}
 catch(e){say('message',e.setupCode||'failed');}
 finally{scanning=false;controls();}
};
el('networks').onchange=()=>{if(el('networks').value)el('ssid').value=el('networks').value;};
el('next').onclick=()=>{
 if(busy||directBusy||scanning||!el('ssid').reportValidity()||!el('key').reportValidity())return;
 if(new TextEncoder().encode(el('ssid').value).length>32){say('message','ssidLength');return;}
 stage=2;say('selectedNetwork','selected',el('ssid').value);say('message','empty');controls();el('password').focus();
};
el('back').onclick=()=>{stage=1;el('password').value='';say('message','empty');controls();el('ssid').focus();};
el('wifiForm').onsubmit=async e=>{
 e.preventDefault();
 if(wrongDevice||addressBusy||addressLeft||el('addressPanel').open&&document.activeElement?.closest('#addressPanel'))return;
 if(stage===1){el('next').click();return;}
 if(busy||directBusy||scanning||!storageReady)return;
 const ssid=el('ssid').value,password=el('password').value;
 ++attemptGeneration;submitting=true;pendingAttempt='';
 pendingSsid=ssid;pendingOnboarding=directAvailable;attemptAt=Date.now();busy=true;controls();
 say('message','checking');
 try{
  const reply=await api('/api/v1/wifi',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({ssid,password})});
  if(reply.ok!==true||typeof reply.attempt!=='string'||!/^[0-9a-f]{16}$/.test(reply.attempt))throw setupFailure('missing');
  pendingAttempt=reply.attempt;
 }
 catch(e){
  if(e.rejected){pendingSsid='';busy=false;say('message',e.setupCode||'failed');}
  else say('message','missing');
  controls();
  return;
 }finally{submitting=false;}
 await refresh();
};
say('message','loading');
try{setLanguage(localStorage.getItem('grova.setupLanguage'));}catch{setLanguage('de');}
controls();refresh();setInterval(()=>{if(busy||pendingSsid)refresh();},1500);
</script></html>
)HTML";

static String quoted(const String& value) {
  String out = "\"";
  for (size_t i = 0; i < value.length(); ++i) {
    const unsigned char c = value[i];
    if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
    else if (c < 32) { char esc[7]; snprintf(esc, sizeof(esc), "\\u%04x", c); out += esc; }
    else out += static_cast<char>(c);
  }
  out += '"'; return out;
}

static bool onSetupAp(WebServer& server) {
  return wifiOTA_setupActive() && server.client().localIP() == WiFi.softAPIP();
}

static bool onDirectAddress(WebServer& server) {
  if (!onSetupAp(server)) return false;
  const String host = server.header("Host");
  String address = WiFi.softAPIP().toString();
  return address.length() && (host == address.c_str() || (address.concat(founderHttp::DefaultPort) && host == address.c_str()));
}

static bool rejectDirectAddress(WebServer& server) {
  if (!wifiOTA_directMode() || onDirectAddress(server)) return false;
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(403, "application/json",
                R"({"message":"Use the controller's direct IP address","error":"WIFI_DIRECT_ADDRESS"})");
  return true;
}

bool wifiWeb_setupRequest(WebServer& server) {
  if (wifiOTA_directMode()) return !onDirectAddress(server);
  return wifiOTA_requiresSetup() || onSetupAp(server);
}

void wifiWeb_page(WebServer& server) {
  if (rejectDirectAddress(server)) return;
  server.sendHeader("Cache-Control", "no-store");
#if defined(GROVA_FOUNDER_APP)
  founderHttp::protectPage(server);
#else
  server.sendHeader("X-Content-Type-Options", "nosniff");
#endif
  server.send_P(200, "text/html; charset=utf-8", PAGE);
}

static bool apAuthorization(WebServer& server) {
#if defined(GROVA_FOUNDER_APP)
  return onSetupAp(server);
#else
  (void)server;
  return false;
#endif
}
static bool authorize(WebServer& server) {
  if (rejectDirectAddress(server)) return false;
#if defined(GROVA_FOUNDER_APP)
  if (!founderHttp::requestOriginAllowed(server)) {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(403, "application/json",
                  R"({"message":"Bitte die GROVA-Einrichtungsseite direkt öffnen.","error":"REQUEST_ORIGIN"})");
    return false;
  }
#endif
  // AP clients already know the WPA password. Retain a non-simple header to
  // reject browser cross-origin form requests; do not allow CORS preflights.
  if (apAuthorization(server)) {
    if (server.header("X-GROVA-Setup-Request") == "1") return true;
    server.send_P(403, "application/json",
                  R"({"message":"Bitte die GROVA-Einrichtungsseite neu laden.","error":"WIFI_SETUP_REQUEST"})");
    return false;
  }
  static unsigned failures = 0;
  static uint32_t failedAt = 0;
  if (millis() - failedAt >= 30000UL) failures = 0;
  if (failures >= 5) {
    server.send_P(429, "application/json",
                  R"({"message":"Zu viele Versuche. Bitte 30 Sekunden warten.","error":"WIFI_SETUP_THROTTLED"})");
    return false;
  }
  // Custom header is never permitted by CORS and secrets are not placed in URLs.
  if (server.header("X-GROVA-Setup-Key") != wifiOTA_setupPassword()) {
    ++failures; failedAt = millis();
    server.send_P(403, "application/json",
                  R"({"message":"Setup-Passwort vom OLED eingeben (System-Seite).","error":"WIFI_SETUP_KEY"})");
    return false;
  }
  failures = 0; return true;
}

void wifiWeb_register(WebServer& server) {
  static const char* headers[] = {
      "Host", "X-GROVA-Setup-Key", "Content-Type", "X-GROVA-Setup-Request", "X-GROVA-Local-Request",
#if defined(GROVA_FOUNDER_APP)
      "Origin", "Sec-Fetch-Site", "Accept-Encoding", "X-GROVA-Core",
#endif
  };
  server.collectHeaders(headers, sizeof(headers) / sizeof(*headers));
  server.on("/wifi", HTTP_GET, [&server]() { wifiWeb_page(server); });
  server.on("/api/v1/wifi", HTTP_GET, [&server]() {
    if (rejectDirectAddress(server)) return;
    server.sendHeader("Cache-Control", "no-store");
    String json = "{\"requires_key\":"; json += apAuthorization(server) ? "false" : "true";
    json += ",\"state\":"; json += quoted(wifiOTA_setupState());
    if (*wifiOTA_credentialAttempt()) {
      json += ",\"attempt\":"; json += quoted(wifiOTA_credentialAttempt());
    }
    json += ",\"error\":"; json += quoted(wifiOTA_setupError());
    json += ",\"connected\":"; json += wifiOTA_isConnected() && !wifiOTA_isTesting() ? "true" : "false";
    json += ",\"disconnect_reason\":"; json += wifiOTA_disconnectReason();
    json += ",\"testing\":"; json += wifiOTA_isTesting() ? "true" : "false";
    json += ",\"storage_ready\":"; json += wifiOTA_storageReady() ? "true" : "false";
    json += ",\"setup_close_delay_s\":"; json += wifiOTA_setupCloseDelayMs() / 1000;
    json += ",\"setup_ssid\":"; json += quoted(wifiOTA_setupSSID());
#if defined(GROVA_FOUNDER_APP)
    if (!onSetupAp(server) && !wifiOTA_directMode() && wifiOTA_isConnected()) {
      json += ",\"static_saved\":"; json += wifiOTA_savedStatic() ? "true" : "false";
      json += ",\"address_settings_ok\":"; json += wifiOTA_addressSettingsOk() ? "true" : "false";
      json += ",\"address_available\":"; json += wifiOTA_canStartAddress() ? "true" : "false";
      if (*wifiOTA_addressTrial()) {
        json += ",\"address_remaining_s\":"; json += wifiOTA_addressSeconds();
        json += ",\"address_trial\":"; json += quoted(wifiOTA_addressTrial());
        json += ",\"address_ready\":"; json += wifiOTA_canConfirmAddress() ? "true" : "false";
      }
    }
    json += ",\"direct\":"; json += wifiOTA_directMode() ? "true" : "false";
    json += ",\"direct_available\":"; json += wifiOTA_requiresSetup() && apAuthorization(server) &&
      wifiOTA_storageReady() && !wifiOTA_isTesting() ? "true" : "false";
    json += ",\"setup_ip\":"; json += quoted(wifiOTA_setupIP());
#endif
    json += ",\"ssid\":"; json += quoted(wifiOTA_savedSSID());
    json += ",\"ip\":"; json += quoted(wifiOTA_getIP()); json += "}";
    server.send(200, "application/json", json);
  });
  server.on("/api/v1/wifi", HTTP_POST, [&server]() {
    if (!authorize(server)) return;
    String ssid = server.arg("ssid"), password = server.arg("password");
    if (ssid.length() != strlen(ssid.c_str()) || password.length() != strlen(password.c_str()) ||
        !wifiOTA_submit(ssid.c_str(), password.c_str())) {
      server.send_P(400, "application/json",
                    R"({"message":"Ungueltige WLAN-Daten, Speicher nicht bereit oder Scan/Verbindungstest laeuft bereits.","error":"WIFI_SETUP_REJECTED"})");
      return;
    }
    String reply = "{\"ok\":true,\"attempt\":";
    reply += quoted(wifiOTA_credentialAttempt()); reply += "}";
    server.send(202, "application/json", reply);
  });
#if defined(GROVA_FOUNDER_APP)
  server.on("/api/v1/wifi/address", HTTP_POST, [&server]() {
    server.sendHeader("Cache-Control", "no-store");
    const IPAddress local = server.client().localIP();
    String address = local.toString();
    const String host = server.header("Host");
    if (onSetupAp(server) || !wifiOTA_isConnected() || !(local == WiFi.localIP()) ||
        !address.length() || !(host == address.c_str() || (address.concat(founderHttp::DefaultPort) && host == address.c_str()))) {
      server.send_P(403, "application/json",
                    R"({"message":"Aktuelle WLAN-IP des Core direkt öffnen.","error":"WIFI_ADDRESS_INTERFACE"})");
      return;
    }
    if (!authorize(server)) return;
    const String device = server.arg("device"), action = server.arg("action");
    const int count = server.args();
    if (device == wifiOTA_setupSSID()) {
      if (count == 6 && action == "try") {
        const String ip = server.arg("ip"), gateway = server.arg("gateway");
        const String mask = server.arg("mask"), dns = server.arg("dns");
        stationIpv4::Settings next{};
        if (!stationIpv4::parseSettings(ip.c_str(), gateway.c_str(), mask.c_str(), dns.c_str(), next)) {
          server.send_P(400, "application/json",
                        R"({"message":"Private IP, Netzmaske, Gateway und DNS prüfen.","error":"WIFI_ADDRESS_INVALID"})");
          return;
        }
        if (wifiOTA_startAddress(next)) {
          server.send(202, "application/json", "{\"ok\":true}");
          return;
        }
      } else if (count == 3 && action == "confirm" && wifiOTA_confirmAddress(server.arg("trial").c_str())) {
        server.send(200, "application/json", "{\"ok\":true}");
        return;
      } else if (count == 3 && action == "dhcp" && server.arg("confirm") == "1" && wifiOTA_useDhcp()) {
        server.send(202, "application/json", "{\"ok\":true}");
        return;
      }
    }
    server.send_P(409, "application/json",
                  R"({"message":"Gerät, Pause, laufenden Versuch und Speicher prüfen.","error":"WIFI_ADDRESS_REJECTED"})");
  });
  server.on("/api/v1/wifi/direct", HTTP_POST, [&server]() {
    server.sendHeader("Cache-Control", "no-store");
    if (!apAuthorization(server)) {
      server.send_P(403, "application/json",
                    R"({"message":"Mit dem GROVA-WLAN verbinden.","error":"WIFI_DIRECT_INTERFACE"})");
      return;
    }
    if (!authorize(server)) return;
    if (!wifiOTA_useDirect()) {
      server.send_P(409, "application/json",
                    R"({"message":"Direktmodus derzeit nicht verfügbar.","error":"WIFI_DIRECT_UNAVAILABLE"})");
      return;
    }
    server.send(200, "application/json", R"({"ok":true})");
  });
#endif
  server.on("/api/v1/wifi/scan", HTTP_POST, [&server]() {
    if (!authorize(server)) return;
    if (!wifiOTA_startScan()) {
      server.send_P(409, "application/json",
                    R"({"message":"Scan/Verbindung laeuft oder Scan zu schnell wiederholt. Bitte warten.","error":"WIFI_SCAN_UNAVAILABLE"})");
      return;
    }
    server.send(202, "application/json", "{\"ok\":true}");
  });
  server.on("/api/v1/wifi/scan", HTTP_GET, [&server]() {
    server.sendHeader("Cache-Control", "no-store");
    if (!authorize(server)) return;
    const int count = WiFi.scanComplete();
    String json = "{\"error\":"; json += count < WIFI_SCAN_RUNNING ? "\"WLAN-Suche fehlgeschlagen. Bitte erneut suchen.\"" : "\"\"";
    json += ",\"scanning\":"; json += count == WIFI_SCAN_RUNNING ? "true" : "false";
    json += ",\"networks\":[";
    bool comma = false;
    for (int i = 0; i < count && i < 30; ++i) {
      const String ssid = WiFi.SSID(i);
      if (!ssid.length()) continue;
      if (comma) json += ',';
      comma = true;
      json += "{\"ssid\":"; json += quoted(ssid);
      json += ",\"rssi\":"; json += WiFi.RSSI(i);
      json += ",\"secure\":"; json += WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true";
      json += "}";
    }
    json += "]}"; server.send(200, "application/json", json);
  });
}
