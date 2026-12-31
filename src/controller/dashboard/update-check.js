// The Core captures these values once before it confirms a pending OTA slot.
// Subsequent live readings must not retroactively change individual results.
function renderUpdateCheck(){
 const card=el('updateCheck'),t=studioText;
 const report=state?.update_self_test,ota=state?.firmware_ota;
 card.hidden=!connected||coreChanged||!report;
 if(card.hidden){card.open=false;card.removeAttribute('data-session');return;}
 const checks=[
  ['image','Firmware lesbar','Readable firmware'],
  ['settings','Einstellungen geladen','Settings loaded'],
  ['pause','Pause beim Start','Paused at boot'],
  ['drivers','Ausgangstreiber bereit','Output drivers ready'],
  ['idle','Ausgänge und Lüfter laut Steuerung aus','Outputs and fans commanded off'],
  ['confirmed','Startpartition bestätigt','Boot slot confirmed']
 ];
 const ok=checks.every(([key])=>report[key]===true)&&ota?.acceptance==='accepted'&&
  ota.state==='valid'&&['ota_0','ota_1'].includes(ota.running_slot)&&!state.ota_rollback;
 const id=state.boot_session_id;
 if(card.dataset.session!==id||card.dataset.ok!==String(ok))card.open=!ok;
 card.dataset.ok=String(ok);card.dataset.session=id;
 el('updateTitle').textContent=t('Selbsttest nach Update','Post-update self-test')+' · '+
  (ok?t('Bestanden','Passed'):t('Prüfung erforderlich','Check required'));
 const list=el('updateResults');
 list.replaceChildren();
 for(const [key,de,en] of checks){
  row(list,t(de,en),report[key]===true?'OK':report[key]===false?
   key==='confirmed'?t('Nicht bestätigt','Unconfirmed'):t('Fehler','Failed'):t('Unbekannt','Unknown'));
 }
 studioItem(list,'p',ok?t('Prüfe die Messwerte vor der manuellen Freigabe.','Review readings before manual release.'):
  t('Prüfe die Startdiagnose. Betrieb nicht freigeben.','Check boot diagnostics. Keep operation paused.'),'sub');
}
