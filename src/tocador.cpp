// Tocador do VITube: o YouTube Music oficial num WebView2, fora do processo do jogo.
//
// Aberto pelo usuario (dois cliques): mostra a janela, para entrar na conta e escolher a musica.
// Aberto pelo mod (--jogo PID): fica escondido, obedece a ponte e fecha junto com o jogo.
// Usa a identificacao padrao do navegador. Nao le senha nem cookies, nao mexe em anuncios e nao baixa nada.
//
// O app (site.html) e um so, no celular do jogo e no celular real: mostra em dados o que a pagina do YouTube Music ja esta
// mostrando (leitor.h) e aperta os botoes dela. No jogo ele roda num segundo navegador do mesmo processo, desenhado em
// imagens (espelho.cpp); no celular real, pela rede de casa (remoto.cpp).
//
// Teste sem o jogo: --perfil PASTA usa outro perfil, --mudo nunca faz som, --local atende so este computador.
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wrl.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "WebView2.h"
#include "WebView2EnvironmentOptions.h"
#include "efeito.h"
#include "espelho.h"
#include "leitor.h"
#include "ponte.h"
#include "qr.h"
#include "remoto.h"

using namespace Microsoft::WRL;

static constexpr wchar_t CLASSE[] = L"RadioYouTubeTocador";
static constexpr UINT MSG_MOSTRAR = WM_APP + 1;
static constexpr UINT MSG_ACAO = WM_APP + 2;
static constexpr UINT_PTR RELOGIO = 1;
static constexpr UINT CALMO_MS = 250, RADIO_MS = 80, RAPIDO_MS = 30;  // o relogio, sem e com alguem olhando a tela
static constexpr UINT MENU_CELULAR = 1;
static constexpr ULONGLONG JOGO_PARADO_MS = 4000;  // sem quadro novo: jogo pausado, carregando ou travado

static HWND g_janela;
static ComPtr<ICoreWebView2Controller> g_controle;
static ComPtr<ICoreWebView2> g_pagina;
static ComPtr<ICoreWebView2Environment> g_ambiente;
static ComPtr<ICoreWebView2Controller> g_appControle;  // o app do celular do jogo (site.html); so existe depois de aberto uma vez
static ComPtr<ICoreWebView2> g_app;
static bool g_appPedido, g_appPronto;
static Ponte* g_ponte;
static HANDLE g_jogo;
static LONG g_jogoPid;
static std::wstring g_pasta;
static bool g_sempreMudo;
static bool g_visivel;
static bool g_alvo;             // o jogo quer musica
static bool g_pendente = true;  // a pagina ainda nao esta como o jogo quer
static ULONGLONG g_ultimaOrdem;
static ULONGLONG g_ultimaGravacao;
static ULONGLONG g_erroEm;    // quando a pagina falhou; 0: esta boa
static std::wstring g_video, g_lista;
static long g_posicao;
static std::wstring g_retomarVideo;  // musica da vez anterior, para voltar ao ponto em que parou
static long g_retomarPosicao;
static bool g_appAntes;
static bool g_local;
static std::string g_agora = "null";  // a musica, para o celular real
static ULONGLONG g_lerEm;             // ler a pagina de novo ja, depois de um pedido dele
static bool g_remoto, g_remotoFalhou;
static std::string g_endereco;  // do controle pelo celular real

static void anotar(const std::wstring& texto) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t hora[32];
    swprintf_s(hora, L"%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
    const std::wstring linha = hora + texto + L"\r\n";
    std::string bytes(linha.size() * 4, '\0');
    const int n = WideCharToMultiByte(CP_UTF8, 0, linha.data(), static_cast<int>(linha.size()), bytes.data(),
                                      static_cast<int>(bytes.size()), nullptr, nullptr);
    HANDLE f = CreateFileW((g_pasta + L"\\tocador.log").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD escritos;
    WriteFile(f, bytes.data(), n, &escritos, nullptr);
    CloseHandle(f);
}

static void falhou(const wchar_t* onde, HRESULT hr) {
    wchar_t m[160];
    swprintf_s(m, L"FALHOU %s 0x%08X", onde, static_cast<unsigned>(hr));
    anotar(m);
    InterlockedExchange(&g_ponte->estado, ESTADO_ERRO);
}

// ---- a musica da vez anterior ----

static bool idValido(const std::wstring& id) {
    return !id.empty() && id.size() < 80 && id.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::wstring::npos;
}

static std::wstring arquivoUltima() { return g_pasta + L"\\ultima.ini"; }

static void gravarUltima() {
    if (!idValido(g_video)) return;
    const std::wstring a = arquivoUltima();
    WritePrivateProfileStringW(L"ultima", L"video", g_video.c_str(), a.c_str());
    WritePrivateProfileStringW(L"ultima", L"lista", idValido(g_lista) ? g_lista.c_str() : L"", a.c_str());
    WritePrivateProfileStringW(L"ultima", L"posicao", std::to_wstring(g_posicao).c_str(), a.c_str());
    g_ultimaGravacao = GetTickCount64();
}

static std::wstring enderecoInicial() {
    const std::wstring a = arquivoUltima();
    wchar_t video[96], lista[96];
    GetPrivateProfileStringW(L"ultima", L"video", L"", video, 96, a.c_str());
    GetPrivateProfileStringW(L"ultima", L"lista", L"", lista, 96, a.c_str());
    if (!idValido(video)) return L"https://music.youtube.com/";
    g_retomarVideo = video;
    g_retomarPosicao = static_cast<long>(GetPrivateProfileIntW(L"ultima", L"posicao", 0, a.c_str()));
    std::wstring e = std::wstring(L"https://music.youtube.com/watch?v=") + video;
    if (idValido(lista)) e += std::wstring(L"&list=") + lista;
    return e;
}

// ---- a pagina ----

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

static void rodar(const std::wstring& corpo) {
    if (!g_pagina) return;
    const std::wstring js = L"(()=>{const p=document.getElementById('movie_player'),v=document.querySelector('video');try{" + corpo + L"}catch(e){}})()";
    g_pagina->ExecuteScript(js.c_str(), nullptr);
}

static void rodarLeitor(const std::wstring& corpo) {
    if (g_pagina) g_pagina->ExecuteScript((L"window.__rd&&__rd." + corpo).c_str(), nullptr);
}

static void rodarApp(const wchar_t* corpo) {
    if (g_app) g_app->ExecuteScript((std::wstring(L"window.__ry&&") + corpo).c_str(), nullptr);
}

// Com a resposta em JSON ("null" sem resposta).
template <class F>
static void perguntarApp(const wchar_t* corpo, F feito) {
    g_app->ExecuteScript((std::wstring(L"window.__ry?") + corpo + L":null").c_str(),
                            Callback<ICoreWebView2ExecuteScriptCompletedHandler>([feito](HRESULT hr, LPCWSTR r) -> HRESULT {
                                feito(std::wstring(SUCCEEDED(hr) && r ? r : L"null"));
                                return S_OK;
                            }).Get());
}

static bool comecaCom(const std::wstring& s, const wchar_t* prefixo) { return s.rfind(prefixo, 0) == 0; }

// So YouTube e o login do Google abrem aqui.
static bool enderecoPermitido(const std::wstring& e) {
    if (e == L"about:blank") return true;
    if (!comecaCom(e, L"https://")) return false;
    std::wstring site = e.substr(8, e.find_first_of(L"/?#", 8) - 8);
    if (site.find_first_of(L"@:\\") != std::wstring::npos) return false;
    std::transform(site.begin(), site.end(), site.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
    for (const wchar_t* dominio : {L"youtube.com", L"google.com", L"google.com.br"}) {
        const std::wstring d = dominio;
        if (site == d) return true;
        if (site.size() > d.size() && site.compare(site.size() - d.size() - 1, std::wstring::npos, L"." + d) == 0) return true;
    }
    return false;
}

static std::wstring tomar(LPWSTR bruto) {
    std::wstring s = bruto ? bruto : L"";
    CoTaskMemFree(bruto);
    return s;
}

// Corta sem partir um caractere no meio.
static void copiarTexto(char (&destino)[256], const std::wstring& s) {
    std::string u(s.size() * 4 + 1, '\0');
    const int n = s.empty() ? 0 : WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), u.data(), static_cast<int>(u.size()), nullptr, nullptr);
    size_t fim = std::min<size_t>(n, sizeof destino - 1);
    if (fim < static_cast<size_t>(n))
        while (fim && (static_cast<unsigned char>(u[fim]) & 0xC0) == 0x80) --fim;
    memcpy(destino, u.data(), fim);
    destino[fim] = '\0';
}

static bool jogoAtivo() { return g_jogo != nullptr; }

static void receber(const std::wstring& relato) {
    std::vector<std::wstring> p;
    for (size_t i = 0;;) {
        const size_t f = relato.find(L'\n', i);
        p.push_back(relato.substr(i, f - i));
        if (f == std::wstring::npos) break;
        i = f + 1;
    }
    if (p.size() != 7) return;
    InterlockedExchange(&g_ponte->volume, std::clamp(wcstol(p[6].c_str(), nullptr, 10), -1L, 100L) + 1);
    if (g_sempreMudo) anotar(L"relato " + p[0] + L" " + p[3] + L" " + p[5]);  // so no teste
    const LONG estado = p[0] == L"tocando" ? ESTADO_TOCANDO : p[0] == L"pausado" ? ESTADO_PAUSADO : ESTADO_SEM_MUSICA;
    if (InterlockedExchange(&g_ponte->estado, estado) != estado) anotar(L"estado " + p[0]);

    InterlockedIncrement(&g_ponte->serie);
    copiarTexto(g_ponte->titulo, p[1]);
    copiarTexto(g_ponte->artista, p[2]);
    InterlockedIncrement(&g_ponte->serie);

    if (estado == ESTADO_SEM_MUSICA) return;
    const bool trocou = p[3] != g_video;
    g_video = p[3];
    g_lista = p[4];
    const long posicao = wcstol(p[5].c_str(), nullptr, 10);
    if (posicao < 0) return;  // anuncio (conta sem Premium): toca normalmente e nao conta como posicao da musica
    g_posicao = posicao;
    if (!g_retomarVideo.empty()) {
        if (g_retomarVideo == g_video && (estado != ESTADO_TOCANDO || posicao < 1)) return;  // cedo demais para pular
        if (g_retomarVideo == g_video && g_retomarPosicao > 5) rodar(L"p.seekTo(" + std::to_wstring(g_retomarPosicao) + L",true)");
        g_retomarVideo.clear();
        return;  // a posicao deste relato ainda e a do comeco
    }
    if (trocou || GetTickCount64() - g_ultimaGravacao > 10000) gravarUltima();
}

// Com o jogo aberto e a janela escondida, so sai som se a estacao estiver ligada.
static void ajustarMudo() {
    ComPtr<ICoreWebView2_8> p;
    if (g_pagina && SUCCEEDED(g_pagina.As(&p))) p->put_IsMuted(jogoAtivo() && !g_visivel && !g_alvo);
}

static void mostrar(bool sim) {
    g_visivel = sim;
    ShowWindow(g_janela, sim ? SW_SHOWNORMAL : SW_HIDE);
    if (sim) SetForegroundWindow(g_janela);
    // Sempre "visivel" para a pagina, mesmo com a janela escondida: o navegador nao carrega o som de uma pagina que
    // nunca apareceu, e a musica ficava parada no segundo 0.
    if (g_controle) g_controle->put_IsVisible(TRUE);
    ComPtr<ICoreWebView2_19> p;
    if (g_pagina && SUCCEEDED(g_pagina.As(&p)))
        p->put_MemoryUsageTargetLevel(sim ? COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL : COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW);
    g_pendente = true;
    ajustarMudo();
}

static bool noYouTubeMusic() {
    if (!g_pagina) return false;
    LPWSTR e = nullptr;
    g_pagina->get_Source(&e);
    return comecaCom(tomar(e), L"https://music.youtube.com/");
}

static void irParaOInicio() {
    if (g_pagina) g_pagina->Navigate(L"https://music.youtube.com/");
}

static void voltar() {
    if (!g_app) {
        InterlockedIncrement(&g_ponte->voltas);
        InterlockedIncrement(&g_ponte->sair);
        return;
    }
    perguntarApp(L"__ry.voltar()", [](const std::wstring& r) {
        InterlockedIncrement(&g_ponte->voltas);
        if (r != L"1") InterlockedIncrement(&g_ponte->sair);
    });
}

static void buscar(const std::wstring& texto) {
    std::wstring js = L"ir('buscar',\"";
    for (const wchar_t c : texto) {
        wchar_t u[8];
        swprintf_s(u, L"\\u%04x", static_cast<unsigned>(c));
        js += u;
    }
    rodarLeitor(js + L"\")");
}

static void pausarOuTocar() {
    if (g_ponte->estado == ESTADO_TOCANDO) rodar(L"p&&p.pauseVideo?p.pauseVideo():v.pause()");
    else if (!jogoAtivo() || g_alvo || g_visivel) rodar(L"p&&p.playVideo?p.playVideo():v.play()");
}

static void atender(LONG pedido) {
    if (pedido >= PEDIDO_LETRA) {
        if (espelhando() && pedido != PEDIDO_LETRA + 27) digitar(static_cast<wchar_t>(pedido - PEDIDO_LETRA));
        if (pedido == PEDIDO_LETRA + 27) rodarApp(L"__ry.sairCampo()");
        return;
    }
    switch (pedido) {
        case PEDIDO_CIMA: rodarApp(L"__ry.mover(0,-1)"); break;
        case PEDIDO_BAIXO: rodarApp(L"__ry.mover(0,1)"); break;
        case PEDIDO_ESQUERDA: rodarApp(L"__ry.mover(-1,0)"); break;
        case PEDIDO_DIREITA: rodarApp(L"__ry.mover(1,0)"); break;
        case PEDIDO_ENTRAR: rodarApp(L"__ry.entrar()"); break;
        case PEDIDO_VOLTAR: voltar(); break;
        case PEDIDO_PROXIMA: rodar(L"const b=document.querySelector('ytmusic-player-bar .next-button');b?b.click():p.nextVideo()"); break;
        case PEDIDO_ANTERIOR: rodar(L"const b=document.querySelector('ytmusic-player-bar .previous-button');b?b.click():p.previousVideo()"); break;
        case PEDIDO_MAIS: rodar(L"p.setVolume(Math.min(100,p.getVolume()+10))"); break;
        case PEDIDO_MENOS: rodar(L"p.setVolume(Math.max(0,p.getVolume()-10))"); break;
        case PEDIDO_MOSTRAR: mostrar(true); break;
        case PEDIDO_PAUSAR: pausarOuTocar(); break;
        case PEDIDO_BUSCAR: rodarApp(L"__ry.campoBusca()"); break;
        case PEDIDO_INICIO: rodarApp(L"__ry.ir('inicio')"); break;
        case PEDIDO_BIBLIOTECA: rodarApp(L"__ry.ir('biblioteca')"); break;
        default: break;
    }
}

static void acompanharJogo() {
    const LONG pid = g_ponte->jogo;
    if (pid && pid != g_jogoPid) {
        g_jogoPid = pid;
        if (g_jogo) CloseHandle(g_jogo);
        g_jogo = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
        g_pendente = true;
        anotar(g_jogo ? L"ligado ao jogo" : L"o jogo nao foi encontrado");
        ajustarMudo();
    }
    if (g_jogo && WaitForSingleObject(g_jogo, 0) == WAIT_OBJECT_0) {
        CloseHandle(g_jogo);
        g_jogo = nullptr;
        anotar(L"o jogo fechou");
        InterlockedExchange(&g_ponte->tocar, 0);
        InterlockedExchange(&g_ponte->app, 0);
        g_alvo = false;
        ajustarMudo();
        if (!g_visivel) DestroyWindow(g_janela);
    }
}

// O que o celular real pediu. O texto vem da rede: so estes comandos existem, e os numeros sao limitados.
static void agir(const std::string& a) {
    g_lerEm = GetTickCount64() + 250;  // o resultado aparece logo no celular
    int n = 0;
    const auto numero = [&](const char* formato, int max) { return sscanf_s(a.c_str(), formato, &n) == 1 && n >= 0 && n <= max; };
    const auto chamar = [&](const char* antes, const char* depois) {
        const std::string s = antes + std::to_string(n) + depois;
        rodarLeitor(std::wstring(s.begin(), s.end()));
    };
    if (a == "proxima") return atender(PEDIDO_PROXIMA);
    if (a == "anterior") return atender(PEDIDO_ANTERIOR);
    if (a == "tocar") return pausarOuTocar();
    if (numero("volume %d", 100)) return rodar(L"p.setVolume(" + std::to_wstring(n) + L")");
    if (numero("posicao %d", 86400)) return rodar(L"if(!p.classList.contains('ad-showing'))p.seekTo(" + std::to_wstring(n) + L",true)");
    if (!noYouTubeMusic()) {
        if (!g_visivel && (a == "voltar" || a == "inicio")) irParaOInicio();  // janela aberta: alguem no PC esta entrando na conta
        return;
    }
    if (numero("escolher %d", 1 << 30)) return chamar("escolher(", ",false)");
    if (numero("ouvir %d", 1 << 30)) return chamar("escolher(", ",true)");
    if (a == "tudo") return rodarLeitor(L"tudo(false)");
    if (a == "misturado") return rodarLeitor(L"tudo(true)");
    if (a == "gostei" || a == "repetir" || a == "misturar") return rodarLeitor(L"apertar('" + std::wstring(a.begin(), a.end()) + L"')");
    if (a == "continuar") return rodarLeitor(L"continuar()");
    if (a == "voltar") return rodarLeitor(L"voltar()");
    if (a == "inicio" || a == "biblioteca") return rodarLeitor(L"ir('" + std::wstring(a.begin(), a.end()) + L"')");
    if (a.rfind("buscar ", 0) == 0 && a.size() < 300) {
        wchar_t w[300];
        const int m = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, a.data() + 7, static_cast<int>(a.size()) - 7, w, 300);
        if (m > 0) buscar(std::wstring(w, m));
    }
}

static std::string utf8(const std::wstring& s) {
    std::string u(s.size() * 3, '\0');
    u.resize(s.empty() ? 0 : WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), u.data(), static_cast<int>(u.size()), nullptr, nullptr));
    return u;
}

// O site do celular real recebe dados, nao imagens. A pagina so e lida enquanto alguem esta com ele aberto.
static void lerParaOCelular() {
    static ULONGLONG proxima, proximaPagina;
    const ULONGLONG agora = GetTickCount64();
    if (!g_pagina || !remotoOlhando()) return;
    if (g_lerEm && agora >= g_lerEm) g_lerEm = proxima = proximaPagina = 0;
    if (agora < proxima) return;
    proxima = agora + 450;
    if (!noYouTubeMusic()) {
        g_agora = "null";
        return publicarPagina("null");
    }
    const auto ler = [](const wchar_t* o, void (*feito)(const std::string&)) {
        g_pagina->ExecuteScript((std::wstring(L"window.__rd?__rd.") + o + L"():null").c_str(),
                                Callback<ICoreWebView2ExecuteScriptCompletedHandler>([feito](HRESULT hr, LPCWSTR r) -> HRESULT {
                                    if (SUCCEEDED(hr) && r) feito(utf8(r));
                                    return S_OK;
                                }).Get());
    };
    ler(L"agora", [](const std::string& s) { g_agora = s; });
    if (agora < proximaPagina) return;
    proximaPagina = agora + 1000;
    ler(L"pagina", publicarPagina);
    ler(L"fila", publicarFila);
}

// ---- o app do celular do jogo ----

static constexpr wchar_t APP_SITE[] = L"https://vitube.invalid/";  // nao existe na internet: quem responde e o responderRota

static HRESULT atenderApp(ICoreWebView2WebResourceRequestedEventArgs* a) {
    ComPtr<ICoreWebView2WebResourceRequest> pedido;
    a->get_Request(&pedido);
    LPWSTR uri = nullptr, metodo = nullptr;
    pedido->get_Uri(&uri);
    pedido->get_Method(&metodo);
    const std::wstring u = tomar(uri), rota = tomar(metodo) + L" " + u.substr(std::min(u.size(), wcslen(APP_SITE) - 1), u.find(L'#') - wcslen(APP_SITE) + 1);
    std::string corpo;
    ComPtr<IStream> dentro;
    if (SUCCEEDED(pedido->get_Content(&dentro)) && dentro) {
        char b[1024];
        ULONG n = 0;
        while (corpo.size() < 4096 && SUCCEEDED(dentro->Read(b, sizeof b, &n)) && n) corpo.append(b, n);
    }
    const Resposta r = responderRota(utf8(rota), corpo);
    ComPtr<IStream> fora;
    fora.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(r.corpo.data()), static_cast<UINT>(r.corpo.size())));
    const std::string cab = std::string("Content-Type: ") + r.tipo + "\r\nCache-Control: no-store\r\n" + r.mais;
    ComPtr<ICoreWebView2WebResourceResponse> resposta;
    const HRESULT hr = g_ambiente->CreateWebResourceResponse(fora.Get(), r.codigo, std::wstring(r.situacao, r.situacao + strlen(r.situacao)).c_str(),
                                                             std::wstring(cab.begin(), cab.end()).c_str(), &resposta);
    return FAILED(hr) ? hr : a->put_Response(resposta.Get());
}

static HRESULT appPronto(HRESULT hr, ICoreWebView2Controller* controle) {
    if (FAILED(hr) || !controle) {
        anotar(L"o app do celular nao abriu");
        g_appPedido = false;
        return S_OK;
    }
    g_appControle = controle;
    controle->get_CoreWebView2(&g_app);
    controle->put_Bounds(RECT{0, 0, CSS_L, CSS_A});
    ComPtr<ICoreWebView2Settings> ajustes;
    if (SUCCEEDED(g_app->get_Settings(&ajustes))) {
        ajustes->put_AreDevToolsEnabled(FALSE);
        ajustes->put_AreHostObjectsAllowed(FALSE);
    }
    EventRegistrationToken t;
    g_app->AddWebResourceRequestedFilter((std::wstring(APP_SITE) + L"*").c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
    g_app->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                                        [](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* a) -> HRESULT { return atenderApp(a); }).Get(), &t);
    g_app->add_NavigationStarting(
        Callback<ICoreWebView2NavigationStartingEventHandler>([](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) -> HRESULT {
            LPWSTR e = nullptr;
            a->get_Uri(&e);
            return comecaCom(tomar(e), APP_SITE) ? S_OK : a->put_Cancel(TRUE);
        }).Get(), &t);
    g_app->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
                                      [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* a) -> HRESULT { return a->put_Handled(TRUE); }).Get(), &t);
    g_app->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
                                       [](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* a) -> HRESULT {
                                           BOOL ok = FALSE;
                                           a->get_IsSuccess(&ok);
                                           g_appPronto = ok != FALSE;
                                           anotar(ok ? L"app do celular pronto" : L"o app do celular nao carregou");
                                           return S_OK;
                                       }).Get(), &t);
    g_app->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                                      [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) -> HRESULT {
                                          LPWSTR m = nullptr;
                                          if (SUCCEEDED(a->TryGetWebMessageAsString(&m))) InterlockedExchange(&g_ponte->editando, tomar(m) == L"campo\n1");
                                          return S_OK;
                                      }).Get(), &t);
    g_app->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>([](ICoreWebView2* p, ICoreWebView2ProcessFailedEventArgs* a) -> HRESULT {
                                 COREWEBVIEW2_PROCESS_FAILED_KIND tipo;
                                 a->get_ProcessFailedKind(&tipo);
                                 InterlockedExchange(&g_ponte->editando, 0);
                                 if (tipo == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) p->Reload();
                                 return S_OK;
                             }).Get(), &t);
    prepararEspelho(g_app.Get(), g_ponte);
    controle->put_IsVisible(TRUE);
    return g_app->Navigate((std::wstring(APP_SITE) + L"#jogo").c_str());
}

// Numa janela propria que nunca aparece: a do YouTube Music pode estar aberta ao mesmo tempo.
static void criarApp() {
    if (g_appPedido || !g_ambiente) return;
    g_appPedido = true;
    const HWND j = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 0, 0, CSS_L, CSS_A, g_janela, nullptr, nullptr, nullptr);
    if (!j || FAILED(g_ambiente->CreateCoreWebView2Controller(
                  j, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(appPronto).Get())))
        g_appPedido = false;
}

// O app so e desenhado enquanto esta aberto no celular do jogo.
static void acompanharTela() {
    const bool app = jogoAtivo() && g_ponte->app;
    if (app) criarApp();
    if (app != g_appAntes) {
        g_appAntes = app;
        if (!app) rodarApp(L"__ry.sairCampo()");
        if (g_appControle) g_appControle->put_IsVisible(app);
        if (app) rodarApp(L"__ry.limpar()");
    }
    const bool quer = app && g_appPronto;
    if (quer != espelhando()) {
        espelhar(quer);
        anotar(quer ? L"espelho ligado" : L"espelho desligado");
    }
    static UINT atual = CALMO_MS;
    const UINT ms = quer ? RAPIDO_MS : jogoAtivo() && g_ponte->radioGanho ? RADIO_MS : CALMO_MS;
    if (ms != atual) SetTimer(g_janela, RELOGIO, atual = ms, nullptr);
    tiqueEspelho();
    lerParaOCelular();

    EstadoRemoto e;
    e.titulo = g_ponte->titulo;
    e.artista = g_ponte->artista;
    e.estado = g_ponte->estado;
    e.jogo = jogoAtivo();
    e.estacao = g_alvo;
    e.janela = g_visivel;
    e.agora = g_agora;
    publicarEstado(e);
}

static void atualizarEndereco() {
    if (!g_remoto) return;
    static ULONGLONG ultima;
    const ULONGLONG agora = GetTickCount64();
    if (ultima && agora - ultima < 10000) return;
    ultima = agora;
    const std::string e = enderecoRemoto();
    if (e == g_endereco) return;
    g_endereco = e;
    InterlockedExchange(&g_ponte->temQr, 0);
    if (e.empty() || e.size() >= sizeof g_ponte->endereco || !gerarQr(e, g_ponte->qr)) return;
    memcpy(g_ponte->endereco, e.c_str(), e.size() + 1);
    InterlockedExchange(&g_ponte->temQr, 1);
    if (HWND q = FindWindowW(L"RadioYouTubeQr", nullptr)) InvalidateRect(q, nullptr, TRUE);
}

// So abre na rede depois que o usuario pede o QR code uma vez: e nessa hora que o Firewall do Windows pergunta.
static void ligarRemoto() {
    if (g_remoto || g_remotoFalhou) return;
    g_remoto = iniciarRemoto(g_pasta, g_local);
    g_remotoFalhou = !g_remoto;
    anotar(g_remoto ? L"controle pelo celular ligado" : L"o controle pelo celular nao abriu");
    if (g_remoto) WritePrivateProfileStringW(L"controle", L"usar", L"1", (g_pasta + L"\\controle.ini").c_str());
    atualizarEndereco();
}

// A janelinha do QR, para usar o celular antes de abrir o jogo.
static LRESULT CALLBACK processarQr(HWND janela, UINT msg, WPARAM w, LPARAM l) {
    if (msg != WM_PAINT) return DefWindowProcW(janela, msg, w, l);
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(janela, &ps);
    RECT r;
    GetClientRect(janela, &r);
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    RECT texto = r;
    texto.top = r.bottom - (r.bottom - r.right) + 4;
    SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    const wchar_t* frase = g_ponte->temQr ? L"Aponte a câmera do celular para o código.\nOs dois precisam estar na mesma rede Wi-Fi.\nSe o Windows perguntar, permita em redes privadas."
                                          : L"Sem rede local: ligue o PC ao Wi-Fi ou ao cabo.";
    DrawTextW(dc, frase, -1, &texto, DT_CENTER | DT_WORDBREAK);
    if (g_ponte->temQr) {
        const int lado = r.right / (QR_LADO + 8), sobra = (r.right - lado * QR_LADO) / 2;
        for (int i = 0; i < QR_LADO * QR_LADO; ++i) {
            if (!g_ponte->qr[i]) continue;
            const int x = sobra + i % QR_LADO * lado, y = sobra + i / QR_LADO * lado;
            const RECT q{x, y, x + lado, y + lado};
            FillRect(dc, &q, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        }
    }
    EndPaint(janela, &ps);
    return 0;
}

static void abrirQr() {
    ligarRemoto();
    const UINT dpi = GetDpiForWindow(g_janela);
    RECT r{0, 0, MulDiv(380, dpi, 96), MulDiv(430, dpi, 96)};
    constexpr DWORD ESTILO = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&r, ESTILO, FALSE);
    RECT dono;
    GetWindowRect(g_janela, &dono);
    CreateWindowExW(0, L"RadioYouTubeQr", L"Controlar pelo celular", ESTILO | WS_VISIBLE, dono.left + 80, dono.top + 80, r.right - r.left,
                    r.bottom - r.top, g_janela, nullptr, nullptr, nullptr);
}

// Manda para a pagina como o radio do cenario soa. De tempo em tempo repete: a pagina pode ter recarregado.
static void acompanharRadio() {
    static LONG antes[3];
    static ULONGLONG ultima;
    const ULONGLONG agora = GetTickCount64();
    const bool parado = static_cast<LONG64>(agora) - g_ponte->batida >= static_cast<LONG64>(JOGO_PARADO_MS);
    const LONG som[3] = {jogoAtivo() && !parado ? g_ponte->radioGanho : 0, g_ponte->radioLado, g_ponte->radioLonge};
    const bool ligou = (som[0] != 0) != (antes[0] != 0);
    if (!som[0] && !ligou) return;
    if (!ligou && agora - ultima < 1000 && std::abs(som[0] - antes[0]) < 8 && std::abs(som[1] - antes[1]) < 15 && std::abs(som[2] - antes[2]) < 8) return;
    if (ligou) anotar(som[0] ? L"som de radio do cenario" : L"som normal");
    std::copy(som, som + 3, antes);
    ultima = agora;
    wchar_t js[96];
    swprintf_s(js, L"window.__vt&&__vt.radio(%.3f,%.3f,%.3f)", som[0] ? (som[0] - 1) / 1000. : -1., som[1] / 1000., som[2] / 1000.);
    if (g_pagina) g_pagina->ExecuteScript(js, nullptr);
}

static void tique() {
    const ULONGLONG agora = GetTickCount64();
    if (InterlockedExchange(&g_ponte->querQr, 0)) ligarRemoto();
    atualizarEndereco();
    acompanharTela();
    InterlockedExchange64(&g_ponte->batidaTocador, static_cast<LONG64>(agora));
    acompanharJogo();
    acompanharRadio();
    if (!jogoAtivo()) return;
    while (const LONG pedido = tomarPedido(g_ponte)) atender(pedido);

    const LONG64 parado = static_cast<LONG64>(agora) - g_ponte->batida;
    const bool alvo = g_ponte->tocar && parado < static_cast<LONG64>(JOGO_PARADO_MS);
    if (alvo != g_alvo) {
        g_alvo = alvo;
        g_pendente = true;
        g_ultimaOrdem = 0;
        anotar(alvo ? L"o jogo ligou a estacao" : L"o jogo desligou a estacao");
        if (!alvo) gravarUltima();
        ajustarMudo();
    }
    if (g_erroEm && agora - g_erroEm > 15000) {
        g_erroEm = agora;
        g_pagina->Reload();
    }
    if (!g_visivel && !g_alvo && g_ponte->estado == ESTADO_TOCANDO) g_pendente = true;  // escolhida pelo celular: espera o carro
    if (g_visivel && !g_alvo) g_pendente = false;  // o usuario esta escolhendo: nao pausar o que ele tocar
    if (!g_pendente || agora - g_ultimaOrdem < 700) return;
    const LONG estado = g_ponte->estado;
    if (estado != ESTADO_TOCANDO && estado != ESTADO_PAUSADO) return;
    if ((estado == ESTADO_TOCANDO) == g_alvo) {
        g_pendente = false;
        return;
    }
    g_ultimaOrdem = agora;
    rodar(g_alvo ? L"p&&p.playVideo?p.playVideo():v.play()" : L"p&&p.pauseVideo?p.pauseVideo():v.pause()");
}

static LRESULT CALLBACK processar(HWND janela, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
        case WM_SIZE:
            if (w == SIZE_MINIMIZED) return 0;  // a pagina guarda o tamanho dela
            if (g_controle) {
                RECT r;
                GetClientRect(janela, &r);
                g_controle->put_Bounds(r);
            }
            return 0;
        case WM_TIMER: tique(); return 0;
        case MSG_MOSTRAR: mostrar(true); return 0;
        case MSG_ACAO:
            for (std::string a; tomarAcao(a);) agir(a);
            return 0;
        case WM_COMMAND:
            if (LOWORD(w) == MENU_CELULAR) abrirQr();
            return 0;
        case WM_CLOSE:
            if (!jogoAtivo()) {
                DestroyWindow(janela);
                return 0;
            }
            mostrar(false);                          // a musica continua no jogo
            if (!noYouTubeMusic()) irParaOInicio();  // login deixado pela metade
            return 0;
        case WM_DESTROY:
            KillTimer(janela, RELOGIO);
            pararRemoto();
            gravarUltima();
            if (g_appControle) g_appControle->Close();
            if (g_controle) g_controle->Close();
            InterlockedExchange64(&g_ponte->batidaTocador, 0);
            InterlockedExchange(&g_ponte->editando, 0);
            InterlockedExchange(&g_ponte->temQr, 0);
            InterlockedExchange(&g_ponte->estado, ESTADO_ABRINDO);
            PostQuitMessage(0);
            return 0;
        default: return DefWindowProcW(janela, msg, w, l);
    }
}

static void prepararPagina() {
    EventRegistrationToken t;
    ComPtr<ICoreWebView2Settings> ajustes;
    if (SUCCEEDED(g_pagina->get_Settings(&ajustes))) {
        ajustes->put_AreDevToolsEnabled(FALSE);
        ajustes->put_AreHostObjectsAllowed(FALSE);
        ajustes->put_IsStatusBarEnabled(FALSE);
    }
    g_pagina->add_NavigationStarting(
        Callback<ICoreWebView2NavigationStartingEventHandler>([](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* a) -> HRESULT {
            LPWSTR bruto = nullptr;
            a->get_Uri(&bruto);
            const std::wstring e = tomar(bruto);
            BOOL clique = FALSE;
            a->get_IsUserInitiated(&clique);
            if (espelhando() && !g_visivel && clique && !comecaCom(e, L"https://music.youtube.com/")) {  // entrar na conta: so na janela do PC
                InterlockedIncrement(&g_ponte->login);
                return a->put_Cancel(TRUE);
            }
            if (!enderecoPermitido(e)) {
                a->put_Cancel(TRUE);
                anotar(L"endereco fora do YouTube recusado");
                return S_OK;
            }
            return S_OK;
        }).Get(), &t);
    g_pagina->add_NewWindowRequested(
        Callback<ICoreWebView2NewWindowRequestedEventHandler>([](ICoreWebView2* p, ICoreWebView2NewWindowRequestedEventArgs* a) -> HRESULT {
            LPWSTR bruto = nullptr;
            a->get_Uri(&bruto);
            a->put_Handled(TRUE);
            const std::wstring e = tomar(bruto);
            if (espelhando() && !comecaCom(e, L"https://music.youtube.com/")) InterlockedIncrement(&g_ponte->login);
            else if (enderecoPermitido(e)) p->Navigate(e.c_str());
            return S_OK;
        }).Get(), &t);
    g_pagina->add_PermissionRequested(
        Callback<ICoreWebView2PermissionRequestedEventHandler>([](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* a) -> HRESULT {
            return a->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
        }).Get(), &t);
    ComPtr<ICoreWebView2_4> p4;
    if (SUCCEEDED(g_pagina.As(&p4)))
        p4->add_DownloadStarting(
            Callback<ICoreWebView2DownloadStartingEventHandler>([](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* a) -> HRESULT {
                return a->put_Cancel(TRUE);
            }).Get(), &t);
    g_pagina->add_NavigationCompleted(
        Callback<ICoreWebView2NavigationCompletedEventHandler>([](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* a) -> HRESULT {
            BOOL ok = FALSE;
            a->get_IsSuccess(&ok);
            COREWEBVIEW2_WEB_ERROR_STATUS motivo = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
            a->get_WebErrorStatus(&motivo);
            // cancelada (por nos ou por outro clique): a pagina de antes continua valendo
            if (!ok && motivo == COREWEBVIEW2_WEB_ERROR_STATUS_OPERATION_CANCELED) return S_OK;
            anotar(ok ? L"pagina aberta" : L"a pagina nao abriu, motivo " + std::to_wstring(static_cast<int>(motivo)));
            g_erroEm = ok ? 0 : GetTickCount64();
            if (!ok) InterlockedExchange(&g_ponte->estado, ESTADO_ERRO);
            else if (!noYouTubeMusic()) InterlockedExchange(&g_ponte->estado, ESTADO_SEM_MUSICA);
            g_pendente = true;
            return S_OK;
        }).Get(), &t);
    g_pagina->add_ProcessFailed(
        Callback<ICoreWebView2ProcessFailedEventHandler>([](ICoreWebView2* p, ICoreWebView2ProcessFailedEventArgs* a) -> HRESULT {
            COREWEBVIEW2_PROCESS_FAILED_KIND tipo;
            a->get_ProcessFailedKind(&tipo);
            anotar(L"o navegador falhou, tipo " + std::to_wstring(static_cast<int>(tipo)));
            if (tipo == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) p->Reload();
            else if (tipo == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED) DestroyWindow(g_janela);  // o mod abre outro
            return S_OK;
        }).Get(), &t);
    g_pagina->add_WebMessageReceived(
        Callback<ICoreWebView2WebMessageReceivedEventHandler>([](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* a) -> HRESULT {
            LPWSTR origem = nullptr, texto = nullptr;
            a->get_Source(&origem);
            if (!comecaCom(tomar(origem), L"https://music.youtube.com/")) return S_OK;
            if (SUCCEEDED(a->TryGetWebMessageAsString(&texto))) receber(tomar(texto));
            return S_OK;
        }).Get(), &t);
}

static HRESULT controlePronto(HRESULT hr, ICoreWebView2Controller* controle) {
    if (FAILED(hr) || !controle) return falhou(L"controle", hr), S_OK;
    g_controle = controle;
    controle->get_CoreWebView2(&g_pagina);
    RECT r;
    GetClientRect(g_janela, &r);
    controle->put_Bounds(r);
    prepararPagina();
    g_pagina->AddScriptToExecuteOnDocumentCreated(LEITOR, nullptr);
    g_pagina->AddScriptToExecuteOnDocumentCreated(EFEITO, nullptr);
    mostrar(g_visivel);
    return g_pagina->AddScriptToExecuteOnDocumentCreated(
        RELATO, Callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>([](HRESULT res, LPCWSTR) -> HRESULT {
                    if (FAILED(res)) falhou(L"relato", res);
                    const HRESULT n = g_pagina->Navigate(enderecoInicial().c_str());
                    if (FAILED(n)) falhou(L"navegar", n);
                    return S_OK;
                }).Get());
}

static void iniciarNavegador(const std::wstring& perfil) {
    auto opcoes = Make<CoreWebView2EnvironmentOptions>();
    // o jogo manda tocar, entao nao ha clique na pagina
    opcoes->put_AdditionalBrowserArguments(g_sempreMudo ? L"--autoplay-policy=no-user-gesture-required --mute-audio"
                                                        : L"--autoplay-policy=no-user-gesture-required");
    const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, perfil.c_str(), opcoes.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([](HRESULT res, ICoreWebView2Environment* ambiente) -> HRESULT {
            if (FAILED(res) || !ambiente) return falhou(L"ambiente", res), S_OK;
            g_ambiente = ambiente;
            return ambiente->CreateCoreWebView2Controller(
                g_janela, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([](HRESULT res2, ICoreWebView2Controller* c) -> HRESULT {
                              return controlePronto(res2, c);
                          }).Get());
        }).Get());
    if (FAILED(hr)) falhou(L"iniciar", hr);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    LONG jogo = 0;
    int n = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int i = 1; args && i < n; ++i) {
        const std::wstring a = args[i];
        if (a == L"--jogo" && i + 1 < n) jogo = wcstol(args[++i], nullptr, 10);
        else if (a == L"--perfil" && i + 1 < n) g_pasta = args[++i];
        else if (a == L"--mudo") g_sempreMudo = true;
        else if (a == L"--local") g_local = true;
    }
    LocalFree(args);

    // Um tocador por vez: o segundo so mostra a janela do primeiro.
    HANDLE unico = CreateMutexW(nullptr, TRUE, L"Local\\RadioYouTube.tocador.1");
    if (!unico || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND outro = jogo ? nullptr : FindWindowW(CLASSE, nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(outro, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(outro, MSG_MOSTRAR, 0, 0);
        }
        return 0;
    }

    if (g_pasta.empty()) {
        PWSTR local = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) return 1;
        g_pasta = tomar(local) + L"\\RadioYouTube";
    }
    SHCreateDirectoryExW(nullptr, g_pasta.c_str(), nullptr);
    DeleteFileW((g_pasta + L"\\tocador.log").c_str());

    g_ponte = abrirPonte();
    if (!g_ponte) return 1;
    InterlockedExchange(&g_ponte->estado, ESTADO_ABRINDO);
    InterlockedExchange(&g_ponte->editando, 0);
    InterlockedExchange(&g_ponte->serieTela, 0);
    InterlockedExchange(&g_ponte->temQr, 0);
    InterlockedExchange(&g_ponte->lidos, g_ponte->escritos);
    if (jogo) InterlockedExchange(&g_ponte->jogo, jogo);

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    WNDCLASSW c{};
    c.lpfnWndProc = processar;
    c.hInstance = inst;
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
    c.lpszClassName = CLASSE;
    RegisterClassW(&c);
    c.lpfnWndProc = processarQr;
    c.lpszClassName = L"RadioYouTubeQr";
    RegisterClassW(&c);
    HMENU menu = CreateMenu();
    AppendMenuW(menu, MF_STRING, MENU_CELULAR, L"Controlar pelo celular");
    const UINT dpi = GetDpiForSystem();
    g_janela = CreateWindowExW(0, CLASSE, L"VITube", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, 0, MulDiv(1000, dpi, 96), MulDiv(720, dpi, 96),
                               nullptr, menu, inst, nullptr);
    if (!g_janela) return 1;
    prepararRemoto(g_janela, MSG_ACAO);
    anotar(jogo ? L"aberto pelo jogo" : L"aberto pelo usuario");
    mostrar(jogo == 0);
    iniciarNavegador(g_pasta + L"\\perfil");
    if (GetPrivateProfileIntW(L"controle", L"usar", 0, (g_pasta + L"\\controle.ini").c_str())) ligarRemoto();
    SetTimer(g_janela, RELOGIO, CALMO_MS, nullptr);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    g_app.Reset();
    g_appControle.Reset();
    g_pagina.Reset();
    g_controle.Reset();
    g_ambiente.Reset();
    CoUninitialize();
    return 0;
}
