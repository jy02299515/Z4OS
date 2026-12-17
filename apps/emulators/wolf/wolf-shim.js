// 垫片：把对 asset_manifest.json 的【同步】XHR 用内联数据直接返回。
// 原因：NW.js 里页面的同步 XHR 会锁死主线程（读网卡请求都发不出去），
// 导致 Browser Woditor 永远停在"准备中"。内联后不再发网络请求。
(function () {
  var M = window.__Z4_MANIFEST_TEXT;
  if (!M) return;
  var oOpen = XMLHttpRequest.prototype.open;
  var oSend = XMLHttpRequest.prototype.send;
  XMLHttpRequest.prototype.open = function (m, u, a) {
    this.__z4url = String(u || '');
    this.__z4async = (a !== false);
    return oOpen.apply(this, arguments);
  };
  XMLHttpRequest.prototype.send = function (b) {
    if (!this.__z4async && /asset_manifest\.json/i.test(this.__z4url)) {
      try {
        Object.defineProperty(this, 'status', { value: 200, configurable: true });
        Object.defineProperty(this, 'statusText', { value: 'OK', configurable: true });
        Object.defineProperty(this, 'responseText', { value: M, configurable: true });
        Object.defineProperty(this, 'response', { value: M, configurable: true });
        Object.defineProperty(this, 'responseURL', { value: this.__z4url, configurable: true });
        this.readyState = 4;
        if (typeof this.onreadystatechange === 'function') this.onreadystatechange();
        if (typeof this.onload === 'function') this.onload();
      } catch (e) {}
      return;
    }
    return oSend.apply(this, arguments);
  };
  try {
    var send2 = function (m) { var i = new Image(); i.src = '/__log?m=' + encodeURIComponent(m) + '&n=' + Math.random(); };
    send2('shim installed');
  } catch (e) {}
})();
