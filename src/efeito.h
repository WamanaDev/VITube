// A musica saindo de um radio do cenario: caixa pequena, volume, lado e um pouco de eco. Mexe so no som que sai da
// pagina; o que toca, os anuncios e o volume escolhido continuam como o YouTube manda. No carro e no fone, sem efeito.
#pragma once

static const wchar_t EFEITO[] = LR"JS(
(() => {
  if (window !== window.top || location.hostname !== 'music.youtube.com') return;
  let c, no, preso;
  const criar = (tipo, props, params) => {
    const n = c['create' + tipo]();
    Object.assign(n, props);
    for (const k in params) n[k].value = params[k];
    return n;
  };
  const sala = () => {
    const s = c.sampleRate, n = Math.floor(s * 0.45), b = c.createBuffer(2, n, s);
    for (let k = 0; k < 2; k++) {
      const d = b.getChannelData(k);
      for (let i = Math.floor(s * 0.008); i < n; i++) d[i] = (Math.random() * 2 - 1) * Math.exp(-i / (s * 0.09));
    }
    return b;
  };
  const montar = () => {
    no = {
      entrada: c.createGain(),
      seco: c.createGain(),
      mono: criar('Gain', {channelCount: 1, channelCountMode: 'explicit'}, {}),
      grave: criar('BiquadFilter', {type: 'highpass'}, {frequency: 190, Q: 0.7}),
      corpo: criar('BiquadFilter', {type: 'peaking'}, {frequency: 1500, Q: 0.8, gain: 4}),
      agudo: criar('BiquadFilter', {type: 'lowpass'}, {frequency: 6000, Q: 0.6}),
      lado: c.createStereoPanner(),
      sala: criar('Convolver', {buffer: sala()}, {}),
      eco: criar('Gain', {}, {gain: 0}),
      saida: criar('Gain', {}, {gain: 0}),
    };
    no.entrada.connect(no.seco).connect(c.destination);
    no.entrada.connect(no.mono).connect(no.grave).connect(no.corpo).connect(no.agudo).connect(no.lado).connect(no.saida);
    no.agudo.connect(no.sala).connect(no.eco).connect(no.saida).connect(c.destination);
  };
  // GANHO, LONGE: de 0 a 1; LADO: de -1 a 1. GANHO negativo: sem efeito.
  window.__vt = {
    radio(ganho, lado, longe) {
      const com = ganho >= 0, v = document.querySelector('video');
      if (!v || (!c && !com)) return;
      if (!c) {
        c = new AudioContext();
        c.onstatechange = () => { if (c.state !== 'running' && c.state !== 'closed') c.resume(); };  // sem isto a musica ficaria muda
      }
      // parado, ele calaria a musica: so prende o video com ele rodando
      if (c.state !== 'running') { c.resume(); if (!no) return; }
      if (!no) montar();
      if (preso !== v) {
        try { c.createMediaElementSource(v).connect(no.entrada); } catch (e) { return; }
        preso = v;
      }
      const ir = (p, x) => p.setTargetAtTime(x, c.currentTime, 0.1);
      ir(no.seco.gain, com ? 0 : 1);
      ir(no.saida.gain, com ? ganho : 0);
      if (!com) return;
      ir(no.lado.pan, lado);
      ir(no.agudo.frequency, 6500 - 4300 * longe);
      ir(no.eco.gain, 0.10 + 0.45 * longe);
    },
    estado: () => ({contexto: c && c.state, preso: !!preso, no}),
  };
})();
)JS";
