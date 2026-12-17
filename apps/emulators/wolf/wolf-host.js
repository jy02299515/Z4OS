// WOLF RPG Editor（Browser Woditor 网页导出）NW.js 宿主
//
// 只负责开一个全屏窗口指向本地 HTTP 服务（z4serve 独立进程）。
//
// 为什么 HTTP 服务必须独立进程：
//   Browser Woditor 用【同步 XHR】读 asset_manifest.json 和资源。同步 XHR 会阻塞
//   调用它的主线程；如果服务也跑在同一个 NW.js 主线程里，响应永远处理不了 → 死锁
//   （表现为永远停在"准备中"）。用独立进程就完全没这个问题。
//
// 环境变量：Z4OS_WOLF_PORT（默认 4177）、Z4OS_WOLF_SHOT/_DELAY（调试截图）
'use strict';
const fs = require('fs');

const PORT = parseInt(process.env.Z4OS_WOLF_PORT || '4177', 10);
const URL_ = 'http://127.0.0.1:' + PORT + '/';
const LOG = process.env.Z4OS_WOLF_HTTPLOG || '/tmp/wolf-host.log';

function log(m) {
  try { fs.appendFileSync(LOG, '[host] ' + m + '\n'); } catch (e) {}
}

log('opening ' + URL_);

// 按键→点击桥接：uinput 的鼠标按键到不了 Wayland/Chromium，但键盘事件可以。
// A 键（gptokeyb 映射成 Pause）在这里被转成一次真实点击，位置用当前鼠标坐标。
const BRIDGE = `(function(){
  if (window.__z4click) return 'already';
  window.__z4click = 1;
  var pos = { x: Math.round(innerWidth / 2), y: Math.round(innerHeight / 2) };
  ['mousemove','pointermove'].forEach(function(t){
    document.addEventListener(t, function(e){ pos.x = e.clientX; pos.y = e.clientY; }, true);
  });
  function clickAt(x, y) {
    var t = document.elementFromPoint(x, y) || document.body;
    ['mousedown','mouseup','click'].forEach(function(type){
      t.dispatchEvent(new MouseEvent(type, { bubbles:true, cancelable:true, view:window, clientX:x, clientY:y, button:0 }));
    });
    ['touchstart','touchend'].forEach(function(type){
      try { t.dispatchEvent(new TouchEvent(type, { bubbles:true, cancelable:true })); } catch (e) {}
    });
    return (t.id || t.tagName || '?');
  }
  window.__z4clickAt = clickAt;
  window.addEventListener('keydown', function(e){
    if (e.key === 'Pause' || e.code === 'Pause' || e.keyCode === 19) {
      var who = clickAt(pos.x, pos.y);
      try { var i = new Image(); i.src = '/__log?m=' + encodeURIComponent('bridge click at ' + Math.round(pos.x) + ',' + Math.round(pos.y) + ' -> ' + who); } catch (er) {}
    }
  }, true);
  return 'installed';
})()`;

let win = null;
win = nw.Window.open(URL_, {
  width: 1024,
  height: 768,
  fullscreen: true,
  frame: false,
  position: 'center',
  title: 'WOLF',
}, (w) => {
  log('window callback');
  const shot = process.env.Z4OS_WOLF_SHOT;
  if (shot && w) {
    const delay = parseInt(process.env.Z4OS_WOLF_SHOT_DELAY || '15', 10) * 1000;
    setTimeout(() => {
      try {
        w.capturePage((buf) => {
          try { fs.writeFileSync(shot, buf); log('screenshot ' + buf.length + ' bytes -> ' + shot); }
          catch (e2) { log('screenshot write failed: ' + e2.message); }
        }, { format: 'png' });
      } catch (e) { log('capturePage failed: ' + e.message); }
    }, delay);
  }
  // 页面可能还没加载完，轮询注入（现在服务在独立进程，主线程不会再被同步 XHR 卡死）
  let tries = 0;
  const timer = setInterval(() => {
    if (++tries > 90) { clearInterval(timer); log('bridge: give up'); return; }
    try {
      const r = w.eval(null, BRIDGE);
      if (r) { clearInterval(timer); log('bridge injected: ' + r); }
    } catch (e) { /* 页面还没就绪 */ }
  }, 1000);

  w.on('closed', () => process.exit(0));
});

if (win && typeof win.on === 'function') win.on('closed', () => process.exit(0));
