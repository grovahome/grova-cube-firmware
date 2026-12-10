// Complete one status request that started after the mocked data changed.
module.exports = page => page.evaluate(async () => {
  while (statusBusy) await new Promise(requestAnimationFrame);
  return refresh();
});
