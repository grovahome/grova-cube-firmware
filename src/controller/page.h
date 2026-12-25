#pragma once
#include <Arduino.h>
static const char FOUNDER_PAGE[] PROGMEM = R"HTML(
<!doctype html><html lang="de"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><title>GROVA Core</title><style>
:root{color-scheme:dark;--bg:#101915;--panel:#19261f;--line:#33473a;--text:#eef4ee;--muted:#acbcb0;--accent:#c3eea8}*{box-sizing:border-box}[hidden]{display:none!important}body{margin:0;background:var(--bg);color:var(--text);font:16px system-ui,sans-serif;line-height:1.5}main{max-width:1080px;margin:auto;padding:32px 24px 64px}header,.heading,.actions,.safety{display:flex;justify-content:space-between;align-items:center;gap:16px}brand{display:block;font-size:13px;letter-spacing:.2em;color:var(--accent)}h1{font-size:30px;letter-spacing:-.04em;margin:4px 0}h2{font-size:21px;margin:0}h3{font-size:17px;margin:0}p{margin:8px 0 16px}.sub,small{color:var(--muted);font-size:14px}.sub:empty{display:none}.pill{border:1px solid var(--line);border-radius:30px;padding:7px 12px;font-size:13px;color:var(--accent)}nav{display:flex;gap:6px;border-bottom:1px solid var(--line);margin:24px 0}button,input,select,textarea{font:inherit;border:1px solid #53664f;border-radius:9px;background:var(--bg);color:inherit;padding:10px 14px}button{cursor:pointer}button.primary{background:var(--accent);border-color:var(--accent);color:#192617}button:disabled{opacity:.4;cursor:default}button:focus-visible,a:focus-visible{outline:2px solid var(--accent);outline-offset:4px}nav button{border:0;border-radius:0;background:none;color:var(--muted);padding:14px 12px;border-bottom:2px solid transparent}nav button[aria-current="page"]{color:var(--text);border-bottom-color:var(--accent)}a{color:var(--accent)}input,textarea,select{max-width:100%;width:100%}.port{border-top:1px solid var(--line);padding:16px 0}.port-toggle{display:flex;align-items:center;gap:12px;font-weight:600;font-size:17px}.port-toggle input{width:22px;height:22px;accent-color:var(--accent);flex-shrink:0}#portEditorFields{border:0;margin:0;padding:0}#portEditorFields:disabled{opacity:.6}label{display:block;margin:14px 0 5px;font-size:14px}fieldset{min-width:0;border:1px solid var(--line);border-radius:12px;padding:18px;margin:14px 0}legend{color:var(--accent);padding:0 6px}.safety{padding:18px 20px;border:1px solid var(--line);border-radius:12px;margin-bottom:30px}.safety p{margin:3px 0 0}.actions{justify-content:flex-start;flex-wrap:wrap;gap:8px}.heading{margin:28px 0 16px}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,220px),1fr));gap:16px}.card{min-width:0;background:var(--panel);border:1px solid var(--line);border-radius:14px;padding:22px}.device-status{font-size:24px;margin:12px 0 0}.card details{border-top:1px solid var(--line);padding-top:14px;margin-top:18px}.card button{margin-top:12px}.card .actions button{margin-top:0}.row{display:flex;justify-content:space-between;gap:16px;padding:10px 0;border-bottom:1px solid var(--line);overflow-wrap:anywhere}.metric{font-size:28px;margin:10px 0 0}.metric small{margin-left:5px}.stack{display:grid;gap:16px}.empty{color:var(--muted);padding:20px 0}.settings{max-width:720px}details{margin-top:16px}summary{cursor:pointer;font-weight:500}pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:12px}#message{position:static;background:var(--bg);white-space:pre-wrap;padding:10px 0}#message:empty{display:none}#fans{display:contents}.sensor-source{margin-bottom:0}.notice{border-left:3px solid #c5ad78;padding-left:12px;color:var(--muted);font-size:14px}@media(max-width:600px){main{padding:20px 16px 40px}header{align-items:flex-start}h1{font-size:26px}.safety{align-items:flex-start;flex-direction:column}nav{gap:0}nav button{font-size:14px;padding:12px 9px}.heading{align-items:flex-start;flex-wrap:wrap}.card{padding:18px}}
.controller-card{margin-bottom:20px}.controller-card>.heading{margin:0 0 12px}.controller-layout{display:grid;grid-template-columns:minmax(0,1fr) 240px;gap:24px;align-items:center}#controllerMap{display:block;width:100%;max-width:650px;margin:auto}.connector{cursor:pointer;outline:none}.connector .hit{fill:#1f2c24;stroke:#52614f;stroke-width:3}.connector text{font:14px system-ui,sans-serif;fill:#dce8d4;pointer-events:none}.connector .screen-label{font-size:32px;fill:#c3eea8;letter-spacing:6px}.connector .screen-small{font-size:14px;fill:#c3eea8;letter-spacing:5px}.connector .occupied{fill:#c3eea8;stroke:#263927;stroke-width:2;visibility:hidden}.connector.is-occupied .occupied{visibility:visible}.connector.is-occupied .hit{stroke:#729d57}.connector.future .hit{stroke-dasharray:6 4}.connector:hover .hit,.connector:focus-visible .hit,.connector.is-selected .hit{stroke:#b4da82;stroke-width:6}.connector[data-connector=encoder] .hit{fill:#27352c}.connector[data-connector=encoder] text{fill:#263927}.connector .sensor-label{font-size:16px;fill:#dce8d4}#controllerMap>text{font:14px system-ui,sans-serif;fill:#59654f}#controllerMap .case-wordmark{font-size:28px;letter-spacing:6px}.map-legend{display:flex;flex-wrap:wrap;gap:8px 16px;font-size:13px;margin:24px 0}.port.is-selected{border-left:3px solid var(--accent);padding-left:16px}#connectorHeading{margin:8px 0}#connectorLive:empty{display:none}@media(max-width:760px){.controller-layout{grid-template-columns:1fr}.controller-layout aside{border-top:1px solid var(--line);padding-top:16px}#controllerMap{max-width:500px}}#backupPreview,#trendSummary{overflow-wrap:anywhere}
:root{color-scheme:light dark;--bg:light-dark(#f4f6f2,#141b17);--panel:light-dark(#fff,#1c2620);--line:light-dark(#d5e0d5,#38473c);--text:light-dark(#17251c,#eaf1e9);--muted:light-dark(#526357,#acbdb0);--accent:light-dark(#245e47,#a8dcb8);--accent-text:light-dark(#fff,#142c1d);--selected:light-dark(#e0efe5,#293f30);--pause:light-dark(#f9efdc,#342c1c);--pause-text:light-dark(#6b471c,#f2cf9a)}
main{max-width:1160px;padding:22px 24px 45px}
fieldset[data-admin],#deviceControls{display:contents}
header{padding:0 0 16px;border-bottom:1px solid var(--line)}
header h1{font-size:23px;margin:0;letter-spacing:-.025em}header h1 span{font-weight:500;color:var(--muted)}
.app-layout{display:grid;grid-template-columns:145px minmax(0,1fr);gap:22px;margin-top:14px}
.app-content{min-width:0}nav{align-self:start;flex-direction:column;margin:0;border:0;gap:5px}
nav button{min-height:44px;text-align:left;border:1px solid transparent;border-radius:10px;padding:9px 12px;overflow-wrap:anywhere}
nav button[aria-current="page"]{color:var(--accent);background:var(--selected);border-color:transparent;font-weight:650}
button,input,select,textarea{border-color:var(--line)}button{min-height:44px}
button.primary{color:var(--accent-text)}button:not(:disabled):hover{border-color:var(--accent)}
input:focus-visible,select:focus-visible,textarea:focus-visible,summary:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
.skip-link{position:fixed;z-index:5;top:10px;left:10px;background:var(--panel);padding:8px 12px;border-radius:8px}
.skip-link:not(:focus){width:1px;height:1px;padding:0;overflow:hidden;clip-path:inset(50%)}
.safety{margin:0 0 14px;padding:12px 15px;background:var(--selected)}
.safety[data-paused="true"]{color:var(--pause-text);background:var(--pause);border-color:transparent}
.safety[data-paused="true"] .sub{color:inherit}
#warningPanel{margin:0 0 14px;overflow-wrap:anywhere}
#warningDetails,#warningUnknown,#warningProtection{margin:0;border:1px solid #89632c;border-radius:10px;background:var(--panel)}
#warningDetails>summary,#warningUnknown{display:flex;align-items:center;gap:9px;min-height:44px;padding:8px 12px;border-radius:9px;font-size:15px;font-weight:650;color:#ffdb93;background:#392b15}
#warningDetails>summary::-webkit-details-marker{display:none}
@media(max-width:359px){
 #warningDetails>summary{font-size:14px;letter-spacing:-.02em;gap:5px;padding-inline:7px}
 #warningDetails>summary:after{margin-right:2px}
}
#warningDetails svg{flex:none}
#warningDetails>summary:after{content:'';width:8px;height:8px;margin:0 4px 4px auto;flex:none;border:solid currentColor;border-width:0 2px 2px 0;transform:rotate(45deg)}
#warningDetails[open]>summary:after{transform:rotate(225deg);margin-bottom:-4px}
#warningDetails[open]>summary{border-radius:9px 9px 0 0}
#warningProtection{padding:10px 12px;border-color:#c27a60;background:#36221e}
#warningProtection h2{font-size:16px;color:#ffbaa5}
#warningProtection:not([hidden])+#warningDetails{margin-top:8px}
#warningProtection p,#warningList p{margin:4px 0 8px}
#warningStatus{margin:10px 12px}
#warningList{padding:0 12px 12px}
#warningList>div+div{border-top:1px solid var(--line);padding-top:10px}

.heading{margin:20px 0 12px}h2{font-size:clamp(23px,4vw,31px);letter-spacing:-.04em}
.heading .sub{margin:3px 0 0}.card{padding:16px}.controller-card{margin:0}
.overview-stack{display:grid;gap:13px}#trendHistory{margin:0}

.controller-layout{grid-template-columns:minmax(0,1fr) minmax(175px,.7fr);gap:12px;align-items:start}
#controllerMap{max-width:470px;background:var(--bg);border:1px solid var(--line);border-radius:12px}
.map-ports,.device-links,.wizard-ports{display:grid;gap:6px}
.map-ports button,.device-links button,.wizard-ports button{margin:0;text-align:left;padding:7px 11px;overflow-wrap:anywhere}
.map-ports small,.device-links small,.wizard-ports small{display:block}
#wizardPorts [data-answer]{min-height:48px;padding:10px 14px;font-weight:600}
#wizardPorts p{margin:4px 0;overflow-wrap:anywhere}
#wizardPorts [data-answer="unknown"]{font-weight:400;background:transparent}
#wizardTitle{line-height:1.25}
#receiptTitle{font-size:1.1rem;line-height:1.4;overflow-wrap:anywhere}
#receiptTitle>span{display:block;font-size:.95rem;font-weight:500;color:var(--pause-text)}
#wizardReceipt .actions{margin-top:12px}
#resumeDevices li,.rule-summary{white-space:pre-line;margin:8px 0;overflow-wrap:anywhere}
.rule-summary{line-height:1.45}
.rule-summary p{margin:10px 0}
.rule-summary strong,.rule-summary small{display:block}
.rule-summary strong{font-size:14px;color:var(--accent);margin-bottom:3px}
.rule-summary small{color:var(--muted);font-size:14px;margin-top:4px}
.rule-summary p+p{border-top:1px solid var(--line);padding-top:10px}
#wizardReview dd{white-space:pre-line}
#receiptTitle strong{font-weight:inherit}
.device-row .sub,.device-row summary{overflow-wrap:anywhere}
#wizardCaption{margin:5px 0}
#wizardPorts button:focus-visible{outline-offset:0}
.map-ports button[data-occupied="true"]{background:var(--selected)}
.map-ports button:hover,.map-ports button:focus-visible{border-color:var(--accent)}
.map-note{margin:8px 0 0}.wizard-bar{display:flex;gap:5px;margin:12px 0}
.wizard-bar span{flex:1;height:4px;background:var(--line);border-radius:4px}.wizard-bar .done{background:var(--accent)}
body[data-wizard-step] #bulkPanel,body[data-wizard-step] #deviceLinks,body[data-wizard-step] #manageActions,body[data-wizard-step] #assignment > summary,body[data-wizard-step] #assignmentHelp,body[data-wizard-step] #bulkSave,body[data-wizard-step] #assignment > .sub,body[data-wizard-step] .port-toggle,body[data-wizard-step] .port > .sub{display:none}
body[data-wizard-step] #assignmentCard{margin-top:0}body[data-wizard-step] #assignment{border:0;margin:0;padding:0}body[data-wizard-step] .port{border:0;padding:0}
body[data-wizard-step="identity"] .operation,body[data-wizard-step="identity"] .protection,
body[data-wizard-step="mode"] .identity-field,body[data-wizard-step="mode"] .operation-details,body[data-wizard-step="mode"] .protection,
body[data-wizard-step="details"] .identity-field,body[data-wizard-step="details"] .mode-field,body[data-wizard-step="details"] .mode-hint,
body[data-wizard-step="review"] #equipmentEditor,body[data-choosing-device] #equipmentEditor{display:none}
body[data-wizard-step="identity"] #wizardIdentityHint:not(:empty){display:block}
body[data-wizard-quick="true"][data-wizard-step="mode"] .identity-field{display:block}#wizardIdentityHint{display:none}#wizardReview dl{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,2fr);gap:9px}
#draftConditions .simulation-condition{min-width:0;margin-inline:0;padding-inline:.5rem}#draftConditions select{max-width:100%}
#wizardReview dd{margin:0;overflow-wrap:anywhere}#wizardReview dt{color:var(--muted)}
#wizardError{color:light-dark(#a1232d,#ffadb2);margin:8px 0}#wizardError:empty{display:none}
#wizardActions{margin-top:15px}.plan-slot{border:1px solid var(--line);border-radius:10px;padding:10px}
.plan-slot label{flex:1 1 120px;min-width:0;margin:0}.plan-slot button{margin-top:0}
dialog{max-width:min(480px,calc(100% - 24px));color:var(--text);background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:18px}
dialog::backdrop{background:#0008}dialog li{overflow-wrap:anywhere}
@media(max-width:740px){.app-layout{display:block}nav{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));margin-bottom:12px}nav button{text-align:center;padding:7px 2px;font-size:13px}}
@media(max-width:520px){main{padding:12px}.controller-layout{grid-template-columns:minmax(0,1fr)}.map-ports{grid-template-columns:repeat(2,minmax(0,1fr))}.map-ports button{padding:6px}.card{padding:12px}}
#sensorList .sensor-reading{align-items:baseline;flex-wrap:wrap;gap:4px 12px}
#sensorList .sensor-reading > :last-child{text-align:end;margin-inline-start:auto}
#sensorList .sensor-reading a{margin-inline-start:10px}
.dashboard-card-toggle{margin:4px 0 8px;font-size:14px}
#sensorList .sensor-uses{margin:4px 0 10px}
#signals .card-wide{grid-column:1/-1}
#setupIntro{margin:0 0 16px;border-color:var(--line)}
#setupIntro .actions,#onboarding .actions{gap:8px}
#setupIntro button,#onboarding button{white-space:normal}
#setupIntro p,#onboarding p{margin:0 0 10px}
#setupSensors{margin-bottom:12px;display:block;text-align:left;background:transparent;border:none;padding:0;color:var(--accent)}
#setupSensors span{display:block;color:var(--muted);font-size:14px}
#systemSetup{justify-self:start}
@media(max-width:480px){#setupIntro .actions button,#onboarding .actions button{width:100%}}
#signals .metric{line-height:1.2;overflow-wrap:anywhere}
.metric-age{display:block;margin-top:5px}
.metric-trend canvas{display:block;width:100%;max-width:144px;height:22px;margin-top:3px}
@media(max-width:520px){
 #signals{grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
 #signals h3{font-size:15px}
 #signals .metric{font-size:clamp(22px,6vw,28px);margin-top:6px}
}
header>div{display:grid;grid-template-columns:auto 1fr;column-gap:10px;align-items:center}
.monogram{grid-row:span 2;background:var(--accent);color:var(--accent-text);border-radius:12px;width:42px;text-align:center;font-size:28px;font-weight:750}
header .pill{background:var(--selected);text-align:center}
nav button{display:flex;align-items:center;gap:9px}nav svg{width:19px;height:19px;fill:none;stroke:currentColor;stroke-width:1.7;stroke-linejoin:round;stroke-linecap:round}
#operationState{flex-direction:row;align-items:center;gap:8px}#operationState button{font-size:14px;padding:6px 10px}
#lockHelp:empty{display:none}
#signals{grid-template-columns:repeat(4,minmax(0,1fr));gap:10px}
#signals:not(.expanded) article:nth-child(n+5){display:none}
.metric{font-weight:700;letter-spacing:-.04em}.metric small{font-size:.52em;letter-spacing:0;color:var(--text)}
#signals h3{overflow-wrap:anywhere;hyphens:auto}#signals .card{position:relative}#signals a[data-series]:not([hidden]){position:absolute;inset:0;border-radius:inherit;font-size:0}
.metric-trend canvas{max-width:none}.metric-trend span{position:absolute;clip-path:inset(50%);width:1px;height:1px;overflow:hidden}
#portMap>summary,#dashboardSettings>summary{min-height:44px;align-content:center}
#bulkPanel,#portMap{margin-top:14px}body[data-wizard-step] #portMap{display:none}
.device-links button{display:grid;grid-template-columns:1fr auto;align-items:center;background:var(--panel);border-radius:15px;padding:13px 15px}
.device-links small{grid-column:1}.device-links b{grid-area:1/2/3/3;border-radius:22px;padding:3px 10px;background:var(--selected);font-size:14px}
.device-note{grid-column:1/-1;border-top:1px solid var(--line);padding-top:8px;margin-top:8px;font-size:14px;color:var(--muted)}.device-note:empty{display:none}
@media(max-width:740px){
 main{padding-bottom:calc(94px + env(safe-area-inset-bottom))}html{scroll-padding-bottom:calc(84px + env(safe-area-inset-bottom))}
 nav{position:fixed;z-index:4;inset:auto 0 0;margin:0;padding:5px 4px calc(5px + env(safe-area-inset-bottom));grid-template-columns:repeat(5,minmax(0,1fr));gap:2px;background:var(--panel);border-top:1px solid var(--line)}
 nav button{flex-direction:column;justify-content:center;gap:2px;font-size:12px;padding:5px 0}
 #signals{grid-template-columns:repeat(2,minmax(0,1fr))}#signals .metric{font-size:28px}
 .overview-stack{grid-template-columns:minmax(0,1fr)}header{align-items:center}
}
#controllerName{grid-column:2;font-size:12px;overflow-wrap:anywhere}
header #connection{grid-column:2;font-size:12px}header .monogram{grid-row:span 3}
@media(min-width:741px) and (max-width:990px){#signals{grid-template-columns:repeat(2,minmax(0,1fr))}}
#editLayout{background:var(--selected);color:var(--accent);font-weight:600;border:0}
#equipment article{position:relative}#equipment h3{padding-right:74px;overflow-wrap:anywhere}
#equipment .device-status{position:absolute;right:12px;top:12px;margin:0;border-radius:20px;padding:3px 10px;background:var(--selected);font-size:14px;font-weight:650}
#equipment .sub:empty{display:none}#equipment .card details{margin-top:10px}
.metric-trend{color:var(--accent)}.metric-age{font-size:13px}
@media(min-width:741px){nav{position:sticky;top:12px}}
:root{color-scheme:dark;--bg:#101513;--panel:#1b2320;--line:#354039;--text:#f1f3ee;--muted:#b3bdb6;--accent:#cbe8ab;--selected:#29372d;--accent-text:#1c291d}
main{max-width:1440px}header #controllerName,header #connection{display:none}
header .monogram{grid-row:auto}header .pill{color:var(--accent)}
#operationState{padding:6px 12px;margin-bottom:8px}#operationState button,#editLayout{white-space:normal}
#view-overview>.heading{margin:14px 0}#view-overview>.heading h2{font-size:clamp(28px,4vw,44px)}
.overview-stack{gap:10px}#signals .card{padding:12px;border-radius:12px}#signals h3{color:var(--muted)}
#virtualClimate{background:#202b24}#virtualClimateValues{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:7px;margin:10px 0}
#virtualClimateValues .row{display:grid;gap:2px;align-content:start;border:0;padding:0;font-size:13px;color:var(--muted)}
#virtualClimateValues .row span+span{color:var(--text);font-size:20px;font-weight:650}
#virtualClimateValues .row:first-child span+span{color:var(--accent)}
#climateQuality:not(:empty){display:block;color:var(--pause-text);line-height:1.45;margin:6px 0;overflow-wrap:anywhere}
#sensorList article:focus{outline:2px solid var(--accent);outline-offset:3px}
#climateInputSettings{margin:0;padding-top:6px}
#climateInputSettings summary{font-size:14px;color:var(--muted);padding:4px 0}
.device-rows{background:var(--panel);border-radius:12px;padding:0 12px}
.device-rows article.card{padding:0;border:0;border-radius:0;background:transparent}
.device-rows article+.card{border-top:1px solid var(--line)}
.device-rows .card details.device-row{margin:0;border:0;padding:0}
.device-row>summary{display:grid;grid-template-columns:1fr auto auto;align-items:center;gap:2px 10px;padding:9px 0;min-height:46px}
.device-row>summary:after{content:'›';grid-area:1/3/3/4;color:var(--muted)}
.device-row>a[data-series]{display:inline-flex;align-items:center;min-height:44px;color:var(--accent)}
.device-row>summary>*,.device-links button>*{min-width:0;overflow-wrap:anywhere}
.device-row[open]>summary:after{transform:rotate(90deg)}
#equipment .device-row h3,.device-row h3{grid-row:span 2;padding:0;font-size:16px}
#equipment .device-row .device-status,.device-row .device-status{position:static;background:none;padding:0;margin:0;text-align:right;font-size:15px}
.device-row>summary .sub{grid-column:2;margin:0;text-align:right;font-size:12px}.device-row .inline-controls>summary{display:none}
.device-row.automatic>summary{grid-template-columns:minmax(0,1fr) auto}
.device-row.automatic>summary:after{grid-area:1/2/4/3}
#equipment .device-row.automatic h3,.device-row.automatic h3{grid-row:1}
.device-row.automatic>summary .sub,#equipment .device-row.automatic .device-status,.device-row.automatic .device-status{grid-column:1;text-align:left}
.device-row.automatic>summary .sub{grid-row:2;font-size:14px}
.device-row.automatic .device-status{grid-row:3;font-weight:600}
.next-action{display:grid;grid-template-columns:auto minmax(0,1fr);align-items:center;gap:4px 12px;padding:10px 12px;border-left:3px solid var(--accent)}
.next-action h3{font-size:15px}.next-action p{margin:0;text-align:right;overflow-wrap:anywhere;color:var(--text)}
#deviceState .heading{margin:0 0 6px}
#overviewDetails{margin:0;padding:0 12px;color:var(--muted)}
#overviewDetails summary{padding:12px 0}
#overviewDetails section{padding:12px 0;border-top:1px solid var(--line);overflow-wrap:anywhere}
#overviewDetails h3{font-size:15px;margin-bottom:4px}
@media(max-width:360px){.next-action{grid-template-columns:minmax(0,1fr)}.next-action p{text-align:left}}
#dashboardSettings{width:min(680px,94vw);max-height:85dvh;padding:18px;overflow:auto}#dashboardSettings::backdrop{background:#080d0be8}
#dashboardSettings .heading{margin:0}
@media(max-width:990px){#virtualClimateValues{grid-template-columns:repeat(2,minmax(0,1fr))}}
@media(max-width:740px){#virtualClimate{padding:12px}#view-overview>.heading{align-items:center;gap:6px}#editLayout{font-size:13px;padding:6px 9px}#signals .card{padding:10px}#signals h3{font-size:14px}#lockState{font-size:14px}}
header{display:grid;grid-template-columns:auto 1fr auto;gap:10px}header .pill{justify-self:start}
header #operationState{margin:0;border:0;background:transparent;padding:0;justify-content:flex-end}
#operationState>div:first-child{min-width:0}#operationState #lockState{display:inline-block;padding:3px 10px;border-radius:12px;background:var(--selected)}
#operationState[data-paused=true] #lockState{background:var(--pause)}
.live-heading{display:flex;align-items:baseline;justify-content:space-between;gap:8px}
@media(max-width:740px){header{grid-template-columns:1fr auto;padding-bottom:9px}header #operationState{grid-column:1/-1;justify-content:space-between}header .pill{justify-self:end}#signals .metric{line-height:1.1}}
#view-history,#trendHistory,#historyPlot,#trendHistory>*{min-width:0}
#view-history>.heading{margin:12px 0}
#trendPeriods{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:3px;margin-bottom:10px;background:var(--panel);border-radius:12px;padding:4px}
#trendPeriods button{padding:5px 1px;font-size:14px;font-weight:600;border:0;background:transparent}
#trendPeriods [aria-pressed=true]{color:var(--accent-text);background:var(--accent)}
#historyPlot{padding:14px 16px 10px}
#historyPlot>label{margin:0}
#historyPlot select{width:100%;max-width:100%;min-width:0;text-overflow:ellipsis}
#historyPlot p{margin:7px 0;overflow-wrap:anywhere;font-size:13px}
#trendStatus{color:var(--pause-text)}
#trendResolution{white-space:pre-line}
#trendPeriods button:focus-visible{outline-offset:0}
#trendHistory .history-scroll,#trendHistory .history-scroll table{max-width:100%}
#trendHistory .history-scroll td{white-space:normal}
#trendEvents h3{font-size:15px}
#trendStats{display:grid;grid-template-columns:1.45fr 1fr 1fr;gap:6px;align-items:end;margin:12px 0 0}
#trendStats small,#trendStats strong{display:block;font-variant-numeric:tabular-nums;overflow-wrap:anywhere}
#trendStats small{font-size:12px;line-height:1.3}
#trendStats strong{font-size:clamp(15px,4.4vw,20px);font-weight:600}
#trendLatest{color:var(--accent)}
#historyPlot canvas{display:block;width:100%;height:118px}
#historyPlot #trendCanvas{height:clamp(208px,30vh,340px)}
#trendTools{display:flex;flex-wrap:wrap;gap:4px 12px;border-top:1px solid var(--line);margin-top:6px}
#trendTools button{font-size:14px;color:var(--accent);background:none;padding:4px 0;border:0}
#trendTools button[aria-expanded=true]{font-weight:600;text-decoration:underline;text-underline-offset:4px}
#trendHistory>details,#view-history>#usageMeters{margin:10px 0 0;overflow-wrap:anywhere}
#trendHistory>details>summary{font-weight:600}
.history-scroll{max-height:24rem;overflow:auto}
#trendDetails table{font-size:14px;width:100%;font-variant-numeric:tabular-nums}
#trendDetails td,#trendDetails th{padding:6px;text-align:left}
@media(max-width:480px){#historyPlot{padding:10px 11px 6px}#trendTools button{font-size:13px}#trendStats small{font-size:11px}}
</style></head><body><a class="skip-link" href="#appContent">Zum Inhalt springen</a><main>
<header><div><span class="monogram" aria-hidden="true">G</span><h1>GROVA <span>Core</span></h1><small id="controllerName"></small><span id="connection" class="sub">Verbindung wird hergestellt …</span></div><span class="pill" id="boardHealth">Verbinden …</span><section class="safety" id="operationState" aria-label="Ausgangssicherheit"><div><strong id="lockState">Ausgangszustand wird geladen</strong><p id="lockHelp" class="sub"></p></div><div class="actions"><button id="rest" onclick="toggleRest()" disabled>Ausgänge freigeben</button></div></section></header>
<p class="notice" role="status" id="accessNotice" hidden></p>
<section class="card" role="alert" id="coreChange" hidden>
<h2>Anderer Core unter dieser Adresse</h2>
<p>Die Gerätekennung hat sich geändert. Steuerbefehle sind in diesem Fenster gesperrt. Prüfe die Adresse und die Kennung am Gerät. Beim Neuladen gehen offene Entwürfe verloren.</p>
<p class="sub" id="changedCoreIds"></p><button type="button" onclick="location.reload()">Seite neu laden</button></section>
<div class="app-layout">
<nav aria-label="Hauptnavigation"><button id="nav-overview" aria-current="page" onclick="showView('overview')"><svg aria-hidden="true" viewBox="0 0 24 24"><path d="M3 10 12 3l9 7v11h-6v-7H9v7H3z"/></svg>Übersicht</button><button id="nav-manage" onclick="showView('manage')"><svg aria-hidden="true" viewBox="0 0 24 24"><path d="M3 5h18v14H3z M6 10h5m2 4h4"/></svg>Geräte</button><button id="nav-sensors" onclick="showView('sensors')"><svg aria-hidden="true" viewBox="0 0 24 24"><path d="M12 2s-7 8-7 13a7 7 0 0 0 14 0c0-5-7-13-7-13z"/></svg>Sensoren</button><button id="nav-history" onclick="showView('history')"><svg aria-hidden="true" viewBox="0 0 24 24"><path d="M3 3v17h18M6 15l4-6 4 3 6-8"/></svg>Verlauf</button><button id="nav-settings" onclick="showView('settings')"><svg aria-hidden="true" viewBox="0 0 24 24"><path d="M3 7h7m5 0h6M3 17h12m5 0h1 M10 4h5v6h-5z M15 14h5v6h-5z"/></svg>System</button></nav>
<div class="app-content" id="appContent" tabindex="-1" role="region" aria-label="Inhalt">


<dialog id="resumeDialog" aria-labelledby="resumeTitle" aria-describedby="resumeDescription resumeDevices"><form method="dialog"><h3 id="resumeTitle">Betrieb fortsetzen?</h3><p id="resumeDescription"></p><ul id="resumeDevices"></ul><div class="actions"><button value="cancel" autofocus>Abbrechen</button><button id="confirmResume" type="button" class="primary" onclick="resumeOperation()">Betrieb freigeben</button></div></form></dialog>
<section id="warningPanel" aria-label="Warnungen" hidden>
<p id="warningUnknown" role="status" hidden></p>
<div id="warningProtection" hidden><h2></h2><div role="alert"></div>
<button type="button" onclick="openWarningSystem()"></button></div>
<details id="warningDetails" hidden>
<summary><svg width="19" height="19" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round" stroke-width="2" aria-hidden="true"><path d="M12 3 1.5 21h21Z M12 9v5 M12 17v.2"/></svg><span id="warningCount" aria-live="polite"></span></summary>
<p id="warningStatus" class="sub"></p><div id="warningList" class="stack"></div>
</details></section>
<section id="wizardReceipt" class="card" hidden aria-labelledby="receiptTitle">
<h2 id="receiptTitle" role="status"></h2>
<div class="actions">
<button class="primary" id="receiptOverview" type="button" onclick="closeOnboarding()" data-ui="onboardingOverview"></button>
<button type="button" data-add-device onclick="startWizard()" data-ui="wAnother"></button>
</div></section>
<section id="onboarding" class="card" aria-labelledby="onboardingTitle" hidden>
<h2 id="onboardingTitle" tabindex="-1">Core einrichten</h2><p id="onboardingStep" class="sub"></p>
<div class="actions">
<button type="button" id="onboardingDevice" class="primary" data-add-device onclick="startWizard()" disabled>Gerät hinzufügen</button>
<button type="button" id="onboardingMonitor" data-ui="monitorOnly" onclick="useAsMonitor()" hidden></button>
<button type="button" id="onboardingProfile" onclick="openOnboardingSetting('applicationProfileFile')" hidden>Optionales Profil prüfen</button>
<button type="button" id="onboardingTime" onclick="openOnboardingSetting('manualClock')" hidden>Uhrzeit einstellen</button>
<button type="button" id="onboardingReview" onclick="toggleRest()" hidden>Freigabe prüfen</button>
<button id="onboardingOverview" type="button" onclick="closeOnboarding()">Zur Übersicht</button>
</div></section>
<section id="view-overview" aria-label="Übersicht">
<div class="heading"><h2>Übersicht</h2><button id="editLayout" hidden onclick="el('dashboardSettings').showModal();el('dashboardCardSearch').focus()" data-ui="editLayout"></button></div>
<section class="card" id="setupIntro" hidden aria-labelledby="setupStart">
<p id="setupNoSensors" data-ui="setupNoSensors"></p>
<button type="button" id="setupSensors" onclick="showView('sensors')"><strong></strong><span></span></button>
<div class="actions"><fieldset data-admin><button type="button" id="setupStart" class="primary" data-ui="onboardingTitle" onclick="openOnboarding()"></button></fieldset>
<button type="button" id="monitorOnly" data-ui="monitorOnly" onclick="useAsMonitor()"></button></div>
</section>
<div class="overview-stack">
<p class="sub" id="signalConnectionNotice" role="status" hidden data-ui="signalConnectionNotice"></p>
<section class="overview-stack" data-layout-widget="widget.metrics" aria-labelledby="metricsHeading">
<div class="live-heading"><h3 id="metricsHeading" data-ui="metricsHeading"></h3><small id="trendPeriod" hidden data-ui="trendPeriod"></small></div><div class="grid" id="signals"></div>
<button id="moreSignals" hidden aria-expanded="false" onclick="toggleMoreSignals()">Weitere Messwerte anzeigen</button>
</section>
<section class="card next-action" data-layout-widget="widget.schedule" aria-label="Nächste geplante Aktion"><h3>Nächste Aktion</h3><p id="nextAction" class="sub">Warte auf Verbindung …</p></section>

<section id="deviceState" aria-label="Gerätezustände"><div class="heading"><h3 data-ui="manage">Geräte</h3><button data-device-caption="viewAll" onclick="showView('manage')">Alle ansehen ›</button></div><div id="pumpBudgetRepairPanel" class="notice" hidden><p data-device-caption="repairInfo">Das Laufzeitkonto der Pumpen ist nicht verfügbar. Für die Reparatur den Betrieb pausieren und die Uhrzeit prüfen.</p><button data-device-caption="repair" id="pumpBudgetRepair" type="button" onclick="repairPumpBudget()" disabled>Laufzeitkonto reparieren</button></div><p data-device-caption="empty" class="sub" id="emptyEquipment" hidden>Keine Geräte eingerichtet. Wähle „Gerät hinzufügen“ oder einen freien Anschluss im Plan.</p><fieldset id="deviceControls"><div class="device-rows"><div id="equipment" style="display:contents"></div><div id="fans"></div></div></fieldset></section>
<section class="card" id="virtualClimate" data-layout-widget="widget.climate" aria-labelledby="virtualClimateHeading" hidden>
<h3 id="virtualClimateHeading" data-ui="virtualClimateHeading"></h3>
<small id="climateNote" data-ui="climateNote"></small><span id="climateQuality"></span>
<button type="button" id="climateHelp" hidden></button><div id="virtualClimateValues"></div>
<details id="climateInputSettings">
<summary data-ui="climateInputs"></summary><p class="sub" id="virtualClimateSource"></p><p class="sub" data-ui="climateExplanation"></p><fieldset data-admin>
<div id="climateSourceControls">
<label><span data-ui="climateTemp"></span><select id="climateTemperatureSource" onchange="climateSourceEdited()"></select></label>
<label><span data-ui="climateHumidity"></span><select id="climateHumiditySource" onchange="climateSourceEdited()"></select></label>
<div class="actions"><button id="saveClimateSources" onclick="saveClimateInputs('fixed')" disabled data-ui="saveClimateSources"></button>
<button id="resetClimateSources" onclick="saveClimateInputs('auto')" disabled data-ui="resetClimateSources"></button></div>
</div></fieldset>
</details>
</section>
<details id="overviewDetails" class="card" hidden>
<summary data-ui="overviewDetails"></summary>
<section data-layout-widget="widget.resources" aria-labelledby="resourceHeading">
<h3 id="resourceHeading" data-ui="resourceHeading"></h3><div id="overviewResources"></div></section>
<section data-layout-widget="widget.alerts" aria-labelledby="alertHeading" hidden>
<h3 id="alertHeading" data-ui="alertHeading"></h3><small data-ui="pastEvent"></small><p id="overviewAlert" class="sub" data-widget-content></p></section>
</details>
<section class="card" data-layout-widget="widget.profiles" aria-labelledby="profileWidgetHeading" hidden>
<h3 id="profileWidgetHeading" data-ui="profileWidgetHeading"></h3><p id="overviewProfile" class="sub" data-widget-content></p></section>
<section class="card" data-layout-widget="widget.zones" aria-labelledby="zoneWidgetHeading" hidden>
<h3 id="zoneWidgetHeading" data-ui="zoneWidgetHeading"></h3><ul id="overviewZones" data-widget-content></ul></section>
</div></section>
<dialog id="dashboardSettings" aria-labelledby="editorTitle">
<div class="heading"><h2 id="editorTitle" data-ui="editLayout"></h2><button onclick="el('dashboardSettings').close()" data-ui="layoutDone"></button></div><p class="sub" data-ui="layoutInfo"></p>
<fieldset><legend data-ui="layoutWidgets"></legend><div id="dashboardWidgetChoices" class="actions"></div></fieldset>
<label><span data-ui="layoutSearch"></span><input type="search" id="dashboardCardSearch" oninput="filterDashboardChoices()"></label>
<p class="sub" id="dashboardCardSearchEmpty" role="status" hidden data-ui="dashboardCardSearchEmpty"></p>
<div id="dashboardCardChoices"></div>
<button type="button" id="resetDashboardCards" onclick="resetDashboardCards()" disabled data-ui="resetDashboardCards"></button>
<div class="actions">
<button type="button" onclick="if(saveDashboardCards())layoutNote('localSaved')" data-ui="saveHere"></button>
<button type="button" id="loadSharedDashboard" onclick="syncDashboardLayout('load')" disabled data-ui="loadSharedDashboard"></button>
<fieldset data-admin>
<button type="button" id="saveSharedDashboard" onclick="syncDashboardLayout('save')" disabled data-ui="saveSharedDashboard"></button>
<button type="button" id="resetSharedDashboard" onclick="syncDashboardLayout('reset')" disabled data-ui="resetSharedDashboard"></button>
</fieldset>
</div>
<p class="sub" id="dashboardLayoutStatus" role="status"></p>
</dialog>
<section id="view-history" aria-label="Verlauf" hidden><div class="heading"><h2 id="historyHeading">Verlauf</h2></div><section id="trendHistory">
<div id="trendPeriods" role="group" aria-labelledby="historyHeading">
<button type="button" data-range="60" aria-pressed="true">1 h</button>
<button type="button" data-range="daily" aria-pressed="false">24 h</button>
<button type="button" data-range="weekly" aria-pressed="false" data-chart-en="7 days">7 Tage</button>
<button type="button" data-range="monthly" aria-pressed="false" data-chart-en="30 days">30 Tage</button>
</div>
<div class="card" id="historyPlot">
<label><span data-chart-en="Series">Messreihe</span><select id="trendSeries" onchange="changeTrendSeries()"></select></label>
<p id="trendSource" class="sub" hidden></p>
<p id="trendStatus" class="sub" role="status"></p>
<div id="trendStats" hidden>
<div><small id="latestCaption"></small><strong id="trendLatest"></strong></div>
<div><small>Min</small><strong id="trendMin"></strong></div>
<div><small>Max</small><strong id="trendMax"></strong></div>
</div>
<p id="trendResolution" class="sub"></p>
<canvas id="trendCanvas" role="img" aria-label="Verlauf der gewählten Messreihe"></canvas>
<p id="trendBand" class="sub" hidden></p>
<div id="compareTrack" hidden><p class="sub"></p><canvas role="img"></canvas></div>
<div id="outputTrack" hidden><p class="sub"></p><canvas role="img"></canvas></div>
<div id="trendTools">
<button type="button" id="compareButton" aria-controls="comparePicker" aria-expanded="false" data-chart-en="+ Compare">+ Vergleich</button>
<button type="button" id="outputButton" aria-controls="outputPicker" aria-expanded="false" data-chart-en="+ Show output">+ Ausgang einblenden</button>
</div>
<div id="comparePicker" hidden><label><span data-chart-en="Comparison series">Vergleichsreihe</span><select id="trendCompare" onchange="changeTrendSeries(true)" disabled><option value="">Kein Vergleich</option></select></label></div>
<div id="outputPicker" hidden><label><span data-chart-en="Commanded output">Ausgangsansteuerung</span>
<select id="trendOutput" onchange="changeTrendSeries(true)"></select></label>
<small data-chart-en="Recorded commands only. Short pulses may be missed.">Nur erfasste Stellwerte. Kurze Impulse können fehlen.</small></div>
</div>
<details id="eventHistory" class="card" ontoggle="if(state)renderEvents(state);drawHistory()"><summary data-event-en="Events">Ereignisse</summary><p class="sub" data-event-en="The last 64 events since this restart. The log is held in RAM and starts again after every restart.">Die letzten 64 Ereignisse seit diesem Neustart. Im RAM gespeichert, ohne zusätzliche Flash-Schreibzyklen. Nach einem Neustart beginnt das Protokoll neu.</p><div id="trendEvents"><h3>Ereignisse im Diagramm</h3><p id="trendEventNote" class="sub"></p><ol id="trendEventList"></ol></div>
<p id="eventMeta" class="sub" role="status"></p><button data-event-en="Download log" id="downloadEvents" onclick="downloadEventLog()">Protokoll herunterladen</button>

<label><span data-event-en="Category">Bereich</span><select id="eventCategory" aria-controls="eventList" onchange="if(state)renderEvents(state)"><option data-event-en="All categories" value="all">Alle Bereiche</option><option data-event-en="System" value="system">System</option><option data-event-en="Configuration" value="configuration">Konfiguration</option><option data-event-en="Operation" value="operation">Betrieb</option><option data-event-en="Automation" value="automation">Automatik</option></select></label>
<label><input id="eventWarningsOnly" type="checkbox" style="width:auto" aria-controls="eventList" onchange="if(state)renderEvents(state)"> <span data-event-en="Warnings only">Nur Warnungen</span></label><div id="eventList"></div></details>

<details id="trendDetails" class="card" ontoggle="drawHistory()"><summary data-chart-en="Details &amp; CSV">Details &amp; CSV</summary>
<p id="trendInfo" class="sub"></p><p id="trendSummary" class="sub"></p>
<label id="trendZoom"><span data-chart-en="Shorter range">Kürzerer Zeitraum</span><select id="trendRange" onchange="changeTrendRange()"><option value="60" data-chart-en="Last hour">Letzte Stunde</option><option value="30" data-chart-en="Last 30 minutes">Letzte 30 Minuten</option><option value="15" data-chart-en="Last 15 minutes">Letzte 15 Minuten</option><option value="5" data-chart-en="Last 5 minutes">Letzte 5 Minuten</option><option value="1" data-chart-en="Last minute">Letzte Minute</option><option hidden value="daily" data-chart-en="Up to 24 hours">Bis zu 24 Stunden</option><option hidden value="weekly" data-chart-en="Up to 7 days">Bis zu 7 Tage</option><option hidden value="monthly" data-chart-en="Up to 30 days">Bis zu 30 Tage</option></select></label><details id="trendPointDetails" ontoggle="drawHistory()"><summary>Einzelne Messpunkte</summary><label><span data-chart-en="Reading">Messpunkt</span><input id="trendPoint" type="range" min="0" max="0" value="0" oninput="selectHistoryPoint()" aria-describedby="trendPointValue" disabled></label><output id="trendPointValue" for="trendPoint"></output></details><div class="actions"><button id="trendCsv" type="button" onclick="downloadTrendHistoryCsv()" disabled>Live-Verlauf als CSV</button><label><input type="checkbox" id="trendIncludeIdentity"><span data-chart-en="Include controller and boot IDs in JSON">Controller- und Neustartkennung ins JSON aufnehmen</span></label><button id="trendLiveJson" type="button" onclick="downloadLiveHistoryJson()" disabled data-chart-en="Live history JSON">Live-Verlauf als JSON</button><button id="trendSensorJson" type="button" onclick="downloadLiveHistoryJson(true)" disabled data-chart-en="Sensor series with reading ages as JSON">Sensorreihe mit Messalter als JSON</button></div>
<div id="liveTableWrap" class="history-scroll"><table id="liveTable"><caption></caption><thead></thead><tbody></tbody></table></div>
<div id="dailyHistory" hidden><p class="sub" id="dailyHistoryStatus" role="status"></p>
<p class="sub" id="bucketSummary" role="status"></p>
<p class="sub" id="calendarYesterday" role="status"></p>
<p class="sub" id="calendarComparison" role="status"></p>
<p class="sub" id="calendarWeek" role="status"></p>
<p class="sub" id="calendarMonth" role="status"></p>
<button type="button" id="historyCsv" data-period-en="Download series as CSV" hidden>Messreihe als CSV herunterladen</button>
<div class="history-scroll"><table id="dailyHistoryTable" hidden>
<caption id="dailyHistoryCaption"></caption><thead><tr><th data-period-en="Time">Zeit</th><th data-period-en="Mean">Mittel</th><th>Min</th><th>Max</th><th data-period-en="Valid">Gültig</th></tr></thead>
<tbody id="dailyBuckets"></tbody></table></div></div>
</details>
<details class="card" id="historyTools"><summary data-chart-en="Analysis">Analyse</summary>
<label id="trendFilterLabel"><span data-chart-en="Smooth readings">Messreihe glätten</span><select id="trendFilter" onchange="drawHistory();refreshHistorySummary()"><option value="0" data-chart-en="Off">Aus</option><option value="3" data-chart-en="Median of 3 readings">Median aus 3 Messpunkten</option><option value="5" data-chart-en="Median of 5 readings">Median aus 5 Messpunkten</option></select></label><details id="actuationComparison" ontoggle="renderActuationComparison()"><summary data-chart-en="Readings before and after an output change">Messwerte vor und nach einer Ausgangsänderung</summary>
<label><span data-chart-en="Output">Ausgang</span><select id="actuationComparisonPort" onchange="renderActuationComparison()"></select></label>
<p class="sub" data-chart-en="The two minutes before and after the latest change of at least ten percentage points in the selected chart range.">Je zwei Minuten vor und nach der letzten Änderung um mindestens zehn Prozentpunkte im gewählten Diagrammzeitraum.</p>
<p id="actuationComparisonResult" role="status"></p></details><details id="trendAnalysis"><summary data-chart-en="Analysis and target range">Auswertung und Zielbereich</summary><label><span data-chart-en="Analysis period">Auswertungszeitraum</span><select id="trendWindow" onchange="refreshHistorySummary()">
<option value="1" data-chart-en="Last minute">Letzte Minute</option><option value="5" data-chart-en="Last 5 minutes">Letzte 5 Minuten</option><option value="15" data-chart-en="Last 15 minutes" selected>Letzte 15 Minuten</option>
<option value="30" data-chart-en="Last 30 minutes">Letzte 30 Minuten</option><option value="60" data-chart-en="Last hour">Letzte Stunde</option></select></label><p id="trendWindowSummary" class="sub" role="status"></p>
<form id="trendTargetForm" hidden onsubmit="event.preventDefault();applyHistoryTarget()">
<fieldset><legend><span data-chart-en="Time in target range">Zeit im Zielbereich</span> <span id="trendTargetUnit"></span></legend>
<p class="sub" data-chart-en="Custom limits take priority and are saved in this browser.">Eigene Grenzen werden in diesem Browser gespeichert und haben Vorrang.</p>
<p id="trendTargetSource" class="sub" role="status" hidden></p>
<div class="grid"><label><span data-chart-en="Lower limit">Untergrenze</span><input type="number" id="trendTargetLower" step="any"></label>
<label><span data-chart-en="Upper limit">Obergrenze</span><input type="number" id="trendTargetUpper" step="any"></label></div>
<button type="submit" data-chart-en="Check target range">Zielbereich auswerten</button> <button type="button" data-chart-en="Remove custom range" id="clearTrendTarget" onclick="clearHistoryTarget()" disabled>Analysebereich entfernen</button><p id="trendTargetError" class="sub" role="alert"></p>
<p id="trendTargetSummary" class="sub" role="status"></p></fieldset></form></details>
<details id="trendSpikes" hidden><summary data-chart-en="Isolated outliers">Auffällige Einzelwerte</summary>
<form onsubmit="event.preventDefault();applyHistorySpikeDelta()">
<label><span data-chart-en="Minimum deviation">Mindestabweichung</span> <span id="trendSpikeUnit"></span><input id="trendSpikeDelta" type="number" step="any"></label>
<button type="submit" data-chart-en="Check for outliers">Einzelwerte prüfen</button>
<p id="trendSpikeResult" class="sub" role="status"></p></form>
<div id="spikeReview" hidden><p id="spikeReviewText"></p><button type="button" data-chart-en="Mark as read" onclick="acknowledgeSpikeReview()">Hinweis als gelesen markieren</button></div></details>
<form id="lightThresholdForm" hidden onsubmit="event.preventDefault();applyLightThreshold()">
<fieldset><legend data-chart-en="Time above and below a light threshold">Zeit nach Helligkeit</legend>
<label><span data-chart-en="Light threshold (lx)">Lichtschwelle (lx)</span><input type="number" id="lightThreshold" min="0" step="any"></label>
<button type="submit" data-chart-en="Check light threshold">Lichtschwelle auswerten</button>
<p id="lightThresholdResult" class="sub" role="status"></p></fieldset></form>
<form id="photonCalibrationForm" hidden onsubmit="event.preventDefault();savePhotonCalibration(false)">
<fieldset><legend data-chart-en="Reference reading for this light source">Referenzmessung für diese Lichtquelle</legend>
<label><span data-chart-en="Illuminance at the sensor (lx)">Beleuchtungsstärke am Sensor (lx)</span><input id="photonLux" type="number" step="any" required></label>
<label><span data-chart-en="PPFD measured at the same time (µmol/m²/s)">Gleichzeitig gemessene PPFD (µmol/m²/s)</span><input id="photonPpfd" type="number" step="any" required></label>
<button type="submit" data-chart-en="Save reference in this browser">Referenz im Browser speichern</button>
<button type="button" data-chart-en="Remove reference" id="removePhotonCalibration" onclick="savePhotonCalibration(true)">Referenz entfernen</button>
<p id="photonCalibrationResult" class="sub" role="status"></p></fieldset></form>
<fieldset data-admin>
<details id="historyRecipe" ontoggle="if(this.open)openHistoryRecipe()"><summary data-chart-en="Custom measurement">Eigene Messgröße</summary>
<form onsubmit="event.preventDefault();calculateHistoryRecipe()">
<label><span data-chart-en="Expression (JSON)">Rechenvorschrift (JSON)</span><textarea id="historyRecipeInput" rows="7" required spellcheck="false" oninput="clearHistoryRecipe()"></textarea></label>
<button type="submit" data-chart-en="Evaluate history">Verlauf auswerten</button>
<p id="historyRecipeResult" role="status"></p>
</form></details>
<details id="pidPreview" ontoggle="syncPidPreview()"><summary data-chart-en="PID preview">PID-Vorschau</summary>
<p data-chart-en="This simulation uses recorded readings. It does not switch any outputs or predict how the equipment will respond.">Simulation mit den aufgezeichneten Messwerten. Kein Ausgang wird geschaltet. Wie die Anlage reagieren würde, lässt sich daraus nicht ableiten.</p>
<p id="pidSource" class="sub"></p>
<form id="pidForm" oninput="clearPidPreview()" onsubmit="event.preventDefault();calculatePidPreview()">
<label><span data-chart-en="Effect of higher output">Wirkung bei mehr Leistung</span><select name="direction"><option value="raise" data-chart-en="Reading rises">Messwert steigt</option><option value="lower" data-chart-en="Reading falls">Messwert sinkt</option></select></label>
<label><span data-chart-en="PID setpoint in the unit of the series">PID-Sollwert in der Einheit der Messreihe</span><input name="target" type="number" min="-1000000" max="1000000" step="any" required></label>
<label><span data-chart-en="Proportional gain Kp">Proportionalanteil Kp</span><input name="kp" type="number" min="0" max="10000" value="2" step="any" required></label>
<label><span data-chart-en="Integral gain Ki per second">Integralanteil Ki pro Sekunde</span><input name="ki" type="number" min="0" max="10000" value="0.1" step="any" required></label>
<label><span data-chart-en="Derivative gain Kd in seconds">Differentialanteil Kd in Sekunden</span><input name="kd" type="number" min="0" max="10000" value="0" step="any" required></label>
<label><span data-chart-en="Derivative filter time (s)">Filterzeit für D (s)</span><input name="filter_s" type="number" min="0" max="600" value="10" step="any" required></label>
<label><span data-chart-en="Minimum output (%)">Kleinster Stellwert (%)</span><input name="min_percent" type="number" min="0" max="100" value="0" step="any" required></label>
<label><span data-chart-en="Maximum output (%)">Größter Stellwert (%)</span><input name="max_percent" type="number" min="0" max="100" value="100" step="any" required></label>
<label><span data-chart-en="Initial output per segment (%)">Startwert je Abschnitt (%)</span><input name="initial_percent" type="number" min="0" max="100" value="30" step="any" required></label>
<label><span data-chart-en="Maximum change (percentage points per second)">Maximale Änderung (Prozentpunkte je Sekunde)</span><input name="rate_pct_s" type="number" min="0" max="100" value="1" step="any" required></label>
<button type="submit" id="pidSubmit" disabled data-chart-en="Simulate PID">PID simulieren</button>
<p id="pidResult" role="status"></p>
<details id="pidSamples" hidden><summary data-chart-en="Simulated outputs">Simulierte Stellgrößen</summary><ol></ol></details>
</form></details>
<details id="climateScore" ontoggle="if(this.open)openClimateScore()"><summary data-chart-en="Climate score">Klimabewertung</summary>
<form id="climateScoreForm" onsubmit="event.preventDefault();calculateClimateScore()" oninput="clearClimateScore()">
<label><span data-chart-en="Evaluation period">Bewertungszeitraum</span><select id="climateScoreWindow">
<option value="1" data-chart-en="Last minute">Letzte Minute</option><option value="5" data-chart-en="Last 5 minutes">Letzte 5 Minuten</option>
<option value="15" selected data-chart-en="Last 15 minutes">Letzte 15 Minuten</option><option value="30" data-chart-en="Last 30 minutes">Letzte 30 Minuten</option>
<option value="60" data-chart-en="Last hour">Letzte Stunde</option></select></label>
<div id="climateScoreInputs"></div>
<button type="button" id="climateScoreAdd" onclick="addClimateScoreComponent(true)" disabled data-chart-en="Add measurement">Messgröße hinzufügen</button>
<button type="submit" id="climateScoreSubmit" disabled data-chart-en="Calculate climate score">Klimabewertung berechnen</button>
<p id="climateScoreResult" role="status"></p><ul id="climateScoreBreakdown" hidden></ul>
</form></details>
</fieldset>
</details>
</section>
<details class="card" id="usageMeters" hidden><summary data-period-en="Estimate consumption">Verbrauch schätzen</summary>
<p class="sub" data-period-en="For loads with a fixed rate while on. Estimates use switching commands. The alert does not switch off the load. Save in Pause and resume counting after a restart. Unsaved time is lost on restart.">Für Lasten mit festem Verbrauch je Einschaltzeit. Die Schätzung beruht auf Schaltbefehlen.
Der Hinweis schaltet nichts ab. In Pause speichern und nach einem Neustart die Zählung erneut starten.
Ungespeicherte Zeit geht beim Neustart verloren.</p>
<label><span data-period-en="Switched output">Schaltausgang</span><select id="meterOutput" onchange="gateUsageMeters()"></select></label>
<p id="meterStatus" role="status"></p>
<div id="meterSetup">
<label><span data-period-en="Estimate">Schätzung</span><select id="meterUnit" onchange="changeMeterUnit()">
<option value="Wh" data-period-en="Energy in Wh">Stromverbrauch in Wh</option><option value="mL" data-period-en="Volume in mL">Fördermenge in ml</option></select></label>
<label><span id="meterRateLabel">Leistung in W</span><input id="meterRate" inputmode="decimal" maxlength="11" oninput="gateUsageMeters()"></label>
<label><span id="meterLimitLabel">Hinweis ab Wh</span><input id="meterLimit" inputmode="decimal" maxlength="11" oninput="gateUsageMeters()"></label>
</div>
<fieldset data-admin>
<button type="button" id="meterStart" onclick="meterCommand('start')" disabled data-period-en="Start counting now">Ab jetzt zählen</button>
<button type="button" id="meterResume" onclick="meterCommand('resume')" disabled data-period-en="Resume counting now">Ab jetzt weiterzählen</button>
<button type="button" id="meterSave" onclick="meterCommand('save')" disabled data-period-en="Save meter reading">Zählerstand speichern</button>
<button type="button" id="meterClear" onclick="meterCommand('clear')" disabled data-period-en="Remove meter">Zähler entfernen</button>
</fieldset>
</details>
</section>
<section id="view-manage" aria-label="Geräte" hidden>
<fieldset data-admin>
<div id="manageActions" class="heading"><div><h2>Geräte</h2></div><button class="primary" data-add-device onclick="startWizard()" disabled>Gerät hinzufügen</button></div>
<div id="deviceLinks" class="device-links"></div>
<div id="bulkPanel" class="actions"><button id="bulkEquipment" data-ui="editPorts" onclick="openBulk()">Alle Anschlüsse bearbeiten</button></div>
<details id="portMap"><summary data-ui="showMap">Anschlussplan anzeigen</summary><section class="card controller-card" aria-label="Controller-Anschlussplan"><div class="heading"><div><h3 data-ui="portMap">Anschlussplan</h3><p class="sub" data-ui="caseView">GROVA DC022B · Gehäuse-Draufsicht</p></div></div><div class="controller-layout"><svg id="controllerMap" viewBox="0 0 1000 1000" aria-labelledby="controllerTitle controllerDesc"><title id="controllerTitle" data-ui="caseTitle">GROVA DC022B · vereinfachte Draufsicht</title><desc id="controllerDesc" data-ui="caseDescription">Ausgänge oben von links nach rechts: 12 Volt 1, 12 Volt 2, 5 Volt, 0 bis 10 Volt 1 und 2. Sensoren unten links, Lüfter rechts neben der Anschlusswanne.</desc>
<rect x="50" y="50" width="900" height="900" rx="48" fill="#718367"/><rect x="63" y="63" width="874" height="874" rx="36" fill="#d9ccb0"/>
<path d="M88 405 Q80 405 80 415 V515 Q80 540 100 540 V845 Q100 860 125 870 V905 Q125 915 140 915 H420 Q430 915 430 900 V595 Q430 580 465 580 V445 Q465 430 450 430 H160 Q155 430 155 415 V405Z" fill="#17231e"/>

<g class="connector" data-connector="OUT12_1" role="button" tabindex="0" aria-label="12 V · 1" aria-pressed="false"><title>12 V · 1</title><rect class="hit" x="125" y="55" width="96" height="157" rx="9"/><rect x="133" y="68" width="80" height="116" rx="5" fill="#414944"/><rect x="143" y="62" width="23" height="88" rx="5" fill="#b2834b"/><rect x="173" y="62" width="23" height="88" rx="5" fill="#b2834b"/><text x="173" y="200" text-anchor="middle">12 V · 1</text><circle class="occupied" cx="206" cy="74" r="7"/></g>
<g class="connector" data-connector="OUT12_2" role="button" tabindex="0" aria-label="12 V · 2" aria-pressed="false"><title>12 V · 2</title><rect class="hit" x="257" y="55" width="96" height="157" rx="9"/><rect x="265" y="68" width="80" height="116" rx="5" fill="#414944"/><rect x="275" y="62" width="23" height="88" rx="5" fill="#b2834b"/><rect x="305" y="62" width="23" height="88" rx="5" fill="#b2834b"/><text x="305" y="200" text-anchor="middle">12 V · 2</text><circle class="occupied" cx="338" cy="74" r="7"/></g>
<g class="connector" data-connector="OUT5_1" role="button" tabindex="0" aria-label="5 V" aria-pressed="false"><title>5 V</title><rect class="hit" x="389" y="55" width="96" height="157" rx="9"/><rect x="397" y="68" width="80" height="116" rx="5" fill="#414944"/><rect x="407" y="62" width="23" height="88" rx="5" fill="#b2834b"/><rect x="437" y="62" width="23" height="88" rx="5" fill="#b2834b"/><text x="437" y="200" text-anchor="middle">5 V</text><circle class="occupied" cx="470" cy="74" r="7"/></g>
<g class="connector" data-connector="0_10V_OUT_1" role="button" tabindex="0" aria-label="0–10 V · 1" aria-pressed="false"><title>0–10 V · 1</title><rect class="hit" x="521" y="55" width="96" height="157" rx="9"/><rect x="529" y="68" width="80" height="116" rx="5" fill="#414944"/><rect x="539" y="62" width="23" height="88" rx="5" fill="#b2834b"/><rect x="569" y="62" width="23" height="88" rx="5" fill="#b2834b"/><text x="569" y="200" text-anchor="middle">0–10 V · 1</text><circle class="occupied" cx="602" cy="74" r="7"/></g>
<g class="connector" data-connector="0_10V_OUT_2" role="button" tabindex="0" aria-label="0–10 V · 2" aria-pressed="false"><title>0–10 V · 2</title><rect class="hit" x="653" y="55" width="96" height="157" rx="9"/><rect x="661" y="68" width="80" height="116" rx="5" fill="#414944"/><rect x="671" y="62" width="23" height="88" rx="5" fill="#b2834b"/><rect x="701" y="62" width="23" height="88" rx="5" fill="#b2834b"/><text x="701" y="200" text-anchor="middle">0–10 V · 2</text><circle class="occupied" cx="734" cy="74" r="7"/></g>
<g class="connector" data-connector="display" role="button" tabindex="0" aria-label="Display einstellen" aria-pressed="false"><rect class="hit screen" x="322" y="227" width="304" height="176" rx="10"/><text x="474" y="300" text-anchor="middle" class="screen-label">GROVA</text><text x="474" y="328" text-anchor="middle" class="screen-small">CORE</text></g>
<g class="connector" data-connector="encoder" role="button" tabindex="0" aria-label="Drehgeber – Hardwarebedienung" aria-pressed="false"><circle class="hit" cx="812" cy="313" r="96"/><circle cx="812" cy="313" r="73" fill="#414944"/><path d="M812 248 V265" stroke="#a7b49e" stroke-width="5"/><text x="812" y="427" text-anchor="middle" data-ui="encoder">Drehgeber</text></g>
<g class="connector" data-connector="FAN1" role="button" tabindex="0" aria-label="PWM-Lüfter 1" aria-pressed="false"><rect class="hit" x="582" y="445" width="111" height="65" rx="6"/><rect x="590" y="453" width="95" height="25" fill="#9ca495"/><circle cx="603" cy="475" r="4" fill="#d8be7d"/><circle cx="626" cy="475" r="4" fill="#d8be7d"/><circle cx="649" cy="475" r="4" fill="#d8be7d"/><circle cx="672" cy="475" r="4" fill="#d8be7d"/><text x="638" y="500" text-anchor="middle">FAN 1</text><circle class="occupied" cx="680" cy="456" r="6"/></g>
<g class="connector" data-connector="FAN2" role="button" tabindex="0" aria-label="PWM-Lüfter 2" aria-pressed="false"><rect class="hit" x="582" y="520" width="111" height="65" rx="6"/><rect x="590" y="528" width="95" height="25" fill="#9ca495"/><circle cx="603" cy="550" r="4" fill="#d8be7d"/><circle cx="626" cy="550" r="4" fill="#d8be7d"/><circle cx="649" cy="550" r="4" fill="#d8be7d"/><circle cx="672" cy="550" r="4" fill="#d8be7d"/><text x="638" y="575" text-anchor="middle">FAN 2</text><circle class="occupied" cx="680" cy="531" r="6"/></g>
<g class="connector future" data-connector="onewire" role="button" tabindex="0" aria-label="1W – noch nicht verfügbar" aria-pressed="false"><rect class="hit" x="195" y="445" width="50" height="85" rx="5"/><rect x="203" y="453" width="34" height="51" fill="#657164"/><text x="220.0" y="520" text-anchor="middle">1W</text></g>
<g class="connector future" data-connector="safety" role="button" tabindex="0" aria-label="SAFE – noch nicht verfügbar" aria-pressed="false"><rect class="hit" x="255" y="445" width="50" height="85" rx="5"/><rect x="263" y="453" width="34" height="51" fill="#657164"/><text x="280.0" y="520" text-anchor="middle">SAFE</text></g>
<g class="connector future" data-connector="water" role="button" tabindex="0" aria-label="H₂O – noch nicht verfügbar" aria-pressed="false"><rect class="hit" x="315" y="445" width="50" height="85" rx="5"/><rect x="323" y="453" width="34" height="51" fill="#657164"/><text x="340.0" y="520" text-anchor="middle">H₂O</text></g>
<g class="connector future" data-connector="adc1" role="button" tabindex="0" aria-label="ADC1 – noch nicht verfügbar" aria-pressed="false"><rect class="hit" x="195" y="545" width="50" height="80" rx="5"/><rect x="203" y="553" width="34" height="46" fill="#657164"/><text x="220.0" y="615" text-anchor="middle">ADC1</text></g>
<g class="connector future" data-connector="adc2" role="button" tabindex="0" aria-label="ADC2 – noch nicht verfügbar" aria-pressed="false"><rect class="hit" x="255" y="545" width="50" height="80" rx="5"/><rect x="263" y="553" width="34" height="46" fill="#657164"/><text x="280.0" y="615" text-anchor="middle">ADC2</text></g>
<g class="connector future" data-connector="uart" role="button" tabindex="0" aria-label="UART – noch nicht verfügbar" aria-pressed="false"><rect class="hit" x="410" y="445" width="48" height="130" rx="5"/><rect x="418" y="453" width="32" height="96" fill="#657164"/><text x="434.0" y="565" text-anchor="middle">UART</text></g>
<g class="connector future" data-connector="rs485" role="button" tabindex="0" aria-label="RS485 – noch nicht verfügbar" aria-pressed="false"><rect class="hit" x="83" y="445" width="63" height="67" rx="5"/><rect x="91" y="453" width="47" height="33" fill="#657164"/><text x="114.5" y="502" text-anchor="middle">RS485</text></g>
<g class="connector" data-connector="sensors" role="button" tabindex="0" aria-label="Sensoren – acht I²C-Ports" aria-pressed="false"><rect class="hit" x="144" y="645" width="280" height="248" rx="10"/>
<rect x="156" y="660" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="181" cy="676" r="3" fill="#414e44"/><circle cx="181" cy="696" r="3" fill="#414e44"/><circle cx="181" cy="716" r="3" fill="#414e44"/><circle cx="181" cy="736" r="3" fill="#414e44"/>
<rect x="220" y="660" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="245" cy="676" r="3" fill="#414e44"/><circle cx="245" cy="696" r="3" fill="#414e44"/><circle cx="245" cy="716" r="3" fill="#414e44"/><circle cx="245" cy="736" r="3" fill="#414e44"/>
<rect x="284" y="660" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="309" cy="676" r="3" fill="#414e44"/><circle cx="309" cy="696" r="3" fill="#414e44"/><circle cx="309" cy="716" r="3" fill="#414e44"/><circle cx="309" cy="736" r="3" fill="#414e44"/>
<rect x="348" y="660" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="373" cy="676" r="3" fill="#414e44"/><circle cx="373" cy="696" r="3" fill="#414e44"/><circle cx="373" cy="716" r="3" fill="#414e44"/><circle cx="373" cy="736" r="3" fill="#414e44"/>
<rect x="156" y="770" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="181" cy="786" r="3" fill="#414e44"/><circle cx="181" cy="806" r="3" fill="#414e44"/><circle cx="181" cy="826" r="3" fill="#414e44"/><circle cx="181" cy="846" r="3" fill="#414e44"/>
<rect x="220" y="770" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="245" cy="786" r="3" fill="#414e44"/><circle cx="245" cy="806" r="3" fill="#414e44"/><circle cx="245" cy="826" r="3" fill="#414e44"/><circle cx="245" cy="846" r="3" fill="#414e44"/>
<rect x="284" y="770" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="309" cy="786" r="3" fill="#414e44"/><circle cx="309" cy="806" r="3" fill="#414e44"/><circle cx="309" cy="826" r="3" fill="#414e44"/><circle cx="309" cy="846" r="3" fill="#414e44"/>
<rect x="348" y="770" width="50" height="95" rx="4" fill="#a7afa1"/><circle cx="373" cy="786" r="3" fill="#414e44"/><circle cx="373" cy="806" r="3" fill="#414e44"/><circle cx="373" cy="826" r="3" fill="#414e44"/><circle cx="373" cy="846" r="3" fill="#414e44"/>
<text x="284" y="915" text-anchor="middle" class="sensor-label" data-ui="sensorMap">SENSOREN · I²C</text></g>
<circle cx="703" cy="666" r="15" fill="#5b6656"/><circle cx="760" cy="666" r="8" fill="#414944"/><circle cx="794" cy="666" r="8" fill="#414944"/><circle cx="828" cy="666" r="8" fill="#414944"/>
<circle cx="106" cy="895" r="17" fill="#718367"/><circle cx="501" cy="895" r="17" fill="#718367"/>
<text x="744" y="822" class="case-wordmark" text-anchor="middle">GROVA</text><text x="744" y="850" text-anchor="middle">CORE · DC022B</text></svg>
<div><div id="mapPorts" class="map-ports" role="group" aria-label="Anschlüsse und Belegung"></div><p id="mapInfo" class="sub map-note" role="status"></p></div></div></section>
</details>
<section class="card" id="assignmentCard" hidden>
<div id="wizardHeader" class="heading" hidden><div><h2 id="wizardTitle">Gerät hinzufügen</h2><p id="wizardCaption" class="sub"></p></div></div>
<div id="wizardProgress" class="wizard-bar" aria-hidden="true" hidden></div>
<div id="wizardPorts" class="wizard-ports" hidden></div>
<p id="wizardIdentityHint" class="sub"></p>
<div id="bulkSelect" hidden><label><span data-ui="editGoto">Gehe zu Anschluss</span><select id="connectorSelect" onchange="selectConnector(this.value)"><option value="all" data-ui="editAll">Alle Anschlüsse</option></select></label></div>
<p class="notice" id="assignmentHelp"></p>
<details id="assignment" open><summary data-ui="editHeading">Belegung bearbeiten</summary><div id="equipmentEditor"></div><div class="actions" id="bulkSave"><button id="saveEquipment" class="primary" onclick="saveEquipment()" disabled data-ui="editSave">Pausiert speichern</button><button id="discardEquipment" onclick="buildEquipmentEditor(state)" data-ui="editDiscard">Entwurf verwerfen / neu laden</button></div><p class="sub" data-ui="editAnalog">0–10 V liefert das Steuersignal. Das Gerät wird separat versorgt.</p></details>
<div id="wizardReview" hidden></div><p id="wizardError" role="alert"></p>
<div class="actions" id="wizardActions" hidden><button id="wizardCancel" onclick="cancelWizard()" data-ui="editCancel">Abbrechen</button><button id="wizardBack" onclick="advanceWizard(-1)" data-ui="editBack">Zurück</button><button id="wizardRemove" onclick="removeWizardDevice()" hidden data-ui="editRemove">Gerät entfernen</button><button id="wizardNext" class="primary" onclick="advanceWizard(1)">Weiter</button></div>
</section></fieldset></section>
<section id="view-sensors" aria-label="Sensoren" tabindex="-1" hidden><div class="heading"><div><h2>Sensoren</h2><p class="sub">Unterstützte I²C-Sensoren erkennt der Core automatisch.</p></div></div><section class="card" id="sensorCard"><h3 data-ui="sensorTitle">Angeschlossene Sensoren</h3><p class="sub" id="sensorConnectionNotice" role="status" hidden></p><div class="stack" id="sensorList"></div></section>
<fieldset data-admin>
<details class="card" id="sensorRedundancy" ontoggle="if(this.open){refreshRedundancySources();checkSavedSerials();}"><summary data-ui="sensorRoles">Quellenredundanz prüfen</summary>
<form onsubmit="event.preventDefault();previewRedundancy()" oninput="clearRedundancyResult()">
<label><span data-ui="redSignal">Messgröße</span><select id="redundancySignal" onchange="refreshRedundancySources()">
<option value="climate.temperature_c" data-ui="redTemp">Temperatur (°C)</option><option value="climate.humidity_pct" data-ui="redHumidity">Luftfeuchte (%)</option>
<option value="climate.co2_ppm" data-ui="redCO2">CO₂ (ppm)</option><option value="climate.pressure_hpa" data-ui="redPressure">Luftdruck (hPa)</option>
<option value="light.lux" data-ui="redLux">Beleuchtungsstärke (lx)</option><option value="light.uv_index" data-ui="redUv">UV-Index</option></select></label>
<datalist id="redundancySources"></datalist>
<label><span data-ui="redPrimary">Hauptquelle</span><input id="redundancyPrimary" list="redundancySources" maxlength="39" required></label>
<label><span data-ui="redFallback">Ersatzquelle</span><input id="redundancyFallback" list="redundancySources" maxlength="39" required></label>
<label><span data-ui="redQuorum">Mindestens gültige Quellen</span><select id="redundancyQuorum"><option>1</option><option>2</option></select></label>
<label><span data-ui="redMaxSpread">Maximale Abweichung in der gewählten Einheit</span><input id="redundancySpread" type="number" min="0" step="any" required></label>
<button type="submit" data-ui="redCheck">Quellenauswahl prüfen</button><p role="status" id="redundancyResult"></p></form>
<button id="rememberRedundancy" disabled onclick="rememberRedundancy()" data-ui="redRemember">Auswahl für diesen Core im Browser speichern</button>
<button id="forgetRedundancy" disabled onclick="forgetRedundancy()" data-ui="redForget">Gespeicherte Auswahl löschen</button>
<p id="redundancyStorage" role="status"></p>
<p id="redundancyIdentity" role="status"></p>
<ol id="redundancyChanges" aria-label="Beobachtete Änderungen bei manueller Prüfung"></ol></details>
<details class="card" id="sensorReference" ontoggle="toggleSensorReference()"><summary data-ui="sensorReference">Sensor mit Referenzmessung vergleichen</summary>
<div id="sensorReplacements" role="status"></div>
<form id="sensorReferenceForm" onsubmit="event.preventDefault();compareSelectedSensorReference()" oninput="invalidateSensorComparison()">
<label><span data-ui="refPair">Sensor und Messgröße</span><select id="sensorReferenceChannel"></select></label>
<label><span data-ui="refEnter">Gleichzeitiger Referenzwert in der gewählten Einheit</span><input id="sensorReferenceValue" type="number" step="any" required></label>
<button type="submit" id="compareSensorReference" disabled data-ui="refCheck">Abweichung prüfen</button>
<button type="button" onclick="loadSensorReferences()" data-ui="refRefresh">Sensorliste aktualisieren</button>
<button type="button" id="rememberSensorReference" onclick="storeSensorReference()" disabled data-ui="refRemember">Referenz in diesem Browser merken</button>
<button type="button" id="readCorrectedSensor" onclick="previewCorrectedSensor()" disabled data-ui="refTest">Wert mit gemerktem Offset prüfen</button>
<button type="button" id="forgetSensorReference" onclick="removeSensorReference()" disabled data-ui="refForget">Gemerkte Referenz entfernen</button>
<button type="button" id="exportSensorReference" onclick="downloadSelectedReference()" disabled data-ui="refDownload">Referenzdatei herunterladen</button>
<label><span data-ui="refUpload">Referenzdatei für diesen Sensor prüfen</span><input type="file" id="importSensorReference" accept=".json,application/json" onchange="previewReferenceFile(this.files[0]);this.value=''" disabled></label>
<p id="sensorReferenceResult" role="status"></p></form>
<section id="displayOffsets" hidden aria-labelledby="offsetHeading">
<h3 id="offsetHeading" data-ui="refOffsets">Anzeigekorrekturen auf dem Core</h3>
<p class="sub" data-ui="refHelp">Nur hier für Temperatur und Feuchte. Regeln, Verlauf und MQTT behalten die Rohwerte. Der Core speichert bis zu acht Korrekturen. Änderungen erfordern Pause.</p>
<button type="button" id="saveSensorOffset" onclick="saveSensorOffset()" disabled data-ui="refSaveOffset">Gemerkten Offset auf dem Core speichern</button>
<button type="button" id="reloadOffsets" onclick="loadSensorReferences()" data-ui="refReload">Messwerte aktualisieren</button>
<p class="sub" id="offsetStatus" role="status"></p><ul id="offsetList"></ul>
<button type="button" id="resetSensorOffsets" onclick="changeSensorOffset(null)" hidden data-ui="refReset">Unbestätigte Korrekturen zurücksetzen</button>
</section></details>
<section class="card" id="namedClimatePanel" aria-labelledby="namedClimateHeading" hidden>
<div class="heading"><h3 id="namedClimateHeading" data-ui="virtualHeading">Virtuelle Klimasensoren</h3>
<button type="button" id="addNamedClimate" data-ui="addSensor" onclick="editNamedClimate()">Sensor hinzufügen</button></div>
<p class="sub" id="namedClimateStatus"></p>
<div class="stack" id="namedClimateList"></div>
<form id="namedClimateForm" hidden onsubmit="event.preventDefault();saveNamedClimate(false)">
<h4 id="namedClimateEditorTitle">Virtueller Klimasensor</h4>
<p class="sub" id="namedClimateRuleHint" hidden></p>
<label><span data-ui="vName">Name</span><input id="namedClimateName" maxlength="39" required></label>
<label><span data-ui="vTemp">Temperatur</span><select id="namedClimateTemperature" required></select></label>
<label><span data-ui="vHumidity">Luftfeuchtigkeit</span><select id="namedClimateHumidity" required></select></label>
<label><input type="checkbox" id="namedMarginEnabled" onchange="updateNamedMarginInputs()"><span data-ui="vMargin">Taupunktabstand berechnen</span></label>
<fieldset id="namedMarginInputs" hidden>
<label><span data-ui="vSurface">Temperatur am Messpunkt</span><select id="namedMarginSurface" required></select></label>
<label><span data-ui="vDew">Taupunkt von</span><select id="namedMarginDewPoint" required></select></label>
</fieldset>
<label><span data-ui="vCompare">Mit welchem Klimasensor vergleichen?</span><select id="namedComparisonReference" aria-describedby="namedComparisonHelp" onchange="updateNamedDryingInputs()"></select></label>
<p class="sub" id="namedComparisonHelp" data-ui="vHelp">GROVA zieht die Temperatur und relative Luftfeuchtigkeit der Referenz von den Werten dieses Sensors ab.</p>
<fieldset id="namedDryingFields" hidden disabled>
<legend><span data-ui="vDrying">Trocknungspotenzial beim Lüften</span></legend>
<label><span data-ui="vPressure">Luftdruck für den Feuchtevergleich</span><select id="namedDryingMode" onchange="updateNamedDryingInputs()">
<option value="" data-ui="vOff">Aus</option><option value="standard" data-ui="vStandard">Standarddruck (Schätzung)</option>
<option value="measured" data-ui="vMeasured">Gemessener Luftdruck</option>
</select></label>
<label id="namedDryingLocalField" hidden><span data-ui="vLocal">Luftdruck am Messort</span><select id="namedDryingLocal" required disabled></select></label>
<label id="namedDryingReferenceField" hidden><span data-ui="vRefPressure">Luftdruck an der Referenz</span><select id="namedDryingReference" required disabled></select></label>
<p class="sub" data-ui="vOutside">Wähle die Außenluft als Referenz. Positive Werte bedeuten, dass sie weniger Wasser pro kg trockener Luft enthält.</p>
</fieldset>
<label><input type="checkbox" id="namedCo2Enabled" aria-describedby="namedCo2Availability" onchange="updateNamedCo2Inputs()"><span data-ui="vCompareCO2">CO₂ vergleichen</span></label>
<p class="sub" id="namedCo2Availability" hidden data-ui="vTwo">Für den Vergleich müssen zwei CO₂-Sensoren erkannt sein.</p>
<fieldset id="namedCo2Inputs" hidden disabled>
<legend><span data-ui="vCO2">CO₂-Vergleich</span></legend>
<label><span data-ui="vCO2Local">CO₂ am Messort</span><select id="namedCo2Source" onchange="updateNamedCo2Inputs()" required></select></label>
<label><span data-ui="vCO2Ref">CO₂ an der Referenz</span><select id="namedCo2Reference" onchange="updateNamedCo2Inputs()" required></select></label>
<p class="sub" data-ui="vCO2Help">Messort minus Referenz. Wähle zwei verschiedene CO₂-Sensoren.</p>
</fieldset>
<label><span data-ui="vLeaf">Blatt-VPD
</span><select id="namedLeafMode" onchange="updateNamedLeafInputs()">
<option value="" data-ui="vOff">Aus</option><option value="measured" data-ui="vLeafMeasured">Blatttemperatur gemessen</option>
<option value="estimated" data-ui="vLeafEstimated">Blatttemperatur geschätzt</option>
</select></label>
<label id="namedLeafSourceField" hidden><span data-ui="vLeafSensor">Temperatur am Blatt</span><select id="namedLeafSource" required></select></label>
<label id="namedLeafAirField" hidden><span data-ui="vLeafAir">Dampfdruck für Blatt-VPD</span><select id="namedLeafAir"></select></label>
<label id="namedLeafOffsetField" hidden><span data-ui="vLeafOffset">Abweichung zur Lufttemperatur in K</span><input type="number" id="namedLeafOffset" min="-100" max="100" step="any" required></label>
<p id="namedClimateStaleHint" role="status" hidden data-ui="vStale"></p>
<p id="namedClimatePauseHint" role="status" hidden data-ui="vPause">Speichere die Pause erneut, bevor du virtuelle Sensoren speicherst oder entfernst.</p>
<div class="actions"><button id="saveNamedClimateButton" class="primary" data-ui="vSave">Speichern</button>
<button type="button" id="removeNamedClimate" onclick="saveNamedClimate(true)" hidden data-ui="vRemove">Entfernen</button>
<button type="button" onclick="closeNamedClimate()" data-ui="vCancel">Abbrechen</button></div>
</form>
</section></fieldset></section>
<section id="view-settings" aria-label="Einstellungen" hidden><div class="heading"><h2>System</h2>
<label id="uiLanguageBar"><span id="uiLanguageLabel">Sprache / Language</span>
<select id="uiLanguage" onchange="setUiLanguage(this.value,true)" aria-describedby="uiLanguageScope">
<option value="" disabled>Je Bereich</option>
<option value="de" lang="de">Deutsch</option><option value="en" lang="en">English</option></select></label></div>
<p id="uiLanguageScope" class="sub"></p><div class="settings stack">
<fieldset data-admin>
<div><button type="button" id="systemSetup" data-ui="onboardingTitle" onclick="openOnboarding()" disabled></button>
<small id="setupNote" data-ui="setupPause" hidden></small></div>
<section class="card"><h3 data-ui="wifiLabel">WLAN</h3><p id="wifiStatus" class="sub"></p><a href="/wifi" data-ui="wifiLink">WLAN einrichten oder wechseln →</a></section>
<section class="card"><h3 data-ui="timeLabel">Uhrzeit</h3><div id="clock"></div><div id="timezoneControls" hidden><label><span data-ui="zoneLabel">Zeitzone für Zeitpläne</span> <select id="scheduleZone" disabled></select></label><button id="saveZone" onclick="saveScheduleZone()" disabled data-ui="applyZone">Zeitzone übernehmen</button></div><button id="rtcToggle" onclick="send({cmd:'set_rtc_config',enabled:!state.rtc.enabled})" disabled>Hardware-Uhr umschalten</button><button id="manualClock" type="button" onclick="useBrowserTime()" hidden disabled data-ui="browserClock">Browserzeit übernehmen</button><label id="manualRtcOption" hidden><input id="manualRtcWrite" type="checkbox" disabled> <span data-ui="alsoSave">Auch in der Hardware-Uhr speichern</span></label><p id="manualClockHint" class="sub" hidden data-ui="pauseClock">Zum Einstellen der Uhrzeit zuerst den Betrieb pausieren.</p></section>
<details class="card" id="historyRetention" hidden><summary data-period-en="History retention on the Core">Speicherdauer auf dem Core</summary>
<p class="sub" data-period-en="Only the limit is saved. Readings stay in memory until restart. Rules retain access to the last hour.">Messwerte bleiben nur bis zum Neustart im Arbeitsspeicher. Gespeichert wird die Obergrenze. Die letzte Stunde bleibt für Regeln verfügbar.</p>
<label><span data-period-en="Keep history">Verläufe aufbewahren</span><select id="retentionLimit" onchange="gateHistoryRetention()">
<option value="live" data-period-en="Last hour only">Nur die letzte Stunde</option>
<option value="daily" data-period-en="Up to 24 hours">Bis zu 24 Stunden</option>
<option value="weekly" data-period-en="Up to 7 days">Bis zu 7 Tage</option>
<option value="monthly" data-period-en="Up to 30 days">Bis zu 30 Tage</option>
</select></label>
<p class="sub" id="retentionStatus" role="status"></p>
<button type="button" id="saveRetention" onclick="saveHistoryRetention()" disabled data-period-en="Save limit in Pause">Obergrenze in Pause speichern</button>
</details>
</fieldset>
<details class="card" id="historyLanguages"><summary data-ui="historyLanguages">Sprache für Verlauf und Ereignisse</summary>
<label><span data-period-en="Language for chart and period history">Sprache für Diagramm und Zeitraumverlauf</span>
<select id="periodLanguage" onchange="setPeriodLanguage(this.value,true)">
<option value="de" lang="de">Deutsch</option><option value="en" lang="en">English</option>
</select></label>
<label><span data-event-en="Language for events, warnings and output safety">Sprache für Ereignisse, Warnungen und Ausgangssicherheit</span><select id="eventLanguage" onchange="setEventLanguage(this.value,true)"><option value="de" lang="de">Deutsch</option><option value="en" lang="en">English</option></select></label>
</details>
<fieldset data-admin>
<h3 data-ui="advancedSettings"></h3>
<details class="card" id="settingReview"><summary data-ui="oneSetting">Einzelne Systemeinstellung wiederherstellen</summary>
<p class="sub" data-ui="stepHelp">Für die nächste Einstellungsdatei aus dem geprüften Wiederherstellungsplan. Geräte, Messquellen und Layout haben eigene Importe.</p>
<label><span data-ui="stepFile">Einstellungsdatei aus dem Plan</span><input type="file" accept=".json,application/json" id="settingFile" onchange="previewSetting(this.files[0])"></label>
<p id="settingReviewText" role="status" class="sub"></p>
<button type="button" id="applySetting" onclick="applyReviewedSetting()" disabled data-ui="stepApply">Einstellung in Pause übernehmen</button>
</details>
<section class="card"><h3 data-ui="appProfile">Anwendungsprofil prüfen</h3>
<p class="sub" data-ui="chooseProfile">Datei auswählen und Sensoren und Geräte den Profilrollen zuordnen.</p>
<label><span data-ui="profileFile">Profildatei</span><input id="applicationProfileFile" type="file" accept=".json,application/json" onchange="previewApplicationProfile(this.files[0])"></label>
<details><summary data-ui="profileLibrary">Profilbibliothek auf dem Core</summary>
<button type="button" id="loadProfileCatalog" onclick="loadProfileCatalog()" data-ui="catLoad">Profilbibliothek laden</button>
<div id="profileCatalogChoices" hidden>
<label><span data-ui="catChoose">Profil</span><select id="profileCatalogEntry"></select></label>
<button type="button" onclick="previewCatalogEntry()" data-ui="catCheck">Ausgewähltes Profil prüfen</button>
</div><p id="profileCatalogStatus" class="sub" role="status"></p></details>
<p id="applicationProfileStatus" role="status">Noch kein Profil ausgewählt.</p>
<div id="applicationProfileBindings" hidden></div>
<details id="phaseClock" hidden>
<summary data-ui="phaseHeading">Phasenzeit auf dem Core</summary>
<p id="phaseCurrent" role="status"></p>
<p class="sub" data-ui="phaseHelp">Nur die freigegebene Betriebszeit zählt. Vor einem Neustart in Pause speichern.
Die Phasen schalten keine Geräte. Ein Wechsel beginnt bei null.</p>
<button type="button" id="phaseArm" onclick="phaseCommand('arm')" disabled data-ui="phaseArm">Zeitmessung für die nächste Freigabe aktivieren</button>
<button type="button" id="phaseSave" onclick="phaseCommand('save')" disabled data-ui="phaseSave">Stand speichern</button>
<button type="button" id="phaseNext" onclick="phaseCommand('next')" disabled data-ui="phaseNext">Nächste Phase</button>
<button type="button" id="phaseClear" onclick="phaseCommand('clear')" disabled data-ui="phaseClear">Phasenplan entfernen</button>
</details></section>
<section class="card"><h3 data-ui="backups">Sicherungen</h3><details>
<summary data-ui="backupLayout">Layout-Sicherung</summary>
<button type="button" onclick="exportDashboardLayout()" data-ui="layoutDownload">Layout herunterladen</button>
<label><span data-ui="layoutFile">Layoutdatei</span><input id="dashboardLayoutFile" type="file" accept=".json,application/json" onchange="previewDashboardLayout(this.files[0])"></label>
<p class="sub" id="dashboardBackupStatus" role="status"></p>
<button type="button" id="checkDashboardBackup" onclick="checkDashboardBackup()" disabled data-ui="layoutCheck">Layout auf dem Core prüfen</button>
<button type="button" id="applyDashboardBackup" onclick="restoreDashboardLayout()" disabled data-ui="layoutApply">Layout im Browser übernehmen</button>
</details></section>
<section class="card"><h3 data-ui="equipmentBackup">Geräte und Regeln sichern</h3><p class="sub" data-ui="equipmentContents">Sichert Zuordnungen, Betriebsarten und Regeln als JSON-Datei. Ohne WLAN-/MQTT-Passwörter, aktuelle Ein-/Auszustände, Messwertverlauf oder Laufjournale.</p><button id="exportConfiguration" onclick="downloadConfiguration()" data-ui="downloadConfig">Konfiguration herunterladen</button><label><span data-ui="chooseBackup">Sicherung auswählen</span><input id="backupFile" type="file" accept="application/json,.json" onchange="previewConfiguration(this.files[0])"></label><p id="backupPreview" class="sub">Noch keine Sicherung ausgewählt.</p><details id="backupDetails" hidden><summary data-ui="savedDevices">Geräte in der Sicherung</summary><div id="backupItems"></div></details><p class="notice" data-ui="restoreWarning">Wiederherstellen pausiert alle Geräte. Danach bleiben die Ausgänge gesperrt, bis du den Betrieb ausdrücklich fortsetzt. Ungespeicherte Entwürfe werden ersetzt.</p><button id="checkEquipmentBackup" onclick="checkRestoreBackup(false)" disabled data-ui="checkBackup">Gerätesicherung auf diesem Core prüfen</button><span id="equipmentBackupCheck" role="status"></span><button id="restoreConfiguration" onclick="restoreConfiguration()" disabled data-ui="restoreBackup">Ausgewählte Sicherung wiederherstellen</button></section>
<details class="card" id="resetPanel"><summary data-ui="resetSettings">Einstellungen zurücksetzen</summary>
<p class="sub" data-ui="resetHelp">Wähle einen Bereich und prüfe die Folgen. Jeder Schritt wird einzeln bestätigt. Sichere wichtige Einstellungen vorher. WLAN und MQTT bleiben erhalten.</p>
<fieldset id="resetFields" style="min-width:0;margin:0;padding:0;border:0">
<label><span data-ui="resetPick">Bereich auswählen</span><select id="resetScope" onchange="selectResetScope()">
<option value="" data-ui="resetChoose">Bitte auswählen</option><option value="equipment" data-ui="resetDevices">Geräte, Zeitpläne und Regeln</option>
<option value="sensors" data-ui="resetNamed">Benannte Klimasensoren</option><option value="targets" data-ui="resetClimate">Klimazielwerte</option>
<option value="layout" data-ui="resetLayout">Gespeichertes Core-Layout</option></select></label>
<div data-reset="equipment" hidden>
<p class="sub" id="equipmentResetHint" data-ui="resetDeviceHint">Entfernt alle Geräte, Zeitpläne und zugehörigen Regeln. Beide Lüfteranschlüsse werden deaktiviert. Pumpenjournale und Tageskonten, Sensoren, Lüftergrenzen und Netzwerk bleiben erhalten. Sichere bei Bedarf zuerst die Konfiguration. Speichere oder verwirf offene Entwürfe und pausiere den Betrieb.</p>
<button type="button" id="resetEquipment" onclick="resetEquipment()" aria-describedby="equipmentResetHint" disabled data-ui="resetDeviceButton">Gerätebelegung zurücksetzen</button>
</div><div data-reset="sensors" hidden>
<p class="sub" id="resetVirtualHint" data-ui="resetNamedHint">Zum Zurücksetzen den Betrieb pausieren und benannte Klimasensoren aus Geräte- und Lüfterregeln entfernen.</p>
<button type="button" aria-describedby="resetVirtualHint" id="resetVirtualSensors" onclick="resetVirtualSensors()" disabled data-ui="resetNamedButton">Benannte Klimasensoren zurücksetzen</button>
<p class="sub" data-ui="resetNamedRisk">Das Löschen betrifft auch unbestätigte Änderungen. Physische Sensoren bleiben verfügbar.</p>
</div><div data-reset="targets" hidden>
<p id="targetResetHint" class="sub" data-ui="resetTargetHint">In Pause lassen sich Temperatur und Luftfeuchtigkeit auf 23 °C und 65 % zurücksetzen.</p>
<button type="button" id="resetTargets" onclick="resetTargets()" aria-describedby="targetResetHint" disabled data-ui="resetTargetButton">Klimazielwerte zurücksetzen</button>
</div><div data-reset="layout" hidden>
<p class="sub" id="sharedResetHint" data-ui="resetSharedHint">Stellt die Standardansicht auf dem Core wieder her. Das Layout in diesem Browser bleibt erhalten. Der Betrieb läuft unverändert weiter.</p>
<button type="button" id="resetSystemDashboard" onclick="syncDashboardLayout('reset',el('resetLayoutStatus'))" aria-describedby="sharedResetHint" disabled data-ui="resetSharedButton">Core-Layout zurücksetzen</button>
<p id="resetLayoutStatus" role="status" class="sub"></p>
</div></fieldset></details>
<details class="card" id="virtualBackupPanel" hidden>
<summary data-ui="backupClimate">Virtuelle Klimasensoren sichern</summary>
<p class="sub" data-ui="sensorRestoreHelp">Bei einer Wiederherstellung zuerst die Klimasensoren und danach Geräte und Regeln importieren.</p>
<button type="button" id="downloadVirtualBackup" onclick="exportVirtualSensors()" disabled data-ui="downloadNamed">Klimasensoren herunterladen</button>
<label><span data-ui="chooseNamed">Sicherung der Klimasensoren</span><input id="virtualBackupFile" type="file" accept="application/json,.json" onchange="previewVirtualBackup(this.files[0])"></label>
<p id="virtualBackupStatus" class="sub" role="status">Noch keine Sicherung ausgewählt.</p>
<button type="button" id="checkVirtualBackup" onclick="checkRestoreBackup(true)" disabled data-ui="checkNamed">Klimasicherung auf diesem Core prüfen</button><span id="virtualBackupCheck" role="status"></span><button type="button" id="restoreVirtualBackup" onclick="importVirtualSensors()" disabled data-ui="restoreNamed">Klimasensoren wiederherstellen</button>
<p class="sub" id="virtualWriteHint" role="status" hidden data-ui="namedWriteHint">Speicherung unbestätigt. Die Sicherung enthält den letzten geprüften Stand. Zurücksetzen löscht auch nicht bestätigte Änderungen.</p>
</details>
</fieldset>
<section class="card"><h3>Display</h3><p id="displayStatus" class="sub"></p>
<details id="panelGuide" ontoggle="renderPanelGuide()"><summary>Menü am Display · OLED menu</summary>
<label>Sprache der Anleitung · Guide language<select id="panelGuideLocale" onchange="renderPanelGuide(true)"><option value="de">Deutsch</option><option value="en">English</option></select></label>
<div id="panelGuideBody"><p id="panelLocale"></p><p id="panelSteps"></p>
<details><summary id="panelWordsTitle"></summary><ul id="panelWords"></ul></details></div>
</details>
<fieldset data-admin>
<details><summary data-ui="displaySetup">Display einstellen</summary><form onsubmit="event.preventDefault();saveDisplay()">
<label>Controller<select id="displayController" onchange="updateDisplayOffset(true)">
<option value="ssd1317" data-offset="80" data-max="95">SSD1317</option>
<option value="ssd1306" data-offset="0" data-max="63">SSD1306</option>
<option value="ssd1312" data-offset="0" data-max="63">SSD1312 · GME64128-02</option>
<option value="sh1107" data-offset="96" data-max="127">SH1107 · GME64128-02</option>
</select></label>
<label><span data-ui="displayOrientation">Ausrichtung</span><select id="displayRotation"><option value="0">0°</option><option value="1">90°</option><option value="2">180°</option><option value="3">270°</option></select></label>
<label><span data-ui="displayOffset">Zeilenoffset</span><input id="displayOffset" type="number" min="0" max="95" value="80" required></label>
<button id="saveDisplay" type="submit" disabled data-ui="displaySave">Display speichern</button></form></details></fieldset>
</section>
<section class="card"><details><summary data-ui="advanced">Erweitert</summary><fieldset data-admin>
<details><summary data-ui="brokerSetup">MQTT-Verbindung</summary><label>Broker<input id="mqttHost" maxlength="128" placeholder="IP-Adresse oder Hostname"></label><label>Port<input id="mqttPort" type="number" min="1" max="65535" value="1883"></label><label><span data-ui="brokerUser">Benutzer</span><input id="mqttUser" maxlength="64" autocomplete="username"></label><label><span data-ui="brokerPass">Passwort</span><input id="mqttPassword" type="password" maxlength="128" autocomplete="new-password"></label><label><input type="checkbox" id="mqttTls" onchange="mqttTlsChanged(true)"> <span data-ui="brokerTls">TLS mit privater CA</span></label><label id="mqttCaField" hidden><span data-ui="brokerPem">Öffentliches CA-Zertifikat (PEM)</span><textarea id="mqttCa" maxlength="3072" placeholder="-----BEGIN CERTIFICATE-----"></textarea><small data-ui="brokerReuse">Bei der ersten TLS-Einrichtung erforderlich. Leer lassen, um die gespeicherte CA weiterzuverwenden.</small></label><button onclick="saveMqtt()" data-ui="brokerSave">MQTT speichern</button><p class="sub" data-ui="brokerHelp">Optional. Passwort beim Speichern erneut eingeben. Leerer Broker deaktiviert MQTT.</p></details>

<details id="otaWatchPanel" hidden><summary>OTA-Übertragung beobachten</summary>
<p class="sub">Vor dem Update öffnen. Die Anzeige wartet bis zu zwei Minuten. Die Übertragung wird separat gestartet.</p>
<button type="button" id="otaWatch" disabled onclick="toggleOtaWatch()">Anzeige starten</button>
<progress id="otaBytes" hidden max="1" value="0" aria-label="Übertragene Firmware"></progress>
<p id="otaWatchStatus" role="status"></p></details>
<details id="otaHostnamePanel" hidden><summary></summary>
<form onsubmit="event.preventDefault();saveOtaHostname()"><label><span id="otaPrefixLabel"></span><input id="otaPrefix" maxlength="24" pattern="[a-z0-9]([a-z0-9\-]{0,22}[a-z0-9])?" aria-describedby="otaPrefixHelp"></label>
<p class="sub" id="otaPrefixHelp"></p>
<p id="otaPrefixFault" role="status" hidden></p>
<button type="submit" id="saveOtaPrefix" disabled></button></form></details>
<details id="mqttInputs" ontoggle="if(this.open)renderMqttInputs()"><summary data-ui="bindings">Externe MQTT-Messwerte</summary>
<ul id="mqttInputList"></ul>
<form onsubmit="event.preventDefault();saveMqttInput()">
<label><span data-ui="bindingId">Eingangskennung</span><input id="mqttInputId" pattern="[a-z0-9]{1,18}" maxlength="18" required></label>
<label><span data-ui="bindingSignal">Messgröße</span><select id="mqttInputSignal">
<option value="climate.temperature_c" data-ui="bindingTemp">Temperatur (°C)</option><option value="climate.humidity_pct" data-ui="bindingHumidity">Luftfeuchtigkeit (%)</option>
<option value="climate.pressure_hpa" data-ui="bindingPressure">Luftdruck (hPa)</option><option value="climate.co2_ppm">CO₂ (ppm)</option>
<option value="light.lux" data-ui="bindingLux">Beleuchtungsstärke (lx)</option></select></label>
<button type="submit" data-ui="bindingAdd">Eingang hinzufügen</button></form>
<button type="button" id="downloadMqttInputs" disabled onclick="downloadMqttInputs()" data-ui="bindingBackup">Zuweisungen sichern</button>
<label><span data-ui="bindingFile">Zuweisungen aus Sicherung prüfen</span><input type="file" id="mqttInputBackup" accept=".json,application/json" onchange="const file=this.files[0];this.value='';previewMqttInputs(file)"></label>
<p id="mqttInputRestoreReview" role="status"></p>
<button type="button" id="restoreMqttInputs" disabled onclick="restoreMqttInputs()" data-ui="bindingApply">Geprüfte Zuweisungen in Pause übernehmen</button></details>
</fieldset>
<details><summary id="diagnosticsTitle"></summary>
<div id="bootLanguageBar">
<label><span id="bootLanguageLabel"></span>
<select id="bootLanguage" onchange="setBootLanguage(this.value,true)">
<option value="de" lang="de">Deutsch</option><option value="en" lang="en">English</option></select></label>
<p class="sub" id="bootUnavailable"></p></div>
<div id="system" tabindex="-1"></div>
<fieldset data-admin>
<div id="fanPolicyRepair" class="notice" hidden><p id="fanRepairNote"></p>
<button type="button" id="repairFanPolicy1" onclick="repairFanPolicy(1)" hidden disabled></button>
<button type="button" id="repairFanPolicy2" onclick="repairFanPolicy(2)" hidden disabled></button></div></fieldset>
<button type="button" id="downloadDiagnostics" onclick="downloadDiagnostics()" disabled></button><fieldset data-admin>
<details id="outputTests"><summary></summary><p class="notice"></p><div id="outputs"></div></details></fieldset>
<details><summary id="rawSensorsTitle"></summary><pre id="devices"></pre></details></details></details></section></div></section>
<div id="message" role="status" aria-live="polite"></div>
<script>
const el=id=>document.getElementById(id);
let selectedConnector='all', currentView='overview', bulkOpen=false, wizard=null, equipmentSaving=false;
let state=null,initialized=false,busy=false,connected=false,equipmentRevision=-1,equipmentDirty=false;
let equipmentBoot='',equipmentStale=false;
function equipmentConflict(d){
 if(!d||equipmentRevision<0)return false;
 if(!d.boot_session_id||d.boot_session_id!==equipmentBoot||d.equipment_revision!==equipmentRevision||
    !isUint32(d.equipment_revision)||coreChanged)equipmentStale=true;
 return equipmentStale;
}
let pendingEquipment=null,statusBusy=false,lastCommandUncertain=false;
let controlCore=null,coreChanged=false;
function blockChangedCore(current){
 coreChanged=true;
 el('coreChange').hidden=false;
 changedCoreId=current;showChangedCoreIds();
 el('message').textContent=operationText('blocked');
}
let statusVisibilityEpoch=0,uncertainCommandEpoch=0;
let backupDraft=null,equipmentBackupContext=null,backupLoadSerial=0,historyData=null,historyBusy=false,historyFetchedAt=null,historySession=0;
const airVpdQuantity='climate.air_vpd_kpa';
const signalNames={'climate.saturation_vapor_pressure_kpa':'Sättigungsdampfdruck','climate.vapor_pressure_kpa':'Wasserdampfpartialdruck',[airVpdQuantity]:'Luft-VPD','climate.dew_point_c':'Taupunkt','climate.wet_bulb_estimated_c':'Feuchtkugeltemperatur (geschätzt)','climate.temperature_difference_k':'Temperaturdifferenz','climate.humidity_difference_pp':'Feuchtedifferenz (relativ)','climate.co2_difference_ppm':'CO₂-Differenz','climate.drying_potential_g_kg':'Trocknungspotenzial','climate.drying_potential_estimated_g_kg':'Trocknungspotenzial (geschätzt)','climate.dew_point_margin_k':'Taupunktabstand','climate.leaf_vpd_kpa':'Blatt-VPD (gemessene Blatttemperatur)','climate.leaf_vpd_estimated_kpa':'Blatt-VPD (geschätzt)','climate.absolute_humidity_g_m3':'Absolute Luftfeuchtigkeit','climate.temperature_c':'Temperatur','climate.humidity_pct':'Luftfeuchtigkeit','climate.pressure_hpa':'Luftdruck','climate.co2_ppm':'CO₂','light.lux':'Helligkeit','light.uv_index':'UV-Index'};
const pumpBlockReasons={
 PUMP_CLOCK_REVERSED:'Uhrzeit liegt vor dem letzten Pumpeneintrag',
 PUMP_INPUT_CHANGED:'Messwert bei Pumpenstart veraltet oder geändert. Impuls entfällt.',
 PUMP_TIME_CHANGED:'Uhrzeit oder Budgettag beim Pumpenstart nicht mehr gültig. Impuls entfällt.',
 PUMP_COOLDOWN:'Mindestpause der Pumpe aktiv',
 PUMP_MINUTE_USED:'Diese oder eine spätere lokale Minute ist bereits verbucht',
 PUMP_DAILY_LIMIT:'Tageslimit reicht für diesen Pumpenimpuls nicht aus',PUMP_BUDGET_STORAGE:'Tageslimit: Speicher nicht verfügbar',PUMP_BUDGET_CLOCK:'Tageslimit: gültige UTC-Zeit erforderlich'};
const reasons={...pumpBlockReasons,MANUAL_OVERRIDE:'Lokaler Handbetrieb hat Vorrang',REST:'Ausgänge gesperrt',OTA:'Firmware-Update',STORAGE:'Speicher prüfen',OUTPUT_INIT:'Ausgang nicht bereit',MANUAL:'Manuelle Bedienung',RUNTIME_COMPLETE:'Laufzeit beendet',SCHEDULE:'Zeitplan aktiv',WAIT_TIME:'Warte auf gültige Uhrzeit',OFF:'Aus',FAULT:'Fehler',AUTO:'Vorhandene Regel aktiv'};
function showView(view){
 if(view!==currentView&&(pendingEquipment||equipmentSaving)&&wizard)return;
 if(view!==currentView&&wizard){if(equipmentDirty&&!confirm(uiText('discard')))return;cancelWizard(false);}
 // Re-selecting a tab must also bring the shared safety banners back into view.
 window.scrollTo(0,0);
 if(el('dashboardSettings').open)el('dashboardSettings').close();
 currentView=view;
 for(const name of ['overview','manage','sensors','history','settings']){
  el('view-'+name).hidden=name!==view;
  el('nav-'+name).setAttribute('aria-current',name===view?'page':'false');
 }
 updateOnboarding();
 if(['overview','history'].includes(view)&&connected)refreshHistory();
 if(state)renderEvents(state);
 if(view==='settings')renderSystemDiagnostics();
 if(view==='history')drawHistory();
}
const row=(parent,name,value)=>{const d=document.createElement('div');d.className='row';const a=document.createElement('span'),b=document.createElement('span');a.textContent=name;b.textContent=value;d.append(a,b);parent.append(d);return d;};
function button(parent,text,handler,energize=false){const b=document.createElement('button');b.textContent=text;b.onclick=handler;if(energize)b.dataset.energize='1';parent.append(b);return b;}
function operatingPanel(box){const details=document.createElement('details'),summary=document.createElement('summary');deviceLabel(summary,'operate');details.append(summary);box.append(details);return details;}
function numberField(parent,id,label,value,min,max,step=1){const l=document.createElement('label');l.textContent=label;const input=document.createElement('input');Object.assign(input,{id,type:'number',value,min,max,step});l.append(input);parent.append(l);return input;}
async function apiRequest(url,options={}){
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),5000);
 try{const response=await fetch(url,{...options,signal:controller.signal});const data=await response.json();return {response,data};}finally{clearTimeout(timer);}
}
function showOffline(){
 clearSpikeReview();
 disconnectedDevices();
const wasConnected=connected;connected=false;refreshProfileBindingStatus?.();
 clearBootEvidence();
 el('overviewAlert').replaceChildren();
 updateWidgetVisibility();
 if(wasConnected)interruptRedundancy();
 if(wasConnected){
  ++historySession;++trendAggregateRequest;
  trendAggregateBusy=false;
 }
 clearPeriodHistory('offline');
 trendAggregateAt=-Infinity;
 if(wasConnected&&el('climateScore').open){clearClimateScore('toolOffline');syncClimateScore();}
 if(wasConnected&&el('historyRecipe').open)clearHistoryRecipe('toolOffline');
 if(wasConnected&&['overview','history'].includes(currentView)){drawHistory();refreshHistorySummary();}
 const sensorNotice=el('sensorConnectionNotice');
 sensorNotice.textContent=sensorOfflineText();
 sensorNotice.hidden=false;historyFetchedAt=null;updateCardTrends();el('signalConnectionNotice').hidden=el('signals').childElementCount===0;renderOperationStatus('offline');invalidateWarnings();el('eventMeta').textContent=eventLanguages[eventLanguage].offline;chartStatusText('offline');gateControls();}
// A revision alone could be another browser's save. Match the submitted configuration
// against status fields, ignoring runtime-only fields and firmware defaults.
function confirmedEquipmentPause(d){
 return confirmedPause(d)&&d.pause_save_failed===false&&d.schedule_resume_pending===false&&d.schedule_run_enabled===false&&
  d.settings_ok===true&&d.equipment_settings_ok===true&&
  d.equipment.every(e=>e.applied_percent===0)&&d.outputs.every(o=>o.percent===0)&&
  d.fan_ports.every((_,i)=>d['fan'+(i+1)]?.current_pct===0);
}
// Project both the request and status onto saved fields. The controller adds
// defaults and a runtime since_token to timed plans, plus live telemetry.
function savedDevice(row){
 const {since_token,...plan}=row.plan||{};
 const automation={fallback_percent:0,demand_policy:'highest',rules:[],...row.automation};
 if(row.max_runtime_ms){
  automation.pulse_ms??=Math.min(1000,row.max_runtime_ms);
  automation.cooldown_s??=3600;
 }
 return {
  name:row.name,profile:row.profile,output:row.output,voltage:row.voltage,zone:row.zone,
  power_output:row.power_output,power_voltage:row.power_voltage,enabled:row.enabled,
  max_runtime_ms:row.max_runtime_ms??0,max_daily_runtime_ms:row.max_daily_runtime_ms??0,
  mode:row.mode??(plan.enabled?'scheduled':'manual'),fan_role:row.fan_role??'circulation',
  continue_on_clock_loss:row.continue_on_clock_loss??false,
  plan:{enabled:false,slots:[],catch_up_minutes:0,...plan},automation
 };
}
function sameConfiguration(a,b){
 if(a===b)return true;
 if(typeof a==='number'&&typeof b==='number'&&(!Number.isInteger(a)||!Number.isInteger(b)))return Math.fround(a)===Math.fround(b);
 return !!a&&!!b&&typeof a==='object'&&typeof b==='object'&&Array.isArray(a)===Array.isArray(b)&&
  Object.keys(a).length===Object.keys(b).length&&Object.keys(a).every(k=>Object.hasOwn(b,k)&&sameConfiguration(a[k],b[k]));
}
function equipmentReadback(d,pending){
 const {equipment,fan_ports}=pending.payload;
 const matches=(row,current)=>!!current&&sameConfiguration(savedDevice(row),savedDevice(current));
 return !coreChanged&&d.cube_id===pending.cube&&!!pending.boot&&d.boot_session_id===pending.boot&&
  isUint32(d.equipment_revision)&&d.equipment_revision===pending.expected+1&&
  (!pending.restore||d.virtual_sensors?.revision===pending.dependency)&&confirmedEquipmentPause(d)&&
  equipment.length===d.equipment.length&&equipment.every(row=>matches(row,d.equipment.find(e=>e.id===row.id)))&&
  fan_ports.length===d.fan_ports.length&&fan_ports.every((row,i)=>matches(row,d.fan_ports[i]));
}
function settleEquipment(d,pending){
 if(!pending||pending!==pendingEquipment)return;
 pendingEquipment=null;
 if(!equipmentReadback(d,pending)){
  const key=pending.boot!==d.boot_session_id?'edUnknown':'edUnconfirmed';
  if(pending.wizard)uiNote('wizardError',key);
  if(pending.restore)uiNote('backupPreview',key);
  uiNote('message',key);
  return;
 }
 if(pending.restore){
  backupDraft=null;equipmentBackupContext=null;el('backupFile').value='';
  el('backupDetails').hidden=true;el('backupItems').replaceChildren();
  uiNote('backupPreview','restoreDevicesDone');
 }
 const completed=wizard;
 if(pending.wizard)closeWizard();
 if(!pending.restore||!equipmentDirty)buildEquipmentEditor(d);
 if(pending.wizard){
  el('message').replaceChildren();
  const receipt=el('wizardReceipt');
  const device=portDevice(completed.id);
  const profile=completed.id.startsWith('FAN')?'fan_pwm':device?.profile;
  const task=Object.values(setupTasks).find(item=>item.profiles.includes(profile));
  const title=el('receiptTitle'),pause=document.createElement('span');
  title.replaceChildren();
  const label=document.createElement('strong');
  translatedNote(label,()=>completed.editing||!task?uiText('wConfirmed'):
   uiFormat('wComplete',{device:uiText(task.title)}));
  title.append(label,editorCaption(pause,'wStillPaused'));
  receipt.dataset.revision=String(d.equipment_revision);
  receipt.dataset.boot=d.boot_session_id;
  if(location.hash==='#onboarding')history.replaceState(null,'',location.pathname+location.search);
  receipt.hidden=false;
  updateOnboarding();
  el('receiptOverview').focus({preventScroll:true});
  window.scrollTo(0,0);
 }else uiNote('message','edConfirmed');
}
// The controller authorizes every request. This hint only gates the dashboard.
// A disabled fieldset preserves the independent safety checks on its children.
let dashboardRole='',canConfigure=true,canOperate=true;
function renderAccess(){
 const notice=el('accessNotice');
 const text=dashboardRole?uiText('access_'+dashboardRole):'';
 if(notice.textContent!==text)notice.textContent=text;
 notice.hidden=!dashboardRole;
}
function updateAccess(header){
 // A standard Core sends no role. Once paired, unexpected replies allow viewing only.
 if(header===null&&!dashboardRole)return;
 const role=['admin','operator'].includes(header)?header:'viewer';
 if(role===dashboardRole)return;
 dashboardRole=role;
 canConfigure=role==='admin';
 canOperate=role!=='viewer';
 el('deviceControls').disabled=!canOperate;
 for(const group of document.querySelectorAll('fieldset[data-admin]'))group.disabled=!canConfigure;
 document.querySelector('a[href="/wifi"]').hidden=!canConfigure;
 renderAccess();
}
function commandFailure(code,detail){
 const categories={
  ACCESS_REQUIRED:'cmdSignIn',ACCESS_ROLE:'cmdRole',
  BOOT_SESSION_INVALID:'cmdSession',BOOT_SESSION_REQUIRED:'cmdSession',CONTROL_CHANGED:'cmdSession',
  EQUIPMENT_REVISION:'cmdSession',RESTORE_CONTEXT:'cmdSession',CONTROL_INTERLOCK:'cmdInterlock',
  PAUSE_REQUIRED:'cmdInterlock',SETTINGS_STORAGE:'cmdStorage',RESTORE_SPACE:'cmdStorage',
  TIMEZONE_STORAGE:'cmdStorage',CLOCK_UNAVAILABLE:'cmdClock',TIMEZONE_INVALID:'cmdClock',
  SIGNAL_UNAVAILABLE:'cmdSignal',COMMAND_DEADLINE:'cmdDuplicate',COMMAND_DUPLICATE:'cmdDuplicate',
  COMMAND_EXPIRED:'cmdDuplicate',COMMAND_ID:'cmdDuplicate',COMMAND_RESERVATION:'cmdDuplicate'
 };
 const key=Object.hasOwn(categories,code)?categories[code]:'cmdRejected';
 const suffix=typeof code==='string'&&/^[A-Z][A-Z0-9_]{0,47}$/.test(code)?' ('+code+')':'';
 translatedNote('message',()=>uiText(key)+suffix);
 if(typeof detail==='string'&&detail.trim()){
  const details=document.createElement('details'),summary=document.createElement('summary');
  editorCaption(summary,'cmdDetails');
  details.append(summary,document.createTextNode(detail.slice(0,256)));
  el('message').append(details);
 }
}
const operatorCommands=['set_rest_mode','stop_all','set_device','run_device','stop_device','set_fan_manual','apply_actions'];
async function send(payload){lastCommandUncertain=false;
 if(!canOperate||(!canConfigure&&!operatorCommands.includes(payload.cmd))){
  commandFailure('ACCESS_ROLE');return false;
 }
 const diagnostics=['set_ota_hostname','repair_fan_policy','test_output'].includes(payload.cmd);
 if(coreChanged){el('coreChange').scrollIntoView({block:'start'});return false;}
 if(!controlCore||!connected){uiNote('message','cmdNoCore');return false;}
 if(busy){uiNote('message','cmdBusy');return false;}
 busy=true;gateControls();let acknowledged=false;
 try{const {response:r,data:result}=await apiRequest('/api/v1/control',{method:'POST',headers:{'Content-Type':'application/json','X-GROVA-Local-Request':'1','X-GROVA-Core':controlCore},body:JSON.stringify(payload)});acknowledged=typeof result.ok==='boolean';if(!acknowledged)throw Error('Ungültige Antwort');if(result.error==='CORE_CHANGED'){blockChangedCore();return false;}if(!r.ok||!result.ok)throw Object.assign(Error('Rejected'),{code:result.error,detail:result.message});
  if(pendingEquipment?.request===payload)pendingEquipment.acknowledged=true;
  if(payload.cmd==='set_ota_hostname')showBootMessage('prefixSaved');
  else if(payload.cmd==='repair_fan_policy')showBootMessage('fanRestored');
  else if(payload.cmd==='test_output')showBootMessage('testAccepted');
  else uiNote('message',['configure_equipment','restore_equipment'].includes(payload.cmd)?'cmdWait':payload.cmd==='stop_all'?'cmdStop':
   payload.cmd==='set_rest_mode'?(payload.enabled?'cmdPause':'cmdResume'):'cmdSaved');
  await refresh();return true;
 }catch(e){if(!acknowledged){
  ++uncertainCommandEpoch;
  lastCommandUncertain=true;showOffline();
  if(diagnostics)showBootMessage('commandUncertain');else uiNote('message','cmdUncertain');
 }else{
  if(payload.cmd==='set_ota_hostname'&&e.code==='OTA_HOSTNAME')showBootMessage('prefixRejected');
  else if(payload.cmd==='repair_fan_policy'&&e.code==='FAN_POLICY_REPAIR')showBootMessage('fanRejected');
  else if(payload.cmd==='repair_fan_policy'&&e.code==='SETTINGS_STORAGE')showBootMessage('fanStorage');
  else commandFailure(e.code,e.detail);
  if(payload.cmd==='stop_all'||payload.cmd==='set_ota_hostname'||(payload.cmd==='set_rest_mode'&&payload.enabled===true))await refresh();
 }return false;}finally{busy=false;gateControls();}}

const operationLabels={
 nextTitle:['Nächste Aktion','Next action'],nextLabel:['Nächste geplante Aktion','Next scheduled action'],
 noSchedule:['Keine geplante Aktion in den nächsten 24 Stunden.','No scheduled action in the next 24 hours.'],
 invalidNext:['Nächste Aktion nicht prüfbar.','Cannot verify the next action.'],
 scheduleWait:['Wiederanlauf ausstehend','Restart pending'],schedulesPaused:['Zeitpläne pausiert.','Schedules paused.'],
 clockWait:['Warte auf gültige Uhrzeit.','Waiting for a valid clock.'],
 today:['Heute','Today'],tomorrow:['Morgen','Tomorrow'],afterTomorrow:['Übermorgen','Day after tomorrow'],
 pulse:['Impuls','Pulse'],on:['Ein','On'],off:['Aus','Off'],
 safety:['Ausgangssicherheit','Output safety'],connecting:['Verbindung wird hergestellt …','Connecting …'],
 loading:['Verbinden …','Connecting …'],pending:['Ausgangszustand wird geladen','Loading output state'],
 checking:['Boardstatus wird geprüft …','Checking controller status …'],
 unreachable:['Board nicht erreichbar','Controller unavailable'],unknown:['Ausgangszustand unbekannt','Output state unknown'],
 last:['Angezeigte Werte sind zuletzt empfangen. Verbindung prüfen.','Showing the last readings. Check the connection.'],
 direct:['Direkt verbunden','Direct connection'],wifi:['WLAN verbunden','Wi-Fi connected'],
 disconnected:['WLAN nicht verbunden','Wi-Fi disconnected'],unhealthy:['Online · Board prüfen','Online · Check controller'],
 retry:['Pause erneut speichern','Save pause again'],resume:['Betrieb fortsetzen','Resume operation'],pause:['Alles pausieren','Pause all'],
 paused:['Ausgänge pausiert','Outputs paused'],restarting:['Ausgänge pausiert · Wiederanlauf ausstehend','Outputs paused · Restart pending'],
 notReady:['Ausgangstreiber nicht bereit','Output drivers unavailable'],settings:['Einstellungen prüfen','Check settings'],
 manualOnly:['Manuell freigegeben · Zeitpläne pausiert','Manual control enabled · Schedules paused'],
 automatic:['Automatik freigegeben','Automation enabled'],manual:['Manuelle Bedienung freigegeben','Manual control enabled'],
 failed:['Die Pause konnte nicht vollständig gespeichert werden.','Pause could not be fully saved.'],
 title:['Betrieb fortsetzen?','Resume operation?'],cancel:['Abbrechen','Cancel'],confirm:['Betrieb freigeben','Enable operation'],
 locked:['Gesperrt','Locked'],release:['Ausgänge freigeben','Enable outputs'],
 autoInfo:['Diese Geräte können je nach Zeitplan oder Messwert anlaufen.','These devices may start in response to a schedule or sensor reading.'],
 manualInfo:['Die Ausgänge werden für die manuelle Bedienung freigegeben.','Outputs will be available for manual control.'],
 resave:['Schließe den Dialog und speichere die Pause erneut.','Close the dialog and save the pause again.'],
 review:['Schließe den Dialog und prüfe den Betriebszustand erneut.','Close the dialog and check the operating state again.'],
 reboot:['Der Core wurde neu gestartet. Schließe den Dialog und prüfe die Freigabe erneut.','The Core restarted. Close the dialog and review the release again.'],
 changed:['Die Belegung wurde geändert. Schließe den Dialog und prüfe die Freigabe erneut.','Assignments changed. Close the dialog and review the release again.'],
 blocked:['Core gewechselt. Prüfe die Adresse und lade die Seite neu.','The Core changed. Check the address and reload the page.'],
 mismatch:['Anderer Core unter dieser Adresse','Different Core at this address'],
 idHelp:['Die Gerätekennung hat sich geändert. Steuerbefehle sind in diesem Fenster gesperrt. Prüfe die Adresse und die Kennung am Gerät. Beim Neuladen gehen offene Entwürfe verloren.',
  'The controller ID changed. Commands are blocked in this window. Check the address and ID on the device. Reloading will discard unsaved drafts.'],
 reload:['Seite neu laden','Reload page'],previous:['Bisher','Previous'],reply:['Antwort','Response'],different:['abweichende Kennung','different ID']
};
function operationText(key){
 return operationLabels[Object.hasOwn(operationLabels,key)?key:'unknown'][eventLanguage==='en'?1:0];
}
let operationPhase='loading',resumeNote='',changedCoreId='';
function setResumeNote(key){
 resumeNote=key;
 el('resumeDescription').textContent=operationText(key);
}
function translateOperation(){
 const t=operationText;
 const preview=el('nextAction').parentElement;
 preview.lang=eventLanguage;
 preview.setAttribute('aria-label',t('nextLabel'));
 preview.querySelector('h3').textContent=t('nextTitle');
 for(const node of [document.querySelector('header'),el('resumeDialog'),el('coreChange')])node.lang=eventLanguage;
 el('operationState').setAttribute('aria-label',t('safety'));
 el('resumeTitle').textContent=t('title');
 el('resumeDialog').querySelector('[value="cancel"]').textContent=t('cancel');
 el('confirmResume').textContent=t('confirm');
 if(resumeNote)setResumeNote(resumeNote);
 el('coreChange').querySelector('h2').textContent=t('mismatch');
 el('coreChange').querySelector('p').textContent=t('idHelp');
 el('coreChange').querySelector('button').textContent=t('reload');
 if(coreChanged)showChangedCoreIds();
 renderOperationStatus(operationPhase);
}
function showChangedCoreIds(){
 const t=operationText;
 el('changedCoreIds').textContent=t('previous')+' · '+controlCore+' · '+t('reply')+' · '+(changedCoreId||t('different'));
}
function renderOperationStatus(phase){
 operationPhase=phase;
 const d=state,t=operationText;
 renderNextAction(phase==='online'?d:null);
 if(phase!=='online'||!d){
  el('connection').textContent=t(phase==='offline'?'unreachable':phase==='checking'?'checking':'connecting');
  el('boardHealth').textContent=phase==='offline'?'Offline':t('loading');
  el('lockState').textContent=t(phase==='loading'?'pending':'unknown');
  el('lockHelp').textContent=phase==='offline'?t('last'):'';
  el('rest').textContent=t(phase==='loading'?'release':'locked');
  delete el('operationState').dataset.paused;
  return;
 }
 el('connection').textContent=d.wifi_direct?t('direct')+' · '+d.ip:d.wifi_connected?t('wifi')+' · '+d.ip:t('disconnected');
 el('boardHealth').textContent=d.healthy?'Online':t('unhealthy');
 el('rest').textContent=t(d.pause_save_failed===true?'retry':confirmedPause(d)?'resume':'pause');
 const automatic=[...d.equipment.filter(e=>e.enabled!==false),...(d.fan_ports||[]).filter(f=>f.enabled)].some(e=>e.mode==='automatic'||e.plan?.enabled);
 el('lockState').textContent=t(d.rest_mode.enabled?(d.schedule_resume_pending?'restarting':'paused'):
  !d.outputs_ready?'notReady':!d.settings_ok||!d.equipment_settings_ok?'settings':
  d.schedule_run_enabled===false?'manualOnly':automatic?'automatic':'manual');
 el('operationState').dataset.paused=String(d.rest_mode.enabled);
 el('lockHelp').textContent=coreChanged?t('blocked'):d.pause_save_failed===true?t('failed'):'';
}
function confirmedPause(d){
 return d?.rest_mode?.enabled===true&&d.pause_save_failed!==true&&
  d.schedule_resume_pending!==true&&d.schedule_run_enabled!==true;
}
function toggleRest(){
 if(!state||el('rest').disabled)return;
 if(!confirmedPause(state)){send({cmd:'set_rest_mode',enabled:true});return;}
 const dialog=el('resumeDialog');
 dialog.dataset.revision=String(state.equipment_revision);
 dialog.dataset.bootSession=state.boot_session_id||'';
 updateResumeDialog();
 el('confirmResume').disabled=false;
 dialog.showModal();
}
// A sensor-only installation is a browser preference for one Core, never a controller command.
const setupFreshMs=9000; // Three status polling intervals.
let monitorCore='',setupReceivedAt=-Infinity,setupExpiry;
function isMonitor(){
 if(!state)return false;
 if(monitorCore===state.cube_id)return true;
 try{return localStorage.getItem('grova.monitor.'+state.cube_id)==='1';}catch{return false;}
}
function useAsMonitor(){
 if(!freshSetupStatus()||!unusedCore(state))return;
 monitorCore=state.cube_id;
 try{localStorage.setItem('grova.monitor.'+monitorCore,'1');}catch{}
 closeOnboarding();
}
// A Core identity change locks setup until reload, even with fresh readings.
function freshReadingStatus(){
 return connected&&state&&performance.now()-setupReceivedAt<setupFreshMs;
}
function freshSetupStatus(){
 return !coreChanged&&freshReadingStatus();
}
function unusedCore(d){
 return d.healthy===true&&d.settings_ok===true&&d.equipment_settings_ok===true&&d.outputs_ready===true&&
  d.rest_mode?.enabled===true&&d.pause_save_failed===false&&d.schedule_resume_pending===false&&d.schedule_run_enabled===false&&
  d.output_roles_assigned===false&&d.equipment_revision===0&&Array.isArray(d.equipment)&&!d.equipment.length&&
  d.fan_ports?.length===2&&d.fan_ports.every(f=>f.enabled===false)&&
  d.outputs?.length===5&&d.outputs.every(o=>o.assigned===false&&o.ready===true)&&
  Array.isArray(d.devices)&&Array.isArray(d.signals)&&!!d.boot_session_id&&
  !d.signals.some(r=>r.quality==='STALE')&&d.devices.every(s=>s.source&&s.signals?.some(r=>
   r.valid===true&&r.quality!=='STALE'&&Number.isFinite(r.value)));
}
function setupStatus(received){
 setupReceivedAt=received?performance.now():-Infinity;
 clearTimeout(setupExpiry);
 if(received)setupExpiry=setTimeout(updateOnboarding,setupFreshMs+50);
 else updateOnboarding();
}
for(const type of ['online','offline'])window.addEventListener(type,()=>setupStatus(false));
function openOnboarding(){
 if(!freshSetupStatus()||!confirmedPause(state))return;
 showView('overview');
 if(currentView!=='overview')return;
 history.replaceState(null,'',location.pathname+location.search+'#onboarding');
 updateOnboarding();
 el('onboardingTitle').focus();
}
function closeOnboarding(){
 if(location.hash==='#onboarding')history.replaceState(null,'',location.pathname+location.search);
 showView('overview');
 el('appContent').focus({preventScroll:true});
}
function openOnboardingSetting(field){
 showView('settings');
 if(currentView==='settings')el(field).focus();
}
function updateOnboarding(){
 updateClimateHelp();
 const panel=el('onboarding'),fresh=freshSetupStatus();
 if(state&&!freshReadingStatus()){
  disconnectedDevices();
  el('signalConnectionNotice').hidden=el('signals').childElementCount===0;
  el('sensorConnectionNotice').textContent=sensorOfflineText();
  el('sensorConnectionNotice').hidden=false;
 }
 const receipt=el('wizardReceipt');
 if(!fresh||!confirmedEquipmentPause(state)||receipt.dataset.boot!==state.boot_session_id||wizard||bulkOpen||currentView!=='manage'||
    receipt.dataset.revision!==String(state.equipment_revision))receipt.hidden=true;
 const unused=fresh&&unusedCore(state),monitor=unused&&isMonitor();
 if(location.hash==='#onboarding'&&connected&&state?.rest_mode?.enabled===false){
  history.replaceState(null,'',location.pathname+location.search);
 }
 panel.hidden=!canConfigure||location.hash!=='#onboarding'||!fresh||!confirmedPause(state)||!!wizard;
 const intro=el('setupIntro');
 intro.hidden=!unused||monitor||!panel.hidden||!!wizard;
 el('rest').hidden=!!(!panel.hidden||!receipt.hidden||wizard&&confirmedPause(state)||unused&&currentView!=='settings');
 el('manageActions').querySelector('[data-add-device]').hidden=!panel.hidden||!receipt.hidden;
 el('systemSetup').hidden=!panel.hidden;
 el('emptyEquipment').hidden=!fresh||!state.equipment_settings_ok||!state.equipment_revision||!!state.equipment.length||
  !!state.fan_ports?.some(f=>f.enabled);
 el('deviceState').hidden=!!(unused&&el('pumpBudgetRepairPanel').hidden&&el('fanPolicyRepair').hidden);
 el('systemSetup').disabled=!fresh||!confirmedPause(state)||busy||equipmentSaving||!!pendingEquipment;
 el('setupNote').hidden=!fresh||confirmedPause(state);
 el('onboardingMonitor').hidden=!unused;
 if(!intro.hidden){
  const sensors=state.devices;
  const more=el('setupSensors');
  more.hidden=!sensors.length;
  el('setupNoSensors').hidden=!!sensors.length;
  if(sensors.length){
   more.querySelector('strong').textContent=sensors.length+' '+uiText(sensors.length===1?'sensorFound':'sensorsFound')+' ›';
   const names=new Set(sensors.flatMap(s=>s.signals.map(r=>uiSignal(r.id))));
   more.querySelector('span').textContent=[...names].join(' · ');
  }
 }
 if(panel.hidden)return;
 const hasEquipment=state.equipment.length>0||state.fan_ports?.some(f=>f.enabled);
 const chooseClock=state.time_synced===false&&!el('manualClock').disabled;
 el('onboardingStep').textContent=uiText(hasEquipment?'assigned':'begin');
 el('onboardingProfile').hidden=!hasEquipment;
 el('onboardingProfile').disabled=busy||equipmentSaving||!!pendingEquipment;
 el('onboardingReview').hidden=!hasEquipment;
 el('onboardingReview').disabled=el('rest').disabled||!confirmedPause(state);
 el('onboardingTime').hidden=!chooseClock;
}
async function saveOtaHostname(){
 if(el('saveOtaPrefix').disabled)return;
 await send({cmd:'set_ota_hostname',prefix:el('otaPrefix').value,boot_session_id:state.boot_session_id});
}
async function saveScheduleZone(){
 if(el('saveZone').disabled)return;
 const timezone=el('scheduleZone').value,boot_session_id=state.boot_session_id;
 if(timezone&&confirm(uiText('confirmZone').replace('{zone}',timezone))){
  await send({cmd:'set_schedule_timezone',timezone,boot_session_id});
 }
}
async function useBrowserTime(){
 if(el('manualClock').disabled)return;
 const boot_session_id=state.boot_session_id;
 const writeRtc=!el('manualRtcWrite').disabled&&el('manualRtcWrite').checked;
 // A slow confirmation gets a new preview. Never write an unseen timestamp.
 for(let attempt=0;attempt<2;attempt++){
  const epoch_s=Math.floor(Date.now()/1000);
  const date=new Date(epoch_s*1000).toLocaleString(eventLanguages[uiLanguage].locale,{timeZone:state.schedule_timezone||'Europe/Berlin'});
  if(!confirm(uiText(writeRtc?'confirmRtc':'confirmTime').replace('{date}',date)))return;
  if(el('manualClock').disabled||state.boot_session_id!==boot_session_id||
     writeRtc&&el('manualRtcWrite').disabled)break;
  const age=Math.floor(Date.now()/1000)-epoch_s;
  if(age<0||age>5)continue;
  const request={cmd:'set_manual_time',epoch_s,boot_session_id};
  if(writeRtc)request.write_rtc=true;
  if(await send(request))uiNote('message',writeRtc?'setRtc':'setTime');
  return;
 }
 uiNote('message','timeExpired');
}
function updateResumeDialog(){
 const devices=[...state.equipment,...(state.fan_ports||[]).filter(f=>f.enabled)]
  .filter(e=>e.enabled!==false&&(e.plan?.enabled||e.mode==='automatic')).map(e=>{
   const profile=e.profile?setupProfile(e.profile):{connection:'pwm'};
   const info=e.mode==='automatic'?uiText('edAutomatic')+' · '+automationInfo(e):
    uiText('wSchedule')+(profile&&(e.plan.interval||e.plan.slots?.length)?' · '+planText(e,profile):'');
   return e.name+' · '+info;
  });
 const list=el('resumeDevices'),signature=JSON.stringify(devices);
 if(list.dataset.signature!==signature){
  list.dataset.signature=signature;list.replaceChildren();
  for(const text of devices){const item=document.createElement('li');item.textContent=text;list.append(item);}
 }
 setResumeNote(devices.length?'autoInfo':'manualInfo');
}
function resumeOperation(){
 const dialog=el('resumeDialog');
 if(!dialog.open||el('confirmResume').disabled||el('rest').disabled||!state?.rest_mode.enabled)return;
 const payload={cmd:'set_rest_mode',enabled:false,expected_revision:Number(dialog.dataset.revision)};
 if(dialog.dataset.bootSession)payload.boot_session_id=dialog.dataset.bootSession;
 dialog.close();
 send(payload);
}
function mqttTlsChanged(changePort){
 const secure=el('mqttTls').checked,port=el('mqttPort');
 el('mqttCaField').hidden=!secure;
 if(changePort&&port.value===(secure?'1883':'8883'))port.value=secure?'8883':'1883';
}
function liveMqttBindings(forBackup=true){
 const mqtt=state?.mqtt;
 if(!connected||coreChanged||!mqtt)return null;
 if(forBackup&&(mqtt.inputs_ok!==true||!state.boot_session_id||!state.cube_id))return null;
 // Local status omits the list when the input bank is empty.
 const rows=Object.hasOwn(mqtt,'inputs')?mqtt.inputs:[];
 if(!Array.isArray(rows))return null;
 try{
  const bindings=rows.map(({id,signal})=>({id,signal}));
  canonicalMqttBindings(bindings);
  return bindings;
 }catch{return null;}
}
let mqttRestoreDraft=null,mqttBackupRead=0;
function canonicalMqttBindings(rows){
 const signals=Array.from(el('mqttInputSignal').options,option=>option.value);
 if(!Array.isArray(rows)||rows.length>4||rows.some(row=>!row||Object.keys(row).length!==2||
  typeof row.id!=='string'||!/^[a-z0-9]{1,18}$/.test(row.id)||!signals.includes(row.signal))||
  new Set(rows.map(row=>row.id)).size!==rows.length)throw Error();
 return rows.map(({id,signal})=>({id,signal})).sort((a,b)=>a.id<b.id?-1:a.id>b.id?1:0);
}
function gateMqttRestore(){
 const live=liveMqttBindings();
 el('downloadMqttInputs').disabled=!live||busy;
 const draft=mqttRestoreDraft;
 let matches=false;
 if(draft&&live&&draft.boot===state.boot_session_id&&draft.backup.cube_id===state.cube_id){
  matches=JSON.stringify(canonicalMqttBindings(live))===JSON.stringify(draft.expected);
 }
 if(draft&&!matches){
  mqttRestoreDraft=null;
  uiNote('mqttInputRestoreReview','bindingChanged');
 }
 el('restoreMqttInputs').disabled=!mqttRestoreDraft||busy||!confirmedPause(state);
}
function downloadMqttInputs(){
 const live=liveMqttBindings();
 if(!live||busy)return;
 downloadJson({format:'grova-mqtt-inputs',version:1,cube_id:state.cube_id,inputs:canonicalMqttBindings(live)},
  'grova-mqtt-inputs.json',2048);
}
function mqttInputNotes(inputs){
 if(!inputs.length)return [];
 const uses=sensorUses(state);
 return inputs.map(input=>{
  const key=seriesKey({source:'mqtt/'+input.id,signal:input.signal}),parts=[];
  for(const [label,map] of uses){
   const names=map.get(key);
   if(names)parts.push(uiText(label)+' · '+[...names].join(', '));
  }
  if(uses.some(([label,map])=>label==='virtualInput'&&map.has(key)))parts.push(uiText('bindingTiming'));
  return parts.join(' · ');
 });
}
async function previewMqttInputs(file){
 const generation=++mqttBackupRead,review=el('mqttInputRestoreReview');
 mqttRestoreDraft=null;review.textContent='';gateMqttRestore();
 if(!file)return;
 try{
  const live=liveMqttBindings();
  if(!live)return uiNote(review,'bindingMissing');
  const cube=state.cube_id,boot=state.boot_session_id,expected=canonicalMqttBindings(live);
  if(file.size>2048)return uiNote(review,'bindingSize');
  const backup=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer()));
  if(generation!==mqttBackupRead)return;
  if(!connected||cube!==state?.cube_id||boot!==state?.boot_session_id)return uiNote(review,'bindingChanged');
  if(!backup||Object.keys(backup).length!==4||backup.format!=='grova-mqtt-inputs'||backup.version!==1||
   backup.cube_id!==cube)return uiNote(review,'bindingFormat');
  backup.inputs=canonicalMqttBindings(backup.inputs);
  const describe=rows=>rows.map(row=>row.id+' ('+uiSignal(row.signal)+')').join(', ')||uiText('bindingNone');
  if(JSON.stringify(backup.inputs)===JSON.stringify(expected))uiNote(review,'bindingSame');
  else{
   mqttRestoreDraft={backup,expected,boot};
   const removed=expected.filter(old=>!backup.inputs.some(next=>old.id===next.id&&old.signal===next.signal));
   translatedNote(review,()=>{
    const changes=uiFormat('bindingReview',{current:describe(expected),next:describe(backup.inputs)});
    const notes=mqttInputNotes(removed).map((note,i)=>note?removed[i].id+' · '+note:'').filter(Boolean);
    return notes.length?changes+' '+uiText('bindingAffected')+' · '+notes.join(' / '):changes;
   });
  }
 }catch{if(generation===mqttBackupRead)uiNote(review,'bindingInvalid');}
 gateMqttRestore();
}
async function restoreMqttInputs(){
 gateMqttRestore();
 if(el('restoreMqttInputs').disabled)return;
 const {backup,expected,boot}=mqttRestoreDraft;
 mqttRestoreDraft=null;el('restoreMqttInputs').disabled=true;
 el('mqttInputRestoreReview').textContent='';
 await send({cmd:'restore_mqtt_inputs',boot_session_id:boot,expected_inputs:expected,backup});
}
function renderMqttInputs(){
 const list=el('mqttInputList'),inputs=liveMqttBindings(false)?(state.mqtt.inputs||[]):null;
 const notes=inputs?mqttInputNotes(inputs):[];
 const signature=JSON.stringify([uiLanguage,inputs?.map(({id,signal,unit,value})=>[id,signal,unit,value]),notes]);
 if(list.dataset.signature===signature)return;
 list.dataset.signature=signature;
 if(mqttRestoreDraft)el('mqttInputRestoreReview').querySelector('[data-ui-note]')?.translateNote();
 list.replaceChildren();
 if(!inputs){
  const item=document.createElement('li');
  item.textContent=uiText('bindingMissing');list.append(item);return;
 }
 for(const [index,input] of inputs.entries()){
  const item=document.createElement('li'),name=document.createElement('span');
  name.textContent=input.id+' · '+uiSignal(input.signal)+' · '+
   (Number.isFinite(input.value)?uiMeasure(input.value,input.unit):uiText('bindingUnavailable'));
  item.append(name);
  if(notes[index]){
   const hint=document.createElement('p');
   hint.className='sub';
   hint.textContent=notes[index];
   item.append(hint);
  }
  button(item,uiText('vRemove'),()=>{
   const expected=liveMqttBindings(false);
   if(!expected)return uiNote('message','bindingMissing');
   send({cmd:'set_mqtt_inputs',expected_inputs:expected,inputs:expected.filter(row=>row.id!==input.id)});
  });
  list.append(item);
 }
}
function saveMqttInput(){
 const id=el('mqttInputId').value,signal=el('mqttInputSignal').value,expected=liveMqttBindings(false);
 if(!expected)return uiNote('message','bindingMissing');
 if(expected.length>=4||expected.some(row=>row.id===id)){
  return uiNote('message','bindingLimit');
 }
 send({cmd:'set_mqtt_inputs',expected_inputs:expected,inputs:[...expected,{id,signal}]});
}
async function saveMqtt(){
 const tls=el('mqttTls').checked,ca=el('mqttCa').value.trim();
 if(tls&&((!ca&&!state?.mqtt?.tls)||(ca&&!/^-----BEGIN CERTIFICATE-----\s+[A-Za-z0-9+/=\s]+-----END CERTIFICATE-----$/.test(ca)))){
  uiNote('message','brokerInvalidCa');
  return;
 }
 const result=send({cmd:'set_mqtt_config',host:el('mqttHost').value,port:Number(el('mqttPort').value),user:el('mqttUser').value,
  password:el('mqttPassword').value,tls,...(tls&&ca?{tls_ca:ca}:{})});
 el('mqttPassword').value='';
 if(await result)el('mqttCa').value='';
}
// Shared caption IDs and display spellings are checked against panel_labels.h.
const panelCaptions={
 "Back": ["Back","Zurueck"],
 "Climate": ["Climate","Klima"],
 "Operation": ["Operation","Betrieb"],
 "Devices": ["Devices","Geraete"],
 "Settings": ["Settings","Optionen"],
 "Service": ["Service","Service"],
 "Language": ["Language","Sprache"],
 "IdleMode": ["Idle Mode","Ruhemodus"],
 "Brightness": ["Brightness","Helligkeit"],
 "Network": ["Network","Netzwerk"],
 "IdlePages": ["Idle Pages","Ruheseiten"],
 "Menu": ["Menu","Menue"],
 "Resume": ["Resume","Fortsetzen"],
 "PauseAll": ["Pause all","Alle Pause"],
 "Cancel": ["Cancel","Abbruch"],
 "Confirm": ["Confirm","Bestaetige"],
 "Warning": ["Warning","Warnung"]
};
function panelWord(key,lang){
 const pair=Object.hasOwn(panelCaptions,key)?panelCaptions[key]:null;
 return pair?.[lang==='de'?1:0]||pair?.[0]||(lang==='en'?'Unknown':'Unbekannt');
}
function renderPanelGuide(save=false){
 const lang=el('panelGuideLocale').value==='en'?'en':'de',english=lang==='en';
 if(save){try{localStorage.setItem('grova.panelGuideLocale',lang);}catch{}}
 if(save)syncUiLanguage();
 if(!el('panelGuide').open)return;
 const current=connected&&state?.oled_present?state.oled_language:null;
 const known=current==='de'||current==='en',body=el('panelGuideBody');
 const signature=lang+'-'+(known?current:'unknown');
 if(body.dataset.signature===signature)return;
 body.lang=lang;body.dataset.signature=signature;
 el('panelLocale').textContent=known?(english?'Display language · ':'Displaysprache · ')+(current==='de'?'Deutsch':'English'):
  (english?'Display language unavailable.':'Displaysprache unbekannt.');
 const path=locale=>['Menu','Settings','Language'].map(id=>panelWord(id,locale)).join(' → ');
 const route=known?path(current):path('en')+' / '+path('de');
 el('panelSteps').textContent=english?'On the Core, turn to select and press to open '+route+
  '. Press to save the language. Hold to return home. This guide only changes in this browser.':
  'Am Core durch Drehen auswählen und durch Drücken öffnen. '+route+
  '. Sprache mit einem Druck speichern. Gedrückt halten für die Startseite. Die Anleitung gilt nur für diesen Browser.';
 el('panelWordsTitle').textContent=english?'Display labels in English and German':'Menübegriffe auf Deutsch und Englisch';
 const other=english?'de':'en',words=el('panelWords');words.replaceChildren();
 for(const id of Object.keys(panelCaptions)){
  const row=document.createElement('li'),translation=document.createElement('span');
  translation.lang=other;translation.textContent=panelWord(id,other);
  row.append(panelWord(id,lang)+' · ',translation);words.append(row);
 }
}
function updateDisplayOffset(reset){
 const profile=el('displayController').selectedOptions[0],offset=el('displayOffset');
 offset.max=profile.dataset.max;
 if(reset)offset.value=profile.dataset.offset;
}
function saveDisplay(){
 send({cmd:'set_display_config',controller:el('displayController').value,rotation:Number(el('displayRotation').value),offset:Number(el('displayOffset').value)});
}
function renderOutputReadings(d){
 for(const output of d?.outputs||[]){
  const live=el('live_'+output.id);
  if(!live)continue;
  const voltage=output.voltage_setpoint;
  const value=output.kind==='switch'?systemText(output.percent>0?'on':'off'):
   Number.isFinite(voltage)?systemText('setpoint').replace('{v}',voltage.toLocaleString(
    eventLanguages[bootLanguage].locale,{minimumFractionDigits:2,maximumFractionDigits:2})):systemText('noValue');
  live.textContent=connected?systemText(output.assigned?'assigned':'free')+' · '+value:systemText('unknown');
 }
}
function buildControls(d){
 for(const o of d.outputs){
  const box=document.createElement('div'),title=document.createElement('label'),live=document.createElement('p');
  title.textContent=o.id;
  live.id='live_'+o.id;
  live.className='sub';
  box.append(title,live);
  function control(key,payload,energize){
   const b=button(box,systemText(key),()=>send({cmd:'test_output',output:o.id,...payload()}),energize);
   b.dataset.output=o.id;
   b.dataset.caption=key;
  }
  if(o.kind==='switch'){
   for(const on of [true,false])control(on?'on':'off',()=>({state:on}),on);
  }else{
   const input=numberField(box,'value_'+o.id,'',0,0,10,.1);
   const label=document.createElement('span');
   label.dataset.caption='voltage';
   label.textContent=systemText('voltage');
   input.before(label);
   control('applyVoltage',()=>({percent:Number(input.value)*10}),true);
  }
  el('outputs').append(box);
 }

 el('displayController').value=(d.display.controller||'SSD1317').toLowerCase();updateDisplayOffset(false);
 el('displayRotation').value=d.display.rotation;el('displayOffset').value=d.display.offset;
 el('mqttHost').value=d.mqtt.host||'';el('mqttPort').value=d.mqtt.port||1883;el('mqttUser').value=d.mqtt.user||'';
 el('mqttTls').checked=d.mqtt.tls===true;mqttTlsChanged(false);
}
function renderNextAction(d){
 const t=operationText,out=el('nextAction');
 if(!d){
  out.textContent=operationPhase==='offline'?t('unreachable')+'.':t(operationPhase==='checking'?'checking':'connecting');
  return;
 }
 out.textContent=d.schedule_resume_pending?t('scheduleWait'):
  d.rest_mode.enabled||d.schedule_run_enabled===false?t('schedulesPaused'):
  !d.time_synced?t('clockWait'):nextActionText(d);
}
function nextActionText(d){
 const t=operationText;
 if(!Object.hasOwn(d,'next_action'))return t('noSchedule');
 const next=d.next_action;
 if(typeof next?.name!=='string'||!next.name.trim()||typeof next.tomorrow!=='boolean'||
    !Number.isInteger(next.minute)||next.minute<0||next.minute>=1440||
    typeof next.pulse!=='boolean'||typeof next.variable!=='boolean'||
    !Number.isInteger(next.percent)||next.percent<0||next.percent>100||
    (next.pulse&&(next.variable||next.percent!==100))||
    (!next.variable&&next.percent!==0&&next.percent!==100))return t('invalidNext');
 const days=Object.hasOwn(next,'days_ahead')?next.days_ahead:Number(next.tomorrow);
 if(![0,1,2].includes(days)||next.tomorrow!==(days===1))return t('invalidNext');
 const demand=next.pulse?t('pulse'):next.percent===0?t('off'):next.variable?next.percent+' %':t('on');
 return t(['today','tomorrow','afterTomorrow'][days])+' '+timeText(next.minute)+' · '+next.name+' · '+demand;
}
function overrideText(seconds){return deviceText('override',Math.ceil(seconds/60));}
const seenOverviewSignals=new Set(),hiddenOverviewSignals=new Set(),wideOverviewSignals=new Set();
const rememberedPhysicalSensors=new Map();
let dashboardCardOrder=[];
const dashboardCardSources=new Map(),visibleSourceCards=new Set();
function dashboardCardsStorageKey(cubeId){return 'grova.dashboard.hidden-signals.v1:'+cubeId;}
function loadDashboardCards(cubeId){
 let saved;
 try{
  if(cubeId)saved=JSON.parse(localStorage.getItem(dashboardCardsStorageKey(cubeId))||'[]');
 }catch(e){/* Show the default layout when browser storage is unavailable. */}
 applyDashboardCards(saved);
 layoutNote('');
 el('dashboardLayoutFile').value='';
 clearDashboardBackup();
}
function applyDashboardCards(saved){
 visibleSourceCards.clear();
 hiddenOverviewSignals.clear();wideOverviewSignals.clear();
 dashboardCardOrder=[];dashboardCardSources.clear();
  const hidden=Array.isArray(saved)?saved:saved?.hidden;
  if(Array.isArray(hidden))for(const id of hidden.slice(0,64)){
   if(typeof id==='string'&&id.length<=100)hiddenOverviewSignals.add(id);
  }
  if(Array.isArray(saved?.wide))for(const id of saved.wide.slice(0,512)){
   if(typeof id==='string'&&id.length<=100)wideOverviewSignals.add(id);
  }
  const sourceCards=saved?.sourceCards??saved?.virtual;
  if(Array.isArray(sourceCards))for(const id of sourceCards.slice(0,512)){
   if(typeof id==='string'&&id.length<=100)visibleSourceCards.add(id);
  }
  if(Array.isArray(saved?.sources))for(const entry of saved.sources.slice(0,64)){
   if(Array.isArray(entry)&&entry.length===2&&entry.every(value=>typeof value==='string'&&value.length<=80)){
    dashboardCardSources.set(...entry);
   }
  }
  if(Array.isArray(saved?.order)){
   dashboardCardOrder=[...new Set(saved.order.slice(0,512).filter(id=>typeof id==='string'&&id.length<=100))];
  }
}
function dashboardCardLayout(){
 return {hidden:[...hiddenOverviewSignals],order:[...dashboardCardOrder],wide:[...wideOverviewSignals],
  sources:[...dashboardCardSources],sourceCards:[...visibleSourceCards]};
}
function validDashboardLayout(layout){
 const id=(value,max)=>typeof value==='string'&&value.length>0&&value.length<=max&&
  !/[^a-zA-Z0-9_.@/|\-]/.test(value);
 const keys=['hidden','order','wide','sourceCards','sources'];
 if(!layout||Object.keys(layout).length!==keys.length||!keys.every(key=>Array.isArray(layout[key])))return false;
 for(const [key,limit] of [['hidden',64],['order',512],['wide',512],['sourceCards',512]]){
  if(layout[key].length>limit||!layout[key].every(value=>id(value,100)))return false;
 }
 return layout.sources.length<=64&&layout.sources.every(entry=>
  Array.isArray(entry)&&entry.length===2&&entry.every(value=>id(value,80)));
}
const dashboardBackupLimit=12288;
let dashboardBackup=null,dashboardBackupGeneration=0;
function clearDashboardBackup(){
 dashboardBackupGeneration++;
 dashboardBackup=null;
 el('dashboardBackupStatus').textContent='';
 el('applyDashboardBackup').disabled=true;
 el('checkDashboardBackup').disabled=true;
}
function exportDashboardLayout(){
 const layout=dashboardCardLayout(),status=el('dashboardBackupStatus');
 const backup={format:'grova-dashboard-layout',version:1,layout};
 if(!validDashboardLayout(layout)||new TextEncoder().encode(JSON.stringify(backup)).byteLength>dashboardBackupLimit){
  uiNote(status,'layoutBackupLarge');
  return;
 }
 downloadJson(backup,'grova-dashboard-layout.json',dashboardBackupLimit,0);
 uiNote(status,'layoutBackupDone');
}
async function previewDashboardLayout(file){
 clearDashboardBackup();
 if(!file||!state?.cube_id)return;
 const generation=dashboardBackupGeneration,status=el('dashboardBackupStatus');
 try{
  if(file.size>dashboardBackupLimit)return uiNote(status,'layoutBackupFileSize');
  const bytes=await file.arrayBuffer();
  if(generation!==dashboardBackupGeneration)return;
  const saved=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes));
  if(saved?.format!=='grova-dashboard-layout'||saved.version!==1||
     Object.keys(saved).length!==3||!validDashboardLayout(saved.layout)){
   return uiNote(status,'layoutBackupBad');
  }
  dashboardBackup=saved.layout;
  uiNote(status,'layoutBackupInfo',{cards:saved.layout.sourceCards.length,
   hidden:saved.layout.hidden.length,sources:saved.layout.sources.length});
  el('applyDashboardBackup').disabled=false;
  gateDashboardLayout();
 }catch{
  if(generation===dashboardBackupGeneration)uiNote(status,'layoutBackupBad');
 }
}
async function checkDashboardBackup(){
 if(!connected||busy||dashboardLayoutBusy||!dashboardBackup)return;
 const backup=dashboardBackup,generation=dashboardBackupGeneration;
 const {cube_id,boot_session_id}=state,label=el('dashboardBackupStatus');
 const current=()=>connected&&state?.cube_id===cube_id&&state.boot_session_id===boot_session_id&&
  generation===dashboardBackupGeneration&&backup===dashboardBackup;
 dashboardLayoutBusy=true;gateDashboardLayout();
 try{
  const snapshot=await apiRequest('/api/v1/dashboard/layout',{cache:'no-store'});
  if(!current())return;
  const revision=snapshot.data.revision;
  if(!snapshot.response.ok||!isUint32(revision))throw Error();
  const {response,data}=await apiRequest('/api/v1/configuration/restore/preview',{method:'POST',
   headers:{'Content-Type':'application/json'},body:JSON.stringify({expected_revision:revision,
    backup:{format:'grova-dashboard-layout',version:1,layout:backup}})});
  if(!current())return;
  if(!response.ok||data.valid!==true||data.scope!=='dashboard_layout'||data.expected_revision!==revision||
    data.boot_session_id!==boot_session_id)throw Error();
  if(restoreSpaceProblem(data,label,backup))return;
  uiNote(label,'layoutBackupChecked',{revision});
 }catch{if(current())uiNote(label,'restoreFailed');}
 finally{dashboardLayoutBusy=false;gateDashboardLayout();}
}
function restoreDashboardLayout(){
 if(!dashboardBackup||!state?.cube_id)return;
 applyDashboardCards(dashboardBackup);
 const saved=saveDashboardCards();
 renderSensors(state);
 renderNamedClimate(state.virtual_sensors);
 clearDashboardBackup();
 el('dashboardLayoutFile').value='';
 uiNote('dashboardBackupStatus',saved?'layoutBackupApplied':'layoutBackupUnsaved');
}
function saveDashboardCards(){
 if(!state?.cube_id)return false;
 try{
  localStorage.setItem(dashboardCardsStorageKey(state.cube_id),JSON.stringify(dashboardCardLayout()));
  return true;
 }catch(e){layoutNote('noStorage');return false;}
}
let dashboardLayoutBusy=false;
function selectResetScope(){
 const scope=el('resetScope').value;
 for(const panel of el('resetPanel').querySelectorAll('[data-reset]'))panel.hidden=panel.dataset.reset!==scope;
 layoutNote('',el('resetLayoutStatus'));
}
function gateDashboardLayout(){
 const disabled=!connected||busy||dashboardLayoutBusy;
 el('checkDashboardBackup').disabled=disabled||!dashboardBackup;
 for(const id of ['loadSharedDashboard','saveSharedDashboard'])el(id).disabled=disabled;
 for(const id of ['resetSharedDashboard','resetSystemDashboard'])el(id).disabled=disabled||!state?.boot_session_id||coreChanged;
 el('resetFields').disabled=coreChanged||dashboardLayoutBusy||busy;
}
async function syncDashboardLayout(action,status=el('dashboardLayoutStatus')){
 if(!connected||!state||busy||dashboardLayoutBusy)return;
 if(action==='reset'&&(!state.boot_session_id||!confirm(uiText('confirmLayout'))))return;
 const note=key=>layoutNote(key,status);
 const {cube_id,boot_session_id}=state;
 const layout=action==='save'?dashboardCardLayout():undefined;
 dashboardLayoutBusy=true;
 gateDashboardLayout();
 note(action==='load'?'loading':'updating');
 try{
  const {response,data}=await apiRequest('/api/v1/dashboard/layout',{cache:'no-store'});
  if(!connected||state?.cube_id!==cube_id||state.boot_session_id!==boot_session_id){
   throw Error(uiText('changed'));
  }
  if(!response.ok||data.version!==1||!isUint32(data.revision))throw Error(uiText('unavailable'));
  if(action!=='load'){
   const cmd=action==='reset'?'reset_dashboard_layout':'set_dashboard_layout';
   const ok=await send({cmd,layout,expected_layout_revision:data.revision,boot_session_id,confirm:action==='reset'?true:undefined});
   if(ok)note(action==='reset'?'layoutReset':'layoutSaved');
   else{note('');status.textContent=el('message').textContent;}
  }else if(data.layout===null){
   note('emptyLayout');
  }else{
   if(!validDashboardLayout(data.layout)){
    throw Error(uiText('invalidLayout'));
   }
   applyDashboardCards(data.layout);
   saveDashboardCards();
   renderSensors(state);
   renderNamedClimate(state.virtual_sensors);
   note('loaded');
  }
 }catch(error){note('');status.textContent=error.message;}
 finally{dashboardLayoutBusy=false;gateDashboardLayout();}
}
function dashboardCardToggle(parent,key,title){
 const shown=visibleSourceCards.has(key);
 const toggle=button(parent,shown?uiText('removeCard'):uiText('addCard'),()=>{
  if(shown)visibleSourceCards.delete(key);
  else visibleSourceCards.add(key);
  saveDashboardCards();
  renderSensors(state);
  renderNamedClimate(state.virtual_sensors);
 });
 toggle.className='dashboard-card-toggle';
 toggle.dataset.cardKey=key;
 toggle.setAttribute('aria-label',toggle.textContent+': '+title);
 return toggle;
}
function resetDashboardCards(){
 visibleSourceCards.clear();
 hiddenOverviewSignals.clear();
 wideOverviewSignals.clear();
 dashboardCardOrder=[];dashboardCardSources.clear();
 saveDashboardCards();
 renderSensors(state);
 renderNamedClimate(state.virtual_sensors);
 el('dashboardCardSearch').focus();
}
function filterDashboardChoices(){
 const terms=el('dashboardCardSearch').value.trim().toLocaleLowerCase(eventLanguages[uiLanguage].locale).split(/\s+/).filter(Boolean);
 let found=false;
 for(const item of el('dashboardCardChoices').children){
  item.hidden=!terms.every(term=>item.dataset.searchLabel.includes(term));
  if(!item.hidden)found=true;
 }
 el('dashboardCardSearchEmpty').hidden=found||!terms.length;
}
// Only panels registered by the embedded page can become layout controls.
const overviewWidgets=[...document.querySelectorAll('#view-overview [data-layout-widget]')].map(panel=>({
 id:panel.dataset.layoutWidget,label:panel.querySelector('h3').textContent,panel,
 content:panel.querySelector('[data-widget-content]')
}));
overviewWidgets.splice(1,0,{id:'widget.trends',label:'Mini-Verläufe'});
function validEquipmentZone(row,fan=false){
 return row?.mode==='automatic'&&(!fan||row.enabled===true)&&typeof row.zone==='string'&&
  /^[a-z][a-z0-9-]{0,47}$/.test(row.zone);
}
function renderStoredZones(){
 const list=el('overviewZones');
 for(const item of list.querySelectorAll('[data-stored-zone]'))item.remove();
 if(!connected||state?.equipment_settings_ok!==true)return;
 const zones=new Map();
 function add(row,fan){
  if(!validEquipmentZone(row,fan))return;
  if(!zones.has(row.zone))zones.set(row.zone,[]);
  const report=row.automation_status,demand=report?.demand_percent;
  const status=state.rest_mode?.enabled?uiText('paused'):report?.execution_block!=='NONE'?uiText('blocked'):
   Number.isFinite(demand)&&demand>=0&&demand<=100?uiText('demand')+uiMeasure(demand,'%'):uiText('unknownDemand');
  zones.get(row.zone).push(row.name+' ('+status+')');
 }
 for(const row of state.equipment||[])add(row,false);
 for(const row of state.fan_ports||[])add(row,true);
 for(const [zone,members] of zones){
  const item=document.createElement('li');
  item.dataset.storedZone=zone;
  item.textContent=uiText('stored')+zone+' · '+members.join(', ');
  list.append(item);
 }
}
function updateWidgetVisibility(){
 renderStoredZones();
 for(const {id,panel,content} of overviewWidgets){
  if(panel)panel.hidden=hiddenOverviewSignals.has(id)||!!(content&&!content.hasChildNodes());
 }
 const details=el('overviewDetails');
 details.hidden=!details.querySelector('[data-layout-widget]:not([hidden])');
}
function clearProfileWidgets(){
 el('overviewProfile').replaceChildren();
 el('overviewZones').replaceChildren();
 updateWidgetVisibility();
}
function renderFreeMemory(target,d,lang='de'){
 for(const [field,label] of [['free_heap','freeHeap'],['free_psram','freePsram']]){
  if(isUint32(d[field]))row(target,systemText(label,lang),
   (d[field]/1024).toLocaleString(eventLanguages[lang].locale,{maximumFractionDigits:2})+' KiB');
 }
}
function uiSignal(id){
 const names=eventLanguages[uiLanguage].signals;
 return Object.hasOwn(names,id)?names[id]:id||uiText('reading');
}
function uiUnit(unit){
 return unit==='C'?'°C':unit==='pp'?eventLanguages[uiLanguage].percentagePoints:unit;
}
function uiMeasure(value,unit=''){
 return Number(value).toLocaleString(eventLanguages[uiLanguage].locale,{maximumFractionDigits:2})+
  (unit?' '+uiUnit(unit):'');
}
function layoutNote(key,status=el('dashboardLayoutStatus')){
 status.dataset.layoutNote=key;
 status.textContent=key?uiText(key):'';
}
function renderOverviewMemory(d){
 const resources=el('overviewResources');
 resources.replaceChildren();
 renderFreeMemory(resources,d,uiLanguage);
 if(!resources.childElementCount)resources.textContent=uiText('noMemory');
}
function uiFragment(key){
 const span=document.createElement('span');
 span.dataset.ui=key;
 span.textContent=uiText(key);
 return span;
}
function renderOverviewLanguage(){
 for(const node of document.querySelectorAll('[data-ui]')){
  node.lang=uiLanguage;
  node.textContent=uiText(node.dataset.ui);
 }
 for(const id of ['dashboardSettings','signals','virtualClimate','overviewResources','overviewProfile','overviewZones','moreSignals'])
  el(id).lang=uiLanguage;
 for(const widget of overviewWidgets)
  widget.label=widget.panel?widget.panel.querySelector('h3').textContent:uiText('mini');
 el('dashboardWidgetChoices').replaceChildren();
 el('moreSignals').textContent=uiText(el('signals').classList.contains('expanded')?'less':'more');
 const note=el('dashboardLayoutStatus');
 if(note.dataset.layoutNote)layoutNote(note.dataset.layoutNote);
 if(state){
  renderOverviewMemory(state);
  renderReadingCards(state);
  renderVirtualClimate(state.virtual_climate);
 }
}
function renderOverviewWidgets(){
 const choices=el('dashboardWidgetChoices');
 if(!choices.childElementCount){
  for(const widget of overviewWidgets){
   const label=document.createElement('label'),input=document.createElement('input');
   input.type='checkbox';input.value=widget.id;
   input.onchange=()=>{
    if(input.checked)hiddenOverviewSignals.delete(input.value);
    else if(hiddenOverviewSignals.size<64)hiddenOverviewSignals.add(input.value);
    else{input.checked=true;layoutNote('limit');return;}
    saveDashboardCards();
    renderSensors(state);
   };
   label.append(input,' '+widget.label);
   choices.append(label);
  }
 }
 updateWidgetVisibility();
 for(const [i,widget] of overviewWidgets.entries()){
  choices.children[i].firstElementChild.checked=!hiddenOverviewSignals.has(widget.id);
 }
}
function renderDashboardChoices(signals,devices){
 const choices=el('dashboardCardChoices');
 const available=signals.filter(signal=>signal.exact||seenOverviewSignals.has(signal.id)||
  hiddenOverviewSignals.has(signal.id)||dashboardCardSources.has(signal.id));
 const ids=available.map(signal=>signal.id);
 const labels=available.map(signal=>signal.label||uiSignal(signal.id));
 const visible=id=>id.includes('|')?visibleSourceCards.has(id):!hiddenOverviewSignals.has(id);
 renderOverviewWidgets();
 el('editLayout').hidden=!ids.length&&!overviewWidgets.length;
 el('resetDashboardCards').disabled=!(hiddenOverviewSignals.size||wideOverviewSignals.size||dashboardCardOrder.length||dashboardCardSources.size||visibleSourceCards.size);
 const sourceOptions=ids.map(id=>{
  const options=devices.filter(device=>device.source&&device.signals?.some(signal=>signal.id===id))
   .map(device=>[device.source,device.type+' · '+(device.channel<0?uiText('bus'):uiText('channel')+device.channel)+
    ' · 0x'+device.address.toString(16).toUpperCase()]);
  const pinned=dashboardCardSources.get(id);
  if(pinned&&!options.some(([source])=>source===pinned))options.push([pinned,pinned+uiText('undetected')]);
  return options;
 });
 const signature=JSON.stringify([uiLanguage,ids,labels,sourceOptions]);
 if(choices.dataset.signature===signature){
  for(const input of choices.querySelectorAll('input')){
   input.checked=input.dataset.width?wideOverviewSignals.has(input.value):visible(input.value);
  }
  for(const select of choices.querySelectorAll('select'))select.value=dashboardCardSources.get(select.dataset.signal)||'';
  return;
 }
 choices.dataset.signature=signature;
 choices.replaceChildren();
 for(const [index,id] of ids.entries()){
  const item=document.createElement('div');item.className='actions';
  item.dataset.searchLabel=labels[index].toLocaleLowerCase(eventLanguages[uiLanguage].locale);
  const label=document.createElement('label'),input=document.createElement('input');
  input.type='checkbox';input.value=id;input.checked=visible(id);
  input.onchange=()=>{
   if(available[index].exact){
    if(input.checked)visibleSourceCards.add(id);
    else visibleSourceCards.delete(id);
   }else if(input.checked)hiddenOverviewSignals.delete(id);
   else hiddenOverviewSignals.add(id);
   saveDashboardCards();
   renderSensors(state);
   if(available[index].exact)renderNamedClimate(state.virtual_sensors);
  };
  label.append(input,' '+labels[index]);
  item.append(label);
  for(const [offset,text] of [[-1,uiText('moveUp')],[1,uiText('moveDown')]]){
   const move=button(item,text,()=>{
    const next=index+offset;
    dashboardCardOrder=[...ids];
    [dashboardCardOrder[index],dashboardCardOrder[next]]=[dashboardCardOrder[next],dashboardCardOrder[index]];
    saveDashboardCards();
    renderSensors(state);
    choices.querySelectorAll('input:not([data-width])')[next]?.focus({preventScroll:true});
   });
   move.disabled=index+offset<0||index+offset>=ids.length;
   move.setAttribute('aria-label',text+': '+labels[index]);
  }
  const widthLabel=document.createElement('label'),widthInput=document.createElement('input');
  widthInput.type='checkbox';widthInput.value=id;widthInput.dataset.width='wide';
  widthInput.checked=wideOverviewSignals.has(id);
  widthInput.onchange=()=>{
   if(widthInput.checked)wideOverviewSignals.add(id);
   else wideOverviewSignals.delete(id);
   saveDashboardCards();
   renderSensors(state);
  };
  widthInput.setAttribute('aria-label',uiText('wide')+': '+labels[index]);
  widthLabel.append(widthInput,' '+uiText('wide'));
  item.append(widthLabel);
  if(sourceOptions[index].length){
   const sourceLabel=document.createElement('label'),select=document.createElement('select');
   sourceLabel.textContent=uiText('source');
   select.dataset.signal=id;
   select.setAttribute('aria-label',uiText('source')+': '+(uiSignal(id)));
   select.add(new Option(uiText('automatic'),''));
   for(const [source,text] of sourceOptions[index])select.add(new Option(text,source));
   select.value=dashboardCardSources.get(id)||'';
   select.onchange=()=>{
    if(select.value)dashboardCardSources.set(id,select.value);
    else dashboardCardSources.delete(id);
    saveDashboardCards();
    renderSensors(state);
   };
   sourceLabel.append(select);
   item.append(sourceLabel);
  }
  choices.append(item);
 }
 filterDashboardChoices();
}
function physicalCardLabel(quantity,source){
 const match=/^([A-Za-z0-9]+)@(root0|ch[0-7])[/]0x([0-9A-F]{2})$/.exec(source);
 const connection=match?(match[2]==='root0'?uiText('bus'):uiText('channel')+match[2][2]):'';
 const location=match?match[1]+' · '+connection+' · 0x'+match[3]:source;
 return (uiSignal(quantity))+' · '+location;
}
function toggleMoreSignals(){
 const expanded=el('signals').classList.toggle('expanded');
 el('moreSignals').setAttribute('aria-expanded',String(expanded));
 el('moreSignals').textContent=expanded?uiText('less'):uiText('more');
}
let redundancyRequest=0;
let confirmedRedundancy=null,previousRedundancy=null;
function clearRedundancyResult(){
 ++redundancyRequest;confirmedRedundancy=null;previousRedundancy=null;
 el('redundancyResult').textContent='';el('rememberRedundancy').disabled=true;
 el('redundancyChanges').replaceChildren();
}
function redundancyKey(board){return 'grova.redundancy.preview.v1:'+board;}
let savedRedundancy=null,serialCheck=0;
async function redundancySerials(board,boot,sources){
 const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
 if(!response.ok||data?.version!==1||data.cube_id!==board||data.boot_session_id!==boot||!Array.isArray(data.items))
  throw Error('Seriennummern nicht verfügbar.');
 return sources.map(source=>{
  const rows=data.items.filter(d=>d?.source===source);
  const serial=rows.length===1?rows[0].serial_hex:null;
  return typeof serial==='string'&&/^(?:[0-9a-f]{8}|[0-9a-f]{12})$/i.test(serial)?serial.toUpperCase():null;
 });
}
async function checkSavedSerials(){
 const request=++serialCheck,saved=savedRedundancy,label=el('redundancyIdentity');
 label.textContent='';
 if(!el('sensorRedundancy').open||!saved?.serials?.some(Boolean))return;
 const board=state?.cube_id,boot=state?.boot_session_id;
 const current=()=>request===serialCheck&&connected&&state?.cube_id===board&&state?.boot_session_id===boot;
 if(!connected)return;
 try{
  const now=await redundancySerials(board,boot,saved.sources);
  if(!current())return;
  translatedNote(label,()=>saved.sources.map((source,i)=>{
   if(!saved.serials[i]||now[i]===saved.serials[i])return '';
   return source+' · '+(!now[i]?uiText('redNoSerial'):uiFormat('redChanged',{saved:saved.serials[i],now:now[i]}));
  }).filter(Boolean).join(' '));
 }catch{if(current())uiNote(label,'redUnavailableSerial');}
}
function loadRedundancy(board){
 const controls=['redundancySignal','redundancyPrimary','redundancyFallback','redundancyQuorum','redundancySpread'];
 savedRedundancy=null;++serialCheck;el('redundancyIdentity').textContent='';
 let values=['climate.temperature_c','','',1,''],saved=false;
 try{
  const p=JSON.parse(localStorage.getItem(redundancyKey(board)));
  if(p&&Array.from(el(controls[0]).options).some(o=>o.value===p.signal)&&
     Array.isArray(p.sources)&&p.sources.length===2&&p.sources[0]!==p.sources[1]&&
     p.sources.every(s=>typeof s==='string'&&s.length>0&&s.length<40)&&
     [1,2].includes(p.quorum)&&Number.isFinite(p.max_spread)&&p.max_spread>=0){
   values=[p.signal,...p.sources,p.quorum,p.max_spread];saved=true;
   if(Array.isArray(p.serials)&&p.serials.length===2&&p.serials.every(v=>v===null||
      (typeof v==='string'&&/^(?:[0-9A-F]{8}|[0-9A-F]{12})$/.test(v))))savedRedundancy=p;
  }
 }catch(e){}
 controls.forEach((id,i)=>el(id).value=values[i]);
 el('forgetRedundancy').disabled=!saved;
 if(saved)uiNote('redundancyStorage','redLoaded');else el('redundancyStorage').textContent='';
 clearRedundancyResult();
}
async function rememberRedundancy(){
 if(!connected||!confirmedRedundancy||confirmedRedundancy.board!==state?.cube_id)return;
 const confirmed=confirmedRedundancy,boot=state.boot_session_id;
 let serials;
 try{serials=await redundancySerials(confirmed.board,boot,confirmed.policy.sources);}
 catch(e){
  if(confirmed===confirmedRedundancy)uiNote('redundancyStorage','redNoSave');
  return;
 }
 if(!connected||confirmed!==confirmedRedundancy||boot!==state.boot_session_id)return;
 const saved={...confirmed.policy,serials:serials.map((serial,i)=>serial||
  savedRedundancy?.serials[savedRedundancy.sources.indexOf(confirmed.policy.sources[i])]||null)};
 try{
  localStorage.setItem(redundancyKey(state.cube_id),JSON.stringify(saved));
  savedRedundancy=saved;checkSavedSerials();
  el('forgetRedundancy').disabled=false;uiNote('redundancyStorage','redStored');
 }catch{uiNote('redundancyStorage','redStorage');}
}
function forgetRedundancy(){
 if(!state?.cube_id)return;
 try{
  localStorage.removeItem(redundancyKey(state.cube_id));
  savedRedundancy=null;checkSavedSerials();
  el('forgetRedundancy').disabled=true;uiNote('redundancyStorage','redDeleted');
 }catch{uiNote('redundancyStorage','redStorage');}
}
function noteRedundancy(decision){
 const list=el('redundancyChanges');
 const prior=previousRedundancy;previousRedundancy=decision;
 if(JSON.stringify(prior)===JSON.stringify(decision)&&list.childElementCount)return;
 const row=document.createElement('li'),date=new Date();
 translatedNote(row,()=>date.toLocaleTimeString(eventLanguages[uiLanguage].locale)+' · '+
  (decision===null?uiText('redUnavailable'):(prior===null?uiText('redInitial'):redundancyDecision(prior)+' → ')+
   redundancyDecision(decision)));
 list.prepend(row);if(list.childElementCount>12)list.lastElementChild.remove();
}
function interruptRedundancy(){
 ++serialCheck;el('redundancyIdentity').textContent='';
 ++redundancyRequest;confirmedRedundancy=null;el('rememberRedundancy').disabled=true;
 if(el('redundancyChanges').childElementCount){
  noteRedundancy(null);uiNote('redundancyResult','redBroken');
 }
}
function refreshRedundancySources(){
 const signal=el('redundancySignal').value,list=el('redundancySources');
 list.replaceChildren();
 for(const device of state?.devices||[]){
  if(device.source&&device.signals?.some(s=>s.id===signal))list.append(new Option(device.source));
 }
}
function validateRedundancy(data,policy){
 const rows=data.observations;
 if(data.quorum!==policy.quorum||!Array.isArray(rows)||rows.length!==policy.sources.length||
    !rows.every((row,i)=>row?.source===policy.sources[i]&&['OK','MISSING','STALE','INVALID'].includes(row.quality)))
  throw Error('redOrder');
 const fresh=rows.filter(row=>row.quality==='OK'&&row.timing!=='unknown_sample_time');
 if(fresh.length!==data.valid_sources||fresh.some(row=>!isUint32(row.age_ms)||row.age_ms>=10000||
    row.timing!==undefined||!Number.isFinite(row.value)))throw Error('redAge');
 const ages=fresh.map(row=>row.age_ms),values=fresh.map(row=>row.value);
 const skew=fresh.length?Math.max(...ages)-Math.min(...ages):undefined;
 if(data.sample_skew_ms!==skew||data.max_sample_skew_ms!==2000)throw Error('redSkewError');
 // ArduinoJson exports the measurements and their difference at different precision.
 if(values.length){
  const spread=Math.max(...values)-Math.min(...values);
  const tolerance=values.length>1?1.1e-6*Math.max(...values.map(Math.abs)):0;
  if(!Number.isFinite(data.spread)||data.spread<0||Math.abs(data.spread-spread)>tolerance)throw Error('redMismatch');
 }else if(Object.hasOwn(data,'spread'))throw Error('redMismatch');
 const selected=fresh[0],reason=fresh.length<policy.quorum?'below_quorum':
  skew>data.max_sample_skew_ms?'sample_skew':data.spread>policy.max_spread?'disagreement':
  selected===rows[0]?'primary':'fallback';
 const accepted=reason==='primary'||reason==='fallback';
 if(data.state!==reason||(accepted?
    data.selected_source!==selected.source||data.value!==selected.value:
    Object.hasOwn(data,'selected_source')||Object.hasOwn(data,'value')))throw Error('redMismatch');
}
function redundancyDecision(decision){
 const [key,source]=decision;
 return uiText(key)+(source?' · '+source:'');
}
function redundancySummary(data,policy,key){
 const m=n=>n.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:7});
 return redundancyDecision([key,data.selected_source])+(data.selected_source?uiText('redSelected')+m(data.value):'')+
  uiFormat('redCount',{n:data.valid_sources,total:policy.sources.length})+
  (Number.isFinite(data.spread)?uiText('redDifference')+m(data.spread):'')+
  (data.valid_sources>1?uiFormat('redTiming',{distance:m(data.sample_skew_ms)+' ms',limit:m(data.max_sample_skew_ms)+' ms'}):'');
}
async function previewRedundancy(){
 const result=el('redundancyResult'),request=++redundancyRequest,board=state?.cube_id,boot=state?.boot_session_id;
 const sources=[el('redundancyPrimary').value.trim(),el('redundancyFallback').value.trim()];
 const policy={signal:el('redundancySignal').value,sources,quorum:Number(el('redundancyQuorum').value),
  max_spread:Number(el('redundancySpread').value)};
 confirmedRedundancy=null;el('rememberRedundancy').disabled=true;
 if(!connected||!boot||!board){uiNote(result,'redOffline');noteRedundancy(null);return;}
 if(!sources.every(Boolean)||sources[0]===sources[1]){uiNote(result,'redDistinct');return;}
 const current=()=>request===redundancyRequest&&connected&&board===state?.cube_id&&boot===state.boot_session_id;
 try{
  const {response,data}=await apiRequest('/api/v1/sensors/redundancy/preview',{method:'POST',
   headers:{'Content-Type':'application/json'},body:JSON.stringify(policy)});
  if(!current())return;
  const labels={primary:'redPrimary',fallback:'redFallback',below_quorum:'redBelow',
   disagreement:'redDisagree',sample_skew:'redSkew'};
  if(!response.ok||data?.cube_id!==board||data.boot_session_id!==boot||data.signal!==policy.signal||!Object.hasOwn(labels,data.state))
   throw Error('redInvalid');
  validateRedundancy(data,policy);
  const key=labels[data.state];
  translatedNote(result,()=>redundancySummary(data,policy,key));
  confirmedRedundancy={board,policy};el('rememberRedundancy').disabled=false;
  noteRedundancy([key,data.selected_source]);
 }catch(error){
  if(current()){
   uiNote(result,['redOrder','redAge','redSkewError','redMismatch'].includes(error.message)?error.message:'redInvalid');
   noteRedundancy(null);
  }
 }
}
let referenceRequest=0,referenceSnapshot=null,referenceCandidate=null;
function selectedReferenceKey(){
 const selection=el('sensorReferenceChannel').value;
 if(!selection||!referenceSnapshot||referenceSnapshot.cube_id!==state?.cube_id)return '';
 return 'grova.sensor-reference.v1:'+JSON.stringify([referenceSnapshot.cube_id,...JSON.parse(selection)]);
}
function referenceRange(unit){return unit==='ppm'?[0,65535]:unit==='°C'?[-40,85]:[0,100];}
function validReferencePair(pair,unit){
 const [low,high]=referenceRange(unit);
 return !!unit&&pair?.version===1&&[pair.raw,pair.reference].every(v=>Number.isFinite(v)&&v>=low&&v<=high)&&
  isUint32(pair.sampled_at_ms)&&typeof pair.boot==='string'&&/^[0-9a-f]{16}$/i.test(pair.boot);
}
function recordedReference(){
 const key=selectedReferenceKey();
 if(!key)return null;
 try{
  const saved=JSON.parse(localStorage.getItem(key));
  const unit=referenceUnit(JSON.parse(el('sensorReferenceChannel').value)[2]);
  if(!validReferencePair(saved,unit))return null;
  const {version,raw,reference,sampled_at_ms,boot}=saved;
  return {version,raw,reference,sampled_at_ms,boot};
 }catch(e){return null;}
}
function gateSensorReferences(){
 const saved=!!recordedReference(),key=selectedReferenceKey();
 el('compareSensorReference').disabled=!connected||!key;
 el('rememberSensorReference').disabled=!connected||!key||referenceCandidate?.key!==key;
 el('readCorrectedSensor').disabled=!connected||!saved;
 el('forgetSensorReference').disabled=!saved;
 el('exportSensorReference').disabled=!saved;
 el('importSensorReference').disabled=!connected||!key;
 const offsets=referenceSnapshot?.display_offsets;
 el('displayOffsets').hidden=!offsets;
 el('reloadOffsets').disabled=!connected||busy;
 const enabled=canChangeOffset();
 el('saveSensorOffset').disabled=!enabled||!offsets.settings_ok||!savedOffset();
 el('resetSensorOffsets').hidden=offsets?.settings_ok!==false;
 el('resetSensorOffsets').disabled=!enabled;
 for(const button of el('offsetList').querySelectorAll('button'))button.disabled=!enabled;
 for(const button of el('sensorReplacements').querySelectorAll('button'))button.disabled=!canConfirmSensor();
}
function canConfirmSensor(){
 return connected&&!busy&&!coreChanged&&confirmedPause(state)&&!!state?.boot_session_id&&
  referenceSnapshot?.cube_id===state.cube_id&&referenceSnapshot.boot_session_id===state.boot_session_id;
}
function renderSensorReplacements(){
 const list=el('sensorReplacements'),snapshot=referenceSnapshot;
 list.replaceChildren();
 for(const item of snapshot?.items||[]){
  const {source,serial_hex,previous_serial_hex,replacements_since_boot}=item;
  if(item.binding_error===undefined&&previous_serial_hex===undefined)continue;
  const line=document.createElement('p');
  list.append(line);
  if(item.binding_error!==undefined||!validReferenceSerial(previous_serial_hex)||!validReferenceSerial(serial_hex)||
     previous_serial_hex.length!==serial_hex.length||previous_serial_hex===serial_hex||
     !isUint32(replacements_since_boot)||replacements_since_boot===4294967295){
   line.textContent=source+' · '+uiText('bindingError');
   continue;
  }
  const identity=source+' · '+previous_serial_hex+' → '+serial_hex;
  line.textContent=identity+' · '+uiText('bindingHeld')+' ';
  const button=document.createElement('button');
  button.type='button';
  button.textContent=uiText('bindingApprove');
  button.disabled=!canConfirmSensor();
  button.onclick=async()=>{
   if(referenceSnapshot!==snapshot||!canConfirmSensor()||!confirm(identity+'\n'+uiText('bindingQuestion')))return;
   await send({cmd:'confirm_sensor_replacement',boot_session_id:snapshot.boot_session_id,confirm:true,
    source,serial_hex,previous_serial_hex,replacements_since_boot});
   if(connected&&el('sensorReference').open)await loadSensorReferences();
  };
  line.append(button);
 }
}
function canChangeOffset(){
 return connected&&!busy&&!coreChanged&&confirmedPause(state)&&state?.boot_session_id&&
  referenceSnapshot?.cube_id===state.cube_id&&referenceSnapshot.boot_session_id===state.boot_session_id&&
  isUint32(referenceSnapshot.display_offsets?.revision);
}
function savedOffset(){
 const pair=recordedReference();
 if(!pair)return null;
 const [source,serial_hex,signal]=JSON.parse(el('sensorReferenceChannel').value);
 const offset_milli=Math.round((pair.reference-pair.raw)*1000);
 if(!offset_milli||!['climate.temperature_c','climate.humidity_pct'].includes(signal))return null;
 return {source,serial_hex,signal,offset_milli};
}
function validReferenceSerial(value){
 return typeof value==='string'&&/^(?:[0-9a-f]{8}|[0-9a-f]{12})$/i.test(value);
}
function referenceError(target,error,fallback='refMissing'){
 const key=error?.message;
 uiNote(target,['refMissing','refNoOffsets','refChanged','refExpired','refFileSize','refFileFields',
  'refOther','redOffline','refRawLimits'].includes(key)?key:fallback);
}
function referenceMeasure(value,unit,difference=false){
 const locale=eventLanguages[uiLanguage];
 const label=difference&&unit==='%'?locale.percentagePoints:unit;
 return value.toLocaleString(locale.locale,{maximumFractionDigits:6})+' '+label;
}
function offsetText(row){
 return row.source+' · '+row.serial_hex+' · '+referenceMeasure(row.offset_milli/1000,referenceUnit(row.signal),true);
}
function renderSensorOffsets(){
 const offsets=referenceSnapshot?.display_offsets,list=el('offsetList'),status=el('offsetStatus');
 list.replaceChildren();status.textContent='';
 if(!offsets)return;
 if(!offsets.settings_ok){status.textContent=uiText('refUnconfirmed');return;}
 status.textContent=uiFormat('refSavedCount',{n:offsets.items.length});
 for(const row of offsets.items){
  const item=document.createElement('li'),remove=document.createElement('button');
  const device=referenceSnapshot.items.find(d=>d.source===row.source&&d.serial_hex===row.serial_hex);
  const reading=device?.reference_readings?.find(r=>r.signal===row.signal);
  const unit=referenceUnit(row.signal);
  item.textContent=offsetText(row)+' · '+(Number.isFinite(reading?.raw_value)?
   uiText('refRaw')+referenceMeasure(reading.raw_value,unit)+' · '+(Number.isFinite(reading.corrected_value)?
    uiText('refCorrected')+referenceMeasure(reading.corrected_value,unit):uiText('refRange')):uiText('refNone'));
  remove.type='button';remove.textContent=uiText('refDrop');
  remove.setAttribute('aria-label',uiText('refDrop')+' · '+offsetText(row));
  remove.onclick=()=>changeSensorOffset({...row,offset_milli:0});
  item.append(' ',remove);list.append(item);
 }
}
function saveSensorOffset(){
 const row=savedOffset();
 if(row&&referenceSnapshot?.display_offsets?.settings_ok)changeSensorOffset(row);
}
async function changeSensorOffset(row){
 if(!canChangeOffset())return;
 const offsets=referenceSnapshot.display_offsets;
 if(!!row!==offsets.settings_ok)return;
 const command={cmd:row?'set_sensor_offset':'reset_sensor_offsets',boot_session_id:referenceSnapshot.boot_session_id,
  expected_revision:offsets.revision,confirm:true};
 if(row){
  const {source,serial_hex,signal,offset_milli}=row;
  Object.assign(command,{source,serial_hex,signal,offset_milli});
 }
 const question=row?uiText(row.offset_milli?'refSavePrompt':'refDropPrompt')+offsetText(row):uiText('refResetPrompt');
 if(!confirm(question))return;
 await send(command);
 if(connected&&el('sensorReference').open)await loadSensorReferences();
}
function invalidateSensorComparison(){
 if(referenceSnapshot)++referenceRequest;
 referenceCandidate=null;
 el('sensorReferenceResult').textContent='';
 gateSensorReferences();
}
function storeSensorReference(){
 const candidate=referenceCandidate,key=selectedReferenceKey();
 if(!connected||!key||candidate?.key!==key)return;
 const unit=referenceUnit(JSON.parse(el('sensorReferenceChannel').value)[2]);
 if(!validReferencePair(candidate.pair,unit)){
  invalidateSensorComparison();
  return uiNote('sensorReferenceResult','refFileFields');
 }
 try{
  localStorage.setItem(key,JSON.stringify(candidate.pair));
  referenceCandidate=null;
  uiNote('sensorReferenceResult','refSaved');
 }catch{uiNote('sensorReferenceResult','refFailed');}
 gateSensorReferences();
}
function downloadSelectedReference(){
 const pair=recordedReference();
 if(!pair)return;
 const [source,serial_hex,signal]=JSON.parse(el('sensorReferenceChannel').value);
 downloadJson({format:'grova-sensor-reference',version:1,cube_id:referenceSnapshot.cube_id,source,serial_hex,signal,pair},
  'grova-sensorreferenz.json',2048);
}
async function previewReferenceFile(file){
 invalidateSensorComparison();
 const key=selectedReferenceKey(),request=++referenceRequest;
 if(!file||!key||!connected)return;
 const [source,serial,signal]=JSON.parse(el('sensorReferenceChannel').value),unit=referenceUnit(signal);
 const current=()=>request===referenceRequest&&key===selectedReferenceKey()&&connected;
 const result=el('sensorReferenceResult');
 try{
  if(!file.size||file.size>2048)throw Error('refFileSize');
  const data=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer()));
  if(!current())return;
  const exact=(obj,keys)=>obj&&typeof obj==='object'&&!Array.isArray(obj)&&
   Object.keys(obj).length===keys.length&&keys.every(key=>Object.hasOwn(obj,key));
  if(!exact(data,['format','version','cube_id','source','serial_hex','signal','pair'])||
     data.format!=='grova-sensor-reference'||data.version!==1||
     !exact(data.pair,['version','raw','reference','sampled_at_ms','boot'])||!validReferencePair(data.pair,unit))
   throw Error('refFileFields');
  if(data.cube_id!==state.cube_id||data.source!==source||data.serial_hex!==serial||data.signal!==signal)
   throw Error('refOther');
  const snapshot=await readSensorReferences(request);
  if(!snapshot||!current())return;
  if(!snapshot.data.items.some(device=>device.source===source&&device.serial_hex===serial&&
      device.reference_readings?.some(reading=>reading.signal===signal)))
   throw Error('refChanged');
  referenceCandidate={key,pair:data.pair};
  translatedNote(result,()=>uiFormat('refFileOk',{raw:referenceMeasure(data.pair.raw,unit),
   reading:referenceMeasure(data.pair.reference,unit)}));
  gateSensorReferences();
 }catch(error){
  if(current())referenceError(result,error,'refFileBad');
 }
}
function removeSensorReference(){
 const key=selectedReferenceKey();
 if(!key)return;
 invalidateSensorComparison();
 try{localStorage.removeItem(key);uiNote('sensorReferenceResult','refRemoved');}
 catch{uiNote('sensorReferenceResult','refRemoveFailed');}
 gateSensorReferences();
}
function clearSensorReferences(){
 ++referenceRequest;referenceSnapshot=null;referenceCandidate=null;
 renderSensorReplacements();
 renderSensorOffsets();
 el('sensorReferenceChannel').replaceChildren();
 el('sensorReferenceResult').textContent='';
 gateSensorReferences();
}
function toggleSensorReference(){
 if(el('sensorReference').open)loadSensorReferences();else clearSensorReferences();
}
function referenceUnit(signal){
 return signal==='climate.co2_ppm'?'ppm':signal==='climate.temperature_c'?'°C':signal==='climate.humidity_pct'?'%':null;
}
async function readSensorReferences(request){
 const board=state?.cube_id,boot=state?.boot_session_id,started=performance.now();
 if(!connected||!board||!boot)throw Error('redOffline');
 const {response,data}=await apiRequest('/api/v1/sensors/descriptors',{cache:'no-store'});
 if(request!==referenceRequest)return null;
 if(!connected||state?.cube_id!==board||state?.boot_session_id!==boot||
    !response.ok||data?.cube_id!==board||data.boot_session_id!==boot||data.version!==1||
    !Array.isArray(data.items)||!isUint32(data.max_sample_age_ms)||!data.max_sample_age_ms||
    data.max_sample_age_ms>10000)throw Error('refMissing');
 const sources=new Set();
 for(const item of data.items){
  if(typeof item?.source!=='string'||!item.source||sources.has(item.source))throw Error('refMissing');
  sources.add(item.source);
  if(item.reference_readings===undefined)continue;
  if(!Array.isArray(item.reference_readings)||!validReferenceSerial(item.serial_hex))throw Error('refMissing');
  const seen=new Set();
  for(const row of item.reference_readings){
   if(!referenceUnit(row?.signal)||seen.has(row.signal))throw Error('refMissing');
   seen.add(row.signal);
  }
 }
 const offsets=data.display_offsets;
 if(offsets!==undefined){
  if(!isUint32(offsets?.revision)||typeof offsets.settings_ok!=='boolean'||!Array.isArray(offsets.items)||
     offsets.items.length>8||(!offsets.settings_ok&&offsets.items.length))throw Error('refNoOffsets');
  const seen=new Set();
  for(const row of offsets.items){
   const temperature=row?.signal==='climate.temperature_c';
   if(typeof row?.source!=='string'||!row.source||!validReferenceSerial(row.serial_hex)||
      (!temperature&&row.signal!=='climate.humidity_pct')||!Number.isInteger(row.offset_milli)||
      !row.offset_milli||Math.abs(row.offset_milli)>(temperature?125000:100000))throw Error('refNoOffsets');
   const key=JSON.stringify([row.source,row.serial_hex,row.signal]);
   if(seen.has(key))throw Error('refNoOffsets');
   seen.add(key);
   const device=data.items.find(d=>d.source===row.source&&d.serial_hex===row.serial_hex);
   const reading=device?.reference_readings?.find(r=>r.signal===row.signal);
   if(!reading)continue;
   const [low,high]=referenceRange(referenceUnit(row.signal));
   if(reading.offset_milli!==row.offset_milli||reading.corrected_value!==null&&(
      reading.quality!=='OK'||!Number.isFinite(reading.raw_value)||!Number.isFinite(reading.corrected_value)||
      [reading.raw_value,reading.corrected_value].some(v=>v<low||v>high)||
      Math.abs(reading.corrected_value-reading.raw_value-row.offset_milli/1000)>0.00101))
    throw Error('refNoOffsets');
  }
 }
 return {data,elapsed:performance.now()-started};
}
async function loadSensorReferences(){
 clearSensorReferences();
 const request=referenceRequest;
 try{
  const snapshot=await readSensorReferences(request);
  if(!snapshot)return;
  referenceSnapshot=snapshot.data;
  renderSensorReplacements();
  renderSensorOffsets();
  const select=el('sensorReferenceChannel');
  for(const device of referenceSnapshot.items){
   if(device.previous_serial_hex!==undefined||device.binding_error!==undefined)continue;
   for(const reading of device.reference_readings||[]){
    const unit=referenceUnit(reading.signal);
    if(!unit)continue;
    const option=new Option(device.source+' · '+device.serial_hex+' · '+unit);
    option.value=JSON.stringify([device.source,device.serial_hex,reading.signal]);
    select.add(option);
   }
  }
  gateSensorReferences();
  if(!select.length)uiNote('sensorReferenceResult','refEmpty');
 }catch(error){if(request===referenceRequest)referenceError('sensorReferenceResult',error);}
}
async function compareSelectedSensorReference(){await assessSensorReference(false);}
async function previewCorrectedSensor(){await assessSensorReference(true);}
async function assessSensorReference(useSaved){
 const select=el('sensorReferenceChannel'),original=select.value,input=el('sensorReferenceValue');
 if(!original||!referenceSnapshot)return;
 const [source,serial,signal]=JSON.parse(original),unit=referenceUnit(signal);
 const entered=input.value,reference=Number(entered),limits=referenceRange(unit);
 const saved=useSaved?recordedReference():null;
 if(useSaved&&!saved)return;
 invalidateSensorComparison();
 const result=el('sensorReferenceResult');
 if(!useSaved&&(!entered||!Number.isFinite(reference)||reference<limits[0]||reference>limits[1])){
  uiNote(result,'refLimits');return;
 }
 const request=++referenceRequest,prior=referenceSnapshot;
 try{
  const snapshot=await readSensorReferences(request);
  if(!snapshot||original!==select.value||entered!==input.value)return;
  const data=snapshot.data,device=data.items.find(item=>item.source===source&&item.serial_hex===serial);
  const r=device?.reference_readings?.find(item=>item.signal===signal);
  if(data.boot_session_id!==prior.boot_session_id||data.cube_id!==prior.cube_id||!device)
   throw Error('refChanged');
  if(r?.quality!=='OK'||!Number.isFinite(r.raw_value)||!isUint32(r.sampled_at_ms)||!isUint32(r.age_ms)||
     r.age_ms+snapshot.elapsed>=data.max_sample_age_ms)throw Error('refExpired');
  if(r.raw_value<limits[0]||r.raw_value>limits[1])throw Error('refRawLimits');
  if(useSaved){
   const offset=saved.reference-saved.raw,corrected=r.raw_value+offset;
   translatedNote(result,()=>uiText('refRaw')+referenceMeasure(r.raw_value,unit)+' · '+
    (corrected<limits[0]||corrected>limits[1]?uiText('refOutside'):uiText('refPreview')+referenceMeasure(corrected,unit))+
    uiText('refOffset')+referenceMeasure(offset,unit,true));
   return;
  }
  referenceCandidate={key:selectedReferenceKey(),pair:{version:1,raw:r.raw_value,reference,
   boot:data.boot_session_id,sampled_at_ms:r.sampled_at_ms}};
  gateSensorReferences();
  translatedNote(result,()=>uiFormat('refSuggestion',{raw:referenceMeasure(r.raw_value,unit),
   reading:referenceMeasure(reference,unit),offset:referenceMeasure(reference-r.raw_value,unit,true),tick:r.sampled_at_ms}));
 }catch(error){if(request===referenceRequest&&original===select.value&&entered===input.value)referenceError(result,error);}
}
function renderReadingCards(d){
 const cards=el('signals');
 const focusedSeries=cards.contains(document.activeElement)?document.activeElement.dataset.series:undefined;
 let focusTarget;
 cards.replaceChildren();
 const positions=new Map((dashboardCardOrder.length?dashboardCardOrder:['climate.temperature_c','climate.humidity_pct','climate.co2_ppm','light.lux']).map((id,index)=>[id,index]));
 const virtualSignals=(d.virtual_sensors?.items||[]).flatMap(item=>
  (item.signals||[]).map(reading=>({...reading,source:item.source,quantity:reading.id,
   id:seriesKey({source:item.source,signal:reading.id}),exact:true,valid:reading.quality==='OK',
   label:item.name+' · '+uiSignal(reading.id)})));
 const physicalSignals=d.devices.flatMap(device=>(device.source?device.signals||[]:[]).map(reading=>({
  ...reading,source:device.source,quantity:reading.id,id:seriesKey({source:device.source,signal:reading.id}),exact:true,
  label:physicalCardLabel(reading.id,device.source)
 })));
 const detectedKeys=new Set(physicalSignals.map(signal=>signal.id));
 for(const key of visibleSourceCards){
  if(detectedKeys.has(key)||key.startsWith('virtual/'))continue;
  const [source,quantity]=key.split('|');
  if(!source||!quantity)continue;
  physicalSignals.push({id:key,source,quantity,exact:true,valid:false,label:physicalCardLabel(quantity,source)});
 }
 const signals=[...d.signals,...physicalSignals,...virtualSignals].sort((a,b)=>(positions.get(a.id)??Infinity)-(positions.get(b.id)??Infinity));
 for(const alias of signals){
  if(alias.exact&&!visibleSourceCards.has(alias.id))continue;
  const pinned=dashboardCardSources.get(alias.id);
  const device=pinned&&d.devices.find(candidate=>candidate.source===pinned);
  const sample=device?.signals?.find(reading=>reading.id===alias.id);
  const signal=pinned?{...alias,...sample,source:pinned,valid:sample?.valid===true}:alias;
  const valid=signal.quality!=='STALE'&&signal.valid&&Number.isFinite(signal.value);
  if(valid||signal.quality==='STALE'||pinned||alias.exact||dashboardCardOrder.includes(signal.id)||physicalSignals.some(item=>item.quantity===alias.id))seenOverviewSignals.add(signal.id);
  if(!seenOverviewSignals.has(signal.id)||hiddenOverviewSignals.has(signal.id))continue;
  const box=document.createElement('article'),title=document.createElement('h3'),value=document.createElement('p');
  box.className=wideOverviewSignals.has(signal.id)?'card card-wide':'card';title.textContent=signal.label||uiSignal(signal.id);value.className='metric';
  value.textContent=valid?signal.value.toLocaleString(eventLanguages[uiLanguage].locale,{maximumFractionDigits:1}):'—';
  if(valid){const unit=document.createElement('small');unit.textContent=' '+uiUnit(signal.unit);value.append(unit);}
  box.append(title,value);
  if(!valid){
   const note=document.createElement('small');note.className='metric-age';
   note.textContent=signal.quality==='STALE'?uiText('stale'):uiText('missing');
   box.append(note);
  }
  if(signal.source){
   const bound=signal.id==='climate.humidity_pct'?d.virtual_climate?.humidity_source:
    signal.id==='climate.temperature_c'?d.virtual_climate?.temperature_source:null;
   if(bound&&bound!==signal.source){
    const origin=document.createElement('small');
    origin.className='metric-age';origin.textContent=sensorName(signal.source);box.append(origin);
   }
   const key=seriesKey({source:signal.source,signal:signal.quantity||signal.id});
   const link=document.createElement('a');
   link.href='#trendSeries';link.textContent=uiText('history');
   link.setAttribute('aria-label',uiText('history')+': '+title.textContent);
   link.dataset.series=key;
   link.hidden=!historyData?.series.some(s=>seriesKey(s)===key);
   link.onclick=event=>{event.preventDefault();openHistorySeries(key);};
   box.append(link);
   const trend=document.createElement('small');
   trend.className='metric-age metric-trend';trend.dataset.trend=key;trend.hidden=true;
   if(valid){
    const target=document.createElement('small');
    target.className='metric-age';target.dataset.target=key;
    target.dataset.value=signal.value;target.dataset.unit=signal.unit;
    target.hidden=true;
    box.append(target);
    if(!hiddenOverviewSignals.has('widget.metrics')&&!hiddenOverviewSignals.has('widget.trends')){
     const caption=document.createElement('span'),curve=document.createElement('canvas');
     curve.width=144;curve.height=22;
     curve.setAttribute('aria-hidden','true');
     trend.append(caption,curve);
     box.append(trend);
    }
   }
   if(!link.hidden&&key===focusedSeries)focusTarget=link;
  }
  cards.append(box);
 }
 updateCardTrends();
 el('moreSignals').hidden=cards.childElementCount<=4;
 updateCardTargets();
 focusTarget?.focus({preventScroll:true});
 renderDashboardChoices(signals,d.devices);
 if(!cards.childElementCount)cards.textContent=(seenOverviewSignals.size||physicalSignals.length||virtualSignals.length)?
  uiText('noCards'):
  uiText('noReadings');
}
function sensorQuality(key){
 const labels=eventLanguages[uiLanguage].quality;
 return Object.hasOwn(labels,key)?labels[key]:uiText('invalidValue');
}
function sensorOfflineText(){return uiText(el('sensorList').childElementCount?'lastSensors':'unknownSensors');}
function sensorValue(value,unit){return Number.isFinite(value)?uiMeasure(value,unit):uiText('invalidValue');}
function renderSensorLanguage(){
 for(const id of ['sensorReference','sensorRedundancy','sensorCard','namedClimateStatus','namedClimateList','namedClimateForm'])el(id).lang=uiLanguage;
 if(referenceSnapshot){renderSensorReplacements();renderSensorOffsets();gateSensorReferences();}
 el('redundancyChanges').setAttribute('aria-label',uiText('redChangeList'));
 if(state){
  renderSensorList(state);
  if(namedClimateDraft)el('namedClimateEditorTitle').textContent=uiText(namedClimateDraft.id?'vEdit':'vNew');
  renderNamedClimate(state.virtual_sensors);
  gateNamedClimate();
 }
 if(!el('sensorConnectionNotice').hidden)el('sensorConnectionNotice').textContent=sensorOfflineText();
}
function renderSensors(d){
 renderReadingCards(d);
 renderSensorList(d);
}
// Trace the inputs of the selected result only. Other signals on the same
// named sensor can use entirely different physical probes.
function namedRuleInputs(item,signal,byId){
 const temperature=air=>[air?.temperature_source,'climate.temperature_c'];
 const humidity=air=>[air?.humidity_source,'climate.humidity_pct'];
 const pair=air=>[temperature(air),humidity(air)];
 const reference=byId.get(item.comparison_reference_id);
 const leaf=item.leaf_vpd,margin=item.margin,co2=item.co2_comparison,drying=item.drying_potential;
 switch(signal){
  case 'climate.dew_point_margin_k':
   return margin?[[margin.surface_temperature_source,'climate.temperature_c'],...pair(byId.get(margin.dew_point_source_id))]:[];
  case 'climate.leaf_vpd_kpa':case 'climate.leaf_vpd_estimated_kpa':{
   if(!leaf||leafSignal(leaf)!==signal)return [];
   const air=leaf.vapor_pressure_source_id?byId.get(leaf.vapor_pressure_source_id):item;
   return [temperature(leafModeOf(leaf)==='measured'?leaf:item),...pair(air)];
  }
  case 'climate.temperature_difference_k':return reference?[temperature(item),temperature(reference)]:[];
  case 'climate.humidity_difference_pp':return reference?[humidity(item),humidity(reference)]:[];
  case 'climate.co2_difference_ppm':
   return co2?[[co2.source,'climate.co2_ppm'],[co2.reference_source,'climate.co2_ppm']]:[];
  case 'climate.drying_potential_g_kg':case 'climate.drying_potential_estimated_g_kg':{
   if(!drying||!reference)return [];
   const inputs=[...pair(item),...pair(reference)];
   if(signal==='climate.drying_potential_estimated_g_kg')return drying.pressure_mode==='standard'?inputs:[];
   return drying.pressure_mode==='measured'?[...inputs,[drying.pressure_source,'climate.pressure_hpa'],
    [drying.reference_pressure_source,'climate.pressure_hpa']]:[];
  }
  default:return namedRuleQuantities.includes(signal)?pair(item):[];
 }
}
function sensorUses(d){
 const directRules=new Map(),reserveRules=new Map(),virtualInputs=new Map(),indirectRules=new Map();
 const named=d.virtual_sensors?.items||[];
 const byId=new Map(named.map(item=>[item.id,item]));
 const bySource=new Map(named.filter(item=>item.source).map(item=>[item.source,item]));
 const addUse=(map,source,signal,name)=>{
  if(!source)return;
  const key=seriesKey({source,signal});
  if(!map.has(key))map.set(key,new Set());
  map.get(key).add(name);
 };
 for(const device of [...d.equipment,...(d.fan_ports||[]).filter(fan=>fan.enabled)]){
  if(device.mode!=='automatic')continue;
  for(const [index,rule] of (device.automation?.rules||[]).entries()){
   const item=bySource.get(rule.source);
   if(item){
    const label=device.name+' · '+uiText('vRule')+' '+(index+1)+' ('+item.name+' · '+uiSignal(rule.signal)+')';
    for(const [source,id] of namedRuleInputs(item,rule.signal,byId))addUse(indirectRules,source,id,label);
    continue;
   }
   const quantities=rule.signal===airVpdQuantity?
    ['climate.temperature_c','climate.humidity_pct']:[rule.signal];
   for(const quantity of quantities){
    addUse(directRules,rule.source,quantity,device.name);
    for(const reserve of rule.source_policy?.sources.slice(1)||[])addUse(reserveRules,reserve,quantity,device.name);
   }
  }
 }
 for(const item of named){
  const inputs=[
   [item.temperature_source,'climate.temperature_c'],
   [item.humidity_source,'climate.humidity_pct'],
   [item.margin?.surface_temperature_source,'climate.temperature_c'],
   [item.leaf_vpd?.temperature_source,'climate.temperature_c'],
   [item.co2_comparison?.source,'climate.co2_ppm'],
   [item.co2_comparison?.reference_source,'climate.co2_ppm'],
   [item.drying_potential?.pressure_source,'climate.pressure_hpa'],
   [item.drying_potential?.reference_pressure_source,'climate.pressure_hpa']
  ];
  for(const [source,quantity] of inputs)addUse(virtualInputs,source,quantity,item.name);
 }
 if(d.virtual_climate?.input_mode==='fixed'){
  addUse(virtualInputs,d.virtual_climate.temperature_source,'climate.temperature_c',uiText('bindingFixed'));
  addUse(virtualInputs,d.virtual_climate.humidity_source,'climate.humidity_pct',uiText('bindingFixed'));
 }
 return [['usedBy',directRules],['backupFor',reserveRules],['virtualInput',virtualInputs],['indirectRules',indirectRules]];
}
function renderSensorList(d){
 const usesByType=sensorUses(d);
 const list=el('sensorList');
 const focusedSource=list.contains(document.activeElement)?document.activeElement.dataset.sensorSource:undefined;
 const focusedSensorSeries=list.contains(document.activeElement)?document.activeElement.dataset.series:undefined;
 const focusedSensorCard=list.contains(document.activeElement)?document.activeElement.dataset.cardKey:undefined;
 let sensorFocusTarget;
 list.replaceChildren();
 const presentSources=new Set();
 for(const sensor of d.devices){
  if(!sensor.source)continue;
  presentSources.add(sensor.source);
  rememberedPhysicalSensors.delete(sensor.source);
  const {source,type,channel,address}=sensor;
  const signals=(sensor.signals||[]).map(({id,unit})=>({id,unit}));
  rememberedPhysicalSensors.set(source,{source,type,channel,address,signals});
 }
 while(rememberedPhysicalSensors.size>96){
  rememberedPhysicalSensors.delete(rememberedPhysicalSensors.keys().next().value);
 }
 const missing=new Map([...rememberedPhysicalSensors].filter(([source])=>!presentSources.has(source)));
 for(const key of new Set(usesByType.flatMap(([,map])=>[...map.keys()]))){
  const [source,id]=key.split('|');
  if(presentSources.has(source))continue;
  let sensor=missing.get(source);
  if(!sensor){
   const match=/^([A-Za-z0-9]+)@(root0|ch[0-7])\/0x([0-9A-F]{2})$/.exec(source);
   if(!match)continue;
   sensor={source,type:match[1],channel:match[2]==='root0'?-1:Number(match[2][2]),address:parseInt(match[3],16),signals:[]};
   missing.set(source,sensor);
  }
  if(!sensor.signals.some(signal=>signal.id===id)){
   missing.set(source,{...sensor,signals:[...sensor.signals,{id}]});
  }
 }
 if(!d.devices.length&&!missing.size)list.textContent=uiText('noneDetected');
 for(const sensor of [...d.devices,...missing.values()]){
  const absent=!!sensor.source&&!presentSources.has(sensor.source);
  const box=document.createElement('article');
  box.dataset.sensorSource=sensor.source||'';
  box.tabIndex=-1;
  if(sensor.source&&sensor.source===focusedSource)sensorFocusTarget=box;
  const status=absent?(rememberedPhysicalSensors.has(sensor.source)?'removedSensor':'configuredOnly'):
   sensor.binding_required?'sensorBindingHeld':sensor.valid?'sensorReady':sensor.ready?'waitReading':'sensorUnavailable';
  const quantities=[...new Set((sensor.signals||[]).map(r=>uiSignal(r.id)))];
  row(box,quantities.slice(0,3).join(' · ')||sensor.type,uiText(status));
  if(!absent&&sensor.binding_required){
   const review=document.createElement('button');
   review.type='button';
   review.textContent=uiText('sensorBindingReview');
   review.onclick=()=>{
    const panel=el('sensorReference');
    if(panel.open)loadSensorReferences();else panel.open=true;
    panel.scrollIntoView({block:'start'});
   };
   box.append(review);
  }
  const location=document.createElement('p');
  location.className='sub';
  location.textContent=(quantities.length?sensor.type+' · ':'')+(sensor.channel<0?uiText('bus'):uiText('channel')+sensor.channel)+' · '+uiText('address')+' 0x'+sensor.address.toString(16).toUpperCase();
  box.append(location);
  for(const reading of sensor.signals||[]){
   const valid=!absent&&reading.quality!=='STALE'&&reading.valid&&Number.isFinite(reading.value);
   const age=valid&&Number.isFinite(reading.age_ms)?' · '+uiText('sensorAge').replace('{age}',uiMeasure(reading.age_ms/1000,'s')):'';
   const value=absent?uiText('missing'):valid?uiMeasure(reading.value,reading.unit)+age
    :reading.quality==='MISSING'&&sensor.ready?uiText('waitReading'):sensorQuality(reading.quality);
   const title=uiSignal(reading.id);
   const group=document.createElement('div');
   group.className='sensor-measurement';
   const measurement=row(group,title,value);
   measurement.classList.add('sensor-reading');
   box.append(group);
   if(sensor.source){
    const key=seriesKey({source:sensor.source,signal:reading.id});
    for(const [label,uses] of usesByType){
     const names=uses.get(key);
     if(!names)continue;
     const note=document.createElement('p');
     note.className='sub sensor-uses';
     note.textContent=uiText(label)+' · '+[...names].join(', ');
     group.append(note);
    }
    const link=document.createElement('a');
    link.href='#trendSeries';
    link.textContent=uiText('history');
    link.setAttribute('aria-label',uiText('history')+': '+title);
    link.dataset.series=key;
    link.hidden=!historyData?.series.some(series=>seriesKey(series)===key);
    link.onclick=event=>{event.preventDefault();openHistorySeries(key);};
    measurement.lastElementChild.append(link);
    if(!link.hidden&&key===focusedSensorSeries)sensorFocusTarget=link;
    if(!absent||visibleSourceCards.has(key)){
     const toggle=dashboardCardToggle(group,key,title);
     if(key===focusedSensorCard)sensorFocusTarget=toggle;
    }
   }
  }
  list.append(box);
 }
 sensorFocusTarget?.focus({preventScroll:true});
}
let climateSourcesEdited=false;
function climateSourceEdited(){climateSourcesEdited=true;gateClimateInputs();}
function gateClimateInputs(){
 const editable=connected&&!busy&&!!state?.settings_ok&&!!state?.virtual_climate?.input_mode;
 el('saveClimateSources').disabled=!editable||!el('climateTemperatureSource').value||!el('climateHumiditySource').value;
 el('resetClimateSources').disabled=!editable||state.virtual_climate.input_mode!=='fixed'&&!climateSourcesEdited;
}
function climateSourceOptions(select,id,selected){
 const options=[['',uiText('selectSource')]];
 for(const sensor of state.devices){
  if(sensor.source&&sensor.signals?.some(signal=>signal.id===id)){
   options.push([sensor.source,sensor.type+' · '+(sensor.channel<0?uiText('bus'):'I²C '+sensor.channel)+' · 0x'+sensor.address.toString(16)]);
  }
 }
 if(selected&&!options.some(([source])=>source===selected))options.push([selected,uiText('disconnected')+selected]);
 const signature=JSON.stringify(options);
 if(select.dataset.options!==signature){
  select.replaceChildren(...options.map(([value,text])=>new Option(text,value)));
  select.dataset.options=signature;
 }
 select.value=selected||'';
}
async function saveClimateInputs(mode){
 const request={cmd:'set_climate_inputs',mode};
 if(mode==='fixed'){
  request.temperature_source=el('climateTemperatureSource').value;
  request.humidity_source=el('climateHumiditySource').value;
 }
 if(await send(request)){
  climateSourcesEdited=false;
  renderVirtualClimate(state?.virtual_climate);
  gateClimateInputs();
 }
}
function sensorName(source){
 const sensor=state?.devices.find(s=>s.source===source);
 if(sensor?.name)return sensor.name;
 if(sensor?.channel>=0&&!state.devices.some(s=>s!==sensor&&s.channel===sensor.channel))
  return uiText('channel')+sensor.channel;
 return displaySignalSource(source);
}
function sensorCard(source){
 return source&&[...el('sensorList').children].find(card=>card.dataset.sensorSource===source);
}
function openSensor(source){
 const card=sensorCard(source);
 if(!card)return;
 showView('sensors');
 if(currentView!=='sensors')return;
 card.focus({preventScroll:true});
 card.scrollIntoView({block:'center'});
}
// Only the exact climate inputs can explain a missing result. Dashboard aliases
// can come from another sensor, even when the displayed quantity is identical.
function climateIssue(climate){
 // A local Core may reply on Wi-Fi without internet access.
 if(!freshReadingStatus())return {text:uiText(operationPhase==='offline'||!navigator.onLine?'dewOffline':'dewWaiting')};
 if(climate.quality==='OK'&&Number.isFinite(climate.dew_point_c))return null;
 for(const [field,quantity,missing,stale] of [
  ['humidity_source','climate.humidity_pct','dewHumidity','dewOldHumidity'],
  ['temperature_source','climate.temperature_c','dewTemperature','dewOldTemperature']]){
  const source=climate[field]||climate.source;
  if(!source)continue;
  const sensor=state.devices.find(s=>s.source===source);
  const input=sensor?.signals?.find(r=>r.id===quantity);
  const old=input?.quality==='STALE';
  if(old||input?.valid===false||['MISSING','INVALID'].includes(input?.quality)||
     (!sensor&&climate.input_mode==='fixed'&&sensorCard(source))){
   return {text:uiFormat(old?stale:missing,{name:sensorName(source)}),source};
  }
 }
 if(climate.input_mode==='auto'&&!climate.source&&!climate.temperature_source&&!climate.humidity_source&&
    climate.quality==='MISSING')return {text:uiText('dewUnbound')};
 const status=climate.quality==='STALE'?uiText('stale'):uiText('noValue');
 return {text:status+'. '+uiText('dewUnknown')};
}
function updateClimateHelp(){
 if(!state)return;
 const climate=state.virtual_climate||{},issue=climateIssue(climate);
 const label=el('climateQuality'),help=el('climateHelp');
 if(label.textContent!==(issue?.text||''))label.textContent=issue?.text||'';
 el('climateNote').hidden=!!issue;
 el('virtualClimateValues').hidden=!freshReadingStatus()||climate.quality!=='OK';
 help.hidden=!issue||!freshReadingStatus()||(!sensorCard(issue.source)&&!climate.input_mode);
 if(help.hidden)return;
 const target=sensorCard(issue.source);
 help.textContent=uiText(target?'seeSensor':'checkClimate');
 help.onclick=target?()=>openSensor(issue.source):()=>{
  const settings=el('climateInputSettings');
  settings.open=true;
  settings.querySelector('summary').focus({preventScroll:true});
  settings.scrollIntoView({block:'center'});
 };
}
function renderVirtualClimate(climate){
 const source=el('virtualClimateSource'),values=el('virtualClimateValues');
 const settings=el('climateSourceControls');
 climate=climate||{};
 settings.hidden=!climate.input_mode;
 source.textContent=climate.source||(climate.temperature_source&&climate.humidity_source
  ? uiText('temperature')+climate.temperature_source+uiText('humidity')+climate.humidity_source
  : uiText('waitClimate'));
 if(!settings.hidden){
  const temp=el('climateTemperatureSource'),humidity=el('climateHumiditySource');
  climateSourceOptions(temp,'climate.temperature_c',climateSourcesEdited?temp.value:climate.temperature_source);
  climateSourceOptions(humidity,'climate.humidity_pct',climateSourcesEdited?humidity.value:climate.humidity_source);
 }
 const fields=[['air_vpd_kpa','kPa'],['dew_point_c','C'],['absolute_humidity_g_m3','g/m³'],['wet_bulb_estimated_c','C']];
 values.replaceChildren();
 for(const [key,unit] of fields)row(values,uiSignal(key==='air_vpd_kpa'?airVpdQuantity:'climate.'+key),Number.isFinite(climate[key])&&climate.quality==='OK'?uiMeasure(climate[key],unit):'—');
}
let namedClimateDraft=null;
function updateNamedClimateImpact(registry,saved){
 const hint=el('namedClimateRuleHint');
 hint.hidden=!saved?.in_use;
 if(hint.hidden)return;
 const references=new Map(),dependentNames=[];
 for(const item of registry.items){
  const quantities=[];
  if(item.margin?.dew_point_source_id===saved.id)quantities.push('climate.dew_point_margin_k');
  if(item.leaf_vpd?.vapor_pressure_source_id===saved.id)quantities.push(leafSignal(item.leaf_vpd));
  if(item.comparison_reference_id===saved.id){
   quantities.push('climate.temperature_difference_k','climate.humidity_difference_pp',
    'climate.drying_potential_g_kg','climate.drying_potential_estimated_g_kg');
  }
  if(quantities.length){
   dependentNames.push(item.name);
   if(item.source)references.set(item.source,quantities);
  }
 }
 const rules=[];
 for(const device of [...state.equipment,...(state.fan_ports||[])]){
  for(const [index,rule] of (device.automation?.rules||[]).entries()){
   if(!rule.source)continue;
   if(rule.source===saved.source||references.get(rule.source)?.includes(rule.signal)){
    rules.push(device.name+' · '+uiText('vRule')+' '+(index+1)+' ('+uiSignal(rule.signal)+')');
   }
  }
 }
 const uses=[];
 if(dependentNames.length)uses.push(uiText('vDependent')+' · '+dependentNames.join(', ')+'.');
 if(rules.length)uses.push(uiText('vSavedRules')+' · '+rules.join(', ')+'.');
 hint.textContent=[...uses,uiText('vRelease')].join(' ');
}
function registryUsable(registry){
 return registry?.settings_ok===true||registry?.write_unverified===true;
}
function currentNamedDraft(){
 const draft=namedClimateDraft,registry=state?.virtual_sensors;
 if(!draft)return true;
 // A late response from the old boot must not revive a superseded draft.
 if(!registry||state.cube_id!==draft.cube||state.boot_session_id!==draft.boot||
    registry.revision!==draft.revision||(draft.id&&!registry.items.some(item=>item.id===draft.id)))draft.stale=true;
 return !draft.stale;
}
function gateNamedClimate(){
 const registry=state?.virtual_sensors;
 const availableRegistry=connected&&!busy&&!coreChanged&&registryUsable(registry);
 const current=currentNamedDraft(),editable=availableRegistry&&current;
 el('addNamedClimate').disabled=!availableRegistry||registry.items.length>=registry.capacity;
 el('namedClimateStaleHint').hidden=current;
 const blocked=state?.pause_save_failed===true||state?.settings_checks?.application===false||
  state?.settings_checks?.pause===false;
 el('namedClimatePauseHint').hidden=!blocked;
 el('saveNamedClimateButton').disabled=blocked||!editable||!namedClimateDraft;
 const saved=registry?.items.find(item=>item.id===namedClimateDraft?.id);
 const inUse=!!saved?.in_use,locks=saved?.rule_input_locks;
 el('removeNamedClimate').disabled=blocked||!editable||!namedClimateDraft?.id||inUse;
 updateNamedClimateImpact(registry,current?saved:null);
 el('namedClimateTemperature').disabled=!editable||inUse;
 el('namedClimateHumidity').disabled=!editable||inUse;
 const co2=el('namedCo2Enabled');
 const available=state?.devices.filter(sensor=>sensor.signals?.some(signal=>signal.id==='climate.co2_ppm')).length>=2;
 co2.disabled=!editable||!!locks?.co2||(!co2.checked&&!available);
 el('namedCo2Inputs').disabled=!editable||!!locks?.co2||!co2.checked;
 el('namedMarginEnabled').disabled=!editable||!!locks?.margin;
 el('namedMarginInputs').disabled=!editable||!!locks?.margin||!el('namedMarginEnabled').checked;
 el('namedComparisonReference').disabled=!editable||!!locks?.comparison;
 el('namedDryingFields').disabled=!editable||!!locks?.drying||!el('namedComparisonReference').value;
 const leafMode=el('namedLeafMode');
 leafMode.disabled=!editable||!!locks?.leaf_vpd;
 el('namedLeafSource').disabled=leafMode.disabled||leafMode.value!=='measured';
 el('namedLeafOffset').disabled=leafMode.disabled||leafMode.value!=='estimated';
 el('namedLeafAir').disabled=leafMode.disabled||!leafMode.value;
 el('namedCo2Availability').hidden=available||co2.checked;
}
function updateNamedMarginInputs(){
 const enabled=el('namedMarginEnabled').checked,fields=el('namedMarginInputs');
 fields.hidden=!enabled;
 gateNamedClimate();
}
function updateNamedDryingInputs(){
 const reference=el('namedComparisonReference').value,fields=el('namedDryingFields');
 fields.hidden=!reference;
 gateNamedClimate();
 const mode=el('namedDryingMode');
 if(!reference)mode.value='';
 mode.querySelector('[value="measured"]').disabled=mode.value!=='measured'&&el('namedDryingLocal').options.length<2;
 const measured=mode.value==='measured';
 for(const id of ['namedDryingLocal','namedDryingReference']){
  el(id+'Field').hidden=!measured;
  el(id).disabled=!measured;
 }
}
function updateNamedCo2Inputs(){
 const enabled=el('namedCo2Enabled').checked,fields=el('namedCo2Inputs');
 fields.hidden=!enabled;
 gateNamedClimate();
 const source=el('namedCo2Source'),reference=el('namedCo2Reference');
 for(const [picker,other] of [[source,reference],[reference,source]]){
  for(const option of picker.options)option.disabled=!!option.value&&option.value===other.value;
  picker.setCustomValidity(enabled&&picker.value&&picker.value===other.value?uiText('vDifferent'):'');
 }
 gateNamedClimate();
}
function leafModeOf(leaf){
 return leaf?.mode==='estimated_named_air'?'estimated':leaf?.mode==='measured_named_air'?'measured':leaf?.mode||'';
}
function leafSignal(leaf){
 return leafModeOf(leaf)==='estimated'?'climate.leaf_vpd_estimated_kpa':'climate.leaf_vpd_kpa';
}
function updateNamedLeafInputs(){
 const mode=el('namedLeafMode').value;
 el('namedLeafAirField').hidden=!mode;
 for(const [field,match] of [['namedLeafSourceField','measured'],['namedLeafOffsetField','estimated']]){
  el(field).hidden=mode!==match;
 }
 gateNamedClimate();
}
// Only explicit named dependencies add levels. Independent comparisons
// consume base values and can run in both directions.
function validClimateGraph(items,edited,dependency,version=7){
 const edges=new Map();
 for(const item of items){
  if(!isUint32(item.id)||!item.id||edges.has(item.id))return false;
  const dew=item.margin?.dew_point_source_id,leaf=item.leaf_vpd,air=leaf?.vapor_pressure_source_id;
  if(item.margin!==undefined&&(!isUint32(dew)||!dew))return false;
  if(leaf?.mode==='measured_named_air'||leaf?.mode==='estimated_named_air'){
   if(version<7||!isUint32(air)||!air||leaf.vapor_pressure_signal!=='climate.vapor_pressure_kpa')return false;
  }else if(air!==undefined||leaf?.vapor_pressure_signal!==undefined)return false;
  edges.set(item.id,[dew,air].filter(id=>id!==undefined));
 }
 // Each proposed edge must fit every consumer path through the edited node.
 // Its sibling edge was validated separately and cannot extend that path.
 if(dependency!==undefined)edges.set(edited??0,[dependency]);
 const fits=(id,depth)=>depth<=3&&edges.has(id)&&edges.get(id).every(parent=>fits(parent,depth+1));
 return [...edges.keys()].every(id=>fits(id,1));
}
function namedClimateOptions(picker, emptyLabel, selected){
 const options=[['',emptyLabel]];
 const items=state?.virtual_sensors?.items||[],edited=namedClimateDraft?.id;
 for(const item of items){
  if(item.id===edited)continue;
  const blocked=picker.id!=='namedComparisonReference'&&!validClimateGraph(items,edited,item.id);
  options.push([String(item.id),blocked?item.name+' · '+uiText('vDewBlocked'):item.name,blocked]);
 }
 const signature=JSON.stringify(options);
 if(picker.dataset.options!==signature){
  picker.replaceChildren(...options.map(([value,label,blocked])=>{
   const option=new Option(label,value);
   option.disabled=!!blocked;
   return option;
  }));
  picker.dataset.options=signature;
 }
 picker.value=String(selected||'');
}
function editNamedClimate(id){
 const registry=state.virtual_sensors,item=registry.items.find(item=>item.id===id);
 namedClimateDraft={id:item?.id,revision:registry.revision,cube:state.cube_id,boot:state.boot_session_id};
 el('namedClimateEditorTitle').textContent=uiText(item?'vEdit':'vNew');
 el('namedClimateName').value=item?.name||'';
 const temp=el('namedClimateTemperature'),humidity=el('namedClimateHumidity');
 climateSourceOptions(temp,'climate.temperature_c',item?.temperature_source);
 climateSourceOptions(humidity,'climate.humidity_pct',item?.humidity_source);
 el('namedMarginEnabled').checked=!!item?.margin;
 climateSourceOptions(el('namedMarginSurface'),'climate.temperature_c',item?.margin?.surface_temperature_source);
 namedClimateOptions(el('namedMarginDewPoint'),uiText('vDewSource'),item?.margin?.dew_point_source_id);
 namedClimateOptions(el('namedComparisonReference'),uiText('vNone'),item?.comparison_reference_id);
 el('namedDryingMode').value=item?.drying_potential?.pressure_mode||'';
 climateSourceOptions(el('namedDryingLocal'),'climate.pressure_hpa',item?.drying_potential?.pressure_source);
 climateSourceOptions(el('namedDryingReference'),'climate.pressure_hpa',item?.drying_potential?.reference_pressure_source);
 updateNamedDryingInputs();
 updateNamedMarginInputs();
 el('namedCo2Enabled').checked=!!item?.co2_comparison;
 climateSourceOptions(el('namedCo2Source'),'climate.co2_ppm',item?.co2_comparison?.source);
 climateSourceOptions(el('namedCo2Reference'),'climate.co2_ppm',item?.co2_comparison?.reference_source);
 updateNamedCo2Inputs();
 el('namedLeafMode').value=leafModeOf(item?.leaf_vpd);
 namedClimateOptions(el('namedLeafAir'),uiText('vLocalAir'),item?.leaf_vpd?.vapor_pressure_source_id);
 climateSourceOptions(el('namedLeafSource'),'climate.temperature_c',item?.leaf_vpd?.temperature_source);
 el('namedLeafOffset').value=item?.leaf_vpd?.offset_k??'';
 updateNamedLeafInputs();
 el('removeNamedClimate').hidden=!item;
 el('namedClimateForm').hidden=false;
 el('namedClimateName').focus();
 gateNamedClimate();
}
function closeNamedClimate(){
 namedClimateDraft=null;el('namedClimateForm').hidden=true;gateNamedClimate();
}
async function saveNamedClimate(remove){
 gateNamedClimate();
 const draft=namedClimateDraft;
 if(!draft||(!remove&&el('saveNamedClimateButton').disabled))return;
 const request={cmd:remove?'delete_virtual_sensor':'save_virtual_sensor',expected_revision:draft.revision};
 if(draft.id)request.id=draft.id;
 if(remove){
  if(el('removeNamedClimate').disabled||!confirm(uiText('vDelete')))return;
 }else{
  request.name=el('namedClimateName').value.trim();
  request.temperature_source=el('namedClimateTemperature').value;
  request.humidity_source=el('namedClimateHumidity').value;
  if(el('namedMarginEnabled').checked){
   request.margin={surface_temperature_source:el('namedMarginSurface').value,
    surface_signal:'climate.temperature_c',dew_point_source_id:Number(el('namedMarginDewPoint').value),
    dew_point_signal:'climate.dew_point_c'};
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.margin)){
   request.margin=null;
  }
  const reference=el('namedComparisonReference').value;
  if(reference||state.virtual_sensors.items.some(item=>item.id===draft.id&&item.comparison_reference_id)){
   request.comparison_reference_id=reference?Number(reference):null;
  }
  const pressureMode=el('namedDryingMode').value;
  if(reference&&pressureMode){
   request.drying_potential={pressure_mode:pressureMode};
   if(pressureMode==='measured'){
    request.drying_potential.pressure_source=el('namedDryingLocal').value;
    request.drying_potential.reference_pressure_source=el('namedDryingReference').value;
   }
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.drying_potential)){
   request.drying_potential=null;
  }
  if(el('namedCo2Enabled').checked){
   request.co2_comparison={source:el('namedCo2Source').value,reference_source:el('namedCo2Reference').value};
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.co2_comparison)){
   request.co2_comparison=null;
  }
  const leafMode=el('namedLeafMode').value;
  if(leafMode==='measured'){
   request.leaf_vpd={mode:leafMode,temperature_signal:'climate.temperature_c',
    temperature_source:el('namedLeafSource').value};
  }else if(leafMode==='estimated'){
   request.leaf_vpd={mode:leafMode,offset_k:Number(el('namedLeafOffset').value)};
  }else if(state.virtual_sensors.items.some(item=>item.id===draft.id&&item.leaf_vpd)){
   request.leaf_vpd=null;
  }
  const air=el('namedLeafAir').value;
  if(request.leaf_vpd&&air){
   request.leaf_vpd.mode+='_named_air';
   request.leaf_vpd.vapor_pressure_source_id=Number(air);
   request.leaf_vpd.vapor_pressure_signal='climate.vapor_pressure_kpa';
  }
 }
 if(await send(request)&&namedClimateDraft===draft)closeNamedClimate();
}
function renderClimateBindings(values,item,registry){
 const reference=id=>registry.items.find(other=>other.id===id)?.name||uiText('noReference');
 const leaf=item.leaf_vpd,margin=item.margin,drying=item.drying_potential;
 if(leaf){
  if(leafModeOf(leaf)==='measured')row(values,uiText('vLeafSensor'),leaf.temperature_source);
  else if(leafModeOf(leaf)==='estimated'){
   const offset=Number.isFinite(leaf.offset_k)
    ?leaf.offset_k.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:9})+' K'
    :uiText('invalidValue');
   row(values,uiText('vLeafDelta'),offset);
  }
  row(values,uiText('vLeafAir'),leaf.vapor_pressure_source_id?
   reference(leaf.vapor_pressure_source_id):uiText('vLocalAir'));
 }
 if(margin){
  row(values,uiText('vSurface'),margin.surface_temperature_source);
  row(values,uiText('vDew'),reference(margin.dew_point_source_id));
 }
 if(drying?.pressure_mode==='measured'){
  row(values,uiText('vLocal'),drying.pressure_source);
  row(values,uiText('vRefPressure'),drying.reference_pressure_source);
 }
}
function renderNamedClimateList(registry){
 const panel=el('namedClimatePanel'),list=el('namedClimateList');
 const focusedCard=list.contains(document.activeElement)?document.activeElement.dataset.cardKey:undefined;
 let focusTarget;
 panel.hidden=!registry;
 if(!registry)return;
 el('namedClimateStatus').textContent=registry.write_unverified?uiText('namedUnconfirmed'):
  registry.settings_ok?uiText('namedCount').replace('{count}',registry.items.length).replace('{capacity}',registry.capacity):
  uiText('namedUnavailable');
 const signature=JSON.stringify([uiLanguage,registry.items.map(item=>[item.id,item.name,item.temperature_source,item.humidity_source])]);
 if(list.dataset.signature!==signature){
  list.replaceChildren();
  for(const item of registry.items){
   const card=document.createElement('article'),title=document.createElement('h4'),sources=document.createElement('p'),values=document.createElement('div');
   card.className='card';title.textContent=item.name;
   sources.className='sub';
   sources.textContent=uiText('climateTemp')+' · '+item.temperature_source+' / '+uiText('humidityShort')+' · '+item.humidity_source;
   values.id='namedClimateValues'+item.id;
   card.append(title,sources,values);button(card,uiText('editNamed'),()=>editNamedClimate(item.id)).setAttribute('aria-label',uiText('editName').replace('{name}',()=>item.name));
   list.append(card);
  }
  list.dataset.signature=signature;
 }
 for(const item of registry.items){
  const values=el('namedClimateValues'+item.id);
  values.replaceChildren();
  if(item.comparison_reference_id){
   const reference=registry.items.find(entry=>entry.id===item.comparison_reference_id);
   row(values,uiText('compareWith'),reference?.name||uiText('noReference'));
  }
  if(item.co2_comparison){
   row(values,uiText('co2Location'),item.co2_comparison.source);
   row(values,uiText('co2Reference'),item.co2_comparison.reference_source);
  }
  if(Array.isArray(item.signals)){
   for(const signal of item.signals){
    const title=uiSignal(signal.id);
    row(values,title,signal.quality==='OK'
     ? sensorValue(signal.value,signal.unit)
     : sensorQuality(signal.quality));
    if(item.source){
     const key=seriesKey({source:item.source,signal:signal.id});
     const toggle=dashboardCardToggle(values,key,item.name+' · '+title);
     if(key===focusedCard)focusTarget=toggle;
    }
   }
   renderClimateBindings(values,item,registry);
   continue;
  }
  const value=(field,unit)=>row(values,uiSignal('climate.'+field),sensorValue(item[field],unit));
  value('air_vpd_kpa','kPa');
  value('dew_point_c','C');
  value('absolute_humidity_g_m3','g/m³');
  value('wet_bulb_estimated_c','C');
  value('saturation_vapor_pressure_kpa','kPa');
  value('vapor_pressure_kpa','kPa');
  if(item.margin)value('dew_point_margin_k','K');
  if(item.comparison_reference_id){
   value('temperature_difference_k','K');
   value('humidity_difference_pp','pp');
  }
  if(item.drying_potential){
   const basis=uiText(item.drying_potential.pressure_mode==='standard'?'pressureEstimated':'pressureMeasured');
   row(values,uiSignal('climate.drying_potential_g_kg')+' ('+basis+')',sensorValue(item.drying_potential_g_kg,'g/kg'));
  }
  if(item.co2_comparison)value('co2_difference_ppm','ppm');
  if(item.leaf_vpd)row(values,uiSignal(leafSignal(item.leaf_vpd)),sensorValue(item.leaf_vpd_kpa,'kPa'));
  renderClimateBindings(values,item,registry);
 }
 focusTarget?.focus({preventScroll:true});
}
function renderNamedClimate(registry){
 renderNamedClimateList(registry);
 if(!registry)return;
 if(namedClimateDraft&&currentNamedDraft()){
  const temp=el('namedClimateTemperature'),humidity=el('namedClimateHumidity');
  climateSourceOptions(temp,'climate.temperature_c',temp.value);
  climateSourceOptions(humidity,'climate.humidity_pct',humidity.value);
  const surface=el('namedMarginSurface');
  climateSourceOptions(surface,'climate.temperature_c',surface.value);
  const dewPoint=el('namedMarginDewPoint'),reference=el('namedComparisonReference');
  namedClimateOptions(dewPoint,uiText('vDewSource'),dewPoint.value);
  const leafAir=el('namedLeafAir');
  namedClimateOptions(leafAir,uiText('vLocalAir'),leafAir.value);
  namedClimateOptions(reference,uiText('vNone'),reference.value);
  const dryLocal=el('namedDryingLocal'),dryReference=el('namedDryingReference');
  climateSourceOptions(dryLocal,'climate.pressure_hpa',dryLocal.value);
  climateSourceOptions(dryReference,'climate.pressure_hpa',dryReference.value);
  updateNamedDryingInputs();
  const co2Source=el('namedCo2Source'),co2Reference=el('namedCo2Reference');
  climateSourceOptions(co2Source,'climate.co2_ppm',co2Source.value);
  climateSourceOptions(co2Reference,'climate.co2_ppm',co2Reference.value);
  updateNamedCo2Inputs();
  const leaf=el('namedLeafSource');
  climateSourceOptions(leaf,'climate.temperature_c',leaf.value);
 }
}
async function repairFanPolicy(fan){
 const button=el('repairFanPolicy'+fan);
 if(button.hidden||button.disabled)return;
 const boot_session_id=state.boot_session_id;
 if(confirm(systemText('confirmFan').replace('{n}',fan)))
  await send({cmd:'repair_fan_policy',confirm:true,fan,boot_session_id});
}
function canResetEquipment(){
 return connected&&!busy&&!pendingEquipment&&!equipmentSaving&&!equipmentDirty&&!wizard&&confirmedPause(state)&&
  state.equipment_settings_ok===true&&state.boot_session_id&&isUint32(state.equipment_revision)&&
  equipmentRevision===state.equipment_revision&&state.equipment_revision<4294967295&&
  (state.equipment?.length||state.fan_ports?.some(f=>f.enabled||f.automation?.rules?.length||f.plan?.enabled));
}
async function resetEquipment(){
 if(!canResetEquipment())return;
 const {boot_session_id,equipment_revision:expected_revision}=state;
 if(!confirm(uiText('resetDevicesConfirm')))return;
 const saved=await send({cmd:'reset_equipment',boot_session_id,expected_revision,confirm:true});
 if(!saved&&!lastCommandUncertain)await refresh();
 if(saved&&connected&&state.boot_session_id===boot_session_id&&state.equipment_revision===expected_revision+1&&
    !state.equipment.length&&!state.fan_ports.some(f=>f.enabled)&&confirmedPause(state))
  uiNote('message','resetDevicesDone');
}
async function resetTargets(){
 if(el('resetTargets').disabled)return;
 const expected_targets={temperature_c:state.targets.temperature_c,humidity_pct:state.targets.humidity_pct};
 const boot_session_id=state.boot_session_id;
 if(confirm(uiText('resetTargetsConfirm')))
  await send({cmd:'reset_climate_targets',confirm:true,boot_session_id,expected_targets});
}
async function repairPumpBudget(){
 if(el('pumpBudgetRepair').disabled)return;
 const revision=state.equipment_revision;
 if(!confirm(uiText('cmdPumpAsk')))return;
 await send({cmd:'repair_pump_budget',confirm:true,boot_session_id:state.boot_session_id,expected_revision:revision});
}
let otaWatch=null,otaWatchMessage='';
function showOtaWatchMessage(key){
 otaWatchMessage=key;
 const note=el('otaWatchStatus'),bar=el('otaBytes');
 if(key!=='watchProgress'){note.textContent=key?bootText(key):'';return;}
 const {locale,of}=eventLanguages[bootLanguage];
 note.textContent=bar.value.toLocaleString(locale)+of+bar.max.toLocaleString(locale)+bootText('written')+'.'+
  (bar.value===bar.max?' '+bootText('watchChecking'):'');
}
function showBootMessage(key){
 const text=document.createElement('span');
 text.dataset.bootMessage=key;
 text.lang=bootLanguage;
 text.textContent=bootText(key);
 el('message').replaceChildren(text);
}
function renderOtaLanguage(){
 const form=el('otaHostnamePanel');
 form.lang=bootLanguage;
 form.querySelector('summary').textContent=bootText('prefixTitle');
 el('otaPrefixLabel').textContent=bootText('prefixLabel');
 el('otaPrefixHelp').textContent=bootText('prefixHelp');
 el('otaPrefixFault').textContent=bootText('prefixFault');
 el('saveOtaPrefix').textContent=bootText('prefixSave');
 const message=el('message').querySelector('[data-boot-message]');
 if(message)showBootMessage(message.dataset.bootMessage);
 const panel=el('otaWatchPanel');
 panel.lang=bootLanguage;
 panel.querySelector('summary').textContent=bootText('watchTitle');
 panel.querySelector('.sub').textContent=bootText('watchHelp');
 el('otaBytes').setAttribute('aria-label',bootText('watchBytes'));
 showOtaWatchMessage(otaWatchMessage);
 gateOtaWatch();
}
function gateOtaWatch(){
 const available=state?.ota_ready===true&&typeof state.boot_session_id==='string'&&/^[0-9a-f]{16}$/.test(state.boot_session_id);
 el('otaWatchPanel').hidden=!available&&!otaWatch&&!el('otaWatchStatus').textContent;
 el('otaWatch').disabled=!otaWatch&&(!available||!connected||coreChanged||!controlCore);
 el('otaWatch').textContent=bootText(otaWatch?'watchStop':'watchStart');
}
async function toggleOtaWatch(){
 if(otaWatch){otaWatch.abort();return;}
 if(el('otaWatch').disabled)return;
 const watch=otaWatch=new AbortController(),boot=state.boot_session_id;
 const bar=el('otaBytes');
 bar.hidden=true;showOtaWatchMessage('watchConnecting');gateOtaWatch();
 let expired=false,ready=false,received=0,total=0,written=0;
 const timer=setTimeout(()=>{expired=true;watch.abort();},125000);
 try{
  const response=await fetch('/api/v1/ota/progress',{cache:'no-store',redirect:'error',signal:watch.signal,
   headers:{'X-GROVA-Core':controlCore}});
  if(response.status===503){showOtaWatchMessage('watchBusy');return;}
  if(!response.ok||response.headers.get('Content-Type')!=='application/x-ndjson')throw Error();
  const reader=response.body.getReader(),decoder=new TextDecoder('utf-8',{fatal:true});
  let buffer='';
  while(true){
   const chunk=await reader.read();
   if(chunk.done||watch.signal.aborted||state?.boot_session_id!==boot||coreChanged)throw Error();
   received+=chunk.value.length;
   if(received>2048)throw Error();
   buffer+=decoder.decode(chunk.value,{stream:true});
   const lines=buffer.split('\n');buffer=lines.pop();
   for(const [index,line] of lines.entries()){
    const event=JSON.parse(line);
    // Flat records contain only fixed names, states, the boot ID and byte counts.
    // JSON.parse alone silently keeps the last value of a repeated key.
    const fields=ready?3:2;
    if(!event||Object.keys(event).length!==fields||line.split(':').length!==fields+1)throw Error();
    if(!ready){
     if(event.state!=='ready'||event.boot!==boot)throw Error();
     ready=true;showOtaWatchMessage('watchWaiting');continue;
    }
    if(event.state==='failed'||event.state==='finished'){
     if(index!==lines.length-1||buffer)throw Error();
     if(event.state==='failed'&&!total&&event.written===0&&event.total===0){
      showOtaWatchMessage('watchFailed');return;
     }
    }
    if(!Number.isSafeInteger(event.written)||event.written<written||!Number.isSafeInteger(event.total)||
       event.total<=0||event.total>16777216||event.written>event.total||(total&&event.total!==total))throw Error();
    if(event.state==='failed'&&total){showOtaWatchMessage('watchFailed');return;}
    if(event.state==='finished'){
     if(!total||written!==total||event.written!==total)throw Error();
     showOtaWatchMessage('watchFinished');return;
    }
    if(event.state!=='progress'||(!total&&event.written!==0)||
       (total&&Math.floor(event.written*10/total)<=Math.floor(written*10/total)))throw Error();
    written=event.written;total=event.total;
    bar.max=total;bar.value=written;bar.hidden=false;
    showOtaWatchMessage('watchProgress');
   }
  }
 }catch{
  showOtaWatchMessage(watch.signal.aborted&&!expired?'watchStopped':'watchInterrupted');
 }finally{
  clearTimeout(timer);watch.abort();otaWatch=null;gateOtaWatch();
 }
}
function gateControls(){
 wizardNotice();
 renderPanelGuide();
 syncPidPreview();
 gatePhaseClock();
 gateUsageMeters();
 gateSettingReview();
 gateHistoryRetention();
 gateOtaWatch();
 gateMqttRestore();
 gateSensorReferences();
 el('resetEquipment').disabled=!canResetEquipment();
 el('resetTargets').disabled=!connected||busy||!confirmedPause(state)||!state?.boot_session_id||
  !Number.isFinite(state?.targets?.temperature_c)||!Number.isFinite(state?.targets?.humidity_pct);
 let fanFault=false;
 for(const fan of [1,2]){
  const button=el('repairFanPolicy'+fan);
  button.hidden=state?.settings_checks?.fan!==false||state?.fan_policy_checks?.['FAN'+fan]!==false;
  button.disabled=button.hidden||!connected||busy||state?.rest_mode?.enabled!==true||!state?.boot_session_id;
  if(!button.hidden)fanFault=true;
 }
 el('fanPolicyRepair').hidden=!fanFault;
 const hostnameAvailable=typeof state?.ota_hostname_prefix==='string';
 el('otaHostnamePanel').hidden=!hostnameAvailable;
 el('otaPrefixFault').hidden=state?.ota_hostname_settings_ok!==false;
 el('saveOtaPrefix').disabled=!hostnameAvailable||!connected||busy||!confirmedPause(state);
 const repair=state?.pump_budget_repair_needed===true;
 el('pumpBudgetRepairPanel').hidden=!repair;
 el('pumpBudgetRepair').disabled=!repair||!connected||busy||!confirmedPause(state)||!state?.boot_session_id||
  state.time_synced!==true||!isUint32(state.equipment_revision);
 el('downloadDiagnostics').disabled=!connected||!state;gateClimateInputs();gateNamedClimate();gateVirtualBackup();const locked=!connected||!state||state.rest_mode.enabled;document.querySelectorAll('[data-energize="1"]').forEach(b=>{const o=state?.outputs.find(o=>o.id===b.dataset.output),e=state?.equipment.find(e=>e.id===b.dataset.device);b.disabled=locked||!state?.outputs_ready||!!(b.dataset.fan&&(!state?.equipment_settings_ok||!state.boot_session_id||!isUint32(state.equipment_revision)||!state.fan_ports?.[Number(b.dataset.fan)-1]?.enabled))||!!(b.dataset.output&&(!o?.ready||o.assigned))||!!(b.dataset.device&&(!state.equipment_settings_ok||!state.boot_session_id||!isUint32(state.equipment_revision)||e?.startup_remaining_ms>0||(e?.profile==='light_pwm_12v'&&(!state.healthy||e.reason==='OUTPUT_INIT'))));});document.querySelectorAll('[data-output]').forEach(b=>{const o=state?.outputs.find(o=>o.id===b.dataset.output);if(!connected||o?.assigned)b.disabled=true;else if(b.dataset.energize!=='1')b.disabled=false;});const conflict=equipmentConflict(state);el('saveEquipment').disabled=!connected||!state?.settings_ok||busy||!!pendingEquipment||conflict;if(el('portEditorFields'))el('portEditorFields').disabled=!connected||busy||!!pendingEquipment;el('discardEquipment').disabled=busy||!!pendingEquipment||!connected;if(conflict&&equipmentDirty&&!pendingEquipment)uiNote('assignmentHelp','edOther');el('rest').disabled=coreChanged||!connected||busy||equipmentSaving||!!pendingEquipment||(confirmedPause(state)&&(!state.settings_ok||!state.outputs_ready));
 if(!canOperate)el('rest').disabled=true;
 if(!canConfigure)el('pumpBudgetRepair').disabled=true;
 const resumeDialog=el('resumeDialog');
 gateDashboardLayout();
 const resumeBootChanged=resumeDialog.open&&resumeDialog.dataset.bootSession!==(state?.boot_session_id||'');
 const resumeChanged=resumeDialog.open&&resumeDialog.dataset.revision!==String(state?.equipment_revision);
 const pauseSaveFailed=state?.pause_save_failed===true;
 el('confirmResume').disabled=el('rest').disabled||!confirmedPause(state)||resumeBootChanged||resumeChanged;
 if(resumeDialog.open&&coreChanged)setResumeNote('blocked');
 else if(resumeDialog.open&&!connected)setResumeNote('unknown');
 else if(pauseSaveFailed)setResumeNote('resave');
 else if(resumeDialog.open&&!confirmedPause(state))setResumeNote('review');
 else if(resumeBootChanged)setResumeNote('reboot');
 else if(resumeChanged)setResumeNote('changed');
 else if(resumeDialog.open&&connected)updateResumeDialog();
 document.querySelectorAll('[data-add-device]').forEach(b=>b.disabled=!connected||busy||equipmentSaving||!!pendingEquipment||!state?.settings_ok||!state?.equipment_settings_ok||coreChanged);
 el('bulkEquipment').disabled=!connected||busy||equipmentSaving||!!pendingEquipment;
 el('wizardNext').disabled=!connected||!state?.settings_ok||busy||equipmentSaving||!!pendingEquipment||conflict;
 if(wizard?.step==='port'&&connected){
  const choices=el('wizardPorts');
  if(choices.dataset.available!==portChoiceSignature(matchingPorts())){
   choices.replaceChildren();renderWizardChoices(choices);
  }
 }
 for(const choice of el('wizardPorts').querySelectorAll('button'))choice.disabled=!connected||conflict||busy||coreChanged;
 for(const id of ['wizardBack','wizardCancel','wizardRemove'])el(id).disabled=busy||equipmentSaving||!!pendingEquipment;
 if(wizard&&conflict&&!pendingEquipment)uiNote('wizardError','edConflict');el('rtcToggle').disabled=!connected;el('saveDisplay').disabled=!connected||busy;el('exportConfiguration').disabled=!connected||busy;el('backupFile').disabled=busy||!!pendingEquipment;
 const backupCurrent=currentRestoreContext(equipmentBackupContext);
 if(connected&&backupDraft&&!backupCurrent)uiNote('backupPreview','restoreStale');
 invalidateRestoreCheck('equipment');
 el('checkEquipmentBackup').disabled=busy||!!pendingEquipment||!backupDraft||!backupCurrent||restoreCheckPending.equipment;
 el('restoreConfiguration').disabled=el('checkEquipmentBackup').disabled||blockedRestores.has(backupDraft);
 const zoneOptions=state?.schedule_timezones||[],zoneSelect=el('scheduleZone');
 el('timezoneControls').hidden=!zoneOptions.length;
 const zoneSignature=JSON.stringify([zoneOptions,state?.schedule_timezone]);
 if(zoneSelect.dataset.signature!==zoneSignature){
  zoneSelect.replaceChildren(...zoneOptions.map(zone=>new Option(zone,zone)));
  zoneSelect.value=state?.schedule_timezone||'';
  zoneSelect.dataset.signature=zoneSignature;
 }
 zoneSelect.disabled=!connected||busy||!zoneOptions.length||state?.rest_mode?.enabled!==true;
 el('saveZone').disabled=zoneSelect.disabled||!/^[0-9a-f]{16}$/.test(state?.boot_session_id||'');
 const manualClockAvailable=connected&&state?.manual_time_available===true;
 el('manualClock').hidden=!manualClockAvailable;
 el('manualClock').disabled=!manualClockAvailable||busy||state?.rest_mode?.enabled!==true||
  !/^[0-9a-f]{16}$/.test(state?.boot_session_id||'');
 const hardwareClockAvailable=manualClockAvailable&&state?.manual_time_rtc_available===true;
 el('manualRtcOption').hidden=!hardwareClockAvailable;
 el('manualRtcWrite').disabled=!hardwareClockAvailable||el('manualClock').disabled;
 if(!hardwareClockAvailable)el('manualRtcWrite').checked=false;
 el('manualClockHint').hidden=!manualClockAvailable||state?.rest_mode?.enabled!==false;
 updateOnboarding();
}
async function refresh(){if(statusBusy)return false;statusBusy=true;
 // A poll already in flight when the POST finishes cannot verify its result.
 const equipmentSave=pendingEquipment?.acknowledged||pendingEquipment?.uncertain?pendingEquipment:null;
 const profileSave=pendingProfileSave;
 const visibilityEpoch=statusVisibilityEpoch,requestWarningEpoch=warningEpoch;
 const commandEpoch=uncertainCommandEpoch;
 try{
 const wasConnected=connected;
 const {response:r,data:d}=await apiRequest('/api/v1/status?compression=deflate',{cache:'no-store'});
 if(visibilityEpoch!==statusVisibilityEpoch||commandEpoch!==uncertainCommandEpoch)return false;
 if(!r.ok)throw Error('Status nicht erreichbar');
 if(typeof d?.cube_id!=='string'||!d.cube_id)throw Error('Controllerkennung fehlt');
 updateAccess(r.headers.get('X-GROVA-Role'));
 if(!controlCore)controlCore=d.cube_id;
 else if(controlCore!==d.cube_id)blockChangedCore(d.cube_id);
 const restarted=state&&(state.cube_id!==d.cube_id||d.uptime_s<state.uptime_s||
  (state.boot_session_id&&d.boot_session_id&&state.boot_session_id!==d.boot_session_id));
 if(restarted){
  if(otaWatch)otaWatch.abort();
  el('resetScope').value='';selectResetScope();
  clearRedundancyResult();
  clearSensorReferences();
  seenOverviewSignals.clear();
  rememberedPhysicalSensors.clear();
  ++historySession;
  clearPeriodHistory('');
  openDiagnoses.clear();
  clearHistoryRecipe();
  historyData=null;historyFetchedAt=null;historyPointUptime=null;
  el('trendLiveJson').disabled=true;
  clearClimateScore();syncClimateScore();
  trendAggregate=null;trendAggregateCatalog=null;++trendAggregateRequest;
  trendAggregateBusy=false;trendAggregateAt=-Infinity;
  if(state.cube_id!==d.cube_id){el('trendSeries').replaceChildren();el('trendCompare').value='';el('trendOutput').value='';}
  refreshHistoryComparison();
  historyReceivedAt=null;chartStatusText('restarted');
  drawHistory();refreshHistorySummary();
 }
 if(state?.cube_id!==d.cube_id){
  loadRedundancy(d.cube_id);
  loadHistoryTargets(d.cube_id);
  loadDashboardCards(d.cube_id);
 }
 const historyEventsChanged=el('eventHistory').open&&['overview','history'].includes(currentView)&&
  (state?.schedule_timezone!==d.schedule_timezone||JSON.stringify(state?.event_log)!==JSON.stringify(d.event_log));
 const historyConfigChanged=state?.equipment_revision!==d.equipment_revision||
  state?.equipment_settings_ok!==d.equipment_settings_ok;
 if(restarted||state?.cube_id!==d.cube_id||(d.ota_hostname_settings_ok!==false&&state?.ota_hostname_prefix!==d.ota_hostname_prefix))
  el('otaPrefix').value=d.ota_hostname_prefix||'';
 state=d;connected=true;setupStatus(requestWarningEpoch===warningEpoch);
 refreshProfileBindingStatus?.();el('signalConnectionNotice').hidden=true;el('sensorConnectionNotice').hidden=true;if(!initialized){buildControls(d);initialized=true;}
 if(el('mqttInputs').open)renderMqttInputs();
 if(restarted||!wasConnected)checkSavedSerials();
 syncClimateScore();
 if(profileSave&&profileSave===pendingProfileSave){
  pendingProfileSave=null;
  profileSave(d);
 }
 el('controllerName').textContent=d.cube_id;
 renderOperationStatus('online');

 renderOverviewMemory(d);
 renderSensors(d);renderVirtualClimate(d.virtual_climate);renderNamedClimate(d.virtual_sensors);renderEquipment(d);refreshSensorOptions();settleEquipment(d,equipmentSave);updateControllerMap();
 renderOutputReadings(d);
 renderFans(d);updateDeviceSummaries(d);
 if(requestWarningEpoch===warningEpoch)renderWarnings(d,true);
 renderEvents(d);
 renderConnectionSettings(d);
 systemDiagnosticsDirty=true;renderSystemDiagnostics();gateControls();
 if(['overview','history'].includes(currentView)){
  if(!wasConnected||restarted)refreshHistory();
  else{
   if(historyConfigChanged||historyEventsChanged)drawHistory();
   if(historyConfigChanged)refreshHistorySummary();
  }
 }
 }catch(e){
  if(visibilityEpoch===statusVisibilityEpoch&&commandEpoch===uncertainCommandEpoch)showOffline();
  return false;
 }finally{
  statusBusy=false;
  if(visibilityEpoch!==statusVisibilityEpoch&&!document.hidden)refresh();
 }}
let systemDiagnosticsDirty=true;
const systemCaptions={
 board:['Board-ID','Board ID'],
 unknown:['Unbekannt','Unknown'],
 readyLan:['Bereit im Heimnetz','Ready on home network'],
 notReady:['Nicht bereit','Not ready'],
 software:['Softwarestatus','Software status'],
 drivers:['Ausgangstreiber','Output drivers'],
 ready:['Bereit','Ready'],
 initFailed:['Initialisierung fehlgeschlagen','Initialization failed'],
 timeSource:['Zeitquelle','Time source'],
 backup:['Batterieumschaltung','Battery switchover'],
 configured:['Konfiguriert','Configured'],
 notConfigured:['Nicht konfiguriert','Not configured'],
 mux:['I²C-Multiplexer','I²C multiplexer'],
 detected:['Erkannt','Detected'],
 notDetected:['Nicht erkannt','Not detected'],
 scan:['I²C-Root-Scan','I²C root scan'],
 scanPending:['Erster Durchlauf ausstehend','First scan pending'],
 lastScan:['Letzter I²C-Root-Scan','Last I²C root scan'],
 scanErrors:['I²C-Scanfehler (Isolation / Übertragung)','I²C scan errors (isolation / transport)'],
 memory:['Speicher','Memory'],
 settingsFault:['Konfiguration nicht verfügbar','Configuration unavailable'],
 connected:['Verbunden','Connected'],
 disabled:['Deaktiviert','Disabled'],
 resolving:['Broker-Adresse wird ermittelt','Resolving broker address'],
 tcpConnect:['TCP-Verbindung wird aufgebaut','Connecting via TCP'],
 tlsClock:['Warte auf gültige Uhrzeit für TLS','Waiting for a valid clock for TLS'],
 tlsCheck:['TLS-Verbindung wird geprüft','Checking TLS connection'],
 brokerWait:['Warte auf Broker-Antwort','Waiting for broker response'],
 retry:['Getrennt · Neuer Versuch frühestens in ','Disconnected · Next attempt in at least '],
 disconnected:['Getrennt','Disconnected'],
 tlsInit:['TLS konnte nicht initialisiert werden','TLS initialization failed'],
 tlsTimeout:['Zeitlimit beim TLS-Aufbau','TLS connection timed out'],
 tlsFailed:['TLS-Aushandlung fehlgeschlagen','TLS handshake failed'],
 certTrust:['Zertifikatskette nicht vertrauenswürdig','Untrusted certificate chain'],
 certName:['Brokername passt nicht zum Zertifikat','Broker name does not match certificate'],
 certExpired:['Zertifikat abgelaufen','Certificate expired'],
 certFuture:['Zertifikat noch nicht gültig','Certificate not yet valid'],
 tlsError:['Letzter TLS-Fehler','Last TLS error'],
 mqttAttempt:['MQTT-Verbindungsversuch','MQTT connection attempt'],
 mqttReply:['MQTT-Broker-Antwort','MQTT broker response'],
 lastMax:[' (zuletzt / Maximum)',' (latest / maximum)'],
 dns:['MQTT-Adressauflösung (zuletzt / Maximum)','MQTT address lookup (latest / maximum)'],
 tcp:['MQTT-TCP-Aufbau (zuletzt / Maximum)','MQTT TCP connection (latest / maximum)'],
 tls:['MQTT-TLS-Aufbau (zuletzt / Maximum)','MQTT TLS handshake (latest / maximum)'],
 tcpErrors:['MQTT-TCP-Fehler','MQTT TCP failures'],
 mqttStack:['Kleinster freier Stack beim MQTT-Aufbau','Minimum free stack during MQTT connection'],
 transport:['MQTT-Transportfehler (Auflösung / Empfang / Versand)','MQTT transport failures (lookup / receive / send)'],
 mqttRejected:['Abgewiesene MQTT-Empfangspakete','Rejected incoming MQTT packets'],
 sessions:['Aufgebaute MQTT-Sitzungen seit Start','MQTT sessions since boot'],
 httpSlots:['HTTP-Empfang · belegt / gesamt','HTTP input · active / total'],
 including:[' · davon ',' · including '],
 psram:[' im PSRAM',' in PSRAM'],
 httpDone:['HTTP-Empfang · vollständig / abgelehnt','HTTP input · complete / rejected'],
 httpErrors:['HTTP-Empfang · Zeitlimit / Abbruch / Fehler','HTTP input · timeout / disconnect / error'],
 httpTiming:['HTTP-Empfang · längster Schritt / längste Empfangsdauer','HTTP input · longest step / longest receive time'],
 httpIncomplete:['Unvollständige HTTP-Statussendungen seit Start','Incomplete HTTP status responses since boot'],
 header:['HTTP-Kopf','HTTP header'],
 body:['Antwortinhalt','Response body'],
 httpLast:['Letzter unvollständiger HTTP-Statusversand','Last incomplete HTTP status response'],
 of:[' von ',' of '],
 socketBytes:[' Byte an den Socket übergeben',' bytes passed to the socket'],
 httpOthers:['Unvollständige HTTP-Sendungen seit Start (Verlauf / Vorschau / Export)','Incomplete HTTP responses since boot (history / preview / export)'],
 mqttStatus:['MQTT-Status','MQTT status'],
 mqttSignal:['MQTT-Signal','MQTT signal'],
 build:['aufbau (zuletzt / Maximum)',' build (latest / maximum)'],
 send:['versand (zuletzt / Maximum)',' send (latest / maximum)'],
 failures:['fehler (Aufbau / Größe / Versand)',' failures (build / size / send)'],
 compact:['Kompakte MQTT-Statussendungen','Compact MQTT status messages'],
 published:['Erfolgreiche MQTT-Sendungen (Status / virtuelle Signale)','Successful MQTT sends (status / virtual signals)'],
 physical:['Physische Sensoren','Physical sensors'],
 measuring:[' messbereit',' ready'],
 virtual:['Virtuelle Sensoren','Virtual sensors'],
 countConfigured:[' konfiguriert',' configured'],
 missingVirtual:['Fehlende virtuelle Regelquellen','Missing virtual rule inputs'],
 badPhysical:['Ungültige physische Regelquellen','Invalid physical rule inputs'],
 sources:['Regelquellen','Rule inputs'],
 valid:[' gültig · ',' valid · '],
 unavailable:[' nicht nutzbar · ',' unavailable · '],
 pending:[' ohne Prüfergebnis',' pending evaluation'],
 settings:['Konfiguration prüfen','Check configuration'],
 equipment:['Gerätespeicher','Equipment storage'],
 optional:['Optionale Einstellungen prüfen','Check optional settings'],
 uptime:['Betriebszeit','Uptime'],
 loop:['Hauptschleife (zuletzt / Maximum)','Main loop (latest / maximum)'],
 peak:['Längster einzelner Schritt','Longest single step'],
 heapBlock:['Größter freier Heap-Block','Largest free heap block'],
 minHeap:['Niedrigster freier Heap seit Start','Minimum free heap since boot'],
 tasks:['FreeRTOS-Tasks','FreeRTOS tasks'],
 stack:['Kleinster freier Stack der Hauptschleife','Minimum free main loop stack'],
 minPsram:['Niedrigster freier PSRAM seit Start','Minimum free PSRAM since boot'],
 psramBlock:['Größter freier PSRAM-Block','Largest free PSRAM block'],
 signal:['WLAN-Signalstärke','Wi-Fi signal strength'],
 freeHeap:['Freier interner Heap','Free internal heap'],
 freePsram:['Freier PSRAM','Free PSRAM'],
 scanAge:['Vor {age}','{age} ago'],
 noValue:['Kein gültiger Messwert','No valid reading'],
 stage_wifi_ota:['WLAN und OTA','Wi-Fi and OTA'],
 stage_sensors:['Sensoren','Sensors'],
 stage_clock:['Uhrzeit','Clock'],
 stage_display_input:['Anzeige und Eingabe','Display and input'],
 stage_web:['Webserver','Web server'],
 stage_serial:['USB-Seriell','USB serial'],
 stage_mqtt:['MQTT','MQTT'],
 stage_control:['Regelung','Control'],
 mux_unknown:['Buszustand ungeklärt','Bus state unknown'],
 mux_absent:['Direktbus','Direct bus'],
 mux_isolation_required:['Isolation erforderlich','Isolation required'],
 mux_available:['Erkannt','Detected'],
 write_no_socket:['Kein Socket','No socket'],
 write_deadline:['Zeitlimit erreicht','Deadline reached'],
 write_zero_write:['Socket nahm keine Daten an','Socket did not accept data'],
 write_socket_error:['Socketfehler','Socket error'],
 summary:['Diagnose & Ausgangstests','Diagnostics and output tests'],
 download:['Diagnose herunterladen','Download diagnostics'],
 raw:['Sensor-Rohdaten','Raw sensor data'],
 repair:['Die gespeicherten Lüftereinstellungen konnten nicht geladen werden. Pausiere den Betrieb, um den betroffenen Lüfter auf Werkseinstellungen zurückzusetzen.','Could not load saved fan settings. Pause operation to reset the affected fan to factory defaults.'],
 confirmFan:['Lüfter {n} auf Werkseinstellungen zurücksetzen? Der Betrieb bleibt pausiert.','Reset fan {n} to factory defaults? Operation will remain paused.'],
 testTitle:['Freie Ausgänge testen','Test unassigned outputs'],
 testNote:['Nur ohne schutzbedürftige Last testen. Zugeordnete Anschlüsse sind gesperrt. 0–10 V sind Sollwerte, keine Spannungsmessung.',
  'Disconnect sensitive loads before testing. Assigned ports are locked. The 0–10 V values are setpoints. Actual voltage is not measured.'],
 on:['Ein','On'],off:['Aus','Off'],assigned:['Zugeordnet','Assigned'],free:['Frei','Unassigned'],
 setpoint:['{v} V Soll','{v} V setpoint'],voltage:['Sollspannung / V','Voltage setpoint / V'],
 applyVoltage:['Spannung setzen','Set voltage'],
 resetFan:['Lüfter {n} zurücksetzen','Reset fan {n}']
};
function systemText(key,lang=bootLanguage){
 return localizedCaption(systemCaptions,key,lang);
}
function renderSystemLanguage(){
 const tests=el('outputTests');
 tests.lang=bootLanguage;
 tests.querySelector('summary').textContent=systemText('testTitle');
 tests.querySelector('.notice').textContent=systemText('testNote');
 for(const node of tests.querySelectorAll('[data-caption]'))node.textContent=systemText(node.dataset.caption);
 renderOutputReadings(state);
 for(const [id,key] of [['diagnosticsTitle','summary'],['downloadDiagnostics','download'],['rawSensorsTitle','raw'],['fanRepairNote','repair']]){
  el(id).lang=bootLanguage;
  el(id).textContent=systemText(key);
 }
 for(const fan of [1,2]){
  const button=el('repairFanPolicy'+fan);
  button.lang=bootLanguage;
  button.textContent=systemText('resetFan').replace('{n}',fan);
 }
 systemDiagnosticsDirty=true;
 renderSystemDiagnostics();
}
function renderSystemDiagnostics(){
 if(!state||!systemDiagnosticsDirty||currentView!=='settings'||el('system').closest('details:not([open])'))return;
 const d=state,t=systemText,locale=eventLanguages[bootLanguage].locale;
 const n=v=>isUint32(v)?v.toLocaleString(locale):'—';
 const metric=(v,unit)=>v==null?t('noValue'):Number(v).toLocaleString(locale,{maximumFractionDigits:2})+' '+unit;
 el('system').lang=bootLanguage;
 el('system').replaceChildren();
 row(el('system'),t('board'),d.cube_id);
 row(el('system'),'Firmware',d.firmware_version||t('unknown'));
 row(el('system'),'Build',(d.firmware_build_date||'')+' '+(d.firmware_build_time||''));
 row(el('system'),'OTA',d.ota_ready?t('readyLan'):t('notReady'));
 row(el('system'),t('software'),d.warning);
 row(el('system'),t('drivers'),d.outputs_ready?t('ready'):t('initFailed'));
 row(el('system'),t('timeSource'),d.time_source);
 row(el('system'),t('backup'),d.rtc.backup_configured?t('configured'):t('notConfigured'));
 const scan=i2cRootDiagnostics(d.i2c_root_scan);
 row(el('system'),t('mux'),scan?.mux_state?t('mux_'+scan.mux_state):d.mux_present?t('detected'):t('notDetected'));
 if(scan?.completed_count===0)row(el('system'),t('scan'),t('scanPending'));
 else if(Number.isFinite(scan?.inventory_age_ms))row(el('system'),t('lastScan'),
  t('scanAge').replace('{age}',metric(scan.inventory_age_ms/1000,'s')));
 if(scan?.scope_failure_count>0||scan?.transport_failure_count>0){
  row(el('system'),t('scanErrors'),
   (n(scan.scope_failure_count))+' / '+(n(scan.transport_failure_count)));
 }
 row(el('system'),t('memory'),Math.round(d.flash_bytes/1048576)+' MB Flash / '+Math.round(d.psram_bytes/1048576)+' MB PSRAM');
 const mqttTransport=mqttTransportDiagnostics(d.mqtt);
 const mqttStatus=d.mqtt?.settings_ok===false?t('settingsFault'):
  d.mqtt_connected?t('connected'):d.mqtt?.configured===false?t('disabled'):
  mqttTransport?.broker_lookup_pending?t('resolving'):
  mqttTransport?.tcp_connect_pending?t('tcpConnect'):
  d.mqtt?.tls&&d.mqtt.tls_clock_ready===false?t('tlsClock'):
  d.mqtt?.tls_handshake_pending?t('tlsCheck'):
  mqttTransport?.broker_handshake_pending?t('brokerWait'):
  mqttTransport?.retry_remaining_ms>0?t('retry')+n(Math.ceil(mqttTransport.retry_remaining_ms/1000))+' s':t('disconnected');
 row(el('system'),'MQTT',mqttStatus);
 const tlsErrors={SETUP:t('tlsInit'),TIMEOUT:t('tlsTimeout'),
  HANDSHAKE:t('tlsFailed'),CERTIFICATE_TRUST:t('certTrust'),
  HOSTNAME_MISMATCH:t('certName'),CERTIFICATE_EXPIRED:t('certExpired'),
  CERTIFICATE_NOT_YET_VALID:t('certFuture')};
 if(d.mqtt?.tls&&Object.hasOwn(tlsErrors,d.mqtt.tls_last_error))row(el('system'),t('tlsError'),tlsErrors[d.mqtt.tls_last_error]);
 const mqttTiming=mqttConnectTiming(d.mqtt);
 if(mqttTiming){
  const label=mqttTransport?.max_tcp_connect_ms===undefined?t('mqttAttempt'):t('mqttReply');
  row(el('system'),label+t('lastMax'),
   metric(mqttTiming.last_connect_ms,'ms')+' / '+metric(mqttTiming.max_connect_ms,'ms'));
 }
 if(mqttTransport?.max_broker_lookup_ms!==undefined){
  row(el('system'),t('dns'),
   metric(mqttTransport.last_broker_lookup_ms,'ms')+' / '+metric(mqttTransport.max_broker_lookup_ms,'ms'));
 }
 if(mqttTransport?.max_tcp_connect_ms!==undefined){
  row(el('system'),t('tcp'),
   metric(mqttTransport.last_tcp_connect_ms,'ms')+' / '+metric(mqttTransport.max_tcp_connect_ms,'ms'));
 }
 if(mqttTransport?.max_tls_handshake_ms!==undefined){
  row(el('system'),t('tls'),
   metric(mqttTransport.last_tls_handshake_ms,'ms')+' / '+metric(mqttTransport.max_tls_handshake_ms,'ms'));
 }
 if(mqttTransport?.tcp_connect_failures>0)row(el('system'),t('tcpErrors'),n(mqttTransport.tcp_connect_failures));
 if(mqttTransport?.minimum_free_mqtt_connect_stack!==undefined){
  row(el('system'),t('mqttStack'),metric(mqttTransport.minimum_free_mqtt_connect_stack,'B'));
 }
 const transportFailures=mqttTransportFailureKeys.map(key=>mqttTransport?.[key]);
 if(transportFailures.some(value=>value>0)){
  row(el('system'),t('transport'),
   transportFailures.map(n).join(' / '));
 }
 if(mqttTransport?.receive_frame_disconnects>0){
  row(el('system'),t('mqttRejected'),n(mqttTransport.receive_frame_disconnects));
 }
 if(mqttTransport?.session_count>0)row(el('system'),t('sessions'),n(mqttTransport.session_count));
 const incoming=httpInputDiagnostics(d.http_input);
 if(incoming){
  row(el('system'),t('httpSlots'),n(incoming.active)+' / '+n(incoming.slots)+t('including')+n(incoming.external_slots)+t('psram'));
  row(el('system'),t('httpDone'),n(incoming.complete)+' / '+n(incoming.rejected));
  row(el('system'),t('httpErrors'),n(incoming.timeouts)+' / '+n(incoming.disconnected)+' / '+n(incoming.errors));
  row(el('system'),t('httpTiming'),n(incoming.max_step_us)+' µs / '+n(incoming.max_elapsed_ms)+' ms');
 }
 if(isUint32(d.status_http_send_failures)){
  row(el('system'),t('httpIncomplete'),n(d.status_http_send_failures));
 }
 const writeFailure=statusWriteFailure(d.last_status_write_failure);
 if(writeFailure){
  const phase={header:t('header'),body:t('body')}[writeFailure.phase];
  row(el('system'),t('httpLast'),
   t('write_'+writeFailure.reason)+(phase?' · '+phase:'')+' · '+n(writeFailure.accepted_bytes)+
   t('of')+n(writeFailure.requested_bytes)+t('socketBytes'));
 }
 const routeSendFailures=httpRouteSendDiagnostics(d);
 if(routeSendFailures){
  row(el('system'),t('httpOthers'),
   ['history','preview','snapshot'].map(group=>n(routeSendFailures[group])).join(' / '));
 }
 const telemetry=mqttTelemetryDiagnostics(d.mqtt),virtualTelemetry=mqttTelemetryDiagnostics(d.mqtt,true);
 const milliseconds=us=>us===undefined?'—':metric(us/1000,'ms');
 for(const [label,metrics,failurePrefix] of [[t('mqttStatus'),telemetry,'telemetry_'],[t('mqttSignal'),virtualTelemetry,'']]){
  if(!metrics)continue;
  if(metrics.max_build_us!==undefined)row(el('system'),label+t('build'),
   milliseconds(metrics.last_build_us)+' / '+milliseconds(metrics.max_build_us));
  if(metrics.max_send_us!==undefined)row(el('system'),label+t('send'),
   milliseconds(metrics.last_send_us)+' / '+milliseconds(metrics.max_send_us));
  const failures=mqttTelemetryFailureKeys.map(key=>metrics[failurePrefix+key]);
  if(failures.some(value=>value>0))row(el('system'),label+t('failures'),
   failures.map(n).join(' / '));
 }
 if(telemetry?.telemetry_compact_published_count>0){
  row(el('system'),t('compact'),n(telemetry.telemetry_compact_published_count));
 }
 const published=[telemetry?.telemetry_published_count,virtualTelemetry?.virtual_telemetry_published_count];
 if(published.some(value=>value>0)||(d.mqtt?.configured===true&&published.some(value=>value!==undefined))){
  row(el('system'),t('published'),
   published.map(n).join(' / '));
 }
 if(connected)renderBootEvidence(d);
 const counts=sensorCounts(d);
 row(el('system'),t('physical'),counts.physical_ready+' / '+counts.physical_detected+t('measuring'));
 const virtualSensorSettings=d.virtual_sensors;
 if(virtualSensorSettings?.settings_ok===false){
  row(el('system'),t('virtual'),t('settingsFault'));
 }else if(counts.virtual_configured!==null){
  row(el('system'),t('virtual'),counts.virtual_configured+t('countConfigured'));
 }
 if(d.missing_virtual_rule_references>0){
  row(el('system'),t('missingVirtual'),n(d.missing_virtual_rule_references));
 }
 if(d.unsupported_physical_rule_references>0){
  row(el('system'),t('badPhysical'),n(d.unsupported_physical_rule_references));
 }
 const ruleInputs=ruleInputCounts(d);
 if(ruleInputs.valid+ruleInputs.unavailable+ruleInputs.pending){
  row(el('system'),t('sources'),ruleInputs.valid+t('valid')+ruleInputs.unavailable+
   t('unavailable')+ruleInputs.pending+t('pending'));
 }
 const failedSettings=failedSettingsLabels(d,bootLanguage);
 if(d.virtual_sensors?.settings_ok===false)failedSettings.push(t('virtual'));
 if(failedSettings.length)row(el('system'),t('settings'),failedSettings.join(', '));
 for(const hint of equipmentStorageHints(d,bootLanguage))row(el('system'),t('equipment'),hint);
 const optionalFailures=failedOptionalSettingsLabels(d,bootLanguage);
 if(optionalFailures.length)row(el('system'),t('optional'),optionalFailures.join(', '));
 if(Number.isFinite(d.uptime_s)){
  const days=Math.floor(d.uptime_s/86400),hours=Math.floor(d.uptime_s/3600)%24;
  const minutes=Math.floor(d.uptime_s/60)%60;
  const duration=days?n(days)+' d '+hours+' h':hours?hours+' h '+minutes+' min'
   :minutes?minutes+' min':d.uptime_s+' s';
  row(el('system'),t('uptime'),duration);
 }
 if(Number.isFinite(d.loop_timing?.last_us)&&Number.isFinite(d.loop_timing?.max_us)){
  row(el('system'),t('loop'),
   metric(d.loop_timing.last_us/1000,'ms')+' / '+metric(d.loop_timing.max_us/1000,'ms'));
  const [peak]=loopStagePeaks(d.loop_timing).sort((a,b)=>b[1]-a[1]);
  if(peak)row(el('system'),t('peak'),t('stage_'+peak[0])+' · '+metric(peak[1]/1000,'ms'));
 }
 if(Number.isFinite(d.largest_free_heap_block)){
  row(el('system'),t('heapBlock'),metric(d.largest_free_heap_block/1024,'KiB'));
 }
 renderFreeMemory(el('system'),d,bootLanguage);
 if(Number.isFinite(d.minimum_free_heap)){
  row(el('system'),t('minHeap'),metric(d.minimum_free_heap/1024,'KiB'));
 }
 if(isUint32(d.task_count)&&d.task_count>0)row(el('system'),t('tasks'),n(d.task_count));
 if(Number.isFinite(d.minimum_free_loop_stack)){
  row(el('system'),t('stack'),metric(d.minimum_free_loop_stack,'B'));
 }
 for(const [key,label] of [['minimum_free_psram',t('minPsram')],
  ['largest_free_psram_block',t('psramBlock')]]){
  if(Number.isFinite(d[key]))row(el('system'),label,metric(d[key]/1024,'KiB'));
 }
 if(Number.isFinite(d.wifi_rssi_dbm))row(el('system'),t('signal'),metric(d.wifi_rssi_dbm,'dBm'));
 el('devices').textContent=JSON.stringify(d.devices,null,2);
 systemDiagnosticsDirty=false;
}
el('view-settings').addEventListener('toggle',event=>{
 if(event.target.open&&event.target.contains(el('system')))renderSystemDiagnostics();
},true);
function pollStatus(){if(!document.hidden)refresh();}
document.addEventListener('visibilitychange',()=>{
 if(document.hidden)return;
 ++statusVisibilityEpoch;
 interruptRedundancy();connected=false;invalidateWarnings();
 clearBootEvidence();
 clearPeriodHistory('loading');
 trendAggregateAt=-Infinity;
 renderOperationStatus('checking');
 gateControls();
 pollStatus();
});
function selectField(parent,id,label,options,value){const l=document.createElement('label');l.textContent=label;const input=document.createElement('select');input.id=id;for(const [v,text] of options){const o=document.createElement('option');o.value=v;o.textContent=text;input.append(o);}input.value=value??'';input.onchange=()=>{equipmentDirty=true;};l.append(input);parent.append(l);return input;}
function inputField(parent,id,label,value,type='text'){const l=document.createElement('label');l.textContent=label;const input=document.createElement('input');input.id=id;input.type=type;input.value=value;input.oninput=()=>{equipmentDirty=true;};l.append(input);parent.append(l);return input;}

const futureConnectors={
 adc1:['ADC 1','Analoger Eingang – noch nicht in der Firmware verfügbar.','Analogue input unavailable in this firmware.'],
 adc2:['ADC 2','Analoger Eingang – noch nicht in der Firmware verfügbar.','Analogue input unavailable in this firmware.'],
 onewire:['1-Wire','Vorbereitet für eine spätere Firmwareversion.','Reserved for a later firmware version.'],
 safety:['Safety','Schutzkontakt – Auswertung noch nicht implementiert.','The safety contact is not monitored yet.'],
 water:['Wasser-Schutzkontakt','Auswertung und Schutzlogik noch nicht implementiert.','Monitoring and protection are not implemented yet.','Water safety contact'],
 rs485:['RS485','Schnittstelle noch nicht in der Firmware verfügbar.','Interface unavailable in this firmware.'],
 uart:['UART','Schnittstelle noch nicht zur Gerätezuordnung verfügbar.','Interface unavailable for device assignment.'],
 encoder:['Drehgeber','Lokale Bedienung am Gehäuse. Keine frei zuweisbare Geräteschnittstelle.','Local control on the enclosure. Cannot be assigned to a device.','Encoder']
};
function mapNote(id){
 const info=el('mapInfo'),[title,de,en,english]=futureConnectors[id];
 info.dataset.connectorNote=id;
 info.textContent=uiLanguage==='en'?(english||title)+' · '+en:title+' · '+de;
}
function renderMapLanguage(){
 const panel=el('portMap');
 for(const option of el('connectorSelect').options)if(/^FAN[12]$/.test(option.value))option.textContent=mapPortName(option.value);
 panel.lang=uiLanguage;
 panel.querySelector('section').setAttribute('aria-label',uiText('controllerPorts'));
 el('mapPorts').setAttribute('aria-label',uiText('portAssignments'));
 for(const node of panel.querySelectorAll('#controllerMap [data-connector]')){
  const id=node.dataset.connector;
  if(id==='sensors')node.setAttribute('aria-label',uiText('sensorPorts'));
  else if(id==='display')node.setAttribute('aria-label',uiText('displaySetup'));
  else if(id==='encoder')node.setAttribute('aria-label',uiText('encoderInput'));
  else if(Object.hasOwn(futureConnectors,id))node.setAttribute('aria-label',node.querySelector('text').textContent+' – '+uiText('notAvailable'));
  else if(/^FAN[12]$/.test(id)&&!state)node.setAttribute('aria-label',mapPortName(id));
 }
 const note=el('mapInfo').dataset.connectorNote;
 if(note)mapNote(note);
}
function portDevice(id){
 if(/^FAN[12]$/.test(id)){
  const fan=state?.fan_ports?.[Number(id.slice(-1))-1];
  return fan?.enabled?fan:null;
 }
 return state?.equipment.find(e=>e.output===id||e.power_output===id)||null;
}
function mapPortName(id){
 const capability=state?.output_capabilities.find(c=>c.id===id);
 return capability?portLabel(capability,deviceText('port')):deviceText('pwmFan')+id.slice(-1);
}
function outputIds(){return [...orderedPorts(state).map(c=>c.id),'FAN1','FAN2'];}
function availablePorts(){return state?outputIds().filter(id=>!portDevice(id)&&!state.outputs.some(o=>o.id===id&&o.assigned)):[];}
function selectConnector(id){
 selectedConnector=id;
 el('connectorSelect').value=id;
 filterConnectorEditor();
 updateControllerMap();
}
function filterConnectorEditor(){
 for(const card of document.querySelectorAll('#equipmentEditor .port')){
  const id=card.dataset.port;
  card.hidden=selectedConnector!=='all'&&id!==selectedConnector;
 }
}
function mapAction(id){
 if(id==='display'){showView('settings');el('displayController').closest('details').open=true;el('displayController').focus();return;}
 if(id==='sensors'){showView('sensors');el('view-sensors').focus();return;}
 if(Object.hasOwn(futureConnectors,id)){mapNote(id);return;}
 if(!connected||!state)return;
 const existing=portDevice(id);
 startWizard(existing?.output||id);
}
function addPortLink(parent,id,name,description,occupied,action){
 const control=document.createElement('button'),title=document.createElement('strong'),status=document.createElement('small');
 title.textContent=name;status.textContent=description;
 control.append(title,status);control.dataset.occupied=String(occupied);control.dataset.connector=id;control.onclick=action;
 parent.append(control);
}
const deviceReasonsEn={
 PUMP_CLOCK_REVERSED:'Clock earlier than the last pump entry',
 PUMP_INPUT_CHANGED:'Reading stale or changed at startup. Pump pulse skipped.',
 PUMP_TIME_CHANGED:'Clock or budget date changed at startup. Pump pulse skipped.',
 PUMP_COOLDOWN:'Pump cooldown active',PUMP_MINUTE_USED:'This local minute or a later one is already recorded',
 PUMP_DAILY_LIMIT:'Daily limit too low for this pump pulse',PUMP_BUDGET_STORAGE:'Daily limit unavailable. Check storage.',
 PUMP_BUDGET_CLOCK:'Daily limit requires valid UTC time',MANUAL_OVERRIDE:'Local manual control takes priority',
 REST:'Operation paused',OTA:'Firmware update',STORAGE:'Check storage',OUTPUT_INIT:'Output not ready',
 MANUAL:'Manual control',RUNTIME_COMPLETE:'Runtime complete',SCHEDULE:'Schedule active',
 WAIT_TIME:'Waiting for a valid clock',OFF:'Off',FAULT:'Fault',AUTO:'Configured rule active',
 SETUP:'Wi-Fi setup active',STARTUP_LOCK:'Locked after restart',DISABLED:'Port disabled',
 TACHO_FAULT:'Fan speed fault',WAIT_EVALUATION:'Not evaluated yet',MISSING:'Sensor unreachable',
 STALE:'Reading stale',INVALID:'Invalid reading',FALLBACK:'Fallback due to another missing reading',
 OK:'Valid',unknown_sample_time:'Measurement time unknown',NONE:'No interlock',DELAY:'Change delayed',
 SAME_DEMAND:'Equal demand, order decides',SELECTED:'Determines device demand',LOWER_PRIORITY:'Higher priority limit action takes precedence',
 LOWER_DEMAND:'Another rule requests more output',HIGHER_DEMAND:'Another rule requests less output',
 NORMAL_PRIORITY:'An earlier active rule takes precedence',CONDITION_FALSE:'Additional condition not met',
 CONDITION_UNKNOWN:'Additional condition unknown',NORMAL_CONFLICT:'Multiple rules demand output',TARGET_REACHED:'Target range reached'
};
function deviceReason(key,labels=reasons){
 const entries=uiLanguage==='en'?deviceReasonsEn:labels;
 return Object.hasOwn(entries,key)?entries[key]:key||'';
}
function equipmentReason(d,device,note){
 const block=device.automation_status?.execution_block;
 if(device.reason==='OTA')return deviceReason('OTA');
 if(d.rest_mode.enabled)return deviceText('paused');
 if(block==='PUMP_COOLDOWN'&&device.automation_status.cooldown_remaining_s>0)
  return deviceText('cooldown',device.automation_status.cooldown_remaining_s);
 if(block&&block!=='NONE')return deviceReason(block,diagnosticLabels);
 if(Object.hasOwn(pumpBlockReasons,device.reason)||['STORAGE','OUTPUT_INIT','WAIT_TIME'].includes(device.reason))
  return deviceReason(device.reason);
 if(device.startup_remaining_ms>0)return deviceText('startup',Math.ceil(device.startup_remaining_ms/1000));
 if(device.remaining_ms>0)return deviceText('remaining',device.remaining_ms/1000);
 if(device.override_remaining_s)return overrideText(device.override_remaining_s);
 if(device.mode==='automatic')return controllerReason(device,setupProfile(device.profile),note);
 return device.reason==='OFF'?'':deviceReason(device.reason);
}
function deviceLevel(percent,variable){
 return !Number.isFinite(percent)?deviceText('unknown'):percent===0?deviceText('off'):
  variable?deviceText('drive',percent):deviceText('on');
}
function updateDeviceSummaries(d){
 for(const card of el('deviceLinks').querySelectorAll('button')){
  const port=card.dataset.connector,device=portDevice(port),fan=/^FAN[12]$/.test(port);
  const percent=fan?d['fan'+port.slice(-1)]?.current_pct:device.applied_percent;
  const live=deviceLevel(percent,fan||['0_10v','led_pwm_12v'].includes(d.device_catalog.find(p=>p.id===device.profile)?.connection));
  const reason=el(fan?'fanReason'+port.slice(-1):device.id+'_reason')?.textContent;
  let badge=card.querySelector('b'),note=card.querySelector('.device-note');
  if(!badge){badge=document.createElement('b');note=document.createElement('span');note.className='device-note';card.append(badge,note);}
  badge.textContent=live;note.textContent=reason||'';
 }
}
function updateControllerMap(){
 if(!state)return;
 const ids=outputIds(),available=new Set(availablePorts());
 const signature=JSON.stringify([uiLanguage,ids.map(id=>[id,available.has(id),portDevice(id)?.name,portDevice(id)?.output,portDevice(id)?.mode,portDevice(id)?.plan?.enabled]),state.devices.map(d=>[d.type,d.channel])]);
 const mapPorts=el('mapPorts'),deviceLinks=el('deviceLinks');
 if(mapPorts.dataset.signature===signature)return;
 const active=document.activeElement,focusedPort=active?.dataset?.connector;
 const focusedList=mapPorts.contains(active)?mapPorts:deviceLinks.contains(active)?deviceLinks:null;
 mapPorts.dataset.signature=signature;
 mapPorts.replaceChildren();deviceLinks.replaceChildren();
 for(const id of ids){
  const device=portDevice(id),occupied=!available.has(id);
  const description=device?deviceText('occupied')+' · '+device.name:deviceText(occupied?'occupied':'free');
  const node=document.querySelector('#controllerMap [data-connector="'+id+'"]');
  node?.classList.toggle('is-occupied',occupied);
  node?.setAttribute('aria-label',mapPortName(id)+' · '+description);
  addPortLink(mapPorts,id,mapPortName(id),description,occupied,()=>mapAction(id));
  if(device&&(!device.output||device.output===id)){
   const mode=deviceText(device.mode==='automatic'?'automatic':device.plan?.enabled?'scheduled':'manual');
   addPortLink(deviceLinks,id,device.name,mode,true,()=>mapAction(id));
  }
 }
 const sensorText=state.devices.length?state.devices.map(d=>d.type+' · '+(d.channel<0?uiText('bus'):deviceText('channel')+d.channel)).join(', '):deviceText('noSensors');
 document.querySelector('#controllerMap [data-connector="sensors"]').classList.toggle('is-occupied',state.devices.length>0);
 addPortLink(mapPorts,'sensors',deviceText('sensors'),sensorText,false,()=>mapAction('sensors'));
 if(!deviceLinks.childElementCount){const empty=document.createElement('p');empty.className='sub';empty.textContent=deviceText('none');deviceLinks.append(empty);}
 if(focusedList&&focusedPort&&document.activeElement===document.body){
  const replacement=focusedList.querySelector('[data-connector="'+CSS.escape(focusedPort)+'"]');
  const fallback=focusedList===deviceLinks?el('bulkEquipment'):mapPorts.querySelector('button');
  (replacement||fallback)?.focus({preventScroll:!!replacement});
 }
}
for(const node of document.querySelectorAll('#controllerMap [data-connector]')){
 const id=node.dataset.connector;
 if(/^(OUT|0_10V|FAN)/.test(id)){const option=document.createElement('option');option.value=id;option.textContent=node.getAttribute('aria-label');el('connectorSelect').append(option);}
 node.onclick=()=>mapAction(id);
 node.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();mapAction(id);}};
}

const protectionNames={current_monitoring:'edCurrent',overtemperature_monitoring:'edHeat',dry_run_detection:'edDry',flow_monitoring:'edFlow',water_level_detection:'edLevel',tacho_feedback:'edRpm'};
function protectionSummary(p){
 if(!p)return uiText('edProtect');
 const text=[uiText('edHas')];
 if(p.timed)text.push(uiFormat('edCutoff',{max:uiMeasure(p.max_runtime_ms/1000)}));
 if(p.startup_lock_ms)text.push(uiFormat('edBoot',{time:uiMeasure(p.startup_lock_ms/60000)}));
 const items=(p.missing_protections||['current_monitoring','overtemperature_monitoring'])
  .map(v=>Object.hasOwn(protectionNames,v)?uiText(protectionNames[v]):v).join(', ');
 return [...text,uiFormat('edAbsent',{items})].join(' ');
}
function portLabel(c,output='Ausgang'){
 return (c.kind==='dc_switch'?c.supply_voltage:'0–10')+' V · '+output+' '+(c.id.endsWith('_2')?'2':'1');
}
function orderedPorts(d){return ['OUT12_1','OUT12_2','OUT5_1','0_10V_OUT_1','0_10V_OUT_2'].map(id=>d.output_capabilities.find(c=>c.id===id)).filter(Boolean);}
function markEquipmentDirty(){equipmentDirty=true;el('resetEquipment').disabled=true;uiNote('assignmentHelp',equipmentStale?'edOther':'edDraft');}
function portShell(id,title,subtitle,active){const card=document.createElement('article');card.className='port';card.dataset.port=id;const heading=document.createElement('label');heading.className='port-toggle';const toggle=document.createElement('input');toggle.id='port_'+id+'_active';toggle.type='checkbox';toggle.checked=active;const text=document.createElement('span');translatedNote(text,title);heading.append(toggle,text);const info=document.createElement('p');info.className='sub';translatedNote(info,subtitle);const linked=document.createElement('p');linked.id='port_'+id+'_linked';linked.className='sub';linked.hidden=true;const fields=document.createElement('div');fields.id='port_'+id+'_fields';fields.hidden=!active;card.append(heading,info,linked,fields);el('equipmentEditor').append(card);return {toggle,fields};}
function timeText(minute){return String(Math.floor(minute/60)).padStart(2,'0')+':'+String(minute%60).padStart(2,'0');}
function editorCaption(node,key){
 node.dataset.ui=key;
 node.textContent=uiText(key);
 return node;
}
function editorInput(parent,id,key,...args){
 const field=inputField(parent,id,'',...args);
 field.before(uiFragment(key));
 return field;
}
function editorSelect(parent,id,key,options,value){
 const field=selectField(parent,id,'',options,value);
 field.before(uiFragment(key));
 options.forEach(([,label],i)=>editorCaption(field.options[i],label));
 return field;
}
function editorError(key,values={}){
 return Object.assign(Error(uiFormat(key,values)),{uiKey:key,values});
}
function showEditorError(target,error){
 if(error.uiKey)uiNote(target,error.uiKey,error.values);
 else el(target).textContent=error.message;
}
function pulseMilliseconds(field,max,key='schedBadPulse'){
 const ms=field.valueAsNumber*1000,rounded=Math.round(ms);
 if(!Number.isFinite(ms)||Math.abs(ms-rounded)>1e-7||rounded<1||rounded>max)throw editorError(key);
 return rounded;
}
function minuteValue(value,end=false){
 if(!/^\d{2}:\d{2}$/.test(value))throw editorError('schedInvalidTime');
 const [h,m]=value.split(':').map(Number);
 if(h>23||m>59)throw editorError('schedInvalidTime');
 const n=h*60+m;
 return end&&n===0?1440:n;
}
function makePlanEditor(parent,id,profile,initial){
 const box=document.createElement('fieldset'),legend=document.createElement('legend');editorCaption(legend,'schedTitle');box.append(legend);parent.append(box);
 const label=document.createElement('label'),enabled=document.createElement('input');enabled.type='checkbox';enabled.id=id+'_plan_enabled';enabled.style.width='auto';label.append(enabled,' ',uiFragment('schedUse'));box.append(label);
 const content=document.createElement('div'),rows=document.createElement('div'),hint=document.createElement('p');content.id=id+'_plan_fields';rows.id=id+'_plan_slots';hint.className='sub';content.append(hint,rows);box.append(content);
 let activeProfile=profile;
 const pattern=editorSelect(content,id+'_pattern','schedPattern',[['windows','schedWindows'],['interval','schedInterval']],initial?.interval?'interval':'windows');
 const interval=document.createElement('div');content.insertBefore(pattern.parentElement,rows);content.insertBefore(interval,rows);
 const every=editorInput(interval,id+'_every','schedEvery',initial?.interval?.every_minutes??180,'number');every.min='1';every.max='1440';
 const anchor=editorInput(interval,id+'_anchor','schedAnchor',timeText(initial?.interval?.anchor_minute??0),'time');
 const duration=editorInput(interval,id+'_interval_duration','schedMinutes',initial?.interval?(profile?.timed?initial.interval.runtime_ms/1000:initial.interval.duration_minutes):profile?.timed?1:10,'number');
 const percent=editorInput(interval,id+'_interval_percent','schedPower',initial?.interval?.percent??100,'number');percent.min='1';percent.max='100';
 for(const input of [every,anchor,duration,percent])input.oninput=markEquipmentDirty;
 function patternView(){const pulse=!!activeProfile?.timed;interval.hidden=pattern.value!=='interval';rows.hidden=pattern.value==='interval';add.hidden=pattern.value==='interval';editorCaption(duration.previousElementSibling,pulse?'schedSeconds':'schedMinutes');duration.min=pulse?'.001':'1';duration.max=pulse?activeProfile.max_runtime_ms/1000:1440;duration.step=pulse?'.001':'1';percent.parentElement.hidden=pulse||!['pwm','0_10v'].includes(activeProfile?.connection);}
 pattern.onchange=()=>{patternView();markEquipmentDirty();};
 const catchUp=selectField(content,id+'_catchup','',[],0);
 catchUp.before(uiFragment('schedCatch'));
 catchUp.onchange=markEquipmentDirty;
 function catchUpOptions(minutes){
  const presets=[0,5,15,30,60];
  if(isUint32(minutes)&&minutes<=60&&!presets.includes(minutes))presets.push(minutes);
  catchUp.replaceChildren(...presets.sort((a,b)=>a-b).map(value=>new Option('',String(value))));
  catchUp.value=String(minutes);
  catchUp.translateNote();
 }
 catchUp.dataset.uiNote='';
 catchUp.translateNote=()=>{
  for(const option of catchUp.options){
   const minutes=Number(option.value);
   option.textContent=minutes>1?uiFormat('schedDelay',{minutes}):uiText(minutes?'schedOne':'schedSkip');
  }
 };
 const add=button(content,'',()=>{addSlot({});markEquipmentDirty();});
 add.id=id+'_plan_add';
 function addSlot(slot){if(rows.children.length>=8)return;const pulse=!!activeProfile?.timed,row=document.createElement('div');row.className='plan-slot';row.style.cssText='display:flex;gap:10px;flex-wrap:wrap;align-items:end;margin:12px 0';
  const previous=rows.lastElementChild?.querySelector('.plan-end')?.value;const begin=slot.start_minute??(previous?(minuteValue(previous,true)+60)%1440:480);
  const start=editorInput(row,'','schedStart',timeText(begin),'time');start.className='plan-start';start.oninput=markEquipmentDirty;
  if(pulse){const duration=editorInput(row,'','schedDuration',(slot.runtime_ms??Math.min(1000,activeProfile.max_runtime_ms))/1000,'number');duration.className='plan-duration';duration.min='.001';duration.max=activeProfile.max_runtime_ms/1000;duration.step='.001';duration.oninput=markEquipmentDirty;}
  else {const end=editorInput(row,'','schedEnd',timeText((slot.end_minute??Math.min(begin+120,1440))%1440),'time');end.className='plan-end';end.oninput=markEquipmentDirty;if((activeProfile?.connection==='0_10v'||activeProfile?.connection==='pwm')){const value=editorInput(row,'','schedPower',slot.percent??100,'number');value.className='plan-percent';value.min='1';value.max='100';value.oninput=markEquipmentDirty;}}
  editorCaption(button(row,'',()=>{row.remove();add.disabled=rows.children.length>=8;markEquipmentDirty();}),'vRemove');rows.append(row);add.disabled=rows.children.length>=8;
 }
 function render(p,plan={}){
  activeProfile=p;box.hidden=!p;catchUp.parentElement.hidden=!p?.timed;
  catchUpOptions(plan.catch_up_minutes??0);
  enabled.checked=!!plan.enabled;content.hidden=!enabled.checked;
  rows.replaceChildren();
  for(const slot of plan.slots||[])addSlot(slot);
  editorCaption(hint,p?.timed?'schedPulseHint':'schedHint');
  editorCaption(add,p?.timed?'schedAddPulse':'schedAdd');
  add.disabled=rows.children.length>=8;patternView();
 }
 enabled.onchange=()=>{content.hidden=!enabled.checked;if(enabled.checked&&!rows.children.length)addSlot(activeProfile?.id.startsWith('light_')?{start_minute:480,end_minute:1200,percent:100}:{});markEquipmentDirty();};
 render(profile,initial);box.renderPlan=render;return box;
}
function readPlan(id,p){const enabled=el(id+'_plan_enabled').checked,slots=[];
 const delay=el(id+'_catchup').value;
 if(p.timed&&(!delay||!isUint32(Number(delay))||Number(delay)>60))throw editorError('schedBadDelay');
 const catchUp=p.timed?{catch_up_minutes:Number(delay)}:{};
 if(el(id+'_pattern')?.value==='interval'){
  const interval={every_minutes:Number(el(id+'_every').value),anchor_minute:minuteValue(el(id+'_anchor').value)};
  if(!Number.isInteger(interval.every_minutes)||interval.every_minutes<1||interval.every_minutes>1440)throw editorError('schedBadEvery');
  if(p.timed)interval.runtime_ms=pulseMilliseconds(el(id+'_interval_duration'),p.max_runtime_ms);
  else{interval.duration_minutes=Number(el(id+'_interval_duration').value);interval.percent=['pwm','0_10v'].includes(p.connection)?Number(el(id+'_interval_percent').value):100;if(!Number.isInteger(interval.duration_minutes)||interval.duration_minutes<1||interval.duration_minutes>interval.every_minutes||!Number.isInteger(interval.percent)||interval.percent<1||interval.percent>100)throw editorError('schedBadDuration');}
  return {enabled,slots:[],interval,...catchUp};
 }
 for(const row of el(id+'_plan_slots').children){const start=minuteValue(row.querySelector('.plan-start').value);const item={start_minute:start};if(p.timed)item.runtime_ms=pulseMilliseconds(row.querySelector('.plan-duration'),p.max_runtime_ms);else{item.end_minute=minuteValue(row.querySelector('.plan-end').value,true);item.percent=Number(row.querySelector('.plan-percent')?.value??100);}slots.push(item);}
 if(enabled&&!slots.length)throw editorError('schedEmpty');
 for(let i=0;i<slots.length;i++){const a=slots[i];if(p.timed){if(slots.slice(0,i).some(b=>a.start_minute===b.start_minute))throw editorError('schedDuplicate');}
 else{if(a.start_minute===a.end_minute||!Number.isInteger(a.percent)||a.percent<1||a.percent>100)throw editorError('schedBadWindow');const inside=(s,m)=>s.start_minute<s.end_minute?m>=s.start_minute&&m<s.end_minute:m>=s.start_minute||m<s.end_minute;for(const b of slots.slice(0,i))for(let m=0;m<1440;m++)if(inside(a,m)&&inside(b,m))throw editorError('schedOverlap');}}
 return {enabled,slots,...catchUp};
}
let operationEditors={};
function displaySignalSource(source){
 return state?.virtual_sensors?.items.find(item=>item.source===source)?.name||source;
}
const vaporPressureQuantities=['climate.saturation_vapor_pressure_kpa','climate.vapor_pressure_kpa'];
const leafVpdQuantities=['climate.leaf_vpd_kpa','climate.leaf_vpd_estimated_kpa'];
const namedRuleQuantities=[airVpdQuantity,'climate.dew_point_c','climate.wet_bulb_estimated_c',
 'climate.absolute_humidity_g_m3','climate.dew_point_margin_k','climate.co2_difference_ppm',
 'climate.temperature_difference_k','climate.humidity_difference_pp','climate.drying_potential_g_kg',
 'climate.drying_potential_estimated_g_kg',...vaporPressureQuantities,...leafVpdQuantities];
function editorNumber(parent,id,key,...args){
 const input=numberField(parent,id,'',...args);
 input.before(uiFragment(key));
 return input;
}
function editorButton(parent,key,handler){
 return editorCaption(button(parent,'',handler),key);
}
function cooldownSeconds(minutes){
 const seconds=minutes*60,whole=Math.round(seconds);
 if(!Number.isFinite(seconds)||Math.abs(whole-seconds)>1e-9||whole<60||whole>86400)throw editorError('schedPulseError');
 return whole;
}
function refreshSourcePolicy(select){
 for(const option of select.options){
  if(!option.value){option.textContent=uiText('rPrimary');continue;}
  const policy=JSON.parse(option.value);
  option.textContent=policy.sources.join(' / ')+' ('+uiFormat('rQuorum',{n:policy.quorum,diff:deviceNumber(policy.max_spread)})+')';
 }
}
function sensorOptions(allowClimateSignals=false){
 const options=new Map();
 for(const input of Array.isArray(state?.mqtt?.inputs)?state.mqtt.inputs:[]){
  if(!input||typeof input.id!=='string'||typeof input.signal!=='string')continue;
  options.set('mqtt/'+input.id+'|'+input.signal,uiSignal(input.signal)+' ['+uiUnit(input.unit)+'] · MQTT '+input.id+
   (Number.isFinite(input.value)?'':' · '+uiText('rNoValue')));
 }
 for(const sensor of state?.devices||[]){
  if(!sensor.source)continue;
  const location=sensor.type+' · '+(sensor.channel<0?(uiLanguage==='en'?'System bus':'Systembus'):'I²C '+sensor.channel)+' · 0x'+sensor.address.toString(16);
  const add=(id,unit,valid)=>options.set(sensor.source+'|'+id,
    uiSignal(id)+' ['+uiUnit(unit)+'] · '+location+(valid?'':' · '+uiText('rNoValue')));
  for(const value of sensor.signals||[])add(value.id,value.unit,value.valid);
  if(allowClimateSignals&&sensor.air_vpd_kpa!==undefined)add(airVpdQuantity,'kPa',Number.isFinite(sensor.air_vpd_kpa));
 }
 if(allowClimateSignals){
  for(const item of state?.virtual_sensors?.items||[]){
   if(!item.source)continue;
   const signals=item.signals||[{id:airVpdQuantity,unit:'kPa',quality:Number.isFinite(item.air_vpd_kpa)?'OK':'MISSING'}];
   for(const signal of signals){
    if(!namedRuleQuantities.includes(signal.id))continue;
    options.set(item.source+'|'+signal.id,uiSignal(signal.id)+' ['+uiUnit(signal.unit)+'] · '+item.name+' ('+uiText('rVirtual')+')'
     +(signal.quality==='OK'?'':' · '+uiText('rNoValue')));
   }
  }
 }
 return [...options];
}
function refreshSensorOptions(){for(const select of document.querySelectorAll('.rule-source')){const selected=select.value,options=sensorOptions(select.dataset.climateSignals==='1');if(selected&&!options.some(o=>o[0]===selected)){const [source,signal]=selected.split('|');options.push([selected,uiText('rDisconnected')+' · '+source+' · '+uiSignal(signal)]);}if(!selected)options.unshift(['',uiText('rSelect')]);const signature=JSON.stringify(options);if(select.dataset.options===signature)continue;select.dataset.options=signature;select.replaceChildren();for(const [value,label] of options){const option=document.createElement('option');option.value=value;option.textContent=label;select.append(option);}select.value=selected;}}
function makeSensorEditor(parent,id,p,initial={}){
 const box=document.createElement('fieldset');box.id=id+'_sensor_fields';parent.append(box);const legend=document.createElement('legend');editorCaption(legend,'rTitle');box.append(legend);
 const hint=document.createElement('p');hint.className='sub';editorCaption(hint,'rHint');box.append(hint);
 const analog=['0_10v','pwm'].includes(p?.connection),pulse=!!p?.timed;
 const strategy=editorSelect(box,id+'_demand_policy','rPolicy',[
  ['highest','wHigh'],['lowest','rLow'],['priority','rFirst'],['exclusive','rOnly']
 ],initial.demand_policy||'highest');
 strategy.onchange=markEquipmentDirty;
 const fallback=editorNumber(box,id+'_fallback','rFallback',initial.fallback_percent||0,0,pulse?0:100,analog?1:100);if(pulse){fallback.parentElement.hidden=true;const note=document.createElement('p');note.className='notice';editorCaption(note,'rSafety');box.append(note);}
 const pulseDuration=editorNumber(box,id+'_sensor_pulse','rPulse',(initial.pulse_ms||Math.min(p?.max_runtime_ms||1000,1000))/1000,.001,(p?.max_runtime_ms||10000)/1000,.001);pulseDuration.parentElement.hidden=!pulse;
 const cooldown=editorNumber(box,id+'_sensor_cooldown','rWait',(initial.cooldown_s||3600)/60,1,1440,'any');cooldown.parentElement.hidden=!pulse;
 const rows=document.createElement('div');rows.id=id+'_sensor_rules';box.append(rows);
 function addRule(rule={},originalIndex){if(rows.children.length>=6)return;const row=document.createElement('fieldset');row.className='sensor-rule';if(originalIndex!==undefined)row.dataset.originalRuleIndex=originalIndex;const order=document.createElement('legend');row.append(order);
  const allowClimateSignals=p?.connection==='pwm'||p?.id==='fan_0_10v';
  const options=sensorOptions(allowClimateSignals),selected=rule.source?rule.source+'|'+rule.signal:options[0]?.[0]||'';if(selected&&!options.some(o=>o[0]===selected))options.push([selected,uiText('rDisconnected')+' · '+rule.source+' · '+uiSignal(rule.signal)]);if(!options.length)options.push(['',uiText('rNone')]);
  const source=selectField(row,'','',options,selected);source.className='rule-source';source.dataset.climateSignals=allowClimateSignals?'1':'0';
  source.before(uiFragment('rSource'));
  const preview=confirmedRedundancy?.board===state?.cube_id?confirmedRedundancy?.policy:null;
  const policies=[rule.source_policy,preview].filter(Boolean);
  if(policies.length){
   const choices=[['','']];
   for(const policy of policies){
    const key=JSON.stringify(policy);
    if(!choices.some(([value])=>value===key))choices.push([key,'']);
   }
   const selector=selectField(row,'','',choices,rule.source_policy?JSON.stringify(rule.source_policy):'');
  selector.before(uiFragment('rSources'));refreshSourcePolicy(selector);
   selector.className='rule-source-policy';selector.onchange=markEquipmentDirty;
   selector.dataset.board=state.cube_id;
  }
  const direction=editorSelect(row,'','rDirection',[['lower','rDown'],['raise','rUp']],rule.direction||'lower');direction.className='rule-direction';
  const isPressureRule=key=>[airVpdQuantity,...vaporPressureQuantities,...leafVpdQuantities].includes(key.split('|')[1]);
  const signalOf=key=>key.split('|')[1];
  const defaultsFor=key=>isPressureRule(key)?['',.5,.05]:['climate.dew_point_c','climate.wet_bulb_estimated_c','climate.dew_point_margin_k','climate.temperature_difference_k'].includes(signalOf(key))?['',4,.5]:
   signalOf(key)==='climate.humidity_difference_pp'?['',10,2]:
   signalOf(key)==='climate.co2_difference_ppm'?['',400,50]:
   ['climate.absolute_humidity_g_m3','climate.drying_potential_g_kg','climate.drying_potential_estimated_g_kg'].includes(signalOf(key))?['',2,.2]:
   key.endsWith('humidity_pct')?[65,10,2]:key.endsWith('co2_ppm')?[800,400,50]:key.endsWith('lux')?[10000,5000,500]:[24,4,.5];
  const defaults=defaultsFor(selected);
  function field(cls,label,value,step=isPressureRule(selected)?'.01':'.1'){const i=editorInput(row,'',label,value,'number');i.className=cls;i.step=step;i.oninput=markEquipmentDirty;return i;}
  const target=field('rule-target','rTarget',rule.target??defaults[0]);
  const limits=document.createElement('details'),limitsTitle=document.createElement('summary');
  editorCaption(limitsTitle,'rLimits');limits.className='rule-limits';limits.open=!wizard;
  limits.append(limitsTitle);row.append(limits);
  const minimum=field('rule-min','rMinimum',rule.minimum??'');
  const maximum=field('rule-max','rMaximum',rule.maximum??'');
  const low=field('rule-below','rBelow',rule.below_percent??'',analog?'1':'100');const high=field('rule-above','rAbove',rule.above_percent??'',analog?'1':'100');low.min=high.min='0';low.max=high.max='100';limits.append(minimum.parentElement,maximum.parentElement,low.parentElement,high.parentElement);
  const more=document.createElement('details'),summary=document.createElement('summary');editorCaption(summary,'rBehavior');more.append(summary);row.append(more);
  const band=field('rule-band','rBand',rule.band??defaults[1]);const hys=field('rule-hysteresis','rHys',rule.hysteresis??defaults[2]);const delay=field('rule-delay','rDelay',rule.delay_s??5,'1');more.append(band.parentElement,hys.parentElement,delay.parentElement);
  let curveFields;
  if(analog&&!pulse){
   const model=editorSelect(row,'','rModel',[
    ['proportional','rProportion'],['curve','rCustom']
   ],rule.curve?'curve':'proportional');
   model.className='rule-demand-model';
   const curve=document.createElement('fieldset'),legend=document.createElement('legend'),help=document.createElement('p');
   editorCaption(legend,'rCurve');
   help.className='sub';
   editorCaption(help,'rCurveHelp');
   curve.append(legend,help);
   row.append(curve);
   curveFields=document.createElement('div');
   curveFields.className='curve-points';
   curve.append(curveFields);
   const deadband=editorNumber(curve,'','rDead',rule.curve_hysteresis??0,0,2e9,'any');
   const slew=editorNumber(curve,'','rSlew',rule.curve_slew_pct_s??0,0,100,'any');
   deadband.className='curve-hysteresis';
   slew.className='curve-slew';
   deadband.oninput=slew.oninput=markEquipmentDirty;
   const optional=document.createElement('p');optional.className='sub';
   editorCaption(optional,'rOff');
   curve.append(optional);
   function renumberPoints(){
    const points=[...curveFields.children];
    points.forEach((point,index)=>{
     uiNote(point.querySelector('legend'),'rPoint',{n:index+1});
     point.querySelector('button').hidden=points.length<=2;
    });
    addPoint.disabled=points.length>=6;
   }
   function pointRow(initial={}){
    const point=document.createElement('fieldset'),name=document.createElement('legend');
    point.className='curve-point';
    point.append(name);
    const input=editorNumber(point,'','rReading',initial.input??'',-1e9,1e9,'any');
    const percent=editorNumber(point,'','schedPower',initial.percent??'',0,100,1);
    input.className='curve-input';
    percent.className='curve-percent';
    input.oninput=percent.oninput=markEquipmentDirty;
    editorButton(point,'rRemovePoint',()=>{
     if(curveFields.children.length>2){point.remove();renumberPoints();markEquipmentDirty();}
    });
    curveFields.append(point);
    renumberPoints();
   }
   const addPoint=editorButton(curve,'rAddPoint',()=>{
    if(curveFields.children.length<6){pointRow();markEquipmentDirty();}
   });
   for(const point of rule.curve||[{},{}])pointRow(point);
   function demandModel(){
    const custom=model.value==='curve';
    curve.hidden=custom?false:true;
    direction.parentElement.hidden=custom;
    band.parentElement.hidden=custom;
   }
   model.onchange=()=>{demandModel();markEquipmentDirty();};
   demandModel();
  }
  let previousQuantity=signalOf(selected);
  source.onchange=()=>{
   const nextQuantity=signalOf(source.value);
   if(nextQuantity!==previousQuantity&&
      (namedRuleQuantities.includes(nextQuantity)||namedRuleQuantities.includes(previousQuantity))){
    const [,defaultBand,defaultHysteresis]=defaultsFor(source.value);
    for(const input of [target,minimum,maximum,band,hys])input.step=isPressureRule(source.value)?'.01':'.1';
    for(const input of [target,minimum,maximum,low,high])input.value='';
    band.value=defaultBand;
    hys.value=defaultHysteresis;
   }
   if(curveFields&&nextQuantity!==previousQuantity){
    for(const input of curveFields.querySelectorAll('.curve-input'))input.value='';
    row.querySelector('.curve-hysteresis').value='0';
   }
   previousQuantity=nextQuantity;
   markEquipmentDirty();
  };
  direction.onchange=markEquipmentDirty;
  const actions=document.createElement('div');actions.className='actions';editorButton(actions,'rRaise',()=>{if(row.previousElementSibling)rows.insertBefore(row,row.previousElementSibling);renumber();markEquipmentDirty();});editorButton(actions,'rLower',()=>{if(row.nextElementSibling)rows.insertBefore(row.nextElementSibling,row);renumber();markEquipmentDirty();});editorButton(actions,'rRemove',()=>{row.remove();renumber();markEquipmentDirty();});row.append(actions);rows.append(row);renumber();
 }
 function renumber(){[...rows.children].forEach((r,i)=>uiNote(r.querySelector('legend'),'rPriority',{n:i+1}));add.disabled=rows.children.length>=6;}
 const add=editorButton(box,'rAdd',()=>{addRule();markEquipmentDirty();});add.id=id+'_sensor_add';for(const [index,rule] of (initial.rules||[]).entries())addRule(rule,index);
 for(const input of [fallback,pulseDuration,cooldown])input.oninput=markEquipmentDirty;
 return {box,read(){const config={fallback_percent:pulse?0:Number(fallback.value),rules:[]};if(strategy.value!=='highest')config.demand_policy=strategy.value;if((!pulse&&!fallback.value)||!Number.isInteger(config.fallback_percent)||config.fallback_percent<0||config.fallback_percent>100||(!analog&&![0,100].includes(config.fallback_percent)))throw editorError('rInvalidFallback');
  if(pulse){config.pulse_ms=pulseMilliseconds(pulseDuration,p.max_runtime_ms,'schedPulseError');config.cooldown_s=cooldownSeconds(cooldown.valueAsNumber);}
  for(const row of rows.children){const get=c=>row.querySelector('.rule-'+c).value,key=get('source').split('|');if(key.length!==2||!key[0])throw editorError('rInvalidReading');const r={source:key[0],signal:key[1],direction:get('direction'),target:Number(get('target')),band:Number(get('band')),hysteresis:Number(get('hysteresis')),delay_s:Number(get('delay'))};
   if(['target','band','hysteresis','delay'].some(k=>get(k)==='')||!Number.isFinite(r.target)||!Number.isFinite(r.band)||r.band<=0||!Number.isFinite(r.hysteresis)||r.hysteresis<0||r.hysteresis>r.band||!Number.isInteger(r.delay_s)||r.delay_s<0||r.delay_s>300)throw editorError('rInvalidTarget');
   for(const [field,key] of [['min','minimum'],['max','maximum'],['below','below_percent'],['above','above_percent']])if(get(field)!==''){r[key]=Number(get(field));if(!Number.isFinite(r[key]))throw editorError('rInvalidLimit');}
   if((r.minimum!==undefined&&r.minimum>=r.target)||(r.maximum!==undefined&&r.maximum<=r.target)||(r.minimum!==undefined&&r.maximum!==undefined&&r.hysteresis>=r.maximum-r.minimum))throw editorError('rInvalidRange');
   for(const [action,limit] of [['below_percent','minimum'],['above_percent','maximum']])if(r[action]!==undefined&&(r[limit]===undefined||!Number.isInteger(r[action])||r[action]<0||r[action]>100||(!analog&&![0,100].includes(r[action]))))throw editorError('rInvalidAction');
   if(row.querySelector('.rule-demand-model')?.value==='curve'){
    r.curve=[...row.querySelectorAll('.curve-point')].map(point=>{
     const input=point.querySelector('.curve-input'),percent=point.querySelector('.curve-percent');
     if(!input.value||!percent.value||!input.validity.valid||!percent.validity.valid){
      throw editorError('rInvalidPoint');
     }
     return {input:input.valueAsNumber,percent:percent.valueAsNumber};
    });
    const rising=r.curve[0].percent<=r.curve.at(-1).percent;
    if(r.curve.some((point,index)=>{
     if(index===0)return false;
     const previous=r.curve[index-1];
     return point.input<=previous.input||(rising?point.percent<previous.percent:point.percent>previous.percent);
    }))throw editorError('rInvalidCurve');
    const deadband=row.querySelector('.curve-hysteresis'),slew=row.querySelector('.curve-slew');
    const span=r.curve.at(-1).input-r.curve[0].input;
    if(!deadband.validity.valid||deadband.valueAsNumber>span||!slew.validity.valid){
     throw editorError('rInvalidCurveLimits');
    }
    if(deadband.valueAsNumber>0)r.curve_hysteresis=deadband.valueAsNumber;
    if(slew.valueAsNumber>0)r.curve_slew_pct_s=slew.valueAsNumber;
   }
   const selection=row.querySelector('.rule-source-policy');
   if(selection?.value){
    const assigned=JSON.parse(selection.value);
    if(selection.dataset.board!==state?.cube_id)throw editorError('rInvalidSource');
    if(assigned.sources[0]!==r.source||assigned.signal!==r.signal)throw editorError('rInvalidPolicy');
    r.source_policy=assigned;
   }
   config.rules.push(r);
  }
  if(!config.rules.length)throw editorError('rInvalidEmpty');
  if(initial.condition){
   if(config.rules.length!==initial.rules.length||config.rules.some((rule,index)=>
     Number(rows.children[index].dataset.originalRuleIndex)!==index||
     rule.source!==initial.rules[index].source||rule.signal!==initial.rules[index].signal)){
    throw editorError('rInvalidOrder');
   }
   config.condition=initial.condition;
  }
  return config;
 }};
}
function makeOperationEditor(parent,id,p,old={}){
 const fan=p?.id?.startsWith('fan_')||p?.connection==='pwm';
 const initial=old.mode==='automatic'?'automatic':old.plan?.enabled?'scheduled':'manual';
 const role=editorSelect(parent,id+'_role','edFanRole',[['circulation','edCirculation'],['intake','edIntake'],['exhaust','edExhaust']],old.fan_role||'circulation');role.parentElement.hidden=!fan;role.onchange=markEquipmentDirty;
 const led=p?.connection==='led_pwm_12v';
 const newLight=!old.profile&&p?.id?.startsWith('light_')&&!led;
 const modes=[['manual','edManual']];
 if(!led)modes.push(['scheduled',newLight?'wSchedule':'edScheduled'],['automatic','edAutomatic']);
 if(newLight)modes.unshift(['','wPickMode']);
 const mode=editorSelect(parent,id+'_mode','edMode',modes,newLight?'':initial);
 mode.parentElement.classList.add('mode-field');role.parentElement.classList.add('operation-details');
 const modeHint=document.createElement('p');modeHint.className='sub mode-hint';mode.parentElement.after(modeHint);
 const modeHelp={'':'wModePrompt',manual:led?'edLedHelp':'edManualHelp',scheduled:'edScheduledHelp',automatic:'edAutomaticHelp'};
 const plan=makePlanEditor(parent,id,p,old.plan||{});plan.classList.add('operation-details');el(id+'_plan_enabled').parentElement.hidden=true;
 const sensors=makeSensorEditor(parent,id,p,old.automation||{});sensors.box.classList.add('operation-details');
 let clockLoss;
 if(p&&!p.timed){
  const label=document.createElement('label'),hint=document.createElement('small');
  clockLoss=document.createElement('input');
  clockLoss.type='checkbox';clockLoss.id=id+'_continue_on_clock_loss';clockLoss.style.width='auto';
  clockLoss.checked=old.continue_on_clock_loss===true;clockLoss.onchange=markEquipmentDirty;
  hint.id=clockLoss.id+'_hint';
  editorCaption(hint,'edClockHelp');
  clockLoss.setAttribute('aria-describedby',hint.id);
  label.append(clockLoss,' ',uiFragment('edClock'));sensors.box.append(label,hint);
 }
 function update(){editorCaption(modeHint,modeHelp[mode.value]);plan.hidden=mode.value!=='scheduled'||!p;sensors.box.hidden=mode.value!=='automatic'||!p;const enabled=el(id+'_plan_enabled');if(mode.value==='scheduled'&&!enabled.checked){enabled.checked=true;enabled.onchange();}else if(mode.value!=='scheduled')enabled.checked=false;}
 mode.onchange=()=>{update();markEquipmentDirty();};update();
 return {read(){
  const selected=mode.value;
  if(!selected)throw editorError('wPickMode');
  const row={mode:selected,...(fan?{fan_role:role.value}:{}),plan:selected==='scheduled'?readPlan(id,p):{...(old.plan||{slots:[]}),enabled:false},...(selected==='automatic'?{automation:sensors.read()}:old.automation?{automation:old.automation}:{})};
  if(selected==='automatic'&&clockLoss?.checked)row.continue_on_clock_loss=true;
  return row;
 }};
}
function buildEquipmentEditor(d){if(!d)return;operationEditors={};el('equipmentEditor').replaceChildren();const group=document.createElement('fieldset');group.id='portEditorFields';el('equipmentEditor').append(group);
 for(const c of orderedPorts(d)){
  const old=d.equipment.find(v=>v.output===c.id)||{},id='port_'+c.id;
  const {toggle,fields}=portShell(c.id,()=>portLabel(c,uiText('edOutput')),
   ()=>c.id+' · '+uiText(c.kind==='dc_switch'?'edFixed':'edControl'),!!old.profile);
  group.append(fields.parentElement);
  const labels={light_switch:'edLight',light_pwm_12v:'edLedPwm',light_0_10v:'edDim',pump:'edPump',valve_pulse:'edValve',
   fan_switch:'edFan',fan_0_10v:'edAnalogFan',switch:'edSwitch'};
  const compatible=d.device_catalog.filter(p=>supportsProfile(p,c));
  const profile=selectField(fields,id+'_profile','',[['',''],...compatible.map(p=>[p.id,p.label])],old.profile||'');
  profile.before(uiFragment('edType'));
  editorCaption(profile.options[0],'edChoose');
  for(const option of profile.options)if(Object.hasOwn(labels,option.value))editorCaption(option,labels[option.value]);
  const name=editorInput(fields,id+'_name','edName',old.name||'');name.maxLength=39;
  profile.parentElement.classList.add('identity-field');name.parentElement.classList.add('identity-field');
  if(old.power_output)profile.disabled=true;
  const runtime=editorInput(fields,id+'_runtime','schedMax',(old.max_runtime_ms||10000)/1000,'number');runtime.min='.001';runtime.max='10';runtime.step='.001';runtime.parentElement.classList.add('identity-field');
  const daily=editorInput(fields,id+'_daily_runtime','schedBudget',old.max_daily_runtime_ms==null?'':old.max_daily_runtime_ms/1000,'number');daily.min='.001';daily.max='86400';daily.step='.001';daily.parentElement.classList.add('identity-field');
  const operation=document.createElement('div');operation.className='operation';fields.append(operation);const protection=document.createElement('p');protection.id=id+'_protection';protection.className='notice protection';fields.append(protection);
  function selected(){return compatible.find(p=>p.id===profile.value);}
  function controls(value){operation.replaceChildren();operationEditors[id]=makeOperationEditor(operation,id,selected(),value);}
  controls(old);
  function update(){const p=selected();fields.hidden=!toggle.checked;daily.parentElement.hidden=runtime.parentElement.hidden=!p?.timed;runtime.max=(p?.max_runtime_ms||10000)/1000;translatedNote(protection,()=>protectionSummary(p));refreshPortUse();}
  toggle.onchange=()=>{if(toggle.checked&&!name.value)name.value=selected()?.label||'';update();markEquipmentDirty();};
  profile.onchange=()=>{if(!name.value)name.value=profile.selectedOptions[0]?.textContent||'';controls({});update();markEquipmentDirty();};
  name.oninput=runtime.oninput=daily.oninput=markEquipmentDirty;update();
 }
 for(let n=1;n<=2;n++){const old=d.fan_ports?.[n-1]||{enabled:false,name:'Lüfter '+n},id='port_FAN'+n,{toggle,fields}=portShell('FAN'+n,()=>uiFormat('edPwm',{n}),()=>uiText('edTacho'),old.enabled);group.append(fields.parentElement);const name=inputField(fields,id+'_name','Name',old.name);name.maxLength=39;name.parentElement.classList.add('identity-field');name.oninput=markEquipmentDirty;const operation=document.createElement('div');operation.className='operation';fields.append(operation);operationEditors[id]=makeOperationEditor(operation,id,{id:'fan_pwm',connection:'pwm',timed:false},old);toggle.onchange=()=>{fields.hidden=!toggle.checked;markEquipmentDirty();};}
 equipmentBoot=d.boot_session_id;equipmentStale=false;equipmentRevision=d.equipment_revision;equipmentDirty=false;
 uiNote('assignmentHelp','edPause');refreshPortUse();gateControls();filterConnectorEditor();}
function refreshPortUse(){
 if(!state)return;
 const claims=new Map();
 for(const e of state.equipment){
  if(e.power_output&&el('port_'+e.output+'_active')?.checked)claims.set(e.power_output,e);
 }
 for(const c of orderedPorts(state).filter(c=>c.kind==='dc_switch')){
  const id='port_'+c.id,active=el(id+'_active');
  if(!active)continue;
  const owner=claims.get(c.id),info=el(id+'_linked');
  active.disabled=!!owner;
  if(owner)uiNote(info,'edOwner',{name:owner.name});
  info.hidden=!owner;
  el(id+'_fields').hidden=!!owner||!active.checked;
 }
}
function conditionUsesCalendar(condition){
 return condition?.op==='time_window'||condition?.op==='date_range'||
  (Array.isArray(condition?.args)&&condition.args.some(conditionUsesCalendar));
}
function equipmentPayload(){
 const active=orderedPorts(state).filter(c=>el('port_'+c.id+'_active').checked&&!el('port_'+c.id+'_active').disabled),kept=state.equipment.filter(e=>active.some(c=>c.id===e.output)),used=new Set(kept.map(e=>e.id)),free=['dev1','dev2','dev3','dev4','dev5'].filter(id=>!used.has(id)),equipment=[],fan_ports=[];
 for(const c of active){const id='port_'+c.id,profile=state.device_catalog.find(p=>p.id===el(id+'_profile').value);if(!profile)throw editorError('edMissing',{port:mapPortName(c.id)});const name=el(id+'_name').value;if(!name.trim()||new TextEncoder().encode(name).length>39)throw editorError('edInvalid');
   const row={id:kept.find(e=>e.output===c.id)?.id||free.shift(),name,profile:profile.id,output:c.id,...operationEditors[id].read()};if(c.kind==='dc_switch')row.voltage=c.supply_voltage;
   if(profile.timed){
    row.max_runtime_ms=pulseMilliseconds(el(id+'_runtime'),profile.max_runtime_ms,'schedMaxError');
    if(!row.plan.enabled){
     row.plan=JSON.parse(JSON.stringify(row.plan));
     for(const slot of row.plan.slots)slot.runtime_ms=Math.min(slot.runtime_ms,row.max_runtime_ms);
     if(row.plan.interval)row.plan.interval.runtime_ms=Math.min(row.plan.interval.runtime_ms,row.max_runtime_ms);
    }
    if(row.mode!=='automatic'&&row.automation?.pulse_ms>row.max_runtime_ms)row.automation={...row.automation,pulse_ms:row.max_runtime_ms};
    if(row.plan.slots.some(s=>s.runtime_ms>row.max_runtime_ms)||row.plan.interval?.runtime_ms>row.max_runtime_ms||
       row.automation?.pulse_ms>row.max_runtime_ms)throw editorError('schedExcess');
    const daily=el(id+'_daily_runtime');
    if(daily.value!==''||daily.validity.badInput)row.max_daily_runtime_ms=pulseMilliseconds(daily,86400000,'schedDailyLimit');
   }
   const existing=kept.find(e=>e.output===c.id);
   if(row.mode==='automatic'&&existing?.profile===row.profile&&validEquipmentZone(existing))row.zone=existing.zone;
   if(existing?.power_output){row.power_output=existing.power_output;row.power_voltage=existing.power_voltage;}
   equipment.push(row);
  }
  for(let n=1;n<=2;n++){const id='port_FAN'+n,enabled=el(id+'_active').checked,name=el(id+'_name').value||'Lüfter '+n;if(new TextEncoder().encode(name).length>39||!name.trim())throw editorError('edInvalidFan');fan_ports.push({enabled,name,...(enabled?operationEditors[id].read():{mode:'manual',fan_role:el(id+'_role').value,plan:{enabled:false,slots:[]}})});}
 for(const [i,fan] of fan_ports.entries()){
  const current=state.fan_ports[i];
  if(fan.enabled&&fan.mode==='automatic'&&validEquipmentZone(current,true))fan.zone=current.zone;
 }
 const payload={cmd:'configure_equipment',expected_revision:equipmentRevision,equipment,fan_ports,start_plans:false};
 if(wizard?.step==='review'&&!wizard.removing)wizard.applyCondition?.(payload);
 if([...equipment,...fan_ports].some(row=>row.continue_on_clock_loss&&conditionUsesCalendar(row.automation?.condition))){
   throw editorError('edCalendar');
 }
 if(new TextEncoder().encode(JSON.stringify(payload)).length>12288)throw editorError('edSize');
 return payload;
}
async function submitEquipment(request,context){
 const restore=request.cmd==='restore_equipment';
 pendingEquipment={request,restore,cube:context.cube,boot:context.boot,expected:request.expected_revision,
  dependency:request.expected_dependency_revision,wizard:!restore&&!!wizard,
  payload:restore?request.backup.configuration:request};
 if(await send(request))return;
 if(lastCommandUncertain)pendingEquipment.uncertain=true;
 else{pendingEquipment=null;await refresh();}
}
async function saveEquipment(){
 if(!connected||!state?.settings_ok||busy||pendingEquipment||equipmentSaving||equipmentConflict(state))return;
 if(wizard?.entry==='choose'&&!matchingPorts().includes(wizard.id)){
  uiNote('wizardError','wNoMatch');return;
 }
 let payload;
 try{payload=equipmentPayload();}catch(e){showEditorError(wizard?'wizardError':'message',e);return;}
 equipmentSaving=true;gateControls();
 try{
  if(!confirmedPause(state)&&!await send({cmd:'set_rest_mode',enabled:true}))return;
  if(!connected||equipmentConflict(state)||state.equipment_revision!==payload.expected_revision)return;
  if(wizard?.entry==='choose'&&!matchingPorts().includes(wizard.id)){
   uiNote('wizardError','wNoMatch');return;
  }
  if(!confirmedPause(state))return uiNote('message','edPauseFailed');
  await submitEquipment(payload,{cube:controlCore,boot:equipmentBoot});
 }finally{equipmentSaving=false;gateControls();}
}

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
 return setupTasks[task].profiles.filter(id=>id==='fan_pwm'?state.fan_ports?.length===2:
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
 if(node&&wizard?.step==='review')editorCaption(node,confirmedPause(state)?'wPause':'wWillPause');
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
function startWizard(id){
 if(!canConfigure)return;
 if(!connected||!state?.settings_ok||busy||pendingEquipment||equipmentSaving)return;
 const existing=id&&portDevice(id);
 if(coreChanged||!state.equipment_settings_ok||id&&!existing&&!availablePorts().includes(id))return;
 if(wizard||equipmentDirty){if(!confirm(uiText('discard')))return;}
 if(wizard)closeWizard();
 if(bulkOpen)openBulk();
 buildEquipmentEditor(state);
 showView('manage');
 wizard={id:null,step:id?'port':'task',entry:id?'direct':'choose',editing:!!existing,removing:false};
 if(id)chooseWizardPort(id);
 else {equipmentDirty=true;renderWizard();}
}
function chooseWizardPort(id){
 if(!wizard||!connected||equipmentConflict(state)||(!wizard.editing&&!availablePorts().includes(id)))return;
 if(wizard.entry==='choose'&&!matchingPorts().includes(id))return;
 if(wizard.id!==id){
  if(wizard.id)el('port_'+wizard.id+'_active').checked=false;
  wizard.id=id;
  const toggle=el('port_'+id+'_active');
  if(!toggle.checked){toggle.checked=true;toggle.onchange();}
  if(wizard.entry==='choose'&&wizard.profile!=='fan_pwm'){
   const profile=el('port_'+id+'_profile');
   profile.value=wizard.profile;
   profile.onchange();
   profile.disabled=true;
  }
 }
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
 translatedNote('wizardCaption',()=> (choosing?(task?uiText(setupTasks[task].title):uiText('wAdd'))+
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
 wizard.applyCondition=null;
 const p=document.createElement('p');p.className='notice';
 p.id='wizardPauseNotice';review.append(p);wizardNotice();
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
  field('wDemand',()=>policySummary(device.automation));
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
  const slot=isFan?4+Number(id.slice(-1)):Number(device.id.slice(3))-1;
  wizard.applyCondition=automationPreviewPanel(review,slot,device,profile,payload);
 }
}
function advanceWizard(delta){
 if(!wizard||busy||pendingEquipment||equipmentSaving||(delta>0&&el('wizardNext').disabled))return;
 const steps=wizardSteps(),index=steps.indexOf(wizard.step);
 if(delta<0){
  wizard.step=steps[index-1];
  if(wizard.step==='port'&&wizard.id){
   wizard.id=null;
   buildEquipmentEditor(state);
   markEquipmentDirty();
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
function nextPlanAction(d,e,p){
 if(!d.time_synced||!d.epoch_s)return deviceText('clockWait');
 const parts=Object.fromEntries(new Intl.DateTimeFormat('en-GB',{timeZone:d.schedule_timezone||'Europe/Berlin',year:'numeric',month:'2-digit',day:'2-digit',hour:'2-digit',minute:'2-digit',hourCycle:'h23'}).formatToParts(new Date(d.epoch_s*1000)).filter(v=>v.type!=='literal').map(v=>[v.type,Number(v.value)]));
 const minute=parts.hour*60+parts.minute,slots=[...(e.plan.slots||[])],changes=[];
 if(e.plan.interval){const i=e.plan.interval;for(let start=i.anchor_minute;start<1440;start+=i.every_minutes)slots.push(p.timed?{start_minute:start,runtime_ms:i.runtime_ms}:{start_minute:start,end_minute:(start+i.duration_minutes)%1440,percent:i.percent});}
 if(p.timed){for(const slot of slots)changes.push({minute:slot.start_minute,label:deviceText('pulse')+' · '+deviceNumber(slot.runtime_ms/1000)+' s'});}
 else{
  const at=m=>{for(const slot of slots){if(slot.start_minute<slot.end_minute?m>=slot.start_minute&&m<slot.end_minute:m>=slot.start_minute||m<slot.end_minute)return slot.percent;}return 0;};
  for(const boundary of new Set(slots.flatMap(slot=>[slot.start_minute,slot.end_minute%1440]))){const value=at(boundary);if(value!==at((boundary+1439)%1440))changes.push({minute:boundary,label:value?(p.connection==='0_10v'?value+' %':deviceText('on')):deviceText('off')});}
 }
 for(const c of changes)c.delta=(c.minute-minute+1440)%1440||1440;
 changes.sort((a,b)=>a.delta-b.delta);
 if(!changes.length)return deviceText(slots.length?'continuousOn':'continuousOff');
 const next=changes[0],day=next.minute>minute&&next.delta<1440?'today':'tomorrow';
 return deviceText('next')+deviceText(day)+' '+timeText(next.minute)+' · '+next.label;
}
const diagnosticLabels={...pumpBlockReasons,OK:'Gültig',unknown_sample_time:'Messzeitpunkt unbekannt',MANUAL_OVERRIDE:'Lokaler Handbetrieb hat Vorrang',NONE:'Keine Sperre',REST:'Betrieb pausiert',SETUP:'WLAN-Einrichtung aktiv',OTA:'Firmwareupdate aktiv',STORAGE:'Speicher prüfen',OUTPUT_INIT:'Ausgangstreiber nicht bereit',WAIT_TIME:'Uhrzeit fehlt',STARTUP_LOCK:'Startsperre nach Neustart',DISABLED:'Anschluss deaktiviert',TACHO_FAULT:'Drehzahlfehler',WAIT_EVALUATION:'Noch nicht ausgewertet',MISSING:'Sensor nicht erreichbar',STALE:'Messwert veraltet',INVALID:'Messwert ungültig',FALLBACK:'Anderer Messwert fehlt – Ersatzverhalten',DELAY:'Zustandswechsel verzögert',SAME_DEMAND:'Gleiche Anforderung – Reihenfolge entscheidet',SELECTED:'Bestimmt die Geräteanforderung',LOWER_PRIORITY:'Grenzwertaktion mit höherer Priorität hat Vorrang',LOWER_DEMAND:'Eine andere Regel fordert mehr Leistung',HIGHER_DEMAND:'Eine andere Regel fordert weniger Leistung',NORMAL_PRIORITY:'Eine frühere aktive Regel hat Vorrang',CONDITION_FALSE:'Zusätzliche Bedingung nicht erfüllt',CONDITION_UNKNOWN:'Zusätzliche Bedingung unbekannt',NORMAL_CONFLICT:'Mehrere Regeln fordern gleichzeitig Leistung',TARGET_REACHED:'Zielbereich erreicht'};
const loopStages=['wifi_ota','sensors','clock','display_input','web','serial','mqtt','control'];
function loopStagePeaks(timing){
 return loopStages.flatMap(stage=>{
  const us=timing?.max_stage_us?.[stage];
  return Number.isFinite(us)&&us>=0?[[stage,us]]:[];
 });
}
function unitLabel(unit){return unit==='C'?'°C':unit==='pp'?'Prozentpunkte':unit;}
function measure(value,unit=''){return value===null||value===undefined?'Kein gültiger Messwert':Number(value).toLocaleString('de-DE',{maximumFractionDigits:2})+(unit?' '+unitLabel(unit):'');}
function demandText(value,e,p){
 if(value==null)return uiText('simWaiting');
 if(p?.timed)return uiText(value?'simPulse':'wNoPulse');
 return ['pwm','0_10v'].includes(p?.connection)?uiMeasure(value,'%'):uiText(value?'simOn':'simOff');
}
function conditionLabels(){
 return {TRUE:uiText('condTrue').toLowerCase(),FALSE:uiText('condFalse').toLowerCase(),UNKNOWN:uiText('condUnknown').toLowerCase()};
}
const conditionOptions=(()=>{
 const daysOfWeek=['condMon','condTue','condWed','condThu','condFri','condSat','condSun'];
 const maxNodes=15;
 const groups=[['and','condAnd'],['or','condOr'],['not','condNot']];
 const comparisons=[['gt','condGt'],['ge','condGe'],['lt','condLt'],
  ['le','condLe'],['eq','condEq'],['ne','condNe']];
 const leaves=[['above_target','condAbove'],['below_target','condBelow'],['time_window','condTime'],['date_range','condDate'],
  ['is_valid','condValid'],['is_invalid','condInvalid'],['trend_above','condTrendGt'],['trend_below','condTrendLt'],
  ['mean_above','condMeanGt'],['mean_below','condMeanLt'],...comparisons,
  ['within','condWithin'],['outside','condOutside']];
 return {daysOfWeek,maxNodes,groups,leaves,comparisons};
})();
function conditionSummary(condition,rules){
 const {daysOfWeek,groups,leaves}=conditionOptions;
 const operatorLabels=new Map([...leaves,...groups]);
 function ruleLabel(index){
  const rule=rules[index];
  return uiText('wRule')+' '+(index+1)+' ('+uiSignal(rule.signal)+' · '+displaySignalSource(rule.source)+')';
 }
 function describe(node){
  if(node.op==='and'||node.op==='or')return '('+node.args.map(describe).join(' '+uiText(operatorLabels.get(node.op))+' ')+')';
  if(node.op==='not')return uiText('condNot')+' ('+describe(node.args[0])+')';
  if(node.op==='time_window'){
   const days=daysOfWeek.filter((day,index)=>(node.weekdays??127)&(1<<index));
   return (days.length===7?uiText('condDaily'):days.map(uiText).join(', '))+' '+timeText(node.start_minute)+'–'+timeText(node.end_minute)+
    (node.end_minute<node.start_minute?' '+uiText('condNext'):'');
  }
  if(node.op==='date_range'){
   const dateText=value=>String(value).replace(/^(\d{4})(\d{2})(\d{2})$/,uiLanguage==='de'?'$3.$2.$1':'$1-$2-$3');
   return uiFormat('condDates',{from:dateText(node.start_date),to:dateText(node.end_date)});
  }
  const subject=node.median_samples?uiFormat('condMedian',{n:node.median_samples,rule:ruleLabel(node.rule)}):ruleLabel(node.rule);
  const label=subject+' '+uiText(operatorLabels.get(node.op)).toLocaleLowerCase(eventLanguages[uiLanguage].locale);
  const number=value=>value.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:15});
  if(node.op==='mean_above'||node.op==='mean_below')return label+' '+uiFormat('condMean',{value:number(node.value),n:node.minutes});
  if(node.op==='trend_above'||node.op==='trend_below')return label+' '+uiFormat('condTrend',{value:number(node.per_minute),n:node.minutes});
  if(node.op==='within'||node.op==='outside')return label+' '+uiFormat('condBounds',{lo:number(node.lower),hi:number(node.upper)});
  if(node.right_rule!==undefined||node.right_target_rule!==undefined)return label+' '+
   (node.right_target_rule===undefined?ruleLabel(node.right_rule):uiFormat('condRuleTarget',{rule:ruleLabel(node.right_target_rule)}))+
   (node.lookback_minutes?' '+uiFormat('condAgo',{n:node.lookback_minutes}):'')+
   (node.offset?' '+(node.offset>0?'+':'−')+' '+number(Math.abs(node.offset)):'');
  return node.value===undefined?label:label+' '+number(node.value);
 }
 return describe(condition);
}
function simulationConditionEditor(parent,rules,clear,initial){
 const panel=document.createElement('details'),title=document.createElement('summary');
 panel.id='draftConditions';
 editorCaption(title,'condTitle');
 panel.append(title);
 parent.append(panel);
 const enabled=editorSelect(panel,'draftConditionEnabled','condEnabled',[
  ['off','condOff'],['preview','condPreview'],['save','condSave']
 ],initial?'save':'off');
 const hint=document.createElement('p');
 hint.className='sub';
 editorCaption(hint,'condHint');
 panel.append(hint);
 const tree=document.createElement('div'),description=document.createElement('p');
 description.id='draftConditionText';
 description.className='notice';
 tree.hidden=description.hidden=enabled.value==='off';
 panel.append(tree,description);
 const options=rules.map((rule,i)=>[String(i),'']);
 function ruleOptions(host,key,candidates,selected){
  const select=selectField(host,'','',candidates,selected);
  select.before(uiFragment(key));
  select.dataset.uiNote='';
  select.translateNote=()=>{
   const names=new Map(sensorOptions(true));
   for(const option of select.options){
    const rule=rules[Number(option.value)];
    option.textContent=uiText('wRule')+' '+(Number(option.value)+1)+' · '+
     (names.get(rule.source+'|'+rule.signal)||uiSignal(rule.signal)+' · '+displaySignalSource(rule.source));
   }
  };
  select.translateNote();
  return select;
 }
 const {daysOfWeek,maxNodes,groups,leaves,comparisons}=conditionOptions;
 function buildNode(parent,depth,saved={}){
  const box=document.createElement('fieldset'),legend=document.createElement('legend'),args=document.createElement('div');
  if(depth===1)editorCaption(legend,'condOne');
  box.className='simulation-condition';
  const verdict=document.createElement('p');
  verdict.className='sub condition-verdict';
  verdict.hidden=true;
  box.append(legend,verdict);
  parent.append(box);
  const operator=editorSelect(box,'','condOp',depth<4?[...leaves,...groups]:leaves,saved.op||'above_target');
  operator.className='simulation-condition-op';
  box.append(args);
  let read;
  function update(original={}){
   args.replaceChildren();
   const op=operator.value;
   if(groups.some(([value])=>value===op)){
    const initialChildren=original.args||Array.from({length:op==='not'?1:2},()=>({}));
    const list=document.createElement('div'),children=[];
    args.append(list);
    function renumber(){
     children.forEach((child,index)=>{
      uiNote(child.legend,'condChild',{n:index+1});
      if(child.remove)child.remove.hidden=children.length<=2;
     });
    }
    function addChild(initial={}){
     const child=buildNode(list,depth+1,initial);
     if(op!=='not'){
      child.remove=editorButton(child.box,'condRemove',()=>{
       if(children.length<=2)return;
       const index=children.indexOf(child);
       children.splice(index,1);
       child.box.remove();
       renumber();
       changed();
       children[Math.min(index,children.length-1)].operator.focus();
      });
     }
     children.push(child);
     return child;
    }
    for(const child of initialChildren)addChild(child);
    renumber();
    if(op!=='not'){
     const add=editorButton(args,'condAdd',()=>{
      if(tree.querySelectorAll('.simulation-condition').length>=maxNodes)return;
      const child=addChild();
      renumber();
      changed();
      child.operator.focus();
     });
     add.className='condition-add';
    }
    read=()=>({op,args:children.map(child=>child.read())});
    return;
   }
   if(op==='date_range'){
    const formatted=date=>date?String(date).replace(/^(\d{4})(\d{2})(\d{2})$/,'$1-$2-$3'):'';
    const start=editorInput(args,'','condStart',formatted(original.start_date),'date');
    const end=editorInput(args,'','condEnd',formatted(original.end_date),'date');
    for(const input of [start,end]){input.min='2000-01-01';input.max='9999-12-31';input.required=true;}
    read=()=>{
     if(!start.validity.valid||!end.validity.valid||start.value>end.value)throw editorError('condBadDate');
     return {op,start_date:Number(start.value.replaceAll('-','')),end_date:Number(end.value.replaceAll('-',''))};
    };
    return;
   }
   if(op==='time_window'){
    const start=editorInput(args,'','schedStart',timeText(original.start_minute??480),'time');
    const end=editorInput(args,'','schedEnd',timeText((original.end_minute??1200)%1440),'time');
    const weekdays=document.createElement('fieldset'),dayLegend=document.createElement('legend');
    editorCaption(dayLegend,'condDays');
    weekdays.append(dayLegend);
    args.append(weekdays);
    const days=daysOfWeek.map((name,index)=>{
     const label=document.createElement('label'),input=document.createElement('input');
     input.type='checkbox';
     input.checked=Boolean((original.weekdays??127)&(1<<index));
     label.append(input,' ',uiFragment(name));
     weekdays.append(label);
     return input;
    });
    read=()=>{
     const from=minuteValue(start.value),to=minuteValue(end.value,true);
     if(from===to)throw editorError('condEqual');
     const mask=days.reduce((total,day,index)=>total|(day.checked?1<<index:0),0);
     if(!mask)throw editorError('condNoDay');
     const condition={op,start_minute:from,end_minute:to};
     if(mask!==127)condition.weekdays=mask;
     return condition;
    };
    return;
   }
   const input=ruleOptions(args,'rReading',options,String(original.rule??0));
   input.onchange=changed;
   const operand=()=>({op,rule:Number(input.value)});
   read=operand;
   const numeric=(host,label,initial='')=>editorNumber(host,'',label,initial,-1e9,1e9,'any');
   const valueOf=field=>{
    if(!field.value||!field.validity.valid)throw editorError('condBadNumber');
    return field.valueAsNumber;
   };
   if(['trend_above','trend_below','mean_above','mean_below'].includes(op)){
    const mean=op.startsWith('mean_'),field=mean?'value':'per_minute';
    const window=editorSelect(args,'',mean?'condMeanWindow':'condTrendWindow',[[1,'condMinute'],[5,'condFive'],[15,'condQuarter']],String(original.minutes??5));
    const limit=numeric(args,mean?'condMeanLimit':'condTrendLimit',original[field]??0);
    read=()=>({...operand(),minutes:Number(window.value),[field]:valueOf(limit)});
   }else if(op==='within'||op==='outside'){
    const lower=numeric(args,'condLower',original.lower??''),upper=numeric(args,'condUpper',original.upper??'');
    read=()=>{
     const low=valueOf(lower),high=valueOf(upper);
     if(low>high)throw editorError('condOrder');
     return {...operand(),lower:low,upper:high};
    };
   }else if(comparisons.some(([value])=>value===op)){
    const mode=editorSelect(args,'','condCompare',[['constant','condNumber'],['signal','condSignal'],['history','condHistoric'],['target','condTarget']],
     original.right_target_rule!==undefined?'target':original.lookback_minutes?'history':original.right_rule===undefined?'constant':'signal');
    const right=document.createElement('div');
    args.append(right);
    function updateRight(operandValue={}){
     right.replaceChildren();
     if(mode.value==='constant'){
      const value=numeric(right,'condValue',operandValue.value??'');
      const filter=editorSelect(right,'','condFilter',[[0,'condRaw'],[3,'condThree'],
       [5,'condFivePoints']],String(operandValue.median_samples??0));
      filter.onchange=changed;
      read=()=>({...operand(),value:valueOf(value),...(Number(filter.value)?{median_samples:Number(filter.value)}:{})});
     }else{
      const field=mode.value==='target'?'right_target_rule':'right_rule',initial=operandValue[field];
      const candidates=options.filter(([i])=>(mode.value!=='signal'||i!==input.value||i===String(initial))&&rules[i].signal===rules[input.value].signal);
      const other=ruleOptions(right,mode.value==='target'?'condRule':'condOther',candidates,
       initial===undefined?candidates[0]?.[0]:String(initial));
      other.onchange=changed;
      const lag=mode.value==='history'?editorNumber(right,'','condLag',operandValue.lookback_minutes??1,1,59,1):null;
      const offset=numeric(right,mode.value==='target'?'condTargetOffset':'condSignalOffset',operandValue.offset??'0');
      read=()=>{
       if(!other.value)throw editorError('condMissing');
       const result={...operand(),[field]:Number(other.value),offset:valueOf(offset)};
       if(lag)result.lookback_minutes=valueOf(lag);
       return result;
      };
     }
    }
    mode.onchange=input.onchange=()=>{updateRight();changed();};
    updateRight(original);
   }
  }
  let current=operator.value;
  operator.onchange=()=>{
   const children=operator.value==='not'?1:groups.some(([op])=>op===operator.value)?2:0;
   const otherNodes=tree.querySelectorAll('.simulation-condition').length-args.querySelectorAll('.simulation-condition').length;
   if(otherNodes+children>maxNodes){
    operator.value=current;
    uiNote(description,'condLimit',{n:maxNodes});
    return;
   }
   current=operator.value;
   update();
   changed();
  };
  update(saved);
  return {box,legend,operator,read:()=>read()};
 }
 const root=buildNode(tree,1,initial);
 const read=root.read;
 function showVerdicts(values=[]){
  const labels={TRUE:'condTrue',FALSE:'condFalse',UNKNOWN:'condUnknown'};
  tree.querySelectorAll('.condition-verdict').forEach((node,index)=>{
   const label=Object.hasOwn(labels,values[index])?labels[values[index]]:null;
   node.hidden=!label;
   if(label)uiNote(node,label);else node.replaceChildren();
  });
 }
 function changed(){
  showVerdicts();
  const full=tree.querySelectorAll('.simulation-condition').length>=maxNodes;
  for(const add of tree.querySelectorAll('.condition-add'))add.disabled=full;
  tree.hidden=description.hidden=enabled.value==='off';
  if(!description.hidden){
   try{const value=read();translatedNote(description,()=>uiText('condOne')+': '+conditionSummary(value,rules));}
   catch(e){showEditorError('draftConditionText',e);}
  }
  clear();
 }
 enabled.onchange=changed;
 tree.addEventListener('input',changed);
 changed();
 return {panel,mode:()=>enabled.value,read,showVerdicts};
}
function automationPreviewPanel(parent,slot,device,profile,configuration){
 const result=document.createElement('p');
 result.className='sub rule-preview';
 result.setAttribute('role','status');
 const inputs=new Map();
 const replay=document.createElement('div');
 const mode=configuration?editorSelect(parent,'draftReplayMinutes','simReadings',[
  ['0','simNow'],['5','sim5'],['15','sim15'],
  ['30','sim30'],['60','sim60']
 ],'0'):null;
 const rules=device.automation?.rules||[];
 const policies=rules.flatMap((rule,n)=>rule.source_policy?[[String(n+1),'']]:[]);
 const replayRule=mode&&policies.length?selectField(parent,'draftReplayRule','',[
  ['0',''],...policies
 ],policies[0][0]):null;
 if(replayRule){
  replayRule.before(uiFragment('simSources'));
  replayRule.dataset.uiNote='';
  replayRule.translateNote=()=>{
   for(const option of replayRule.options){
    const n=Number(option.value);
    option.textContent=n?uiText('wRule')+' '+n+' · '+displaySignalSource(rules[n-1].source):uiText('simNoDetails');
   }
  };
  replayRule.translateNote();
  replayRule.parentElement.hidden=true;
  replayRule.onchange=()=>{result.textContent='';replay.replaceChildren();};
 }
 const condition=configuration&&rules.length?simulationConditionEditor(parent,rules,()=>{result.textContent='';replay.replaceChildren();},device.automation.condition):null;
 let forecast=null;
 if(mode&&slot>=5&&slot<=6&&rules.length===1&&rules[0].signal==='climate.temperature_c'&&
    !rules[0].curve&&!rules[0].source_policy){
  const label=document.createElement('label');
  forecast=document.createElement('input');forecast.type='checkbox';forecast.style.width='auto';
  label.append(forecast,' ',uiFragment('simCompare'));
  parent.append(label);
  const sync=()=>{
   label.hidden=!Number(mode.value)||condition.mode()!=='off';
   forecast.checked=false;result.textContent='';replay.replaceChildren();
  };
  mode.addEventListener('change',sync);
  condition.panel.addEventListener('change',sync);
  forecast.onchange=()=>{result.textContent='';replay.replaceChildren();};
  sync();
 }
 if(configuration&&rules.length){
  const details=document.createElement('details'),summary=document.createElement('summary'),hint=document.createElement('p');
  editorCaption(summary,'simValues');
  hint.className='sub';
  editorCaption(hint,'simHint');
  details.append(summary,hint);
  for(const rule of rules){
   const key=rule.source+'|'+rule.signal;
   if(inputs.has(key))continue;
   const input=numberField(details,'draftReading'+inputs.size,'','',-1e9,1e9,'any');
   const caption=document.createElement('span');
   input.before(caption);
   translatedNote(caption,()=>new Map(sensorOptions(true)).get(key)||uiSignal(rule.signal)+' · '+displaySignalSource(rule.source));
   input.addEventListener('input',()=>{result.textContent='';condition?.showVerdicts();});
   inputs.set(key,input);
  }
  parent.append(details);
  mode.onchange=()=>{
   details.hidden=Number(mode.value)>0;
   if(replayRule)replayRule.parentElement.hidden=!details.hidden;
   condition?.showVerdicts();
   result.textContent='';
   replay.replaceChildren();
  };
 }
 function applyCondition(payload){
  if(!condition)return;
  const target=slot>=5?payload.fan_ports[slot-5]:payload.equipment.find(item=>item.id===device.id);
  if(condition.mode()==='save')target.automation.condition=condition.read();
  else delete target.automation.condition;
 }
 const run=editorButton(parent,configuration?'simRun':'simSaved',async()=>{
  if(!freshSetupStatus()){uiNote(result,'simOffline');return;}
  const before=state,epoch=warningEpoch;
  const minutes=Number(mode?.value)||0,draft={slot,configuration};
  if(minutes){
   draft.replay_minutes=minutes;
   if(forecast?.checked&&condition.mode()==='off')draft.temperature_preview=true;
   if(Number(replayRule?.value))draft.replay_rule_priority=Number(replayRule.value);
  }else{
   const testReadings=rules.map(rule=>inputs.get(rule.source+'|'+rule.signal));
   if(testReadings.some(input=>input&&!input.reportValidity()))return;
   const values=testReadings.map(input=>input?.value?input.valueAsNumber:null);
   if(values.some(value=>value!==null))draft.test_readings=values;
  }
  try{
   if(condition){
    draft.configuration=JSON.parse(JSON.stringify(configuration));
    applyCondition(draft.configuration);
    if(condition.mode()==='preview')draft.condition=condition.read();
   }
  }catch(e){
   if(e.uiKey)uiNote(result,e.uiKey,e.values);else uiNote(result,'simBad');
   return;
  }
  replay.replaceChildren();
  condition?.showVerdicts();
  if(mode)mode.disabled=true;
  if(forecast)forecast.disabled=true;
  if(replayRule)replayRule.disabled=true;
  if(condition)condition.panel.inert=true;
  run.disabled=true;
  for(const input of inputs.values())input.disabled=true;
  uiNote(result,'simBusy');
  try{
   const path='/api/v1/automation/preview';
   const {response,data}=await (configuration
    ?apiRequest(path,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(draft)})
    :apiRequest(path+'?slot='+slot,{cache:'no-store'}));
   if(!response.ok&&configuration&&response.status===400&&typeof data.message==='string'){
    uiNote(result,'simBad');
    return;
   }
   if(!response.ok||data.simulation!==true||data.slot!==slot){
    throw Error('Preview unavailable');
   }
   if(!freshSetupStatus()||epoch!==warningEpoch){uiNote(result,'simOffline');return;}
   if(state?.cube_id!==before?.cube_id||state?.boot_session_id!==before?.boot_session_id||state?.uptime_s<before?.uptime_s||
      data.equipment_revision!==before?.equipment_revision||data.equipment_revision!==state?.equipment_revision){
    uiNote(result,'simStale');
    return;
   }
   if(minutes){
    const report=data.history_replay;
    if(!validAutomationReplay(report,draft,rules))throw Error('Invalid replay');
    translatedNote(result,()=>renderAutomationReplay(replay,report,profile,Boolean(draft.condition)));
    return;
   }
   const status=data.automation_status;
   if(!isUint32(status?.demand_percent)||status.demand_percent>100)throw Error('Preview unavailable');
   const zone=state?.schedule_timezone||'UTC',at=new Date();
   translatedNote(result,()=>previewDescription(data,status,zone,at));
   const nodes=draft.condition?data.condition?.nodes:data.configured_condition_nodes;
   if(Array.isArray(nodes))condition?.showVerdicts(nodes);
  }catch{
   replay.replaceChildren();
   uiNote(result,'simError');
  }finally{
   run.disabled=false;
   for(const input of inputs.values())input.disabled=false;
   if(mode)mode.disabled=false;
   if(replayRule)replayRule.disabled=false;
   if(forecast)forecast.disabled=false;
   if(condition)condition.panel.inert=false;
  }
  function previewDescription(data,status,zone,at){
   if(status.reason==='SENSOR_MISSING'||status.rules?.some(r=>r.input_state&&r.input_state!=='OK'))
    return uiText('simMissing');
   if(status.execution_block&&status.execution_block!=='NONE')
    return uiText('simUnavailable')+' '+deviceReason(status.execution_block,diagnosticLabels);
   // The preview endpoint omits execution_block. It only simulates demand.
   const selected=selectedContribution(device,status,true);
   if(status.winning_rule>=0&&!selected&&Array.isArray(status.rules))return uiText('simNoRule');
   const winner=Number.isInteger(status.winning_rule)&&status.winning_rule>=0?' · '+uiFormat('rPriority',{n:status.winning_rule+1}):'';
   const pending=(status.rules||[]).flatMap((rule,index)=>Number.isFinite(rule.pending_ms)&&rule.pending_ms>0
    ?[uiFormat('simPending',{n:index+1,time:uiMeasure(rule.pending_ms/1000,'s')})]
    :[]);
   const reason=pending.length&&status.reason==='TARGET_REACHED'
    ?pending.join(' · ')
    :[automationText({...device,automation_status:status}),...pending].join(' · ');
   let text=selected?uiFormat('ruleSimulation',{n:status.winning_rule+1,signal:uiSignal(selected.signal),
    value:uiMeasure(selected.value,selected.unit),level:demandText(selected.requested_percent,device,profile)}):
    uiText('simDemand')+': '+demandText(status.demand_percent,device,profile)+winner+' · '+reason;
   if(!selected&&Number.isInteger(status.winning_rule)&&status.winning_rule>=0)text+='. '+uiText('simNoRule');
   text+=' · '+at.toLocaleTimeString(eventLanguages[uiLanguage].locale)+'. '+
    uiText(data.has_test_readings?'simTest':'simLive')+' '+uiText('simNoChange');
   const labels=conditionLabels();
   const timing=draft.condition?data.condition?.calendar_preview:data.calendar_preview;
   if(timing?.inputs==='fixed'&&isUint32(timing.until_epoch_s)){
    if(timing.next_epoch_s===null)text+=' '+uiText('simSame');
    else if(isUint32(timing.next_epoch_s)&&timing.next_epoch_s<=timing.until_epoch_s&&labels[timing.result]){
     const date=new Date(timing.next_epoch_s*1000);
     const formatted=date.toLocaleString(eventLanguages[uiLanguage].locale,{timeZone:zone,day:'2-digit',month:'2-digit',hour:'2-digit',minute:'2-digit'});
     text+=' '+uiFormat('simNext',{date:formatted,zone,result:labels[timing.result]});
    }
   }
   const pastInputs=(draft.condition?data.condition:data)?.historical_operands;
   const historyReasons={no_capture:'simNoCapture',source_missing:'simNoHistory',sample_missing:'simNoSample',
    time_unknown:'simNoTime',too_old:'simOld',left_unavailable:'simLeft',window_incomplete:'simIncomplete',sample_gap:'simGap'};
   const reasonText=code=>Object.hasOwn(historyReasons,code)?uiText(historyReasons[code]):'';
   for(const entry of Array.isArray(pastInputs)?pastInputs:[]){
    if(!Number.isInteger(entry?.node)||typeof entry.source!=='string')continue;
    let reading=reasonText(entry.reason);
    if(entry.reason==='available'&&Number.isFinite(entry.value)&&isUint32(entry.target_uptime_ms)&&isUint32(entry.sampled_at_ms)){
     const earlier=(entry.target_uptime_ms-entry.sampled_at_ms)>>>0;
     reading=uiFormat('simEarlier',{value:uiMeasure(entry.value),time:uiMeasure(earlier/1000,'s')});
    }
    if(reading)text+=' '+uiText('simPast')+' '+(entry.node+1)+' · '+entry.source+' · '+reading+'.';
   }
   const targetInputs=(draft.condition?data.condition:data)?.target_operands;
   for(const entry of Array.isArray(targetInputs)?targetInputs:[]){
    if(Number.isInteger(entry?.right_target_rule)&&Number.isFinite(entry.target)&&Number.isFinite(entry.comparison_value))
     text+=' '+uiText('simRef')+' '+(entry.right_target_rule+1)+' · '+uiMeasure(entry.target)+
      ' · '+uiText('simOffset')+' '+uiMeasure(entry.comparison_value)+'.';
   }
   const medians=(draft.condition?data.condition:data)?.medians;
   for(const entry of Array.isArray(medians)?medians:[]){
    const reading=entry.reason==='available'&&Number.isFinite(entry.value)?uiMeasure(entry.value):reasonText(entry.reason);
    if(reading)text+=' Median ('+entry.samples_required+') · '+entry.source+' · '+reading+
     (Number.isFinite(entry.raw_value)?' · '+uiText('simRaw')+' '+uiMeasure(entry.raw_value):'')+'.';
   }
   const evidence=draft.condition?data.condition:data;
   for(const [series,mean] of [[evidence?.trends,false],[evidence?.window_means,true]]){
    for(const entry of Array.isArray(series)?series:[]){
     const value=mean?entry?.value:entry?.per_minute;
     const reading=entry?.reason==='available'&&Number.isFinite(value)
      ?uiMeasure(value)+(mean?'':' '+uiText('simPer')):reasonText(entry?.reason);
     if(reading&&Number.isInteger(entry?.samples))text+=' '+(mean?uiText('simMean'):'Trend')+' · '+entry.source+' · '+reading+
      ' ('+entry.samples+' '+uiText('simSamples')+').';
    }
   }
   if(Object.hasOwn(labels,status.condition_result))text+=' '+uiText(configuration?'simDraftResult':'simSavedResult')+': '+labels[status.condition_result]+'.';
   if(draft.condition){
    const group=data.condition;
    if(!Object.hasOwn(labels,group?.result))throw Error('Condition unavailable');
    text+=' '+uiText('condOne')+': '+labels[group.result]+'.';
    if(Number.isFinite(group.gated_demand_percent)){
     text+=' '+uiText('simGated')+': '+demandText(group.gated_demand_percent,device,profile)+'.';
    }
   }
   return text;
  }
 });
 parent.append(result);
 if(configuration)parent.append(replay);
 return applyCondition;
}
const forecastReasons={
 no_history:'fcNoHistory',no_source:'fcNoSource',
 warmup:'fcWarmup',
 input_quality:'fcInputQuality',
 spacing:'fcSpacing',
 horizon:'fcHorizon',
 prior_fit:'fcPriorFit',
 prior_error:'fcPriorError',
 current_fit:'fcCurrentFit',
 range:'fcRange'
};
function validTemperaturePreview(report){
 const trial=report.temperature_preview,values=trial?.percent,reset=trial?.rollback_index;
 if(trial?.ahead_s!==300||report.interval_s!==30||!Array.isArray(values)||values.length!==report.frames.length||
    values.length>120)return false;
 let qualified=false,firstLoss=null,span=0;
 for(const [i,value] of values.entries()){
  const frame=report.frames[i],normal=frame?.demand_percent;
  if(!Number.isInteger(normal)||normal<0||normal>100||![0,1].includes(frame.missing_mask)||
     !isUint32(frame.uptime_ms))return false;
  if(i){
   const elapsed=(frame.uptime_ms-report.frames[i-1].uptime_ms)>>>0;
   span+=elapsed;
   if(elapsed<30000||span>report.minutes*60000)return false;
  }
  if(value===null){
   if(qualified&&firstLoss===null)firstLoss=i;
   continue;
  }
  if(firstLoss!==null||frame.missing_mask||!Number.isInteger(value)||value<normal||
     value>Math.min(100,normal?normal+5:0))return false;
  qualified=true;
 }
 if(reset!==firstLoss)return false;
 return !Object.hasOwn(trial,'reason')||((!qualified||firstLoss!==null)&&
  typeof trial.reason==='string'&&Object.hasOwn(forecastReasons,trial.reason));
}
function validAutomationReplay(report,draft,rules){
 const minutes=draft.replay_minutes,priority=draft.replay_rule_priority;
 if(![5,15,30,60].includes(minutes)||report?.minutes!==minutes||report.interval_s!==30||
    !Array.isArray(report.frames)||report.frames.length>120||!rules.length||rules.length>6)return false;
 const policy=report.source_policy;
 if(priority){
  const expected=rules[priority-1]?.source_policy;
  if(!expected||policy?.priority!==priority||policy.signal!==rules[priority-1].signal||
     policy.quorum!==expected.quorum||policy.max_spread!==expected.max_spread||
     !Array.isArray(policy.sources)||JSON.stringify(policy.sources)!==JSON.stringify(expected.sources))return false;
 }else if(Object.hasOwn(report,'source_policy'))return false;
 let previous,span=0;
 for(const frame of report.frames){
  if(!isUint32(frame?.uptime_ms)||frame.epoch_s!=null&&!isUint32(frame.epoch_s)||
     !isUint32(frame.demand_percent)||frame.demand_percent>100||
     !Number.isInteger(frame.winning_rule)||frame.winning_rule< -1||frame.winning_rule>=rules.length||
     !isUint32(frame.missing_mask)||frame.missing_mask>=(1<<rules.length))return false;
  if(previous!==undefined){
   const elapsed=(frame.uptime_ms-previous)>>>0;
   span+=elapsed;
   if(elapsed<30000||span>minutes*60000)return false;
  }
  previous=frame.uptime_ms;
  if(draft.condition){
   const truth=frame.condition_result;
   if(!['TRUE','FALSE','UNKNOWN'].includes(truth)||
      frame.gated_demand_percent!==(truth==='TRUE'?frame.demand_percent:truth==='FALSE'?0:null))return false;
  }else if(Object.hasOwn(frame,'condition_result')||Object.hasOwn(frame,'gated_demand_percent'))return false;
  if(priority){
   const tuple=frame.source_selection;
   if(!Array.isArray(tuple)||tuple.length!==3||typeof tuple[1]!=='string'||typeof tuple[2]!=='string'||
      tuple[0]!==null&&(!isUint32(tuple[0])||tuple[0]>=policy.sources.length))return false;
  }else if(Object.hasOwn(frame,'source_selection'))return false;
 }
 return draft.temperature_preview?validTemperaturePreview(report):!Object.hasOwn(report,'temperature_preview');
}
function renderAutomationReplay(container,report,profile,condition){
 const frames=report.frames,open=container.querySelector('details')?.open;
 container.replaceChildren();
 if(!frames.length)return uiText('simEmpty');
 const missing=frames.filter(frame=>frame.missing_mask).length;
 const demandOf=frame=>condition?frame.gated_demand_percent:frame.demand_percent;
 const calls=frames.filter(frame=>demandOf(frame)>0).length;
 const unknown=condition?frames.filter(frame=>frame.condition_result==='UNKNOWN').length:0;
 const labels=conditionLabels(),trial=report.temperature_preview;
 const details=document.createElement('details'),summary=document.createElement('summary'),list=document.createElement('ol');
 summary.textContent=uiText('simResults');
 details.open=!!open;
 for(const frame of frames){
  const row=document.createElement('li');
  const time=frame.epoch_s?new Date(frame.epoch_s*1000).toLocaleTimeString(eventLanguages[uiLanguage].locale,{
   timeZone:state?.schedule_timezone||'Europe/Berlin'
  }):uiMeasure(frame.uptime_ms/1000,'s')+' '+uiText('simSince');
  const reason=frame.missing_mask?' · '+uiText('simFallback'):
   frame.winning_rule>=0?' · '+uiText('wRule')+' '+(frame.winning_rule+1):'';
  const value=demandOf(frame);
  const demand=profile?.timed&&Number.isFinite(value)?uiText(value>0?'simRequested':'simSkipped'):demandText(value,null,profile);
  const verdict=condition?' · '+uiText('condOne')+': '+labels[frame.condition_result]:'';
  row.textContent=time+' · '+demand+reason+verdict;
  if(trial){
   const alternate=trial.percent[list.childElementCount];
   row.textContent+=' · '+(alternate===null?uiText('simWithout'):uiText('simWith')+' '+uiMeasure(alternate,'%'));
  }
  const selection=frame.source_selection,policy=report.source_policy;
  if(selection){
   const [index,reason,quality]=selection;
   const source=index===null?uiText('simNoSource'):displaySignalSource(policy.sources[index]);
   row.textContent+=' · '+uiText('wRule')+' '+policy.priority+': '+source+' · '+
    sourceSelectionText({selection_reason:reason,primary_quality:quality},eventLanguages[uiLanguage]);
  }
  list.append(row);
 }
 details.append(summary,list);
 container.append(details);
 const covered=trial?.percent.filter(value=>value!==null).length;
 const comparison=trial?' '+uiFormat(covered===1?'simOne':'simMany',{n:covered})+
  (trial.rollback_index===null?'':' '+uiFormat('simReset',{n:trial.rollback_index+1}))+
  (trial.reason?' '+uiText(forecastReasons[trial.reason]):'')+' '+uiText('simNoControl'):'';
 return uiFormat('simCounts',{n:frames.length,calls,missing})+(condition?' · '+uiFormat('simUnknown',{n:unknown}):'')+
  '. '+uiFormat('simInterval',{s:report.interval_s})+comparison;
}
const openDiagnoses=new Set();
function diagnosticShell(parent,id){
 const details=document.createElement('details'),summary=document.createElement('summary'),content=document.createElement('div');
 details.id='diagnosis_'+id;editorCaption(summary,'dxTitle');content.id='diagnosisContent_'+id;
 details.open=openDiagnoses.has(id);
 details.ontoggle=()=>{
  if(!details.isConnected)return;
  if(details.open){
   openDiagnoses.add(id);
   if(content.latestReading)drawDiagnostics(content,...content.latestReading);
  }else openDiagnoses.delete(id);
 };
 details.append(summary,content);parent.append(details);
}
function renderDiagnostics(e,id,p,applied){
 const content=el('diagnosisContent_'+id);
 if(!content)return;
 content.latestReading=[e,p,applied];
 if(content.parentElement.open)drawDiagnostics(content,e,p,applied);
}
function drawDiagnostics(content,e,p,applied){
 content.replaceChildren();
 const status=e.automation_status||{},headline=document.createElement('p');
 const block=state.rest_mode.enabled?'REST':e.override_remaining_s?'MANUAL_OVERRIDE':status.execution_block||'NONE';
 const selected=block==='NONE'&&isUint32(status.evaluated_age_ms)&&selectedContribution(e,status);
 const reason=key=>deviceReason(key,diagnosticLabels)||uiText('condUnknown');
 const reading=(value,unit)=>Number.isFinite(value)?uiMeasure(value,unit):uiText('invalidValue');
 headline.className='notice';
 headline.textContent=(block!=='NONE'?reason(block):uiText(status.continuing_without_clock===true?'dxClock':'dxChoice'))+
  ' · '+uiText('dxDrive')+': '+demandText(applied,e,p);
 content.append(headline);
 const evaluated=isUint32(status.evaluated_age_ms);
 row(content,uiText('dxDevice'),!evaluated?uiText('dxWait'):demandText(status.demand_percent,e,p)+
  (block!=='NONE'?' ('+uiText('dxLast')+')':''));
 if(evaluated){
  const age=status.evaluated_age_ms;
  const relative=age<1000?uiMeasure(age,'ms'):uiMeasure(age/1000,'s');
  const tick=isUint32(status.evaluated_at_ms)?' · '+uiText('dxTick')+' '+uiMeasure(status.evaluated_at_ms,'ms'):'';
  row(content,uiText('dxWhen'),uiFormat('dxAgo',{age:relative})+tick);
 }
 if(block!=='PUMP_CLOCK_REVERSED'&&status.cooldown_remaining_s&&!e.remaining_ms)
  row(content,uiText('dxDelay'),uiFormat('dxRemaining',{n:deviceNumber(status.cooldown_remaining_s)}));
 if(!status.rules?.length){
  const hint=document.createElement('p');hint.className='sub';
  hint.textContent=uiText(e.automation?.rules?.length?'dxLoading':'dxEmpty');content.append(hint);return;
 }
 const contributions=[...status.rules.entries()];
 if(selected)contributions.unshift(...contributions.splice(status.winning_rule,1));
 for(const [n,d] of contributions){
  const r=e.automation?.rules?.[n]||{},box=document.createElement('section'),title=document.createElement('h4');
  title.textContent=uiFormat('rPriority',{n:n+1})+' · '+uiSignal(d.signal)+
   (d===selected?' · '+uiText('dxWinner'):'');
  box.append(title);
  row(box,'Sensor',d.selection_reason&&!d.selected_source?uiText('simNoSource'):displaySignalSource(d.selected_source||d.source));
  if(d.selection_reason)row(box,uiText('dxSource'),sourceSelectionText(d,eventLanguages[uiLanguage]));
  row(box,uiText('rReading'),reading(d.input_state==='OK'?d.value:null,d.unit));
  row(box,uiText('dxAge'),isUint32(d.age_ms)?uiMeasure(d.age_ms/1000,'s'):uiText('condUnknown'));
  row(box,uiText('dxState'),reason(d.input_state));
  row(box,uiText('rTarget'),reading(r.target,d.unit)+' · '+uiText(r.direction==='raise'?'pfRaise':'pfLower'));
  row(box,uiText('dxLimits'),(r.minimum!==undefined?'Min '+reading(r.minimum,d.unit):uiText('dxNoMin'))+
   ' / '+(r.maximum!==undefined?'Max '+reading(r.maximum,d.unit):uiText('dxNoMax')));
  row(box,uiText('dxNormal'),demandText(d.normal_demand_percent,e,p));
  const limit=d.observed_limit&&d.observed_limit!=='NONE'?d.observed_limit:d.active_limit;
  const action=limit==='BELOW_MINIMUM'?r.below_percent:limit==='ABOVE_MAXIMUM'?r.above_percent:undefined;
  row(box,uiText('dxAction'),!limit||limit==='NONE'?uiText('dxInactive'):action===undefined?uiText('dxWarn'):demandText(action,e,p));
  row(box,uiText('dxRule'),demandText(d.requested_percent,e,p));
  row(box,uiText('dxDecision'),reason(d.decision)+(d.pending_ms?' · '+uiFormat('dxPending',{n:Math.ceil(d.pending_ms/1000)}):''));
  content.append(box);
 }
}
const warningCaptions={
 title:['Warnungen','Warnings'],status:['Aktueller Boardstand','Latest board status'],
 unknown:['Warnstatus unbekannt','Warning status unknown'],
 caution:['Achtung: ','Caution: '],one:[' aktive Warnung',' active warning'],many:[' aktive Warnungen',' active warnings'],
 protection:['Schutzmeldungen','Protection messages'],
 system:['Zur Systemdiagnose','Open system diagnostics'],rule:['Zur Regeldiagnose','Open rule diagnostics'],
 check:['Board prüfen','Check board'],settings:['Einstellungen oder Speicher prüfen','Check settings or storage'],
 OUTPUT_INIT:['Ausgangstreiber nicht bereit','Output driver unavailable'],FAN_FAULT:['Drehzahlfehler','Fan speed fault'],
 RESUME_FAILED:['Automatischer Wiederanlauf fehlgeschlagen','Automatic resume failed'],
 PAUSE_SAVE_FAILED:['Pause konnte nicht vollständig gespeichert werden','Pause was not fully saved'],
 OTA_BOOT:['Firmware-Start konnte nicht bestätigt werden','Firmware startup could not be confirmed'],
 storage:['Speicher nicht verfügbar. Pause beibehalten und Speicher prüfen lassen.',
          'Storage unavailable. Keep the controller paused and have storage checked.'],
 mapping:['Zuordnung ungültig. In Pause die Gerätesicherung prüfen und wiederherstellen.',
          'Invalid assignment. Check and restore the equipment backup while paused.'],
 manual:['manuelle Pumpenstarts','manual pump starts'],scheduled:['geplante Pumpenläufe','scheduled pump runs'],
 journal:['Pause beibehalten. Laufjournale für ','Keep the controller paused. Check the journals for '],
 journalNote:[' prüfen lassen. Eine Gerätesicherung ersetzt sie nicht.','. An equipment backup cannot restore these records.'],
 and:[' und ',' and '],
 budget:['Pumpenbudget prüfen. Die Reparatur kann Schaltausgänge für den gesamten UTC-Tag reservieren.',
         'Check the pump budget. Repair may reserve the switched outputs for the entire UTC day.'],
 virtualWrite:['Virtuelle Sensoren erneut speichern, bevor der Betrieb freigegeben wird.',
               'Save virtual sensors again before resuming operation.'],
 virtualMissing:['Konfiguration virtueller Sensoren nicht verfügbar.','Virtual sensor configuration unavailable.'],
 optional:['Optionale Einstellungen verwenden Standardwerte','Optional settings use defaults'],
 references:['Regelquellen prüfen','Check rule sources'],virtual:[' fehlende virtuelle',' missing virtual'],
 physical:[' nicht unterstützte physische',' unsupported physical'],
 missing:['Messwert fehlt','Reading missing'],fallback:['Ersatzverhalten','Fallback'],
 pulse:['Begrenzter Impuls','Timed pulse'],noPulse:['Kein Impuls','No pulse'],
 below:['unter Minimum','below minimum'],above:['über Maximum','above maximum'],
 latched:['Grenzwertwarnung bleibt durch Hysterese aktiv','Hysteresis keeps the limit warning active'],
 unknownLimit:['Grenzwertstatus unbekannt','Unknown limit status'],
 only:['Nur Warnung.','Warning only.'],action:['Grenzwertaktion','Limit action'],
 precedence:['Ersatzverhalten wegen eines fehlenden Messwerts hat Vorrang.','Fallback for a missing reading takes priority.'],
 pending:['Grenzwertaktion noch nicht aktiv','Limit action pending'],delay:['Verzögerung','Delay'],
 priority:['Höhere Priorität oder Ersatzverhalten hat Vorrang.','A higher priority action or fallback takes precedence.']
};
const warningBlocksEn={
 MANUAL_OVERRIDE:'Local manual override takes priority',REST:'Operation paused',SETUP:'Wi-Fi setup active',
 OTA:'Firmware update active',STORAGE:'Check storage',OUTPUT_INIT:'Output driver unavailable',
 WAIT_TIME:'Clock unavailable',STARTUP_LOCK:'Startup lock active',DISABLED:'Port disabled',
 TACHO_FAULT:'Fan speed fault',WAIT_EVALUATION:'Awaiting evaluation',NORMAL_CONFLICT:'Conflicting rule demands',
 PUMP_CLOCK_REVERSED:'Clock precedes the last pump record',PUMP_INPUT_CHANGED:'Reading stale or changed at startup. Pulse skipped',
 PUMP_TIME_CHANGED:'Clock or budget day changed at startup. Pulse skipped',PUMP_COOLDOWN:'Pump cooldown active',
 PUMP_MINUTE_USED:'This or a later local minute was already used',PUMP_DAILY_LIMIT:'Daily budget insufficient for this pulse',
 PUMP_BUDGET_STORAGE:'Daily budget storage unavailable',PUMP_BUDGET_CLOCK:'Daily budget requires a valid UTC clock'
};
function warningText(key,lang=eventLanguage){
 if(!Object.hasOwn(warningCaptions,key))return eventLanguages[lang].unknown+' ('+key+')';
 return warningCaptions[key][lang==='en'?1:0];
}
function equipmentStorageHints(d,lang='de'){
 const checks=d.equipment_storage_checks,t=key=>warningText(key,lang);
 if(!checks)return [];
 if(checks.storage===false)return [t('storage')];
 const hints=[];
 if(checks.configuration===false)hints.push(t('mapping'));
 const journals=[];
 if(checks.manual_events===false)journals.push(t('manual'));
 if(checks.scheduled_runs===false)journals.push(t('scheduled'));
 if(journals.length)hints.push(t('journal')+journals.join(t('and'))+t('journalNote'));
 if(checks.pump_budget===false)hints.push(t('budget'));
 return hints;
}
function failedSettingsLabels(d,lang='de'){
 const labels=lang==='en'?{application:'Application',equipment:'Equipment',pause:'Pause',clock:'Clock',fan:'Fan',wifi:'Wi-Fi'}:settingsCheckLabels;
 return Object.entries(labels).filter(([key])=>d.settings_checks?.[key]===false).map(([,label])=>label);
}
function failedOptionalSettingsLabels(d,lang='de'){
 const labels=lang==='en'?{climate_inputs:'Climate sources',targets:'Displayed targets'}:optionalSettingsCheckLabels;
 return Object.entries(labels).filter(([key])=>d.optional_settings_checks?.[key]===false).map(([,label])=>label);
}
function warningEntries(d){
 const entries=[],language=eventLanguages[eventLanguage],t=warningText;
 const blocks=eventLanguage==='en'?warningBlocksEn:diagnosticLabels;
 const measured=(value,unit)=>Number.isFinite(value)?eventMeasure(value,unit,language):t('missing');
 const devices=[...d.equipment.map(e=>({e,id:e.id,p:d.device_catalog.find(p=>p.id===e.profile)})),
  ...(d.fan_ports||[]).map((e,i)=>({e,id:'FAN'+(i+1),p:{connection:'pwm'}})).filter(x=>x.e.enabled)];
 for(const {e,id,p} of devices){
  if(e.mode!=='automatic')continue;
  const status=e.automation_status||{},code=status.execution_block;
  const blocked=code&&code!=='NONE'?(Object.hasOwn(blocks,code)?blocks[code]:code):'';
  const demand=value=>p?.timed?t(value?'pulse':'noPulse'):['pwm','0_10v'].includes(p?.connection)
   ?measured(value,'%'):value?language.on:language.off;
  for(const [n,r] of (status.rules||[]).entries()){
   const rule=e.automation?.rules?.[n]||{};
   const signal=Object.hasOwn(language.signals,r.signal)?language.signals[r.signal]:r.signal;
   const label=signal+' · '+(r.selected_source||r.source);
   if(r.input_state!=='OK'){
    const reason=Object.hasOwn(language.quality,r.input_state)?language.quality[r.input_state]:t('missing');
    entries.push({id,name:e.name,source:r.selected_source||(!r.selection_reason&&r.source),text:label+': '+reason+'. '+t('fallback')+': '+demand(e.automation?.fallback_percent??0)+
     (blocked?' · '+blocked:'')+'.'});
    continue;
   }
   const observed=r.observed_limit&&r.observed_limit!=='NONE'?r.observed_limit:null;
   const active=r.active_limit&&r.active_limit!=='NONE'?r.active_limit:null,limit=observed||active;
   if(!limit)continue;
   if(!['BELOW_MINIMUM','ABOVE_MAXIMUM'].includes(limit)){
    entries.push({id,name:e.name,text:label+' · '+t('unknownLimit')+' ('+limit+')'});
    continue;
   }
   const low=limit==='BELOW_MINIMUM',action=low?rule.below_percent:rule.above_percent;
   const state=t(observed?(low?'below':'above'):'latched');
   let text=label+': '+measured(r.value,r.unit)+' · '+state+' ('+measured(low?rule.minimum:rule.maximum,r.unit)+'). '+
    (action===undefined?t('only'):t('action')+': '+demand(action)+'.');
   if(blocked)text+=' '+blocked+'.';
   else if(status.reason==='SENSOR_MISSING')text+=' '+t('precedence');
   else if(!active)text+=' '+t('pending')+(r.pending_ms?' · '+t('delay')+' '+Math.ceil(r.pending_ms/1000)+' s':'')+'.';
   else if(action!==undefined&&!r.selected)text+=' '+t('priority');
   entries.push({id,name:e.name,text});
  }
 }
 const references=[];
 if(d.missing_virtual_rule_references>0)references.push(d.missing_virtual_rule_references+t('virtual'));
 if(d.unsupported_physical_rule_references>0)references.push(d.unsupported_physical_rule_references+t('physical'));
 if(references.length)entries.push({text:t('references')+' · '+references.join(', ')});
 const optionalFailures=failedOptionalSettingsLabels(d,eventLanguage);
 if(optionalFailures.length)entries.push({text:t('optional')+' · '+optionalFailures.join(', ')});
 return entries;
}
// Keep board faults and interlocks visible even when no rule is warning.
function protectionMessages(d){
 const t=warningText,messages=equipmentStorageHints(d,eventLanguage);
 if(d.virtual_sensors?.settings_ok===false)messages.push(t(d.virtual_sensors.write_unverified?'virtualWrite':'virtualMissing'));
 const faults=new Set([...(d.active_faults||[]),d.warning]);
 if(d.pause_save_failed)faults.add('PAUSE_SAVE_FAILED');
 if(d.outputs_ready===false)faults.add('OUTPUT_INIT');
 for(const code of faults){
  if(!code||code==='OK')continue;
  if(code==='SETTINGS'){
   const failed=failedSettingsLabels(d,eventLanguage);
   messages.push(t('check')+' · '+t('settings')+(failed.length?' · '+failed.join(', '):''));
  }else{
   const known=['OUTPUT_INIT','FAN_FAULT','RESUME_FAILED','PAUSE_SAVE_FAILED','OTA_BOOT'];
   messages.push(t('check')+' · '+(known.includes(code)?t(code):code));
  }
 }
 const blocker=scheduleResumeBlockerLabel(d,eventLanguage);
 if(blocker)messages.push(blocker);
 const blocks=eventLanguage==='en'?warningBlocksEn:diagnosticLabels;
 for(const device of [...d.equipment,...(d.fan_ports||[])]){
  if(device.enabled===false)continue;
  const block=device.mode==='automatic'?device.automation_status?.execution_block:null;
  const reason=device.reason;
  const interlock=Object.hasOwn(pumpBlockReasons,reason)||['STORAGE','OUTPUT_INIT','WAIT_TIME','OTA'].includes(reason);
  const code=block&&block!=='NONE'?block:interlock?reason:null;
  // Pause is already displayed in the header. Manual and idle states are not faults.
  if(!code||['DISABLED','WAIT_EVALUATION','MANUAL_OVERRIDE'].includes(code)||
     (code==='REST'&&d.rest_mode.enabled))continue;
  messages.push(device.name+' · '+(Object.hasOwn(blocks,code)?blocks[code]:code));
 }
 return messages;
}
function openWarningSystem(){
 showView('settings');
 const system=el('system');
 for(let parent=system.parentElement;parent;parent=parent.parentElement){
  if(parent.tagName==='DETAILS')parent.open=true;
 }
 renderSystemDiagnostics();system.focus();
}
function openWarningRule(id){
 showView('overview');
 const target=el('diagnosis_'+id);
 if(!target)return;
 const device=target.closest('.device-row');
 if(device)device.open=true;
 target.open=true;
 target.querySelector('summary')?.focus({preventScroll:true});
 target.scrollIntoView({behavior:'smooth'});
}
function warningParagraphs(parent,lines){
 const content=JSON.stringify(lines);
 if(parent.dataset.content===content)return;
 parent.dataset.content=content;
 parent.replaceChildren(...lines.map(line=>{
  const p=document.createElement('p');p.textContent=line;return p;
 }));
}
function renderWarningGroups(entries){
 const list=el('warningList'),groups=new Map();
 for(const {id,name,text,source} of entries){
  if(!groups.has(id))groups.set(id,{name,lines:[],sources:new Set()});
  if(sensorCard(source))groups.get(id).sources.add(source);
  groups.get(id).lines.push(text);
 }
 // Update the readings separately so a focused diagnosis button stays in place.
 const boxes=new Map([...list.children].map(box=>[box.dataset.device,box]));
 for(const [id,{name,lines,sources}] of groups){
  let box=boxes.get(id);
  if(!box){
   box=document.createElement('div');
   if(id){box.dataset.device=id;box.append(document.createElement('h3'));}
   box.append(document.createElement('div'));
   button(box,'',id?()=>openWarningRule(id):openWarningSystem);
   list.append(box);
  }
  if(id)box.querySelector('h3').textContent=name;
  warningParagraphs(box.querySelector('div'),lines);
  box.querySelector('button').textContent=warningText(id?'rule':'system');
  const links=new Map([...box.querySelectorAll('button[data-source]')].map(link=>[link.dataset.source,link]));
  for(const source of sources){
   const link=links.get(source)||button(box,'',()=>openSensor(source));
   link.dataset.source=source;
   link.textContent=uiText('seeSensor')+' · '+sensorName(source);
   links.delete(source);
  }
  for(const link of links.values()){
   if(link===document.activeElement)box.querySelector('button').focus({preventScroll:true});
   link.remove();
  }
  boxes.delete(id);
 }
 for(const box of boxes.values()){
  if(box.contains(document.activeElement))el('warningDetails').querySelector('summary').focus({preventScroll:true});
  box.remove();
 }
}
let warningReceivedAt,warningEpoch=0;
function invalidateWarnings(){
 ++warningEpoch;
 warningReceivedAt=undefined;
 renderWarnings();
}
window.addEventListener('offline',invalidateWarnings);
window.addEventListener('online',invalidateWarnings);
function renderWarnings(d,received=false){
 if(received)warningReceivedAt=new Date();
 const panel=el('warningPanel'),details=el('warningDetails'),protection=el('warningProtection'),t=warningText;
 panel.lang=eventLanguage;
 panel.setAttribute('aria-label',t('title'));
 const fresh=!!(connected&&warningReceivedAt&&d);
 el('warningUnknown').hidden=fresh;
 el('warningUnknown').textContent=t('unknown');
 if(!fresh){
  panel.hidden=false;
  details.hidden=protection.hidden=true;
  el('warningCount').textContent='';
  return;
 }
 const entries=warningEntries(d),count=entries.length,messages=protectionMessages(d);
 panel.hidden=!count&&!messages.length;
 protection.hidden=!messages.length;
 protection.querySelector('h2').textContent=t('protection');
 warningParagraphs(protection.querySelector('div'),messages);
 protection.querySelector('button').textContent=t('system');
 details.hidden=!count;
 if(!count)details.open=false;
 const label=count?t('caution')+count+t(count===1?'one':'many'):'';
 if(el('warningCount').textContent!==label)el('warningCount').textContent=label;
 el('warningStatus').textContent=t('status')+' · '+warningReceivedAt.toLocaleTimeString(eventLanguages[eventLanguage].locale);
 renderWarningGroups(entries);
}
function downloadJson(payload,name,maxBytes=Infinity,indent=2){
 const file=new Blob([JSON.stringify(payload,null,indent)],{type:'application/json'});
 if(file.size>maxBytes)return false;
 const url=URL.createObjectURL(file),a=document.createElement('a');
 a.href=url;a.download=name;document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);
 return true;
}
let virtualBackupDraft=null,virtualBackupRequest=0;
function restoreContext(){
 return {cube:state?.cube_id,boot:state?.boot_session_id,equipment:state?.equipment_revision,
  sensors:state?.virtual_sensors?.revision};
}
function currentRestoreContext(context){
 return connected&&context?.cube&&context.cube===state?.cube_id&&/^[0-9a-f]{16}$/.test(context.boot)&&
  context.boot===state.boot_session_id&&isUint32(context.equipment)&&context.equipment===state.equipment_revision&&
  isUint32(context.sensors)&&context.sensors===state.virtual_sensors?.revision;
}
function restoreFields(context,virtual){
 return {boot_session_id:context.boot,expected_revision:virtual?context.sensors:context.equipment,
  expected_dependency_revision:virtual?context.equipment:context.sensors};
}
// Older browser downloads include indentation. Bound the file separately
// from the actual UTF-8 control request, including both revision guards.
const restoreFileKiB=64,restoreRequestKiB=16;
function restoreCommand(backup,context,virtual){
 return {cmd:virtual?'restore_virtual_sensors':'restore_equipment',...restoreFields(context,virtual),backup};
}
function fitsRestoreRequest(backup,context,virtual){
 const body=JSON.stringify(restoreCommand(backup,context,virtual));
 return new TextEncoder().encode(body).byteLength<=restoreRequestKiB*1024;
}
function downloadRestoreFile(backup,filename){
 if(!downloadJson(backup,filename,restoreRequestKiB*1024,0))throw Error('restoreUnavailable');
}
function gateVirtualBackup(){
 const registry=state?.virtual_sensors;
 const panel=el('virtualBackupPanel');
 panel.hidden=!registry?.backup_restore_available;
 const editable=connected&&!busy&&!panel.hidden;
 el('downloadVirtualBackup').disabled=!editable||!registryUsable(registry);
 el('virtualWriteHint').hidden=registry?.write_unverified!==true;
 el('virtualBackupFile').disabled=!editable;
 el('resetVirtualSensors').disabled=!editable||!state?.boot_session_id||registry?.reset_available!==true||(!registry.items?.length&&!registry.write_unverified)||
  registry.items.some(item=>item.rule_input_locks)||!confirmedPause(state);
 const current=currentRestoreContext(virtualBackupDraft?.context);
 if(connected&&virtualBackupDraft&&!current)uiNote('virtualBackupStatus','restoreStale');
 invalidateRestoreCheck('virtual');
 el('checkVirtualBackup').disabled=!editable||!current||restoreCheckPending.virtual;
 el('restoreVirtualBackup').disabled=el('checkVirtualBackup').disabled||blockedRestores.has(virtualBackupDraft?.backup);
}
async function exportVirtualSensors(){
 if(el('downloadVirtualBackup').disabled)return;
 try{
  const {response,data}=await apiRequest('/api/v1/virtual-sensors/configuration',{cache:'no-store'});
  if(!response.ok||data.format!=='grova-virtual-climate')throw Error();
  downloadRestoreFile(data,'grova-klimasensoren.json');
 }catch{uiNote('virtualBackupStatus','restoreUnavailable');}
}
let settingDraft=null,settingRead=0;
const settingNames={
 climate_targets:'stepTargets',climate_inputs:'stepSources',schedule_timezone:'stepZone',
 rtc_enabled:'stepRtc',saved_ota_hostname_prefix:'stepPrefix',
 display_geometry:'stepDisplay',history_limit:'stepHistory'
};
function onlyFields(obj,...keys){
 return obj&&typeof obj==='object'&&!Array.isArray(obj)&&Object.keys(obj).length===keys.length&&
  keys.every(key=>Object.hasOwn(obj,key));
}
function validSetting(scope,v){
 const within=(x,lo,hi)=>Number.isFinite(x)&&x>=lo&&x<=hi;
 switch(scope){
  case 'climate_targets':return onlyFields(v,'temperature_c','humidity_pct')&&
   within(v.temperature_c,-20,60)&&within(v.humidity_pct,0,100);
  case 'climate_inputs':return (onlyFields(v,'mode')&&v.mode==='auto')||
   (onlyFields(v,'mode','temperature_source','humidity_source')&&v.mode==='fixed'&&
    [v.temperature_source,v.humidity_source].every(s=>typeof s==='string'&&/^[A-Za-z0-9@/]{1,39}$/.test(s)));
  case 'schedule_timezone':return typeof v==='string'&&state?.schedule_timezones?.includes(v);
  case 'rtc_enabled':return typeof v==='boolean';
  case 'saved_ota_hostname_prefix':return typeof v==='string'&&/^(?:[a-z0-9](?:[a-z0-9-]{0,22}[a-z0-9])?)?$/.test(v);
  case 'history_limit':return ['live','daily','weekly','monthly'].includes(v);
  case 'display_geometry':{
   const maxima={SSD1317:95,SSD1306:63,SSD1312:63,SH1107:127};
   return onlyFields(v,'controller','rotation','offset')&&typeof v.controller==='string'&&Object.hasOwn(maxima,v.controller)&&
    isUint32(v.rotation)&&v.rotation<=3&&isUint32(v.offset)&&v.offset<=maxima[v.controller];
  }
 }
 return false;
}
function currentSetting(scope){
 const d=state,c=d.virtual_climate;
 switch(scope){
  case 'climate_targets':return d.optional_settings_checks?.targets===true?d.targets:null;
  case 'climate_inputs':return d.optional_settings_checks?.climate_inputs!==true?null:c?.input_mode==='auto'?
   {mode:'auto'}:{mode:c?.input_mode,temperature_source:c?.temperature_source,humidity_source:c?.humidity_source};
  case 'rtc_enabled':return d.settings_checks?.clock===true?d.rtc?.enabled:null;
  case 'schedule_timezone':return d.settings_checks?.clock===true?d.schedule_timezone:null;
  case 'saved_ota_hostname_prefix':return d.ota_hostname_settings_ok===true?d.ota_hostname_prefix:null;
  case 'history_limit':return d.history_retention?.settings_ok===true?d.history_retention.limit:null;
  case 'display_geometry':return {controller:d.display?.controller,rotation:d.display?.rotation,offset:d.display?.offset};
 }
}
function sameSetting(a,b){
 return a===b||!!(a&&b&&typeof a==='object'&&onlyFields(b,...Object.keys(a))&&Object.keys(a).every(k=>a[k]===b[k]));
}
function currentStep(step){
 return connected&&!coreChanged&&confirmedPause(state)&&state?.equipment_settings_ok===true&&
  state.virtual_sensors?.settings_ok===true&&step.cube_id===state.cube_id&&step.boot_session_id===state.boot_session_id&&
  isUint32(step.expected_revision)&&step.expected_revision===state.equipment_revision&&
  isUint32(step.expected_dependency_revision)&&step.expected_dependency_revision===state.virtual_sensors.revision&&
  validSetting(step.scope,step.value)&&sameSetting(step.expected,currentSetting(step.scope));
}
function gateSettingReview(){
 const file=el('settingFile');
 file.disabled=busy||!connected||coreChanged||!confirmedPause(state);
 if(settingDraft&&!currentStep(settingDraft)){
  settingDraft=null;file.value='';
  uiNote('settingReviewText','stepChanged');
 }
 el('applySetting').disabled=busy||!settingDraft;
}
async function previewSetting(file){
 const generation=++settingRead,label=el('settingReviewText');
 settingDraft=null;label.textContent='';gateSettingReview();
 if(!file)return;
 try{
  if(file.size>2048)throw Error();
  const step=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer()));
  if(generation!==settingRead)return;
  if(!onlyFields(step,'format','version','scope','cube_id','boot_session_id','expected_revision',
    'expected_dependency_revision','expected','value')||step.format!=='grova-restore-setting'||step.version!==1||
    typeof step.scope!=='string'||!Object.hasOwn(settingNames,step.scope)||!validSetting(step.scope,step.expected)||
    sameSetting(step.expected,step.value)||!currentStep(step))throw Error();
  settingDraft=step;
  translatedNote(label,()=>uiFormat('stepReview',{name:uiText(settingNames[step.scope]),
   current:JSON.stringify(step.expected),next:JSON.stringify(step.value)})+
   (step.scope==='history_limit'?' · '+uiText('stepLoss'):''));
 }catch{
  if(generation===settingRead)uiNote(label,'stepInvalid');
 }
 gateSettingReview();
}
async function applyReviewedSetting(){
 gateSettingReview();
 if(!settingDraft||busy||!confirm(el('settingReviewText').textContent+'\n'+uiText('stepConfirm')))return;
 const {scope,expected,value,boot_session_id,expected_revision,expected_dependency_revision}=settingDraft;
 settingDraft=null;++settingRead;el('settingFile').value='';
 uiNote('settingReviewText','stepNext');
 await send({cmd:'restore_setting',scope,expected,value,boot_session_id,expected_revision,
  expected_dependency_revision,confirm:true});
}
const restoreCheckPending={equipment:false,virtual:false};
const restoreChecks={equipment:null,virtual:null};
// A failed optional preview stays blocked for that file, including after a retry
// or a temporary disconnect. A newly selected file has its own review.
const blockedRestores=new WeakSet(),storageEvidence=new WeakSet();
function restoreSpaceProblem(data,label,backup){
 if(!Object.hasOwn(data,'nvs')&&!storageEvidence.has(backup))return false;
 storageEvidence.add(backup);
 const n=data.nvs,initial=n&&Object.hasOwn(n,'initial_budget_entries');
 if(!n||Object.keys(n).length!==(initial?4:3)||!isUint32(n.record_bytes)||!n.record_bytes||n.record_bytes>16384||
    initial&&(data.scope!=='equipment'||n.initial_budget_entries!==6)||
    n.minimum_entries!==2+Math.ceil(n.record_bytes/32)+(initial?6:0)||!isUint32(n.free_entries)){
  uiNote(label,'restoreSpaceUnknown');
  return true;
 }
 if(n.free_entries>=n.minimum_entries)return false;
 uiNote(label,'restoreSpaceLow',{required:n.minimum_entries,free:n.free_entries});
 return true;
}
function invalidateRestoreCheck(key){
 const check=restoreChecks[key];
 if(!check)return;
 const virtual=key==='virtual',backup=virtual?virtualBackupDraft?.backup:backupDraft;
 if(connected&&backup===check.backup&&state?.cube_id===check.cube&&state?.boot_session_id===check.boot&&
    state?.equipment_revision===check.equipment&&state?.virtual_sensors?.revision===check.sensors)return;
 restoreChecks[key]=null;
 el(virtual?'virtualBackupCheck':'equipmentBackupCheck').textContent='';
}
async function checkRestoreBackup(virtual){
 const key=virtual?'virtual':'equipment',scope=virtual?'virtual_sensors':'equipment';
 if(el(virtual?'checkVirtualBackup':'checkEquipmentBackup').disabled)return;
 const backup=virtual?virtualBackupDraft.backup:backupDraft;
 const context=virtual?virtualBackupDraft.context:equipmentBackupContext;
 if(!currentRestoreContext(context))return;
 const check={backup,...context},boot=check.boot;
 const expected=virtual?check.sensors:check.equipment;
 const label=el(virtual?'virtualBackupCheck':'equipmentBackupCheck');
 restoreChecks[key]=check;
 blockedRestores.add(backup);
 restoreCheckPending[key]=true;gateControls();
 uiNote(label,'restoreBusy');
 try{
  const {response,data}=await apiRequest('/api/v1/configuration/restore/preview',{method:'POST',
   headers:{'Content-Type':'application/json'},body:JSON.stringify({expected_revision:expected,backup})});
  invalidateRestoreCheck(key);
  if(restoreChecks[key]!==check)return;
  if(!response.ok||data?.valid!==true||data.scope!==scope||data.expected_revision!==expected||data.boot_session_id!==boot){
   const reason=typeof data?.message==='string'?data.message:'';
   const issue=data?.missing_virtual_reference;
   const namedSource=/^virtual\/(?:[0-9a-f]{12}|[0-9a-f]{16})\/[1-9]\d{0,9}$/i;
   const known=!virtual&&data?.scope===scope&&typeof issue?.source==='string'&&namedSource.test(issue.source);
   // Older Cores report a missing source only in the German message.
   const legacy=/^Virtueller Sensor fehlt: ([^.\s]+)\./.exec(reason)?.[1];
   if(known&&issue.kind==='signal'&&namedRuleQuantities.includes(issue.signal)){
    translatedNote(label,()=>uiFormat('restoreSignal',{source:issue.source,signal:uiSignal(issue.signal)}));
   }else if(known&&issue.kind==='sensor')uiNote(label,'restoreMissing',{source:issue.source});
   else if(!virtual&&legacy&&namedSource.test(legacy))uiNote(label,'restoreMissing',{source:legacy});
   else uiNote(label,reason?'restoreReason':'restoreFailed',{reason});
   return;
  }
  if(restoreSpaceProblem(data,label,backup))return;
  blockedRestores.delete(backup);
  uiNote(label,'restoreOk',{revision:expected});
 }catch{if(restoreChecks[key]===check)uiNote(label,'restoreFailed');}
 finally{restoreCheckPending[key]=false;gateControls();}
}
async function previewVirtualBackup(file){
 el('virtualBackupCheck').textContent='';
 const serial=++virtualBackupRequest,context=restoreContext();
 const status=el('virtualBackupStatus');
 virtualBackupDraft=null;
 gateVirtualBackup();
 if(!file)return uiNote(status,'noBackup');
 if(file.size>restoreFileKiB*1024)return uiNote(status,'restoreLarge',{size:restoreFileKiB});
 uiNote(status,'restoreRead');
 try{
  const backup=JSON.parse(await file.text());
  if(serial!==virtualBackupRequest)return;
  if(backup.format!=='grova-virtual-climate'||![1,2,3,4,5,6,7].includes(backup.version)||
     'grova-core-'+backup.controller!==state?.cube_id||!Array.isArray(backup.items)||
     backup.items.length>state.virtual_sensors.capacity||
     !backup.items.every(item=>item&&typeof item.name==='string')){
   return uiNote(status,'restoreWrongCore');
  }
  if(!validClimateGraph(backup.items,undefined,undefined,backup.version))return uiNote(status,'restoreDewGraph');
  if(!fitsRestoreRequest(backup,context,true))return uiNote(status,'restoreRequestLarge',{size:restoreRequestKiB});
  if(!currentRestoreContext(context))return uiNote(status,'restoreStale');
  virtualBackupDraft={backup,context};
  uiNote(status,'restoreSensorInfo',{count:backup.items.length,
   names:backup.items.length?' · '+backup.items.map(item=>item.name).join(', '):''});
 }catch{if(serial===virtualBackupRequest)uiNote(status,'restoreBadFile');}
 gateVirtualBackup();
}
async function resetVirtualSensors(){
 if(el('resetVirtualSensors').disabled)return;
 const revision=state.virtual_sensors.revision;
 if(!confirm(uiText('resetNamedConfirm')))return;
 const saved=await send({cmd:'reset_virtual_sensors',confirm:true,boot_session_id:state.boot_session_id,expected_revision:revision});
 if(saved||lastCommandUncertain){
  virtualBackupDraft=null;
  el('virtualBackupFile').value='';
  const key=saved?'resetNamedDone':'resetNamedUnknown';
  uiNote('message',key);
  uiNote('virtualBackupStatus',key);
 }
 gateVirtualBackup();
}
async function importVirtualSensors(){
 if(el('restoreVirtualBackup').disabled||!currentRestoreContext(virtualBackupDraft?.context))return;
 const {backup,context}=virtualBackupDraft;
 const saved=await send(restoreCommand(backup,context,true));
 if(saved||lastCommandUncertain){
  virtualBackupDraft=null;
  el('virtualBackupFile').value='';
  uiNote('virtualBackupStatus',saved?'restoreNamedDone':'restoreNamedUnknown');
 }
 gateVirtualBackup();
}
function sensorCounts(d){
 const records=items=>Array.isArray(items)?items.filter(item=>item&&typeof item==='object'&&!Array.isArray(item)):[];
 const devices=records(d.devices),virtual=d.virtual_sensors;
 return {
  physical_detected:devices.length,
  physical_ready:devices.filter(sensor=>sensor.valid===true).length,
  virtual_configured:virtual?.settings_ok!==false&&Array.isArray(virtual?.items)?records(virtual.items).length:null
 };
}
function ruleInputCounts(d){
 const ruleInputs={valid:0,unavailable:0,pending:0};
 for(const devices of [d.equipment,d.fan_ports]){
  if(!Array.isArray(devices))continue;
  for(const device of devices){
   if(!device||device.enabled!==true||device.mode!=='automatic'||!Array.isArray(device.automation?.rules))continue;
   for(const [index,rule] of device.automation.rules.entries()){
    if(!rule||typeof rule!=='object'||Array.isArray(rule))continue;
    const input=device.automation_status?.rules?.[index]?.input_state;
    if(input==='OK')++ruleInputs.valid;
    else if(['MISSING','STALE','INVALID'].includes(input))++ruleInputs.unavailable;
    else ++ruleInputs.pending;
   }
  }
 }
 return ruleInputs;
}
function imageDigest(value){
 return typeof value==='string'&&value.length===64&&!/[^0-9a-f]/i.test(value)&&!/^0+$/.test(value)?value:null;
}
const bootCaptions={
 language:['Sprache für Diagnose, Timer und Update','Diagnostics, timer and update language'],
 hostname:['OTA-Hostname','OTA hostname'],
 prefixTitle:['Lokaler OTA-Hostname','Local OTA hostname'],
 prefixLabel:['Namenspräfix','Name prefix'],
 prefixHelp:['Kleinbuchstaben, Ziffern und Bindestriche. Leer lassen für GROVA. Die eindeutige Boardkennung folgt automatisch. Wirksam ab dem nächsten Neustart.',
  'Use lowercase letters, digits and hyphens. Leave blank for GROVA. The unique board ID is added automatically. Takes effect at the next restart.'],
 prefixFault:['Das gespeicherte Präfix ist unbestätigt. Der aktuelle OTA-Hostname bleibt bis zum Neustart aktiv. Prüfe das Präfix und speichere es in Pause erneut.',
  'The saved prefix is unconfirmed. The current OTA hostname stays active until restart. Check the prefix and save it again in Pause.'],
 prefixSave:['Namen speichern','Save name'],
 prefixSaved:['Name für den nächsten Neustart gespeichert.','Name saved for the next restart.'],
 prefixRejected:['Speichern abgelehnt. Pause, Präfix und Speicher prüfen.','Save rejected. Check Pause, prefix and storage.'],
 commandUncertain:['Antwort fehlt. Ausführung unklar. Keine automatische Wiederholung.','No response. Command status unknown. No automatic retry.'],
 fanRestored:['Lüfter zurückgesetzt. Der Betrieb bleibt pausiert.','Fan reset. Operation remains paused.'],
 fanRejected:['Pause, Start und betroffenen Lüfter prüfen.','Check Pause, boot session and affected fan.'],
 fanStorage:['Pause oder Lüftereinstellungen konnten nicht gespeichert werden.','Could not save Pause or fan settings.'],
 testAccepted:['Testbefehl angenommen.','Test command accepted.'],
 downloadLimit:['Diagnosedaten überschreiten das Downloadlimit von 4.096 Byte.','Diagnostics exceed the download limit of 4,096 bytes.'],
 watchTitle:['OTA-Übertragung beobachten','Monitor OTA transfer'],
 watchHelp:['Vor dem Update öffnen. Die Anzeige wartet bis zu zwei Minuten. Die Übertragung wird separat gestartet.',
  'Open before updating. The monitor waits up to two minutes. Start the transfer separately.'],
 watchStart:['Anzeige starten','Start monitoring'],
 watchStop:['Anzeige beenden','Stop monitoring'],
 watchBytes:['Übertragene Firmware','Firmware transferred'],
 watchConnecting:['Verbindung wird aufgebaut…','Connecting…'],
 watchBusy:['Anzeige belegt oder OTA nicht verfügbar.','Monitor busy or OTA unavailable.'],
 watchWaiting:['Warte auf OTA-Übertragung…','Waiting for OTA transfer…'],
 watchChecking:['Abschluss wird geprüft.','Checking completion.'],
 watchFailed:['Übertragung fehlgeschlagen. OTA-Diagnose prüfen.','Transfer failed. Check OTA diagnostics.'],
 watchFinished:['Übertragung abgeschlossen. Nach dem Neustart Firmware und Boot-Status prüfen.',
  'Transfer complete. After restart, check the firmware and boot status.'],
 watchInterrupted:['Anzeige unterbrochen. Update-Status am Core prüfen.','Monitoring interrupted. Check update status on the Core.'],
 watchStopped:['Anzeige beendet.','Monitoring stopped.'],
 resumeWait:['Automatischer Wiederanlauf wartet','Automatic restart pending'],
 cutoff:['Digitale Zeitabschaltungen','Timed digital cutoffs'],
 timerLag:['Firmware-Timerverzögerung (zuletzt / Maximum)','Firmware timer lag (last / peak)'],
 portLag:['Abschaltungen / letzte Timerverzögerung','Cutoffs / last timer lag'],
 invalidTimer:['Nicht prüfbar','Cannot verify'],
 offline:['Keine aktuellen Startdaten verfügbar.','Current boot data unavailable.'],
 reset:['Letzte Neustartursache','Last reset reason'],
 slot:['Startpartition (SDK)','Boot slot (SDK)'],
 valid:['gültig','valid'],invalid:['ungültig','invalid'],aborted:['abgebrochen','aborted'],
 fresh:['neu','new'],pending:['Prüfung offen','Verification pending'],absent:['ohne Eintrag','no entry'],
 check:['Startprüfung','Boot check'],accepted:['Anwendung akzeptiert','Application accepted'],
 unspecified:['Keine Angabe zur Annahme','Acceptance not reported'],
 confirmationUnknown:['Startbestätigung nicht prüfbar','Cannot verify boot confirmation'],
 stateUnknown:['Status unbekannt','Status unknown'],safetyFailed:['Startprüfung fehlgeschlagen','Boot check failed'],
 confirmationFailed:['Bestätigung fehlgeschlagen','Confirmation failed'],
 rollback:['Update-Rückkehr','Update rollback'],
 rollbackReturned:['Update fehlgeschlagen. Vorherige Firmware gestartet.','Update failed. Previous firmware started.'],
 rollbackUnavailable:['Rückkehr nicht bestätigt. Ausgänge gesperrt.','Rollback unconfirmed. Outputs blocked.'],
 rollbackFailed:['Rückkehr fehlgeschlagen. Ausgänge gesperrt.','Rollback failed. Outputs blocked.'],
 elf:['Firmware-Fingerabdruck (ELF SHA-256)','Firmware fingerprint (ELF SHA-256)'],
 image:['Laufendes Image (SHA-256)','Running image (SHA-256)'],
 unavailable:['Nicht verfügbar','Unavailable'],nvs:['NVS beim Start','NVS at boot'],
 used:['belegt','used'],free:['frei','free'],total:['gesamt','total'],spaces:['Namensräume','namespaces'],
 records:['Lokale Datensätze','Local records'],stored:['gespeichert','saved'],empty:['leer','empty'],
 unreadable:['Nicht lesbar','Unreadable'],phase:['Phasenzeit','Phase time'],meters:['Verbrauchszähler','Usage meters'],
 unchecked:['Stand nicht prüfbar','Cannot verify progress'],dirty:['Ungespeicherte Änderungen','Unsaved changes'],
 saved:['Gespeichert','Saved'],noPlan:['Kein Plan','No plan'],counting:['Zählt noch','Still counting'],
 noMeters:['Keine Zähler','No meters'],failed:['Letzter OTA-Abbruch','Last OTA failure'],
 pumps:['Pumpenschutz im Speicher','Pump protection records'],
 manual_events:['Manuelle Starts','Manual starts'],scheduled_runs:['Zeitplan und Sensorstarts','Scheduled and sensor starts'],
 pump_budget:['Tagesbudget','Daily budget'],unused:['Unbenutzt','Unused'],
 pumpUnknown:['Pumpenschutz im Speicher nicht prüfbar. Vor dem Update die Einträge prüfen.',
  'Cannot verify pump protection records. Check them before updating.'],
 planReader:['Update und Wiederherstellung benötigen Firmware mit Unterstützung für Schema 3. Die Gerätesicherung enthält diese Einträge nicht.',
  'Both the update and the recovery image must support schema 3. The equipment backup excludes these records.'],
 pause:['Pause oder Gerätespeicher nicht bestätigt','Pause or device storage unconfirmed'],
 target:['Nur Anwendungsupdates zulässig','Only application updates are allowed'],
 rejected:['Founder-Firmware konnte nicht bestätigt werden','Could not verify Founder firmware'],
 auth:['Authentifizierung fehlgeschlagen','Authentication failed'],
 begin:['Update konnte nicht gestartet werden','Could not start update'],
 connect:['Verbindung fehlgeschlagen','Connection failed'],
 receive:['Empfang fehlgeschlagen','Receive failed'],
 end:['Update-Abschluss fehlgeschlagen','Update finalization failed'],
 otherError:['Unbekannter Fehler','Unknown error'],
 failures:['OTA-Fehler seit Start','OTA failures since boot'],
 failureUnknown:['Fehlerangaben zum Update nicht prüfbar','Cannot verify OTA failure details'],
 transfer:['Letzter fehlgeschlagener OTA-Transfer','Last failed OTA transfer'],
 written:[' Bytes geschrieben',' bytes written'],
 note:['Für die Update-Abnahme neuen Start, Image, Konfiguration und Pause separat vergleichen.',
  'To verify an update, check the new boot, running image, configuration and Pause separately.']
};
let bootLanguage='de';
function localizedCaption(catalog,key,lang){
 const pair=Object.hasOwn(catalog,key)&&catalog[key];
 return pair?.[lang==='en'?1:0]||pair?.[0]||eventLanguages[lang].unknown;
}
function bootText(key){return localizedCaption(bootCaptions,key,bootLanguage);}
function clearBootEvidence(){
 renderOutputReadings(state);
 el('bootEvidence')?.remove();
 el('bootUnavailable').hidden=false;
}
function setBootLanguage(value,save=false){
 bootLanguage=value==='en'?'en':'de';
 if(save)syncUiLanguage();
 el('bootLanguage').value=bootLanguage;
 el('bootLanguageBar').lang=bootLanguage;
 el('bootLanguageLabel').textContent=bootText('language');
 el('bootUnavailable').textContent=bootText('offline');
 renderOtaLanguage();
 renderSystemLanguage();
 if(save){try{localStorage.setItem('grova.bootLanguage',bootLanguage);}catch{}}
}
function validMeterWindow(item){
 if(!validCommandUsage(item)||item.starts===0xffffffff||
    !validCommandUsage({starts:item.saved_starts,on_ms:item.saved_on_ms})||
    item.on_ms<item.saved_on_ms||item.starts<item.saved_starts)return false;
 // A new window always starts with the digital output off.
 if(item.state==='saved')return item.on_ms===item.saved_on_ms&&item.starts===item.saved_starts;
 return item.state==='counting'&&(item.on_ms===item.saved_on_ms||item.starts>item.saved_starts);
}
function localProgress(section,record,phase){
 const unknown=bootText('unchecked'),changed=bootText('dirty'),saved=bootText('saved');
 if(!record||section?.settings_ok!==true||section.revision!==record[0])return unknown;
 if(phase){
  const p=section;
  if(p.count===0)return ['armed','counting','unsaved','active_s','saved_active_s'].some(k=>Object.hasOwn(p,k))?
   unknown:bootText('noPlan');
  if(!p.revision||!isUint32(p.count)||p.count>16||!isUint32(p.active_s)||!isUint32(p.saved_active_s)||
     typeof p.unsaved!=='boolean'||typeof p.counting!=='boolean'||typeof p.armed!=='boolean')return unknown;
  if(p.counting)return bootText('counting');
  return p.unsaved||p.active_s!==p.saved_active_s?changed:saved;
 }
 const meters=section.items;
 if(!Array.isArray(meters)||meters.length>3)return unknown;
 if(!meters.length)return bootText('noMeters');
 const available=new Set(['OUT12_1','OUT5_1','OUT12_2']);
 let dirty=false;
 for(const item of meters){
  if(!section.revision||!available.delete(item?.output)||!validMeterWindow(item))return unknown;
  if(item.on_ms!==item.saved_on_ms||item.starts!==item.saved_starts)dirty=true;
 }
 return dirty?changed:saved;
}
function renderPumpRecords(panel,d){
 if(!Object.hasOwn(d,'pump_records'))return;
 const records=d.pump_records,checks=d.equipment_storage_checks;
 const schemas={manual_events:[0,1],scheduled_runs:[0,2,3],pump_budget:[0,1]};
 const fields=Object.keys(schemas);
 const readable=key=>checks===undefined||(checks&&typeof checks==='object'&&!Array.isArray(checks)&&
  (!Object.hasOwn(checks,key)||checks[key]===true));
 const valid=records&&typeof records==='object'&&Object.keys(records).length===fields.length&&
  readable('storage')&&fields.every(key=>{
   const pair=records[key];
   return readable(key)&&Array.isArray(pair)&&pair.length===2&&pair.every(isUint32)&&
    schemas[key].includes(pair[0])&&(pair[0]!==0||pair[1]===0);
  });
 const heading=document.createElement('h4');
 heading.textContent=bootText('pumps');
 panel.append(heading);
 if(valid){
  for(const key of fields){
   const schema=records[key][0];
   row(panel,bootText(key),schema?'Schema '+schema:bootText('unused'));
  }
  if(records.scheduled_runs[0]!==3)return;
 }
 const note=document.createElement('p');
 note.className='notice';
 note.textContent=bootText(valid?'planReader':'pumpUnknown');
 panel.append(note);
}
function renderOtaFailure(panel,d,language,number){
 const t=bootText,count=d.ota_failure_count,progress=d.ota_last_failed_transfer;
 const phase=d.ota_last_error,known=new Map([['PAUSE','pause'],['TARGET','target'],['IMAGE','rejected'],
  ['AUTH','auth'],['BEGIN','begin'],['CONNECT','connect'],['RECEIVE','receive'],['END','end'],['UNKNOWN','otherError']]);
 const reported=Object.hasOwn(d,'ota_last_error'),counted=Object.hasOwn(d,'ota_failure_count');
 if((reported&&!known.has(phase))||(counted&&(!isUint32(count)||(count>0)!==reported))||
    (Object.hasOwn(d,'ota_last_failed_transfer')&&(
     !counted||!['CONNECT','RECEIVE','END','IMAGE'].includes(phase)||
     !isUint32(progress?.written_bytes)||!isUint32(progress?.total_bytes)||!progress.total_bytes||
     progress.written_bytes>progress.total_bytes||(phase==='CONNECT'&&progress.written_bytes!==0)||
     (phase==='IMAGE'&&progress.written_bytes!==progress.total_bytes)))){
  row(panel,t('failed'),t('failureUnknown'));
  return;
 }
 if(counted&&count)row(panel,t('failures'),number(count));
 if(reported)row(panel,t('failed'),t(known.get(phase)));
 if(progress)row(panel,t('transfer'),number(progress.written_bytes)+language.of+number(progress.total_bytes)+t('written'));
}
function renderBootEvidence(d){
 const panel=document.createElement('div');
 panel.id='bootEvidence';
 panel.lang=bootLanguage;
 const language=eventLanguages[bootLanguage],t=bootText;
 const number=n=>n.toLocaleString(language.locale);
 if(d.reset_reason)row(panel,t('reset'),Object.hasOwn(language.resets,d.reset_reason)?
  language.resets[d.reset_reason]:language.unknown);
 if(d.ota_ready===true&&typeof d.ota_hostname==='string'&&/^(?:GROVA|[a-z0-9](?:[a-z0-9-]{0,22}[a-z0-9])?)-[0-9A-F]{12}$/.test(d.ota_hostname)){
  row(panel,t('hostname'),d.ota_hostname+'.local');
 }
 const ota=d.firmware_ota,slot=ota?.running_slot,validSlot=['ota_0','ota_1'].includes(slot);
 const states=new Map([['valid','valid'],['invalid','invalid'],['aborted','aborted'],
  ['new','fresh'],['pending_verify','pending'],['not_recorded','absent']]);
 const acceptance=new Map([['pending','pending'],['state_unavailable','stateUnknown'],
  ['safety_failed','safetyFailed'],['confirmation_failed','confirmationFailed']]);
 row(panel,t('slot'),validSlot?slot+' · '+t(states.get(ota.state)):language.unknown);
 let confirmation='unspecified';
 if(ota&&Object.hasOwn(ota,'sdk_only'))confirmation='confirmationUnknown';
 else if(ota&&Object.hasOwn(ota,'acceptance')){
  confirmation=validSlot&&ota.state==='valid'&&ota.acceptance==='accepted'?'accepted':
   acceptance.get(ota.acceptance)||'confirmationUnknown';
 }
 row(panel,t('check'),t(confirmation));
 const recovery=new Map([['returned','rollbackReturned'],['unavailable','rollbackUnavailable'],
  ['request_failed','rollbackFailed']]);
 if(recovery.has(d.ota_rollback)){
  const returned=d.ota_rollback==='returned';
  const consistent=returned?validSlot&&ota.state==='valid'&&confirmation==='unspecified':
   ['stateUnknown','safetyFailed','confirmationFailed'].includes(confirmation);
  row(panel,t('rollback'),consistent?t(recovery.get(d.ota_rollback)):t('confirmationUnknown'));
 }
 const elf=imageDigest(d.firmware_elf_sha256);
 if(elf)row(panel,t('elf'),elf);
 row(panel,t('image'),imageDigest(d.firmware_image_sha256)||t('unavailable'));
 const n=d.boot_nvs;
 const known=n&&[n.used_entries,n.free_entries,n.total_entries,n.namespace_count].every(isUint32)&&
  n.total_entries>0&&n.namespace_count<=n.used_entries&&n.used_entries+n.free_entries<=n.total_entries;
 row(panel,t('nvs'),known?number(n.used_entries)+' '+t('used')+' · '+number(n.free_entries)+' '+t('free')+' · '+
  number(n.total_entries)+' '+t('total')+' · '+number(n.namespace_count)+' '+t('spaces'):t('unavailable'));
 const keys=['profile_phase','usage_meters','sensor_offsets'];
 const records=keys.map(key=>d.local_records?.[key]).map(pair=>Array.isArray(pair)&&pair.length===2&&
  pair.every(isUint32)&&(pair[0]||!pair[1])?pair:null);
 const saved=records.filter(pair=>pair?.[0]).length;
 row(panel,t('records'),records.every(Boolean)?saved+' '+t('stored')+' · '+(keys.length-saved)+' '+t('empty'):t('unreadable'));
 row(panel,t('phase'),localProgress(d.profile_phase,records[0],true));
 row(panel,t('meters'),localProgress(d.usage_meters,records[1],false));
 renderPumpRecords(panel,d);
 const blocker=scheduleResumeBlockerLabel(d);
 if(blocker)row(panel,t('resumeWait'),blocker);
 const timer=statusCutoffDiagnostics(d);
 if(timer){
  row(panel,t('cutoff'),number(timer.deadline_count));
  if(timer.deadline_count)row(panel,t('timerLag'),number(timer.last_lag_us)+' µs / '+number(timer.max_lag_us)+' µs');
  for(const [id,port] of Object.entries(timer.outputs||{}))
   row(panel,id+' · '+t('portLag'),number(port.deadline_count)+' / '+number(port.last_lag_us)+' µs');
 }else if(Object.hasOwn(d,'timed_digital_cutoff')){
  row(panel,t('cutoff'),t('invalidTimer'));
 }
 renderOtaFailure(panel,d,language,number);
 const note=document.createElement('p');
 note.className='sub';
 note.textContent=t('note');
 panel.append(note);
 el('bootUnavailable').hidden=true;
 el('bootEvidence')?.remove();
 el('system').prepend(panel);
}
function mqttConnectTiming(mqtt){
 const last=mqtt?.last_connect_ms,max=mqtt?.max_connect_ms;
 if(!Number.isSafeInteger(last)||!Number.isSafeInteger(max)||last<0||max<last)return null;
 return {last_connect_ms:last,max_connect_ms:max};
}
const mqttTransportFailureKeys=['broker_lookup_failures','receive_budget_disconnects','transport_write_failures'];
const isUint32=value=>Number.isInteger(value)&&value>=0&&value<=0xffffffff;
const httpDiagnosticRoutes={
 history:['live','daily','weekly','monthly','summary','sensor_series'],
 preview:['automation_saved','automation_draft','profile_bindings','profile_import','climate_score','restore','sensor_redundancy','history_recipe','pid'],
 snapshot:['events','signals','equipment_configuration','virtual_sensor_configuration','dashboard_layout','memory_blocks','sensor_descriptors']
};
const statusWriteReasons=['no_socket','deadline','zero_write','socket_error'];
function httpInputDiagnostics(value){
 const fields=['slots','external_slots','active','max_active','complete','rejected','idle','timeouts','disconnected','errors','max_elapsed_ms','max_step_us'];
 if(!fields.every(key=>isUint32(value?.[key]))||value.slots>2||value.external_slots>value.slots||
    value.active>value.max_active||value.max_active>value.slots)return null;
 return Object.fromEntries(fields.map(key=>[key,value[key]]));
}
function statusWriteFailure(value){
 if(typeof value?.reason!=='string'||!statusWriteReasons.includes(value.reason)||
    !isUint32(value.requested_bytes)||!isUint32(value.accepted_bytes)||value.accepted_bytes>=value.requested_bytes)return null;
 const result={reason:value.reason,requested_bytes:value.requested_bytes,accepted_bytes:value.accepted_bytes};
 if(['header','body'].includes(value.phase))result.phase=value.phase;
 return result;
}
function httpRouteSendDiagnostics(status){
 const totals={};
 for(const [group,routes] of Object.entries(httpDiagnosticRoutes)){
  const timings=status[group+'_http_timing'];
  if(!timings||typeof timings!=='object'||Array.isArray(timings))continue;
  const observed=routes.filter(route=>Object.hasOwn(timings,route)).map(route=>timings[route]);
  if(observed.length&&observed.every(timing=>isUint32(timing?.send_failure_count)&&
      isUint32(timing.response_count)&&timing.send_failure_count<=timing.response_count)){
   totals[group]=observed.reduce((sum,timing)=>sum+timing.send_failure_count,0);
  }
 }
 return Object.keys(totals).length?totals:null;
}
function cutoffCounters(cutoff){
 const count=cutoff?.deadline_count,last=cutoff?.last_lag_us,max=cutoff?.max_lag_us;
 if(!isUint32(count)||count===0xffffffff||!isUint32(last)||!isUint32(max)||max<last||
    (!count&&max)||(count===1&&last!==max))return null;
 return {deadline_count:count,last_lag_us:last,max_lag_us:max};
}
function statusCutoffDiagnostics(d){
 const timer=timedCutoffDiagnostics(d.timed_digital_cutoff);
 if(!timer?.deadline_count)return timer;
 // Old snapshots can lack usage. Check every supplied digital start
 // count before displaying the corresponding expiration totals.
 let starts=0,complete=true;
 for(const id of ['OUT12_1','OUT5_1','OUT12_2']){
  const rows=Array.isArray(d.outputs)?d.outputs.filter(row=>row?.id===id):[];
  if(rows.length>1)return null;
  const row=rows[0];
  if(!row||!Object.hasOwn(row,'commanded_usage_since_boot')){complete=false;continue;}
  const usage=row.commanded_usage_since_boot;
  if(!validCommandUsage(usage)||timer.outputs?.[id]?.deadline_count>usage.starts)return null;
  starts+=usage.starts;
 }
 return complete&&timer.deadline_count>starts?null:timer;
}
function timedCutoffDiagnostics(cutoff){
 const total=cutoffCounters(cutoff);
 if(!total)return null;
 // Earlier builds report only the aggregate. A supplied breakdown
 // must explain the whole snapshot before it can be shown or exported.
 if(!Object.hasOwn(cutoff,'outputs'))return total;
 const ports=cutoff.outputs;
 if(!ports||typeof ports!=='object'||Array.isArray(ports))return null;
 let count=0,peak=0,latest=total.deadline_count===0;
 for(const [id,raw] of Object.entries(ports)){
  if(!['OUT12_1','OUT5_1','OUT12_2'].includes(id))return null;
  const port=cutoffCounters(raw);
  if(!port?.deadline_count)return null;
  count+=port.deadline_count;
  peak=Math.max(peak,port.max_lag_us);
  if(port.last_lag_us===total.last_lag_us)latest=true;
  (total.outputs??={})[id]=port;
 }
 if(count!==total.deadline_count||peak!==total.max_lag_us||!latest)return null;
 return total;
}
function mqttTransportDiagnostics(mqtt){
 const values={};
 if(isUint32(mqtt?.retry_remaining_ms)&&mqtt.retry_remaining_ms<=300000)values.retry_remaining_ms=mqtt.retry_remaining_ms;
 for(const key of ['broker_lookup_pending','tcp_connect_pending','broker_handshake_pending','tls_handshake_pending','tls_clock_ready']){
  if(typeof mqtt?.[key]==='boolean')values[key]=mqtt[key];
 }
 for(const phase of ['broker_lookup','tcp_connect','tls_handshake']){
  const lastKey='last_'+phase+'_ms',maxKey='max_'+phase+'_ms';
  const last=mqtt?.[lastKey],max=mqtt?.[maxKey];
  if(isUint32(last)&&isUint32(max)&&max>=last){
   values[lastKey]=last;
   values[maxKey]=max;
  }
 }
 for(const key of [...mqttTransportFailureKeys,'tcp_connect_failures','tls_failures','minimum_free_mqtt_connect_stack',
  'receive_frame_disconnects','session_count']){
  if(isUint32(mqtt?.[key]))values[key]=mqtt[key];
 }
 return Object.keys(values).length?values:null;
}
const mqttTelemetryFailureKeys=['build_failures','oversize_skips','publish_failures'];
function mqttTelemetryDiagnostics(mqtt,virtual=false){
 const values={};
 const timing=virtual?mqtt?.virtual_telemetry_timing:mqtt?.telemetry_timing;
 for(const [lastKey,maxKey] of [['last_build_us','max_build_us'],['last_send_us','max_send_us'],['last_bytes','max_bytes']]){
  const last=timing?.[lastKey],max=timing?.[maxKey];
  if(!isUint32(max)||(isUint32(last)&&last>max))continue;
  values[maxKey]=max;
  if(isUint32(last))values[lastKey]=last;
 }
 const failureSource=virtual?timing:mqtt;
 for(const field of mqttTelemetryFailureKeys){
  const key=virtual?field:'telemetry_'+field;
  if(isUint32(failureSource?.[key]))values[key]=failureSource[key];
 }
 const publishKey=virtual?'virtual_telemetry_published_count':'telemetry_published_count';
 if(isUint32(mqtt?.[publishKey]))values[publishKey]=mqtt[publishKey];
 const compact=mqtt?.telemetry_compact_published_count;
 if(!virtual&&isUint32(compact)&&compact<=values.telemetry_published_count){
  values.telemetry_compact_published_count=compact;
 }
 return Object.keys(values).length?values:null;
}
const muxStates=['unknown','absent','isolation_required','available'];
const scheduleResumeBlockerLabels={
 NO_AUTOMATION:['Keine aktive Automatisierung','No active automation'],
 WAIT_TIME:['Uhrzeit fehlt','Clock unavailable'],OUTPUT_TEST:['Ausgangstest aktiv','Output test active'],
 STORAGE:['Einstellungen oder Speicher prüfen','Check settings or storage'],
 OUTPUT_INIT:['Ausgangstreiber nicht bereit','Output drivers unavailable'],
 OTA:['Ausgänge nach Firmwareupdate gesperrt','Outputs locked after firmware update'],
 SETUP:['WLAN-Einrichtung aktiv','Wi-Fi setup active']};
function scheduleResumeBlockerLabel(d,lang=bootLanguage){
 const key=d.schedule_resume_blocker;
 return d.schedule_resume_pending===true&&typeof key==='string'&&Object.hasOwn(scheduleResumeBlockerLabels,key)
  ?scheduleResumeBlockerLabels[key][lang==='en'?1:0]:null;
}
function i2cRootDiagnostics(scan){
 const values={};
 if(typeof scan?.mux_state==='string'&&muxStates.includes(scan.mux_state))values.mux_state=scan.mux_state;
 for(const key of ['completed_count','scope_failure_count','transport_failure_count','inventory_age_ms']){
  const value=scan?.[key];
  if(Number.isInteger(value)&&value>=0&&value<=0xffffffff)values[key]=value;
 }
 if(scan?.inventory_age_ms===null&&values.completed_count===0)values.inventory_age_ms=null;
 return Object.keys(values).length?values:null;
}
function validCommandUsage(value){
 return Number.isSafeInteger(value?.on_ms)&&value.on_ms>=0&&isUint32(value.starts)&&
  (value.on_ms===0||value.starts>0);
}
function diagnosticCommandUsage(d){
 const usage={};
 function add(id,row){
  const value=row?.commanded_usage_since_boot;
  if(validCommandUsage(value))
   usage[id]={on_ms:value.on_ms,starts:value.starts};
 }
 for(const id of ['OUT12_1','OUT5_1','OUT12_2','0_10V_OUT_1','0_10V_OUT_2']){
  const rows=Array.isArray(d.outputs)?d.outputs.filter(row=>row?.id===id):[];
  if(rows.length===1)add(id,rows[0]);
 }
 add('FAN1',d.fan1);add('FAN2',d.fan2);
 return usage;
}
function downloadDiagnostics(){
 if(!connected||!state)return;
 const snapshot={format:'grova-diagnostics',version:1,paused:state.rest_mode?.enabled===true};
 const counter=value=>Number.isSafeInteger(value)&&value>=0;
 const counters=['uptime_s','free_heap','minimum_free_heap','largest_free_heap_block','minimum_free_loop_stack',
  'flash_bytes','psram_bytes','free_psram','minimum_free_psram','largest_free_psram_block',
  'missing_virtual_rule_references','unsupported_physical_rule_references'];
 for(const key of counters)if(counter(state[key]))snapshot[key]=state[key];
 if(isUint32(state.task_count)&&state.task_count>0)snapshot.task_count=state.task_count;
 const incoming=httpInputDiagnostics(state.http_input);
 if(incoming)snapshot.http_input=incoming;
 if(isUint32(state.status_http_send_failures))snapshot.status_http_send_failures=state.status_http_send_failures;
 const writeFailure=statusWriteFailure(state.last_status_write_failure);
 if(writeFailure)snapshot.last_status_write_failure=writeFailure;
 const routeSendFailures=httpRouteSendDiagnostics(state);
 if(routeSendFailures)snapshot.http_route_send_failures=routeSendFailures;
 const flags=['healthy','settings_ok','outputs_ready','equipment_settings_ok','oled_present','mux_present',
  'time_synced','wifi_connected','mqtt_connected','pause_save_failed'];
 for(const key of flags)if(typeof state[key]==='boolean')snapshot[key]=state[key];
 const identifiers={
  firmware_build_env:['grova_founder_s3'],hardware_profile:['grova_founder_s3'],
  reset_reason:[...Object.keys(resetLabels),'UNKNOWN'],
  warning:['OK','SETTINGS','OUTPUT_INIT','FAN_FAULT','RESUME_FAILED','PAUSE_SAVE_FAILED','OTA_BOOT'],
  time_source:['none','rtc','ntp','system','manual']
 };
 for(const [key,values] of Object.entries(identifiers))if(values.includes(state[key]))snapshot[key]=state[key];
 const buildFields={
  firmware_version:/^(?:founder-dev\.\d{8}\.\d{1,10}|v\d{1,5}\.\d{1,5}\.\d{1,5})$/,
  firmware_build_date:/^(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [ 0-3]\d \d{4}$/,
  firmware_build_time:/^\d{2}:\d{2}:\d{2}$/
 };
 for(const [key,pattern] of Object.entries(buildFields)){
  const value=state[key];
  if(typeof value==='string'&&value.length<=31&&value===value.trim()&&pattern.test(value))snapshot[key]=value;
 }
 const rssi=state.wifi_rssi_dbm;
 if(Number.isInteger(rssi)&&rssi>=-127&&rssi<0)snapshot.wifi_rssi_dbm=rssi;
 const fingerprint=imageDigest(state.firmware_elf_sha256);
 if(fingerprint)snapshot.firmware_elf_sha256=fingerprint;
 if(state.settings_checks){
  snapshot.settings_checks={};
  for(const key of Object.keys(settingsCheckLabels)){
   const value=state.settings_checks[key];
   if(typeof value==='boolean')snapshot.settings_checks[key]=value;
  }
 }
 const equipmentChecks=['storage','configuration','manual_events','scheduled_runs','pump_budget']
  .filter(key=>typeof state.equipment_storage_checks?.[key]==='boolean')
  .map(key=>[key,state.equipment_storage_checks[key]]);
 if(equipmentChecks.length)snapshot.equipment_storage_checks=Object.fromEntries(equipmentChecks);
 const optionalChecks=Object.keys(optionalSettingsCheckLabels)
  .filter(key=>typeof state.optional_settings_checks?.[key]==='boolean')
  .map(key=>[key,state.optional_settings_checks[key]]);
 if(optionalChecks.length)snapshot.optional_settings_checks=Object.fromEntries(optionalChecks);
 snapshot.sensors=sensorCounts(state);
 const scan=i2cRootDiagnostics(state.i2c_root_scan);
 if(scan)snapshot.i2c_root_scan=scan;
 snapshot.rule_inputs=ruleInputCounts(state);
 const virtualSettingsOk=state.virtual_sensors?.settings_ok;
 if(typeof virtualSettingsOk==='boolean')snapshot.virtual_sensor_settings_ok=virtualSettingsOk;
 const mqttSettingsOk=state.mqtt?.settings_ok;
 if(typeof mqttSettingsOk==='boolean')snapshot.mqtt_settings_ok=mqttSettingsOk;
 const mqttTiming=mqttConnectTiming(state.mqtt);
 if(mqttTiming)snapshot.mqtt_connect=mqttTiming;
 const mqttTelemetry=mqttTelemetryDiagnostics(state.mqtt);
 if(mqttTelemetry)snapshot.mqtt_telemetry=mqttTelemetry;
 const mqttVirtualTelemetry=mqttTelemetryDiagnostics(state.mqtt,true);
 if(mqttVirtualTelemetry)snapshot.mqtt_virtual_telemetry=mqttVirtualTelemetry;
 const mqttTransport=mqttTransportDiagnostics(state.mqtt);
 if(mqttTransport)snapshot.mqtt_transport=mqttTransport;
 if(scheduleResumeBlockerLabel(state))snapshot.schedule_resume_blocker=state.schedule_resume_blocker;
 const timedCutoff=statusCutoffDiagnostics(state);
 if(timedCutoff)snapshot.timed_digital_cutoff=timedCutoff;
 if(counter(state.loop_timing?.last_us)&&counter(state.loop_timing?.max_us)&&
    state.loop_timing.max_us>=state.loop_timing.last_us){
  snapshot.loop_timing={last_us:state.loop_timing.last_us,max_us:state.loop_timing.max_us};
  const peaks=loopStagePeaks(state.loop_timing).filter(([,us])=>counter(us));
  if(peaks.length)snapshot.loop_timing.max_stage_us=Object.fromEntries(peaks);
 }
 const usage=diagnosticCommandUsage(state);
 if(Object.keys(usage).length)snapshot.commanded_usage_since_boot=usage;
 if(!downloadJson(snapshot,'grova-diagnose.json',4096,0))showBootMessage('downloadLimit');
}
async function downloadConfiguration(){
 if(!connected||busy)return;
 try{
  const {response,data}=await apiRequest('/api/v1/configuration',{cache:'no-store'});
  if(!response.ok||data.format!=='grova-core-equipment')throw Error();
  downloadRestoreFile(data,'grova-geraete-regeln.json');
  uiNote('message','restoreDownloaded');
 }catch{uiNote('message','restoreUnavailable');}
}
let profilePreviewGeneration=0,refreshProfileBindingStatus=null,pendingProfileSave=null;
let catalogEntries=[];
async function loadProfileCatalog(){
 const button=el('loadProfileCatalog'),choices=el('profileCatalogChoices'),status=el('profileCatalogStatus');
 if(button.disabled)return;
 button.disabled=true;
 choices.hidden=true;
 catalogEntries=[];
 uiNote(status,'catLoading');
 const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),5000);
 try{
  const response=await fetch('/api/v1/profiles/catalog',{
   cache:'no-store',redirect:'error',signal:controller.signal
  });
  if(!response.ok||!response.body)throw Error();
  const reader=response.body.getReader(),decoder=new TextDecoder('utf-8',{fatal:true});
  let raw='',size=0;
  for(;;){
   const {done,value}=await reader.read();
   if(done)break;
   size+=value.byteLength;
   if(size>65536)throw Error();
   raw+=decoder.decode(value,{stream:true});
  }
  const catalog=JSON.parse(raw+decoder.decode());
  if(catalog?.format!=='grova-bundled-profile-catalog'||catalog.schema_version!==1||
     !Array.isArray(catalog.profiles)||!catalog.profiles.length||catalog.profiles.length>24)throw Error();
  const metadata=['id','version','name','category','author','license'],identities=new Set();
  const select=el('profileCatalogEntry');
  const options=catalog.profiles.map((entry,index)=>{
   if(typeof entry?.profile!=='string'||metadata.some(key=>typeof entry[key]!=='string'||!entry[key].trim()))throw Error();
   if(new TextEncoder().encode(entry.profile).byteLength>12288)throw Error();
   const profile=JSON.parse(entry.profile);
   const identity=JSON.stringify([entry.id,entry.version]);
   if(profile?.format!=='grova-application-profile'||![1,2].includes(profile.schema_version)||
      metadata.some(key=>profile[key]!==entry[key])||identities.has(identity))throw Error();
   identities.add(identity);
   return new Option(entry.name+' · '+entry.version+' · '+entry.license,String(index));
  });
  catalogEntries=catalog.profiles;
  select.replaceChildren(...options);
  choices.hidden=false;
  status.textContent='';
 }catch{
  uiNote(status,'catFailed');
 }finally{
  clearTimeout(timer);
  controller.abort();
  button.disabled=false;
 }
}
function previewCatalogEntry(){
 const entry=catalogEntries[el('profileCatalogEntry').value];
 if(!entry)return;
 el('applicationProfileFile').value='';
 previewApplicationProfile(new Blob([entry.profile],{type:'application/json'}));
}
function profileRolesMatch(profile,report){
 for(const kind of ['sensor_roles','device_roles']){
  const declared=profile[kind]||{},roles=report[kind],sensor=kind==='sensor_roles';
  if(!onlyFields(roles,...Object.keys(declared)))return false;
  for(const [id,role] of Object.entries(roles)){
   const field=sensor?'quantity':'capability';
   if(role?.required!==declared[id].required||role[field]!==declared[id][field]||!Array.isArray(role.candidates))return false;
   const seen=new Set();
   for(const row of role.candidates){
    const key=sensor?row?.source:row?.slot;
    if(seen.has(key)||(sensor?typeof key!=='string'||!key||typeof row.quality!=='string':
     !isUint32(key)||key>=7||typeof row.name!=='string'||!row.name))return false;
    seen.add(key);
   }
  }
 }
 return true;
}
function profileDevice(configuration,slot){
 return slot>=5?configuration?.fan_ports?.[slot-5]:configuration?.equipment?.find(row=>row.id==='dev'+(slot+1));
}
function profileChangesMatch(payload,preview,report){
 const {profile,sensor_bindings,device_bindings}=payload;
 const {configuration,changes}=preview;
 const pending=new Set(Object.keys(profile.automation||{}).filter(id=>Object.hasOwn(device_bindings,id)));
 if(!Array.isArray(changes)||!changes.length||changes.length!==pending.size||!Array.isArray(configuration?.equipment)||
    !Array.isArray(configuration.fan_ports)||configuration.fan_ports.length!==2)return false;
 for(const change of changes){
  if(!pending.delete(change?.role)||device_bindings[change.role]!==change.slot)return false;
  const device=profileDevice(configuration,change.slot),expected=profile.automation[change.role];
  const role=report.device_roles[change.role],choice=role.candidates.find(row=>row.slot===change.slot);
  const local=device?.automation;
  if(!choice||choice.name!==change.name||device?.name!==change.name||device.mode!=='automatic'||
     change.zone!==role.zone||change.zone!==undefined&&device.zone!==change.zone||
     !onlyFields(local,...Object.keys(expected))||!Array.isArray(local.rules)||
     local.rules.length!==change.rule_count||change.rule_count!==expected.rules.length)return false;
  for(const key of Object.keys(expected))if(key!=='rules'&&local[key]!==expected[key])return false;
  for(const [index,{sensor_role,...rule}] of expected.rules.entries()){
   const actual=local.rules[index];
   if(!onlyFields(actual,'source','signal',...Object.keys(rule))||!Object.hasOwn(sensor_bindings,sensor_role)||
      actual.source!==sensor_bindings[sensor_role]||actual.signal!==profile.sensor_roles[sensor_role].quantity)return false;
   for(const [key,value] of Object.entries(rule)){
    if(actual[key]===value)continue;
    // Allow the decimal rounding of the JSON writer for continuous values only.
    if(!['target','band','hysteresis'].includes(key)||!Number.isFinite(actual[key])||
       Math.abs(actual[key]-value)>Math.abs(value)*1e-9)return false;
   }
  }
 }
 return true;
}
async function previewApplicationProfile(file){
 const generation=++profilePreviewGeneration,status=el('applicationProfileStatus'),bindings=el('applicationProfileBindings');
 refreshProfileBindingStatus=null;
 clearProfileWidgets();
 bindings.replaceChildren();
 bindings.hidden=true;
 if(!file){status.textContent=uiText('noProfile');return;}
 if(!connected)return uiNote(status,'pfOffline');
 uiNote(status,'pfChecking');
 try{
  if(file.size>12288)throw Error('pfLarge');
  const bytes=await file.arrayBuffer();
  if(generation!==profilePreviewGeneration)return;
  const encodingError='pfEncoding';
  let raw;
  try{
   // Preserve a leading BOM so it can be rejected consistently with the controller.
   raw=new TextDecoder('utf-8',{fatal:true,ignoreBOM:true}).decode(bytes);
  }catch{throw Error(encodingError);}
  if(raw.startsWith('\uFEFF'))throw Error(encodingError);
  const profile=JSON.parse(raw);
  if(profile?.format!=='grova-application-profile'||![1,2].includes(profile.schema_version)){
   throw Error('pfFormat');
  }
  const controller=state.cube_id,boot=state.boot_session_id;
  const {response,data}=await apiRequest('/api/v1/profiles/bindings/preview',{
   method:'POST',headers:{'Content-Type':'application/json'},body:raw
  });
  if(generation!==profilePreviewGeneration)return;
  if(!response.ok||!profileRolesMatch(profile,data))throw Error(data?.error==='PROFILE_FIRMWARE'?'pfFirmware':'pfInvalid');
  if(!connected||controller!==state?.cube_id||boot!==state.boot_session_id||data.equipment_revision!==state.equipment_revision){
   throw Error('pfStale');
  }
  renderProfileBindings(bindings,status,profile,data,controller);
 }catch(e){
  if(generation===profilePreviewGeneration){
   const key=Object.hasOwn(uiCaptions,e.message)?e.message:'pfInvalid';
   translatedNote(status,()=>uiFormat('pfFailed',{reason:uiText(key)}));
  }
 }
}
function validPhase(p){
 if(p?.settings_ok!==true||!isUint32(p.revision)||!isUint32(p.generation)||!isUint32(p.count)||p.count>16)return false;
 if(!p.count)return !['position','id','next_id','profile_id','profile_version','minimum_active_s',
  'active_s','saved_active_s','unsaved','armed','counting'].some(field=>Object.hasOwn(p,field));
 const id=value=>typeof value==='string'&&/^[a-z][a-z0-9-]{0,47}$/.test(value);
 return id(p.profile_id)&&typeof p.profile_version==='string'&&p.profile_version.length<=40&&
  /^\d+\.\d+\.\d+(?:-[A-Za-z0-9.-]+)?$/.test(p.profile_version)&&id(p.id)&&
  isUint32(p.position)&&p.position<p.count&&(p.position+1<p.count?
   id(p.next_id)&&p.next_id!==p.id:!Object.hasOwn(p,'next_id'))&&
  isUint32(p.minimum_active_s)&&p.minimum_active_s<=366*86400&&isUint32(p.active_s)&&
  isUint32(p.saved_active_s)&&p.saved_active_s<=p.active_s&&typeof p.unsaved==='boolean'&&
  (p.unsaved||p.saved_active_s===p.active_s)&&typeof p.armed==='boolean'&&
  typeof p.counting==='boolean'&&(!p.counting||p.armed);
}
function editablePhase(p){
 return connected&&!coreChanged&&!busy&&confirmedPause(state)&&!!state.boot_session_id&&validPhase(p)&&
  !p.counting&&p.revision<0xffffffff&&p.generation<0xffffffff;
}
function canChangePhase(p,action){
 if(!editablePhase(p))return false;
 if(!p.count)return action==='install';
 switch(action){
  case 'arm':return !p.armed;
  case 'save':return p.unsaved;
  case 'next':return p.armed&&!!p.next_id&&p.active_s>=p.minimum_active_s;
  case 'clear':return true;
  default:return false;
 }
}
function gatePhaseClock(){
 const p=state?.profile_phase,valid=validPhase(p);
 el('phaseClock').hidden=!p||valid&&!p.count;
 for(const action of ['Arm','Save','Next','Clear']){
  el('phase'+action).disabled=!canChangePhase(p,action.toLowerCase());
 }
 const status=el('phaseCurrent');
 if(!valid)status.textContent=uiText('phaseInvalid');
 else if(!p.count)status.textContent='';
 else{
  const label=uiText(!p.armed?'phaseDisarmed':p.counting?'phaseCounting':'phaseWaiting');
  const progress=uiFormat('phaseProgress',{active:uiMeasure(p.active_s),
   minimum:uiMeasure(p.minimum_active_s),saved:uiMeasure(p.saved_active_s)});
  status.textContent=p.profile_id+' '+p.profile_version+' · '+(p.position+1)+'/'+p.count+' · '+p.id+
   ' · '+progress+' · '+label+' · '+(p.next_id?uiFormat('phaseFollowing',{next:p.next_id}):uiText('phaseFinal'));
 }
}
function phaseCommand(action,profile){
 const p=state?.profile_phase;
 if(!canChangePhase(p,action))return;
 const prompt={install:'phaseInstallAsk',save:'phaseSaveAsk',arm:'phaseArmAsk',next:'phaseNextAsk',clear:'phaseClearAsk'};
 if(!confirm(uiFormat(prompt[action],{next:p.next_id})+' '+uiText('phasePaused')))return;
 const request={cmd:'profile_phase',action,confirm:true,boot_session_id:state.boot_session_id,
  expected_revision:p.revision,expected_generation:p.generation};
 if(profile)Object.assign(request,{profile_id:profile.id,profile_version:profile.version,phases:profile.phases});
 return send(request);
}
function renderProfileBindings(parent,status,profile,report,controller){
 const boot=state.boot_session_id;
 let stale=false;
 const samePreview=()=>{
  if(!connected||coreChanged||state?.cube_id!==controller||state.boot_session_id!==boot||
     state.equipment_revision!==report.equipment_revision)stale=true;
  return !stale;
 };
 const title=document.createElement('h4'),description=document.createElement('p');
 title.textContent=typeof profile.name==='string'?profile.name:'Anwendungsprofil';
 description.textContent=typeof profile.description==='string'?profile.description:'';
 description.className='sub';
 parent.append(title,description);
 let installPhases;
 const phaseRevision=state.profile_phase?.revision;
 if(profile.phases){
  const heading=document.createElement('h4'),list=document.createElement('ol');
  uiNote(heading,'phasePlan');
  for(const phase of profile.phases){
   const item=document.createElement('li');
   translatedNote(item,()=>uiFormat('phaseEntry',{id:phase.id,min:uiMeasure(phase.minimum_active_s)}));
   list.append(item);
  }
  parent.append(heading,list);
  installPhases=button(parent,'',()=>{
   if(samePreview()&&state.profile_phase?.revision===phaseRevision&&!state.profile_phase?.count)
    phaseCommand('install',profile);
  });
  uiNote(installPhases,'phaseInstall');
  installPhases.disabled=true;
 }
 let applyView;
 if(profile.overview){
  const settings=overviewWidgets.filter(widget=>Object.hasOwn(profile.overview,widget.id));
  const summary=document.createElement('p'),feedback=document.createElement('p');
  feedback.setAttribute('role','status');
  translatedNote(summary,()=>settings.map(({id,label})=>label+' '+
   uiText(profile.overview[id]?'pfShow':'pfHide')).join(' · '));
  parent.append(summary);
  applyView=profileButton(parent,'pfView',()=>{
   if(!samePreview())return;
   const layout=dashboardCardLayout(),hidden=new Set(layout.hidden);
   for(const {id} of settings){
    if(profile.overview[id])hidden.delete(id);else hidden.add(id);
   }
   layout.hidden=[...hidden];
   if(!validDashboardLayout(layout))return uiNote(feedback,'pfTooMany');
   applyDashboardCards(layout);
   const stored=saveDashboardCards();
   renderSensors(state);
   uiNote(feedback,stored?'pfApplied':'pfSession');
  });
  parent.append(feedback);
 }
 const selections=[];
 const groups=[
  ['pfSensors',report.sensor_roles,profile.sensor_roles,true],
  ['pfDevices',report.device_roles,profile.device_roles,false]
 ];
 for(const [heading,roles,declared,isSensor] of groups){
  const section=document.createElement('fieldset'),legend=document.createElement('legend');
  uiNote(legend,heading);
  section.append(legend);
  parent.append(section);
  for(const [id,role] of Object.entries(roles||{})){
   const label=declared?.[id]?.label||id;
   const options=role.candidates.map(row=>isSensor?[row.source,'']:[String(row.slot),row.name]);
   const select=selectField(section,'profile-role-'+id,'',[['',''],...options],'');
   const caption=document.createElement('span');
   select.before(caption);
   translatedNote(caption,()=>label+(role.zone?' · Zone '+role.zone:'')+' · '+(role.required?uiText('pfRequired'):'Optional'));
   const prompt=select.options[0];
   prompt.dataset.ui=options.length?'pfSelect':'pfNone';
   prompt.textContent=uiText(prompt.dataset.ui);
   if(isSensor)role.candidates.forEach((row,index)=>{
    const option=select.options[index+1];
    option.dataset.uiNote='';
    option.translateNote=()=>option.textContent=displaySignalSource(row.source)+' · '+
     (row.quality==='OK'?uiText('pfOk'):sensorQuality(row.quality));
    option.translateNote();
   });
   select.disabled=!options.length;
   select.onchange=()=>{
    selectionGeneration++;
    review.replaceChildren();
    summarize();
   };
   selections.push({id,select,required:role.required,isSensor,hasCandidates:options.length>0});
  }
 }
 const review=document.createElement('div');
 let selectionGeneration=0,requesting=false,applying=false;
 const validate=profileButton(parent,'pfValidate',async()=>{
  const generation=++selectionGeneration;
  requesting=true;
  review.replaceChildren();
  summarize();
  uiNote(status,'pfValidating');
  const payload={profile,expected_revision:report.equipment_revision,sensor_bindings:{},device_bindings:{}};
  for(const {id,select,isSensor} of selections){
   if(select.value==='')continue;
   if(isSensor)payload.sensor_bindings[id]=select.value;
   else payload.device_bindings[id]=Number(select.value);
  }
  try{
   const {response,data}=await apiRequest('/api/v1/profiles/import/preview',{
    method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)
   });
   if(generation!==selectionGeneration||!validate.isConnected||!samePreview())return;
   if(!response.ok||data.equipment_revision!==report.equipment_revision||
      !profileChangesMatch(payload,data,report)){
    throw Error('pfBadReview');
   }
   renderProfileChanges(review,profile,data,async apply=>{
    const isCurrent=()=>generation===selectionGeneration&&validate.isConnected&&samePreview();
    if(!isCurrent()||applying)return;
    if(busy||pendingEquipment||equipmentSaving||equipmentDirty){
     uiNote(status,'pfEditing');
     return;
    }
    apply.disabled=true;
    applying=true;
    summarize();
    uiNote(status,'pfCheckingBackup');
    try{
     const checked=await apiRequest('/api/v1/profiles/import/preview',{
      method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(payload)
     });
     if(!isCurrent()||!checked.response.ok||
        checked.data.equipment_revision!==report.equipment_revision||
        JSON.stringify(checked.data.configuration)!==JSON.stringify(data.configuration)||
        JSON.stringify(checked.data.changes)!==JSON.stringify(data.changes)){
      throw Error('pfReviewChanged');
     }
     const {response, data:backup}=await apiRequest('/api/v1/configuration',{cache:'no-store'});
     if(!response.ok||backup.format!=='grova-core-equipment'||
        backup.hardware_profile!==state?.hardware_profile||
        backup.configuration?.revision!==report.equipment_revision){
      throw Error('pfBackupFailed');
     }
     if(!isCurrent()||busy||pendingEquipment||equipmentSaving||equipmentDirty){
      throw Error('pfStateChanged');
     }
     downloadRestoreFile(backup,'grova-geraete-vor-profilimport.json');
     const saved=await send({...checked.data.configuration,cmd:'configure_equipment',
      expected_revision:report.equipment_revision,start_plans:false,pause_before_save:true});
     if(!saved&&!lastCommandUncertain){
      await refresh();
      throw Error('pfRejected');
     }
     if(validate.isConnected){
      refreshProfileBindingStatus=null;
      clearProfileWidgets();
      parent.replaceChildren();
      parent.hidden=true;
      el('applicationProfileFile').value='';
      if(saved){
       uiNote(status,'pfSuccess');
      }else{
       const fileGeneration=profilePreviewGeneration,missingReply=el('message').firstChild;
       uiNote(status,'pfReply');
       pendingProfileSave=d=>{
        const revision=d.equipment_revision;
        const key=d.cube_id!==controller?'pfOther':revision===report.equipment_revision?'pfUnchanged':'pfChanged';
        if(fileGeneration===profilePreviewGeneration)uiNote(status,key,{revision});
        if(el('message').firstChild===missingReply)uiNote('message',key,{revision});
       };
      }
     }
    }catch(e){
     if(validate.isConnected){
      const error=document.createElement('p');
      error.className='notice';
      uiNote(error,Object.hasOwn(uiCaptions,e.message)?e.message:'pfRejected');
      review.replaceChildren(error);
     }
    }finally{
     applying=false;
     if(!parent.hidden&&validate.isConnected)summarize();
    }
   });
  }catch(e){
   if(generation===selectionGeneration&&validate.isConnected){
    const error=document.createElement('p');error.className='notice';uiNote(error,'pfBadReview');
    review.replaceChildren(error);
   }
  }finally{
   requesting=false;
   if(validate.isConnected)summarize();
  }
 });
 validate.id='applicationProfileValidate';
 parent.append(review);
 function summarize(){
  validate.disabled=true;
  const current=samePreview();
  if(applyView)applyView.disabled=!current;
  if(installPhases)installPhases.disabled=!current||!editablePhase(state.profile_phase)||
   state.profile_phase.count!==0||state.profile_phase.revision!==phaseRevision;
  if(!current){
   clearProfileWidgets();
   review.replaceChildren();
   for(const item of selections)item.select.disabled=true;
   uiNote(status,'pfStale');
   return;
  }
  if(!el('overviewProfile').hasChildNodes()){
   el('overviewProfile').append(title.textContent+' · '+profile.version,uiFragment('notApplied'));
   for(const [zone,roles] of Object.entries(profile.zones||{})){
    const item=document.createElement('li');
    item.append(uiFragment('draft'),zone+' · '+roles.devices.map(id=>profile.device_roles[id].label||id).join(', '));
    el('overviewZones').append(item);
   }
   updateWidgetVisibility();
  }
  if(applying){
   for(const item of selections)item.select.disabled=true;
   return;
  }
  for(const item of selections)item.select.disabled=!item.hasCandidates;
  const missing=selections.filter(item=>item.required&&item.select.disabled).length;
  const open=selections.filter(item=>item.required&&!item.select.disabled&&!item.select.value).length;
  const devices=selections.filter(item=>!item.isSensor&&item.select.value).map(item=>item.select.value);
  if(missing)uiNote(status,'pfMissing',{count:missing});
  else if(open)uiNote(status,'pfOpen',{count:open});
  else if(new Set(devices).size!==devices.length)uiNote(status,'pfDuplicate');
  else{
   uiNote(status,'pfReady');
   validate.disabled=requesting;
  }
 }
 parent.hidden=false;
 refreshProfileBindingStatus=summarize;
 summarize();
}
function profileButton(parent,key,handler){
 const element=button(parent,'',handler);
 uiNote(element,key);
 return element;
}
function profileRuleUnit({source,signal}){
 if(source.startsWith('mqtt/')){
  const inputs=state?.mqtt?.inputs;
  return Array.isArray(inputs)?inputs.find(i=>i&&'mqtt/'+i.id===source&&i.signal===signal)?.unit:undefined;
 }
 const items=source.startsWith('virtual/')?state?.virtual_sensors?.items:state?.devices;
 const sensor=items?.find(item=>item.source===source);
 const unit=sensor?.signals?.find(item=>item.id===signal)?.unit;
 return unit||(signal===airVpdQuantity&&sensor?.air_vpd_kpa!==undefined?'kPa':'');
}
function renderProfileChanges(parent,profile,preview,approve){
 const title=document.createElement('h4');
 uiNote(title,'pfChanges');
 parent.append(title);
 const changes=document.createElement('ul');
 for(const change of preview.changes){
  const device=profileDevice(preview.configuration,change.slot);
  const item=document.createElement('li'),heading=document.createElement('strong');
  translatedNote(heading,()=>change.name+(change.zone?' · Zone '+change.zone:'')+' · '+uiFormat('pfRules',{count:change.rule_count}));
  item.append(heading);
  const details=document.createElement('ul');
  for(const rule of device?.automation?.rules||[]){
   const row=document.createElement('li');
   const unit=profileRuleUnit(rule);
   const profile=device.profile?setupProfile(device.profile):{connection:'pwm'};
   translatedNote(row,()=>ruleDescription(rule,device,profile).statement+' '+displaySignalSource(rule.source)+
    ' · '+uiText('pfTarget')+' '+uiMeasure(rule.target,unit)+' · '+uiText(rule.direction==='raise'?'pfRaise':'pfLower'));
   details.append(row);
  }
  const fallback=document.createElement('p');
  fallback.className='sub';
  translatedNote(fallback,()=>uiFormat('pfFallback',{value:uiMeasure(device.automation.fallback_percent,'%')}));
  item.append(details,fallback);
  changes.append(item);
 }
 parent.append(changes);
 if(Array.isArray(profile.safety_notes)&&profile.safety_notes.length){
  const notes=document.createElement('ul');
  for(const note of profile.safety_notes){
   if(typeof note!=='string')continue;
   const row=document.createElement('li');row.textContent=note;notes.append(row);
  }
  parent.append(notes);
 }
 const notice=document.createElement('p');
 notice.className='sub';
 uiNote(notice,'pfNotice');
 parent.append(notice);
 profileButton(parent,'pfBackup',downloadConfiguration);
 const apply=profileButton(parent,'pfApply',()=>approve(apply));
}
function uiFormat(key,values){
 return uiText(key).replace(/\{(\w+)\}/g,(_,field)=>values[field]??'');
}
function translatedNote(target,render){
 const node=typeof target==='string'?el(target):target;
 const note=document.createElement('span');
 note.dataset.uiNote='';
 note.translateNote=()=>{
  note.lang=uiLanguage;
  note.textContent=render();
 };
 note.translateNote();
 node.replaceChildren(note);
}
function uiNote(target,key,values={}){
 translatedNote(target,()=>uiFormat(key,values));
}
function deviceProfileLabel(id){
 const labels={switch:'Switched load',pump:'DC pump',valve_pulse:'Normally closed solenoid valve',
  light_switch:'DC light (on/off)',light_pwm_12v:'12 V LED (PWM-rated)',light_0_10v:'Light with 0–10 V control input',
  fan_switch:'DC fan (on/off, no tachometer)',fan_0_10v:'Fan with 0–10 V control input'};
 if(uiLanguage==='en')return Object.hasOwn(labels,id)?labels[id]:id;
 return state.device_catalog.find(p=>p.id===id)?.label||id;
}
function renderBackupItems(){
 const items=el('backupItems');
 items.replaceChildren();
 if(!backupDraft)return;
 const {equipment,fan_ports}=backupDraft.configuration;
 const add=(e,description)=>row(items,e.name+(e.zone?' · Zone '+e.zone:''),
  description+' · '+deviceText(e.mode==='automatic'?'automatic':e.plan?.enabled?'scheduled':'manual'));
 for(const e of equipment){
  const port=state.output_capabilities.find(p=>p.id===e.output);
  add(e,(port?portLabel(port,uiLanguage==='en'?'Output':'Ausgang'):e.output)+' · '+deviceProfileLabel(e.profile));
 }
 for(const [n,fan] of fan_ports.entries())if(fan.enabled)add(fan,(uiLanguage==='en'?'PWM fan ':'PWM-Lüfter ')+(n+1));
}
async function previewConfiguration(file){
 el('equipmentBackupCheck').textContent='';
 const generation=++backupLoadSerial,context=restoreContext();
 el('backupDetails').hidden=true;
 el('backupItems').replaceChildren();
 backupDraft=null;
 equipmentBackupContext=null;
 gateControls();
 const status=(key,values)=>uiNote('backupPreview',key,values);
 if(!file)return status('noBackup');
 if(file.size>restoreFileKiB*1024)return status('restoreLarge',{size:restoreFileKiB});
 status('restoreRead');
 try{
  const text=await file.text();
  if(generation!==backupLoadSerial)return;
  const b=JSON.parse(text),c=b?.configuration;
  if(b?.format!=='grova-core-equipment'||b.version!==1||b.hardware_profile!==state?.hardware_profile||
     ![1,2,3,4,5,6,7,8,9].includes(c?.schema)||!Array.isArray(c.equipment)||c.equipment.length>5||
     !Array.isArray(c.fan_ports)||c.fan_ports.length!==2)return status('restoreHardware');
  const rows=[...c.equipment,...c.fan_ports];
  if(!rows.every(e=>e&&typeof e==='object'&&typeof e.name==='string'&&
     (e.automation==null||Array.isArray(e.automation.rules)&&e.automation.rules.length<=6))||
     !c.equipment.every(e=>typeof e.output==='string'&&typeof e.profile==='string')||
     !c.fan_ports.every(e=>typeof e.enabled==='boolean'))return status('restoreStructure');
  if([c.equipment,c.fan_ports].some((entries,n)=>entries.some(item=>'zone'in item&&
     (c.schema!==9||!validEquipmentZone(item,n===1)))))return status('restoreZone');
  if(!currentRestoreContext(context))return status('restoreStale');
  if(!fitsRestoreRequest(b,context,false))return status('restoreRequestLarge',{size:restoreRequestKiB});
  backupDraft=b;
  equipmentBackupContext=context;
  renderBackupItems();
  el('backupDetails').hidden=false;
  status('restoreEquipmentInfo',{name:file.name,devices:c.equipment.length,fans:c.fan_ports.filter(f=>f.enabled).length,
   rules:rows.reduce((n,e)=>n+(e.automation?.rules?.length||0),0)});
 }catch{
  if(generation!==backupLoadSerial)return;
  backupDraft=null;
  equipmentBackupContext=null;
  el('backupDetails').hidden=true;
  status('restoreBadFile');
 }
 gateControls();
}
async function restoreConfiguration(){
 if(el('restoreConfiguration').disabled||!backupDraft||!currentRestoreContext(equipmentBackupContext))return;
 await submitEquipment(restoreCommand(backupDraft,equipmentBackupContext,false),equipmentBackupContext);
 gateControls();
}
function seriesLabel(s){if(s.kind==='sensor')return (signalNames[s.signal]||s.signal)+' · '+displaySignalSource(s.source);const port=state?.output_capabilities?.find(c=>c.id===s.source);return (port?portLabel(port):s.source==='FAN1'?'PWM-Lüfter 1':s.source==='FAN2'?'PWM-Lüfter 2':s.source)+' · Ansteuerung';}
function seriesKey(s){return s.source+'|'+s.signal;}
function openHistorySeries(key){
 if(trendHistoryTier()&&trendAggregateCatalog?.some(series=>seriesKey(series)===key)){
  el('trendSeries').value=key;
  if(currentView!=='history')showView('history');
  changeTrendSeries();
  el('trendSeries').focus();
  return;
 }
 if(trendHistoryTier()){el('trendRange').value='60';changeTrendRange();}
 const select=el('trendSeries');
 select.value=key;
 refreshHistoryComparison();
 if(currentView!=='history')showView('history');
 drawHistory();
 refreshHistorySummary();
 select.focus();
}
function updateCardTrends(){
 const samples=historyData?.samples.slice(-11);
 const fresh=historyFetchedAt!==null&&performance.now()-historyFetchedAt<=60000;
 const collecting=fresh&&samples?.length<11;
 const span=samples?.length===11?(samples[10].uptime_ms-samples[0].uptime_ms)>>>0:0;
 const continuous=span>=300000&&span<=315000&&samples.slice(1).every((sample,i)=>{
  const gap=(sample.uptime_ms-samples[i].uptime_ms)>>>0;
  return gap>=30000&&gap<=45000;
 });
 for(const label of el('signals').querySelectorAll('[data-trend]')){
  const series=historyData?.series.find(s=>seriesKey(s)===label.dataset.trend);
  const values=series?.values?.slice(-11);
  const ready=fresh&&continuous&&values?.length===11&&values.every(Number.isFinite);
  label.hidden=!collecting&&!ready;
  if(label.hidden)continue;
  const curve=label.lastElementChild;
  curve.hidden=!ready;
  if(!ready){
   const count=samples.reduce((sum,_,i)=>sum+Number(Number.isFinite(values?.[i])),0);
   label.firstElementChild.textContent=uiText('collecting')+count+' / 11';
   continue;
  }
  const change=Number((values[10]-values[0]).toFixed(1));
  label.firstElementChild.textContent=uiText('approx')+(change>0?'+':'')+uiMeasure(change,series.unit==='%'?'pp':series.unit);
  const ctx=curve.getContext('2d');
  if(!ctx)continue;
  const low=Math.min(...values),range=Math.max(...values)-low;
  const width=curve.width,height=curve.height;
  ctx.clearRect(0,0,width,height);
  ctx.beginPath();
  values.forEach((value,i)=>{
   const elapsed=(samples[i].uptime_ms-samples[0].uptime_ms)>>>0;
   const x=1+elapsed*(width-2)/span;
   const y=range?height-2-(value-low)*(height-4)/range:height/2;
   if(i===0)ctx.moveTo(x,y);
   else ctx.lineTo(x,y);
  });
  ctx.strokeStyle=getComputedStyle(label).color;
  ctx.lineWidth=1.5;
  ctx.stroke();
  ctx.lineTo(width-1,height);ctx.lineTo(1,height);ctx.closePath();
  ctx.globalAlpha=.09;ctx.fillStyle=ctx.strokeStyle;ctx.fill();ctx.globalAlpha=1;
 }
 el('trendPeriod').hidden=!el('signals').querySelector('[data-trend]:not([hidden]) canvas:not([hidden])');
}
function trendCatalog(){
 return (trendHistoryTier()?trendAggregateCatalog:historyData?.series)||[];
}
function fillTrendPicker(select,choices,emptyLabel){
 const previous=select.value,caption=select.selectedOptions[0]?.textContent;
 const options=choices.map(series=>new Option(periodLabel(series),seriesKey(series)));
 if(emptyLabel)options.unshift(new Option(emptyLabel,''));
 if(previous&&!choices.some(s=>seriesKey(s)===previous)){
  // Keep the source visible and selectable again if the next catalog contains it.
  const unavailable=new Option(caption,previous);
  unavailable.disabled=true;
  options.push(unavailable);
 }
 select.replaceChildren(...options);
 if(previous)select.value=previous;
}
function renderTrendSeries(catalog){
 const sorted=[...catalog].sort((a,b)=>(a.kind==='sensor'?0:1)-(b.kind==='sensor'?0:1));
 fillTrendPicker(el('trendSeries'),sorted);
 refreshHistoryComparison();
}
function showLiveHistory(){
 if(historyData){
  renderTrendSeries(historyData.series);
  const missing=el('trendSeries').selectedOptions[0]?.disabled;
  chartStatusText(!connected?'offline':historyFetchedAt===null?'stale':
   !historyData.samples.length?'emptyTier':missing?'missingSeries':'live');
 }else chartStatusText(connected?'loading':'offline');
 syncPidPreview();
 drawHistory();
 refreshHistorySummary();
}
function validLiveHistory(h,identified=false,single=false){
 if(!onlyFields(h,'volatile','capacity','interval_s','max_series','omitted','samples','series',...(identified?['capture']:[]))||
    h.volatile!==true||h.capacity!==120||h.interval_s!==30||h.max_series!==64||!isUint32(h.omitted)||
    !Array.isArray(h.samples)||h.samples.length>h.capacity||!Array.isArray(h.series)||h.series.length>h.max_series||
    (identified&&!onlyFields(h.capture,'cube_id','boot_session_id'))||(single&&h.series.length!==1))return false;
 const seen=new Set();
 let previous;
 for(const sample of h.samples){
  if(!onlyFields(sample,'uptime_ms','epoch_s')||!isUint32(sample.uptime_ms)||
     (sample.epoch_s!==null&&(!isUint32(sample.epoch_s)||!sample.epoch_s)))return false;
  const elapsed=(sample.uptime_ms-previous)>>>0;
  if(previous!==undefined&&(!elapsed||elapsed>=0x80000000))return false;
  previous=sample.uptime_ms;
 }
 const label=v=>typeof v==='string'&&v.trim().length>0&&!/[|\x00-\x1f\x7f]/.test(v);
 for(const s of h.series){
  if(!onlyFields(s,'kind','source','signal','unit','values',...(single?['sample_age_ms']:[]))||
     ![s.source,s.signal,s.unit].every(label)||seen.has(seriesKey(s))||
     !Array.isArray(s.values)||s.values.length!==h.samples.length||
     !s.values.every(v=>v===null||(Number.isFinite(v)&&Math.abs(v)<=3.4028235e38)))return false;
  seen.add(seriesKey(s));
  if(s.kind==='output'){
   if(single||!comparisonPorts.includes(s.source)||s.signal!=='actuation.percent'||s.unit!=='%'||
      !s.values.every(v=>v===null||(v>=0&&v<=100)))return false;
  }else if(s.kind!=='sensor'||s.signal==='actuation.percent')return false;
  if(single&&(!Array.isArray(s.sample_age_ms)||s.sample_age_ms.length!==h.samples.length||
     !s.sample_age_ms.every((age,i)=>age===null||(isUint32(age)&&age<10000&&s.values[i]!==null))))return false;
 }
 return true;
}
async function refreshHistory(){
 if(document.hidden||!['overview','history'].includes(currentView))return;
 if(!connected){chartStatusText('offline');return;}
 if(trendHistoryTier()&&!trendAggregateBusy&&performance.now()-trendAggregateAt>=60000)loadTrendAggregate();
 if(historyBusy)return;
 historyBusy=true;
 const session=historySession,visibility=statusVisibilityEpoch;
 try{
  const {response,data:h}=await apiRequest('/api/v1/history',{cache:'no-store'});
  if(session!==historySession||visibility!==statusVisibilityEpoch||!connected)return;
  if(!response.ok||!validLiveHistory(h))throw Error('Verlauf momentan nicht verfügbar.');
  historyData=h;historyReceivedAt=new Date();historyFetchedAt=performance.now();
  el('trendLiveJson').disabled=!h.samples.length||!h.series.length;
  syncClimateScore();
  updateCardTrends();
  const keys=new Set(h.series.map(seriesKey));
  for(const link of document.querySelectorAll('#signals [data-series],#sensorList [data-series],#deviceState [data-series]')){
   link.hidden=!keys.has(link.dataset.series);
  }
  if(!trendHistoryTier())showLiveHistory();
 }catch(e){
  if(session!==historySession)return;
  historyFetchedAt=null;updateCardTrends();
  if(!trendHistoryTier())chartStatusText(connected?(historyData?'stale':'unavailable'):'offline');
 }finally{
  historyBusy=false;
  if(session!==historySession||visibility!==statusVisibilityEpoch)refreshHistory();
 }
}
let recipeReport=null,pidReport=null,scoreReport=null;
function renderRecipe(){
 if(!recipeReport)return;
 const r=recipeReport,t=chartText,m=periodMeasure,result=el('historyRecipeResult');
 if(r.error){
  result.textContent=t(r.error)+(isUint32(r.tick)?t('atTick').replace('{tick}',r.tick):'')+'.';
  return;
 }
 result.textContent=r.signal+' · '+t('recipeLast')+(Number.isFinite(r.last)?m(r.last,r.unit):t('recipeUnknown'))+
  ' · '+t('recipeValid')+r.count+t('ofTotal')+r.total+
  (r.count?' · Minimum: '+m(r.min,r.unit)+' · Maximum: '+m(r.max,r.unit):'');
}
function renderPidReport(){
 if(!pidReport)return;
 const {percent:values,uptimes_ms:ticks,gaps,tracked,limited}=pidReport,t=chartText;
 const list=el('pidSamples').querySelector('ol');
 list.replaceChildren();
 for(const [i,value] of values.entries()){
  const item=document.createElement('li');
  item.textContent=Math.round(((ticks.at(-1)-ticks[i])>>>0)/1000)+t('pidAgo')+' · '+
   (value===null?t('pidGap'):periodMeasure(value,'%'));
  list.append(item);
 }
 el('pidSamples').hidden=false;
 el('pidResult').textContent=(gaps===values.length?t('pidEmpty'):values.length-gaps+t('pidValues'))+
  ' · '+gaps+t('pidGaps')+' · '+tracked+t('pidStarts')+' · '+limited+t('pidLimits');
}
function chartCaption(node,key){
 node.dataset.chartKey=key;
 node.textContent=chartText(key);
 return node;
}
function scoreInput(parent,key,value,min,max,step){
 const input=numberField(parent,'','',value,min,max,step);
 input.before(chartCaption(document.createElement('span'),key));
 return input;
}
function validAnalysisTicks(ticks,count,span=0x7fffffff){
 if(!Array.isArray(ticks)||ticks.length!==count||!ticks.every(isUint32))return false;
 let elapsed=0;
 for(let i=1;i<count;i++){
  const gap=(ticks[i]-ticks[i-1])>>>0;
  elapsed+=gap;
  if(!gap||elapsed>span)return false;
 }
 return true;
}
function validClimateScore(data,minutes,components,selected){
 if(data?.window_min!==minutes||data.minimum_coverage_percent!==75||!isUint32(data.latest_uptime_ms)||
    typeof data.current!=='boolean'||!Array.isArray(data.components)||data.components.length!==components.length)return false;
 // ArduinoJson rounds decimals. Preserve the sign and scale of small bounds.
 const same=(n,target)=>Number.isFinite(n)&&Math.abs(n-target)<=1e-8*Math.abs(target);
 const percentMatches=(n,target)=>Number.isFinite(n)&&n>=0&&n<=100&&Math.abs(n-target)<=1e-6;
 const total=components.reduce((sum,c)=>sum+c.weight,0),seconds=minutes*60;
 let points=0,complete=true;
 for(const [i,c] of components.entries()){
  const r=data.components[i],fraction=c.weight/total;
  if(r?.source!==c.source||r.signal!==c.signal||r.weight!==c.weight||
     !same(r.lower,c.lower)||!same(r.upper,c.upper)||!percentMatches(r.weight_percent,100*fraction)||
     !Number.isFinite(r.observed_s)||r.observed_s<0||r.observed_s>seconds||
     !Number.isFinite(r.inside_s)||r.inside_s<0||r.inside_s>r.observed_s||
     !percentMatches(r.coverage_percent,100*r.observed_s/seconds))return false;
  if(r.reason==='SERIES_MISSING'){
   if(r.unit!==null||r.observed_s!==0)return false;
  }else{
   const reason=!data.current?'STALE':r.observed_s*100<seconds*75?'INSUFFICIENT_COVERAGE':'OK';
   if(r.reason!==reason||r.unit!==selected[i].unit||(!data.current&&r.observed_s!==0))return false;
  }
  if(r.reason==='OK'){
   const percent=100*r.inside_s/r.observed_s;
   if(!percentMatches(r.in_range_percent,percent)||!percentMatches(r.points,percent*fraction))return false;
   points+=percent*fraction;
  }else{
   if(r.in_range_percent!==null||r.points!==null)return false;
   complete=false;
  }
 }
 return complete?percentMatches(data.score_percent,Math.min(100,points)):data.score_percent===null;
}
function renderClimateScore(){
 if(!scoreReport)return;
 const {data,selected}=scoreReport,m=periodMeasure,t=chartText;
 el('climateScoreResult').textContent=(Number.isFinite(data.score_percent)?t('scoreLabel')+m(data.score_percent,'%'):
  t('scoreIncomplete')+m(data.minimum_coverage_percent,'%')+'.')+' · '+m(data.window_min,'min');
 const reasons={SERIES_MISSING:'scoreAbsent',STALE:'scoreStale',INSUFFICIENT_COVERAGE:'scoreInsufficient'};
 const breakdown=el('climateScoreBreakdown');
 breakdown.replaceChildren();
 data.components.forEach((item,index)=>{
  const li=document.createElement('li');
  li.textContent=periodLabel(selected[index])+' · '+t('scoreWeight')+' '+m(item.weight_percent,'%')+
   ' · '+t('scoreCoverage')+m(item.coverage_percent,'%')+
   (Number.isFinite(item.points)?' · '+m(item.in_range_percent,'%')+t('scoreRange')+' · '+m(item.points)+t('scorePoints'):
    ' · '+t(reasons[item.reason]));
  breakdown.append(li);
 });
 breakdown.hidden=false;
}
let climateScoreGeneration=0,climateScoreBusy=false;
function climateScoreSeries(){return (historyData?.series||[]).filter(s=>s.kind==='sensor'&&s.signal.startsWith('climate.'));}
function clearClimateScore(message=''){
 ++climateScoreGeneration;
 scoreReport=null;
 analysisNote(el('climateScoreResult'),message);
 const breakdown=el('climateScoreBreakdown');breakdown.replaceChildren();breakdown.hidden=true;
}
function syncClimateScore(){
 if(!el('climateScore').open)return;
 const series=climateScoreSeries(),inputs=el('climateScoreInputs');
 const choices=series.map(s=>[seriesKey(s),periodLabel(s)+' ('+unitLabel(s.unit)+')']);
 const signature=JSON.stringify([periodLanguage,choices]);
 for(const select of inputs.querySelectorAll('select')){
  if(select.dataset.choices===signature)continue;
  const current=select.value;
  select.replaceChildren(new Option(chartText('scoreChoose'),''),...choices.map(([key,label])=>new Option(label,key)));
  if(choices.some(([key])=>key===current))select.value=current;
  else if(current)clearClimateScore();
  select.dataset.choices=signature;
 }
 for(const remove of inputs.querySelectorAll('button'))remove.disabled=inputs.childElementCount<2;
 el('climateScoreAdd').disabled=!connected||inputs.childElementCount>=Math.min(3,series.length);
 el('climateScoreSubmit').disabled=!connected||!series.length||climateScoreBusy;
}
function addClimateScoreComponent(focus=false){
 const inputs=el('climateScoreInputs');
 if(inputs.childElementCount>=3)return;
 const component=document.createElement('fieldset'),legend=document.createElement('legend');
 chartCaption(legend,'scoreTitle');
 const label=document.createElement('label'),select=document.createElement('select');
 label.append(chartCaption(document.createElement('span'),'scoreSeries'));select.required=true;label.append(select);component.append(legend,label);
 const fields=document.createElement('div');fields.className='grid';component.append(fields);
 const lower=scoreInput(fields,'scoreLower','','','','any'),upper=scoreInput(fields,'scoreUpper','','','','any');
 const weight=scoreInput(fields,'scoreWeight',1,1,100);
 [lower,upper,weight].forEach(input=>{input.required=true;});
 const remove=button(component,'',()=>{
  component.remove();clearClimateScore();syncClimateScore();inputs.querySelector('select')?.focus();
 });remove.type='button';chartCaption(remove,'scoreRemove');
 inputs.append(component);clearClimateScore();syncClimateScore();
 if(focus)select.focus();
}
let recipeGeneration=0;
function clearHistoryRecipe(message=''){
 recipeGeneration++;
 recipeReport=null;
 analysisNote(el('historyRecipeResult'),message);
}
function openHistoryRecipe(){
 const input=el('historyRecipeInput'),series=historyData?.series.find(s=>seriesKey(s)===el('trendSeries').value)||historyData?.series?.find(s=>s.kind==='sensor');
 if(!input.value&&series){
  const {source,signal}=series;
  const result=periodLanguage==='en'?'reading':'messwert';
  input.value=JSON.stringify({schema:1,definitions:{[result]:{source,signal}},result},null,2);
 }
}
async function calculateHistoryRecipe(){
 const input=el('historyRecipeInput'),result=el('historyRecipeResult'),body=input.value;
 clearHistoryRecipe();
 if(!connected){analysisNote(result,'toolOffline');return;}
 if(new TextEncoder().encode(body).length>8192){analysisNote(result,'recipeLength');return;}
 const generation=recipeGeneration,session=historySession,cube=state?.cube_id,boot=state?.boot_session_id;
 analysisNote(result,'recipeLoading');
 try{
  const {response,data}=await apiRequest('/api/v1/history/recipe',{method:'POST',headers:{'Content-Type':'application/json'},body});
  if(generation!==recipeGeneration||session!==historySession||!connected)return;
  analysisNote(result);
  if(!response.ok){
   const reasons={DIVISION_BY_ZERO:'divisionZero',NUMERIC_RANGE:'numberRange',INVALID_RECIPE:'invalidRecipe'};
   recipeReport={error:Object.hasOwn(reasons,data?.error)?reasons[data.error]:'recipeFailed',tick:data?.uptime_ms};
   renderRecipe();return;
  }
  if(!cube||!boot||cube!==data?.capture?.cube_id||boot!==data?.capture?.boot_session_id||
     data.schema!==1||typeof data.signal!=='string'||data.signal!==JSON.parse(body).result||typeof data.unit!=='string'||
     !Array.isArray(data.values)||data.values.length>120||!validAnalysisTicks(data.uptimes_ms,data.values.length)||
     !data.values.every(v=>v===null||Number.isFinite(v)))throw Error();
  const valid=data.values.filter(Number.isFinite);
  recipeReport={signal:data.signal,unit:data.unit,last:data.values.at(-1),total:data.values.length,
   count:valid.length,min:Math.min(...valid),max:Math.max(...valid)};
  renderRecipe();
 }catch(error){if(generation===recipeGeneration)analysisNote(result,'analysisFailed');}
}
let pidGeneration=0,pidBusy=false,pidContext='';
function clearPidPreview(){
 ++pidGeneration;
 pidReport=null;
 analysisNote(el('pidResult'));
 el('pidSamples').hidden=true;
 el('pidSamples').querySelector('ol').replaceChildren();
}
function syncPidPreview(){
 const source=connected&&state?.boot_session_id&&!trendHistoryTier()&&historyData?.series.find(
  s=>s.kind==='sensor'&&seriesKey(s)===el('trendSeries').value);
 const context=source?JSON.stringify([state.cube_id,state.boot_session_id,state.equipment_revision,
  state.virtual_sensors?.revision,seriesKey(source),el('trendRange').value,historyData.samples.at(-1)?.uptime_ms]):'';
 if(context!==pidContext){pidContext=context;clearPidPreview();}
 el('pidSource').textContent=source?periodLabel(source)+' · '+el('trendRange').selectedOptions[0].textContent:
  chartText('pidSelect');
 el('pidSubmit').disabled=!source||pidBusy;
 return source;
}
async function calculatePidPreview(){
 const source=syncPidPreview();
 if(!source||pidBusy)return;
 clearPidPreview();
 const result=el('pidResult'),generation=pidGeneration;
 const q={source:source.source,signal:source.signal,minutes:Number(el('trendRange').value)};
 for(const [key,value] of new FormData(el('pidForm')))q[key]=key==='direction'?value:Number(value);
 if(!(q.min_percent<q.max_percent&&q.initial_percent>=q.min_percent&&q.initial_percent<=q.max_percent&&
      q.rate_pct_s>0&&(q.kp>0||q.ki>0))){
  analysisNote(result,'pidInvalid');return;
 }
 pidBusy=true;syncPidPreview();
 analysisNote(result,'pidBusy');
 try{
  const {response,data}=await apiRequest('/api/v1/history/pid',{
   method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(q)
  });
  if(!syncPidPreview()||generation!==pidGeneration)return;
  const values=data?.percent,ticks=data?.uptimes_ms;
  if(!response.ok||data?.simulation!==true||data.cube_id!==state.cube_id||data.boot_session_id!==state.boot_session_id||
     data.source!==q.source||data.signal!==q.signal||!Array.isArray(values)||!values.length||values.length>120||
     !validAnalysisTicks(ticks,values.length,q.minutes*60000)||
     values.some(v=>v!==null&&(!Number.isFinite(v)||v<q.min_percent-1e-5||v>q.max_percent+1e-5))||
     values.filter(v=>v===null).length!==data.gaps||!isUint32(data.tracked)||!isUint32(data.limited)||
     data.tracked+data.gaps+data.limited>values.length)throw Error();
  pidReport=data;
  analysisNote(result);
  renderPidReport();
 }catch(e){
  if(generation===pidGeneration)analysisNote(result,'pidFailed');
 }finally{pidBusy=false;syncPidPreview();}
}
function openClimateScore(){
 if(!el('climateScoreInputs').childElementCount)addClimateScoreComponent();
 syncClimateScore();
}
async function calculateClimateScore(){
 if(!connected||climateScoreBusy)return;
 clearClimateScore();
 const series=climateScoreSeries(),fields=[...el('climateScoreInputs').children];
 const selected=fields.map(field=>series.find(s=>seriesKey(s)===field.querySelector('select').value));
 if(selected.some(s=>!s)||new Set(selected.map(seriesKey)).size!==selected.length){
  clearClimateScore('scoreDistinct');return;
 }
 const components=fields.map((field,index)=>{
  const [lower,upper,weight]=[...field.querySelectorAll('input')].map(input=>input.valueAsNumber);
  const {source,signal}=selected[index];return {source,signal,lower,upper,weight};
 });
 if(components.some(({lower,upper,weight})=>!Number.isFinite(lower)||!Number.isFinite(upper)||
    lower>upper||!Number.isInteger(weight)||weight<1||weight>100)){
  clearClimateScore('scoreInvalid');return;
 }
 const window_min=Number(el('climateScoreWindow').value),generation=climateScoreGeneration;
 climateScoreBusy=true;syncClimateScore();
 const result=el('climateScoreResult');analysisNote(result,'scoreBusy');
 try{
  const {response,data}=await apiRequest('/api/v1/history/climate-score',{
   method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({window_min,components})
  });
  if(generation!==climateScoreGeneration||!connected)return;
  if(!response.ok||!validClimateScore(data,window_min,components,selected))throw Error();
  scoreReport={data,selected};
  analysisNote(result);
  renderClimateScore();
 }catch{
  if(generation===climateScoreGeneration)clearClimateScore('scoreFailed');
 }finally{climateScoreBusy=false;syncClimateScore();}
}
let historySummaryRequest=0, historyTargetKey='', historyTarget=null;
const historyTargets=new Map(),maxHistoryTargets=64;
function historyTargetsStorageKey(cubeId){return 'grova.history.analysis-ranges.v1:'+cubeId;}
function loadHistoryTargets(cubeId){
 historyTargets.clear();
 if(!cubeId)return;
 try{
  const ranges=JSON.parse(localStorage.getItem(historyTargetsStorageKey(cubeId))||'[]');
  if(!Array.isArray(ranges))return;
  for(const entry of ranges.slice(-maxHistoryTargets)){
   if(!Array.isArray(entry))continue;
   const [key,target]=entry;
   if(typeof key==='string'&&key.length<=160&&typeof target?.lower==='string'&&target.lower.trim()&&
      typeof target.upper==='string'&&target.upper.trim()&&Number.isFinite(Number(target.lower))&&
      Number.isFinite(Number(target.upper))&&Number(target.lower)<=Number(target.upper)){
    historyTargets.set(key,target);
   }
  }
 }catch(e){/* A blocked or corrupt browser store leaves the ranges empty. */}
}
function saveHistoryTargets(){
 if(!state?.cube_id)return;
 try{
  localStorage.setItem(historyTargetsStorageKey(state.cube_id),JSON.stringify([...historyTargets]));
 }catch(e){/* The current page can still use the range. */}
}
function configuredHistoryRange(series){
 if(!connected||state?.equipment_settings_ok!==true||series?.kind!=='sensor')return {};
 const devices=[...(state.equipment||[]),...(state.fan_ports||[]).filter(fan=>fan.enabled)];
 let range=null;
 for(const device of devices){
  if(device.mode!=='automatic')continue;
  for(const rule of device.automation?.rules||[]){
   const {source,signal,minimum,maximum}=rule;
   if(source!==series.source||signal!==series.signal||!Number.isFinite(minimum)||
      !Number.isFinite(maximum)||minimum>=maximum)continue;
   if(range&&(range.lower!==minimum||range.upper!==maximum))return {conflict:true};
   range={lower:minimum,upper:maximum};
  }
 }
 return {range};
}
function updateCardTargets(){
 for(const label of el('signals').querySelectorAll('[data-target]')){
  const target=historyTargets.get(label.dataset.target);
  label.hidden=!target;
  if(!target)continue;
  const {lower,upper}=target,value=Number(label.dataset.value);
  const position=value<Number(lower)?uiText('below'):value>Number(upper)?uiText('above'):uiText('within');
  label.textContent=position+uiText('analysisRange')+uiMeasure(lower)+'–'+uiMeasure(upper,label.dataset.unit);
 }
}
let lightThreshold=null,historySpikeDelta=null;
function clearHistoryTarget(){
 el('trendTargetLower').value=el('trendTargetUpper').value='';
 applyHistoryTarget();
}
function applyHistoryTarget(){
 const low=el('trendTargetLower').value,high=el('trendTargetUpper').value,error=el('trendTargetError');
 analysisNote(error);
 if(!low&&!high){
  historyTarget=null;
  historyTargets.delete(historyTargetKey);
 }else if(!low||!high||!Number.isFinite(Number(low))||!Number.isFinite(Number(high))||Number(low)>Number(high)){
  analysisNote(error,'badLimits');
  return;
 }else{
  historyTarget={lower:low,upper:high};
  historyTargets.delete(historyTargetKey);
  historyTargets.set(historyTargetKey,historyTarget);
  if(historyTargets.size>maxHistoryTargets)historyTargets.delete(historyTargets.keys().next().value);
 }
 saveHistoryTargets();
 updateCardTargets();
 drawHistory();
 refreshHistorySummary();
}
let activePhotonKey='';
const photonReferences=new Map();
function photonKey(source){
 return source&&state?.cube_id?'grova.photon-reference.v1:'+state.cube_id+':'+source:'';
}
function validPhotonPair(pair){
 return Array.isArray(pair)&&pair.length===2&&pair.every(x=>Number.isFinite(x)&&x>0)&&
  Number.isFinite(pair[1]/pair[0])&&pair[1]/pair[0]>0;
}
function photonReference(source){
 const key=photonKey(source);
 if(!key)return null;
 if(photonReferences.has(key))return photonReferences.get(key);
 try{const pair=JSON.parse(localStorage.getItem(key));return validPhotonPair(pair)?pair:null;}catch(e){return null;}
}
function showPhotonCalibration(series){
 const source=series?.signal==='light.lux'?series.source:null,key=photonKey(source);
 el('photonCalibrationForm').hidden=!key;
 if(activePhotonKey===key)return;
 activePhotonKey=key;
 const pair=photonReference(source);
 el('photonLux').value=pair?.[0]??'';el('photonPpfd').value=pair?.[1]??'';
 el('removePhotonCalibration').disabled=!pair;
 analysisNote(el('photonCalibrationResult'));
}
function savePhotonCalibration(clear){
 const key=activePhotonKey,source=historyData?.series.find(s=>seriesKey(s)===el('trendSeries').value&&s.signal==='light.lux')?.source;
 if(!key||key!==photonKey(source))return;
 const pair=clear?null:[Number(el('photonLux').value),Number(el('photonPpfd').value)];
 const result=el('photonCalibrationResult');
 if(!clear&&!validPhotonPair(pair)){analysisNote(result,'badReference');return;}
 photonReferences.set(key,pair);
 try{
  if(clear)localStorage.removeItem(key);else localStorage.setItem(key,JSON.stringify(pair));
  analysisNote(result,clear?'referenceRemoved':'referenceSaved');
 }catch(e){analysisNote(result,'referenceTemporary');}
 if(clear){el('photonLux').value='';el('photonPpfd').value='';}
 el('removePhotonCalibration').disabled=clear;
 refreshHistorySummary();
 if(periodResult?.series.source===source)loadTrendAggregate(false);
}
function calibratedPpfd(source,lux){
 const pair=photonReference(source);
 if(!pair||!Number.isFinite(lux)||lux<0)return null;
 const ppfd=lux*(pair[1]/pair[0]);
 return Number.isFinite(ppfd)?ppfd:null;
}
function photonIntegral(source,luxHours){
 const pair=photonReference(source);
 if(!pair||!Number.isFinite(luxHours)||luxHours<0)return null;
 const dose=luxHours*(pair[1]/pair[0])*0.0036;
 return Number.isFinite(dose)?dose:null;
}
function applyLightThreshold(){
 const value=el('lightThreshold').value;
 lightThreshold=value===''?null:value;
 refreshHistorySummary();
}
function applyHistorySpikeDelta(){
 const value=el('trendSpikeDelta').value;
 if(value&&(!Number.isFinite(Number(value))||Number(value)<=0)){
  historySpikeDelta=null;++historySummaryRequest;clearSpikeReview();
  analysisNote(el('trendSpikeResult'),'badSpike');
  return;
 }
 historySpikeDelta=value||null;
 refreshHistorySummary();
}
function historyDuration(seconds){
 if(seconds<60)return measure(seconds,'s');
 const minutes=Math.floor(seconds/60);
 return minutes+' min '+measure(seconds-minutes*60,'s');
}
let activeSpikeReview='',acknowledgedSpikeReview='',spikeReviewTimer=0;
let lastSpikeKey='',spikeExpiresAt=0;
function clearSpikeReview(){
 clearTimeout(spikeReviewTimer);activeSpikeReview='';
 el('spikeReview').hidden=true;
}
function acknowledgeSpikeReview(){
 acknowledgedSpikeReview=activeSpikeReview;
 clearSpikeReview();
}
function showSpikeReview(series,data){
 const latest=data.spikes.latest;
 if(!latest||!state?.cube_id||!state.boot_session_id)return;
 const age=(data.latest_uptime_ms-latest.uptime_ms)>>>0;
 if(age>=300000)return;
 const key=JSON.stringify([state.cube_id,state.boot_session_id,seriesKey(series),latest.uptime_ms,latest.value,latest.baseline]);
 const now=performance.now(),expiresAt=now+300000-age;
 spikeExpiresAt=key===lastSpikeKey?Math.min(spikeExpiresAt,expiresAt):expiresAt;
 lastSpikeKey=key;
 if(key===acknowledgedSpikeReview||now>=spikeExpiresAt)return;
 activeSpikeReview=key;
 el('spikeReview').hidden=false;
 spikeReviewTimer=setTimeout(clearSpikeReview,spikeExpiresAt-now);
}
let historyAnalysis=null;
function analysisNote(node,key=''){
 node.dataset.analysisNote=key;
 node.textContent=key?chartText(key):'';
}
function renderHistoryAnalysis(){
 const view=historyAnalysis;
 if(!view||trendHistoryTier())return;
 const {series,target,range,conflict,query,data}=view;
 const t=chartText,m=periodMeasure,locale=eventLanguages[periodLanguage];
 const summary=el('trendWindowSummary'),targetSummary=el('trendTargetSummary');
 const spikeResult=el('trendSpikeResult'),thresholdResult=el('lightThresholdResult');
 const source=el('trendTargetSource');
 source.textContent=view.custom?t('customRange'):conflict?t('conflictRange'):range
  ?t('ruleRange')+m(range.lower,series.unit)+t('analysisTo')+m(range.upper,series.unit)+'.':'';
 source.hidden=!source.textContent;
 if(!query)return;
 const unit=u=>u==='pp'?locale.percentagePoints:unitLabel(u);
 const changeUnit=series.unit==='%'?'pp':series.unit;
 el('trendTargetUnit').textContent='('+unit(series.unit)+')';
 el('trendSpikeUnit').textContent='('+unit(changeUnit)+')';
 const spikesRequested=query.has('spike_delta');
 if(!data){
  summary.textContent=t(view.failed?'analysisFailed':'analysisLoading');
  targetSummary.textContent=target&&!view.failed?t('targetLoading'):'';
  if(view.failed&&spikesRequested)spikeResult.textContent=t('spikeFailed');
  return;
 }
 const duration=s=>s<60?m(s,'s'):Math.floor(s/60)+' min '+m(s%60,'s');
 const since=tick=>t('ago').replace('{time}',duration(((data.latest_uptime_ms-tick)>>>0)/1000));
 const signed=v=>(v>0?'+':'')+m(v,changeUnit);
 if(data.target){
  const r=data.target;
  targetSummary.textContent=t('inRange')+duration(r.inside_s)+' · '+t('outRange')+duration(r.outside_s)+
   ' · '+t('timeUnknown')+duration(r.unknown_s);
 }
 if(spikesRequested&&historySpikeDelta!==null){
  const spikes=data.spikes;
  if(!data.current||!spikes?.checked)spikeResult.textContent=t('needSpikes');
  else{
   const latest=spikes.latest;
   spikeResult.textContent=spikes.count+t('outliers')+' · '+spikes.checked+t('checked');
   if(latest){
    // Keep close readings and their review threshold distinguishable.
    const pair=(a,b,u,digits)=>{
     while(digits<17&&a.toPrecision(digits)===b.toPrecision(digits))digits++;
     return [a,b].map(v=>v.toLocaleString(locale.locale,{maximumSignificantDigits:digits})+' '+unit(u));
    };
    const [value,baseline]=pair(latest.value,latest.baseline,data.unit,6);
    spikeResult.textContent+=' · '+t('lastSeen')+since(latest.uptime_ms)+
     ' · '+value+t('expectedValue')+baseline;
    if(activeSpikeReview){
     const [delta,threshold]=pair(Math.abs(latest.value-latest.baseline),Number(query.get('spike_delta')),changeUnit,4);
     el('spikeReviewText').textContent=series.source+' · '+t('spikeReview')+delta+t('spikeThreshold')+threshold+'.';
    }
   }
  }
 }
 const coverage=[data.samples_valid+t('ofTotal')+data.samples_expected+t('validReadings')];
 const filter=data.trailing_filter;
 if(filter&&Number(query.get('filter_samples'))===filter.samples){
  coverage.push(t('rawValue')+m(filter.raw,data.unit),t('medianLast')+filter.samples+
   (Number.isFinite(filter.median)?t('pointCount')+m(filter.median,data.unit):t('readingsMissing')));
 }
 const exposure=data.light_exposure;
 if(data.current&&series.signal==='light.lux'&&exposure){
  const precise=v=>v.toLocaleString(locale.locale,{maximumSignificantDigits:4});
  const ppfd=calibratedPpfd(series.source,exposure.latest_lux);
  if(ppfd!==null)coverage.push(t('lightLast')+m(exposure.latest_lux,'lx'),t('lightPpfd')+precise(ppfd)+' µmol/m²/s');
  if(Number.isFinite(exposure.threshold_lux)){
   const parts=[t('atLeast')+m(exposure.threshold_lux,'lx')+' '+duration(exposure.at_or_above_s),
    t('underLux')+duration(exposure.below_s),t('timeUnknown')+duration(exposure.unknown_s)];
   const transitions=exposure.transitions,latest=transitions?.latest;
   if(latest&&['rising','falling'].includes(latest.direction)){
    parts.push(t('lastLight')+t(latest.direction==='rising'?'lightUp':'lightDown'),since(latest.uptime_ms),
     m(latest.before_lux,'lx')+' → '+m(latest.after_lux,'lx'));
   }else if(transitions?.checked>0)parts.push(t('noLightChange'));
   thresholdResult.textContent=parts.join(' · ');
  }
  coverage.push(Number.isFinite(exposure.lux_hours)?m(exposure.lux_hours,'lx·h'):t('needLight'));
  const photons=photonIntegral(series.source,exposure.lux_hours);
  if(photons!==null)coverage.push(t('photonAmount')+precise(photons)+' mol/m²');
  coverage.push(t('observedTime')+duration(exposure.observed_s),t('timeUnknown')+duration(exposure.unknown_s));
 }
 const stats=[];
 if(!data.current)stats.push(t('oldReadings'));
 else if(data.mean===null)stats.push(t('needReadings'));
 else{
  stats.push(t('analysisMean')+m(data.mean,data.unit),'Min '+m(data.minimum,data.unit),'Max '+m(data.maximum,data.unit));
  if(Number.isFinite(data.median))stats.push('Median '+m(data.median,data.unit));
  if(Number.isFinite(data.standard_deviation))stats.push(t('deviation')+m(data.standard_deviation,changeUnit));
  stats.push(data.change===null?t('noChangeValue'):t('changeValue')+signed(data.change));
  if(Number.isFinite(data.rate_per_minute))stats.push(signed(data.rate_per_minute)+t('overSpan')+duration(data.change_span_s));
 }
 stats.push(data.current&&Number.isFinite(data.trend_per_minute)?t('linearTrend')+signed(data.trend_per_minute)+'/min':t('noTrend'));
 const estimate=data.temperature_estimate;
 if(estimate)stats.push(data.current&&Number.isFinite(estimate.value)
  ?t('forecast')+m(estimate.ahead_s/60,'min')+t('ahead')+m(estimate.value,data.unit):t('noForecast'));
 summary.textContent=[...stats,...coverage].join(' · ');
}
function validAnalysisResponse(data,series,query){
 const minutes=Number(query.get('minutes')),seconds=minutes*60;
 if(data?.capture!==undefined&&(!state?.cube_id||!state.boot_session_id||
    data.capture?.cube_id!==state.cube_id||data.capture.boot_session_id!==state.boot_session_id))return false;
 if(data?.source!==series.source||data.signal!==series.signal||data.unit!==series.unit||
    data.window_min!==minutes||typeof data.current!=='boolean'||!isUint32(data.latest_uptime_ms)||
    data.samples_expected!==minutes*2||!isUint32(data.samples_valid)||data.samples_valid>data.samples_expected)return false;
 // The response echoes decimal bounds through ArduinoJson. Time totals
 // have millisecond resolution and must account for the entire window.
 const matches=(key,value)=>query.has(key)&&Number.isFinite(value)&&
  Math.abs(Number(query.get(key))-value)<=Math.abs(value)*1e-8;
 const covers=(duration,...parts)=>parts.every(v=>Number.isFinite(v)&&v>=0)&&
  Math.abs(parts.reduce((a,b)=>a+b,0)-duration)<0.0005;
 const target=data.target;
 if(query.has('lower')||target!==undefined){
  if(!matches('lower',target?.lower)||!matches('upper',target?.upper)||
     !covers(seconds,target.inside_s,target.outside_s,target.unknown_s))return false;
 }
 const light=data.light_exposure;
 if(series.signal==='light.lux'){
  if(!light||!covers(seconds,light.observed_s,light.unknown_s))return false;
  if(query.has('light_threshold_lux')||light.threshold_lux!==undefined){
   if(!matches('light_threshold_lux',light.threshold_lux)||
      !covers(light.observed_s,light.at_or_above_s,light.below_s))return false;
  }
 }else if(light!==undefined)return false;
 const estimate=data.temperature_estimate;
 if(estimate!==undefined&&(series.signal!=='climate.temperature_c'||minutes!==5||estimate?.ahead_s!==300||
    (estimate.value!==null&&(!data.current||data.samples_valid!==10||!Number.isFinite(estimate.value)))))return false;
 const spikes=data.spikes;
 if(query.has('spike_delta')||spikes!==undefined){
  if(!matches('spike_delta',spikes?.minimum_delta)||spikes.minimum_delta<=0||
     !isUint32(spikes.checked)||spikes.checked>Math.max(0,data.samples_valid-4)||
     (!data.current&&spikes.checked)||!isUint32(spikes.count)||spikes.count>spikes.checked)return false;
  const latest=spikes.latest;
  if(!spikes.count){
   if(latest!==null)return false;
  }else{
   // The centre needs two 30 s captures on each side inside the window.
   if(!isUint32(latest?.uptime_ms)||!Number.isFinite(latest.value)||!Number.isFinite(latest.baseline))return false;
   const age=(data.latest_uptime_ms-latest.uptime_ms)>>>0;
   const delta=Math.abs(latest.value-latest.baseline);
   const rounding=Number.EPSILON*Math.max(Math.abs(latest.value),Math.abs(latest.baseline),delta);
   if(age<60000||age+60000>=seconds*1000||!Number.isFinite(delta)||
      delta-Number(query.get('spike_delta'))<=rounding)return false;
   if(data.minimum!=null||data.maximum!=null){
    if(![data.minimum,data.maximum].every(Number.isFinite)||
       [latest.value,latest.baseline].some(n=>n<data.minimum||n>data.maximum))return false;
   }
  }
 }
 return !query.has('filter_samples')||data.trailing_filter?.samples===Number(query.get('filter_samples'));
}
async function refreshHistorySummary(){
 if(document.hidden)return;
 clearSpikeReview();
 historyAnalysis=null;
 const serial=++historySummaryRequest;
 if(trendHistoryTier())return;
 const selected=el('trendSeries').value;
 const series=historyData?.series.find(item=>seriesKey(item)===selected);
 analysisNote(el('trendSpikeResult'));
 el('lightThresholdResult').textContent='';
 if(selected!==historyTargetKey){
  historyTargetKey=selected;
  historyTarget=historyTargets.get(selected)||null;
  lightThreshold=null;
  historySpikeDelta=null;
  el('lightThreshold').value='';
  el('trendSpikeDelta').value='';
  el('trendTargetLower').value=historyTarget?.lower||'';
  el('trendTargetUpper').value=historyTarget?.upper||'';
  analysisNote(el('trendTargetError'));
 }
 el('trendTargetForm').hidden=!series;
 el('clearTrendTarget').disabled=!historyTarget;
 el('lightThresholdForm').hidden=series?.signal!=='light.lux';
 showPhotonCalibration(series);
 el('trendSpikes').hidden=series?.kind!=='sensor';
 const {range,conflict}=configuredHistoryRange(series);
 const target=historyTarget||range;
 const view=historyAnalysis={series,target,range,conflict,custom:!!historyTarget};
 if(!series||!connected||!['overview','history'].includes(currentView)){
  el('trendWindowSummary').textContent=el('trendTargetSummary').textContent='';
  renderHistoryAnalysis();
  return;
 }
 const query=new URLSearchParams({source:series.source,signal:series.signal,minutes:el('trendWindow').value,
  ...(target||{}),
  ...(el('trendFilter').value!=='0'?{filter_samples:el('trendFilter').value}:{}),
  ...(series.kind==='sensor'&&historySpikeDelta!==null?{spike_delta:historySpikeDelta}:{}),
  ...(series.signal==='light.lux'&&lightThreshold!==null?{light_threshold_lux:lightThreshold}:{})});
 view.query=query;
 renderHistoryAnalysis();
 try{
  const {response,data}=await apiRequest('/api/v1/history/summary?'+query,{cache:'no-store'});
  if(serial!==historySummaryRequest||!connected)return;
  if(!response.ok||!validAnalysisResponse(data,series,query))throw Error();
  view.data=data;
  if(query.has('spike_delta'))showSpikeReview(series,data);
  renderHistoryAnalysis();
 }catch(error){
  if(serial!==historySummaryRequest)return;
  clearSpikeReview();
  view.data=null;view.failed=true;
  renderHistoryAnalysis();
 }
}
const trendTiers={
 daily:{capacity:288,seconds:300},
 weekly:{capacity:336,seconds:1800},
 monthly:{capacity:720,seconds:3600}
};
function validBucketReport(data,series,tier){
 const spec=trendTiers[tier];
 if(!spec||!data||data.available===false||data.source!==series.source||data.signal!==series.signal||
    data.unit!==series.unit||('kind' in data&&data.kind!==series.kind)||
    ('interval_s' in data&&data.interval_s!==spec.seconds)||('capacity' in data&&data.capacity!==spec.capacity)||
    !Array.isArray(data.buckets)||data.buckets.length>spec.capacity)return false;
 const first=data.buckets[0]?.uptime_ms,step=spec.seconds*1000;
 let previous=-1;
 for(const b of data.buckets){
  if(!isUint32(b?.uptime_ms)||!isUint32(b.captures)||b.captures>spec.seconds/30||
     !isUint32(b.valid)||b.valid>b.captures)return false;
  // The retained range is shorter than one full uptime wrap.
  const offset=(b.uptime_ms-first)>>>0;
  if(offset<=previous||offset%step||offset>=step*spec.capacity)return false;
  previous=offset;
  if(b.epoch_s!=null&&(!isUint32(b.epoch_s)||!b.epoch_s))return false;
  if('time_consistent' in b&&typeof b.time_consistent!=='boolean')return false;
  const stats=[b.minimum,b.mean,b.maximum];
  if(b.valid===0?stats.some(v=>v!==null):!stats.every(Number.isFinite)||b.minimum>b.mean||b.mean>b.maximum)return false;
 }
 return true;
}
let trendAggregate=null,trendAggregateCatalog=null,trendAggregateRequest=0;
let trendAggregateAt=-Infinity,trendAggregateBusy=false;
function trendHistoryTier(){
 const range=el('trendRange').value;
 return Object.hasOwn(trendTiers,range)?range:null;
}
el('trendPeriods').addEventListener('click',event=>{
 const range=event.target.dataset.range;
 if(!range)return;
 if(el('trendRange').value===range){
  if(trendHistoryTier())loadTrendAggregate();
  else refreshHistory();
  return;
 }
 el('trendRange').value=range;
 changeTrendRange();
});
function changeTrendRange(){
 clearPidPreview();syncPidPreview();
 clearSpikeReview();
 const tier=trendHistoryTier();
 ++trendAggregateRequest;++historySummaryRequest;
 trendAggregate=null;trendAggregateCatalog=null;trendAggregateBusy=false;
 trendAggregateAt=-Infinity;historyPointUptime=null;
 clearPeriodHistory('');
 chartRangeText();
 el('trendAnalysis').hidden=!!tier;
 if(tier){
  el('trendSpikes').hidden=true;
  el('lightThresholdForm').hidden=true;
  showPhotonCalibration(null);
  drawHistory();
  loadTrendAggregate();
 }else{
  showLiveHistory();
  if(!historyData)refreshHistory();
 }
}
function changeTrendSeries(comparisonOnly=false){
 historyPointUptime=null;
 if(!comparisonOnly){clearPidPreview();syncPidPreview();}
 if(!comparisonOnly)refreshHistoryComparison();
 if(trendHistoryTier()){
  trendAggregate=null;clearPeriodHistory(connected?'loading':'offline');
  drawHistory();
  loadTrendAggregate(false);
 }else{
  if(connected&&historyFetchedAt!==null)chartStatusText(el('trendSeries').selectedOptions[0]?.disabled?'missingSeries':'live');
  drawHistory();
  if(!comparisonOnly)refreshHistorySummary();
 }
}
async function loadTrendAggregate(reloadCatalog=true){
 if(document.hidden)return;
 const tier=trendHistoryTier();
 if(!tier||!connected){chartStatusText('offline');return;}
 const serial=++trendAggregateRequest,path=bucketHistoryPath(tier);
 clearPeriodHistory('loading');
 const visibility=statusVisibilityEpoch;
 const current=()=>serial===trendAggregateRequest&&tier===trendHistoryTier()&&connected&&!document.hidden&&visibility===statusVisibilityEpoch;
 let failure='missingTier';
 trendAggregateBusy=true;trendAggregateAt=performance.now();
 chartStatusText('loadingTier');
 try{
  if(reloadCatalog||!trendAggregateCatalog){
   const {response,data}=await apiRequest(path,{cache:'no-store'});
   if(!current())return;
   if(!response.ok||data.available===false||!Array.isArray(data.series))throw Error('Zeitraum nicht verfügbar.');
   trendAggregateCatalog=data.series;
   renderTrendSeries(trendAggregateCatalog);
  }
  const choices=chosenTrendSeries();
  if(!choices.length){
   trendAggregate=null;
   chartStatusText(trendAggregateCatalog.length?'missingSeries':'emptyTier');
   setPeriodStatus(trendAggregateCatalog.length?'failed':'empty');
   drawHistory();
   return;
  }
  const reports=[];
  for(const series of choices){
   const query=new URLSearchParams({source:series.source,signal:series.signal});
   try{
    const {response,data}=await apiRequest(path+'?'+query,{cache:'no-store'});
    if(!current())return;
    if(!response.ok||!validBucketReport(data,series,tier))throw Error();
    reports.push({series,data});
   }catch(error){
    if(!current())return;
    if(series===choices[0]){failure='missingSeries';throw error;}
    // A missing optional track must not replace or discard the primary series.
   }
  }
  periodResult=reports[0];
  const samples=periodResult.data.buckets.map(bucket=>bucket.time_consistent===true?bucket:{...bucket,epoch_s:null});
  trendAggregate={samples,series:reports.map(({series,data})=>{
   const byUptime=new Map(data.buckets.map(bucket=>[bucket.uptime_ms,bucket]));
   return {...series,values:samples.map(({uptime_ms})=>{
    const bucket=byUptime.get(uptime_ms);
    return bucket?.valid>0?bucket.mean:null;
   })};
  })};
  chartStatusText(samples.length?'aggregate':'emptyTier');
  if(el('trendDetails').open)renderPeriodHistory(periodResult.series,periodResult.data);
  drawHistory();
 }catch(error){
  if(!current())return;
  if(failure==='missingSeries')trendAggregate=null;
  chartStatusText(trendAggregate?'stale':failure);
  clearPeriodHistory(failure==='missingSeries'?'failed':'unavailable');
  drawHistory();
 }finally{
  if(serial===trendAggregateRequest){
   trendAggregateBusy=false;
   if(!current())trendAggregateAt=-Infinity;
  }
 }
}
function refreshHistoryComparison(){
 const catalog=trendCatalog(),key=el('trendSeries').value;
 for(const [picker,kind] of [['trendCompare','sensor'],['trendOutput','output']]){
  const select=el(picker),matches=catalog.filter(s=>s.kind===kind&&seriesKey(s)!==key);
  if(select.value===key)select.value='';
  fillTrendPicker(select,matches,chartText(picker==='trendCompare'?'noCompare':'noOutput'));
  select.disabled=!matches.length&&!select.value;
 }
}
function chosenTrendSeries(){
 const catalog=trendCatalog();
 const [main,compare,output]=['trendSeries','trendCompare','trendOutput'].map(id=>
  catalog.find(s=>seriesKey(s)===el(id).value));
 return main?[main,compare,output].filter(Boolean):[];
}
for(const name of ['compare','output']){
 const trigger=el(name+'Button'),picker=el(name+'Picker');
 trigger.onclick=()=>{
  picker.hidden=!picker.hidden;
  trigger.setAttribute('aria-expanded',String(!picker.hidden));
  if(!picker.hidden)picker.querySelector('select').focus();
 };
}
function drawHistoryEvents(ctx,origin,duration,left,top,w,h){
 const details=el('trendEvents'),list=el('trendEventList'),note=el('trendEventNote');
 if(!el('eventHistory').open)return;
 const language=eventLanguages[eventLanguage],t=eventChartText;
 list.replaceChildren();
 const log=state?.event_log,events=(log?.events||[]).filter(e=>Number.isInteger(e.uptime_ms)&&
  ((e.uptime_ms-origin)>>>0)<=duration).reverse();
 note.textContent=t(events.length?'markers':'empty');
 if(log?.overwritten)note.textContent+=' '+t('replaced');
 ctx.save();
 ctx.strokeStyle=getComputedStyle(details).color;
 ctx.globalAlpha=.55;
 ctx.lineWidth=1;
 ctx.setLineDash([2,3]);
 for(const e of events){
  const x=left+(duration?(((e.uptime_ms-origin)>>>0)/duration)*w:w/2);
  ctx.beginPath();ctx.moveTo(x,top);ctx.lineTo(x,top+h);ctx.stroke();
  const item=document.createElement('li');
  const time=e.epoch_s?new Date(e.epoch_s*1000).toLocaleString(language.locale,{
   ...(trendHistoryTier()?{day:'2-digit',month:'2-digit'}:{}),hour:'2-digit',minute:'2-digit',second:'2-digit',timeZone:state.schedule_timezone||'Europe/Berlin'
  }):'+'+eventMeasure(((e.uptime_ms-origin)>>>0)/1000,'s',language)+' '+t('elapsed');
  item.textContent=(Number.isInteger(e.sequence)?'#'+e.sequence+' · ':'')+time+' · '+eventText(e,language);
  list.append(item);
 }
 ctx.restore();
}
function liveHistoryWindow(filter=0){
 const samples=historyData?.samples||[],series=chosenTrendSeries();
 const end=samples[samples.length-1]?.uptime_ms;
 const limit=Number(el('trendRange').value)*60000;
 const first=samples.findIndex(sample=>((end-sample.uptime_ms)>>>0)<=limit);
 return {
  samples:samples.slice(first),
  filtered:series[0]&&(filter===3||filter===5)?historyMedian(series[0].values,samples,filter).slice(first):null,
  series:series.map(item=>({...item,values:item.values.slice(first)}))
 };
}
function trendWindowData(filter=0){
 return trendHistoryTier()?(trendAggregate||{samples:[],series:[]}):liveHistoryWindow(filter);
}
async function downloadLiveHistoryJson(single=false){
 if(!historyData?.samples.length||!historyData.series.length)return;
 const key=el('trendSeries').value,identified=el('trendIncludeIdentity').checked;
 const sensor=single&&historyData.series.find(s=>s.kind==='sensor'&&seriesKey(s)===key);
 if(single&&(!sensor||trendHistoryTier()))return;
 let snapshot=historyData;
 if(single||identified){
  const session=historySession,cube=state?.cube_id,boot=state?.boot_session_id;
  try{
   if(!connected||!cube||!boot)throw Error();
   const query=new URLSearchParams({identity:'1'});
   if(single){query.set('sample_ages','1');query.set('source',sensor.source);query.set('signal',sensor.signal);}
   const {response,data}=await apiRequest('/api/v1/history?'+query,{cache:'no-store'});
   if(session!==historySession||!connected||cube!==state?.cube_id||boot!==state?.boot_session_id)return;
   if(!response.ok||!validLiveHistory(data,true,single)||
      data.capture.cube_id!==cube||data.capture.boot_session_id!==boot)throw Error();
   if(single){
    if(key!==el('trendSeries').value||trendHistoryTier())return;
    const item=data.series[0];
    if(seriesKey(item)!==key||item.unit!==sensor.unit)throw Error();
   }
   if(!identified)delete data.capture;
   snapshot=data;
  }catch(error){if(session===historySession)chartStatusText(single?'ageError':'identityError');return;}
 }
 if(!downloadJson(snapshot,single?'grova-sensorverlauf.json':'grova-verlauf-live.json',single?24*1024:384*1024,0)){
  chartStatusText('sizeError');
 }
}
function downloadTrendHistoryCsv(){
 const {samples,series}=trendWindowData(),tier=trendHistoryTier();
 if(!series.length||!samples.length)return;
 const valueColumn=tier?'mean:':'value:';
 const headers=['uptime_ms','epoch_s',...series.map(s=>valueColumn+seriesKey(s)+' ['+s.unit+']')];
 const number=value=>Number.isFinite(value)?value:'';
 const rows=[headers,...samples.map((sample,n)=>[
  number(sample.uptime_ms),sample.time_consistent===false?'':number(sample.epoch_s),
  ...series.map(s=>number(s.values[n]))
 ])];
 downloadCsv(rows,tier?'grova-diagramm-'+tier+'.csv':'grova-verlauf-live.csv');
}
let historyPointUptime=null;
function selectHistoryPoint(){
 const {samples}=trendWindowData();
 historyPointUptime=samples[Number(el('trendPoint').value)]?.uptime_ms??null;
 drawHistory();
}
function updateHistoryPoint(samples,series,filtered,filter){
 const language=eventLanguages[periodLanguage];
 const control=el('trendPoint'),output=el('trendPointValue');
 control.disabled=!samples.length||!series.length;
 control.max=Math.max(0,samples.length-1);
 if(control.disabled){output.textContent=chartText('noPoint');control.removeAttribute('aria-valuetext');return null;}
 const selected=samples.findIndex(sample=>sample.uptime_ms===historyPointUptime);
 const index=selected<0?samples.length-1:selected;
 control.value=index;
 const sample=samples[index];
 const time=sample.epoch_s&&sample.time_consistent!==false?new Date(sample.epoch_s*1000).toLocaleString(eventLanguages[periodLanguage].locale,{
  timeZone:state?.schedule_timezone||'Europe/Berlin'
 }):periodMeasure(sample.uptime_ms/1000,'s')+' '+language.sinceStart+' · '+language.unknownTime;
 control.setAttribute('aria-valuetext',chartText(trendHistoryTier()?'bucket':'point')+(index+1)+language.of+samples.length+' · '+time);
 const detail=[time,...series.map(item=>periodLabel(item)+' · '+periodMeasure(item.values[index],item.unit))];
 if(filtered)detail.push(chartText('median')+filter+chartText('readings')+': '+periodMeasure(filtered[index],series[0].unit));
 output.textContent=detail.join(' | ');
 return sample;
}
function drawHistoryTarget(ctx,series,min,max,left,top,w,h){
 const manual=series&&historyTargets.get(seriesKey(series)),note=el('trendBand');
 const target=manual||configuredHistoryRange(series).range;
 note.hidden=!target||min===undefined;
 if(note.hidden){note.textContent='';return;}
 const lower=Number(target.lower),upper=Number(target.upper);
 note.textContent=chartText(manual?'target':'limits')+': '+periodMeasure(lower,series.unit)+periodText('until')+periodMeasure(upper,series.unit);
 if(upper<min||lower>max){
  note.textContent+=' · '+chartText(upper<min?'below':'above');
  return;
 }
 const y=top+(max-Math.min(max,upper))*h/(max-min);
 const bottom=top+(max-Math.max(min,lower))*h/(max-min);
 ctx.save();
 ctx.fillStyle='#75c69a';
 ctx.globalAlpha=.28;
 ctx.fillRect(left,Math.min(y,top+h-2),w,Math.max(2,bottom-y));
 ctx.restore();
}
function historyMedian(values,samples,count){
 const maximumGap=(historyData?.interval_s??30)*1500;
 return samples.map((_,index)=>{
  if(index+1<count)return null;
  const first=index+1-count,window=values.slice(first,index+1);
  if(window.length!==count||!window.every(Number.isFinite))return null;
  for(let n=first+1;n<=index;n++){
   const gap=(samples[n].uptime_ms-samples[n-1].uptime_ms)>>>0;
   if(!gap||gap>maximumGap)return null;
  }
  return window.sort((a,b)=>a-b)[Math.floor(count/2)];
 });
}
const comparisonPorts=['OUT12_1','OUT12_2','OUT5_1','0_10V_OUT_1','0_10V_OUT_2','FAN1','FAN2'];
function actuationComparisonText(h,sensor,port,samples){
 const t=chartText,missing=t('missingRows');
 if(h?.volatile!==true||h.interval_s!==30||!samples.length)return missing;
 const first=h.samples.length-samples.length, rows=new Map();
 for(const id of comparisonPorts){
  const matches=h.series.filter(r=>r.source===id&&r.signal==='actuation.percent'&&r.kind==='output'&&r.unit==='%');
  if(matches.length!==1||matches[0].values?.length!==h.samples.length)return missing;
  rows.set(id,matches[0].values.slice(first));
 }
 const values=rows.get(port),time=[0];
 if(!values||sensor.values?.length!==h.samples.length||!samples.every(s=>isUint32(s.uptime_ms)))return missing;
 let change=-1;
 for(let i=1;i<samples.length;i++){
  const dt=(samples[i].uptime_ms-samples[i-1].uptime_ms)>>>0;
  if(!dt||dt>=0x80000000)return missing;
  time.push(time[i-1]+dt);
  if(dt<=60000&&Number.isFinite(values[i])&&Number.isFinite(values[i-1])&&Math.abs(values[i]-values[i-1])>=10)change=i;
 }
 if(change<0)return t('noChange');
 const center=time[change],low=center-120000,high=center+120000;
 if(low<0||time[time.length-1]<high)return t('short');
 const indexes=time.map((_,i)=>i).filter(i=>time[i]>=low&&time[i]<=high);
 let previous=low;
 for(const i of indexes){
  if(time[i]-previous>60000)return t('gap');
  previous=time[i];
 }
 if(high-previous>60000)return t('gap');
 for(const duty of rows.values()){
  if(indexes.some(i=>!Number.isFinite(duty[i])||duty[i]<0||duty[i]>100))return missing;
 }
 const overlaps=[];
 for(const [id,duty] of rows){
  if(id===port){
   if(indexes.some(i=>duty[i]!==values[i<change?change-1:change]))return t('extra');
  }else if(indexes.some(i=>duty[i]!==duty[indexes[0]]))overlaps.push(id);
 }
 if(overlaps.length)return t('overlap')+': '+overlaps.join(', ')+'.';
 const before=[],after=[];
 for(const i of indexes){
  const v=sensor.values[first+i];
  if(time[i]<high&&Number.isFinite(v))(i<change?before:after).push(v);
 }
 if(Math.min(before.length,after.length)<3)return t('tooFewRows');
 function median(list){
  list.sort((a,b)=>a-b);
  return (list[Math.floor((list.length-1)/2)]+list[Math.floor(list.length/2)])/2;
 }
 const a=median(before),b=median(after);
 return port+' '+periodMeasure(values[change-1],'%')+' → '+periodMeasure(values[change],'%')+
  ' · '+t('before')+' '+periodMeasure(a,sensor.unit)+' ('+before.length+') · '+t('after')+' '+periodMeasure(b,sensor.unit)+
  ' ('+after.length+') · '+t('difference')+' '+periodMeasure(b-a,sensor.unit==='%'?'pp':sensor.unit)+'. '+t('causality');
}
function renderActuationComparison(){
 const panel=el('actuationComparison');
 const sensor=historyData?.series.find(s=>s.kind==='sensor'&&seriesKey(s)===el('trendSeries').value);
 panel.hidden=!!trendHistoryTier()||!sensor;
 if(panel.hidden||!panel.open)return;
 const select=el('actuationComparisonPort');
 if(!select.options.length)for(const id of comparisonPorts)select.add(new Option(id,id));
 el('actuationComparisonResult').textContent=actuationComparisonText(historyData,sensor,select.value,liveHistoryWindow().samples);
}
function sampleTime(sample,compact=false){
 if(!sample)return '';
 if(!sample.epoch_s||sample.time_consistent===false){
  return '+'+periodMeasure(sample.uptime_ms/1000,'s');
 }
 const tier=trendHistoryTier();
 const date=tier||!compact?{day:'2-digit',month:'2-digit'}:{};
 return new Date(sample.epoch_s*1000).toLocaleString(eventLanguages[periodLanguage].locale,{
  ...date,hour:'2-digit',minute:'2-digit',...(!tier&&!compact?{second:'2-digit'}:{}),
  timeZone:state?.schedule_timezone||'Europe/Berlin'});
}
function trendInterval(){
 return trendTiers[trendHistoryTier()]?.seconds||30;
}
function chartGap(samples,index){
 if(!index)return false;
 const elapsed=(samples[index].uptime_ms-samples[index-1].uptime_ms)>>>0;
 return elapsed>trendInterval()*(trendHistoryTier()?1000:1500);
}
function renderTrendStats(samples,s){
 const t=chartText,tier=trendHistoryTier(),values=s?.values||[];
 const index=values.findLastIndex(Number.isFinite);
 el('trendStats').hidden=index<0;
 const source=el('trendSource'),select=el('trendSeries');
 const caption=select.selectedOptions[0]?.textContent||'';
 const context=el('trendCanvas').getContext('2d');
 context.font=getComputedStyle(select).font;
 source.hidden=!caption||context.measureText(caption).width<select.clientWidth-48;
 source.textContent=caption;
 const resolution=t(({daily:'resolutionDay',weekly:'resolutionWeek',monthly:'resolutionMonth'})[tier]||'resolutionLive');
 const range=el('trendRange').value;
 const parts=[];
 let gapNote='';
 if(!tier&&range!=='60')parts.push(t('shortWindow')+' '+range+' min');
 if(s&&samples.length){
  const elapsed=((samples.at(-1).uptime_ms-samples[0].uptime_ms)>>>0)/1000;
  const valid=tier?samples.reduce((n,b)=>n+b.valid,0):values.filter(Number.isFinite).length;
  const total=tier?samples.reduce((n,b)=>n+b.captures,0):samples.length;
  // Live points have exact uptimes. Buckets report the number of 30 s captures.
  const span=tier?total*30:elapsed;
  const hours=Math.floor(span/3600),minutes=Math.floor(span%3600/60),seconds=Math.floor(span%60);
  if(span)parts.push([hours&&hours+' h',minutes&&minutes+' min',seconds&&seconds+' s'].filter(Boolean).join(' '));
  const gaps=valid<total||samples.some((_,i)=>chartGap(samples,i));
  if(gaps)gapNote='\n'+t('gapNotice')+' · '+valid+' / '+total+t('validCount');
 }
 parts.push(resolution,t('fromBoot'));
 el('trendResolution').textContent=parts.join(' · ')+gapNote;
 if(index<0)return;
 const valid=samples.filter((sample,n)=>Number.isFinite(values[n]));
 const low=tier?valid.map(sample=>sample.minimum):values.filter(Number.isFinite);
 const high=tier?valid.map(sample=>sample.maximum):low;
 el('latestCaption').textContent=t(tier?'avg':'recorded')+' · '+sampleTime(samples[index]);
 el('trendLatest').textContent=periodMeasure(values[index],s.unit);
 el('trendMin').textContent=periodMeasure(Math.min(...low),s.unit);
 el('trendMax').textContent=periodMeasure(Math.max(...high),s.unit);
}
function renderLiveTable(samples,s){
 const table=el('liveTable');
 el('liveTableWrap').hidden=!!trendHistoryTier()||!s||!samples.length;
 if(el('liveTableWrap').hidden||!el('trendDetails').open)return;
 table.caption.textContent=periodLabel(s);
 const head=table.tHead;
 head.replaceChildren();
 const header=head.insertRow();
 for(const label of [chartText('time'),chartText('reading')]){
  const cell=document.createElement('th');cell.textContent=label;header.append(cell);
 }
 const body=table.tBodies[0];
 body.replaceChildren();
 for(let i=samples.length-1;i>=0;i--){
  const row=body.insertRow();
  row.insertCell().textContent=sampleTime(samples[i]);
  row.insertCell().textContent=periodMeasure(s.values[i],s.unit);
 }
}
el('trendDetails').addEventListener('toggle',()=>{
 if(el('trendDetails').open&&periodResult)renderPeriodHistory(periodResult.series,periodResult.data);
});
function renderTrendTrack(name,select,samples,item,overlay){
 const track=el(name+'Track'),canvas=track.querySelector('canvas'),output=name==='output';
 track.hidden=!select.value;
 canvas.hidden=true;
 if(track.hidden)return;
 const label=track.querySelector('p');
 const values=item?.values.filter(Number.isFinite)||[];
 const title=select.selectedOptions[0].textContent;
 label.textContent=title+' · '+(values.length?unitLabel(item.unit):chartText('noMatch'));
 if(!values.length)return;
 if(trendHistoryTier())label.textContent+=' · '+chartText('averages')+chartText(trendHistoryTier());
 if(overlay){
  label.textContent+=chartText('dashed');
  return;
 }
 canvas.hidden=false;
 canvas.setAttribute('aria-label',label.textContent);
 const width=canvas.clientWidth,height=canvas.clientHeight;
 if(!width||!height)return;
 const scale=Math.min(devicePixelRatio||1,2),left=60,right=width-12;
 canvas.width=width*scale;canvas.height=height*scale;
 const ctx=canvas.getContext('2d');ctx.scale(scale,scale);
 const low=output?0:Math.min(...values),high=output?100:Math.max(...values);
 ctx.font='11px system-ui';ctx.fillStyle=getComputedStyle(track).color;
 for(const [value,y] of [[high,14],[low,height-12]]){
  ctx.fillText(periodMeasure(value),2,y+3);
  ctx.strokeStyle=getComputedStyle(el('trendHistory')).getPropertyValue('--line');
  ctx.beginPath();ctx.moveTo(left,y);ctx.lineTo(right,y);ctx.stroke();
 }
 const origin=samples[0].uptime_ms,span=(samples.at(-1).uptime_ms-origin)>>>0;
 ctx.fillStyle=ctx.strokeStyle=output?'#f2c780':'#62baff';ctx.lineWidth=2;
 let previous;
 for(const [i,value] of item.values.entries()){
  if(!Number.isFinite(value)){previous=null;continue;}
  const x=left+(span?((samples[i].uptime_ms-origin)>>>0)/span:.5)*(right-left);
  const y=low===high?height/2:14+(high-value)/(high-low)*(height-26);
  // Output setpoints are samples. A connecting line would imply activity between them.
  if(!output&&previous&&!chartGap(samples,i)){
   ctx.beginPath();ctx.moveTo(...previous);ctx.lineTo(x,y);ctx.stroke();
  }
  ctx.fillRect(x-1.5,y-1.5,3,3);previous=[x,y];
 }
}
function drawHistory(){
 renderActuationComparison();
 el('trendSensorJson').disabled=!!trendHistoryTier()||!historyData?.series.some(s=>s.kind==='sensor'&&seriesKey(s)===el('trendSeries').value);
 const canvas=el('trendCanvas'),ctx=canvas.getContext('2d'),width=Math.max(240,canvas.clientWidth),height=canvas.clientHeight||220,scale=Math.min(devicePixelRatio||1,2);canvas.width=width*scale;canvas.height=height*scale;ctx.scale(scale,scale);ctx.clearRect(0,0,width,height);const palette=getComputedStyle(el('trendHistory'));const aggregate=!!trendHistoryTier();el('trendFilterLabel').hidden=aggregate;const filter=Number(el('trendFilter').value);
 const {series:all,samples,filtered}=trendWindowData(filter),s=all[0];
 const comparison=all.find(item=>seriesKey(item)===el('trendCompare').value);
 const output=all.find(item=>seriesKey(item)===el('trendOutput').value);
 const overlay=s&&comparison&&s.unit===comparison.unit&&s.signal===comparison.signal;
 const series=overlay?[s,comparison]:s?[s]:[];
 el('trendCsv').disabled=!s||!samples.length;
 const point=updateHistoryPoint(samples,all,filtered,filter);
 renderTrendStats(samples,s);
 renderLiveTable(samples,s);
 renderTrendTrack('compare',el('trendCompare'),samples,comparison,overlay);
 renderTrendTrack('output',el('trendOutput'),samples,output,false);
 const finite=series.flatMap(item=>item.values.filter(Number.isFinite));
 if(filtered)finite.push(...filtered.filter(Number.isFinite));
 if(!s||!finite.length){drawHistoryTarget(ctx,null);el('trendEventList').replaceChildren();el('trendEventNote').textContent=eventChartText('invalid');el('trendSummary').textContent=chartText(aggregate?'emptyMeans':'empty');canvas.setAttribute('aria-label',el('trendSummary').textContent);ctx.fillStyle=palette.color;ctx.font='13px system-ui';ctx.fillText(chartText('canvas'),12,40,width-24);return;}
 const low=Math.min(...finite),high=Math.max(...finite),pad=low===high?Math.max(1,Math.abs(low)*.05):(high-low)*.1,min=s.unit==='%'&&low>=0&&high<=100?Math.max(0,low-pad):low-pad,max=s.unit==='%'&&low>=0&&high<=100?Math.min(100,high+pad):high+pad,left=60,right=12,top=16,bottom=30,w=width-left-right,h=height-top-bottom;drawHistoryTarget(ctx,s,min,max,left,top,w,h);ctx.font='11px system-ui';ctx.strokeStyle=palette.getPropertyValue('--line');ctx.fillStyle=palette.color;for(let n=0;n<=4;n++){const y=top+n*h/4;ctx.beginPath();ctx.moveTo(left,y);ctx.lineTo(width-right,y);ctx.stroke();ctx.fillText(periodMeasure(max-(max-min)*n/4),2,y+4,left-8);}
 const origin=samples[0]?.uptime_ms||0,last=samples[samples.length-1],duration=last?((last.uptime_ms-origin)>>>0):0; drawHistoryEvents(ctx,origin,duration,left,top,w,h);
 if(point&&el('trendDetails').open&&el('trendPointDetails').open){
  const x=left+(duration?(((point.uptime_ms-origin)>>>0)/duration)*w:w/2);
  ctx.strokeStyle=palette.color;ctx.lineWidth=1;
  ctx.beginPath();ctx.moveTo(x,top);ctx.lineTo(x,top+h);ctx.stroke();
 }
 for(const [index,item] of series.entries()){
  const color=index?'#62baff':getComputedStyle(el('boardHealth')).color;
  const points=samples.map((sample,n)=>{
   const value=item.values[n];
   if(!Number.isFinite(value))return null;
   return [left+(duration?(((sample.uptime_ms-origin)>>>0)/duration)*w:w/2),top+(max-value)/(max-min)*h];
  });
  ctx.strokeStyle=color;ctx.fillStyle=color;ctx.lineWidth=2;ctx.setLineDash(index?[5,4]:[]);ctx.beginPath();
  let down=false;
  for(const [i,point] of points.entries()){
   if(!point){down=false;continue;}
   if(down&&!chartGap(samples,i)&&item.kind!=='output')ctx.lineTo(...point);else ctx.moveTo(...point);
   down=true;
  }
  ctx.stroke();ctx.setLineDash([]);
  for(const point of points){if(!point)continue;ctx.beginPath();ctx.arc(...point,aggregate&&samples.length>120?1:2,0,Math.PI*2);ctx.fill();}
 }
 let filterSummary='';
 if(filtered){
  let continuous=false;
  ctx.strokeStyle='#ad7b26';ctx.lineWidth=2;ctx.setLineDash([2,3]);ctx.beginPath();
  for(const [index,value] of filtered.entries()){
   if(!Number.isFinite(value)){continuous=false;continue;}
   const x=left+(duration?(((samples[index].uptime_ms-origin)>>>0)/duration)*w:w/2);
   const y=top+(max-value)/(max-min)*h;
   if(continuous&&!chartGap(samples,index))ctx.lineTo(x,y);else ctx.moveTo(x,y);
   continuous=true;
  }
  ctx.stroke();ctx.setLineDash([]);
  const recent=filtered.at(-1);
  filterSummary=' · '+chartText('median')+filter+chartText('readings')+chartText('dotted')+': '+periodMeasure(recent,s.unit);
 }
 ctx.fillStyle=palette.color;
 ctx.fillText(sampleTime(samples[0],true),left,height-8,w/2-4);
 if(duration){ctx.textAlign='right';ctx.fillText(sampleTime(last,true),width-right,height-8,w/2-4);}
 ctx.textAlign='left';
 const summaries=all.map((item,index)=>{
 const valid=item.values.filter(Number.isFinite),label=periodLabel(item)+(overlay&&index<2?chartText(index?'dashed':'solid'):'');
 if(!valid.length)return label+' · '+chartText('none');
 return label+' · '+chartText(aggregate?'lastMean':'last')+': '+periodMeasure(valid.at(-1),item.unit)+' ('+sampleTime(samples[item.values.findLastIndex(Number.isFinite)])+') · Min '+periodMeasure(Math.min(...valid),item.unit)+' / Max '+periodMeasure(Math.max(...valid),item.unit)+(aggregate?chartText('means'):'');
 });el('trendSummary').textContent=summaries.join(' | ')+filterSummary+'. '+chartText('gaps');canvas.setAttribute('aria-label',el('trendSummary').textContent);}

let retentionScope='';
let meterContext='',meterSelection='';
function meterMilli(id){
 const text=el(id).value.trim().replace(',','.');
 if(!/^\d{1,7}(?:\.\d{1,3})?$/.test(text))return 0;
 const n=Math.round(Number(text)*1000);
 return isUint32(n)?n:0;
}
function changeMeterUnit(){
 el('meterRate').value=el('meterLimit').value='';
 gateUsageMeters();
}
function validMeterEstimate(row,load){
 if(!validMeterWindow(row)||!Number.isFinite(row.estimated)||row.estimated<0||!load||
    !['Wh','mL'].includes(row.unit)||row.unit==='mL'&&load.profile!=='pump'||
    ![row.rate_milli,row.threshold_milli].every(n=>isUint32(n)&&n>0))return false;
 const interval=row.unit==='mL'?1000:3600000;
 const amount=row.on_ms/interval*(row.rate_milli/1000);
 // Compare the integer inputs exactly, even when the scaled Wh limit exceeds 2^53.
 const reached=BigInt(row.on_ms)*BigInt(row.rate_milli)>=BigInt(row.threshold_milli)*BigInt(interval);
 return row.threshold_reached===reached&&Math.abs(row.estimated-amount)<=1e-8*amount;
}
function gateUsageMeters(){
 const t=periodText;
 const m=state?.usage_meters,selector=el('meterOutput'),label=el('meterStatus');
 const available=m?.settings_ok===true&&Array.isArray(m.items)&&m.items.length<=3&&
  m.items.every((item,i,items)=>['OUT5_1','OUT12_1','OUT12_2'].includes(item?.output)&&
   items.findIndex(other=>other?.output===item.output)===i);
 const equipment=(state?.equipment||[]).filter(d=>['OUT5_1','OUT12_1','OUT12_2'].includes(d.output));
 const ports=available?[...new Set([...equipment,...m.items].map(d=>d.output))]:[];
 el('usageMeters').hidden=!m||available&&!ports.length;
 const context=JSON.stringify([state?.cube_id,state?.boot_session_id,state?.equipment_revision,m?.revision,ports]);
 if(context!==meterContext){
  meterContext=context;
  const before=selector.value;
  selector.replaceChildren();
  for(const port of ports){
   const option=document.createElement('option');
   option.value=port;
   selector.append(option);
  }
  if(ports.includes(before))selector.value=before;
  meterSelection='';
 }
 for(const option of selector.options){
  const name=equipment.find(d=>d.output===option.value)?.name||t('meterUnassigned');
  const text=option.value+' · '+name;
  if(option.textContent!==text)option.textContent=text;
 }
 const port=selector.value,row=available&&m.items.find(item=>item.output===port);
 const load=equipment.find(d=>d.output===port);
 if(port!==meterSelection){
  meterSelection=port;
  el('meterRate').value=el('meterLimit').value='';
  el('meterUnit').value=load?.profile==='pump'?'mL':'Wh';
 }
 const flow=el('meterUnit').value==='mL';
 el('meterUnit').options[1].disabled=load?.profile!=='pump';
 el('meterRateLabel').textContent=t(flow?'meterRate':'meterPower');
 el('meterLimitLabel').textContent=t('meterAlert')+(flow?'mL':'Wh');
 const ok=available&&!!port&&connected&&!coreChanged&&!busy&&confirmedPause(state)&&!!state.boot_session_id&&
  isUint32(m.revision)&&m.revision!==0xffffffff&&isUint32(state.equipment_revision);
 const estimate=validMeterEstimate(row,load);
 const counting=estimate&&row.state==='counting',saved=estimate&&row.state==='saved';
 el('meterSetup').hidden=!!row||!load;
 el('meterStart').hidden=!!row||!load;
 el('meterStart').disabled=!ok||!!row||!load||flow&&load.profile!=='pump'||!meterMilli('meterRate')||!meterMilli('meterLimit');
 el('meterResume').hidden=!saved;el('meterResume').disabled=!ok||!saved;
 el('meterSave').hidden=!counting;
 el('meterSave').disabled=!ok||!counting||row.on_ms===row.saved_on_ms&&row.starts===row.saved_starts;
 el('meterClear').hidden=!row;el('meterClear').disabled=!ok||!row;
 if(!connected)label.textContent=t('offline');
 else if(!available)label.textContent=t('meterUnreadable');
 else if(!row)label.textContent=t('meterInput');
 else if(!saved&&!counting)label.textContent=t('meterLocked');
 else{
  const number=x=>x.toLocaleString(eventLanguages[periodLanguage].locale,{maximumFractionDigits:3});
  label.textContent=t(saved?'meterSaved':'meterActive')+' · '+number(row.on_ms/1000)+' s · '+
   number(row.starts)+t('meterAmount')+number(row.estimated)+' '+row.unit+t('meterAt')+number(row.rate_milli/1000)+
   (row.unit==='Wh'?' W':' mL/s')+' · '+t('meterAlert')+number(row.threshold_milli/1000)+' '+row.unit+
   (row.threshold_reached?t('meterReached'):'');
 }
}
function meterCommand(action){
 gateUsageMeters();
 const buttons={start:'meterStart',resume:'meterResume',save:'meterSave',clear:'meterClear'};
 if(el(buttons[action]).disabled)return;
 const output=el('meterOutput').value;
 const request={cmd:'usage_meter',action,output,boot_session_id:state.boot_session_id,confirm:true,
  expected_revision:state.usage_meters.revision,expected_equipment_revision:state.equipment_revision};
 if(action==='start')Object.assign(request,{unit:el('meterUnit').value,rate_milli:meterMilli('meterRate'),
  threshold_milli:meterMilli('meterLimit')});
 if(confirm(output+' · '+el(buttons[action]).textContent+periodText('meterConfirm')))return send(request);
}
function gateHistoryRetention(){
 const policy=state?.history_retention,panel=el('historyRetention'),picker=el('retentionLimit');
 const save=el('saveRetention'),status=el('retentionStatus');
 panel.hidden=!policy;
 save.disabled=true;
 picker.disabled=true;
 if(!policy)return;
 const scope=JSON.stringify([state.cube_id,state.boot_session_id,policy.limit,policy.daily,policy.weekly,policy.monthly]);
 if(scope!==retentionScope){
  retentionScope=scope;
  picker.value=policy.limit;
  for(const option of el('trendRange').options){
   if(Object.hasOwn(trendTiers,option.value))option.disabled=policy[option.value]!==true;
  }
  for(const button of el('trendPeriods').children){
   button.disabled=button.dataset.range!=='60'&&policy[button.dataset.range]!==true;
  }
  if(trendHistoryTier()&&policy[trendHistoryTier()]!==true){
   el('trendRange').value='60';
   changeTrendRange();
  }
 }
 const saved=[...picker.options].find(option=>option.value===policy.limit);
 const available=[...picker.options].filter(option=>policy[option.value]===true&&option.value!=='live').map(option=>option.textContent.split(' · ')[0]);
 status.textContent=!connected?periodText('offline'):!saved||!policy.settings_ok?
  periodText('retentionUnknown'):periodText('retentionStored')+saved.textContent+
  periodText('retentionAvailable')+(available.join(', ')||periodText('retentionNone'))+'.';
 picker.disabled=coreChanged||!connected||busy||!state.boot_session_id;
 save.disabled=picker.disabled||!confirmedPause(state)||!picker.value||picker.value===policy.limit;
}
async function saveHistoryRetention(){
 gateHistoryRetention();
 if(el('saveRetention').disabled)return;
 const limit=el('retentionLimit').value,expected_limit=state.history_retention.limit,boot_session_id=state.boot_session_id;
 if(!confirm(periodText('retentionConfirm')))return;
 await send({cmd:'set_history_retention',expected_limit,limit,boot_session_id,confirm:true});
}
function bucketHistoryPath(tier=trendHistoryTier()){
 return '/api/v1/history/'+(['weekly','monthly'].includes(tier)?tier:'daily');
}
function downloadHistoryCsv(buckets){
 const rows=[['uptime_ms','epoch_s','captures','valid','minimum','maximum','mean']];
 for(const bucket of buckets){
  rows.push(rows[0].map(key=>key==='epoch_s'&&bucket.time_consistent!==true?'':Number.isFinite(bucket[key])?bucket[key]:''));
 }
 downloadCsv(rows,'grova-verlauf-'+trendHistoryTier()+'.csv');
}
function downloadCsv(rows,filename){
 const field=value=>typeof value==='string'&&/[,"\r\n]/.test(value)?'"'+value.replaceAll('"','""')+'"':value;
 const csv=rows.map(row=>row.map(field).join(',')).join('\r\n')+'\r\n';
 const url=URL.createObjectURL(new Blob([csv],{type:'text/csv;charset=utf-8'}));
 const link=document.createElement('a');
 link.href=url;
 link.download=filename;
 document.body.append(link);
 link.click();
 link.remove();
 setTimeout(()=>URL.revokeObjectURL(url),1000);
}
const chartCaptions={
 noOutput:['Kein Ausgang','No output'],
 noMatch:['Keine zeitlich passenden Werte','No time-aligned readings'],
 recorded:['Zuletzt','Last'],avg:['Letztes Mittel','Last mean'],time:['Zeit','Time'],reading:['Messwert','Reading'],
 fromBoot:['seit Neustart','since restart'],validCount:[' gültig',' valid'],
 resolutionLive:['30-s-Werte','30-sec readings'],resolutionDay:['5-Min.-Werte','5-min averages'],
 resolutionWeek:['30-Min.-Werte','30-min averages'],resolutionMonth:['Stundenwerte','Hourly averages'],
 shortWindow:['Ausschnitt','Zoom'],gapNotice:['Lücken','Gaps'],

 toolOffline:['Board nicht erreichbar.','Controller unavailable.'],
 recipeLength:['Die Rechenvorschrift darf höchstens 8192 Byte belegen.','The expression may use up to 8192 bytes.'],
 recipeLoading:['Verlauf wird ausgewertet …','Evaluating history …'],
 divisionZero:['Division durch null','Division by zero'],numberRange:['Zahlenbereich überschritten','Numeric range exceeded'],
 invalidRecipe:['Rechenvorschrift, Einheit oder Messreihe ungültig','Invalid expression, unit or series'],
 recipeFailed:['Auswertung fehlgeschlagen','Evaluation failed'],atTick:[' bei {tick} ms Laufzeit',' at {tick} ms uptime'],
 recipeLast:['Letzter Messpunkt: ','Last reading: '],recipeValid:['Gültige Messpunkte: ','Valid readings: '],
 recipeUnknown:['unbekannt','unknown'],
 pidSelect:['Wähle eine Messreihe aus dem Live-Verlauf bei bestehender Verbindung.','Connect and choose a live history series.'],
 pidInvalid:['Prüfe Grenzen, Startwert und Änderungsrate. Kp oder Ki muss positiv sein.',
  'Check the limits, initial value and rate of change. Kp or Ki must be positive.'],
 pidBusy:['Simulation läuft …','Running simulation …'],pidAgo:[' s vor Ende',' s before end'],
 pidGap:['Messlücke','Reading gap'],pidEmpty:['Keine gültigen Messwerte','No valid readings'],
 pidValues:[' Stellwerte',' output values'],pidGaps:[' Lücken',' gaps'],pidStarts:[' Starts',' starts'],pidLimits:[' begrenzt',' limited'],
 pidFailed:['Keine passende Simulation verfügbar.','No matching simulation available.'],
 scoreChoose:['Messgröße auswählen','Select a measurement'],scoreTitle:['Messgröße','Measurement'],
 scoreSeries:['Messreihe','Series'],scoreLower:['Zielbereich von','Target range from'],scoreUpper:['Zielbereich bis','Target range to'],
 scoreWeight:['Gewicht','Weight'],scoreRemove:['Messgröße entfernen','Remove measurement'],
 scoreDistinct:['Wähle für jede Messgröße eine eigene Messreihe.','Choose a different series for each measurement.'],
 scoreInvalid:['Prüfe die Grenzen und wähle ein ganzzahliges Gewicht von 1 bis 100.','Check the limits and choose a whole number from 1 to 100 for the weight.'],
 scoreBusy:['Klimabewertung wird berechnet …','Calculating climate score …'],
 scoreLabel:['Klimabewertung ','Climate score '],
 scoreIncomplete:['Klimabewertung nicht verfügbar. Benötigte Abdeckung je Messgröße: ','Climate score unavailable. Required coverage per measurement: '],
 scoreAbsent:['Messreihe fehlt','Series missing'],scoreStale:['Verlauf veraltet','History stale'],
 scoreInsufficient:['zu wenige gültige Messwerte','too few valid readings'],scoreCoverage:['Abdeckung ','Coverage '],
 scoreRange:[' im Zielbereich',' in range'],scorePoints:[' Punkte',' points'],
 scoreFailed:['Klimabewertung konnte nicht geladen werden.','Could not load the climate score.'],
 customRange:['Eigener Analysebereich.','Custom range.'],
 conflictRange:['Die Automatikregeln verwenden unterschiedliche Warngrenzen. Gib einen eigenen Bereich ein.','Automation rules use different warning limits. Enter a custom range.'],
 ruleRange:['Warngrenzen aus der Automatik: ','Automation warning limits '],
 badLimits:['Gib beide Grenzen ein. Die Obergrenze muss mindestens so hoch sein wie die Untergrenze.','Enter both limits. The upper limit must be at least as high as the lower one.'],
 badReference:['Beide Referenzwerte müssen größer als null sein.','Both reference values must be positive.'],
 referenceSaved:['Referenz für diese Lichtquelle gespeichert.','Reference saved for this light source.'],
 referenceRemoved:['Referenz entfernt.','Reference removed.'],
 referenceTemporary:['Änderung gilt für diese Sitzung.','Change applies to this session only.'],
 badSpike:['Gib eine Mindestabweichung größer als null ein.','Enter a positive minimum deviation.'],
 spikeReview:['Einzelwert mit einer Referenzmessung prüfen. Beobachtete Abweichung ','Check this outlier against a reference reading. Observed deviation '],
 spikeThreshold:[' bei einer Prüfschwelle von ',' at a threshold of '],
 analysisLoading:['Auswertung wird geladen …','Loading analysis …'],
 targetLoading:['Zielbereich wird ausgewertet …','Checking target range …'],
 analysisFailed:['Auswertung nicht verfügbar.','Analysis unavailable.'],
 spikeFailed:['Einzelwertprüfung nicht verfügbar.','Outlier check unavailable.'],
 inRange:['Im Zielbereich ','In range '],
 outRange:['außerhalb ','outside '],
 timeUnknown:['unbekannt ','unknown '],
 needSpikes:['Zu wenig aktuelle Messpunkte für die Einzelwertprüfung.','Too few recent readings to check for outliers.'],
 outliers:[' auffällige Einzelwerte',' outliers'],
 checked:[' geprüft',' checked'],
 lastSeen:['zuletzt ','last seen '],
 ago:['vor {time}','{time} ago'],
 expectedValue:[' bei erwartetem Wert ',' against an expected '],
 validReadings:[' gültigen Messpunkten',' valid readings'],
 ofTotal:[' von ',' of '],
 rawValue:['letzter Rohwert ','last raw value '],
 medianLast:['Median der letzten ','median of the last '],
 readingsMissing:[' Punkte nicht verfügbar',' readings unavailable'],
 pointCount:[' Punkte ',' readings '],
 lightLast:['letzter Lichtmesspunkt ','last light reading '],
 lightPpfd:['geschätzte PPFD ','estimated PPFD '],
 atLeast:['Ab ','At or above '],
 underLux:['darunter ','below '],
 lastLight:['Zuletzt erkannter Lichtwechsel ','Last sustained light change '],
 lightUp:['nach oben','upward'],
 lightDown:['nach unten','downward'],
 noLightChange:['Kein anhaltender Lichtwechsel erkannt','No sustained light change detected'],
 needLight:['Zu wenig Lichtmessungen für Luxstunden','Too few light readings for lux hours'],
 photonAmount:['geschätzte Photonenmenge ','estimated photon exposure '],
 observedTime:['beobachtet ','observed '],
 forecast:['Schätzung ','Estimate '],
 ahead:[' nach letztem Messpunkt: ',' after the last reading · '],
 noForecast:['Schätzung nicht verfügbar','Estimate unavailable'],
 linearTrend:['Linearer Trend ','Linear trend '],
 noTrend:['Trend nicht verfügbar','Trend unavailable'],
 oldReadings:['Die letzten Messpunkte sind zu alt.','The latest readings are too old.'],
 needReadings:['Für diesen Zeitraum fehlen noch Messpunkte.','Too few readings for this period.'],
 analysisMean:['Mittel ','Mean '],
 deviation:['Standardabweichung ','Standard deviation '],
 noChangeValue:['Änderung nicht bestimmbar','Change unavailable'],
 changeValue:['Änderung ','Change '],
 overSpan:['/min über ','/min over '],
 analysisTo:[' bis ',' to '],
 missingRows:['Für diesen Vergleich fehlen vollständige Messreihen.','This comparison needs complete series.'],
 noChange:['Keine passende Ausgangsänderung aufgezeichnet.','No matching output change recorded.'],
 short:['Vorher- oder Nachherzeitraum ist unvollständig.','Incomplete time range before or after the change.'],
 gap:['Aufzeichnungslücke im Vergleichszeitraum.','Gap in the comparison period.'],
 extra:['Weitere Änderung am gewählten Ausgang.','Another change on the selected output.'],
 overlap:['Weitere Ausgänge im Zeitraum verändert','Other outputs changed during the comparison'],
 tooFewRows:['Zu wenige gültige Sensorwerte in einem Vergleichszeitraum.','Too few valid readings in a comparison period.'],
 before:['Median vorher','Median before'],after:['nachher','after'],difference:['beobachtete Differenz','observed difference'],
 causality:['Ein ursächlicher Zusammenhang ist daraus nicht ableitbar.','This comparison cannot establish the cause.'],
 connecting:['Warte auf Verbindung …','Waiting for connection …'],
 offline:['Board nicht erreichbar. Verlauf zeigt den zuletzt geladenen Stand.','Board offline. Showing the last loaded history.'],
 restarted:['Verlauf wird nach dem Neustart neu geladen.','Reloading history after restart.'],
 unavailable:['Verlauf momentan nicht verfügbar.','History is temporarily unavailable.'],
 stale:['Verlauf konnte nicht aktualisiert werden. Angezeigt wird der zuletzt geladene Stand.','History refresh failed. Showing the last loaded data.'],
 missingTier:['Zeitraum nicht verfügbar.','Time range unavailable.'],
 missingSeries:['Messreihe für diesen Zeitraum nicht verfügbar.','Series unavailable for this time range.'],
 loadingTier:['Zeitraum wird geladen …','Loading time range …'],
 emptyTier:['Für diesen Zeitraum liegen noch keine Daten vor.','No data for this time range yet.'],
 ageError:['Sensorreihe mit Messalter nicht verfügbar.','Sensor series with reading ages unavailable.'],
 identityError:['Verlauf mit Controllerkennung nicht verfügbar.','History with controller identity unavailable.'],
 sizeError:['Live-Verlauf ist für den JSON-Download zu groß.','Live history exceeds the JSON download limit.'],
 available:[' Messpunkte · alle ',' readings · every '],loaded:[' s · zuletzt geladen ',' s · last loaded '],
 omitted:[' Messreihen wegen Speichergrenze nicht aufgezeichnet',' series omitted due to the memory limit'],
 intervals:[' Zeitabschnitte · ',' intervals · '],averages:['Mittelwerte je ','Averages every '],
 daily:['5 Minuten','5 minutes'],weekly:['30 Minuten','30 minutes'],monthly:['1 Stunde','1 hour'],
 resolution:['Messpunkte alle 30 Sekunden','Readings every 30 seconds'],since:['seit dem letzten Neustart','since last restart'],
 csv:['Live-Verlauf als CSV','Live history CSV'],meansCsv:['Mittelwerte als CSV','Averages CSV'],
 points:['Einzelne Messpunkte','Individual readings'],buckets:['Einzelne Zeitabschnitte','Individual intervals'],
 noCompare:['Kein Vergleich','No comparison'],noPoint:['Keine Messpunkte verfügbar.','No readings available.'],
 point:['Messpunkt ','Reading '],bucket:['Zeitabschnitt ','Interval '],
 target:['Zielbereich der Hauptreihe','Primary series target range'],limits:['Warngrenzen der Hauptreihe','Primary series warning limits'],
 below:['unterhalb der dargestellten Skala','below the displayed scale'],above:['oberhalb der dargestellten Skala','above the displayed scale'],
 empty:['Noch keine gültigen Messpunkte für diese Auswahl.','No valid readings for this selection yet.'],
 emptyMeans:['Noch keine gültigen Mittelwerte für diese Auswahl.','No valid averages for this selection yet.'],
 canvas:['Noch keine gültigen Messpunkte','No valid readings yet'],none:['keine gültigen Messpunkte','no valid readings'],
 median:['Median aus ','Median of '],readings:[' Messpunkten',' readings'],dotted:[' (gepunktet)',' (dotted)'],
 solid:[' (durchgezogen)',' (solid)'],dashed:[' (gestrichelt)',' (dashed)'],
 lastMean:['letzter Mittelwert','last average'],last:['letzter Messpunkt','last reading'],
 means:[' der Mittelwerte',' of averages'],gaps:['Fehlende Messwerte bleiben Lücken.','Missing readings appear as gaps.']
};
let chartStatus='connecting',historyReceivedAt=null;
function chartText(key){
 return Object.hasOwn(chartCaptions,key)?chartCaptions[key][periodLanguage==='en'?1:0]:periodText(key);
}
function chartStatusText(key=chartStatus){
 chartStatus=key;
 const t=chartText,target=el('trendStatus'),tier=trendHistoryTier(),h=historyData;
 if(key==='live'&&h&&historyReceivedAt){
  target.textContent=h.samples.length+' / '+h.capacity+t('available')+h.interval_s+t('loaded')+
   historyReceivedAt.toLocaleTimeString(eventLanguages[periodLanguage].locale)+(h.omitted?' · '+h.omitted+t('omitted'):'');
 }else if(key==='aggregate'&&tier&&trendAggregate){
  const count=trendAggregate.samples.length;
  target.textContent=count?count+t('intervals')+t('averages')+t(tier):t('emptyTier');
 }else target.textContent=t(key==='offline'&&!(tier?trendAggregate:historyData)?.samples.length?'toolOffline':key);
 target.hidden=['live','aggregate'].includes(key);
 el('trendInfo').textContent=target.hidden?target.textContent:'';
}
function chartRangeText(){
 const tier=trendHistoryTier(),t=chartText;
 for(const button of el('trendPeriods').children){
  button.setAttribute('aria-pressed',String(button.dataset.range===(tier||'60')));
 }
 el('dailyHistory').hidden=!tier;
 el('trendZoom').hidden=!!tier;
 for(const id of ['trendLiveJson','trendSensorJson'])el(id).hidden=!!tier;
 el('trendIncludeIdentity').closest('label').hidden=!!tier;
 el('trendResolution').textContent=t('since');
 el('trendCsv').textContent=t(tier?'meansCsv':'csv');
 el('trendPointDetails').querySelector('summary').textContent=t(tier?'buckets':'points');
}
function translateChart(){
 const panel=el('trendHistory');
 for(const node of panel.querySelectorAll('[data-analysis-note]')){
  if(node.dataset.analysisNote)analysisNote(node,node.dataset.analysisNote);
 }
 renderHistoryAnalysis();
 for(const label of panel.querySelectorAll('[data-chart-en]')){
  label.dataset.chartDe??=label.textContent;
  label.textContent=periodLanguage==='en'?label.dataset.chartEn:label.dataset.chartDe;
 }
 for(const element of panel.querySelectorAll('[data-chart-en],#trendSeries,#trendCompare,#trendResolution,#trendCanvas,#trendSummary,#trendStatus,#trendBand,#trendPointDetails,#trendCsv'))element.lang=periodLanguage;
 panel.lang=periodLanguage;
 el('actuationComparison').lang=periodLanguage;
 chartRangeText();
 chartStatusText();
 const catalog=trendHistoryTier()?trendAggregateCatalog:historyData?.series;
 for(const id of ['trendSeries','trendCompare','trendOutput']){
  for(const option of el(id).options){
   const series=catalog?.find(s=>seriesKey(s)===option.value);
   if(series)option.textContent=periodLabel(series);
   else if(!option.value)option.textContent=chartText(id==='trendOutput'?'noOutput':'noCompare');
  }
 }
 for(const id of ['historyRecipe','pidPreview','climateScore'])el(id).lang=periodLanguage;
 for(const node of panel.querySelectorAll('[data-chart-key]'))node.textContent=chartText(node.dataset.chartKey);
 syncClimateScore();
 syncPidPreview();
 renderRecipe();
 renderPidReport();
 renderClimateScore();
 if(state)drawHistory();
}
const periodCaptions={
 meterUnassigned:['Nicht zugeordnet','Unassigned'],
 meterRate:['Förderrate in ml/s','Flow rate in mL/s'],
 meterPower:['Leistung in W','Power in W'],
 meterAlert:['Hinweis ab ','Alert at '],
 meterUnreadable:['Zählerspeicher nicht lesbar.','Cannot read meter storage.'],
 meterInput:['Positive Werte mit bis zu drei Nachkommastellen eingeben.','Enter positive values with up to three decimal places.'],
 meterLocked:['Belegung oder Zählerstand passt nicht mehr. Schätzung gesperrt.','Assignment or reading inconsistent. Estimate unavailable.'],
 meterSaved:['Gespeichert · Zählung aus','Saved · Counting stopped'],
 meterActive:['Zählung aktiv','Counting'],
 meterAmount:[' Starts · geschätzt ',' starts · estimated '],
 meterAt:[' bei ',' at '],
 meterReached:[' · Schwelle erreicht',' · Threshold reached'],
 meterConfirm:['? Die Ausgänge bleiben in Pause.','? Outputs will stay in Pause.'],
 retentionUnknown:['Einstellung unbestätigt. Obergrenze in Pause neu wählen.','Setting unconfirmed. Select a new limit in Pause.'],
 retentionStored:['Gespeichert: ','Saved: '],
 retentionAvailable:['. Zusätzliche Verläufe im RAM: ','. Additional history in RAM: '],
 retentionNone:['keine','none'],
 retentionConfirm:['Obergrenze speichern? Abgewählte Verläufe werden sofort gelöscht. Bei unbestätigtem Speichern können alle längeren Verläufe entfallen.',
  'Save limit? Deselected history will be deleted immediately. If saving is unconfirmed, all longer histories may be lost.'],
 loading:['Verlauf wird geladen …','Loading history …'],
 unavailable:['Verlauf nicht verfügbar.','History unavailable.'],
 empty:['Noch keine Messwerte im Verlauf.','No readings yet.'],
 offline:['Board nicht erreichbar.','Board offline.'],
 loadingSeries:['Messreihe wird geladen …','Loading series …'],
 failed:['Messreihe nicht verfügbar.','Series unavailable.'],
 missing:['Kein gültiger Messwert','No valid reading'],
 mean:['Mittel','Mean'],week:['7 Tage','7 days'],hours:['Stunden','hours'],
 collecting:['Daten werden gesammelt','Collecting data'],
 complete:['abgeschlossene Abschnitte','complete intervals'],
 valid:['gültige Messungen','valid readings'],none:['Keine gültigen Messwerte','No valid readings'],
 insufficient:['Zu wenige Messwerte für die Auswertung','Too few readings for analysis'],
 required:['benötigt','required'],until:[' bis ',' to '],points:['gültigen Messpunkten','valid samples'],
 tooFew:['Zu wenig Daten für ','Not enough data for '],
 dayStats:['Tageswerte','daily statistics'],weekStats:['Wochenwerte','weekly statistics'],
 monthStats:['Monatswerte','monthly statistics'],exposure:['Belichtung aus Messpunkten','Sampled light exposure'],
 lightMissing:['Zu wenig Daten für die Belichtung','Not enough data for light exposure'],
 integral:['geschätztes Tageslichtintegral','estimated daily light integral'],
 photons:['geschätzte Photonenmenge der Messpunkte','estimated photon exposure for sampled periods'],
 latest:['Jüngster Abschnitt','Latest interval'],running:['Läuft','In progress'],
 clock:['Steuerungsuhr nicht bestätigt','Controller clock unconfirmed'],
 days:['Noch zu wenige Vergleichstage','Too few days for comparison'],
 reference:['Referenz für die laufende halbe Stunde','Reference for the current half hour'],
 prior:['Vortagen','previous days'],yesterday:['Gestern','Yesterday'],previous:['Vorgestern','Day before yesterday'],
 delta:['Mittelwertänderung gestern','Change in mean yesterday'],
 comparison:['Vergleich nicht verfügbar','Comparison unavailable'],
 lastWeek:['Letzte Kalenderwoche','Last calendar week'],lastMonth:['Letzter Kalendermonat','Last calendar month'],
 noClock:['Steuerungsuhr nicht verfügbar','Controller clock unavailable'],
 retained:['vollständigen Stundenintervallen im Verlauf','complete hourly intervals retained'],
 usable:['auswertbar','usable'],total:['Abschnitte · gültige Werte / Aufnahmen','intervals · valid readings / captures'],
 limit:['Speichergrenze erreicht','Storage limit reached']
};
let periodLanguage='de',periodStatus='',periodResult=null;
function periodText(key){
 const pair=periodCaptions[key];
 return pair?.[periodLanguage==='en'?1:0]||pair?.[0]||eventLanguages[periodLanguage].unknown;
}
function periodMeasure(value,unit){
 const locale=eventLanguages[periodLanguage];
 if(!Number.isFinite(value))return periodText('missing');
 return value.toLocaleString(locale.locale,{maximumFractionDigits:2})+
  (unit?' '+(unit==='pp'?locale.percentagePoints:unitLabel(unit)):'');
}
function periodLabel(series){
 if(periodLanguage==='de')return seriesLabel(series);
 const {source,signal}=series;
 if(series.kind==='sensor')return (Object.hasOwn(eventEnglish.signals,signal)?eventEnglish.signals[signal]:signal)+' · '+displaySignalSource(source);
 const port=state?.output_capabilities?.find(c=>c.id===source);
 const label=port?portLabel(port,'Output'):/^FAN[12]$/.test(source)?'PWM fan '+source.at(-1):source;
 return label+' · Commanded output';
}
function setPeriodLanguage(value,save=false){
 periodLanguage=value==='en'?'en':'de';
 if(save)syncUiLanguage();
 el('periodLanguage').value=periodLanguage;
 for(const id of ['dailyHistory','historyRetention','usageMeters','historyLanguages']){
  const panel=el(id);
  panel.lang=periodLanguage;
  for(const label of panel.querySelectorAll('[data-period-en]')){
   label.dataset.periodDe??=label.textContent;
   label.textContent=periodLanguage==='en'?label.dataset.periodEn:label.dataset.periodDe;
  }
 }
 if(state){gateHistoryRetention();gateUsageMeters();}
 if(save){try{localStorage.setItem('grova.periodLanguage',periodLanguage);}catch{}}
 translateChart();
 if(periodResult&&el('trendDetails').open)renderPeriodHistory(periodResult.series,periodResult.data);
 else setPeriodStatus(periodStatus);
}
function setPeriodStatus(key){
 periodStatus=key;
 el('dailyHistoryStatus').textContent=key?periodText(key):'';
}
function clearPeriodHistory(message){
 periodResult=null;
 el('dailyHistoryTable').hidden=true;
 el('dailyBuckets').replaceChildren();
 el('historyCsv').hidden=true;
 el('historyCsv').onclick=null;
 for(const id of ['dailyHistoryCaption','bucketSummary','calendarYesterday','calendarComparison','calendarWeek','calendarMonth']){
  el(id).textContent='';
 }
 setPeriodStatus(message);
}
function periodStats(stats,unit){
 return periodText('mean')+' '+periodMeasure(stats.mean,unit)+' · Min '+periodMeasure(stats.minimum,unit)
  +' · Max '+periodMeasure(stats.maximum,unit);
}
function bucketSummaryText(summary,unit){
 if(!summary)return '';
 const t=periodText,period=summary.window_hours===168?t('week'):summary.window_hours+' '+t('hours');
 if(!summary.complete_window){
  return period+' · '+t('collecting')+' · '+summary.buckets_available+' / '+summary.buckets_expected+' '+t('complete');
 }
 const coverage=summary.valid+' / '+summary.captures+' '+t('valid');
 if(!summary.valid)return period+' · '+t('none')+' · '+coverage;
 if(summary.valid<summary.samples_required){
  return period+' · '+t('insufficient')+' · '+summary.valid+' / '+summary.samples_required+' '+t('required');
 }
 return period+' · '+periodStats(summary,unit)+' · '+coverage;
}
function calendarPeriodText(label,period,unit,rangeValues='',lightSource=''){
 const t=periodText,language=eventLanguages[periodLanguage];
 const date=epoch=>new Date(epoch*1000).toLocaleDateString(language.locale,{timeZone:state?.schedule_timezone||'Europe/Berlin'});
 const dates=date(period.start_epoch_s)+(rangeValues?t('until')+date(period.end_epoch_s-1):'');
 let text=label+' ('+dates+') · '+period.samples_valid+language.of+period.samples_expected+' '+t('points');
 text+=' · '+(Number.isFinite(period.mean)?periodStats(period,unit):t('tooFew')+(rangeValues||t('dayStats')));
 if(unit==='lx'&&Object.hasOwn(period,'light_sampled_lux_hours')){
  text+=' · '+(Number.isFinite(period.light_sampled_lux_hours)
   ?t('exposure')+' '+periodMeasure(period.light_sampled_lux_hours,'lx·h'):t('lightMissing'));
  const photons=photonIntegral(lightSource,period.light_sampled_lux_hours);
  if(photons!==null){
   const full=period.samples_expected>0&&period.samples_valid===period.samples_expected;
   text+=' · '+t(full?'integral':'photons')+' '+photons.toLocaleString(language.locale,{maximumSignificantDigits:4})+' mol/m²';
  }
 }
 return text;
}
function renderPeriodHistory(series,data){
  const t=periodText,language=eventLanguages[periodLanguage];
  const table=el('dailyHistoryTable'),status=el('dailyHistoryStatus');
  const body=el('dailyBuckets'),rows=document.createDocumentFragment();
  const latest=data.buckets.at(-1);
  for(const [i,bucket] of [...data.buckets].reverse().entries()){
   const row=document.createElement('tr');
   const age=((latest.uptime_ms-bucket.uptime_ms)>>>0)/60000;
   const time=bucket.epoch_s&&bucket.time_consistent===true?new Date(bucket.epoch_s*1000).toLocaleString(language.locale,
      {day:'2-digit',month:'2-digit',hour:'2-digit',minute:'2-digit',timeZone:state?.schedule_timezone||'Europe/Berlin'})
      :i?'−'+periodMeasure(age,'min'):t('latest');
   for(const value of [time+(i===0?' · '+t('running'):''),periodMeasure(bucket.mean,series.unit),
     periodMeasure(bucket.minimum,series.unit),periodMeasure(bucket.maximum,series.unit),bucket.valid+' / '+bucket.captures]){
    const cell=document.createElement('td');cell.textContent=value;row.append(cell);
   }
   rows.append(row);
  }
  body.replaceChildren(rows);
  let summaryText=bucketSummaryText(data.summary,series.unit);
  const reference=data.temperature_reference;
  if(reference&&trendHistoryTier()==='weekly'){
   const value=Number.isFinite(reference.reference_c)?periodMeasure(reference.reference_c,'C'):
    t(reference.reason==='clock_unavailable'?'clock':'days');
   summaryText+=' · '+t('reference')+': '+value+' ('+reference.qualified_days+language.of+reference.days_expected+' '+t('prior')+')';
  }
  el('bucketSummary').textContent=summaryText;
  if(trendHistoryTier()==='weekly'&&data.calendar_yesterday!==undefined){
   const day=data.calendar_yesterday;
   el('calendarYesterday').textContent=day?calendarPeriodText(t('yesterday'),day,series.unit,'',series.source)
    :t('yesterday')+' · '+t('noClock');
   if(day?.previous_day){
    const delta=day.mean_delta;
    el('calendarComparison').textContent=calendarPeriodText(t('previous'),day.previous_day,series.unit,'',series.source)
     +' · '+(Number.isFinite(delta)?t('delta')+': '+(delta>0?'+':'')+periodMeasure(delta,series.unit==='%'?'pp':series.unit)
      :t('comparison'));
   }
  }
  if(trendHistoryTier()==='monthly'&&data.calendar_last_week!==undefined){
   const week=data.calendar_last_week;
   el('calendarWeek').textContent=week?calendarPeriodText(t('lastWeek'),week,series.unit,t('weekStats'))
    :t('lastWeek')+' · '+t('noClock');
  }
  if(trendHistoryTier()==='monthly'&&data.calendar_last_month!==undefined){
   const month=data.calendar_last_month;
   el('calendarMonth').textContent=month
    ?calendarPeriodText(t('lastMonth'),month,series.unit,t('monthStats'))
     +' · '+month.buckets_retained+language.of+month.buckets_expected+' '+t('retained')
     +' · '+month.buckets_used+' '+t('usable')
    :t('lastMonth')+' · '+t('noClock');
  }
  el('dailyHistoryCaption').textContent=periodLabel(series);
  table.hidden=!data.buckets.length;
  const csv=el('historyCsv');
  csv.hidden=!data.buckets.length;
  csv.onclick=csv.hidden?null:()=>downloadHistoryCsv(data.buckets);
  status.textContent=data.buckets.length+' '+t('total')+(data.omitted_samples?' · '+t('limit'):'');
}
window.addEventListener('resize',()=>{if(currentView==='history')drawHistory();});
setInterval(()=>{if(!document.hidden)refreshHistory();},30000);
const settingsCheckLabels={application:'Anwendung',equipment:'Geräte',pause:'Pausenmodus',
 clock:'Uhrzeit',fan:'Lüfter',wifi:'WLAN'};
const optionalSettingsCheckLabels={climate_inputs:'Klimaquellen',targets:'Angezeigte Sollwerte'};
const resetLabels={POWER_ON:'Einschalten',EXTERNAL:'Externer Reset',SOFTWARE:'Software-Neustart',
  PANIC:'Firmware-Absturz',INTERRUPT_WATCHDOG:'Interrupt-Watchdog',TASK_WATCHDOG:'Task-Watchdog',
  WATCHDOG:'Watchdog',DEEP_SLEEP:'Aufwachen aus Tiefschlaf',BROWNOUT:'Versorgungsspannung zu niedrig',
  SDIO:'SDIO-Reset'};
const eventLabels={SOURCE_CHANGED:'Quellenauswahl aktualisiert',NORMAL_CONFLICT:'Mehrere Regeln fordern gleichzeitig Leistung',NORMAL_CONFLICT_ENDED:'Regelkonflikt nicht mehr aktiv',OVERRIDE_ACTIVE:'Lokaler Handbetrieb übernommen',OVERRIDE_ENDED:'Lokaler Handbetrieb beendet',BOOT:'Core gestartet – RAM-Protokoll neu begonnen',CONFIGURATION_SAVED:'Geräte und Regeln gespeichert',PAUSED:'Betrieb pausiert',RELEASED:'Betrieb freigegeben',INPUT_LOST:'Messwert nicht verfügbar',INPUT_RECOVERED:'Messwert wieder verfügbar',BELOW_MINIMUM:'Minimum unterschritten',ABOVE_MAXIMUM:'Maximum überschritten',LIMIT_CLEARED:'Vorherige Grenzwertwarnung beendet',FALLBACK_REQUIRED:'Ersatzverhalten erforderlich; Betrieb gesperrt',FALLBACK_ACTIVE:'Ersatzverhalten aktiv',FALLBACK_ENDED:'Ersatzverhalten nicht mehr erforderlich'};
const eventEnglish={
 types:{NORMAL_CONFLICT:'Multiple rules demand output',NORMAL_CONFLICT_ENDED:'Rule conflict no longer active',OVERRIDE_ACTIVE:'Local manual override applied',OVERRIDE_ENDED:'Local manual override ended',BOOT:'Core started – new RAM log',
  CONFIGURATION_SAVED:'Devices and rules saved',PAUSED:'Operation paused',RELEASED:'Operation released',INPUT_LOST:'Reading unavailable',
  SOURCE_CHANGED:'Source selection changed',INPUT_RECOVERED:'Reading available again',BELOW_MINIMUM:'Below minimum',ABOVE_MAXIMUM:'Above maximum',
  LIMIT_CLEARED:'Limit warning cleared',FALLBACK_REQUIRED:'Fallback required, operation blocked',
  FALLBACK_ACTIVE:'Fallback active',FALLBACK_ENDED:'Fallback no longer required'},
 resets:{POWER_ON:'Power on',EXTERNAL:'External reset',SOFTWARE:'Software restart',PANIC:'Firmware crash',
  INTERRUPT_WATCHDOG:'Interrupt watchdog',TASK_WATCHDOG:'Task watchdog',WATCHDOG:'Watchdog',DEEP_SLEEP:'Wake from deep sleep',
  BROWNOUT:'Supply voltage too low',SDIO:'SDIO reset'},
 quality:{OK:'Valid reading',unknown_sample_time:'Unknown sample time',VALID:'Valid reading',MISSING:'Sensor unavailable',INVALID:'Invalid reading',STALE:'Reading too old'},
 signals:{'climate.temperature_c':'Temperature','climate.humidity_pct':'Relative humidity','climate.pressure_hpa':'Air pressure',
  'climate.co2_ppm':'CO₂','light.lux':'Illuminance','light.uv_index':'UV index',[airVpdQuantity]:'Air VPD',
  'climate.dew_point_c':'Dew point','climate.wet_bulb_estimated_c':'Estimated wet-bulb temperature',
  'climate.temperature_difference_k':'Temperature difference','climate.humidity_difference_pp':'Relative humidity difference',
  'climate.co2_difference_ppm':'CO₂ difference','climate.drying_potential_g_kg':'Drying potential',
  'climate.drying_potential_estimated_g_kg':'Estimated drying potential','climate.dew_point_margin_k':'Dew-point margin',
  'climate.leaf_vpd_kpa':'Leaf VPD (measured leaf temperature)','climate.leaf_vpd_estimated_kpa':'Estimated leaf VPD',
  'climate.saturation_vapor_pressure_kpa':'Saturation vapour pressure','climate.vapor_pressure_kpa':'Vapour pressure',
  'climate.absolute_humidity_g_m3':'Absolute humidity'}
};
const eventLanguages={
 de:{locale:'de-DE',source:'Hauptquelle',selection:{primary:'Hauptquelle ausgewählt',fallback:'Ersatzquelle ausgewählt',below_quorum:'Zu wenige gültige Quellen',sample_skew:'Messzeiten liegen zu weit auseinander',disagreement:'Abweichung zu groß'},types:eventLabels,resets:resetLabels,signals:signalNames,quality:diagnosticLabels,
  priority:'Priorität',limit:'Grenze',on:'Ein',off:'Aus',unknown:'Unbekannt',percentagePoints:'Prozentpunkte',
  of:' von ',warnings:' Warnungen',entries:' Einträge',older:' ältere Einträge ersetzt',since:'nur seit diesem Neustart',
  emptyCategory:'Keine Ereignisse im ausgewählten Bereich.',emptyWarnings:'Keine Warnungen im Protokoll.',empty:'Noch keine Ereignisse.',
  unknownTime:'Uhrzeit unbekannt',sinceStart:'seit Start',warning:'Warnung',offline:'Board nicht erreichbar. Letzter empfangener Protokollstand.'},
 en:{locale:'en-GB',source:'Primary source',selection:{primary:'Primary source selected',fallback:'Reserve source selected',below_quorum:'Too few valid sources',sample_skew:'Sample times too far apart',disagreement:'Readings disagree'},...eventEnglish,priority:'Priority',limit:'Limit',on:'On',off:'Off',unknown:'Unknown',percentagePoints:'percentage points',
  of:' of ',warnings:' warnings',entries:' entries',older:' older entries replaced',since:'since this restart',
  emptyCategory:'No events in the selected category.',emptyWarnings:'No warnings in the log.',empty:'No events yet.',
  unknownTime:'Time unknown',sinceStart:'since start',warning:'Warning',offline:'Board offline. Showing the last received event log.'}
};
let eventLanguage='de';
const eventChartCaptions={
 title:['Ereignisse im Diagramm','Chart events'],
 markers:['Gepunktete Linien markieren protokollierte Ereignisse.','Dotted lines mark recorded events.'],
 empty:['Keine protokollierten Ereignisse im angezeigten Zeitraum.','No events recorded in this time range.'],
 replaced:['Ältere Einträge wurden möglicherweise bereits überschrieben.','Older events may have been overwritten.'],
 elapsed:['ab Diagrammbeginn','from chart start'],
 invalid:['Keine Messreihe mit gültigen Werten im Diagramm.','No series with valid readings on the chart.']
};
function eventChartText(key){return eventChartCaptions[key][eventLanguage==='en'?1:0];}
function setEventLanguage(language,save=false){
 eventLanguage=language==='en'?'en':'de';
 if(save)syncUiLanguage();
 translateOperation();
 const panel=el('eventHistory');
 panel.lang=eventLanguage;
 el('eventLanguage').value=eventLanguage;
 for(const label of document.querySelectorAll('#eventHistory [data-event-en],#historyLanguages [data-event-en]')){
  if(label.dataset.eventDe===undefined)label.dataset.eventDe=label.textContent;
  label.textContent=eventLanguage==='en'?label.dataset.eventEn:label.dataset.eventDe;
 }
 if(save){try{localStorage.setItem('grova.eventLanguage',eventLanguage);}catch{}}
 const overlay=el('trendEvents');
 overlay.lang=eventLanguage;
 overlay.querySelector('h3').textContent=eventChartText('title');
 if(state&&el('eventHistory').open)drawHistory();
 if(state){renderEvents(state);renderWarnings(state);}
 else if(!el('warningPanel').hidden)renderWarnings();
}
function eventMeasure(value,unit,language){
 const label=unit==='C'?'°C':unit==='pp'?language.percentagePoints:unit;
 return Number(value).toLocaleString(language.locale,{maximumFractionDigits:2})+(label?' '+label:'');
}
function sourceSelectionText(reading,language){
 const {selection_reason:reason,primary_quality:quality}=reading;
 const label=Object.hasOwn(language.selection,reason)?language.selection[reason]:reason;
 if(!quality)return label;
 return label+' · '+language.source+': '+(Object.hasOwn(language.quality,quality)?language.quality[quality]:quality);
}
function eventText(e,language=eventLanguages.de){
 const lookup=(table,id,fallback=id)=>Object.hasOwn(table,id)?table[id]:fallback;
 const parts=[lookup(language.types,e.type)];
 if(e.reset_reason)parts.push(lookup(language.resets,e.reset_reason,language.unknown+' ('+e.reset_reason+')'));
 if(e.selection_reason)parts.push(sourceSelectionText(e,language));
 if(e.input_state)parts.push(lookup(language.quality,e.input_state));
 if(e.name)parts.push(e.name);
 if(e.priority)parts.push(language.priority+' '+e.priority);
 if(e.source)parts.push(lookup(language.signals,e.signal),displaySignalSource(e.source));
 if(e.value!==null&&e.value!==undefined)parts.push(eventMeasure(e.value,e.unit,language));
 if(e.limit!==undefined)parts.push(language.limit+': '+eventMeasure(e.limit,e.unit,language));
 if(e.percent!==undefined)parts.push(e.percent===0?language.off:e.percent===100?language.on:eventMeasure(e.percent,'%',language));
 if(e.revision!==undefined)parts.push('Revision '+e.revision);
 return parts.join(' · ');
}
function renderEvents(d){
 const alert=el('overviewAlert');
 const latest=connected&&d.event_log?.events?.find(event=>event.severity==='warning');
 alert.textContent=latest?'#'+latest.sequence+' · '+eventText(latest,eventLanguages[eventLanguage]):'';
 alert.lang=eventLanguage;
 updateWidgetVisibility();
 const list=el('eventList');
 if(currentView!=='history'||!el('eventHistory').open){
  if(list.hasChildNodes())list.replaceChildren();
  delete list.dataset.signature;
  return;
 }
 const log=d.event_log||{events:[],count:0,overwritten:0};
 const language=eventLanguages[eventLanguage];
 const warningsOnly=el('eventWarningsOnly').checked;
 const category=el('eventCategory').value,allCategories=category==='all';
 const events=allCategories&&!warningsOnly?log.events:log.events.filter(e=>
  (allCategories||e.category===category)&&(!warningsOnly||e.severity==='warning'));
 if(connected){
  const selected=!allCategories?events.length+language.of:warningsOnly?events.length+language.warnings+' · ':'';
  const meta=selected+
   log.count+language.entries+(log.overwritten?' · '+log.overwritten+language.older:'')+' · '+language.since;
  if(el('eventMeta').textContent!==meta)el('eventMeta').textContent=meta;
 }else el('eventMeta').textContent=language.offline;
 const signature=JSON.stringify([log,category,warningsOnly,d.schedule_timezone,eventLanguage]);
 if(list.dataset.signature===signature)return;
 list.dataset.signature=signature;
 list.replaceChildren();
 if(!events.length)list.textContent=!allCategories?language.emptyCategory:warningsOnly?language.emptyWarnings:language.empty;
 for(const e of events){
  const box=document.createElement('div'),date=document.createElement('p'),text=document.createElement('p');
  date.className='sub';
  date.textContent='#'+e.sequence+' · '+(e.epoch_s?new Date(e.epoch_s*1000).toLocaleString(language.locale,{
   timeZone:d.schedule_timezone||'Europe/Berlin'
  }):language.unknownTime+' · '+eventMeasure(e.uptime_ms/1000,'s',language)+' '+language.sinceStart);
  text.textContent=(e.severity==='warning'?language.warning+' · ':'')+eventText(e,language);
  box.append(date,text);list.append(box);
 }
}
function downloadEventLog(){if(!state?.event_log)return;const snapshot={cube_id:state.cube_id,firmware_version:state.firmware_version,downloaded_at:new Date().toISOString(),connection_live:connected,...state.event_log};const url=URL.createObjectURL(new Blob([JSON.stringify(snapshot,null,2)],{type:'application/json'})),a=document.createElement('a');a.href=url;a.download='grova-ereignisse.json';document.body.append(a);a.click();a.remove();setTimeout(()=>URL.revokeObjectURL(url),1000);}
const deviceCaptions={
 region:['Gerätezustände','Device status'],viewAll:['Alle ansehen ›','View all ›'],
 repairInfo:['Das Laufzeitkonto der Pumpen ist nicht verfügbar. Für die Reparatur den Betrieb pausieren und die Uhrzeit prüfen.',
  'The pump runtime ledger is unavailable. Pause operation and check the clock before repairing it.'],
 repair:['Laufzeitkonto reparieren','Repair runtime ledger'],
 empty:['Keine Geräte eingerichtet. Wähle „Gerät hinzufügen“ oder einen freien Anschluss im Plan.',
  'No devices configured. Choose “Add device” or a free port on the diagram.'],
 none:['Noch keine Geräte eingerichtet.','No devices configured yet.'],
 manual:['Manuell','Manual'],automatic:['Sensorgesteuert','Sensor control'],scheduled:['Zeitgesteuert','Scheduled'],
 occupied:['Belegt','In use'],free:['Frei · Gerät hinzufügen','Free · Add device'],
 port:['Ausgang','Output'],pwmFan:['PWM-Lüfter ','PWM fan '],sensors:['I²C-Sensoren','I²C sensors'],
 channel:['Kanal ','Channel '],noSensors:['Keine Sensoren erkannt','No sensors detected'],
 editMode:['Betriebsart bearbeiten','Edit mode'],editPlan:['Zeitplan bearbeiten','Edit schedule'],
 editFan:['Betriebsart / Zeitplan bearbeiten','Edit mode or schedule'],
 outputCommand:['Ausgangsbefehl','Output command'],operate:['Bedienen','Controls'],
 power:['Leistung / %','Power / %'],brightness:['Helligkeit / %','Brightness / %'],
 ledBrightness:['Helligkeits-Sollwert (0–100 %, 0 = Aus)','Brightness setpoint (0–100%, 0 = off)'],
 duration:['Laufzeit / Sekunden','Runtime / seconds'],run:['Für diese Zeit starten','Run for this duration'],
 max:['maximal ','maximum '],apply:['Übernehmen','Apply'],stop:['Stopp','Stop'],start:['Einschalten','Switch on'],
 fan:['Lüfter','Fan'],circulation:['Umluft','Circulation'],intake:['Zuluft','Intake'],exhaust:['Abluft','Exhaust'],
 drive:['{n} % Ansteuerung','{n}% command'],
 paused:['Controller pausiert','Controller paused'],off:['Aus','Off'],on:['Ein','On'],unknown:['Unbekannt','Unknown'],
 disconnected:['Verbindung unterbrochen','Connection lost'],
 changed:['Gerätezuordnung nicht bestätigt. Status aktualisieren und Zuordnung prüfen.','Device assignment unconfirmed. Refresh the status and check the assignment.'],
 noSource:['Keine Quelle','No source'],noRules:['Noch keine Sensorregel eingerichtet. Gerät bleibt aus.','No sensor rule configured. The device stays off.'],
 target:['Ziel ','Target '],warning:['Grenzwertwarnung','Limit warning'],
 cooldown:['Mindestpause · noch {n} s','Cooldown · {n} s left'],
 startup:['Startsperre · noch {n} s','Startup lock · {n} s left'],remaining:['Noch {n} s','{n} s left'],
 override:['Manuell übersteuert · noch {n} min','Manual override · {n} min left'],
 daily:['Täglich','Daily'],every:['Alle ','Every '],from:[' ab ',' from '],durationFor:[' für ',' for '],
 clockWait:['Warte auf gültige Uhrzeit.','Waiting for a valid clock.'],pulse:['Impuls','Pulse'],
 continuousOn:['Plan: durchgehend eingeschaltet.','Schedule always on.'],continuousOff:['Plan: durchgehend aus.','Schedule always off.'],
 next:['Nächster regulärer Termin: ','Next scheduled change: '],today:['heute','today'],tomorrow:['morgen','tomorrow'],
 scheduledOn:['Zeitplan · aktiv','Schedule active'],scheduledWait:['Zeitplan · warte auf Uhrzeit','Schedule waiting for the clock'],
 fanUsage:['PWM seit Neustart','PWM since restart'],active:['aktiv','active'],oneStart:['Start','start'],starts:['Starts','starts'],
 pwmUnknown:['PWM unbekannt','PWM unknown'],rpm:['U/min','rpm'],tach:['Drehzahlfehler – Anschluss prüfen','Fan speed fault. Check the connection.'],
 fanTest:['Ausgangstest aktiv','Output test active'],
 storage:['Tageslimit: Speicher nicht verfügbar','Daily limit unavailable. Check storage.'],
 clock:['Tageslimit: gültige Uhrzeit erforderlich','Daily limit requires a valid clock.'],
 budget:['Heute verfügbar (UTC): ','Available today (UTC): '],of:[' von ',' of '],
 noPulse:['Noch kein automatischer Lauf erfasst.','No automatic run recorded yet.'],
 lastPulse:['Letzter automatischer Impuls','Last automatic pulse'],
 unconfirmed:['Speicherfehler: Abschluss unklar','Storage fault. Completion unknown'],
 unclear:['Status unklar','Status unknown'],flow:['Wasserfluss wird nicht gemessen.','Water flow is not measured.'],
 RESERVED:['Start gespeichert, Ausführung noch nicht bestätigt','Start recorded, operation unconfirmed'],
 STARTED:['Ausgang angesteuert','Output commanded'],COMPLETED:['Ansteuerung regulär beendet','Output command completed'],
 INTERRUPTED:['Ansteuerung unterbrochen','Output command interrupted'],
 INTERRUPTED_UNKNOWN:['Neustart: Abschluss unklar; wird nicht wiederholt','After restart, completion unknown. Pulse will not repeat'],
 START_FAILED:['Start abgelehnt','Start rejected'],SKIPPED:['Nicht gestartet: Termin außerhalb der Nachholfrist','Skipped after the catch-up window'],
 LEGACY_UNKNOWN:['Alter Lauf: Ausführung nicht nachgewiesen','Legacy run without confirmation'],
 NOT_CONFIGURED:['Keine Sensorregel eingerichtet','No sensor rule configured'],
 SENSOR_MISSING:['Messwert fehlt / veraltet · Ersatzverhalten','Reading missing or stale · Fallback active'],
 NORMAL_CONFLICT:['Mehrere Regeln fordern gleichzeitig Leistung','Multiple rules request power at once'],
 TARGET_REACHED:['Zielbereich erreicht','Target reached'],TARGET_CONTROL:['Zielregelung','Target control'],
 CONDITION_FALSE:['Gespeicherte Bedingung nicht erfüllt','Stored condition is false'],
 CONDITION_UNKNOWN:['Gespeicherte Bedingung unbekannt','Stored condition is unknown'],
 BELOW_MINIMUM:['Warnung: unter Minimum','Warning below minimum'],ABOVE_MAXIMUM:['Warnung: über Maximum','Warning above maximum']
};
function deviceText(key,n){
 const text=localizedCaption(deviceCaptions,key,uiLanguage);
 return n===undefined?text:text.replace('{n}',deviceNumber(n));
}
function deviceNumber(n){return Number(n).toLocaleString(eventLanguages[uiLanguage].locale,{maximumFractionDigits:3});}
function deviceLabel(node,key){
 node.dataset.deviceCaption=key;
 node.textContent=deviceText(key);
 return node;
}
function deviceButton(parent,key,handler,energize=false){
 return deviceLabel(button(parent,'',handler,energize),key);
}
function deviceInput(parent,id,key,...args){
 const input=numberField(parent,id,'',...args);
 input.before(deviceLabel(document.createElement('span'),key));
 return input;
}
function disconnectedDevices(){
 for(const content of document.querySelectorAll('[id^="diagnosisContent_"]')){
  content.latestReading=null;
  content.textContent=deviceText('disconnected');
 }
 for(const note of document.querySelectorAll('.device-status + .sub'))note.decision=null;
 for(const result of document.querySelectorAll('.rule-preview:not(:empty)'))uiNote(result,'simOffline');
 for(const badge of document.querySelectorAll('#deviceLinks b,.device-status'))badge.textContent=deviceText('unknown');
 for(const note of document.querySelectorAll('#deviceLinks .device-note,.device-status + .sub'))note.textContent=deviceText('disconnected');
 for(const info of document.querySelectorAll('#deviceState [id$="_budget"],#deviceState [id$="_next"],#deviceState [id$="_override"]'))
  info.textContent='';
 for(const usage of document.querySelectorAll('#fans [id^="fanUsage"]'))usage.hidden=true;
}
function fanRoleKey(e){
 return ['circulation','intake','exhaust'].includes(e.fan_role)?e.fan_role:'fan';
}
function deviceInfo(node,render){
 node.classList.add('device-info');
 node.renderCaption=render;
 node.textContent=render();
}
function renderDeviceLanguage(){
 for(const id of openDiagnoses){
  const content=el('diagnosisContent_'+id);
  if(content?.latestReading&&content.parentElement.open)drawDiagnostics(content,...content.latestReading);
 }
 refreshSensorOptions();
 for(const select of document.querySelectorAll('.rule-source-policy'))refreshSourcePolicy(select);
 el('deviceState').setAttribute('aria-label',deviceText('region'));
 el('deviceState').lang=el('deviceLinks').lang=uiLanguage;
 for(const node of document.querySelectorAll('[data-device-caption]'))
  node.textContent=deviceText(node.dataset.deviceCaption);
 for(const node of document.querySelectorAll('.device-info'))node.textContent=node.renderCaption();
 if(!state)return;
 updateControllerMap();
 if(!freshReadingStatus()){disconnectedDevices();return;}
 renderFanStates(state);
 renderEquipmentStates(state);
 updateDeviceSummaries(state);
}
function renderFanStates(d){
 for(let n=1;n<=2;n++){
  const config=d.fan_ports?.[n-1],f=d['fan'+n];
  if(!config?.enabled)continue;
  const role=el('fanCard'+n).querySelector('[data-device-caption="'+fanRoleKey(config)+'"]');
  if(role)role.hidden=role.textContent===config.name;
  const usage=f.commanded_usage_since_boot,usageText=el('fanUsage'+n);
  usageText.hidden=!Number.isSafeInteger(usage?.on_ms)||usage.on_ms<0||!Number.isSafeInteger(usage.starts)||usage.starts<0;
  if(!usageText.hidden){
   const seconds=Math.floor(usage.on_ms/1000);
   usageText.textContent=deviceText('fanUsage')+' · '+(seconds>=60?deviceNumber(Math.floor(seconds/60))+' min ':'')+
    seconds%60+' s '+deviceText('active')+' · '+deviceNumber(usage.starts)+' '+deviceText(usage.starts===1?'oneStart':'starts');
  }
  el('fan'+n).textContent=(Number.isFinite(f.current_pct)?deviceLevel(f.current_pct,true):deviceText('pwmUnknown'))+
   (Number.isFinite(f.rpm)?' · '+deviceNumber(f.rpm)+' '+deviceText('rpm'):'');
  const note=el('fanReason'+n);
  note.textContent=f.tacho_fault?deviceText('tach'):f.reason==='OUTPUT TEST'?deviceText('fanTest'):
   d.rest_mode.enabled?deviceReason('REST',diagnosticLabels):
   config.override_remaining_s?overrideText(config.override_remaining_s):
   config.mode==='automatic'?controllerReason(config,{connection:'pwm'},note):config.plan?.enabled?
   deviceText(d.time_synced?'scheduledOn':'scheduledWait'):deviceReason('MANUAL');
  if(config.mode!=='automatic'&&config.plan?.enabled)el('fan'+n+'_next').textContent=nextPlanAction(d,config,{connection:'0_10v',timed:false});
 }
}
function renderEquipmentStates(d){
 for(const e of d.equipment){
  const p=d.device_catalog.find(p=>p.id===e.profile);
  const budget=el(e.id+'_budget');
  if(budget)budget.textContent=!e.runtime_budget_ready?deviceText('storage'):
   !Number.isFinite(e.runtime_budget_remaining_ms)?deviceText('clock'):
   deviceText('budget')+deviceNumber(e.runtime_budget_remaining_ms/1000)+' s'+deviceText('of')+deviceNumber(e.max_daily_runtime_ms/1000)+' s';
  const override=el(e.id+'_override');
  override.hidden=!e.override_remaining_s;
  override.textContent=e.override_remaining_s?overrideText(e.override_remaining_s):'';
  if(p.timed&&(e.plan?.enabled||e.mode==='automatic')){
   const r=e.last_run;
   let text=deviceText('noPulse');
   if(r&&r.state!=='NONE'){
    const year=Math.floor(r.scheduled_date_key/1000),day=r.scheduled_date_key%1000;
    const date=new Date(Date.UTC(year,0,day+1)).toLocaleDateString(eventLanguages[uiLanguage].locale,{timeZone:'UTC'});
    const status=r.durable===false?'unconfirmed':Object.hasOwn(deviceCaptions,r.state)?r.state:'unclear';
    text=deviceText('lastPulse')+' · '+date+' '+timeText(r.scheduled_minute)+' · '+deviceText(status)+'.';
   }
   el(e.id+'_history').textContent=text+' '+deviceText('flow');
  }
  if(e.plan?.enabled)el(e.id+'_next').textContent=nextPlanAction(d,e,p);
  if(p.connection==='led_pwm_12v'){
   const slider=el(e.id+'_percent');
   const target=d.rest_mode.enabled||!d.healthy||e.reason==='OUTPUT_INIT'?0:e.requested_percent;
   if(slider&&(slider.dataset.target!==String(target)||d.rest_mode.enabled||!d.healthy)){
    slider.value=String(target);
    slider.dataset.target=String(target);
    slider.oninput();
   }
  }
  el(e.id+'_live').textContent=deviceLevel(e.applied_percent,['0_10v','led_pwm_12v'].includes(p.connection));
  const note=el(e.id+'_reason');
  note.textContent=equipmentReason(d,e,note);
 }
}
// A missing input can have a winning_rule index too. Only report a rule
// contribution explicitly selected by the controller for this configuration.
function selectedContribution(e,status,preview=false){
 const i=status?.winning_rule,rule=e.automation?.rules?.[i],reading=status?.rules?.[i];
 if(!Number.isInteger(i)||!rule||reading?.selected!==true||(!preview&&status.execution_block!=='NONE')||
    status.reason==='SENSOR_MISSING'||reading.input_state!=='OK'||reading.valid===false||
    reading.signal!==rule.signal||reading.source!==rule.source||!reading.unit||
    !Number.isFinite(reading.value)||!isUint32(reading.requested_percent)||reading.requested_percent>100||
    status.demand_percent!==reading.requested_percent)return null;
 return reading;
}
function contributionText(e,status,p,reading){
 return uiFormat('ruleContribution',{n:status.winning_rule+1,signal:uiSignal(reading.signal),
  value:uiMeasure(reading.value,reading.unit),level:demandText(reading.requested_percent,e,p)});
}
function controllerReason(e,p,note){
 const a=e.automation_status;
 if(a?.execution_block&&a.execution_block!=='NONE')return deviceReason(a.execution_block,diagnosticLabels);
 const selected=isUint32(a?.evaluated_age_ms)&&selectedContribution(e,a);
 if(!selected){
  note.decision=null;
  if(a?.reason==='TARGET_CONTROL')return deviceText(a.reason)+' · '+uiText('ruleUnknown');
  return Object.hasOwn(deviceCaptions,a?.reason)?deviceText(a.reason):uiText('ruleUnknown');
 }
 const previous=note.decision;
 if(!previous||previous.core!==state.cube_id||previous.boot!==state.boot_session_id||previous.revision!==state.equipment_revision)
  note.decision={core:state.cube_id,boot:state.boot_session_id,revision:state.equipment_revision,index:a.winning_rule};
 else if(previous.index!==a.winning_rule){
  previous.from=previous.index;
  previous.index=a.winning_rule;
 }
 const from=note.decision.from;
 return contributionText(e,a,p,selected)+(from===undefined?'':' · '+uiFormat('rulePrevious',{n:from+1}));
}
function automationText(e){
 const a=e.automation_status||{},rule=e.automation?.rules?.[a.winning_rule],selected=a.rules?.[a.winning_rule];
 const name=rule?uiSignal(rule.signal)+' · '+(selected?.selection_reason&&!selected.selected_source
  ?deviceText('noSource'):displaySignalSource(selected?.selected_source||rule.source)):'';
 const label=Object.hasOwn(deviceCaptions,a.reason)?deviceText(a.reason):a.reason||'';
 return (a.cooldown_remaining_s&&a.demand_percent&&!e.remaining_ms?deviceText('cooldown',a.cooldown_remaining_s)+' · ':'')+
  label+(name?' · '+name:'')+(a.warning_mask&&!['BELOW_MINIMUM','ABOVE_MAXIMUM'].includes(a.reason)?' · '+deviceText('warning'):'');
}
function policySummary(automation){
 const policies={highest:'wHigh',lowest:'wLow',priority:'wPriority',exclusive:'wExclusive'};
 const policy=automation.demand_policy||'highest';
 return Object.hasOwn(policies,policy)?uiText(policies[policy]):uiText('condUnknown');
}
function ruleUnit(rule,reading){
 return (reading?.signal===rule.signal&&reading.source===rule.source&&reading.unit)||
  (rule.source&&profileRuleUnit(rule))||referenceUnit(rule.signal)||'';
}
// Describe stored parameters only. In particular, the target is not the
// switching threshold and a limit action does not represent applied power.
function ruleDescription(rule,device,profile,index){
 const unit=ruleUnit(rule,device.automation_status?.rules?.[index]);
 const value=n=>n.toLocaleString(eventLanguages[uiLanguage].locale,{maximumSignificantDigits:15})+
  (unit?' '+uiUnit(unit):'');
 const policy=rule.source_policy;
 const source=policy?policy.sources.map(sensorName).join(' → ')+' · Quorum '+policy.quorum+
  (Number.isFinite(policy.max_spread)?' · '+uiText('ruleSpread')+' '+value(policy.max_spread):''):sensorName(rule.source);
 const label=uiSignal(rule.signal);
 const signal=uiLanguage==='en'&&/^[A-Z][a-z]/.test(label)?label[0].toLowerCase()+label.slice(1):label;
 const lines=[],parts=[source];
 const request=percent=>{
  const level=profile?.timed?uiText(percent?'rulePulse':'ruleNoPulse'):demandText(percent,device,profile);
  return uiFormat('ruleRequest',{level});
 };
 if(Number.isFinite(rule.target))parts.push(deviceText('target')+value(rule.target));
 for(const [bound,action,word] of [['minimum','below_percent','ruleBelow'],['maximum','above_percent','ruleAbove']]){
  if(!Number.isFinite(rule[bound]))continue;
  const outcome=Number.isFinite(rule[action])?request(rule[action]):uiText('ruleWarning');
  const key=rule.signal==='climate.humidity_pct'?word:word+'Value';
  lines.push(uiFormat(key,{value:value(rule[bound]),signal,outcome}));
 }
 if(rule.curve?.length){
  lines.push(uiFormat('ruleCurveDemand',{signal}));
  parts.push(uiText('rCurve')+' · '+rule.curve.map(p=>value(p.input)+' → '+uiMeasure(p.percent,'%')).join(', '));
  if(rule.curve_hysteresis)parts.push(uiText('rHys')+' · '+value(rule.curve_hysteresis));
  if(rule.curve_slew_pct_s)parts.push(uiMeasure(rule.curve_slew_pct_s,'%/s'));
 }else if(Number.isFinite(rule.target)){
  const variable=['pwm','0_10v'].includes(profile?.connection);
  if(['raise','lower'].includes(rule.direction)){
   const effect=variable?uiText('ruleVariable'):request(100);
   lines.push(uiFormat(rule.direction==='raise'?'ruleLowerTarget':'ruleHigherTarget',{signal,effect}));
  }
  if(Number.isFinite(rule.band)&&variable)
   parts.push(uiText('rBand')+' '+value(rule.band));
 }
 if(rule.hysteresis)parts.push(uiText('rHys')+' '+value(rule.hysteresis));
 if(rule.delay_s)parts.push(uiFormat('ruleDelay',{time:uiMeasure(rule.delay_s,'s')}));
 if(!lines.length)lines.push(signal);
 return {statement:lines.join('\n'),parameters:parts.join(' · ')};
}
function describeRule(...args){
 const {statement,parameters}=ruleDescription(...args);
 return statement+'\n'+parameters;
}
function automationNotes(e,profile){
 const config=e.automation,rows=[];
 if(config.rules.length>1)rows.push(uiText('wDemand')+' · '+policySummary(config));
 if(config.condition)rows.push(uiText('condOne')+' · '+conditionSummary(config.condition,config.rules),uiText('condHint'));
 if(Number.isFinite(config.fallback_percent))rows.push(uiText('wMissing')+' · '+demandText(config.fallback_percent,e,profile));
 return rows;
}
function automationInfo(e){
 if(!e.automation?.rules?.length)return deviceText('noRules');
 const profile=e.profile?setupProfile(e.profile):{connection:'pwm'};
 const rows=e.automation.rules.map((rule,i)=>uiText('wRule')+' '+(i+1)+' · '+describeRule(rule,e,profile,i));
 return rows.concat(automationNotes(e,profile)).join('\n\n');
}
function savedRuleDetails(parent,device){
 const details=document.createElement('details'),label=document.createElement('summary'),text=document.createElement('div');
 details.className='saved-rules';
 editorCaption(label,'savedRules');
 text.className='rule-summary';
 const profile=device.profile?setupProfile(device.profile):{connection:'pwm'};
 const rules=device.automation?.rules||[];
 for(const [i,rule] of rules.entries()){
  const row=document.createElement('p'),number=document.createElement('strong'),statement=document.createElement('span'),parameters=document.createElement('small');
  const describe=()=>ruleDescription(rule,device,profile,i);
  deviceInfo(number,()=>uiText('wRule')+' '+(i+1));
  deviceInfo(statement,()=>describe().statement);
  deviceInfo(parameters,()=>describe().parameters);
  row.append(number,statement,parameters);text.append(row);
 }
 const notes=document.createElement('p');
 notes.className='sub';
 deviceInfo(notes,()=>rules.length?automationNotes(device,profile).join('\n'):deviceText('noRules'));
 text.append(notes);
 details.append(label,text);parent.append(details);
}
function planText(e,p){
 const level=s=>['0_10v','pwm'].includes(p.connection)||p.id==='light_switch'?' · '+deviceNumber(s.percent)+' %':'';
 const i=e.plan?.interval;
 if(i)return deviceText('every')+i.every_minutes+' min'+deviceText('from')+timeText(i.anchor_minute)+' · '+
  (p.timed?deviceNumber(i.runtime_ms/1000)+' s':i.duration_minutes+' min'+level(i));
 return deviceText('daily')+' · '+(e.plan?.slots||[]).map(s=>timeText(s.start_minute)+
  (p.timed?deviceText('durationFor')+deviceNumber(s.runtime_ms/1000)+' s':'–'+timeText(s.end_minute)+level(s))).join(' / ');
}
function percentSlider(parent,id,initial=0,key='power'){const input=deviceInput(parent,id,key,initial,0,100),value=document.createElement('output');input.type='range';input.step='1';value.textContent=initial+' %';input.oninput=()=>value.textContent=input.value+' %';input.parentElement.append(value);return input;}
function appendDeviceRow(parent,box,output){
 const details=document.createElement('details'),summary=document.createElement('summary');
 details.className='device-row';
 details.classList.toggle('automatic',!!box.querySelector('.rule-summary'));
 const title=box.querySelector('h3'),status=box.querySelector('.device-status');
 const note=status.nextElementSibling;
 summary.append(title,status,note);
 const link=document.createElement('a');
 link.href='#trendSeries';
 link.dataset.series=output+'|actuation.percent';
 link.hidden=!historyData?.series.some(s=>seriesKey(s)===link.dataset.series);
 link.onclick=event=>{event.preventDefault();openHistorySeries(link.dataset.series);};
 deviceInfo(link,()=>uiText('history')+' · '+mapPortName(output));
 details.append(summary,link,...box.childNodes);
 const controls=details.querySelector('details');
 if(controls?.firstElementChild?.dataset.deviceCaption==='operate'){
  controls.open=true;
  controls.classList.add('inline-controls');
 }
 // Device cards can be rebuilt after a role has already been received.
 for(const action of details.querySelectorAll('button[data-device-caption^="edit"],button[data-ui="simSaved"]')){
  const group=document.createElement('fieldset');
  group.dataset.admin='';
  group.disabled=!canConfigure;
  action.replaceWith(group);
  group.append(action);
 }
 box.append(details);
 parent.append(box);
 return details;
}
function assignmentContext(d){
 return {boot_session_id:d.boot_session_id,expected_revision:d.equipment_revision};
}
function sendAssigned(context,payload){
 if(!context.boot_session_id||!isUint32(context.expected_revision)||
    state?.boot_session_id!==context.boot_session_id||state.equipment_revision!==context.expected_revision){
  el('message').textContent=deviceText('changed');
  return;
 }
 return send({...payload,...context});
}
function renderFans(d){
 const context=assignmentContext(d);
 const signature=JSON.stringify([context,d.fan_ports?.map(({automation_status,override_remaining_s,...config})=>config)]);
 const fans=el('fans');
 if(fans.dataset.signature!==signature){
  const open=new Set([...fans.querySelectorAll('.device-row[open]')].map(row=>row.parentElement.id));
  fans.dataset.signature=signature;
  fans.replaceChildren();
  for(let n=1;n<=2;n++){
   const f=d.fan_ports?.[n-1];
   if(!f?.enabled)continue;
   const box=document.createElement('article');
   box.className='card';box.id='fanCard'+n;
   const title=document.createElement('h3');title.textContent=f.name;
   const role=document.createElement('p');role.className='sub';deviceLabel(role,fanRoleKey(f));
   const live=document.createElement('p'),note=document.createElement('p');
   live.id='fan'+n;live.className='device-status';note.id='fanReason'+n;note.className='sub';
   const usage=document.createElement('p');usage.id='fanUsage'+n;usage.className='sub';usage.hidden=true;
   box.append(role,title,live,note,usage);
   if(f.mode==='automatic'){
    savedRuleDetails(box,f);diagnosticShell(box,'FAN'+n);
    automationPreviewPanel(box,4+n,f,{connection:'pwm'});
   }else if(f.plan?.enabled){
    const summary=document.createElement('p');
    deviceInfo(summary,()=>planText(f,{connection:'pwm',timed:false}));
    const next=document.createElement('p');next.id='fan'+n+'_next';next.className='notice';
    box.append(summary,next);
   }else{
    const panel=operatingPanel(box),input=percentSlider(panel,'fanvalue'+n,d['fan'+n]?.target_pct||0);
    panel.open=true;
    const setFan=percent=>{
     const request={cmd:'set_fan_manual',fan:n,percent};
     return percent===0?send(request):sendAssigned(context,request);
    };
    deviceButton(panel,'apply',()=>setFan(Number(input.value)),true).dataset.fan=n;
    deviceButton(panel,'stop',()=>setFan(0));
   }
   deviceButton(box,'editFan',()=>startWizard('FAN'+n));
   appendDeviceRow(fans,box,'FAN'+n).open=open.has(box.id);
  }
 }
 renderFanStates(d);
 for(const [i,f] of (d.fan_ports||[]).entries()){
  if(f.enabled&&f.mode==='automatic')renderDiagnostics(f,'FAN'+(i+1),{connection:'pwm'},d['fan'+(i+1)].current_pct);
 }
}
function renderEquipment(d){if(equipmentRevision<0||(!equipmentDirty&&equipmentConflict(d)))buildEquipmentEditor(d);
 const context=assignmentContext(d);
 const setAssigned=payload=>sendAssigned(context,payload);
 const signature=JSON.stringify([context,d.equipment.map(e=>[e.id,e.name,e.profile,e.output,e.max_runtime_ms,e.max_daily_runtime_ms,e.plan,e.mode,e.automation,e.fan_role])]);if(el('equipment').dataset.signature!==signature){el('equipment').replaceChildren();el('equipment').dataset.signature=signature;
 for(const e of d.equipment){const p=d.device_catalog.find(p=>p.id===e.profile),box=document.createElement('article'),label=document.createElement('h3'),live=document.createElement('p'),reason=document.createElement('p');box.className='card';label.textContent=e.name;live.id=e.id+'_live';live.className='device-status';reason.id=e.id+'_reason';reason.className='sub';const commandLabel=document.createElement('span');commandLabel.className='sub';deviceLabel(commandLabel,'outputCommand');box.append(label,commandLabel,live,reason);if(e.max_daily_runtime_ms){const budget=document.createElement('p');budget.className='sub';budget.id=e.id+'_budget';box.append(budget);}const override=document.createElement('p');override.id=e.id+'_override';override.className='sub';override.hidden=true;box.append(override);if(e.fan_role){const role=document.createElement('p');role.className='sub';deviceLabel(role,fanRoleKey(e));box.append(role);}if(p.timed&&(e.plan?.enabled||e.mode==='automatic')){const history=document.createElement('p');history.id=e.id+'_history';history.className='notice';box.append(history);}const panel=operatingPanel(box),actions=document.createElement('div');if(p.id.startsWith('fan_'))panel.open=true;actions.className='actions';let start;
 if(e.mode==='automatic'){panel.remove();savedRuleDetails(box,e);diagnosticShell(box,e.id);automationPreviewPanel(box,Number(e.id.slice(3))-1,e,p);deviceButton(actions,'editMode',()=>{startWizard(e.output);});box.append(actions);appendDeviceRow(el('equipment'),box,e.output);continue;}
 if(e.plan?.enabled){const summary=document.createElement('p');summary.className='sub';deviceInfo(summary,()=>planText(e,p));box.append(summary);const next=document.createElement('p');next.id=e.id+'_next';next.className='notice';box.append(next);deviceButton(actions,'editPlan',()=>{startWizard(e.output);});panel.remove();box.append(actions);appendDeviceRow(el('equipment'),box,e.output);continue;}
 if(p.timed){const input=deviceInput(panel,e.id+'_duration','duration',Math.min(1000,e.max_runtime_ms)/1000,.001,e.max_runtime_ms/1000,.001);start=deviceButton(actions,'run',()=>setAssigned({cmd:'run_device',id:e.id,runtime_ms:Math.round(Number(input.value)*1000),event_id:eventId()}),true);}
 else if(p.connection==='led_pwm_12v'){
  panel.open=true;
  const input=percentSlider(panel,e.id+'_percent',e.requested_percent||0,'ledBrightness');
  start=deviceButton(actions,'apply',()=>setAssigned({cmd:'set_device',id:e.id,percent:Number(input.value)}),true);
 }
 else if(p.connection==='0_10v'){const input=p.id==='fan_0_10v'?percentSlider(panel,e.id+'_percent',e.requested_percent||0):deviceInput(panel,e.id+'_percent',p.id==='light_0_10v'?'brightness':'power',0,0,100);start=deviceButton(actions,'apply',()=>setAssigned({cmd:'set_device',id:e.id,percent:Number(input.value)}),true);}
 else start=deviceButton(actions,'start',()=>setAssigned({cmd:'set_device',id:e.id,state:true}),true);
 start.dataset.device=e.id;deviceButton(actions,'stop',()=>send({cmd:'stop_device',id:e.id}));panel.append(actions);const info=document.createElement('p');info.className='sub';deviceInfo(info,()=>e.output+(p.timed?' · '+deviceText('max')+deviceNumber(e.max_runtime_ms/1000)+' s':''));panel.append(info);appendDeviceRow(el('equipment'),box,e.output);}}
 renderEquipmentStates(d);
 for(const e of d.equipment)if(e.mode==='automatic')renderDiagnostics(e,e.id,d.device_catalog.find(p=>p.id===e.profile),e.applied_percent);
}
function renderConnectionSettings(d){
 el('wifiStatus').textContent=d.wifi_direct?uiText('directMode')+' · '+d.ip:
  d.wifi_connected?uiText('linked')+' · '+d.ip:uiText('unlinked');
 el('displayStatus').textContent=uiText(d.oled_present?'oledConnected':'oledUnavailable')+' · '+(d.display.controller||'SSD1317');
 el('clock').replaceChildren();
 row(el('clock'),uiText('timeLabel'),d.time_synced?
  new Date(d.epoch_s*1000).toLocaleString(eventLanguages[uiLanguage].locale,{timeZone:d.schedule_timezone||'Europe/Berlin'}):uiText('unsynced'));
 row(el('clock'),uiText('rtcLabel'),uiText(!d.rtc.enabled?'disabledClock':d.rtc.present?(d.rtc.valid?'clockReady':'checkClock'):'noClock'));
 const boot=d.rtc.boot_sample;
 if(boot===null){
  row(el('clock'),uiText('rtcAtBoot'),uiText('rtcNotUsed'));
 }else if(Number.isInteger(boot?.epoch_s)&&boot.epoch_s>=1704067200&&boot.epoch_s<=4102444799){
  row(el('clock'),uiText('rtcAtBoot'),new Date(boot.epoch_s*1000).toISOString().slice(0,19).replace('T',' ')+' UTC');
 }
 el('rtcToggle').textContent=uiText(d.rtc.enabled?'rtcOff':'rtcOn');
 if(d.time_source==='manual')row(el('clock'),systemText('timeSource',uiLanguage),uiText('manualTime'));
}
function renderSettingsLanguage(){
 gatePhaseClock();
 el('mqttHost').placeholder=uiText('brokerAddress');
 if(el('mqttInputs').open)renderMqttInputs();
 for(const id of ['wifiStatus','clock','rtcToggle','displayStatus'])el(id).lang=uiLanguage;
 if(state)renderConnectionSettings(state);
 else el('rtcToggle').textContent=uiText('rtcToggle');
 for(const note of document.querySelectorAll('[data-ui-note]'))note.translateNote();
 const layoutStatus=el('resetLayoutStatus');
 if(layoutStatus.dataset.layoutNote)layoutNote(layoutStatus.dataset.layoutNote,layoutStatus);
 if(backupDraft)renderBackupItems();
 for(const [id,key] of [['applicationProfileStatus','noProfile'],['backupPreview','noBackup'],['virtualBackupStatus','noBackup']]){
  const node=el(id);
  if(uiCaptions[key].includes(node.textContent))node.textContent=uiText(key);
 }
}
const uiCaptions={
 historyLanguages:['Sprache für Verlauf und Ereignisse','History and event languages'],
 cmdNoCore:["Board nicht erreichbar. Der tatsächliche Gerätezustand ist unbekannt.","Board unavailable. Actual device state unknown."],
 cmdBusy:["Ein Befehl wird noch verarbeitet.","A command is still in progress."],
 cmdWait:["Gespeichert. Warte auf bestätigten Boardstand.","Saved. Waiting for confirmation of the controller state."],
 cmdStop:["Alle Geräte und Zeitpläne pausiert. Bleibt auch nach Neustart erhalten.","All devices and schedules paused. Pause persists after restart."],
 cmdPause:["Ausgänge gesperrt.","Outputs locked."],
 cmdResume:["Freigabe bestätigt.","Release confirmed."],
 cmdSaved:["Gespeichert / übernommen.","Saved and applied."],
 cmdUncertain:["Antwort fehlt. Ausführung unklar. Status wird neu abgefragt. Keine automatische Wiederholung.","No reply. Execution unknown. Checking the status again. No automatic retry."],
 access_viewer:['Nur lesen · Du siehst Messwerte und Verläufe. Zum Steuern, Stoppen oder Pausieren brauchst du die Rolle Bedienung oder Administration.',
  'Viewer · Readings and history only. Operating, stopping or pausing equipment requires an operator or administrator.'],
 access_operator:['Bedienung · Du kannst Geräte steuern, pausieren und den Betrieb fortsetzen. Einstellungen ändert die Administration.',
  'Operator · You can control equipment, pause and resume. Only administrators can change settings.'],
 access_admin:['Administration · Du kannst Geräte steuern und Einstellungen ändern.',
  'Administrator · You can control equipment and change settings.'],
 cmdSignIn:['Bitte melde dich erneut am Core an.','Sign in to the Core again.'],
 cmdRole:['Deine Rolle erlaubt diesen Befehl nicht.','Your role does not allow this command.'],
 cmdRejected:["Befehl abgelehnt. Eingaben und aktuellen Gerätestand prüfen.","Command rejected. Check the inputs and current device state."],
 cmdSession:["Sitzung oder Konfiguration geändert. Stand neu laden und Eingaben prüfen.","Session or configuration changed. Reload and check the inputs."],
 cmdInterlock:["Ausführung gesperrt. Pausenstatus und Warnungen prüfen.","Action blocked. Check Pause and warnings."],
 cmdStorage:["Speicherung nicht bestätigt. Speicher und aktuellen Stand prüfen.","Save not confirmed. Check storage and current state."],
 cmdClock:["Uhrzeit und Zeitzone prüfen.","Check the clock and time zone."],
 cmdSignal:["Messwert nicht verfügbar. Quelle und Alter prüfen.","Reading unavailable. Check its source and age."],
 cmdDuplicate:["Befehlskennung oder Gültigkeitsdauer prüfen. Ausführung vor einem neuen Versuch kontrollieren.","Check command ID and expiry. Verify execution before retrying."],
 cmdPumpAsk:["Pumpen-Laufzeitkonto prüfen und reparieren? Lesbare Reservierungen bleiben erhalten. Bei Datenverlust werden alle drei Schaltausgänge für Pumpen mit Tageslimit bis zum nächsten UTC-Tag vollständig reserviert.","Check and repair the pump runtime ledger? Readable reservations are retained. If data was lost, all three switched outputs will be fully reserved for pumps with a daily limit until the next UTC day."],
 cmdDetails:["Controllerantwort","Controller response"],
 dxTitle:["Regeldiagnose","Rule diagnostics"],
 dxClock:["Sensorregelung bei Uhrausfall aktiv","Sensor control active without clock"],
 dxChoice:["Aktuelle Regelentscheidung","Current rule decision"],
 dxDrive:["Ansteuerung","Output command"],
 dxDevice:["Geräteanforderung","Device demand"],
 dxWait:["Noch nicht ausgewertet","Not yet evaluated"],
 dxLast:["letzte Auswertung","last evaluation"],
 dxTick:["Zählerstand","counter"],
 dxWhen:["Letzte Auswertung","Last evaluation"],
 dxAgo:["vor {age}","{age} ago"],
 dxDelay:["Mindestpause","Cooldown"],
 dxRemaining:["Noch {n} s","{n} s remaining"],
 dxLoading:["Diagnose wird geladen.","Loading diagnostics."],
 dxEmpty:["Keine Sensorregeln eingerichtet.","No sensor rules configured."],
 dxWinner:["maßgeblich","deciding rule"],
 dxSource:["Quellenauswahl","Source selection"],
 dxAge:["Messwertalter","Reading age"],
 dxState:["Messwertstatus","Reading status"],
 dxLimits:["Grenzen","Limits"],
 dxNoMin:["Kein Minimum","No minimum"],
 dxNoMax:["Kein Maximum","No maximum"],
 dxNormal:["Normale Anforderung","Normal demand"],
 dxAction:["Grenzwertaktion","Limit action"],
 dxInactive:["Keine aktiv","None active"],
 dxWarn:["Nur Warnung, normale Zielregelung","Warning only, normal target control"],
 dxRule:["Regelanforderung","Rule demand"],
 dxDecision:["Entscheidung","Decision"],
 dxPending:["noch {n} s","{n} s remaining"],
 simWaiting:["Nicht ausgewertet","Not evaluated"],
 simPulse:["Begrenzter Impuls","Limited pulse"],
 simOn:["Ein","On"],
 simOff:["Aus","Off"],
 simReadings:["Messwerte für die Simulation","Readings for simulation"],
 simNow:["Aktuell oder Testwerte","Live or test readings"],
 sim5:["Verlauf · 5 Minuten","History · 5 minutes"],
 sim15:["Verlauf · 15 Minuten","History · 15 minutes"],
 sim30:["Verlauf · 30 Minuten","History · 30 minutes"],
 sim60:["Verlauf · 60 Minuten","History · 60 minutes"],
 simSources:["Quellenauswahl im Verlauf","Historical source selection"],
 simNoDetails:["Ohne Quellendetails","No source details"],
 simCompare:["Fünf-Minuten-Prognose vergleichen (nur Simulation, höchstens +5 Prozentpunkte)","Compare five-minute forecast (simulation only, at most +5 percentage points)"],
 simValues:["Optionale Testmesswerte","Optional test readings"],
 simHint:["Leere Felder verwenden aktuelle Messwerte. Eingaben gelten nur für die Simulation.","Blank fields use current readings. Entries apply only to the simulation."],
 simRun:["Entwurf simulieren","Simulate draft"],
 simSaved:["Gespeicherte Regeln simulieren","Simulate saved rules"],
 simBusy:["Vorschau wird berechnet …","Calculating preview …"],
 simBad:["Entwurf konnte nicht simuliert werden. Prüfe die Eingaben.","Cannot simulate draft. Check the inputs."],
 simStale:["Gerätestand hat sich geändert. Starte die Vorschau erneut.","Device state changed. Run the preview again."],
 simError:['Keine Vorschau verfügbar. Keine bestätigte Antwort vom Core.','No preview available. No confirmed response from Core.'],
 simMissing:['Keine Vorschau verfügbar. Ein aktueller Messwert fehlt.','No preview available. A current reading is missing.'],
 simUnavailable:['Keine Vorschau verfügbar.','No preview available.'],
 simNoRule:['Keine Vorschau verfügbar. Einzelbeitrag nicht bestätigt.','No preview available. Individual contribution unconfirmed.'],
 simOffline:['Keine Vorschau verfügbar. Kein aktueller Core-Status.','No preview available. No current Core status.'],
 simEmpty:["Im gewählten Zeitraum sind keine Messpunkte gespeichert.","No readings saved in this period."],
 simResults:["Ergebnisse pro Messpunkt","Results by sample"],
 simSince:["seit Start","since boot"],
 simFallback:["Messwerte fehlen, Ersatzverhalten","Missing readings, fallback active"],
 simRequested:["Impuls angefordert","Pulse requested"],
 simSkipped:["Kein Impuls angefordert","No pulse requested"],
 simWithout:["Ohne Prognose","Without forecast"],
 simWith:["Mit Prognose","With forecast"],
 simNoSource:["Keine Quelle","No source"],
 simOne:["Prognose für 1 Messpunkt.","Forecast for 1 sample."],
 simMany:["Prognose für {n} Messpunkte.","Forecast for {n} samples."],
 simReset:["Ab Messpunkt {n} nur normale Regelung.","Normal control only from sample {n}."],
 simNoControl:["Kein Eingriff in die Steuerung.","Control unaffected."],
 simCounts:["{n} Messpunkte · {calls} mit Anforderung · {missing} mit fehlenden Eingängen","{n} samples · {calls} with demand · {missing} with missing inputs"],
 simUnknown:["{n} mit unbekannter Bedingung","{n} with unknown condition"],
 simInterval:["Simulation im {s}-Sekunden-Raster.","Simulation at {s}-second intervals."],
 simDemand:["Berechnete Anforderung","Calculated demand"],
 simPending:["Regel {n} wartet noch {time}","Rule {n} waits another {time}"],
 simTest:["Vorschau mit Testmesswerten.","Preview with test readings."],
 simLive:['Simulation mit Messwerten zum Anfragezeitpunkt.','Simulation using readings at request time.'],
 simNoChange:["Ausgänge bleiben unverändert.","Outputs remain unchanged."],
 simSame:["Bei unveränderten Eingangswerten bleibt die Bedingung in den nächsten 24 Stunden gleich.","With unchanged inputs the condition stays the same for 24 hours."],
 simNext:["Bei unveränderten Eingangswerten wechselt die Bedingung am {date} ({zone}) auf {result}.","With unchanged inputs the condition changes to {result} at {date} ({zone})."],
 simNoCapture:["Kein früherer Erfassungspunkt","No earlier sample"],
 simNoHistory:["Quelle fehlt im Verlauf","Source missing from history"],
 simNoSample:["Messwert fehlt im Erfassungspunkt","Reading missing from sample"],
 simNoTime:["Messzeit unbekannt","Measurement time unknown"],
 simOld:["Messwert zu alt","Reading too old"],
 simLeft:["Aktueller Messwert oder Messzeit fehlt","Current reading or timestamp missing"],
 simEarlier:["Messwert {value} · {time} vor dem Vergleichszeitpunkt","Reading {value} · {time} before comparison"],
 simPast:["Verlauf für Bedingung","History for condition"],
 simRef:["Sollwert von Regel","Target for rule"],
 simOffset:["Vergleichswert mit Offset","Comparison value with offset"],
 simIncomplete:["Zeitfenster noch unvollständig","Time window incomplete"],
 simGap:["Messlücke im Zeitfenster","Gap in time window"],
 simRaw:["Rohwert","Raw reading"],
 simPer:["pro Minute","per minute"],
 simMean:["Zeitmittel","Time average"],
 simSamples:["Messwerte","readings"],
 simDraftResult:["Bedingung im Entwurf","Draft condition"],
 simSavedResult:["Bedingung der Automatik","Automatic condition"],
 simGated:["Anforderung mit Bedingung","Demand with condition"],
 fcNoHistory:["Noch keine Messpunkte gespeichert.","No readings stored yet."],
 fcNoSource:["Für diese Quelle fehlen Messwerte.","No readings available for this source."],
 fcWarmup:["Für den Vergleich werden 20 aufeinanderfolgende Messungen benötigt.","Comparison requires 20 consecutive readings."],
 fcInputQuality:["Ein Messwert fehlt, ist zu alt oder liegt außerhalb des gültigen Bereichs.","A reading is missing, stale or outside the valid range."],
 fcSpacing:["Die Messabstände liegen außerhalb von 25 bis 35 Sekunden.","Readings must be 25 to 35 seconds apart."],
 fcHorizon:["Der Vergleichszeitraum weicht um mehr als fünf Sekunden von fünf Minuten ab.","The comparison period differs from five minutes by more than five seconds."],
 fcPriorFit:["Der frühere Temperaturverlauf erlaubt keine verlässliche Prognose.","Earlier temperatures do not support a reliable forecast."],
 fcPriorError:["Die vorige Prognose wich zu stark ab oder war ungenauer als der letzte Messwert.","The previous forecast missed the limit or did worse than the latest reading."],
 fcCurrentFit:["Der aktuelle Temperaturverlauf erlaubt keine verlässliche Prognose.","Current temperatures do not support a reliable forecast."],
 fcRange:["Die Prognose liegt außerhalb des gültigen Temperaturbereichs.","The forecast is outside the valid temperature range."],
 condTitle:["Zusätzliche Bedingungen","Additional conditions"],
 condEnabled:["Bedingungen","Conditions"],
 condOff:["Ohne zusätzliche Bedingung","No additional condition"],
 condPreview:["Nur in der Simulation testen","Test in simulation only"],
 condSave:["Mit dem Gerät speichern","Save with device"],
 condHint:["Eine gespeicherte Bedingung begrenzt die normale Automatik. Grenzwertaktionen und Ersatzverhalten behalten Vorrang.","A saved condition restricts normal automatic control. Limit actions and fallback retain priority."],
 condMon:["Montag","Monday"],
 condTue:["Dienstag","Tuesday"],
 condWed:["Mittwoch","Wednesday"],
 condThu:["Donnerstag","Thursday"],
 condFri:["Freitag","Friday"],
 condSat:["Samstag","Saturday"],
 condSun:["Sonntag","Sunday"],
 condAnd:["UND","AND"],
 condOr:["ODER","OR"],
 condNot:["NICHT","NOT"],
 condGt:["Größer als","Greater than"],
 condGe:["Größer oder gleich","Greater than or equal to"],
 condLt:["Kleiner als","Less than"],
 condLe:["Kleiner oder gleich","Less than or equal to"],
 condEq:["Gleich","Equal to"],
 condNe:["Ungleich","Not equal to"],
 condAbove:["Über dem Sollwert","Above target"],
 condBelow:["Unter dem Sollwert","Below target"],
 condTime:["Tägliches Zeitfenster","Daily time window"],
 condDate:["Datumsbereich","Date range"],
 condValid:["Messwert gültig","Reading valid"],
 condInvalid:["Messwert ungültig","Reading invalid"],
 condTrendGt:["Trend größer als","Trend greater than"],
 condTrendLt:["Trend kleiner als","Trend less than"],
 condMeanGt:["Zeitmittel größer als","Time average greater than"],
 condMeanLt:["Zeitmittel kleiner als","Time average less than"],
 condWithin:["Innerhalb eines Bereichs","Within a range"],
 condOutside:["Außerhalb eines Bereichs","Outside a range"],
 condOne:["Bedingung","Condition"],
 condOp:["Operator","Operator"],
 condChild:["Bedingung {n}","Condition {n}"],
 condRemove:["Bedingung entfernen","Remove condition"],
 condAdd:["Bedingung hinzufügen","Add condition"],
 condStart:["Erster Tag","First day"],
 condEnd:["Letzter Tag","Last day"],
 condBadDate:["Wähle einen gültigen Datumsbereich.","Select a valid date range."],
 condDays:["Starttage","Start days"],
 condEqual:["Beginn und Ende des Zeitfensters müssen sich unterscheiden.","Start and end of the window must differ."],
 condNoDay:["Wähle mindestens einen Starttag.","Select at least one start day."],
 condBadNumber:["Gib einen gültigen Zahlenwert für die Bedingung ein.","Enter a valid number for the condition."],
 condMeanWindow:["Mittelungsfenster","Averaging window"],
 condTrendWindow:["Trendfenster","Trend window"],
 condMinute:["1 Minute","1 minute"],
 condFive:["5 Minuten","5 minutes"],
 condQuarter:["15 Minuten","15 minutes"],
 condMeanLimit:["Grenzwert für das Zeitmittel","Time average threshold"],
 condTrendLimit:["Grenze in Messeinheiten pro Minute","Threshold in measurement units per minute"],
 condLower:["Untergrenze","Lower bound"],
 condUpper:["Obergrenze","Upper bound"],
 condOrder:["Die Untergrenze muss kleiner oder gleich der Obergrenze sein.","The lower bound must not exceed the upper bound."],
 condCompare:["Vergleichen mit","Compare with"],
 condNumber:["Zahl","Number"],
 condSignal:["Anderer Messwert","Another reading"],
 condHistoric:["Früherer Messwert","Earlier reading"],
 condTarget:["Sollwert einer Regel","Rule target"],
 condValue:["Vergleichswert","Comparison value"],
 condFilter:["Messwert für den Vergleich","Reading for comparison"],
 condRaw:["Aktueller Rohwert","Current raw reading"],
 condThree:["Median aus 3 Messpunkten","Median of 3 samples"],
 condFivePoints:["Median aus 5 Messpunkten","Median of 5 samples"],
 condRule:["Regel mit Sollwert","Rule with target"],
 condOther:["Zweiter Messwert","Second reading"],
 condLag:["Minuten zurück","Minutes ago"],
 condTargetOffset:["Offset zum Sollwert","Target offset"],
 condSignalOffset:["Offset zum zweiten Messwert","Second reading offset"],
 condMissing:["Wähle eine weitere Regel mit derselben Messgröße.","Select another rule with the same quantity."],
 condLimit:["Die Bedingung darf höchstens {n} Elemente enthalten.","Use at most {n} condition elements."],
 condDaily:["Täglich","Daily"],
 condNext:["am Folgetag","next day"],
 condDates:["Vom {from} bis {to}","From {from} to {to}"],
 condMedian:["Median aus {n} Messpunkten für {rule}","Median of {n} samples for {rule}"],
 condMean:["{value} über {n} min","{value} over {n} min"],
 condTrend:["{value} pro Minute über {n} min","{value} per minute over {n} min"],
 condBounds:["von {lo} bis {hi}","from {lo} to {hi}"],
 condRuleTarget:["Sollwert von {rule}","target of {rule}"],
 condAgo:["vor {n} min","{n} min ago"],
 condTrue:["Erfüllt","Met"],
 condFalse:["Nicht erfüllt","Not met"],
 condUnknown:["Unbekannt","Unknown"],
 rNoValue:["kein gültiger Wert","no valid reading"],
 rVirtual:["virtuell","virtual"],
 rDisconnected:["Nicht verbunden","Disconnected"],
 rSelect:["Bitte Messwert auswählen","Choose a reading"],
 rNone:["Noch keine Sensoren erkannt","No sensors detected yet"],
 rTitle:["Sensorregelung","Sensor control"],
 rHint:["Bis zu sechs Messwerte bestimmen die normale Leistung. Die gewählte Strategie kombiniert die Anforderungen. Grenzwerte lösen Warnungen und optional eine abweichende Leistung aus. Die oberste Grenzwertaktion hat Vorrang. Bei kurzen Aussetzern gilt der letzte gültige Wert. Ab 10 Sekunden folgen Warnung und Ersatzverhalten.","Up to six readings determine normal output. The selected policy combines their demands. Limits trigger a warning and optionally change output. The first limit action takes priority. Brief gaps use the last valid reading. After 10 seconds a warning and fallback apply."],
 rPolicy:["Normale Anforderungen kombinieren","Combine normal demands"],
 rLow:["Niedrigste Anforderung (einschließlich Aus)","Lowest demand (including off)"],
 rFirst:["Erste aktive Regel nach Priorität","First active rule by priority"],
 rOnly:["Nur eine aktive Regel (bei Konflikt 0 %)","Only one active rule (0% on conflict)"],
 rFallback:["Bei fehlendem Messwert: Leistung / %","Output on missing reading / %"],
 rSafety:["Bei fehlendem Sensor keine Bewässerung. Jede Anforderung löst nur einen begrenzten Impuls aus. Danach gilt die gespeicherte Mindestpause. Besteht die Anforderung weiterhin, folgt nach der Pause ein neuer Impuls.","No watering without a sensor. Each demand triggers one limited pulse followed by the saved cooldown. If demand persists, a new pulse follows after the cooldown."],
 rPulse:["Impuls / Sekunden","Pulse / seconds"],
 rWait:["Mindestpause nach Lauf / Minuten","Cooldown after run / minutes"],
 rSource:["Messwert / Sensor","Reading / sensor"],
 rPrimary:["Nur die gewählte Hauptquelle","Selected primary source only"],
 rSources:["Quellenrichtlinie","Source policy"],
 rQuorum:["Quorum {n}, max. Differenz {diff}","Quorum {n}, maximum difference {diff}"],
 rDirection:["Dieses Gerät soll den Messwert","This device should"],
 rDown:["Senken","Lower the reading"],
 rUp:["Erhöhen","Raise the reading"],
 rTarget:["Zielwert","Target"],
 rLimits:["Grenzwerte und Aktionen","Limits and actions"],
 rMinimum:["Minimum (optional)","Minimum (optional)"],
 rMaximum:["Maximum (optional)","Maximum (optional)"],
 rBelow:["Unter Minimum: Leistung / % (leer = nur Warnung)","Below minimum / % (blank for warning only)"],
 rAbove:["Über Maximum: Leistung / % (leer = nur Warnung)","Above maximum / % (blank for warning only)"],
 rBehavior:["Regelverhalten","Rule behavior"],
 rBand:["Regelbereich ab Zielwert","Control band from target"],
 rHys:["Hysterese","Hysteresis"],
 rDelay:["Verzögerung / Sekunden","Delay / seconds"],
 rModel:["Leistungsberechnung","Output calculation"],
 rProportion:["Proportional zum Sollwert","Proportional to target"],
 rCustom:["Eigene Kennlinie","Custom curve"],
 rCurve:["Kennlinie","Curve"],
 rCurveHelp:["Messwerte müssen aufsteigen. Die Leistung darf durchgehend steigen oder fallen. Außerhalb gilt der nächstgelegene Endwert. Grenzwertaktionen haben Vorrang.","Readings must increase. Output may rise or fall consistently. Outside the range the nearest endpoint applies. Limit actions take priority."],
 rDead:["Kennlinienhysterese in der Einheit des Messwerts","Curve hysteresis in measurement units"],
 rSlew:["Maximale Änderung in Prozentpunkten pro Sekunde","Maximum change in percentage points per second"],
 rOff:["0 deaktiviert die jeweilige Begrenzung.","0 disables the respective limit."],
 rPoint:["Stützpunkt {n}","Point {n}"],
 rReading:["Messwert","Reading"],
 rRemovePoint:["Stützpunkt entfernen","Remove point"],
 rAddPoint:["Stützpunkt hinzufügen","Add point"],
 rRaise:["Höher priorisieren","Move up"],
 rLower:["Niedriger priorisieren","Move down"],
 rRemove:["Regel entfernen","Remove rule"],
 rPriority:["Priorität {n}","Priority {n}"],
 rAdd:["Messwert hinzufügen","Add reading"],
 rInvalidFallback:["Ersatzleistung passt nicht zum Ausgang.","Fallback output does not match this port."],
 rInvalidReading:["Bitte einen erkannten Messwert auswählen.","Select a detected reading."],
 rInvalidTarget:["Zielwert oder Regelverhalten ungültig.","Invalid target or rule behavior."],
 rInvalidLimit:["Ungültiger Grenzwert.","Invalid limit."],
 rInvalidRange:["Minimum muss unter und Maximum über dem Zielwert liegen.","Minimum must be below and maximum above the target."],
 rInvalidAction:["Grenzwertaktion passt nicht zum Gerät. Schaltausgänge und Impulse unterstützen 0 oder 100 %.","Limit action does not match this device. Switches and pulses support 0 or 100%."],
 rInvalidPoint:["Gib für jeden Stützpunkt einen Messwert und eine ganze Leistung von 0 bis 100 % ein.","Enter a reading and an integer output from 0 to 100% for each point."],
 rInvalidCurve:["Die Messwerte der Kennlinie müssen aufsteigen. Die Leistung muss durchgehend steigen oder fallen.","Curve readings must increase. Output must consistently rise or fall."],
 rInvalidCurveLimits:["Die Hysterese darf die Kennlinienspanne nicht überschreiten. Die Änderungsgrenze liegt zwischen 0 und 100 Prozentpunkten pro Sekunde.","Hysteresis must fit within the curve span. The rate limit is 0 to 100 percentage points per second."],
 rInvalidSource:["Quellenrichtlinie erneut am aktuellen Core auswählen.","Select the source policy again on the current Core."],
 rInvalidPolicy:["Bitte zuerst die zugewiesene Quellenrichtlinie entfernen.","Remove the assigned source policy first."],
 rInvalidEmpty:["Bitte mindestens einen Messwert für die Sensorregelung hinzufügen.","Add at least one reading for sensor control."],
 rInvalidOrder:["Die gespeicherte Bedingung verwendet die Reihenfolge der Messwerte. Entferne zuerst die Bedingung im letzten Schritt und speichere.","The saved condition depends on reading order. Remove the condition in the last step and save first."],
 wPickMode:['Betriebsart wählen','Choose operating mode'],
 wModePrompt:['Wähle Manuell, Zeitplan oder Sensorregelung.','Choose manual, schedule or sensor control.'],
 wConfirmed:['Änderungen gespeichert','Changes saved'],
 wComplete:['{device} eingerichtet','{device} set up'],
 wStillPaused:['Ausgänge bleiben pausiert','Outputs remain paused'],
 wAnother:['Weiteres Gerät hinzufügen','Add another device'],
 wTask:['Was möchtest du anschliessen?','What would you like to connect?'],
 wVoltage:['Welche Spannung steht auf dem Gerät?','What voltage is marked on the device?'],
 wPumpVoltage:['Welche Spannung steht auf deiner Pumpe?','What voltage is marked on your pump?'],
 wControlType:['Wie wird das Gerät gesteuert?','How is the device controlled?'],
 w5V:['5 V','5 V'],w12V:['12 V','12 V'],wUnknown:['Weiss ich nicht','I’m not sure'],
 wSwitched:['Ein/Aus über 5 V oder 12 V','On/off via 5 V or 12 V'],
 wAnalog:['0–10 V · separate Stromversorgung','0–10 V · separate power supply'],
 wPwmControl:['PWM-Lüfteranschluss','PWM fan port'],
 wCheckVoltage:['Prüfe die Gleichspannung auf dem Typenschild oder im Datenblatt. Ohne eindeutige Angabe bitte nicht anschliessen.','Check the DC voltage on the label or data sheet. Leave the device disconnected until you know the voltage.'],
 wCheckControl:['Prüfe den Steuereingang und die Versorgung im Datenblatt. Bei unklarer Steuerart bitte nicht anschliessen.','Check the control input and power supply in the data sheet. Leave the device disconnected until the control type is clear.'],
 wChange:['Auswahl ändern','Change selection'],
 wPowerUsed:['{port} versorgt bereits „{name}“.','{port} already powers “{name}”.'],
 wUsed:['{port} ist durch „{name}“ belegt.','{port} is in use by “{name}”.'],
 wUnavailable:['{port} ist nicht verfügbar. Prüfe den Anschlussplan.','{port} is unavailable. Check the port map.'],
 wNoMatch:['Kein passender Anschluss frei.','No matching port is free.'],
 wElectrical:['Die Auswahl prüft nur den Anschlusstyp. Prüfe Strombedarf, Spannung und Verdrahtung vor dem Anschluss.','Only the port type is matched. Verify current draw, voltage and wiring before connecting.'],
 wPort:["Anschluss wählen","Choose port"],
 wIdentity:["Gerät benennen","Name device"],
 wMode:["Steuerung wählen","Choose control mode"],
 wDetails:["Steuerung einstellen","Configure controls"],
 wReview:["Prüfen und speichern","Review and save"],
 wEdit:["Gerät bearbeiten","Edit device"],
 wAdd:["Gerät hinzufügen","Add device"],
 wStep:["Schritt {n}","Step {n}"],
 wSteps:["Schritt {n} von {total}","Step {n} of {total}"],
 wFanPort:["Versorgung und Drehzahlsteuerung","Power and speed control"],
 wSupply:["Geschaltete {v}-V-Versorgung","Switched {v} V supply"],
 wSignal:["Steuersignal · Gerät separat versorgt","Control signal · separate device supply"],
 wNone:["Keine freien Anschlüsse verfügbar.","No free ports available."],
 wExisting:["Die vorhandene Belegung verwendet zusätzlich {port}. Neue Geräte werden mit einem Anschluss eingerichtet.","The current assignment also uses {port}. New devices use a single port."],
 wNext:["Weiter","Next"],
 wPause:["Die Ausgänge bleiben nach dem Speichern pausiert.","Outputs will remain paused after saving."],
 wWillPause:["Beim Speichern werden alle Ausgänge pausiert. Danach kannst du den Betrieb separat freigeben.","Saving will pause all outputs. Resume operation separately afterwards."],
 wRemoved:["{name} wird aus der Belegung entfernt.","{name} will be removed from the assignments."],
 wPortName:["Anschluss","Port"],
 wType:["Gerätetyp","Device type"],
 wFan:["PWM-Lüfter","PWM fan"],
 wSchedule:["Zeitplan","Schedule"],
 wBelow:["Unterhalb des Zielwerts","Below target"],
 wAbove:["Oberhalb des Zielwerts","Above target"],
 wTarget:["Ziel","Target"],
 wPoints:["Kennlinienpunkte","curve points"],
 wRule:["Regel","Rule"],
 ruleSimulation:['Simulation · Regel {n} würde bei {value} ({signal}) {level} anfordern','Simulation · Rule {n} would request {level} at {value} ({signal})'],
 ruleLowerTarget:['Unterhalb des Ziels für {signal} {effect}','When {signal} is below target, {effect}'],
 ruleHigherTarget:['Oberhalb des Ziels für {signal} {effect}','When {signal} is above target, {effect}'],
 ruleVariable:['steigt die Anforderung mit der Abweichung.','demand increases with the deviation.'],
 ruleCurveDemand:['Die Kennlinie für {signal} bestimmt die Anforderung.','The curve for {signal} determines demand.'],
 ruleContribution:['Regel {n} · {signal} {value} → fordert {level} an','Rule {n} · {signal} {value} → requests {level}'],
 rulePrevious:['zuvor Regel {n}','previously rule {n}'],
 ruleUnknown:['Entscheidende Regel unbekannt','Deciding rule unknown'],
 savedRules:['Gespeicherte Regeln','Saved rules'],
 ruleSpread:['Maximale Abweichung','Maximum spread'],
 ruleBelowValue:['Bei {signal} unter {value} {outcome}','When {signal} is below {value}, {outcome}'],
 ruleAboveValue:['Bei {signal} über {value} {outcome}','When {signal} is above {value}, {outcome}'],
 rulePulse:['einen begrenzten Impuls','a limited pulse'],
 ruleNoPulse:['keinen Impuls','no pulse'],
 ruleBelow:['Unter {value} {signal} {outcome}','Below {value} {signal}, {outcome}'],
 ruleAbove:['Über {value} {signal} {outcome}','Above {value} {signal}, {outcome}'],
 ruleRequest:['fordert diese Regel {level} an.','this rule requests {level}.'],
 ruleWarning:['warnt diese Regel ohne eigene Grenzwertaktion.','this rule issues a warning without a separate limit action.'],
 ruleDelay:['Verzögerung {time}','Delay {time}'],
 wDemand:["Normale Anforderungen","Normal demands"],
 wHigh:["Höchste Anforderung","Highest demand"],
 wLow:["Niedrigste Anforderung","Lowest demand"],
 wPriority:["Erste aktive Regel","First active rule"],
 wExclusive:["Nur eine aktive Regel","Only one active rule"],
 wMissing:["Bei Sensorausfall","On sensor loss"],
 wNoPulse:["Kein Impuls","No pulse"],
 wClock:["Bei Uhrausfall","On clock loss"],
 wContinue:["Sensorregelung fortsetzen","Continue sensor control"],
 wStop:["Automatik anhalten","Stop automatic control"],
 wControl:["Steuerung","Control"],
 wMax:["Maximale Laufzeit","Maximum run time"],
 wDaily:["Tageslimit (UTC)","Daily limit (UTC)"],
 wInvalid:["Wähle einen Gerätetyp und gib einen gültigen Namen ein.","Choose a device type and enter a valid name."],
 edPauseFailed:['Pause nicht bestätigt. Belegung wurde nicht gesendet.','Pause not confirmed. Assignments were not sent.'],
 editGoto:["Gehe zu Anschluss","Go to port"],
 editAll:["Alle Anschlüsse","All ports"],
 editHeading:["Belegung bearbeiten","Edit assignments"],
 editSave:["Pausiert speichern","Save in Pause"],
 editDiscard:["Entwurf verwerfen / neu laden","Discard draft / reload"],
 editAnalog:["0–10 V liefert das Steuersignal. Das Gerät wird separat versorgt.","0–10 V provides the control signal. The device needs a separate power supply."],
 editCancel:["Abbrechen","Cancel"],
 editBack:["Zurück","Back"],
 editRemove:["Gerät entfernen","Remove device"],
 editClose:["Anschlussbearbeitung schließen","Close port editor"],
 edOther:["Belegung wurde anderweitig geändert. Entwurf verwerfen / neu laden, bevor du speicherst.","Assignments or controller session changed. Discard the draft and reload before saving."],
 edConflict:["Belegung wurde auf dem Core geändert. Brich den Entwurf ab und beginne erneut.","Assignments or controller session changed. Cancel this draft and start again."],
 edDraft:["Änderungen noch nicht gespeichert. Mit „Speichern“ übernehmen.","Unsaved changes. Use Save in Pause to apply."],
 edPause:["Speichern pausiert alle Ausgänge. Starte den Betrieb anschließend bei Bedarf wieder.","Saving pauses all outputs. Resume operation separately when ready."],
 edFanRole:["Lüfterfunktion","Fan role"],
 edCirculation:["Umluft","Circulation"],
 edIntake:["Zuluft","Intake"],
 edExhaust:["Abluft","Exhaust"],
 edMode:["Betriebsart","Operating mode"],
 edManual:["Manuell","Manual"],
 edScheduled:["Zeitgesteuert","Scheduled"],
 edAutomatic:["Sensorgesteuert","Sensor control"],
 edManualHelp:["Über die Gerätekarte bedienen.","Control from the device card."],
 edScheduledHelp:["Nach Uhrzeit oder in einem wiederkehrenden Intervall steuern.","Use daily windows or a repeating interval."],
 edAutomaticHelp:["Auf eine ausgewählte Messgröße reagieren.","Respond to a selected measurement."],
 edClock:["Bei Uhrausfall weiter regeln","Continue control on clock loss"],
 edClockHelp:["Wirkt nach Freigabe mit gültiger Uhr. Bei fehlenden Messwerten gilt die eingestellte Ersatzleistung.","Applies after release with a valid clock. Missing measurements use the configured fallback."],
 edChoose:["Bitte Gerätetyp auswählen","Select a device type"],
 edType:["Angeschlossenes Gerät","Connected device"],
 edName:["Name (frei wählbar)","Device name"],
 edLedPwm:["12-V-LED (PWM-tauglich)","12 V LED (PWM-rated)"],
 edLedHelp:["Nur für ausdrücklich PWM-taugliche 12-V-LEDs. Nach einer Sperre Helligkeit neu setzen.","Only for 12 V LEDs rated for PWM. Set brightness again after a lockout."],
 edLight:["Licht","Light"],
 edDim:["Licht (dimmbar)","Light (dimmable)"],
 edPump:["Pumpe","Pump"],
 edValve:["Ventil (Impuls)","Valve (pulse)"],
 edFan:["Lüfter","Fan"],
 edAnalogFan:["Lüfter (0–10 V)","Fan (0–10 V)"],
 edSwitch:["Schalter","Switch"],
 edOutput:["Ausgang","Output"],
 edFixed:["feste Versorgungsspannung","fixed supply voltage"],
 edControl:["Steuersignal, externe Versorgung","control signal, external supply"],
 edPwm:["PWM-Lüfter · Anschluss {n}","PWM fan · Port {n}"],
 edTacho:["Fester Lüfteranschluss mit Drehzahlrückmeldung","Fixed fan port with speed feedback"],
 edOwner:["Teil der vorhandenen Belegung für {name}.","Part of the existing assignment for {name}."],
 edMissing:["Bitte für {port} einen Gerätetyp auswählen.","Choose a device type for {port}."],
 edInvalid:["Bitte einen gültigen, kürzeren Gerätenamen eingeben.","Enter a valid, shorter device name."],
 edInvalidFan:["Lüftername ist ungültig.","Invalid fan name."],
 edCalendar:["Bei einer Zeit- oder Datumsbedingung muss „Bei Uhrausfall weiter regeln“ deaktiviert sein.","Disable “Continue control on clock loss” for time or date conditions."],
 edSize:["Konfiguration zu groß. Bitte weniger Regeln oder Zeiten verwenden.","Configuration too large. Use fewer rules or times."],
 edProtect:["Gerätetyp auswählen, um Schutzfunktionen und Grenzen zu sehen.","Select a device type to see protections and limits."],
 edHas:["Vorhanden: Ausgangssperre, Setup-/Update-Sperre und exklusive Belegung.","Available: output lock, setup and update interlock, exclusive assignment."],
 edCutoff:["Zeitabschaltung, höchstens {max} s pro Impuls. Letzte 16 Ereignisse gegen Wiederholung gespeichert.","Timed cutoff, maximum {max} s per pulse. The last 16 events are stored to prevent repetition."],
 edBoot:["Startsperre nach Neustart: {time} min.","Startup lock after reboot: {time} min."],
 edAbsent:["Nicht vorhanden: {items}. Physische Abnahme offen.","Unavailable: {items}. Physical qualification pending."],
 edCurrent:["Stromüberwachung","current monitoring"],
 edHeat:["Übertemperaturüberwachung","overtemperature monitoring"],
 edDry:["Trockenlauferkennung","dry run detection"],
 edFlow:["Durchflussmessung","flow measurement"],
 edLevel:["Wasserstandserkennung","water level detection"],
 edRpm:["Drehzahlrückmeldung","speed feedback"],
 edConfirmed:["Belegung vom Core bestätigt. Die Ausgänge bleiben pausiert.","Assignments confirmed by the Core. Outputs remain paused."],
 edUnconfirmed:["Keine neue Belegung bestätigt. Entwurf bleibt erhalten. Prüfe ihn vor einem neuen Versuch.","No new assignment confirmed. Review your retained draft before retrying."],
 edUnknown:["Neustart während des Speicherns. Belegung erneut prüfen.","Controller restarted during save. Check the assignments again."],
 schedTitle:["Täglicher Ablauf","Daily schedule"],
 schedUse:["Zeitplan verwenden","Use schedule"],
 schedPattern:["Zeitsteuerung","Timing"],
 schedWindows:["Tägliche Zeiten","Daily windows"],
 schedInterval:["Wiederkehrendes Intervall","Repeating interval"],
 schedEvery:["Alle / Minuten","Every / minutes"],
 schedAnchor:["Täglicher Beginn","Daily start"],
 schedSeconds:["Laufzeit / Sekunden","Run time / seconds"],
 schedMinutes:["Laufzeit / Minuten","Run time / minutes"],
 schedPower:["Leistung / %","Output / %"],
 schedCatch:["Verpasster Bewässerungstermin","Missed watering time"],
 schedSkip:["Nicht nachholen","Skip missed watering"],
 schedDelay:["Einmal bis {minutes} Minuten später","Once up to {minutes} minutes later"],
 schedOne:["Einmal bis 1 Minute später","Once up to 1 minute later"],
 schedStart:["Von","From"],
 schedEnd:["Bis","Until"],
 schedDuration:["Dauer / Sekunden","Duration / seconds"],
 schedAddPulse:["Bewässerungszeit hinzufügen","Add watering time"],
 schedAdd:["Zeitfenster hinzufügen","Add time window"],
 schedPulseHint:["Ortszeit des Controllers. Der Core holt höchstens den letzten verpassten Termin nach. Ein bereits gestarteter Impuls wird nie wiederholt. Pumpen bleiben nach dem Neustart 10 Minuten gesperrt.","Controller local time. The Core can catch up only the last missed watering. A pulse that already started is never repeated. Pumps remain locked for 10 minutes after restart."],
 schedHint:["Ortszeit des Controllers. Zwischen den Zeitfenstern bleibt der Ausgang aus. Zeitfenster können über Mitternacht laufen. 00:00 als Ende bedeutet Mitternacht.","Controller local time. The output stays off between windows. Windows can cross midnight. An end time of 00:00 means midnight."],
 schedInvalidTime:["Bitte eine gültige Uhrzeit eingeben.","Enter a valid time."],
 schedBadEvery:["Intervall muss 1 bis 1440 Minuten betragen.","Use an interval of 1 to 1440 minutes."],
 schedBadPulse:["Impulsdauer außerhalb der Schutzgrenze. Nur ganze Millisekunden verwenden.","Pulse duration is out of range. Use whole milliseconds."],
 schedBadDuration:["Intervall-Laufzeit oder Leistung ungültig.","Invalid interval duration or output."],
 schedEmpty:["Bitte mindestens eine Zeit hinzufügen.","Add at least one time."],
 schedDuplicate:["Diese Bewässerungszeit ist doppelt.","Duplicate watering time."],
 schedBadWindow:["Zeitfenster oder Leistung ungültig.","Invalid time window or output."],
 schedOverlap:["Zeitfenster dürfen sich nicht überschneiden.","Time windows must not overlap."],
 schedBadDelay:["Nachholzeit muss zwischen 0 und 60 Minuten liegen.","Catch-up time must be between 0 and 60 minutes."],
 schedMax:["Maximale Laufzeit / Sekunden","Maximum run time / seconds"],
 schedBudget:["Tageslimit / Sekunden (UTC, optional)","Daily limit / seconds (UTC, optional)"],
 schedDailyLimit:["Tageslimit muss zwischen 0,001 und 86400 Sekunden liegen.","Daily limit must be between 0.001 and 86400 seconds."],
 schedMaxError:["Maximale Laufzeit liegt außerhalb der Schutzgrenze.","Maximum run time is outside the safety limit."],
 schedExcess:["Impuls überschreitet die maximale Laufzeit.","Pulse exceeds the maximum run time."],
 schedPulseError:["Impulsdauer oder Mindestpause ungültig.","Invalid pulse duration or cooldown."],
 catLoad:["Profilbibliothek laden","Load profile library"],
 catChoose:["Profil","Profile"],
 catCheck:["Ausgewähltes Profil prüfen","Review selected profile"],
 catLoading:["Profilbibliothek wird geladen …","Loading profile library …"],
 catFailed:["Profilbibliothek nicht verfügbar. Du kannst weiterhin eine Profildatei auswählen.","Profile library unavailable. You can still select a profile file."],
 pfOffline:["Verbinde dich mit dem Core, um Rollen zu prüfen.","Connect to the Core to review roles."],
 pfChecking:["Profilrollen werden geprüft …","Checking profile roles …"],
 pfLarge:["Profildatei ist zu groß (maximal 12 KiB).","Profile file exceeds 12 KiB."],
 pfEncoding:["Speichere die Profildatei als gültiges UTF-8 ohne BOM.","Save the profile as valid UTF-8 without a BOM."],
 pfFormat:["Wähle eine portable GROVA-Profildatei mit Schema 1 oder 2.","Choose a portable GROVA profile file with schema 1 or 2."],
 pfFirmware:["Firmware inkompatibel oder Voraussetzung nicht prüfbar.","Firmware is incompatible or its version could not be verified."],
 pfInvalid:["Rollen konnten nicht geprüft werden.","Unable to verify profile roles."],
 pfStale:["Der Gerätestand hat sich geändert. Wähle die Datei erneut.","Device state changed. Select the file again."],
 pfFailed:["Profil nicht geladen. {reason}","Profile not loaded. {reason}"],
 pfShow:["einblenden","show"],
 pfHide:["ausblenden","hide"],
 pfView:["Profilansicht in diesem Browser übernehmen","Apply profile view in this browser"],
 pfTooMany:["Das Layout überschreitet die Kartengrenzen.","This layout exceeds the card limits."],
 pfApplied:["Profilansicht in diesem Browser gespeichert.","Profile view saved in this browser."],
 pfSession:["Profilansicht gilt für diese Sitzung.","Profile view applies to this session."],
 pfSensors:["Sensorrollen","Sensor roles"],
 pfDevices:["Geräterollen","Device roles"],
 pfRequired:["Pflicht","Required"],
 pfSelect:["Auswählen","Select"],
 pfNone:["Keine passenden Kandidaten","No matching candidates"],
 pfOk:["Aktuell","Current"],
 pfValidate:["Änderungen prüfen","Review changes"],
 pfValidating:["Lokale Regeln werden geprüft …","Checking local rules …"],
 pfBadReview:["Änderungen konnten nicht geprüft werden.","Unable to verify changes."],
 pfEditing:["Schließe die laufende Bearbeitung der Gerätekonfiguration zuerst ab.","Finish editing the device configuration first."],
 pfCheckingBackup:["Profil und Sicherung werden geprüft …","Checking profile and backup …"],
 pfReviewChanged:["Die Vorschau ist nicht mehr aktuell. Prüfe die Änderungen erneut.","Preview is out of date. Review the changes again."],
 pfBackupFailed:["Die aktuelle Gerätekonfiguration konnte nicht gesichert werden.","Could not back up the current device configuration."],
 pfStateChanged:["Der Gerätestand hat sich geändert. Prüfe die Änderungen erneut.","Device state changed. Review the changes again."],
 pfSuccess:["Profil übernommen. Prüfe die Geräte und wähle „Betrieb fortsetzen“, wenn du bereit bist.","Profile applied. Check the devices and select “Resume operation” when ready."],
 pfReply:["Antwort fehlt. Gerätestand wird neu abgefragt.","No reply. Checking the device state again."],
 pfOther:["Ein anderer Core antwortet. Der Importstatus ist unbekannt.","A different Core replied. Import status unknown."],
 pfUnchanged:["Unveränderte Geräterevision {revision}. Prüfe die Änderungen vor einem neuen Versuch.","Device revision {revision} unchanged. Review the changes before retrying."],
 pfChanged:["Neue Geräterevision {revision}. Prüfe die gespeicherten Geräte und Regeln, bevor du den Betrieb fortsetzt.","New device revision {revision}. Check saved devices and rules before resuming operation."],
 pfMissing:["{count} Pflichtrollen ohne passenden Kandidaten.","Required roles without a match: {count}."],
 pfOpen:["{count} Pflichtrollen warten auf Zuordnung.","Required roles to assign: {count}."],
 pfDuplicate:["Ein Gerät kann nur einer Profilrolle zugeordnet werden.","Each device can have only one profile role."],
 pfReady:["Alle Pflichtrollen zugeordnet. Prüfe jetzt die geplanten Änderungen.","All required roles assigned. Review the planned changes."],
 pfChanges:["Geplante Änderungen","Planned changes"],
 pfRules:["{count} Sensorregeln","Sensor rules: {count}"],
 pfTarget:["Sollwert","Target"],
 pfRaise:["erhöhen","raise"],
 pfLower:["senken","lower"],
 pfFallback:["Bei fehlendem Messwert: {value}","If a reading is missing: {value}"],
 pfNotice:["Beim Übernehmen lädt der Browser eine Sicherung herunter. Alle Ausgänge werden pausiert. Gib den Betrieb anschließend separat frei.","Applying downloads a backup and pauses all outputs. Resume operation separately."],
 pfBackup:["Aktuelle Konfiguration sichern","Back up current configuration"],
 pfApply:["Pausiert übernehmen","Apply and pause"],
 pfRejected:["Profil konnte nicht gespeichert werden.","Could not save the profile."],
 phaseHeading:["Phasenzeit auf dem Core","Phase timer on the Core"],
 phaseHelp:["Nur die freigegebene Betriebszeit zählt. Vor einem Neustart in Pause speichern.\nDie Phasen schalten keine Geräte. Ein Wechsel beginnt bei null.","Only released operating time counts. Save in Pause before a restart. Phases do not switch devices. Each phase starts at zero."],
 phaseArm:["Zeitmessung für die nächste Freigabe aktivieren","Enable timing for the next release"],
 phaseSave:["Stand speichern","Save progress"],
 phaseNext:["Nächste Phase","Next phase"],
 phaseClear:["Phasenplan entfernen","Remove phase plan"],
 phaseInvalid:["Phasendaten nicht lesbar. Stand der Zeitmessung unbekannt.","Phase data unavailable. Timing status unknown."],
 phaseDisarmed:["Nach Neustart inaktiv","Inactive after restart"],
 phaseCounting:["Zeitmessung läuft","Timer running"],
 phaseWaiting:["Wartet auf Freigabe","Waiting for release"],
 phaseProgress:["{active} s aktiv, mindestens {minimum} s · {saved} s gespeichert","{active} s active, minimum {minimum} s · {saved} s saved"],
 phaseFollowing:["Danach {next}","Next up {next}"],
 phaseFinal:["Letzte Phase","Last phase"],
 phaseInstallAsk:["Nur den Phasenplan speichern und ab der nächsten Freigabe Zeit zählen?","Save only the phase plan and start counting at the next release?"],
 phaseSaveAsk:["Aktive Zeit der aktuellen Phase speichern?","Save active time for the current phase?"],
 phaseArmAsk:["Zeitmessung ab der nächsten Freigabe fortsetzen?","Resume timing at the next release?"],
 phaseNextAsk:["Zu {next} wechseln und die Zeit bei null beginnen?","Switch to {next} and start timing from zero?"],
 phaseClearAsk:["Phasenplan und Fortschritt auf diesem Core löschen?","Delete the phase plan and progress on this Core?"],
 phasePaused:["Die Ausgänge bleiben in Pause.","Outputs will remain paused."],
 phasePlan:["Phasenplan für das lokale Zyklusjournal","Phase plan for the local cycle log"],
 phaseEntry:["{id} · mindestens {min} s aktive Zeit","{id} · at least {min} s active time"],
 phaseInstall:["Nur Phasenplan auf dem Core speichern","Save only the phase plan on the Core"],
 stepHelp:["Für die nächste Einstellungsdatei aus dem geprüften Wiederherstellungsplan. Geräte, Messquellen und Layout haben eigene Importe.","Select the next settings file from the verified restore plan. Devices, measurement sources and layout have separate imports."],
 stepFile:["Einstellungsdatei aus dem Plan","Settings file from the plan"],
 stepApply:["Einstellung in Pause übernehmen","Apply setting in Pause"],
 displayOrientation:["Ausrichtung","Orientation"],
 displayOffset:["Zeilenoffset","Row offset"],
 displaySave:["Display speichern","Save display"],
 brokerSetup:["MQTT-Verbindung","MQTT connection"],
 brokerUser:["Benutzer","Username"],
 brokerPass:["Passwort","Password"],
 brokerPem:["Öffentliches CA-Zertifikat (PEM)","Public CA certificate (PEM)"],
 brokerSave:["MQTT speichern","Save MQTT settings"],
 brokerHelp:["Optional. Passwort beim Speichern erneut eingeben. Leerer Broker deaktiviert MQTT.","Optional. Enter the password again when saving. Leave the broker blank to disable MQTT."],
 bindings:["Externe MQTT-Messwerte","External MQTT readings"],
 bindingId:["Eingangskennung","Input ID"],
 bindingSignal:["Messgröße","Measurement"],
 bindingTemp:["Temperatur (°C)","Temperature (°C)"],
 bindingHumidity:["Luftfeuchtigkeit (%)","Relative humidity (%)"],
 bindingPressure:["Luftdruck (hPa)","Air pressure (hPa)"],
 bindingLux:["Beleuchtungsstärke (lx)","Illuminance (lx)"],
 bindingAdd:["Eingang hinzufügen","Add input"],
 bindingBackup:["Zuweisungen sichern","Back up assignments"],
 bindingFile:["Zuweisungen aus Sicherung prüfen","Review assignments from backup"],
 bindingApply:["Geprüfte Zuweisungen in Pause übernehmen","Apply reviewed assignments in Pause"],
 brokerTls:["TLS mit privater CA","TLS with private CA"],
 brokerReuse:["Bei der ersten TLS-Einrichtung erforderlich. Leer lassen, um die gespeicherte CA weiterzuverwenden.","Required for initial TLS setup. Leave blank to keep the saved CA."],
 brokerAddress:["IP-Adresse oder Hostname","IP address or hostname"],
 brokerInvalidCa:["Ein einzelnes öffentliches CA-Zertifikat im PEM-Format einfügen.","Enter a single public CA certificate in PEM format."],
 bindingChanged:["Controller oder Zuweisungen haben sich geändert. Datei erneut prüfen.","Controller or assignments changed. Review the file again."],
 bindingMissing:["Aktuelle Zuweisungen fehlen.","Current assignments unavailable."],
 bindingInvalid:["Ungültige Eingangszuweisungen.","Invalid input assignments."],
 bindingSize:["Datei größer als 2 KiB.","File exceeds 2 KiB."],
 bindingFormat:["Dateiformat oder Controllerkennung passt nicht.","File format or controller ID does not match."],
 bindingSame:["Die Zuweisungen stimmen bereits überein.","The assignments already match."],
 bindingNone:["keine","none"],
 bindingReview:["Aktuell: {current}. Nach Übernahme: {next}.","Current: {current}. After restore: {next}."],
 bindingAffected:["Betroffene Zuweisungen","Affected assignments"],
 bindingFixed:["Feste Klimaquellen","Fixed climate sources"],
 bindingTiming:["Die MQTT-Messzeit ist nur sekundengenau. Klimaberechnungen mit diesem Eingang benötigen einen genauen Messzeitpunkt und bleiben ohne Wert.","MQTT readings have one-second resolution. Climate calculations using this input need an exact sample time and remain unavailable."],
 bindingLimit:["Bis zu vier Eingänge mit verschiedenen Kennungen sind möglich.","Use up to four inputs with unique IDs."],
 bindingUnavailable:["kein gültiger Messwert","no valid reading"],
 stepTargets:["Klimaziele","Climate targets"],
 stepSources:["Klimaquellen","Climate sources"],
 stepZone:["Zeitzone","Time zone"],
 stepRtc:["RTC-Kalender","RTC calendar"],
 stepPrefix:["OTA-Name beim nächsten Start","OTA name at next boot"],
 stepDisplay:["Display","Display"],
 stepHistory:["Speicherdauer","Retention period"],
 stepChanged:["Stand geändert. Wiederherstellungsplan erneut prüfen.","State changed. Review the restore plan again."],
 stepReview:["{name} · aktuell {current} · geplant {next}","{name} · current {current} · planned {next}"],
 stepLoss:["Abgewählte Verläufe gehen verloren.","Deselected history will be lost."],
 stepInvalid:["Datei oder aktueller Stand passt nicht. Plan erneut prüfen.","File or current state does not match. Review the plan again."],
 stepConfirm:["Nur diese Einstellung speichern?","Save only this setting?"],
 stepNext:["Vor einem weiteren Schritt den aktuellen Stand mit dem Plan vergleichen.","Compare the current state with the plan before the next step."],
 vName:["Name","Name"],
 vTemp:["Temperatur","Temperature"],
 vHumidity:["Luftfeuchtigkeit","Humidity"],
 vSurface:["Temperatur am Messpunkt","Temperature at the measuring point"],
 vDew:["Taupunkt von","Dew point from"],
 vCompare:["Mit welchem Klimasensor vergleichen?","Compare with which climate sensor?"],
 vHelp:["GROVA zieht die Temperatur und relative Luftfeuchtigkeit der Referenz von den Werten dieses Sensors ab.","GROVA subtracts the reference temperature and relative humidity from this sensor’s readings."],
 vDrying:["Trocknungspotenzial beim Lüften","Drying potential during ventilation"],
 vPressure:["Luftdruck für den Feuchtevergleich","Pressure for humidity comparison"],
 vOff:["Aus","Off"],
 vStandard:["Standarddruck (Schätzung)","Standard pressure (estimate)"],
 vMeasured:["Gemessener Luftdruck","Measured pressure"],
 vLocal:["Luftdruck am Messort","Pressure at the measuring point"],
 vRefPressure:["Luftdruck an der Referenz","Pressure at the reference"],
 vOutside:["Wähle die Außenluft als Referenz. Positive Werte bedeuten, dass sie weniger Wasser pro kg trockener Luft enthält.","Select outdoor air as the reference. Positive values mean it contains less water per kg of dry air."],
 vTwo:["Für den Vergleich müssen zwei CO₂-Sensoren erkannt sein.","Two CO₂ sensors must be detected for comparison."],
 vCO2:["CO₂-Vergleich","CO₂ comparison"],
 vCO2Local:["CO₂ am Messort","CO₂ at the measuring point"],
 vCO2Ref:["CO₂ an der Referenz","CO₂ at the reference"],
 vCO2Help:["Messort minus Referenz. Wähle zwei verschiedene CO₂-Sensoren.","Measuring point minus reference. Choose two different CO₂ sensors."],
 vLeaf:["Blatt-VPD\n","Leaf VPD"],
 vLeafMeasured:["Blatttemperatur gemessen","Measured leaf temperature"],
 vLeafEstimated:["Blatttemperatur geschätzt","Estimated leaf temperature"],
 vLeafSensor:["Temperatur am Blatt","Temperature at the leaf"],
 vLeafDelta:["Blatttemperatur-Offset","Leaf temperature offset"],
 vLeafAir:["Dampfdruck für Blatt-VPD","Vapor pressure for leaf VPD"],
 vLocalAir:["Dieser Klimasensor","This climate sensor"],
 vLeafOffset:["Abweichung zur Lufttemperatur in K","Difference from air temperature in K"],
 vPause:["Speichere die Pause erneut, bevor du virtuelle Sensoren speicherst oder entfernst.","Save Pause again before saving or removing virtual sensors."],
 vSave:["Speichern","Save"],
 vRemove:["Entfernen","Remove"],
 vCancel:["Abbrechen","Cancel"],
 vMargin:["Taupunktabstand berechnen","Calculate dew point margin"],
 vCompareCO2:["CO₂ vergleichen","Compare CO₂"],
 vRule:["Regel","Rule"],
 vDependent:["Virtuelle Sensoren","Virtual sensors"],
 vSavedRules:["Gespeicherte Regeln","Saved rules"],
 vRelease:["Entferne zuerst die Zuordnungen, um gesperrte Eingänge zu ändern oder den Sensor zu löschen.","Remove these assignments before changing locked inputs or deleting the sensor."],
 vStale:["Der Core oder die Sensorliste hat sich geändert. Entwurf abbrechen und den Sensor erneut öffnen.","The Core or sensor list changed. Cancel this draft and reopen the sensor."],
 vDifferent:["Bitte zwei verschiedene CO₂-Messquellen wählen.","Choose two different CO₂ sources."],
 vDewSource:["Taupunktquelle auswählen","Select dew point source"],
 vDewBlocked:["Zyklus oder mehr als drei Ebenen","Cycle or more than three levels"],
 restoreDewGraph:["Nicht geladen. Sensor-IDs, Taupunktquellen und Dampfdruckquellen prüfen. Nur eindeutige IDs und höchstens drei Ebenen ohne Zyklus sind zulässig.","Not loaded. Check sensor IDs, dew point sources and vapor pressure sources. Use unique IDs and up to three levels without cycles."],
 vNone:["Kein Vergleich","No comparison"],
 vNew:["Klimasensor hinzufügen","Add climate sensor"],
 vEdit:["Klimasensor bearbeiten","Edit climate sensor"],
 vDelete:["Virtuellen Klimasensor entfernen?","Remove virtual climate sensor?"],
 refPair:["Sensor und Messgröße","Sensor and quantity"],
 sensorBindingHeld:["Messwerte gesperrt","Readings blocked"],
 sensorBindingReview:["Sensorzuordnung prüfen","Review sensor assignment"],
 bindingError:["Zuordnung nicht lesbar. Messwerte gesperrt. Speicher prüfen.","Assignment unreadable. Readings blocked. Check storage."],
 bindingHeld:["Messwerte gesperrt. In Pause bestätigen.","Readings blocked. Confirm in Pause."],
 bindingApprove:["Sensortausch bestätigen","Confirm replacement"],
 bindingQuestion:["Diesen Sensor für alle Messgrößen und bestehenden Automationen am Anschluss verwenden? Prüfe die Kalibrierung separat.","Use this sensor for all readings and existing automations at this connector? Check calibration separately."],
 refEnter:["Gleichzeitiger Referenzwert in der gewählten Einheit","Simultaneous reference reading in the selected unit"],
 refCheck:["Abweichung prüfen","Check difference"],
 refRefresh:["Sensorliste aktualisieren","Refresh sensor list"],
 refRemember:["Referenz in diesem Browser merken","Remember reference in this browser"],
 refTest:["Wert mit gemerktem Offset prüfen","Check reading with saved offset"],
 refForget:["Gemerkte Referenz entfernen","Remove saved reference"],
 refDownload:["Referenzdatei herunterladen","Download reference file"],
 refUpload:["Referenzdatei für diesen Sensor prüfen","Check reference file for this sensor"],
 refOffsets:["Anzeigekorrekturen auf dem Core","Display corrections on the Core"],
 refHelp:["Nur hier für Temperatur und Feuchte. Regeln, Verlauf und MQTT behalten die Rohwerte. Der Core speichert bis zu acht Korrekturen. Änderungen erfordern Pause.","Only shown here for temperature and humidity. Rules, history and MQTT keep the raw values. The Core stores up to eight corrections. Pause operation to make changes."],
 refSaveOffset:["Gemerkten Offset auf dem Core speichern","Save remembered offset on the Core"],
 refReload:["Messwerte aktualisieren","Refresh readings"],
 refReset:["Unbestätigte Korrekturen zurücksetzen","Reset unconfirmed corrections"],
 refRaw:["Rohwert ","Raw value "],
 refCorrected:["korrigiert ","corrected "],
 refRange:["Korrektur außerhalb des Bereichs","Correction out of range"],
 refNone:["Kein passender Messwert","No matching reading"],
 refDrop:["Korrektur entfernen","Remove correction"],
 refUnconfirmed:["Einstellungen unbestätigt. Korrekturen sind deaktiviert.","Settings unconfirmed. Corrections are disabled."],
 refSavedCount:["Beim letzten Abruf gespeichert: {n} von 8","Saved at last refresh · {n} of 8"],
 refSavePrompt:["Anzeigekorrektur speichern? ","Save display correction? "],
 refDropPrompt:["Anzeigekorrektur entfernen? ","Remove display correction? "],
 refResetPrompt:["Alle unbestätigten Anzeigekorrekturen auf dem Core löschen?","Delete all unconfirmed display corrections on the Core?"],
 refSaved:["Referenz für diesen Sensor im Browser gespeichert.","Reference for this sensor saved in the browser."],
 refFailed:["Referenz konnte im Browser nicht gespeichert werden.","Could not save the reference in the browser."],
 refFileSize:["Referenzdatei muss zwischen 1 und 2048 Byte enthalten.","Reference file must contain 1 to 2,048 bytes."],
 refFileFields:["Referenzdatei enthält ungültige Felder oder Messwerte.","Reference file contains invalid fields or readings."],
 refOther:["Referenz gehört zu einem anderen Core, Sensor oder Messkanal.","Reference belongs to another Core, sensor or channel."],
 refChanged:["Sensor oder Core hat gewechselt. Sensorliste aktualisieren.","Sensor or Core changed. Refresh the sensor list."],
 refFileOk:["Referenzdatei geprüft · Rohwert {raw} · Referenz {reading} · Zum Übernehmen im Browser merken.","Reference file checked · Raw value {raw} · Reference {reading} · Save in the browser to apply."],
 refFileBad:["Ungültige Referenzdatei.","Invalid reference file."],
 refEmpty:["Kein Sensor mit Referenzmesswerten erkannt.","No sensors with reference readings found."],
 refRemoved:["Referenz entfernt.","Reference removed."],
 refRemoveFailed:["Referenz konnte nicht entfernt werden.","Could not remove the reference."],
 refMissing:["Sensorliste nicht verfügbar.","Sensor list unavailable."],
 refNoOffsets:["Anzeigekorrekturen nicht verfügbar.","Display corrections unavailable."],
 refLimits:["Referenzwert außerhalb des Sensorbereichs.","Reference outside the sensor range."],
 refRawLimits:["Rohwert außerhalb des Sensorbereichs.","Raw value outside the sensor range."],
 refExpired:["Kein frischer Rohwert für den Vergleich.","No fresh raw value for comparison."],
 refOutside:["Vorschau außerhalb des Sensorbereichs.","Preview outside the sensor range."],
 refPreview:["korrigierte Vorschau ","corrected preview "],
 refOffset:[" · gemerkter Offset "," · saved offset "],
 refSuggestion:["Rohwert {raw} · Referenz {reading} · vorgeschlagener Offset {offset} · Messzeit {tick} ms seit Start","Raw value {raw} · Reference {reading} · suggested offset {offset} · sampled {tick} ms after startup"],
 redSignal:["Messgröße","Quantity"],
 redTemp:["Temperatur (°C)","Temperature (°C)"],
 redHumidity:["Luftfeuchte (%)","Humidity (%)"],
 redCO2:["CO₂ (ppm)","CO₂ (ppm)"],
 redPressure:["Luftdruck (hPa)","Air pressure (hPa)"],
 redLux:["Beleuchtungsstärke (lx)","Illuminance (lx)"],
 redUv:["UV-Index","UV index"],
 redPrimary:["Hauptquelle","Primary source"],
 redFallback:["Ersatzquelle","Fallback source"],
 redQuorum:["Mindestens gültige Quellen","Minimum number of valid sources"],
 redMaxSpread:["Maximale Abweichung in der gewählten Einheit","Maximum difference in the selected unit"],
 redCheck:["Quellenauswahl prüfen","Check source selection"],
 redRemember:["Auswahl für diesen Core im Browser speichern","Save selection for this Core in the browser"],
 redForget:["Gespeicherte Auswahl löschen","Delete saved selection"],
 redUnavailable:["Prüfung nicht verfügbar","Check unavailable"],
 redUnavailableSerial:["Gespeicherte Seriennummern derzeit nicht prüfbar.","Cannot check saved serial numbers right now."],
 redNoSerial:["Seriennummer derzeit nicht prüfbar.","Serial number unavailable."],
 redChanged:["Sensor ausgetauscht (gespeichert {saved}, aktuell {now}).","Sensor replaced (saved {saved}, current {now})."],
 redLoaded:["Gespeicherte Auswahl für diesen Core geladen.","Loaded the saved selection for this Core."],
 redNoSave:["Speichern fehlgeschlagen · Seriennummern nicht verfügbar.","Could not save. Serial numbers unavailable."],
 redStored:["Auswahl für diesen Core im Browser gespeichert.","Saved the selection for this Core in the browser."],
 redStorage:["Browserspeicher nicht verfügbar.","Browser storage unavailable."],
 redDeleted:["Gespeicherte Auswahl gelöscht.","Deleted the saved selection."],
 redChangeList:["Beobachtete Änderungen bei manueller Prüfung","Changes observed during manual checks"],
 redInitial:["Erste Beobachtung · ","First observation · "],
 redBroken:["Messreihe unterbrochen.","Readings interrupted."],
 redOffline:["Core nicht erreichbar.","Core offline."],
 redDistinct:["Zwei unterschiedliche Quellen angeben.","Choose two different sources."],
 redOrder:["Antwort passt nicht zur gewählten Quellenreihenfolge oder Mindestanzahl.","Source order or minimum count differs from the request."],
 redAge:["Unvollständige Zeitangaben der Quellen.","Incomplete source timing information."],
 redSkewError:["Messzeitabstand passt nicht zum Alter der Quellen.","Time difference does not match the sample ages."],
 redInvalid:["Quellen und Messgröße konnten nicht geprüft werden.","Unable to verify the sources and quantity."],
 redMismatch:["Quellenauswahl widerspricht den Messwerten.","Source selection conflicts with the readings."],
 redBelow:["Zu wenige gültige Quellen","Too few valid sources"],
 redDisagree:["Abweichung zu groß","Difference too large"],
 redSkew:["Messzeiten liegen zu weit auseinander","Samples too far apart in time"],
 redTiming:[" · Messzeitabstand {distance} (Grenze {limit})"," · Time difference {distance} (limit {limit})"],
 redDifference:[" · Abweichung "," · Difference "],
 redSelected:[" · Wert "," · Value "],
 redCount:[" · gültig {n} von {total}"," · Valid {n} of {total}"],
 layoutDownload:["Layout herunterladen","Download layout"],
 layoutFile:["Layoutdatei","Layout file"],
 layoutCheck:["Layout auf dem Core prüfen","Check layout on the Core"],
 layoutApply:["Layout im Browser übernehmen","Apply layout in this browser"],
 resetHelp:["Wähle einen Bereich und prüfe die Folgen. Jeder Schritt wird einzeln bestätigt. Sichere wichtige Einstellungen vorher. WLAN und MQTT bleiben erhalten.","Choose a section and review the consequences. Confirm each step separately. Back up important settings first. Wi-Fi and MQTT settings are kept."],
 resetPick:["Bereich auswählen","Choose section"],
 resetChoose:["Bitte auswählen","Select a section"],
 resetDevices:["Geräte, Zeitpläne und Regeln","Devices, schedules and rules"],
 resetNamed:["Benannte Klimasensoren","Named climate sensors"],
 resetClimate:["Klimazielwerte","Climate targets"],
 resetLayout:["Gespeichertes Core-Layout","Saved Core layout"],
 resetDeviceHint:["Entfernt alle Geräte, Zeitpläne und zugehörigen Regeln. Beide Lüfteranschlüsse werden deaktiviert. Pumpenjournale und Tageskonten, Sensoren, Lüftergrenzen und Netzwerk bleiben erhalten. Sichere bei Bedarf zuerst die Konfiguration. Speichere oder verwirf offene Entwürfe und pausiere den Betrieb.","Removes all devices, schedules and related rules and disables both fan ports. Pump logs, daily budgets, sensors, fan limits and network settings are kept. Back up the configuration if needed. Save or discard drafts and pause operation."],
 resetDeviceButton:["Gerätebelegung zurücksetzen","Reset device assignments"],
 resetNamedHint:["Zum Zurücksetzen den Betrieb pausieren und benannte Klimasensoren aus Geräte- und Lüfterregeln entfernen.","Pause operation and remove named climate sensors from device and fan rules before resetting."],
 resetNamedButton:["Benannte Klimasensoren zurücksetzen","Reset named climate sensors"],
 resetNamedRisk:["Das Löschen betrifft auch unbestätigte Änderungen. Physische Sensoren bleiben verfügbar.","This also deletes unconfirmed changes. Physical sensors remain available."],
 resetTargetHint:["In Pause lassen sich Temperatur und Luftfeuchtigkeit auf 23 °C und 65 % zurücksetzen.","In Pause, reset temperature and humidity targets to 23 °C and 65 %."],
 resetTargetButton:["Klimazielwerte zurücksetzen","Reset climate targets"],
 resetSharedHint:["Stellt die Standardansicht auf dem Core wieder her. Das Layout in diesem Browser bleibt erhalten. Der Betrieb läuft unverändert weiter.","Restores the default view on the Core. This browser keeps its layout. Operation continues unchanged."],
 resetSharedButton:["Core-Layout zurücksetzen","Reset Core layout"],
 sensorRestoreHelp:["Bei einer Wiederherstellung zuerst die Klimasensoren und danach Geräte und Regeln importieren.","Restore climate sensors first, then import devices and rules."],
 downloadNamed:["Klimasensoren herunterladen","Download climate sensors"],
 chooseNamed:["Sicherung der Klimasensoren","Climate sensor backup"],
 checkNamed:["Klimasicherung auf diesem Core prüfen","Check climate backup on this Core"],
 restoreNamed:["Klimasensoren wiederherstellen","Restore climate sensors"],
 namedWriteHint:["Speicherung unbestätigt. Die Sicherung enthält den letzten geprüften Stand. Zurücksetzen löscht auch nicht bestätigte Änderungen.","Save unconfirmed. The backup contains the last verified state. A reset also deletes unconfirmed changes."],
 resetDevicesConfirm:["Alle Geräte, Zeitpläne und Regeln entfernen und beide Lüfteranschlüsse deaktivieren? Pumpenjournale und Tageskonten bleiben erhalten. Der Betrieb bleibt pausiert.","Remove all devices, schedules and rules and disable both fan ports? Pump logs and daily budgets are kept. Operation stays paused."],
 resetDevicesDone:["Gerätebelegung zurückgesetzt. Betrieb bleibt pausiert.","Device assignments reset. Operation stays paused."],
 resetTargetsConfirm:["Nur die Klimazielwerte auf 23 °C und 65 % zurücksetzen?","Reset only the climate targets to 23 °C and 65 %?"],
 resetNamedConfirm:["Alle benannten Klimasensoren löschen? Gespeicherte Regeln müssen vorher von diesen Quellen gelöst werden.","Delete all named climate sensors? First remove these sources from saved rules."],
 resetNamedDone:["Benannte Klimasensoren zurückgesetzt.","Named climate sensors reset."],
 resetNamedUnknown:["Antwort fehlt. Prüfe die Sensorliste vor einem weiteren Versuch.","No reply. Check the sensor list before retrying."],
 restoreNamedDone:["Wiederhergestellt. Der Betrieb bleibt pausiert.","Restored. Operation stays paused."],
 restoreNamedUnknown:["Antwort fehlt. Prüfe den aktuellen Stand im Sensorbereich.","No reply. Check the current state in Sensors."],
 restoreDevicesDone:["Wiederhergestellt. Betrieb bleibt pausiert. Zuordnungen prüfen und bei Bedarf fortsetzen.","Restored. Operation stays paused. Check assignments before resuming."],
 restoreStale:["Core, Boot-Sitzung oder Konfiguration geändert. Sicherung erneut auswählen.","The Core, boot session or configuration changed. Select the backup again."],
 restoreBusy:["Sicherung wird auf dem Core geprüft …","Checking the backup on the Core …"],
 restoreOk:["Bei Revision {revision} geprüft. Vor dem Wiederherstellen die Zuordnung prüfen.","Checked against revision {revision}. Review assignments before restoring."],
 restoreFailed:["Prüfung fehlgeschlagen. Keine gültige Prüfantwort erhalten.","Check failed. No valid response received."],
 restoreReason:["Prüfung fehlgeschlagen. {reason}","Check failed. Core response · {reason}"],
 restoreMissing:["Prüfung fehlgeschlagen. Virtueller Sensor fehlt: {source}. Zuerst die virtuellen Sensoren wiederherstellen, danach die Geräte und Regeln erneut prüfen.","Check failed. Missing virtual sensor {source}. Restore virtual sensors first, then check devices and rules again."],
 restoreSignal:["Prüfung fehlgeschlagen. Bei {source} fehlt die Messgrösse {signal}. Sensoreinstellungen und Regel prüfen.","Check failed. {source} does not provide {signal}. Check the sensor settings and rule."],
 restoreSpaceUnknown:["Prüfung fehlgeschlagen. Speicherplatz auf dem Core nicht prüfbar. Erneut prüfen.","Check failed. Could not verify free space on the Core. Check again."],
 restoreSpaceLow:["Prüfung fehlgeschlagen. Zu wenig Speicherplatz auf dem Core. Mindestens {required} Einträge nötig, {free} frei.","Check failed. Insufficient space on the Core. At least {required} entries needed, {free} free."],
 restoreRead:["Sicherung wird geprüft …","Checking the backup …"],
 restoreLarge:["Nicht geladen. Sicherung ist zu groß (maximal {size} KiB).","Not loaded. Backup exceeds {size} KiB."],
 restoreRequestLarge:["Nicht geladen. Die Wiederherstellung überschreitet {size} KiB.","Not loaded. The restore request exceeds {size} KiB."],
 restoreBadFile:["Nicht geladen. Datei ist kein gültiges JSON.","Not loaded. The file does not contain valid JSON."],
 restoreHardware:["Nicht geladen. Dateiformat, Version oder Hardwareprofil passen nicht zu diesem Board.","Not loaded. File format, version or hardware profile does not match this board."],
 restoreStructure:["Nicht geladen. Geräte- oder Regelstruktur ist ungültig.","Not loaded. Invalid device or rule structure."],
 restoreZone:["Nicht geladen. Ungültige Zonenzuordnung.","Not loaded. Invalid zone assignment."],
 restoreWrongCore:["Nicht geladen. Dateiformat oder Controller passt nicht.","Not loaded. File format or controller does not match."],
 restoreEquipmentInfo:["{name} · {devices} Geräte · {fans} PWM-Lüfter · {rules} Sensorregeln. Der Core prüft vor dem Speichern zusätzlich alle Ausgangstypen, Spannungen und Schutzgrenzen.","{name} · Devices {devices} · PWM fans {fans} · Sensor rules {rules}. The Core also checks all output types, voltages and safety limits before saving."],
 restoreSensorInfo:["{count} Klimasensoren{names}. Wiederherstellen pausiert den Betrieb.","Climate sensors {count}{names}. Restoring pauses operation."],
 restoreUnavailable:["Sicherung nicht verfügbar.","Backup unavailable."],
 restoreDownloaded:["Konfiguration heruntergeladen. Auf dem Core wurde nichts gespeichert.","Configuration downloaded. Nothing was saved on the Core."],
 layoutBackupLarge:["Layout überschreitet die Grenzen der Sicherung.","Layout exceeds the backup limits."],
 layoutBackupDone:["Layout heruntergeladen.","Layout downloaded."],
 layoutBackupFileSize:["Layout nicht geladen. Layoutdatei ist größer als 12 KiB.","Layout not loaded. File exceeds 12 KiB."],
 layoutBackupBad:["Layout nicht geladen. Die Datei enthält kein unterstütztes Dashboard-Layout.","Layout not loaded. Unsupported dashboard layout."],
 layoutBackupInfo:["Vorschau · {cards} Einzelquellen · {hidden} ausgeblendete Karten · {sources} feste Messquellen","Preview · Individual sources {cards} · Hidden cards {hidden} · Pinned sources {sources}"],
 layoutBackupChecked:["Layout auf dem Core bei Revision {revision} geprüft.","Layout checked on the Core at revision {revision}."],
 layoutBackupApplied:["Layout im Browser übernommen.","Layout applied in this browser."],
 layoutBackupUnsaved:["Layout nur für diese Ansicht übernommen. Im Browser nicht gespeichert.","Layout applied for this view only. Could not save it in the browser."],
 wifiLabel:['WLAN','Wi-Fi'],wifiLink:['WLAN einrichten oder wechseln →','Set up or change Wi-Fi →'],
 directMode:['GROVA-Direktmodus','GROVA direct mode'],linked:['Verbunden','Connected'],unlinked:['Nicht verbunden','Disconnected'],
 timeLabel:['Uhrzeit','Time'],zoneLabel:['Zeitzone für Zeitpläne','Time zone for schedules'],applyZone:['Zeitzone übernehmen','Apply time zone'],
 rtcLabel:['Hardware-Uhr','Hardware clock'],rtcToggle:['Hardware-Uhr umschalten','Toggle hardware clock'],
 rtcAtBoot:['Hardware-Uhr beim Start','Hardware clock at startup'],rtcNotUsed:['Zeit nicht übernommen','Time not used'],
 rtcOff:['Hardware-Uhr deaktivieren','Disable hardware clock'],rtcOn:['Hardware-Uhr aktivieren','Enable hardware clock'],
 disabledClock:['Deaktiviert','Disabled'],clockReady:['Bereit','Ready'],checkClock:['Zeit prüfen','Check time'],
 noClock:['Nicht erkannt','Not detected'],unsynced:['Noch nicht synchronisiert','Not synchronised yet'],
 browserClock:['Browserzeit übernehmen','Use browser time'],alsoSave:['Auch in der Hardware-Uhr speichern','Also save to the hardware clock'],
 pauseClock:['Zum Einstellen der Uhrzeit zuerst den Betrieb pausieren.','Pause operation before setting the time.'],
 confirmZone:['Zeitpläne künftig in {zone} ausführen? Prüfe die Schaltzeiten vor der nächsten Freigabe.',
  'Run schedules in {zone}? Check switching times before resuming operation.'],
 timeExpired:['Zeitbestätigung abgelaufen. Bitte erneut prüfen.','Time confirmation expired. Please review again.'],
 confirmTime:['Browserzeit {date} übernehmen? Der Betrieb bleibt pausiert.','Use browser time {date}? Operation will stay paused.'],
 confirmRtc:['Browserzeit {date} auch in der Hardware-Uhr speichern? Der Betrieb bleibt pausiert.',
  'Also save browser time {date} to the hardware clock? Operation will stay paused.'],
 setTime:['Browserzeit übernommen. Der Betrieb bleibt pausiert.','Browser time applied. Operation remains paused.'],
 setRtc:['Browserzeit in der Hardware-Uhr gespeichert und geprüft. Der Betrieb bleibt pausiert.',
  'Browser time saved to the hardware clock and verified. Operation remains paused.'],
 manualTime:['Manuell bis zum nächsten NTP-Abgleich oder Neustart','Manual until the next NTP sync or restart'],
 oneSetting:['Einzelne Systemeinstellung wiederherstellen','Restore one system setting'],
 appProfile:['Anwendungsprofil prüfen','Review application profile'],
 chooseProfile:['Datei auswählen und Sensoren und Geräte den Profilrollen zuordnen.','Choose a file and assign sensors and devices to profile roles.'],
 profileFile:['Profildatei','Profile file'],profileLibrary:['Profilbibliothek auf dem Core','Profile library on the Core'],
 noProfile:['Noch kein Profil ausgewählt.','No profile selected yet.'],
 backups:['Sicherungen','Backups'],backupLayout:['Layout-Sicherung','Layout backup'],
 equipmentBackup:['Geräte und Regeln sichern','Back up devices and rules'],
 equipmentContents:['Sichert Zuordnungen, Betriebsarten und Regeln als JSON-Datei. Ohne WLAN-/MQTT-Passwörter, aktuelle Ein-/Auszustände, Messwertverlauf oder Laufjournale.',
  'Save assignments, operating modes and rules as JSON. Excludes Wi-Fi and MQTT passwords, current output states, reading history and run logs.'],
 downloadConfig:['Konfiguration herunterladen','Download configuration'],chooseBackup:['Sicherung auswählen','Select backup'],
 noBackup:['Noch keine Sicherung ausgewählt.','No backup selected yet.'],savedDevices:['Geräte in der Sicherung','Devices in the backup'],
 restoreWarning:['Wiederherstellen pausiert alle Geräte. Danach bleiben die Ausgänge gesperrt, bis du den Betrieb ausdrücklich fortsetzt. Ungespeicherte Entwürfe werden ersetzt.',
  'Restoring pauses all devices. Outputs stay locked until you explicitly resume operation. Unsaved drafts will be replaced.'],
 checkBackup:['Gerätesicherung auf diesem Core prüfen','Check the device backup on this Core'],
 restoreBackup:['Ausgewählte Sicherung wiederherstellen','Restore selected backup'],resetSettings:['Einstellungen zurücksetzen','Reset settings'],
 backupClimate:['Virtuelle Klimasensoren sichern','Back up virtual climate sensors'],
 oledConnected:['I²C-Verbindung aktiv','I²C connection active'],oledUnavailable:['Kein Display erreichbar','Display unavailable'],
 advanced:['Erweitert','Advanced'],
 sensorMap:['SENSOREN · I²C','SENSORS · I²C'],
 sensorTitle:['Angeschlossene Sensoren','Connected sensors'],sensorRoles:['Quellenredundanz prüfen','Check backup sources'],
 sensorReference:['Sensor mit Referenzmessung vergleichen','Compare with a reference reading'],
 virtualHeading:['Virtuelle Klimasensoren','Virtual climate sensors'],addSensor:['Sensor hinzufügen','Add sensor'],
 lastSensors:['Verbindung unterbrochen. Messwerte, Alter und Zuordnungen zeigen den zuletzt empfangenen Stand.',
  'Connection lost. Readings, ages and assignments show the last received status.'],
 unknownSensors:['Verbindung unterbrochen. Der aktuelle Sensorstatus ist unbekannt.','Connection lost. Sensor status is unknown.'],
 noneDetected:['Keine unterstützten Sensoren erkannt.','No supported sensors detected.'],
 removedSensor:['Nicht mehr erkannt','No longer detected'],configuredOnly:['Konfiguriert · nicht erkannt','Configured · not detected'],
 sensorReady:['Messbereit','Ready'],waitReading:['Warte auf Messwert','Waiting for a reading'],sensorUnavailable:['Nicht bereit','Not ready'],
 address:['Adresse','Address'],sensorAge:['Vor {age}','{age} ago'],invalidValue:['Kein gültiger Messwert','No valid reading'],
 usedBy:['Verwendet in Automatikregeln','Used by automation rules'],backupFor:['Ersatzquelle für Automatikregeln','Backup source for automation rules'],
 indirectRules:['Regeln über virtuelle Sensoren','Rules via virtual sensors'],
 virtualInput:['Eingang für virtuelle Sensoren','Input to virtual sensors'],namedUnconfirmed:['Speicherung unbestätigt. Die Liste zeigt den letzten geprüften Stand. Bitte prüfen und erneut speichern.',
  'Save unconfirmed. The list shows the last verified state. Check it and save again.'],
 namedCount:['{count} von {capacity} gespeichert','{count} of {capacity} saved'],
 namedUnavailable:['Gespeicherte Klimasensoren sind nicht verfügbar.','Saved climate sensors are unavailable.'],
 humidityShort:['Feuchte','Humidity'],editNamed:['Bearbeiten','Edit'],editName:['{name} bearbeiten','Edit {name}'],
 compareWith:['Vergleich mit','Compared with'],noReference:['Referenz fehlt','Missing reference'],
 co2Location:['CO₂-Messort','CO₂ location'],co2Reference:['CO₂-Referenz','CO₂ reference'],
 pressureEstimated:['geschätzt','estimated'],pressureMeasured:['Luftdruck gemessen','measured pressure'],
 editPorts:['Alle Anschlüsse bearbeiten','Edit all ports'],showMap:['Anschlussplan anzeigen','Show port diagram'],
 portMap:['Anschlussplan','Port diagram'],caseView:['GROVA DC022B · Gehäuse-Draufsicht','GROVA DC022B · Top view'],
 caseTitle:['GROVA DC022B · vereinfachte Draufsicht','GROVA DC022B · Simplified top view'],
 caseDescription:['Ausgänge oben von links nach rechts: 12 Volt 1, 12 Volt 2, 5 Volt, 0 bis 10 Volt 1 und 2. Sensoren unten links, Lüfter rechts neben der Anschlusswanne.',
  'The top row has two 12 V outputs, one 5 V output and two 0–10 V outputs from left to right. Sensors connect at the bottom left and fans to the right of the connector bay.'],
 controllerPorts:['Controller-Anschlussplan','Controller port diagram'],portAssignments:['Anschlüsse und Belegung','Ports and assignments'],
 displaySetup:['Display einstellen','Configure display'],encoder:['Drehgeber','Encoder'],encoderInput:['Drehgeber – Hardwarebedienung','Encoder for local control'],
 sensorPorts:['Sensoren – acht I²C-Ports','Sensors on eight I²C ports'],notAvailable:['noch nicht verfügbar','not yet available'],
 editLayout:['Ansicht bearbeiten','Edit view'],
 signalConnectionNotice:['Verbindung unterbrochen. Die Karten zeigen den zuletzt empfangenen Stand.','Connection lost. The cards show the last received readings.'],
 metricsHeading:['Live-Messwerte','Live readings'],
 trendPeriod:['Verlauf · 5 Min.','History · 5 min'],
 virtualClimateHeading:['Berechnetes Raumklima','Calculated room climate'],
 seeSensor:['Sensor ansehen','View sensor'],
 checkClimate:['Quellen prüfen','Check sources'],
 dewOffline:['Core offline. Kein aktueller Taupunkt.','Core offline. No current dew point.'],
 dewWaiting:['Kein aktueller Status. Warte auf neue Daten für den Taupunkt.','Status out of date. Waiting for fresh dew point data.'],
 dewHumidity:['Keine aktuelle Luftfeuchtigkeit von {name}. Deshalb kein Taupunkt.','No current humidity from {name}. Dew point unavailable.'],
 dewOldHumidity:['Luftfeuchtigkeit von {name} veraltet. Deshalb kein Taupunkt.','Humidity from {name} is stale. Dew point unavailable.'],
 dewTemperature:['Keine aktuelle Temperatur von {name}. Deshalb kein Taupunkt.','No current temperature from {name}. Dew point unavailable.'],
 dewOldTemperature:['Temperatur von {name} veraltet. Deshalb kein Taupunkt.','Temperature from {name} is stale. Dew point unavailable.'],
 dewUnbound:['Kein gültiger Messwert für den Taupunkt. Keine Quelle ausgewählt. Wähle Temperatur und Luftfeuchtigkeit.','No valid reading for dew point. No source selected. Choose temperature and humidity sources.'],
 dewUnknown:['Taupunkt nicht verfügbar. Grund unbekannt.','Dew point unavailable. Cause unknown.'],
 climateNote:['Aus Temperatur und Feuchte','From temperature and humidity'],
 climateInputs:['Messquellen und Berechnung','Sources and calculation'],
 climateExplanation:['Der Core aktualisiert diese vier Werte alle acht Sekunden. Die Feuchtkugeltemperatur ist eine Schätzung.','The Core updates these four values every eight seconds. Wet-bulb temperature is estimated.'],
 climateTemp:['Temperatur','Temperature'],
 climateHumidity:['Luftfeuchtigkeit','Relative humidity'],
 saveClimateSources:['Messquellen übernehmen','Apply sources'],
 resetClimateSources:['Automatisch wählen','Select automatically'],
 resourceHeading:['Speicherreserven','Available memory'],
 overviewDetails:['Details','Details'],
 pastEvent:['Früherer Eintrag. Aktuelle Warnungen stehen oben.','Past event. Current warnings appear at the top.'],
 alertHeading:['Letzte Warnung im Protokoll','Latest logged warning'],
 profileWidgetHeading:['Profilvorschau','Profile preview'],
 zoneWidgetHeading:['Zonen','Zones'],
 layoutDone:['Fertig','Done'],
 layoutInfo:['Änderungen werden in diesem Browser gespeichert.','Changes are saved in this browser.'],
 layoutWidgets:['Übersichtsbereiche','Overview widgets'],
 layoutSearch:['Messwertkarten suchen','Find reading cards'],
 dashboardCardSearchEmpty:['Keine passenden Messwertkarten.','No matching reading cards.'],
 resetDashboardCards:['Standardansicht wiederherstellen','Restore default view'],
 saveHere:['In diesem Browser speichern','Save in this browser'],
 loadSharedDashboard:['Layout vom Core laden','Load layout from Core'],
 saveSharedDashboard:['Layout auf dem Core speichern','Save layout to Core'],
 resetSharedDashboard:['Core-Layout zurücksetzen','Reset Core layout'],
 more:['Weitere Messwerte anzeigen','Show more readings'],
 less:['Weniger Messwerte anzeigen','Show fewer readings'],
 localSaved:['Layout in diesem Browser gespeichert.','Layout saved in this browser.'],
 noStorage:['Browserspeicher nicht verfügbar. Das Layout gilt für diese Sitzung.','Browser storage unavailable. The layout applies to this session only.'],
 confirmLayout:['Gespeichertes Layout auf dem Core auf die Standardansicht zurücksetzen?','Reset the layout saved on the Core to the default view?'],
 loading:['Layout wird geladen …','Loading layout …'],
 updating:['Core-Layout wird aktualisiert …','Updating Core layout …'],
 changed:['Core-Verbindung hat sich geändert.','Core connection changed.'],
 unavailable:['Core-Layout nicht verfügbar.','Core layout unavailable.'],
 layoutReset:['Core-Layout zurückgesetzt.','Core layout reset.'],
 layoutSaved:['Layout auf dem Core gespeichert.','Layout saved to Core.'],
 emptyLayout:['Auf dem Core ist noch kein Layout gespeichert.','No layout saved on the Core yet.'],
 invalidLayout:['Ungültiges Core-Layout.','Invalid Core layout.'],
 loaded:['Layout vom Core übernommen.','Applied the layout from the Core.'],
 removeCard:['Vom Dashboard entfernen','Remove from dashboard'],
 addCard:['Zum Dashboard hinzufügen','Add to dashboard'],
 limit:['Maximal 64 ausgeblendete Einträge.','Up to 64 items can be hidden.'],
 bus:['Systembus','System bus'],
 channel:['I²C-Port ','I²C port '],
 undetected:[' · nicht erkannt',' · not detected'],
 moveUp:['Nach oben','Move up'],
 moveDown:['Nach unten','Move down'],
 wide:['Breit','Wide'],
 source:['Messquelle','Reading source'],
 automatic:['Automatisch','Automatic'],
 noCards:['Keine Messwertkarte sichtbar. Wähle unter „Messwertkarten auswählen“ die gewünschten Karten.','No cards visible. Select readings under Edit view.'],
 noReadings:['Noch keine aktuellen Messwerte. Sensoren anschließen und Erkennung prüfen.','No current readings. Connect sensors and check detection.'],
 reading:['Messwert','Reading'],
 stale:['Messwert veraltet','Reading stale'],
 missing:['Kein aktueller Messwert','No current reading'],
 noValue:['Kein gültiger Messwert','No valid reading'],
 noMemory:['Keine Speichermessung verfügbar.','No memory reading available.'],
 mini:['Mini-Verläufe','Mini charts'],
 collecting:['Mini-Verlauf sammelt Messpunkte · ','Collecting chart samples · '],
 approx:['Ca. 5 min · ','About 5 min · '],
 below:['Unterhalb','Below'],
 above:['Oberhalb','Above'],
 within:['Im Bereich','In range'],
 analysisRange:[' · Analysebereich ',' · Analysis range '],
 selectSource:['Messquelle auswählen','Select source'],
 disconnected:['Nicht verbunden · ','Disconnected · '],
 temperature:['Temperatur · ','Temperature · '],
 humidity:[' / Feuchte · ',' / Humidity · '],
 waitClimate:['Warte auf einen Sensor mit Temperatur und Luftfeuchtigkeit.','Waiting for a temperature and humidity sensor.'],
 paused:['pausiert','paused'],
 blocked:['gesperrt oder nicht ausgewertet','locked or awaiting evaluation'],
 demand:['Regelbedarf ','Control demand '],
 unknownDemand:['Bedarf unbekannt','Demand unknown'],
 stored:['Gespeichert · ','Saved · '],
 draft:['Entwurf · ','Draft · '],
 notApplied:[' · Noch nicht übernommen',' · Not applied yet'],
 navigation:['Hauptnavigation','Main navigation'],skip:['Zum Inhalt springen','Skip to content'],
 content:['Inhalt','Content'],overview:['Übersicht','Overview'],manage:['Geräte','Devices'],
 sensors:['Sensoren','Sensors'],history:['Verlauf','History'],settings:['System','System'],
 advancedSettings:['Weitere Einstellungen und Wiederherstellung','More settings and recovery'],
 settingsRegion:['Einstellungen','Settings'],mixed:['Je Bereich','Mixed'],
 scope:['Gilt in diesem Browser für Navigation, Einrichtung, Sicherheit, Verlauf, Diagnose und Display-Anleitung. Die Bereiche lassen sich auch einzeln umstellen.',
  'Sets navigation, setup, safety, history, diagnostics and the display guide in this browser. Individual sections can also use their own language.'],
 monitorOnly:['Nur Messwerte anzeigen','Show readings only'],
 sensorFound:['Sensor erkannt','sensor detected'],sensorsFound:['Sensoren erkannt','sensors detected'],
 setupNoSensors:['Schliesse einen Sensor an oder richte ein Gerät ein.','Connect a sensor or set up a device.'],
 setupPause:['Zum Einrichten den Betrieb zuerst pausieren.','Pause operation before setup.'],
 onboardingTitle:['Core einrichten','Set up Core'],onboardingDevice:['Gerät hinzufügen','Add device'],
 onboardingProfile:['Optionales Profil prüfen','Review optional profile'],
 onboardingTime:['Uhrzeit einstellen','Set time'],onboardingReview:['Freigabe prüfen','Review release'],
 onboardingOverview:['Zur Übersicht','Go to overview'],
 assigned:['Die Geräte sind zugeordnet. Du kannst zur Übersicht zurückkehren oder weitere Geräte hinzufügen.',
  'Devices are assigned. Return to the overview or add more devices.'],
 begin:['Die Ausgänge bleiben pausiert. Du findest die Einrichtung später unter „System“.',
   'Outputs stay paused. You can return to setup under System.'],
 discard:['Ungespeicherten Entwurf verwerfen?','Discard unsaved draft?'],
 automaticSensors:['Unterstützte I²C-Sensoren erkennt der Core automatisch.','The Core automatically detects supported I²C sensors.']
};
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
 syncUiLanguage();
 updateOnboarding();
}
setUiLanguage(savedLanguage('uiLanguage','de'));
pollStatus();setInterval(pollStatus,3000);
</script></div></div></main></body></html>
)HTML";
