let uiLanguage='de';
function uiText(key){return localizedCaption(uiCaptions,key,uiLanguage);}
function syncUiLanguage(){
 const same=[eventLanguage,periodLanguage,bootLanguage,el('panelGuideLocale').value].every(lang=>lang===uiLanguage);
 el('uiLanguage').value=same?uiLanguage:'';
}
function savedLanguage(key,fallback){
 try{
  const value=localStorage.getItem('grova.'+key);
  if(value==='de'||value==='en')return value;
 }catch{}
 return fallback;
}
function setUiLanguage(value,save=false){
 uiLanguage=value==='en'?'en':'de';
 document.documentElement.lang=uiLanguage;
 renderAccess();
 const t=uiText,nav=document.querySelector('nav'),skip=document.querySelector('.skip-link');
 nav.lang=skip.lang=el('uiLanguageBar').lang=el('uiLanguageScope').lang=el('onboarding').lang=uiLanguage;
 nav.setAttribute('aria-label',t('navigation'));
 skip.textContent=t('skip');
 el('appContent').setAttribute('aria-label',t('content'));
 el('uiLanguage').options[0].textContent=t('mixed');
 el('uiLanguageScope').textContent=t('scope');
 for(const key of ['overview','manage','sensors','history','settings']){
  const view=el('view-'+key),heading=view.querySelector('h2');
  el('nav-'+key).lastChild.textContent=t(key);
  view.setAttribute('aria-label',t(key==='settings'?'settingsRegion':key));
  heading.textContent=t(key);
  heading.lang=uiLanguage;
 }
 for(const id of ['onboardingTitle','onboardingDevice','onboardingProfile','onboardingTime','onboardingReview','onboardingOverview'])
  el(id).textContent=t(id);
 const add=el('manageActions').querySelector('[data-add-device]'),note=el('view-sensors').querySelector('.heading .sub');
 add.lang=note.lang=uiLanguage;
 add.textContent=t('onboardingDevice');
 note.textContent=t('automaticSensors');
 if(save){try{localStorage.setItem('grova.uiLanguage',uiLanguage);}catch{}}
 // Retain independent choices on load. Only an explicit common selection replaces them.
 const choice=key=>save?uiLanguage:savedLanguage(key,uiLanguage);
 setEventLanguage(choice('eventLanguage'),save);
 setBootLanguage(choice('bootLanguage'),save);
 setPeriodLanguage(choice('periodLanguage'),save);
 el('panelGuideLocale').value=choice('panelGuideLocale');
 renderPanelGuide(save);
 renderOverviewLanguage();
 renderDeviceLanguage();
 renderSensorLanguage();
 renderMapLanguage();
 renderSettingsLanguage();
 systemBackup.gate();
 dashboardMode.render();
 renderUpdateCheck();
 renderSystemMonitor();
 refreshSettingMatches();
 syncUiLanguage();
 updateOnboarding();
 renderStudioLanguage();
}
setUiLanguage(savedLanguage('uiLanguage','de'));
pollStatus();setInterval(pollStatus,3000);
