#include <Arduino.h>
#include <WiFi.h>
#include "modules/wifi_web.h"
#include "modules/wifi_ota.h"
#if defined(GROVA_FOUNDER_APP)
#include "modules/request_origin.h"
#endif

static const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="de"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>GROVA WLAN einrichten</title><style>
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
</style><main><small>GROVA CORE</small><h1>WLAN einrichten</h1>
<p>Verbinde den Core mit deinem 2,4-GHz-WLAN. Die Bedienung bleibt lokal.</p>
<p id="step"></p><section class="card">
<p id="message" role="status">Status wird geladen …</p>
<section id="directChoice" hidden><h2>Direkt verbinden</h2>
<p>Bediene den Core über sein GROVA-WLAN. Die Ausgänge bleiben bis zur Freigabe pausiert.</p>
<button id="directStart" type="button">Direktmodus starten</button></section>
<form id="wifiForm"><div id="keyGroup" hidden><label for="key">Passwort des GROVA-WLANs</label>
<input id="key" type="password" maxlength="12" autocomplete="off"></div>
<details id="addressPanel" hidden><summary>IPv4-Adresse im Heimnetz</summary>
<p id="addressInfo"></p>
<section id="addressFields" hidden>
<small>Nur in Pause. Wähle eine freie private Adresse außerhalb des DHCP-Bereichs. Das Netz 192.168.4.0/24 bleibt für die Einrichtung reserviert.</small>
<label for="stationIp">Feste IPv4-Adresse</label><input id="stationIp" inputmode="decimal" maxlength="15" placeholder="192.168.1.20">
<label for="stationMask">Netzmaske</label><input id="stationMask" inputmode="decimal" maxlength="15" value="255.255.255.0">
<label for="stationGateway">Gateway</label><input id="stationGateway" inputmode="decimal" maxlength="15" placeholder="192.168.1.1">
<label for="stationDns">DNS-Server</label><input id="stationDns" inputmode="decimal" maxlength="15" placeholder="192.168.1.1">
<div class="actions"><button id="tryAddress" type="button" disabled>Adresse testen</button>
<button id="useDhcp" type="button" hidden disabled>DHCP wieder aktivieren</button></div>
</section>
<button id="confirmAddress" type="button" hidden disabled>Feste Adresse speichern</button>
<p id="addressResult" role="status"></p><a id="addressLink" hidden rel="noreferrer"></a>
</details>
<section id="networkStep"><h2>WLAN auswählen</h2>
<button id="scan" type="button">WLAN-Netzwerke suchen</button>
<label for="networks">Gefundene Netzwerke</label><select id="networks"><option value="">Netzwerk auswählen</option></select>
<label for="ssid">WLAN-Name</label><input id="ssid" autocomplete="off" aria-describedby="ssidHelp" required>
<small id="ssidHelp">Ein verstecktes Netzwerk kannst du von Hand eintragen.</small>
<button id="next" class="primary" type="button">Weiter</button></section>
<section id="passwordStep" hidden><h2>Verbindung prüfen</h2><p id="selectedNetwork"></p>
<label for="password">Passwort deines WLANs</label><input id="password" type="password" maxlength="64" autocomplete="new-password">
<small>Bei einem offenen Netzwerk bleibt das Feld leer. Bei einem Fehler bleiben die bisherigen Zugangsdaten erhalten.</small>
<div class="actions"><button type="button" id="back">Zurück</button><button id="save" class="primary" type="submit" disabled>Prüfen und speichern</button></div></section></form>
<section id="resultStep" hidden><h2>Core öffnen</h2><p id="destination"></p><a id="appLink" hidden>Lokale Weboberfläche öffnen</a></section>
</section><p><a href="/" id="returnLink" hidden>Zurück zur lokalen Weboberfläche</a></p></main>
<script>
const el=id=>document.getElementById(id);
let stage=1,busy=false,scanning=false,storageReady=false,refreshing=false,connectedIp='',pendingSsid='',attemptAt=0;
let directIp='',directAvailable=false,directBusy=false,pendingOnboarding=false;
const expectedDevice=new URLSearchParams(location.hash.slice(1)).get('station');
let needsKey=false,station=null,addressBusy=false,addressLeft=false,wrongDevice=false;
const errors={
 address_driver:'Netzwerkeinstellung fehlgeschlagen. Prüfe die Adresse am Core.',
 address_timeout:'Adressversuch abgebrochen. Prüfe die aktuelle IP am Core.',
 connection_failed:'Verbindung fehlgeschlagen. Prüfe WLAN-Name, Passwort und Reichweite.',
 storage_failed:'Speichern fehlgeschlagen. Bisherige Zugangsdaten bleiben erhalten.',
 storage_unavailable:'Gerätespeicher nicht verfügbar.',
 rest_storage_failed:'Pause konnte nicht gespeichert werden. Bitte erneut versuchen.',
 saved_credentials_invalid:'Gespeicherte WLAN-Daten sind ungültig.',
 setup_ap_failed:'Das GROVA-WLAN konnte nicht gestartet werden.'
};
const radioErrors={201:'Das WLAN wurde nicht gefunden.',202:'Die Anmeldung wurde abgelehnt. Prüfe das Passwort.',203:'Der Router hat die Verbindung abgelehnt.',204:'Der WLAN-Schlüsselaustausch hat zu lange gedauert.',15:'Der WLAN-Schlüsselaustausch ist fehlgeschlagen.'};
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
 el('step').textContent='Schritt '+stage+' von 3';
 el('save').textContent=busy?'Verbindung wird geprüft …':'Prüfen und speichern';
}
async function api(path,options={}){
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),8000);
 try{
  const response=await fetch(path,{...options,signal:controller.signal,cache:'no-store',headers:{'X-GROVA-Setup-Request':'1',...(options.method==='POST'||path.endsWith('/scan')?{'X-GROVA-Setup-Key':el('key').value}:{}),...options.headers}});
  const data=await response.json();
  if(!response.ok){const error=Error(data.message||'Anfrage fehlgeschlagen');error.rejected=true;throw error;}
  return data;
 }catch(e){if(e.name==='AbortError')throw Error('Keine Antwort vom Core. Prüfe die Verbindung zum GROVA-WLAN.');throw e;}
 finally{clearTimeout(timer);}
}
function ipv4(value){
 return typeof value==='string'&&/^(?:\d{1,3}\.){3}\d{1,3}$/.test(value)&&value.split('.').every(n=>String(Number(n))===n&&Number(n)<=255);
}
function stationLink(ip){
 if(!ipv4(ip))return;
 const link=el('addressLink');
 link.href='http://'+ip+'/wifi#station='+station.setup_ssid;
 link.textContent='Core unter '+ip+' öffnen';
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
 const hint=!literal?'Öffne zum Ändern die IP-Adresse direkt.':
  trial?'Noch '+s.address_remaining_s+' s. Prüfe die Kennung am Gerät. Bestätige die neue Adresse mit dem GROVA-Passwort.':
  (s.address_settings_ok===false?'Speicherstand unbestätigt. ':s.static_saved?'Feste Adresse gespeichert. ':'Automatische Vergabe über DHCP. ')+
  (s.address_available?'':'Betrieb pausieren und laufende Tests beenden. Danach die Seite neu laden.');
 el('addressInfo').textContent=s.setup_ssid+' · '+s.ip+' · '+hint;
 if(!literal)stationLink(s.ip);
}
async function changeAddress(action){
 if(!station||addressBusy||addressLeft||wrongDevice||location.hostname!==station.ip)return;
 const result=el('addressResult'),key=el('key');
 if(!key.value){result.textContent='GROVA-Passwort vom Display eingeben.';key.focus();return;}
 const fields={action,device:station.setup_ssid};
 if(action==='try'){
  if(el('tryAddress').disabled)return;
  Object.assign(fields,{ip:el('stationIp').value,mask:el('stationMask').value,gateway:el('stationGateway').value,dns:el('stationDns').value});
  if(![fields.ip,fields.mask,fields.gateway,fields.dns].every(ipv4)){result.textContent='Vier vollständige IPv4-Adressen eintragen.';return;}
  if(!confirm(fields.ip+' für zwei Minuten testen? Bestätige die Adresse anschließend über den neuen Link.'))return;
 }else if(action==='confirm'){
  if(!station.address_trial||el('confirmAddress').disabled)return;
  fields.trial=station.address_trial;
  if(!confirm(station.ip+' dauerhaft für '+station.setup_ssid+' speichern?'))return;
 }else{
  if(el('useDhcp').disabled||el('useDhcp').hidden||!confirm('Feste Adresse aufheben und DHCP verwenden? Die neue Adresse steht am Display.'))return;
  fields.confirm='1';
 }
 addressBusy=true;controls();result.textContent='Anfrage läuft …';
 try{
  await api('/api/v1/wifi/address',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(fields)});
  if(action==='confirm'){
   result.textContent='Feste Adresse gespeichert. Der Betrieb bleibt pausiert.';
  }else{
   addressLeft=true;
   el('addressFields').hidden=true;
   el('returnLink').hidden=true;
   el('addressInfo').textContent=station.setup_ssid;
   result.textContent=action==='try'?'Neue Adresse in wenigen Sekunden öffnen und innerhalb von zwei Minuten bestätigen. Sonst wechselt der Core zurück.':'DHCP aktiviert. Öffne die neue Adresse vom Display.';
   if(action==='try')stationLink(fields.ip);
  }
 }catch(e){
  result.textContent=e.rejected?e.message:'Antwort fehlt. Prüfe zuerst die IP am Gerät und den Speicherstand. Die Anfrage wird nicht wiederholt.';
 }finally{
  key.value='';addressBusy=false;controls();
  if(!addressLeft)await refresh();
 }
}
el('addressFields').oninput=()=>{if(!addressBusy)el('addressResult').textContent='';};
el('tryAddress').onclick=()=>changeAddress('try');
el('confirmAddress').onclick=()=>changeAddress('confirm');
el('useDhcp').onclick=()=>changeAddress('dhcp');
async function refresh(){
 if(refreshing||directBusy||addressBusy||addressLeft||wrongDevice)return;
 refreshing=true;
 try{
  const s=await api('/api/v1/wifi');
  if(addressBusy||addressLeft)return;
  if((expectedDevice&&s.setup_ssid!==expectedDevice)||(station&&station.setup_ssid!==s.setup_ssid)){
   wrongDevice=true;el('key').value='';el('returnLink').hidden=true;
   el('message').textContent='Andere Gerätekennung. Prüfe die Adresse am Core, bevor du ein Passwort eingibst.';
   return;
  }
  renderAddress(s);
  directIp=/^(?:\d{1,3}\.){3}\d{1,3}$/.test(s.setup_ip)?s.setup_ip:'';
  directAvailable=s.direct_available===true&&Boolean(directIp);
  storageReady=s.storage_ready;needsKey=s.requires_key;el('key').required=s.requires_key;
  el('returnLink').hidden=stage===3||!(s.direct===true||(s.connected&&s.requires_key));
  busy=s.testing;
  if(pendingSsid&&s.connected&&s.state==='saved'&&s.ssid===pendingSsid){
   pendingSsid='';connectedIp=s.ip;stage=3;el('password').value='';el('returnLink').hidden=true;
   el('message').textContent='Verbunden mit '+s.ssid+'. Die WLAN-Daten wurden gespeichert.';
   el('destination').textContent=s.requires_key?'Öffne den Core im gewählten WLAN.':'Wechsle mit deinem Handy ins gewählte WLAN. Öffne den Core anschließend über den Link.';
   if(connectedIp&&connectedIp!=='-'){el('appLink').href='http://'+connectedIp+'/'+(pendingOnboarding?'#onboarding':'');el('appLink').textContent='Core öffnen · '+connectedIp;el('appLink').hidden=false;}
  }else if(s.error){
   pendingSsid='';
   el('message').textContent=((s.error==='connection_failed'&&radioErrors[s.disconnect_reason])||errors[s.error]||s.error);
  }else if(s.address_trial){
   el('message').textContent='Der Core testet eine feste Adresse.';
  }else if(s.testing){
   el('message').textContent='Der Core prüft die Verbindung. Bleib im GROVA-WLAN, bis der Test abgeschlossen ist.';
  }else if(pendingSsid&&Date.now()-attemptAt<12000){
   busy=true;
  }else if(pendingSsid){
   pendingSsid='';el('message').textContent='Keine neue Verbindung bestätigt. Du kannst den Test erneut starten.';
  }else if(!scanning&&stage===1){
   el('message').textContent=s.direct?'Der Direktmodus ist aktiv. Hier kannst du ein Heim-WLAN hinzufügen.':
     s.connected?'Aktuelles WLAN: '+s.ssid:'Wähle dein WLAN oder gib den Namen ein.';
  }
 }catch(e){
  if(station)station.address_ready=station.address_available=false;
  if(connectedIp){el('message').textContent='Wechsle ins gewählte WLAN und öffne den Core unter '+connectedIp+'.';}
  else{
   if(pendingSsid&&Date.now()-attemptAt>=45000){pendingSsid='';busy=false;}
   el('message').textContent=pendingSsid?'Der Core prüft weiter. Verbinde dich bei Bedarf erneut mit dem GROVA-WLAN.':'Core nicht erreichbar. Prüfe die WLAN-Verbindung.';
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
  el('message').textContent='Direktmodus gespeichert. Die Ausgänge sind pausiert.';
  el('destination').textContent='Bleib mit dem GROVA-WLAN verbunden und öffne den Core.';
  el('appLink').href='http://'+address+'/#onboarding';el('appLink').textContent='Core öffnen · '+address;el('appLink').hidden=false;
 }catch(e){
  el('message').textContent=e.rejected?e.message:'Antwort fehlt. Prüfe den Direktmodus am Core unter '+address+'.';
 }finally{directBusy=false;controls();}
};
async function scanResults(started){
 if(Date.now()-started>25000)throw Error('Die WLAN-Suche dauert zu lange. Bitte erneut suchen.');
 const data=await api('/api/v1/wifi/scan');
 if(data.scanning){await new Promise(resolve=>setTimeout(resolve,1000));return scanResults(started);}
 if(data.error)throw Error(data.error);
 const list=el('networks'),seen=new Set();
 list.replaceChildren(new Option('Netzwerk auswählen',''));
 for(const n of data.networks){if(seen.has(n.ssid))continue;seen.add(n.ssid);list.add(new Option(n.ssid,n.ssid));}
 el('message').textContent=seen.size?'Wähle ein gefundenes WLAN.':'Keine Netzwerke gefunden. Gib den WLAN-Namen von Hand ein.';
}
el('scan').onclick=async()=>{
 if(busy||directBusy||scanning||!el('key').reportValidity())return;
 scanning=true;controls();el('message').textContent='Suche nach 2,4-GHz-Netzwerken …';
 try{await api('/api/v1/wifi/scan',{method:'POST'});await scanResults(Date.now());}
 catch(e){el('message').textContent=e.message;}
 finally{scanning=false;controls();}
};
el('networks').onchange=()=>{if(el('networks').value)el('ssid').value=el('networks').value;};
el('next').onclick=()=>{
 if(busy||directBusy||scanning||!el('ssid').reportValidity()||!el('key').reportValidity())return;
 if(new TextEncoder().encode(el('ssid').value).length>32){el('message').textContent='Der WLAN-Name darf maximal 32 UTF-8-Bytes haben.';return;}
 stage=2;el('selectedNetwork').textContent='Gewähltes WLAN: '+el('ssid').value;el('message').textContent='';controls();el('password').focus();
};
el('back').onclick=()=>{stage=1;el('password').value='';el('message').textContent='';controls();el('ssid').focus();};
el('wifiForm').onsubmit=async e=>{
 e.preventDefault();
 if(wrongDevice||addressBusy||addressLeft||el('addressPanel').open&&document.activeElement?.closest('#addressPanel'))return;
 if(stage===1){el('next').click();return;}
 if(busy||directBusy||scanning||!storageReady)return;
 const ssid=el('ssid').value,password=el('password').value;
 pendingSsid=ssid;pendingOnboarding=directAvailable;attemptAt=Date.now();busy=true;controls();
 el('message').textContent='Der Core prüft die Verbindung. Das kann bis zu 30 Sekunden dauern.';
 try{await api('/api/v1/wifi',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({ssid,password})});await refresh();}
 catch(e){
  if(e.rejected){pendingSsid='';busy=false;el('message').textContent=e.message;}
  else el('message').textContent='Antwort fehlt. Der Core könnte bereits prüfen. Der Verbindungsstatus wird weiter abgefragt.';
  controls();
 }
};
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
  return address.length() && (host == address.c_str() || (address.concat(":80") && host == address.c_str()));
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
    server.send(202, "application/json", "{\"ok\":true}");
  });
#if defined(GROVA_FOUNDER_APP)
  server.on("/api/v1/wifi/address", HTTP_POST, [&server]() {
    server.sendHeader("Cache-Control", "no-store");
    const IPAddress local = server.client().localIP();
    String address = local.toString();
    const String host = server.header("Host");
    if (onSetupAp(server) || !wifiOTA_isConnected() || !(local == WiFi.localIP()) ||
        !address.length() || !(host == address.c_str() || (address.concat(":80") && host == address.c_str()))) {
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
