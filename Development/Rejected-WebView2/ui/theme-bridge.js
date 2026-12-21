// Translation layer: supported Chrome/Chromium theme fields -> IE Reborn native theme format.
// Called by the host when importing a Chrome theme manifest.
(function () {
  function translate(manifest) {
    var t = manifest && manifest.theme || {};
    var colors = t.colors || {};
    var map = {
      toolbar: 'toolbar',
      frame: 'frame',
      tab_background_text: 'text',
      toolbar_text: 'text',
      accent_color: 'accent',
      bookmark_bar: 'favoritesBar',
      ntp_background: 'newTabBackground'
    };
    var out = { id: '', name: manifest.name || 'Imported theme', colors: {}, images: {} };
    Object.keys(colors).forEach(function (k) {
      var target = map[k] || k;
      if (/^#[0-9a-fA-F]{6,8}$/.test(colors[k])) out.colors[target] = colors[k];
    });
    Object.keys(t.images || {}).forEach(function (k) {
      if (/^theme_/.test(k)) out.images[k.replace(/^theme_/, '')] = t.images[k];
    });
    if (!out.colors.tabActive) out.colors.tabActive = out.colors.toolbar || '#f0f0f0';
    if (!out.colors.tabInactive) out.colors.tabInactive = '#dadbdc';
    if (!out.colors.addressBar) out.colors.addressBar = '#ffffff';
    if (!out.colors.menu) out.colors.menu = '#ffffff';
    return out;
  }
  if (window.chrome && chrome.webview) {
    chrome.webview.addEventListener('message', function (e) {
      if (e.data && e.data.translateTheme) chrome.webview.postMessage({ translatedTheme: translate(e.data.manifest) });
    });
  }
  window.ierbTranslateTheme = translate;
})();
