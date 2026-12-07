// Simulateur en ligne du WakeBar Clock : pont entre les pages et le cœur du firmware
// compilé en WebAssembly (simu.js, produit par simulateur/web/construire.py).
//
// Les deux pages (la façade simulée et la vraie page de réglage du firmware) parlent à
// l'API du réveil avec fetch('/api/...'). Ici, fetch() est remplacé pour ces chemins :
// la requête va à sim_requete(), dans le même cœur que celui du firmware. Les autres
// adresses passent normalement.
//
// La page de réglage est dans un cadre (iframe) : elle utilise le cœur de la page
// parente, pour que les deux montrent le même réveil.
(function () {
  'use strict';
  var base = document.currentScript.src;
  var pret = null;
  try {
    if (window.parent !== window && window.parent.wbSimu) pret = window.parent.wbSimu;
  } catch (e) { /* page ouverte seule */ }
  if (!pret) {
    pret = new Promise(function (ok, ko) {
      var s = document.createElement('script');
      s.src = new URL('simu.js', base).href;
      s.onload = ok;
      s.onerror = ko;
      document.head.appendChild(s);
    }).then(function () {
      return WakeBarSimu();
    }).then(function (m) {
      return m.cwrap('sim_requete', 'string', ['string', 'string', 'string']);
    });
    window.wbSimu = pret;
  }

  var API = /^\/(api|sim|maj)(\/|\?|$)/;
  var vrai = window.fetch.bind(window);
  window.fetch = function (url, options) {
    var u = typeof url === 'string' ? url : url.url;
    if (!API.test(u)) return vrai(url, options);
    options = options || {};
    var corps = options.body;
    if (corps == null || corps instanceof FormData || corps instanceof Blob) corps = '';
    return pret.then(function (requete) {
      var t = requete((options.method || 'GET').toUpperCase(), u, String(corps));
      var i = t.indexOf('\n'), j = t.indexOf('\n', i + 1);
      return new Response(t.slice(j + 1), {
        status: parseInt(t.slice(0, i), 10),
        headers: { 'Content-Type': t.slice(i + 1, j) }
      });
    });
  };
})();
