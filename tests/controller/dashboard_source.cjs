// Keep browser fixtures and archived S3 diagnostics on the exact firmware HTML.
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const root = path.resolve(__dirname, '../..');
const directory = 'src/controller/dashboard/';
const current = path.join(root, directory, 'index.json');

// Older --before fixtures and revisions through .569 stored a single C++ literal.
function dashboardFromHeader(source) {
  const opening = 'R"HTML(';
  const closing = ')HTML"';
  const start = source.indexOf(opening);
  const end = source.indexOf(closing);
  if (start < 0 || end < start + opening.length ||
      start !== source.lastIndexOf(opening) || end !== source.lastIndexOf(closing)) {
    throw new Error('Expected exactly one complete embedded dashboard');
  }
  return source.slice(start + opening.length, end);
}

function assemble(index, read) {
  const names = JSON.parse(index);
  if (!Array.isArray(names) || !names.length || new Set(names).size !== names.length ||
      !names.every(name => typeof name === 'string' && /^[a-z][a-z0-9-]*\.(html|css|js)$/.test(name))) {
    throw new Error('Invalid dashboard index');
  }
  return names.map(name => {
    const source=read(name).replace(/\r\n?/g, '\n');
    if(name.endsWith('.js')&&!['`','/*','\\\n'].some(marker=>source.includes(marker)))
      return source.replace(/^[ \t]*\/\/ [^\n]*/gm,'');
    return source;
  }).join('');
}

function loadDashboard(file = current) {
  const source = fs.readFileSync(file, 'utf8');
  if (!file.endsWith('.json')) return dashboardFromHeader(source);
  return assemble(source, name => fs.readFileSync(path.join(path.dirname(file), name), 'utf8'));
}

function dashboardAtRevision(revision) {
  if (!/^[a-f0-9]{7,40}$/.test(revision)) throw new Error('Expected a Git revision hash');
  const git = (...args) => execFileSync('git', args, {cwd: root, encoding: 'utf8'});
  const read = name => git('show', revision + ':' + name);
  const index = directory + 'index.json';
  if (!git('ls-tree', '--name-only', revision, '--', index)) {
    return dashboardFromHeader(read('src/controller/page.h'));
  }
  return assemble(read(index), name => read(directory + name));
}

module.exports = {dashboardFromHeader, loadDashboard, dashboardAtRevision};
