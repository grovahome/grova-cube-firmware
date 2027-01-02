// A background poll may still be returning the previous fixture. Check the
// lock and start a fresh request in one browser turn, with time for both
// request deadlines. An intentional offline response must never be retried.
module.exports = async (page, {wifi = false} = {}) => {
  // Return false synchronously while busy. A Promise resolving to false
  // already looks truthy to the Playwright polling loop.
  const done = await page.waitForFunction(setup => {
    if (setup ? refreshing : statusBusy) return false;
    return refresh().then(() => true);
  }, wifi, {timeout: 15000});
  await done.dispose();
};
