// O que roda dentro da pagina para o celular real: conta em dados o que ela ja esta mostrando (capas, titulos, fila) e
// aperta os botoes dela. Nao faz pedidos ao YouTube por conta propria e nao le conta nem cookies.
#pragma once
static const wchar_t LEITOR[] = LR"JS(
(() => {
  if (window !== window.top || location.hostname !== 'music.youtube.com' || window.__rd) return;
  const q = (s, e = document) => [...e.querySelectorAll(s)];
  const curto = (s, n = 160) => (s || '').replace(/\s+/g, ' ').trim().slice(0, n);
  const txt = o => !o ? '' : curto(o.simpleText || (o.runs || []).map(r => r.text).join(''));
  const aparece = e => e.getClientRects().length > 0 && !e.closest('ytmusic-player-page');
  // Cada item e lembrado pelos dados dele: a pagina reaproveita os elementos para outras musicas.
  const numeros = new WeakMap();
  let ultimo = 0;
  const numero = d => { if (!numeros.has(d)) numeros.set(d, ++ultimo); return numeros.get(d); };
  const fotos = o => {
    if (!o || typeof o !== 'object') return null;
    if (Array.isArray(o.thumbnails)) return o.thumbnails;
    for (const k of ['thumbnail', 'musicThumbnailRenderer', 'croppedSquareThumbnailRenderer', 'thumbnailRenderer', 'foregroundThumbnail', 'straplineThumbnail']) {
      const f = fotos(o[k]);
      if (f) return f;
    }
    return null;
  };
  const foto = (o, lado = 226) => {
    const f = fotos(o) || [];
    const u = (f.find(x => x.width >= lado) || f[f.length - 1] || {}).url || '';
    return /^https:\/\/([a-z0-9-]+\.)*(googleusercontent|ytimg|ggpht)\.com\//.test(u) ? u.replace(/=w\d+-h\d+/, '=w' + lado + '-h' + lado) : '';
  };
  const redonda = o => /CIRCLE/.test(JSON.stringify((o || {}).musicThumbnailRenderer || {}).slice(-400));
  const LINHA = 'ytmusic-responsive-list-item-renderer', CAPA = 'ytmusic-two-row-item-renderer', VARIAS = 'ytmusic-multi-row-list-item-renderer';
  const CARTAO = 'ytmusic-card-shelf-renderer', FILA = 'ytmusic-player-queue-item', FITA = 'ytmusic-chip-cloud-chip-renderer';
  const coluna = c => txt((c.musicResponsiveListItemFlexColumnRenderer || c.musicResponsiveListItemFixedColumnRenderer || {}).text);
  const tocavel = d => {
    const o = ((d.overlay || d.thumbnailOverlay || {}).musicItemThumbnailOverlayRenderer || {}).content || {};
    return !!(o.musicPlayButtonRenderer || {}).playNavigationEndpoint;
  };
  const item = e => {
    const d = e.data;
    if (!d) return null;
    let t, s, abre;
    const i = { i: numero(d) };
    if (e.matches(LINHA)) {
      const c = (d.flexColumns || []).map(coluna).concat((d.fixedColumns || []).map(coluna));
      t = c[0];
      s = c.slice(1).filter(Boolean).join(' • ');
      abre = !!(d.navigationEndpoint || {}).browseEndpoint;
      if (/GREY_OUT/.test(d.musicItemRendererDisplayPolicy || '')) i.x = 1;
      i.v = (d.playlistItemData || {}).videoId;
      i.c = foto(d.thumbnail, 120);
    } else if (e.matches(CARTAO)) {
      t = txt(d.title);
      s = txt(d.subtitle);
      abre = !!((((d.title || {}).runs || [])[0] || {}).navigationEndpoint || {}).browseEndpoint;
      i.c = foto(d.thumbnail);
    } else {
      t = txt(d.title);
      s = txt(d.subtitle);
      abre = !!(d.navigationEndpoint || {}).browseEndpoint;
      i.v = ((d.navigationEndpoint || {}).watchEndpoint || {}).videoId;
      i.c = foto(d.thumbnailRenderer || d.thumbnail);
    }
    if (!t) return null;
    i.t = t;
    i.s = s;
    if (abre) i.a = 1;
    if (abre && tocavel(d)) i.p = 1;
    if (redonda(d.thumbnailRenderer || d.thumbnail)) i.r = 1;
    return i;
  };
  const titulo = e => {
    const d = e.data || {}, h = d.header || {};
    return txt(d.title) || txt((h.musicCarouselShelfBasicHeaderRenderer || h.gridHeaderRenderer || h.musicSideAlignedItemRenderer || {}).title) ||
      curto(((h.musicSideAlignedItemRenderer || {}).startItems || []).map(x => txt((x.musicSortFilterButtonRenderer || {}).title)).join(' '));
  };
  const PRATELEIRA = 'ytmusic-carousel-shelf-renderer,ytmusic-shelf-renderer,ytmusic-playlist-shelf-renderer,ytmusic-grid-renderer,' + CARTAO;
  const CABECA = 'ytmusic-responsive-header-renderer,ytmusic-immersive-header-renderer,ytmusic-visual-header-renderer,ytmusic-detail-header-renderer';
  const BOTAO = 'ytmusic-play-button-renderer,yt-button-renderer,yt-button-shape,button-view-model';
  const cabeca = () => {
    const e = q(CABECA).find(aparece);
    if (!e || !e.data) return null;
    const d = e.data, r = { t: txt(d.title), s: [txt(d.straplineTextOne), txt(d.subtitle), txt(d.secondSubtitle)].filter(Boolean).join(' • '), c: foto(d.thumbnail || d.foregroundThumbnail, 400) };
    if (tocarTudo(e)) r.p = 1;
    if (aleatorio(e)) r.z = 1;
    return r.t ? r : null;
  };
  const rotulo = b => [b.getAttribute('aria-label'), b.title, b.innerText].join(' ');
  const tocarTudo = e => e.querySelector('ytmusic-play-button-renderer') || q('button,a', e).find(b => /^\s*(tocar|reproduzir|play)\b/i.test(rotulo(b)));
  const aleatorio = e => q('button,a', e).find(b => /aleat[oó]ri|shuffle/i.test(rotulo(b)));
  const pagina = () => {
    const secoes = [];
    let total = 0;
    const por = (t, es) => {
      const itens = es.slice(0, 200).map(item).filter(Boolean);
      total += itens.length;
      if (itens.length) secoes.push({ t, f: es[0].matches(CAPA) ? 'capas' : 'lista', itens });
    };
    for (const p of q(PRATELEIRA)) {
      if (total > 400) break;
      if (!aparece(p) || p.parentElement.closest(PRATELEIRA)) continue;
      const es = q([LINHA, CAPA, VARIAS].join(','), p);
      if (p.matches(CARTAO)) {
        const i = item(p);
        if (i) secoes.push({ t: '', f: 'destaque', itens: [i] });
      }
      if (es.length) por(p.matches(CARTAO) ? '' : titulo(p), es);
    }
    // na busca filtrada os itens podem estar fora de uma prateleira
    const soltos = q([LINHA, CAPA, VARIAS].join(',')).filter(e => aparece(e) && !e.closest(PRATELEIRA));
    if (soltos.length) por('', soltos);
    const fitas = q(FITA).filter(aparece).map(e => e.data && { i: numero(e.data), t: txt(e.data.text), l: e.data.isSelected || e.hasAttribute('is-selected') ? 1 : 0 }).filter(f => f && f.t).slice(0, 24);
    // com o player aberto o endereco e /watch, mas a pagina de musicas continua por baixo
    if (location.pathname !== '/watch') lugar = { rota: location.pathname, busca: curto(new URLSearchParams(location.search).get('q')) };
    // retomando a ultima musica o site abre so o player, sem nenhuma pagina por baixo
    else if (!secoes.length && !cabeca() && Date.now() - pediuInicio > 5000) { pediuInicio = Date.now(); ir('inicio'); }
    return { ...lugar, cabeca: cabeca(), fitas, secoes, entrar: !!document.querySelector('ytmusic-nav-bar a[href*="ServiceLogin"]') };
  };
  const barra = s => document.querySelector('ytmusic-player-bar ' + s);
  const agora = () => {
    const v = document.querySelector('video'), p = document.getElementById('movie_player');
    const m = navigator.mediaSession && navigator.mediaSession.metadata;
    let id = '';
    try { id = (p.getVideoData() || {}).video_id || ''; } catch (e) {}
    if (!v || !v.currentSrc || !id) return null;
    const anuncio = p.classList.contains('ad-showing');
    const arte = m && m.artwork && m.artwork.length ? foto({ thumbnails: [{ url: m.artwork[m.artwork.length - 1].src }] }, 544) : '';
    const g = barra('ytmusic-like-button-renderer');
    const bar = document.querySelector('ytmusic-player-bar');
    return { v: id, t: curto(m && m.title), a: curto(m && m.artist), al: curto(m && m.album), c: arte, pos: Math.floor(v.currentTime), dur: Math.floor(v.duration) || 0,
      toca: !v.paused, anuncio, vol: p.getVolume ? Math.round(p.getVolume()) : -1, gostei: g ? g.getAttribute('like-status') === 'LIKE' : false,
      repetir: (bar && bar.getAttribute('repeat-mode')) || 'NONE' };
  };
  const fila = () => q(FILA).filter(e => e.data && !e.closest('#counterpart-renderer')).slice(0, 120).map(e => {
    const d = e.data;
    return { i: numero(d), t: txt(d.title), s: txt(d.shortBylineText || d.longBylineText), d: txt(d.lengthText), c: foto(d.thumbnail, 120), v: d.videoId, n: e.hasAttribute('selected') ? 1 : 0 };
  }).filter(x => x.t);
  const achar = n => q([LINHA, CAPA, VARIAS, CARTAO, FILA, FITA].join(',')).find(e => e.data && numeros.get(e.data) === n);
  let pediuInicio = 0, lugar = { rota: '/', busca: '' };
  // Pede a pagina ao proprio site, como os links dele fazem: sem recarregar, e a musica continua.
  const ir = (onde, texto) => {
    const endpoint = onde === 'buscar' ? { searchEndpoint: { query: texto } }
      : { browseEndpoint: { browseId: onde === 'inicio' ? 'FEmusic_home' : 'FEmusic_library_landing' } };
    const a = document.querySelector('ytmusic-app');
    if (a) a.dispatchEvent(new CustomEvent('yt-navigate', { bubbles: true, composed: true, detail: { endpoint } }));
  };
  const espera = ms => new Promise(r => setTimeout(r, ms));
  // Abrir e fechar o player deixa paginas /watch no historico: pula essas e a repeticao da atual.
  const voltar = async () => {
    fecharTocador();
    await espera(150);
    const de = lugar.rota + '|' + lugar.busca;
    for (let n = 0; n < 6; n++) {
      const antes = location.href;
      history.back();
      for (let k = 0; k < 8 && location.href === antes; k++) await espera(100);
      if (location.href === antes) break;
      if (location.pathname === '/watch') continue;
      if (location.pathname + '|' + curto(new URLSearchParams(location.search).get('q')) !== de) { await espera(100); fecharTocador(); return; }
    }
    ir('inicio');
  };
  const fecharTocador = () => {  // para a pagina de musicas continuar valendo por baixo
    const l = document.querySelector('ytmusic-player-bar'), b = barra('.toggle-player-page-button');
    if (l && b && l.hasAttribute('player-page-open')) b.click();
  };
  const tocar = e => {
    const b = e.querySelector('ytmusic-play-button-renderer');
    if (b) b.click();
    return !!b;
  };
)JS" LR"JS(
  window.__rd = {
    agora, pagina, fila, voltar, ir,
    escolher(n, soTocar) {
      const e = achar(n);
      if (!e) return false;
      if (e.matches(FITA)) { (e.querySelector('a,button') || e).click(); return true; }
      if (e.matches(FILA)) return tocar(e);
      const i = item(e) || {};
      if (soTocar || !i.a) { if (tocar(e)) return true; }
      else fecharTocador();
      const a = e.querySelector('a.yt-simple-endpoint[href]:not([aria-hidden]),a[href]');
      if (a) a.click();
      return !!a;
    },
    tudo(misturado) {
      const e = q(CABECA).find(aparece), b = e && (misturado ? aleatorio(e) : tocarTudo(e));
      if (b) b.click();
      return !!b;
    },
    apertar(o) {
      const b = o === 'gostei' ? q('ytmusic-player-bar ytmusic-like-button-renderer button').find(x => !/n[aã]o gostei|dislike/i.test(rotulo(x)) || x.closest('.like'))
        : barra(o === 'repetir' ? '.repeat button,.repeat' : '.shuffle button,.shuffle');
      if (b) b.click();
      return !!b;
    },
    continuar() { const s = document.scrollingElement; s.scrollTo(0, s.scrollHeight); return s.scrollHeight; }
  };
})();
)JS";
