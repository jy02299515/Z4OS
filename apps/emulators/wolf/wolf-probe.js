// 由 wolf-host.js 注入到 index.html 末尾的诊断脚本（可随时移除，不影响游戏）
(function () {
  if (window.__z4probe) return;
  window.__z4probe = 1;
  var seq = 0;
  function send(m) {
    var url = '/__log?m=' + encodeURIComponent(String(m).slice(0, 400)) + '&n=' + (++seq);
    try { var im = new Image(); im.src = url; } catch (e) {}
    try { if (navigator.sendBeacon) navigator.sendBeacon(url); } catch (e) {}
  }
  var oe = console.error, ow = console.warn;
  console.error = function () { send('console.error: ' + Array.prototype.join.call(arguments, ' ')); oe.apply(console, arguments); };
  console.warn  = function () { send('console.warn: '  + Array.prototype.join.call(arguments, ' ')); ow.apply(console, arguments); };
  window.addEventListener('error', function (e) {
    send('window.error: ' + (e.message || '') + ' @ ' + (e.filename || '') + ':' + (e.lineno || 0));
  });
  window.addEventListener('unhandledrejection', function (e) { send('rejection: ' + String(e.reason)); });
  function el(id) { var n = document.getElementById(id); return n ? (n.innerText || n.textContent || '').trim() : '(none)'; }
  var n = 0;
  setInterval(function () {
    n++;
    if (n > 20) return;
    send('state#' + n + ' title=[' + el('title') + '] touch=[' + el('touchtostart') + '] err=[' + el('bwoditorerror') + ']');
  }, 2500);
  send('probe installed');
})();
