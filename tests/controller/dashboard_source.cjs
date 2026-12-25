// Keep browser fixtures on the same raw HTML bytes as the embedded dashboard.
const fs = require('node:fs');
const path = require('node:path');
const current = path.resolve(__dirname, '../../src/controller/page.h');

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

function loadDashboard(file = current) {
  return dashboardFromHeader(fs.readFileSync(file, 'utf8'));
}

module.exports = {dashboardFromHeader, loadDashboard};
