// O lado do mod (src/linux.cpp), sem o jogo, comandado pela entrada padrao. Usado por testes/linux/com_navegador.py.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "linux.h"
#include "qr.h"

static volatile LONG g_viva = 1, g_congelada;
static Ponte* g_p;

static DWORD WINAPI bater(LPVOID) {
    while (g_viva) {
        if (!g_congelada) g_p->batida = static_cast<LONG64>(GetTickCount64());
        quererTocadorLinux();
        Sleep(16);
    }
    return 0;
}

int main(int n, char** a) {
    if (n > 2 && !strcmp(a[1], "qr")) {  // o QR code do C++, para comparar com o do Python
        uint8_t q[33 * 33];
        if (!gerarQr(a[2], q)) return 1;
        for (const uint8_t c : q) putchar(c ? '1' : '0');
        return 0;
    }
    if (n < 2) return 2;
    g_p = static_cast<Ponte*>(calloc(1, sizeof(Ponte)));
    if (!strcmp(a[1], "windows")) {  // a mesma conversa, com o VITube.exe
        g_p = abrirPonte();
        g_p->jogo = static_cast<LONG>(GetCurrentProcessId());
        printf("%ld\n", g_p->jogo);
        fflush(stdout);
    } else {
        iniciarLinux(g_p, std::wstring(a[1], a[1] + strlen(a[1])), [](const char* t) { fprintf(stderr, "%s\n", t); });
    }
    HANDLE t = CreateThread(nullptr, 0, bater, nullptr, 0, nullptr);
    char l[256];
    while (fgets(l, sizeof l, stdin)) {
        int x = 0, y = 0, z = 0;
        char arquivo[200];
        if (sscanf_s(l, "tocar %d", &x) == 1) g_p->tocar = x;
        else if (sscanf_s(l, "app %d", &x) == 1) g_p->app = x;
        else if (sscanf_s(l, "pedido %i", &x) == 1) enviarPedido(g_p, x);
        else if (sscanf_s(l, "congelar %d", &x) == 1) g_congelada = x;
        else if (sscanf_s(l, "som %d %d %d", &x, &y, &z) == 3) g_p->radioGanho = x, g_p->radioLado = y, g_p->radioLonge = z;
        else if (!strncmp(l, "querqr", 6)) g_p->querQr = 1;
        else if (sscanf_s(l, "tela %199s", arquivo, 200u) == 1) {
            FILE* f = nullptr;
            if (!fopen_s(&f, arquivo, "wb")) fwrite(g_p->tela, sizeof g_p->tela, 1, f), fclose(f);
        } else if (!strncmp(l, "sair", 4)) break;
        const LONG64 idade = static_cast<LONG64>(GetTickCount64()) - g_p->batidaTocador;
        printf("%ld|%ld|%ld|%ld|%ld|%ld|%ld|%ld|%d|%d|%s|%s|%s\n", g_p->estado, g_p->volume, g_p->editando, g_p->sair, g_p->login, g_p->voltas,
               g_p->serieTela, g_p->temQr, g_p->batidaTocador && idade < 5000, faltaPrepararLinux(), g_p->endereco, g_p->titulo, g_p->artista);
        fflush(stdout);
    }
    g_viva = 0;
    WaitForSingleObject(t, INFINITE);
    encerrarLinux();
    return 0;
}
