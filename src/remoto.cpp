#include <winsock2.h>
#include <ws2tcpip.h>
#include "remoto.h"
#include <bcrypt.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>

static constexpr int PORTA = 47810, PORTAS = 5;
static constexpr int MAX_CONEXOES = 12;
static constexpr size_t MAX_PEDIDO = 8192, MAX_ACOES = 64;

static SOCKET g_escuta = INVALID_SOCKET;
static int g_porta;
static bool g_local;
static std::string g_chave;
static HWND g_aviso;
static UINT g_msg;
static std::thread g_atendente;
static std::atomic<int> g_conexoes{0};
static std::atomic<ULONGLONG> g_olhou{0};

static std::mutex g_trava;  // tudo abaixo
static EstadoRemoto g_estado;
static std::string g_pagina = "null", g_fila = "null";
static unsigned g_seriePagina, g_serieFila;
static std::deque<std::string> g_acoes;

// O site do celular, guardado dentro do exe (site.html).
static std::string site() {
    const HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(1), RT_RCDATA);
    const HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    return g ? std::string(static_cast<const char*>(LockResource(g)), SizeofResource(nullptr, r)) : std::string();
}

static std::string aspas(const std::string& s) {
    std::string r = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') r += '\\', r += c;
        else if (static_cast<unsigned char>(c) < 32) r += ' ';
        else r += c;
    }
    return r + "\"";
}

static bool redeLocal(uint32_t ip) {  // na ordem da maquina
    return ip >> 24 == 127 || ip >> 24 == 10 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8 || ip >> 16 == 0xA9FE;
}

static bool mesmaChave(const std::string& a) {
    if (a.size() != g_chave.size()) return false;
    int d = 0;
    for (size_t i = 0; i < a.size(); ++i) d |= a[i] ^ g_chave[i];
    return d == 0;
}

static void responder(SOCKET s, const char* situacao, const char* tipo, const std::string& corpo, const std::string& mais = {}) {
    std::string r = std::string("HTTP/1.1 ") + situacao + "\r\nContent-Type: " + tipo + "\r\nContent-Length: " + std::to_string(corpo.size()) +
                    "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n"
                    "X-Frame-Options: DENY\r\nConnection: close\r\n" + mais + "\r\n" + corpo;
    for (size_t i = 0; i < r.size();) {
        const int n = send(s, r.data() + i, static_cast<int>(r.size() - i), 0);
        if (n <= 0) return;
        i += n;
    }
}

// O valor de um cabecalho, sem diferenca de maiusculas.
static std::string cabecalho(const std::string& pedido, const char* nome) {
    const size_t n = strlen(nome);
    for (size_t i = pedido.find("\r\n"); i != std::string::npos && i + 2 < pedido.size(); i = pedido.find("\r\n", i + 2)) {
        const char* l = pedido.c_str() + i + 2;
        if (_strnicmp(l, nome, n) || l[n] != ':') continue;
        const char* v = l + n + 1;
        while (*v == ' ') ++v;
        return std::string(v, strcspn(v, "\r\n"));
    }
    return {};
}

Resposta responderRota(const std::string& rota, const std::string& corpo) {
    Resposta r;
    if (rota == "GET /") {
        r.tipo = "text/html; charset=utf-8";
        r.corpo = site();
        r.mais = "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
                 "img-src https://*.googleusercontent.com https://*.ytimg.com https://*.ggpht.com; "
                 "connect-src 'self'; base-uri 'none'; form-action 'none'\r\n";
        return r;
    }
    if (rota == "POST /acao") {
        {
            std::lock_guard<std::mutex> t(g_trava);
            if (g_acoes.size() < MAX_ACOES) g_acoes.push_back(corpo);
        }
        PostMessageW(g_aviso, g_msg, 0, 0);
        r.corpo = "ok";
        return r;
    }
    r.tipo = "application/json; charset=utf-8";
    std::lock_guard<std::mutex> t(g_trava);
    if (rota == "GET /estado") {
        g_olhou = GetTickCount64();
        const EstadoRemoto& e = g_estado;
        const auto sn = [](bool v) { return v ? "true" : "false"; };
        r.corpo = "{\"titulo\":" + aspas(e.titulo) + ",\"artista\":" + aspas(e.artista) + ",\"estado\":" + std::to_string(e.estado) +
                  ",\"jogo\":" + sn(e.jogo) + ",\"estacao\":" + sn(e.estacao) + ",\"janela\":" + sn(e.janela) +
                  ",\"pagina\":" + std::to_string(g_seriePagina) + ",\"fila\":" + std::to_string(g_serieFila) + ",\"agora\":" + e.agora + "}";
    } else if (rota == "GET /pagina") r.corpo = g_pagina;
    else if (rota == "GET /fila") r.corpo = g_fila;
    else r.codigo = 404, r.situacao = "Not Found", r.tipo = "text/plain", r.corpo = "nada aqui";
    return r;
}

static void atenderConexao(SOCKET s) {
    const ULONGLONG inicio = GetTickCount64();
    std::string p;
    size_t fim = std::string::npos, corpo = 0;
    char b[2048];
    for (;;) {
        const int n = recv(s, b, sizeof b, 0);
        if (n <= 0 || GetTickCount64() - inicio > 5000) return;
        p.append(b, n);
        if (p.size() > MAX_PEDIDO) return;
        if (fim == std::string::npos && (fim = p.find("\r\n\r\n")) != std::string::npos) {
            corpo = strtoul(cabecalho(p.substr(0, fim), "Content-Length").c_str(), nullptr, 10);
            if (corpo > MAX_PEDIDO) return;
        }
        if (fim != std::string::npos && p.size() >= fim + 4 + corpo) break;
    }
    const std::string cabeca = p.substr(0, fim);
    const std::string rota = p.substr(0, p.find(" HTTP/"));

    const bool pagina = rota == "GET /";
    Resposta r;
    if (pagina || mesmaChave(cabecalho(cabeca, "X-Chave"))) r = responderRota(rota, p.substr(fim + 4, corpo));
    else r.codigo = 403, r.situacao = "Forbidden", r.corpo = "chave errada";
    responder(s, (std::to_string(r.codigo) + " " + r.situacao).c_str(), r.tipo, r.corpo, r.mais);
}

static void escutar() {
    for (;;) {
        sockaddr_in quem{};
        int n = sizeof quem;
        const SOCKET s = accept(g_escuta, reinterpret_cast<sockaddr*>(&quem), &n);
        if (s == INVALID_SOCKET) {
            if (WSAGetLastError() == WSAECONNRESET) continue;
            return;  // fechado por pararRemoto
        }
        if (!redeLocal(ntohl(quem.sin_addr.s_addr)) || g_conexoes >= MAX_CONEXOES) {
            closesocket(s);
            continue;
        }
        const DWORD espera = 3000;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&espera), sizeof espera);
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&espera), sizeof espera);
        ++g_conexoes;
        std::thread([s] {
            atenderConexao(s);
            shutdown(s, SD_SEND);
            closesocket(s);
            --g_conexoes;
        }).detach();
    }
}

static bool carregarChave(const std::wstring& pasta) {
    const std::wstring a = pasta + L"\\controle.ini";
    wchar_t v[64];
    GetPrivateProfileStringW(L"controle", L"chave", L"", v, 64, a.c_str());
    const std::wstring lida = v;
    if (lida.size() == 22 && lida.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") == std::wstring::npos) {
        for (const wchar_t l : lida) g_chave += static_cast<char>(l);
        return true;
    }
    unsigned char r[22];
    if (BCryptGenRandom(nullptr, r, sizeof r, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return false;
    static const char LETRAS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    for (const unsigned char c : r) g_chave += LETRAS[c % 62];
    WritePrivateProfileStringW(L"controle", L"chave", std::wstring(g_chave.begin(), g_chave.end()).c_str(), a.c_str());
    return true;
}

void prepararRemoto(HWND aviso, UINT msg) {
    g_aviso = aviso;
    g_msg = msg;
}

bool iniciarRemoto(const std::wstring& pasta, bool local) {
    g_local = local;
    WSADATA w;
    if (!carregarChave(pasta) || WSAStartup(MAKEWORD(2, 2), &w)) return false;
    g_escuta = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_escuta == INVALID_SOCKET) return false;
    const BOOL sim = TRUE;
    setsockopt(g_escuta, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&sim), sizeof sim);
    sockaddr_in e{};
    e.sin_family = AF_INET;
    e.sin_addr.s_addr = htonl(local ? INADDR_LOOPBACK : INADDR_ANY);
    for (int i = 0; i < PORTAS; ++i) {
        e.sin_port = htons(static_cast<u_short>(PORTA + i));
        if (bind(g_escuta, reinterpret_cast<sockaddr*>(&e), sizeof e)) continue;
        if (listen(g_escuta, 16)) break;
        g_porta = PORTA + i;
        g_atendente = std::thread(escutar);
        return true;
    }
    closesocket(g_escuta);
    g_escuta = INVALID_SOCKET;
    return false;
}

void pararRemoto() {
    if (g_escuta == INVALID_SOCKET) return;
    closesocket(g_escuta);
    g_escuta = INVALID_SOCKET;
    if (g_atendente.joinable()) g_atendente.join();
    for (int i = 0; i < 80 && g_conexoes; ++i) Sleep(100);  // cada conexao dura no maximo alguns segundos
}

// O endereco deste computador na rede: o que ele usaria para sair. Nada e enviado.
std::string enderecoRemoto() {
    if (!g_porta) return {};
    char ip[INET_ADDRSTRLEN] = "127.0.0.1";
    if (!g_local) {
        const SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s == INVALID_SOCKET) return {};
        sockaddr_in e{};
        e.sin_family = AF_INET;
        e.sin_port = htons(53);
        inet_pton(AF_INET, "192.0.2.1", &e.sin_addr);  // endereco reservado para exemplos
        int n = sizeof e;
        const bool ok = !connect(s, reinterpret_cast<sockaddr*>(&e), sizeof e) && !getsockname(s, reinterpret_cast<sockaddr*>(&e), &n);
        closesocket(s);
        if (!ok || !redeLocal(ntohl(e.sin_addr.s_addr))) return {};
        inet_ntop(AF_INET, &e.sin_addr, ip, sizeof ip);
    }
    return std::string("http://") + ip + ":" + std::to_string(g_porta) + "/#" + g_chave;
}

void publicarEstado(const EstadoRemoto& e) {
    std::lock_guard<std::mutex> t(g_trava);
    g_estado = e;
}

static void publicar(std::string& onde, unsigned& serie, const std::string& json) {
    std::lock_guard<std::mutex> t(g_trava);
    if (onde == json) return;
    onde = json;
    ++serie;
}

void publicarPagina(const std::string& json) { publicar(g_pagina, g_seriePagina, json); }
void publicarFila(const std::string& json) { publicar(g_fila, g_serieFila, json); }

bool remotoOlhando() {
    const ULONGLONG o = g_olhou;
    return o && GetTickCount64() - o < 6000;
}

bool tomarAcao(std::string& acao) {
    std::lock_guard<std::mutex> t(g_trava);
    if (g_acoes.empty()) return false;
    acao = std::move(g_acoes.front());
    g_acoes.pop_front();
    return true;
}
