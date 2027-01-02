// For AND, intersect all accepted intervals per source. For OR, do the same
// with their complements: an empty intersection makes ELSE unreachable.
function blockConflict(blocks,join){
 const bounds=new Map(),seen=new Set();
 let variable=false;
 for(const {source,signal,op,value} of blocks){
  const key=source+'|'+signal,signature=key+'|'+op+'|'+Math.fround(value);
  if(seen.has(signature))return 'duplicate';
  seen.add(signature);
  const {min,max}=blockRange(source,signal);
  const range=bounds.get(key)||{min,max};
  const lower=(op==='gt'||op==='ge')===(join==='and');
  const exclusive=(op==='gt'||op==='lt')===(join==='and');
  const target=Math.fround(value);
  // Compare intervals at the controller's relative tolerance.
  const tolerance=1e-6*Math.max(1,Math.abs(target));
  const threshold=target+(op==='gt'||op==='le'?tolerance:-tolerance);
  variable||=lower?threshold>min||threshold===min&&exclusive:threshold<max||threshold===max&&exclusive;
  if(lower&&threshold>=range.min){
   range.openMin=exclusive||threshold===range.min&&range.openMin;
   range.min=threshold;
  }
  if(!lower&&threshold<=range.max){
   range.openMax=exclusive||threshold===range.max&&range.openMax;
   range.max=threshold;
  }
  if(range.min>range.max||range.min===range.max&&(range.openMin||range.openMax))return join==='and'?'impossible':'always';
  bounds.set(key,range);
 }
 if(!variable)return join==='and'?'always':'impossible';
}
// Compare only like inputs. A median filter or a different source policy
// can turn two apparently identical comparisons into different readings.
function conditionIssue(group,rules,depth=0){
 if(!group||depth>15||!['and','or'].includes(group.op)||!Array.isArray(group.args)||group.args.length>15)return;
 const checks=[];
 for(const node of group.args){
  const r=rules[node?.rule];
  if(!r||r.source_policy||node.median_samples||node.lookback_minutes||!Object.hasOwn(blockOperators,node.op))continue;
  const limit=rules[node.right_target_rule];
  const value=Number.isFinite(node.value)?node.value:limit?.target+(node.offset??0);
  if(typeof r.source==='string'&&typeof r.signal==='string'&&Number.isFinite(value))
   checks.push({source:r.source,signal:r.signal,op:node.op,value});
 }
 if(checks.length>1){
  const issue=blockConflict(checks,group.op);
  if(issue)return issue;
 }
 // Subgroups are reported as local findings, never as a proof about
 // whether the entire enclosing expression is satisfiable.
 for(const child of group.args){
  const issue=conditionIssue(child,rules,depth+1);
  if(issue)return issue;
 }
}
function ruleFindings(config){
 const t=studioText,result=[],seen=[];
 const add=message=>{if(result.length<5)result.push(message);};
 for(const d of [...config.equipment,...config.fan_ports]){
  const a=d.automation;
  if(d.enabled===false||d.mode!=='automatic'||!Array.isArray(a?.rules))continue;
  const issue=conditionIssue(a.condition,a.rules);
  if(issue)add(d.name+' · '+(issue==='duplicate'?blockText('duplicate'):
   issue==='impossible'?t('Eine Bedingungsgruppe kann nie zutreffen. Prüfe die Grenzen.','A condition group cannot be true. Review the limits.'):
    t('Eine Bedingungsgruppe ist bei gültigen Werten immer erfüllt.','A condition group is always true for valid readings.')));
  if(a.demand_policy==='branches')continue;
  for(const [index,r] of a.rules.entries()){
   if(!r||!Number.isFinite(r.target)||!['lower','raise'].includes(r.direction))continue;
   const name=d.name+' · '+uiText('vRule')+' '+(index+1);
   for(const prev of seen){
    const p=prev.r;
    if(p.source!==r.source||p.signal!==r.signal||!sameConfiguration(p.source_policy,r.source_policy))continue;
    const label=prev.name+' / '+name+' · '+uiSignal(r.signal)+'\n';
    if(prev.device===d&&sameConfiguration(r,p)){
     add(label+t('Identische Regeln. Prüfe, ob eine davon entfällt.','Identical rules. Check whether both are needed.'));
     continue;
    }
    if(p.curve||r.curve||p.direction===r.direction)continue;
    const [up,down]=r.direction==='raise'?[r,p]:[p,r];
    const from=Math.max(down.target+(down.hysteresis??0),up.minimum??-Infinity);
    const to=Math.min(up.target-(up.hysteresis??0),down.maximum??Infinity);
    if(from<to)add(label+t('Beide Richtungen können gleichzeitig Leistung fordern. Zielwerte und Hysterese prüfen.',
     'Both directions may call for power at once. Check targets and hysteresis.'));
   }
   seen.push({device:d,name,r});
  }
 }
 return result;
}
function reviewRules(config){
 const issues=ruleFindings(config);
 return !issues.length||confirm(studioText('Mögliche Regelkonflikte','Potential rule conflicts')+'\n\n'+
  issues.join('\n\n')+'\n\n'+studioText('Trotzdem in Pause speichern?','Save in Pause anyway?'));
}
