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
 analysisConflict:['Ein anderer Tab hat die Werte geändert. Deine Eingabe bleibt erhalten. Die Auswertung nutzt die gespeicherten Werte.',
  'Another tab changed the values. Your draft is still here. The analysis uses the saved values.'],
 analysisOverwrite:['Ein anderer Tab hat die Werte geändert. Gespeicherte Werte durch deine Änderung ersetzen?',
  'Another tab changed the values. Replace the saved values with your changes?'],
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
 if(series.kind==='sensor')return (Object.hasOwn(eventEnglish.signals,signal)?eventEnglish.signals[signal]:signal)+' · '+displaySignalSource(source,signal);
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
