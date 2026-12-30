#include <winsock2.h>
#include <ws2tcpip.h>
#include "linux.h"
#include <cstdint>
#include <cstring>
#include "imagem.h"

static constexpr u_short PORTA = 47820;
static constexpr char SAUDACAO[] = "VITUBE1\n";
static constexpr size_t SAUDACAO_N = sizeof SAUDACAO - 1, CHAVE_N = 32;
static constexpr size_t MAX_MENSAGEM = 4u << 20;
static constexpr ULONGLONG TENTAR_MS = 3000, REPETIR_MS = 250, CALADO_MS = 5000, JOGO_PARADO_MS = 4000;
static constexpr DWORD VOLTA_MS = 15;

static Ponte* g_ponte;
static std::wstring g_pasta;
static void (*g_anotar)(const char*);
static HANDLE g_linha;
static volatile LONG g_querer, g_parar, g_falta;

bool noLinux() {
    static const bool sim = [] {
        const HMODULE n = GetModuleHandleW(L"ntdll.dll");
        using Sistema = void(__cdecl*)(const char**, const char**);
        const auto f = n ? reinterpret_cast<Sistema>(reinterpret_cast<void*>(GetProcAddress(n, "wine_get_host_version"))) : nullptr;
        const char *nome = nullptr, *versao = nullptr;
        if (f) f(&nome, &versao);
        return nome && !strcmp(nome, "Linux");
    }();
    return sim;
}

static std::string lerChave() {
    HANDLE f = CreateFileW((g_pasta + L"chave.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    char b[CHAVE_N];
    DWORD n = 0;
    const bool ok = ReadFile(f, b, sizeof b, &n, nullptr) && n == sizeof b;
    CloseHandle(f);
    return ok ? std::string(b, n) : std::string();
}

class Conexao {
public:
    ~Conexao() { fechar(); }

    bool abrir(const std::string& chave) {
        s_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s_ == INVALID_SOCKET) return false;
        u_long solto = 1;
        ioctlsocket(s_, FIONBIO, &solto);
        const BOOL ja = TRUE;
        setsockopt(s_, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&ja), sizeof ja);
        sockaddr_in e{};
        e.sin_family = AF_INET;
        e.sin_port = htons(PORTA);
        e.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (connect(s_, reinterpret_cast<sockaddr*>(&e), sizeof e) && WSAGetLastError() != WSAEWOULDBLOCK) return false;
        saida_ = SAUDACAO + chave;
        // na primeira vez o systemd ainda vai abrir o tocador
        const ULONGLONG fim = GetTickCount64() + 10000;
        while (entrada_.size() < SAUDACAO_N) {
            if (g_parar || GetTickCount64() > fim || !trocar(100)) return false;
        }
        if (entrada_.compare(0, SAUDACAO_N, SAUDACAO)) return false;
        entrada_.erase(0, SAUDACAO_N);
        return true;
    }

    void fechar() {
        if (s_ != INVALID_SOCKET) closesocket(s_);
        s_ = INVALID_SOCKET;
    }

    void mandar(char tipo, const void* dados, uint32_t n) {
        saida_ += tipo;
        saida_.append(reinterpret_cast<const char*>(&n), 4);
        saida_.append(static_cast<const char*>(dados), n);
    }

    // Espera ate MS por novidades, le e escreve o que der. Falso: caiu.
    bool trocar(DWORD ms) {
        fd_set ler, escrever, erro;
        FD_ZERO(&ler);
        FD_ZERO(&escrever);
        FD_ZERO(&erro);
        FD_SET(s_, &ler);
        FD_SET(s_, &erro);
        if (!saida_.empty()) {
            FD_SET(s_, &escrever);
        }
        timeval t{static_cast<long>(ms / 1000), static_cast<long>(ms % 1000 * 1000)};
        if (select(0, &ler, &escrever, &erro, &t) == SOCKET_ERROR || FD_ISSET(s_, &erro)) return false;
        if (FD_ISSET(s_, &ler)) {
            static char b[65536];
            const int n = recv(s_, b, sizeof b, 0);
            if (n == 0 || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) return false;
            if (n > 0) entrada_.append(b, n);
        }
        if (FD_ISSET(s_, &escrever)) {
            const int n = send(s_, saida_.data(), static_cast<int>(saida_.size()), 0);
            if (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK) return false;
            if (n > 0) saida_.erase(0, n);
        }
        return saida_.size() < 65536;
    }

    // 1: ha mensagem; 0: ainda nao; -1: nao e o tocador do outro lado
    int proxima(char& tipo, std::string& dados) {
        if (entrada_.size() < 5) return 0;
        uint32_t n;
        memcpy(&n, entrada_.data() + 1, 4);
        if (n > MAX_MENSAGEM) return -1;
        if (entrada_.size() < 5 + static_cast<size_t>(n)) return 0;
        tipo = entrada_[0];
        dados.assign(entrada_, 5, n);
        entrada_.erase(0, 5 + static_cast<size_t>(n));
        return 1;
    }

private:
    SOCKET s_ = INVALID_SOCKET;
    std::string entrada_, saida_;
};

static void porTexto(char (&destino)[256], const char* de, size_t n) {
    if (n > sizeof destino - 1) n = sizeof destino - 1;
    memcpy(destino, de, n);
    destino[n] = '\0';
}

// Os contadores do tocador comecam do zero quando ele reabre: aqui so passa o quanto subiram.
struct Contadores {
    bool vistos = false;
    int32_t sair = 0, login = 0, voltas = 0;
};

static void receber(char tipo, const std::string& d, Contadores& c) {
    Ponte* p = g_ponte;
    if (tipo == 'E' && d.size() == 32) {
        int32_t v[8];
        memcpy(v, d.data(), sizeof v);
        InterlockedExchange(&p->estado, v[0]);
        InterlockedExchange(&p->editando, v[1]);
        if (c.vistos) {
            InterlockedExchangeAdd(&p->sair, v[2] - c.sair);
            InterlockedExchangeAdd(&p->login, v[3] - c.login);
            InterlockedExchangeAdd(&p->voltas, v[4] - c.voltas);
        }
        c = {true, v[2], v[3], v[4]};
        InterlockedExchange(&p->volume, v[5]);
        if (!v[6] && p->serieTela) InterlockedExchange(&p->serieTela, 0);
        InterlockedExchange64(&p->batidaTocador, static_cast<LONG64>(GetTickCount64()));
    } else if (tipo == 'T') {
        const size_t meio = d.find('\0');
        if (meio == std::string::npos || d.empty() || d.back() != '\0' || meio + 1 >= d.size()) return;
        InterlockedIncrement(&p->serie);
        porTexto(p->titulo, d.data(), meio);
        porTexto(p->artista, d.data() + meio + 1, d.size() - meio - 2);
        InterlockedIncrement(&p->serie);
    } else if (tipo == 'Q') {
        InterlockedExchange(&p->temQr, 0);
        const size_t fim = d.find('\0');
        if (fim == std::string::npos || fim >= sizeof p->endereco || d.size() != fim + 1 + sizeof p->qr) return;
        memcpy(p->endereco, d.data(), fim + 1);
        memcpy(p->qr, d.data() + fim + 1, sizeof p->qr);
        InterlockedExchange(&p->temQr, 1);
    } else if (tipo == 'I') {
        if (p->app) desenharTela(d, p);
    }
}

static void desligado() {
    InterlockedExchange64(&g_ponte->batidaTocador, 0);
    InterlockedExchange(&g_ponte->editando, 0);
    InterlockedExchange(&g_ponte->temQr, 0);
    InterlockedExchange(&g_ponte->estado, ESTADO_ABRINDO);
    InterlockedExchange(&g_ponte->serieTela, 0);
}

static void conversar(Conexao& c) {
    Ponte* p = g_ponte;
    InterlockedExchange(&p->lidos, p->escritos);  // o que veio antes dele nao vale mais
    int32_t antes[7]{};
    ULONGLONG mandado = 0, ouvido = GetTickCount64();
    Contadores contadores;
    std::string dados;
    while (!g_parar) {
        const ULONGLONG agora = GetTickCount64();
        const bool congelado = static_cast<LONG64>(agora) - p->batida >= static_cast<LONG64>(JOGO_PARADO_MS);
        const int32_t estado[7] = {p->tocar, p->app, congelado, InterlockedExchange(&p->querQr, 0), p->radioGanho, p->radioLado, p->radioLonge};
        if (!mandado || memcmp(estado, antes, sizeof antes) || agora - mandado >= REPETIR_MS) {
            c.mandar('J', estado, sizeof estado);
            memcpy(antes, estado, sizeof antes);
            mandado = agora;
        }
        while (const LONG pedido = tomarPedido(p)) {
            const int32_t v = pedido;
            c.mandar('P', &v, sizeof v);
        }
        if (!c.trocar(VOLTA_MS)) return;
        char tipo = 0;
        for (int ha; (ha = c.proxima(tipo, dados)) != 0;) {
            if (ha < 0) return;
            receber(tipo, dados, contadores);
            ouvido = GetTickCount64();
        }
        if (GetTickCount64() - ouvido > CALADO_MS * 4) return;  // abrir o navegador pode segurar o tocador por alguns segundos
    }
}

static DWORD WINAPI trabalhar(LPVOID) {
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w)) return 1;
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    ULONGLONG tentar = 0;
    int falhas = 0;
    while (!g_parar) {
        if (!g_querer || GetTickCount64() < tentar) {
            Sleep(VOLTA_MS);
            continue;
        }
        const std::string chave = lerChave();
        bool ligou = false;
        if (!chave.empty()) {
            Conexao c;
            if (c.abrir(chave)) {
                ligou = true;
                falhas = 0;
                InterlockedExchange(&g_falta, 0);
                g_anotar("[VITube] ligado ao tocador do Linux");
                conversar(c);
                g_anotar("[VITube] o tocador do Linux desligou");
                desligado();
            }
        }
        if (!ligou) {
            InterlockedExchange(&g_falta, 1);
            if (falhas++ == 0)
                g_anotar(chave.empty() ? "[VITube] Linux: falta rodar o vitube.py uma vez" : "[VITube] Linux: o tocador nao atende; rode o vitube.py de novo");
        }
        InterlockedExchange(&g_querer, 0);  // so tenta outra vez se o jogo ainda precisar
        tentar = GetTickCount64() + TENTAR_MS;
    }
    soltarImagem();
    if (com) CoUninitialize();
    WSACleanup();
    return 0;
}

void iniciarLinux(Ponte* ponte, const std::wstring& pasta, void (*anotar)(const char*)) {
    if (g_linha || !ponte) return;
    g_ponte = ponte;
    g_pasta = pasta;
    g_anotar = anotar;
    g_parar = 0;
    g_linha = CreateThread(nullptr, 0, trabalhar, nullptr, 0, nullptr);
}

void quererTocadorLinux() { InterlockedExchange(&g_querer, 1); }
bool faltaPrepararLinux() { return g_falta != 0; }

void encerrarLinux() {
    if (!g_linha) return;
    InterlockedExchange(&g_parar, 1);
    WaitForSingleObject(g_linha, INFINITE);  // cada volta dura no maximo decimos de segundo
    CloseHandle(g_linha);
    g_linha = nullptr;
}
