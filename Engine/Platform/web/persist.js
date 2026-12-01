// Strata Engine - Canyon Lake Labs
// Browser storage: mount IndexedDB at /persist (projects, saves, settings, editor layout).
Module.preRun = Module.preRun || [];
Module.preRun.push(function () {
  addRunDependency('strata-idbfs');
  FS.mkdir('/persist');
  FS.mount(IDBFS, {}, '/persist');
  FS.syncfs(true, function (err) {
    if (err) console.warn('IndexedDB load failed', err);
    removeRunDependency('strata-idbfs');
  });
  var busy = false, flush = function () {
    if (busy) return; busy = true;
    FS.syncfs(false, function (err) { busy = false; if (err) console.warn('IndexedDB save failed', err); });
  };
  setInterval(flush, 3000);
  window.addEventListener('pagehide', flush);
  document.addEventListener('visibilitychange', function () { if (document.hidden) flush(); });
  Module.strataFlush = flush;
  Module.FS = FS;
});
