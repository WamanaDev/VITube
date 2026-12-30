// Memoria compartilhada entre o mod (dentro do jogo) e o tocador (programa separado com o YouTube Music).
// O Windows entrega zerada; so vale nesta sessao do usuario e some quando os dois fecham.
#pragma once
#include <windows.h>
#include <cstdint>

#define PONTE_NOME L"Local\\VITube.ponte.2"

enum Pedido : LONG {
    PEDIDO_NENHUM, PEDIDO_PROXIMA, PEDIDO_ANTERIOR, PEDIDO_MOSTRAR, PEDIDO_MAIS, PEDIDO_MENOS,
    // so com o app do celular aberto
    PEDIDO_CIMA, PEDIDO_BAIXO, PEDIDO_ESQUERDA, PEDIDO_DIREITA, PEDIDO_ENTRAR, PEDIDO_VOLTAR,
    PEDIDO_PAUSAR, PEDIDO_BUSCAR, PEDIDO_INICIO, PEDIDO_BIBLIOTECA,
    PEDIDO_LETRA = 0x10000,  // mais o codigo UTF-16 da letra; 8 apaga, 13 confirma, 27 sai do campo
};
enum Estado : LONG { ESTADO_ABRINDO, ESTADO_ERRO, ESTADO_PAUSADO, ESTADO_TOCANDO, ESTADO_SEM_MUSICA,
                     ESTADO_SEM_NAVEGADOR };  // o ultimo so no Linux

static constexpr int TELA_L = 512, TELA_A = 960;  // a tela do app, em pixels
static constexpr int QR_LADO = 33;
static constexpr LONG FILA = 64;

struct Ponte {
    // escrito pelo mod
    volatile LONG jogo;       // pid do jogo
    volatile LONG tocar;      // 1: a estacao esta ligada
    volatile LONG64 batida;   // GetTickCount64 do ultimo quadro do jogo
    volatile LONG app;        // 1: o app do celular esta aberto
    volatile LONG fila[FILA]; // os Pedidos; o mod escreve e o tocador le
    volatile LONG escritos;
    // escrito pelo tocador
    volatile LONG lidos;
    volatile LONG estado;     // um Estado
    volatile LONG64 batidaTocador;
    volatile LONG serie;      // impar enquanto os textos mudam
    char titulo[256];         // UTF-8
    char artista[256];
    volatile LONG editando;   // 1: ha um campo de texto com o cursor
    volatile LONG sair;       // sobe quando o "voltar" ja estava na primeira pagina
    volatile LONG login;      // sobe quando a conta foi pedida pelo celular: so na janela do PC
    volatile LONG temQr;      // 1: endereco e qr valem
    char endereco[96];        // do controle pelo celular real
    uint8_t qr[QR_LADO * QR_LADO];  // 1: quadradinho preto
    volatile LONG serieTela;  // impar enquanto a tela muda; 0: ainda sem tela
    uint32_t tela[TELA_L * TELA_A];  // BGRA
    volatile LONG voltas;     // quantos PEDIDO_VOLTAR o tocador ja resolveu
    volatile LONG querQr;     // escrito pelo mod: 1 pede o controle pelo celular real
    volatile LONG volume;     // escrito pelo tocador: de 0 a 100, mais 1; 0: ainda nao se sabe
    // escrito pelo mod, em milesimos: a musica sai de um radio do cenario (Som, em ambiente.h)
    volatile LONG radioGanho; // mais 1; 0: carro ou fone, sem efeito
    volatile LONG radioLado;
    volatile LONG radioLonge;
};

// O nome so existe enquanto alguem guarda o handle: fecha-lo antes daria uma memoria separada para cada lado.
inline HANDLE g_ponteHandle;

inline Ponte* abrirPonte() {
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(Ponte), PONTE_NOME);
    if (!m) return nullptr;
    void* p = MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Ponte));
    if (p) g_ponteHandle = m;
    else CloseHandle(m);
    return static_cast<Ponte*>(p);
}

inline void fecharPonte(Ponte* p) {
    if (p) UnmapViewOfFile(p);
    if (g_ponteHandle) CloseHandle(g_ponteHandle);
    g_ponteHandle = nullptr;
}

// So o mod escreve na fila. Cheia (tocador parado): o pedido se perde.
inline void enviarPedido(Ponte* p, LONG pedido) {
    const ULONG e = static_cast<ULONG>(p->escritos);
    if (e - static_cast<ULONG>(p->lidos) >= static_cast<ULONG>(FILA)) return;
    InterlockedExchange(&p->fila[e % FILA], pedido);
    InterlockedIncrement(&p->escritos);
}

// So o tocador le.
inline LONG tomarPedido(Ponte* p) {
    const ULONG l = static_cast<ULONG>(p->lidos);
    const ULONG quantos = static_cast<ULONG>(p->escritos) - l;
    if (!quantos) return PEDIDO_NENHUM;
    if (quantos > static_cast<ULONG>(FILA)) {  // nunca deveria acontecer: recomeca do ponto certo
        InterlockedExchange(&p->lidos, p->escritos);
        return PEDIDO_NENHUM;
    }
    const LONG pedido = p->fila[l % FILA];
    InterlockedIncrement(&p->lidos);
    return pedido;
}
