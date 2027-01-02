// Inspect the assembled source before browser fallbacks can hide a missing label.
const assert = require('node:assert/strict');
const test = require('node:test');
const { parse } = require('acorn');
const { loadDashboard } = require('./dashboard_source.cjs');

const catalogs = [
  'uiCaptions', 'deviceCaptions', 'operationLabels', 'pauseSaveReasonLabels',
  'warningCaptions', 'bootCaptions', 'systemCaptions', 'scheduleResumeBlockerLabels',
  'chartCaptions', 'periodCaptions', 'eventChartCaptions', 'panelCaptions',
];

function readCatalog(name, expression) {
  assert.equal(expression?.type, 'ObjectExpression', 'Missing literal catalog ' + name);
  const keys = new Set();
  for (const property of expression.properties) {
    const key = property.key?.name ?? property.key?.value;
    const where = name + '.' + key;
    assert(!property.computed && typeof key === 'string' && key.trim(), 'Expected a named caption in ' + name);
    assert(!keys.has(key), 'Duplicate caption ' + where);
    keys.add(key);
    const pair = property.value.elements;
    assert(pair?.length === 2 && pair.every(node => typeof node?.value === 'string' && node.value.trim()),
      'Expected two nonempty translations for ' + where);
    assert(pair.every(node => !/[{}]/.test(node.value.replace(/\{\w+\}/g, ''))), 'Invalid placeholder in ' + where);
    const fields = node => (node.value.match(/\{\w+\}/g) || []).sort();
    assert.deepEqual(fields(pair[0]), fields(pair[1]), 'Placeholder mismatch in ' + where);
  }
  assert(keys.size, 'Empty catalog ' + name);
  return keys;
}

// Each entry maps a formatter to its catalog and the argument carrying the key.
const readers = new Map([
  ['uiText', ['uiCaptions']], ['uiFragment', ['uiCaptions']], ['uiFormat', ['uiCaptions']],
  ['uiNote', ['uiCaptions', 1]], ['editorError', ['uiCaptions']],
  ['editorCaption', ['uiCaptions', 1]], ['editorButton', ['uiCaptions', 1]],
  ['editorInput', ['uiCaptions', 2]], ['editorNumber', ['uiCaptions', 2]], ['editorSelect', ['uiCaptions', 2]],
  ['deviceText', ['deviceCaptions']], ['deviceLabel', ['deviceCaptions', 1]],
  ['deviceButton', ['deviceCaptions', 1]], ['deviceInput', ['deviceCaptions', 2]],
  ['operationText', ['operationLabels']], ['setResumeNote', ['operationLabels']],
  ['warningText', ['warningCaptions']], ['systemText', ['systemCaptions']], ['bootText', ['bootCaptions']],
  ['chartText', ['chartCaptions']], ['chartCaption', ['chartCaptions', 1]], ['periodText', ['periodCaptions']],
  ['eventChartText', ['eventChartCaptions']], ['panelWord', ['panelCaptions']],
]);

function checkReferences(markup, tree, keys) {
  let count = 0;
  function check(name, key) {
    // chartText explicitly delegates unknown chart keys to periodText.
    const fallback = name === 'chartCaptions' && keys.get('periodCaptions').has(key);
    assert(keys.get(name).has(key) || fallback, 'Unknown translation ' + name + '.' + key);
    count++;
  }
  for (const [, attribute, , key] of markup.matchAll(/\sdata-(ui|device-caption)\s*=\s*(["'])(.*?)\2/g)) {
    check(attribute === 'ui' ? 'uiCaptions' : 'deviceCaptions', key);
  }
  function argument(name, node) {
    if (node?.type === 'Literal' && typeof node.value === 'string') check(name, node.value);
    if (node?.type === 'ConditionalExpression') {
      argument(name, node.consequent);
      argument(name, node.alternate);
    }
  }
  function visit(node, scope) {
    if (!node?.type) return;
    if (node.type === 'BlockStatement') scope = new Map(scope);
    if (node.type === 'VariableDeclarator' && node.id.type === 'Identifier') {
      // Include short local aliases such as "const t = operationText".
      const source = scope.get(node.init?.name);
      if (source) scope.set(node.id.name, source);
      else scope.delete(node.id.name);
    }
    if (node.type === 'CallExpression' && node.callee.type === 'Identifier') {
      const reader = scope.get(node.callee.name);
      if (reader) argument(reader[0], node.arguments[reader[1] ?? 0]);
    }
    for (const child of Object.values(node)) {
      if (Array.isArray(child)) child.forEach(item => visit(item, scope));
      else if (child?.type) visit(child, scope);
    }
  }
  visit(tree, new Map(readers));
  return count;
}

const script = source => parse(source, { ecmaVersion: 'latest' });
test('all dashboard caption pairs and static references are complete', t => {
  const [markup, source] = loadDashboard().split(/<\/?script>/);
  const tree = script(source);
  const declarations = tree.body.flatMap(node => node.declarations || []);
  const keys = new Map(catalogs.map(name => {
    const declaration = declarations.find(entry => entry.id.name === name);
    return [name, readCatalog(name, declaration?.init)];
  }));
  const references = checkReferences(markup, tree, keys);
  const total = [...keys.values()].reduce((sum, set) => sum + set.size, 0);
  t.diagnostic(total + ' translation pairs in ' + keys.size + ' catalogs and ' + references + ' references');
  assert(references > 0);
});

test('duplicate captions, blanks, missing languages and changed placeholders fail', () => {
  const catalog = body => readCatalog('sample', script('({' + body + '})').body[0].expression);
  assert.throws(() => catalog("a:['D','E'],'a':['D','E']"), /Duplicate/);
  assert.throws(() => catalog("a:['D','  ']"), /nonempty/);
  assert.throws(() => catalog("a:['D']"), /nonempty/);
  assert.throws(() => catalog("a:['{n','{n']"), /Invalid placeholder/);
  assert.throws(() => catalog("a:['{n} {n}','{n}']"), /Placeholder/);
  assert.throws(() => catalog("a:['{n}','{m}']"), /Placeholder/);
  catalog("a:['{a} {b}','{b} {a}']");
});

test('missing keys fail in markup, formatters and aliases with conditional arguments', () => {
  const keys = new Map([['uiCaptions', new Set(['ok'])]]);
  assert.throws(() => checkReferences('<p data-ui="gone">', script(''), keys), /uiCaptions.gone/);
  assert.throws(() => checkReferences('', script("uiNote(node, 'gone')"), keys), /uiCaptions.gone/);
  assert.throws(() => checkReferences('', script("{const t=uiText; t(a?'ok':'gone')}"), keys), /uiCaptions.gone/);
});
