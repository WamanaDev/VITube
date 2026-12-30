#pragma once

// Conta ao tocador o que toca. So no YouTube Music e so na pagina principal.
static const wchar_t RELATO[] = LR"JS(
(() => {
  if (window !== window.top || location.hostname !== 'music.youtube.com') return;
  let ultimo = '';
  const relatar = () => {
    const v = document.querySelector('video');
    const p = document.getElementById('movie_player');
    const m = navigator.mediaSession && navigator.mediaSession.metadata;
    let id = '', lista = '';
    try { id = (p.getVideoData() || {}).video_id || ''; } catch (e) {}
    try { lista = p.getPlaylistId() || ''; } catch (e) {}
    if (!lista) lista = new URLSearchParams(location.search).get('list') || '';
    const pronto = v && v.currentSrc && id;
    const limpar = s => (s || '').replace(/\s+/g, ' ');
    const r = [pronto ? (v.paused ? 'pausado' : 'tocando') : 'vazio', limpar(m && m.title), limpar(m && m.artist),
               id, lista, !pronto ? 0 : p.classList.contains('ad-showing') ? -1 : Math.floor(v.currentTime), p && p.getVolume ? Math.round(p.getVolume()) : -1].join('\n');
    if (r !== ultimo) { ultimo = r; window.chrome.webview.postMessage(r); }
  };
  for (const e of ['play', 'pause', 'loadedmetadata', 'volumechange']) document.addEventListener(e, relatar, true);
  setInterval(relatar, 1000);
})();
)JS";
