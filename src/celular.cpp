#include "ombros.h"
#include "celular.h"
#include "linux.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "icone.h"
#include "natives.h"
#include "teclado.h"

static constexpr uint32_t joaat(const char* t) {
    uint32_t h = 0;
    for (; *t; t++) h += static_cast<unsigned char>(*t), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}

static constexpr uint32_t APP = joaat("wamana_radioyoutube");
static constexpr char NOME[] = "VITube";
static constexpr uint64_t ESPIAR = 0x0D8086C86FDC8EFCull;  // EVENTS_UI_PEEK_MESSAGE(canal, saida)
static constexpr uint32_t CELULAR = joaat("cellphone"), FOCO = joaat("item_focused"), ESCOLHA = joaat("item_selected");
static constexpr uint32_t SAIDA = joaat("temp_exit_screen"), ABRIR_FOCADO = 0xE15DE0A1;
static constexpr WORD CIMA = 1, BAIXO = 2, ESQUERDA = 4, DIREITA = 8, BOTAO_A = 0x1000, BOTAO_B = 0x2000;  // como no XInput
static constexpr float TOPO = 0.045f;  // a faixa de cima fica livre para o recorte da tela do celular
static constexpr ULONGLONG DICA_MS = 6000, SEGURAR_MS = 450;

static HMODULE g_modulo;
static Ponte* g_ponte;
static bool g_pronto;
static std::atomic<uint32_t> g_foco{0};
static std::atomic<bool> g_aberto{false};     // o icone foi escolhido
static std::atomic<bool> g_mostrado{false};   // e a tela do app esta mesmo a vista
static std::atomic<int> g_focosPorBaixo{0};  // o jogo recebeu as setas mesmo com o app aberto
static int g_dono;
static LONG g_sairVisto, g_loginVisto;
static ULONGLONG g_abertoEm, g_loginAte;
static bool g_botoesSoltos, g_fechar;
static ULONGLONG g_voltarEm;  // um "voltar" ainda sem resposta do tocador
static LONG g_voltasVistas;
static Teclado g_teclado;
static bool g_controle;  // ha um controle, e a ultima tecla nao veio do teclado do PC
static bool g_painel;    // os controles da musica, abertos segurando o X
static int g_botao;      // qual deles esta escolhido
static bool g_naLista;   // o teclado desceu para escolher uma sugestao

// Na thread do jogo, dentro da leitura que o proprio celular faz: so copiar e voltar.
static void aoEspiar(uint64_t, const uint64_t* args, int argc, const uint64_t* ret) {
    if (argc < 2 || !ret || !(ret[0] & 0xFF) || static_cast<uint32_t>(args[0]) != CELULAR) return;
    uint64_t c[2];
    __try {
        memcpy(c, reinterpret_cast<const void*>(args[1]), sizeof c);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    const uint32_t evento = static_cast<uint32_t>(c[0]), valor = static_cast<uint32_t>(c[1]);
    if (evento == FOCO) {
        if (g_aberto && valor != APP) ++g_focosPorBaixo;
        g_foco = valor;
    } else if (evento == ESCOLHA && valor == ABRIR_FOCADO) {
        g_aberto = g_foco == APP;  // outro app aberto por baixo: o nosso sai da frente
    } else if (evento == ESCOLHA && valor == SAIDA) {
        g_foco = 0;
        g_aberto = false;
    }
}

static bool vivo() { return g_ponte->batidaTocador && static_cast<LONG64>(GetTickCount64()) - g_ponte->batidaTocador < 3000; }

bool appAberto() { return g_mostrado; }
bool appEditando() { return g_mostrado && g_ponte && g_ponte->editando && vivo(); }
static bool tecladoAberto() { return g_controle && !g_naLista && appEditando(); }

static void mandar(LONG pedido) {
    if (pedido == PEDIDO_VOLTAR) {
        if (!vivo() || !g_ponte->serieTela) {  // nada para voltar: sem isto o app prenderia o controle
            g_fechar = true;
            return;
        }
        if (!g_voltarEm) g_voltarEm = GetTickCount64(), g_voltasVistas = g_ponte->voltas;
    }
    enviarPedido(g_ponte, pedido);
}

static void aoTeclar(DWORD vk, WORD, BYTE, BOOL, BOOL, BOOL, BOOL solta) {
    if (solta || !g_mostrado || !g_ponte || (g_dono && !inputOwnerIsTop(g_dono))) return;
    if (qrNoCelular()) {
        if (vk == VK_RETURN || vk == VK_BACK) fecharQr();
        return;
    }
    if (!appEditando()) {
        switch (vk) {
            case VK_UP: return mandar(PEDIDO_CIMA);
            case VK_DOWN: return mandar(PEDIDO_BAIXO);
            case VK_LEFT: return mandar(PEDIDO_ESQUERDA);
            case VK_RIGHT: return mandar(PEDIDO_DIREITA);
            case VK_RETURN: return mandar(PEDIDO_ENTRAR);
            case VK_BACK: return mandar(PEDIDO_VOLTAR);
            default: return;
        }
    }
    if (vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT) return;  // o controle chega aqui tambem; quem le e lerControle
    g_controle = false;
    if (vk == VK_BACK || vk == VK_RETURN || vk == VK_ESCAPE) return mandar(PEDIDO_LETRA + static_cast<LONG>(vk));
    char u[16];
    const int n = keyToText(vk, u, sizeof u);
    if (n <= 0 || n >= static_cast<int>(sizeof u)) return;
    wchar_t letras[16];
    const int m = MultiByteToWideChar(CP_UTF8, 0, u, n, letras, 16);
    for (int i = 0; i < m; ++i)
        if (letras[i] >= 32) mandar(PEDIDO_LETRA + letras[i]);
}

static const struct { const char* nome; LONG pedido; } BOTOES[9] = {
    {"Anterior", PEDIDO_ANTERIOR}, {"Pausar", PEDIDO_PAUSAR}, {"Próxima", PEDIDO_PROXIMA},
    {"Volume -", PEDIDO_MENOS}, {"Volume +", PEDIDO_MAIS}, {"Buscar", PEDIDO_BUSCAR},
    {"Início", PEDIDO_INICIO}, {"Biblioteca", PEDIDO_BIBLIOTECA}, {"QR code", PEDIDO_NENHUM},
};

static void usarPainel(WORD setas, WORD novos) {
    int l = g_botao / 3, c = g_botao % 3;
    if (setas & CIMA) l = (l + 2) % 3;
    else if (setas & BAIXO) l = (l + 1) % 3;
    else if (setas & ESQUERDA) c = (c + 2) % 3;
    else if (setas & DIREITA) c = (c + 1) % 3;
    g_botao = l * 3 + c;
    if (novos & BOTAO_B) g_painel = false;
    if (!(novos & BOTAO_A)) return;
    if (BOTOES[g_botao].pedido) mandar(BOTOES[g_botao].pedido);
    else pedirQr();
    if (g_botao >= 5) g_painel = false;  // os outros se repetem: o painel fica
}

static ULONGLONG g_faixaAte;  // ate quando o volume ou a troca de musica fica escrito embaixo
static int g_faixa;           // a ultima Ombros::Acao
static bool g_dirigindo;

static void lerOmbros(const VhPad& p, bool comecou) {
    static Ombros ombros;
    if (comecou) ombros = Ombros{}, g_faixaAte = 0;
    g_dirigindo = segurarOmbros();
    const ULONGLONG agora = GetTickCount64();
    const int acao = ombros.quadro(p.buttons, p.leftTrigger, p.rightTrigger, !g_dirigindo, agora);
    if (!acao) return;
    static constexpr LONG PEDIDOS[] = {0, PEDIDO_MENOS, PEDIDO_MAIS, PEDIDO_ANTERIOR, PEDIDO_PROXIMA};
    enviarPedido(g_ponte, PEDIDOS[acao]);
    g_controle = true;
    g_faixa = acao;
    g_faixaAte = agora + 1500;
}

// Direcional com repeticao, A e B. O botao que abriu o app precisa ser solto antes.
static void lerControle(bool comecou) {
    static WORD antes;
    static ULONGLONG repetirEm;
    VhPad p{};
    if (g_dono && !inputOwnerIsTop(g_dono)) {
        antes = 0xFFFF;
        return;
    }
    const bool ha = getPadState(&p) != FALSE;
    lerOmbros(p, comecou);
    if (p.buttons) g_controle = true;
    if (!ha) g_controle = false;
    g_botoesSoltos = !(p.buttons & (BOTAO_A | BOTAO_B));
    static ULONGLONG apertouEm;
    if (comecou) antes = 0xFFFF, apertouEm = 0;
    const WORD novos = p.buttons & ~antes;
    const ULONGLONG agora = GetTickCount64();
    WORD setas = novos & (CIMA | BAIXO | ESQUERDA | DIREITA);
    if (setas) repetirEm = agora + 400;
    else if ((p.buttons & antes & 15) && antes != 0xFFFF && agora >= repetirEm) setas = p.buttons & 15, repetirEm = agora + 130;
    antes = antes == 0xFFFF && p.buttons ? static_cast<WORD>(0xFFFF) : p.buttons;
    if (antes == 0xFFFF) return;
    static bool editava;
    const bool edita = appEditando();
    if (edita != editava) {
        editava = edita;
        g_naLista = false;
        g_teclado.inicio();
        g_painel = false;
        apertouEm = 0;
        if (edita) return;  // o X que abriu o campo nao digita
    }
    if (qrNoCelular()) {
        if (novos & (BOTAO_A | BOTAO_B)) fecharQr();
        apertouEm = 0;
        return;
    }
    if (tecladoAberto()) {
        if (setas & CIMA) {
            if (!g_teclado.mover(0, -1)) g_naLista = true;
        } else if (setas & BAIXO) g_teclado.mover(0, 1);
        else if (setas & ESQUERDA) g_teclado.mover(-1, 0);
        else if (setas & DIREITA) g_teclado.mover(1, 0);
        if (novos & BOTAO_A) mandar(PEDIDO_LETRA + g_teclado.letra());
        if (novos & BOTAO_B) mandar(PEDIDO_LETRA + 27);
        return;
    }
    if (g_painel) return usarPainel(setas, novos);
    if (edita && g_naLista && (novos & BOTAO_B)) {
        g_naLista = false;
        return;
    }
    if (setas & CIMA) mandar(PEDIDO_CIMA);
    else if (setas & BAIXO) mandar(PEDIDO_BAIXO);
    else if (setas & ESQUERDA) mandar(PEDIDO_ESQUERDA);
    else if (setas & DIREITA) mandar(PEDIDO_DIREITA);
    // X curto escolhe, ao soltar; segurado, abre os controles
    if (novos & BOTAO_A) apertouEm = agora;
    if (!apertouEm) {
    } else if (!(p.buttons & BOTAO_A)) {
        apertouEm = 0;
        mandar(PEDIDO_ENTRAR);
    } else if (agora - apertouEm >= SEGURAR_MS) {
        apertouEm = 0;
        g_painel = true;
        g_botao = 4;
    }
    if (novos & BOTAO_B) mandar(PEDIDO_VOLTAR);
}

static int nomeEmbaixo() {
    static int camada;
    if (camada > 0) return camada;
    constexpr uint32_t COR = 0xD4002ADC;
    constexpr float w = 0.12f + 0.027f * (sizeof NOME - 1), h = 0.055f, x = 0.5f - w / 2, y = 0.85f, r = 0.02f, c = 0.012f;
    camada = layerBegin(0);
    drawRect(x + r, y, w - 2 * r, h, COR);
    drawRect(x, y + c, r, h - 2 * c, COR);
    drawRect(x + w - r, y + c, r, h - 2 * c, COR);
    drawText(NOME, 0.5f, y + 0.014f, 0.025f, 0xFFFFFFFF, 1);
    layerEnd();
    return camada;
}

static void faixa(const char* a, const char* b) {
    drawRect(0.f, 0.86f, 1.f, 0.14f, 0x101010F0);
    drawText(a, 0.5f, 0.88f, 0.026f, 0xFFFFFFFF, 1);
    drawText(b, 0.5f, 0.915f, 0.026f, 0xFFFFFFFF, 1);
}

// O que o ombro ou o gatilho acabou de fazer. VOLUME: de 0 a 100, ou negativo enquanto nao se sabe.
static void desenharFaixa(int acao, int volume) {
    drawRect(0.f, 0.90f, 1.f, 0.10f, 0x101010F0);
    if (acao > Ombros::MAIS || volume < 0) {
        drawText(acao > Ombros::MAIS ? (acao == Ombros::PROXIMA ? "Próxima música" : "Música anterior") : "Volume", 0.5f, 0.932f, 0.030f, 0xFFFFFFFF, 1);
        return;
    }
    char t[24];
    snprintf(t, sizeof t, "Volume %d%%", volume);
    drawText(t, 0.5f, 0.915f, 0.030f, 0xFFFFFFFF, 1);
    drawRect(0.1f, 0.965f, 0.8f, 0.010f, 0x606060FF);
    if (volume) drawRect(0.1f, 0.965f, 0.008f * volume, 0.010f, 0xFF0033FF);
}

static void desenharTeclado() {
    constexpr float TOPO_T = 0.63f, ALTURA = 0.064f, FOLGA = 0.005f;
    drawRect(0.f, TOPO_T, 1.f, 1.f - TOPO_T, 0x181818FF);
    for (int l = 0; l < Teclado::LINHAS; ++l) {
        for (int c = 0; c < Teclado::quantas(l); ++c) {
            const Tecla t = Teclado::tecla(l, c);
            const bool escolhida = l == g_teclado.linha && c == g_teclado.coluna;
            const float y = TOPO_T + 0.01f + ALTURA * l;
            drawRect(t.x + FOLGA, y + FOLGA, t.largura - 2 * FOLGA, ALTURA - 2 * FOLGA, escolhida ? 0xFFFFFFFF : 0x3A3A3AFF);
            drawText(t.nome, t.x + t.largura / 2, y + 0.017f, 0.028f, escolhida ? 0x101010FF : 0xFFFFFFFF, 1);
        }
    }
}

static void desenharPainel() {
    constexpr float TOPO_P = 0.68f, L = 0.32f, A = 0.075f, FOLGA = 0.008f;
    drawRect(0.f, TOPO_P, 1.f, 1.f - TOPO_P, 0x181818FF);
    char titulo[48] = "Controles";
    if (const LONG v = g_ponte->volume) snprintf(titulo, sizeof titulo, "Volume %ld%%", v - 1);
    drawText(titulo, 0.5f, TOPO_P + 0.014f, 0.028f, 0xFFFFFFFF, 1);
    for (int i = 0; i < 9; ++i) {
        const float x = 0.02f + L * (i % 3), y = TOPO_P + 0.055f + A * (i / 3);
        const bool escolhido = i == g_botao;
        const char* nome = i == 1 && g_ponte->estado != ESTADO_TOCANDO ? "Tocar" : BOTOES[i].nome;
        drawRect(x + FOLGA, y + FOLGA, L - 2 * FOLGA, A - 2 * FOLGA, escolhido ? 0xFFFFFFFF : 0x3A3A3AFF);
        drawText(nome, x + L / 2, y + 0.023f, 0.026f, escolhido ? 0x101010FF : 0xFFFFFFFF, 1);
    }
}

// Cada quadradinho com um numero inteiro de pontos, para a camera ler bem.
static void desenharQrNoApp(int estado) {
    static int textura = -1;
    static std::string doEndereco;
    constexpr int PONTO = 11, BORDA = 4, LADO = (QR_LADO + 2 * BORDA) * PONTO;
    constexpr float L = LADO / 512.f, A = LADO / 1024.f;
    drawRect(0.f, 0.f, 1.f, 1.f, 0x1C1533FF);
    drawText("Abra no seu celular", 0.5f, 0.13f, 0.040f, 0xF7F2FFFF, 1);
    drawText("Aponte a câmera para o código", 0.5f, 0.19f, 0.027f, 0xB9ADD9FF, 1);
    if (estado != 3) {
        drawText(estado == 2 ? "Não abriu." : "Preparando...", 0.5f, 0.42f, 0.032f, 0xF7F2FFFF, 1);
        if (estado == 2) drawText("Confira se o PC está na rede", 0.5f, 0.47f, 0.027f, 0xB9ADD9FF, 1);
    } else {
        if (doEndereco != g_ponte->endereco) {
            doEndereco = g_ponte->endereco;
            std::vector<uint32_t> px(LADO * LADO, 0xFFFFFFFF);
            for (int y = 0; y < QR_LADO * PONTO; ++y)
                for (int x = 0; x < QR_LADO * PONTO; ++x)
                    if (g_ponte->qr[y / PONTO * QR_LADO + x / PONTO]) px[(y + BORDA * PONTO) * LADO + x + BORDA * PONTO] = 0xFF000000;
            if (textura < 0) textura = createTextureFromPixels(px.data(), LADO, LADO);
            else setTexturePixels(textura, px.data(), LADO, LADO);
        }
        if (textura >= 0) drawImage(textura, (1.f - L) / 2, 0.245f, L, A, 1.f);
        drawText("Use o mesmo Wi-Fi do PC.", 0.5f, 0.71f, 0.027f, 0xB9ADD9FF, 1);
        drawText(noLinux() ? "Não abriu? Veja o firewall." : "Se o Windows perguntar, permita.", 0.5f, 0.75f, 0.027f, 0xB9ADD9FF, 1);
    }
    drawText("Círculo fecha", 0.5f, 0.86f, 0.030f, 0xFFCF87FF, 1);
}

// Duas texturas em rodizio: assim a camada muda a cada imagem e o celular e pintado de novo.
static int telaDoApp(bool ligada) {
    static int camada, texturas[2] = {-1, -1}, vez;
    static LONG serie;
    static int desenho = -1;
    static std::vector<uint32_t> px;
    bool nova = false;
    const LONG s = InterlockedCompareExchange(&g_ponte->serieTela, 0, 0);
    if (s == 0) serie = 0;
    else if (!(s & 1) && s != serie) {
        px.assign(g_ponte->tela, g_ponte->tela + TELA_L * TELA_A);
        if (InterlockedCompareExchange(&g_ponte->serieTela, 0, 0) == s) {
            serie = s;
            vez ^= 1;
            if (texturas[vez] < 0) texturas[vez] = createTextureFromPixels(px.data(), TELA_L, TELA_A);
            else setTexturePixels(texturas[vez], px.data(), TELA_L, TELA_A);
            nova = true;
        }
    }
    if (g_ponte->login != g_loginVisto) g_loginVisto = g_ponte->login, g_loginAte = GetTickCount64() + DICA_MS;
    const int qr = qrNoCelular();
    const int aviso = qr ? 20000 + qr
                      : !vivo() || !serie ? (faltaPrepararLinux() ? 8 : g_ponte->estado == ESTADO_SEM_NAVEGADOR ? 9 : g_ponte->estado == ESTADO_ERRO ? 1 : 2)
                      : tecladoAberto() ? 100 + g_teclado.linha * Teclado::MAX + g_teclado.coluna
                      : appEditando() ? (g_controle ? 6 : 3)
                      : !g_painel && GetTickCount64() < g_faixaAte ? -10 * static_cast<int>(g_faixa <= Ombros::MAIS ? g_ponte->volume : 0) - g_faixa
                      : GetTickCount64() < g_loginAte ? 5
                      : g_painel ? 1000 + g_botao + 10 * g_ponte->volume + (g_ponte->estado == ESTADO_TOCANDO ? 5000 : 0)
                      : !ligada && GetTickCount64() - g_abertoEm < DICA_MS ? 4
                      : g_controle && GetTickCount64() - g_abertoEm < 2 * DICA_MS ? 7 : 0;
    if (camada > 0 && !nova && aviso == desenho) return camada;
    desenho = aviso;
    camada = layerBegin(camada > 0 ? camada : 0);
    drawRect(0.f, 0.f, 1.f, 1.f, 0x0F0F0FFF);
    if (qr) {
        desenharQrNoApp(qr);
    } else if (aviso == 1 || aviso == 2 || aviso == 8 || aviso == 9) {
        drawText("VITube", 0.5f, 0.40f, 0.045f, 0xFFFFFFFF, 1);
        drawText(aviso == 1 ? "Não abriu. Confira a internet." : aviso == 8 ? "Rode o vitube.py uma vez." : aviso == 9 ? "Instale Chrome ou Chromium." : "Abrindo...", 0.5f, 0.48f, 0.028f, 0xC8C8C8FF, 1);
    } else if (texturas[vez] >= 0) {
        drawImage(texturas[vez], 0.f, TOPO, 1.f, static_cast<float>(TELA_A) / 1024.f, 1.f);
    }
    if (aviso == 3) faixa("Digite no teclado", "Enter busca, Esc cancela");
    if (aviso == 6) faixa("Escolha na lista", "Círculo volta ao teclado");
    if (aviso == 7) {
        const bool xbox = getPadKind() == VH_PAD_XBOX;
        if (g_dirigindo) faixa(xbox ? "LB e RB mudam o volume" : "L1 e R1 mudam o volume", xbox ? "Segure o A para mais" : "Segure o X para mais");
        else faixa(xbox ? "LB RB volume, LT RT música" : "L1 R1 volume, L2 R2 música", xbox ? "Segure o A para mais" : "Segure o X para mais");
    }
    if (aviso < 0) desenharFaixa(-aviso % 10, -aviso / 10 - 1);
    if (qr) {
    } else if (aviso >= 1000) desenharPainel();
    else if (aviso >= 100) desenharTeclado();
    if (aviso == 4) faixa("Escolha aqui. A música toca", "no carro ou no fone, no VITube");
    if (aviso == 5) faixa("Para entrar na conta, use", "F4 > VITube > Escolher musica");
    layerEnd();
    return camada;
}

static void abrir() {
    g_abertoEm = GetTickCount64();
    g_focosPorBaixo = 0;
    g_sairVisto = g_ponte->sair;
    g_loginVisto = g_ponte->login;
    g_loginAte = 0;
    g_fechar = false;
    g_painel = false;
    g_voltarEm = 0;
    g_dono = inputOwnerPush(g_modulo, "VITube celular", VH_BLOCK_PAD_NAV);
    InterlockedExchange(&g_ponte->app, 1);
    logLine("[VITube] app do celular aberto");
}

static void fechar() {
    fecharQr();  // senao ele pularia para o meio da tela do jogo
    if (g_dono) inputOwnerPop(g_dono);
    g_dono = 0;
    if (g_ponte) InterlockedExchange(&g_ponte->app, 0);
    char l[96];
    snprintf(l, sizeof l, "[VITube] app do celular fechado, %d focos por baixo", g_focosPorBaixo.load());
    logLine(l);
}

// O jogo carrega a imagem aos poucos: perguntar de novo ate ela chegar. Sem ela fica o icone cinza.
static void trocarIcone() {
    static bool acabou;
    static ULONGLONG proxima, desde;
    const ULONGLONG agora = GetTickCount64();
    if (acabou || agora < proxima) return;
    if (!desde) desde = agora;
    proxima = agora + 250;
    const int r = pictureDictionaryLoad(ICONE_PASTA);
    if (r == 0 && agora - desde < 60000) return;
    if (r < 0 && agora - desde < 15000) return;  // no comeco o jogo pode ainda nao ter lido a lista
    acabou = true;
    const bool ok = r == 1 && uiPictureSwap(ICONE_NOME, ICONE_PASTA, ICONE_IMAGEM);
    char l[80];
    snprintf(l, sizeof l, "[VITube] icone %s (imagem %d)", ok ? "trocado" : "NAO trocado", r);
    logLine(l);
}

void iniciarCelular(HMODULE modulo, Ponte* ponte) {
    g_modulo = modulo;
    g_ponte = ponte;
    if (!ponte) return;
    g_pronto = nativeWatch(ESPIAR, aoEspiar) && phoneAppAdd(APP, ICONE_NOME);
    InterlockedExchange(&ponte->app, 0);
    logLine(g_pronto ? "[VITube] app posto no celular" : "[VITube] app NAO posto no celular");
    keyboardHandlerRegister(aoTeclar);
}

bool celular(bool ligada) {
    static bool antes;
    static int mostrada;
    trocarIcone();
    if (!g_pronto) return false;
    const bool tela = phoneScreenOpen() != FALSE;
    static ULONGLONG semTela;
    const ULONGLONG agora = GetTickCount64();
    if (tela) semTela = 0;
    else if (!semTela) semTela = agora;
    if (g_aberto && !tela && (antes || agora - semTela > 500)) g_aberto = false;
    // "voltar" na primeira pagina. So com os botoes soltos, senao o jogo tambem recebe o B e guarda o celular
    if (g_voltarEm && g_ponte->voltas != g_voltasVistas) g_voltarEm = 0;
    if (g_ponte->sair != g_sairVisto || (g_voltarEm && agora - g_voltarEm > 3000)) g_fechar = true;
    const bool teclasSoltas = !(GetAsyncKeyState(VK_BACK) & 0x8000) && !(GetAsyncKeyState(VK_RETURN) & 0x8000);
    if (g_aberto && antes && g_fechar && g_botoesSoltos && teclasSoltas) g_aberto = false;
    const bool aberto = g_aberto && tela;
    g_mostrado = aberto;
    if (aberto != antes) aberto ? abrir() : fechar();
    if (aberto) {
        lerControle(!antes);
        if (appEditando()) blockGameInput(VH_BLOCK_KEYBOARD);
        else
            for (const int vk : {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_BACK}) blockGameKey(vk);
    }
    antes = aberto;
    const int quer = aberto ? telaDoApp(ligada) : tela && g_foco == APP ? nomeEmbaixo() : 0;
    if (quer != mostrada) phoneScreenShow(quer), mostrada = quer;
    return aberto;
}

void encerrarCelular() {
    uiPictureRestore(ICONE_NOME);
    keyboardHandlerUnregister(aoTeclar);
    if (!g_pronto) return;
    if (g_dono) inputOwnerPop(g_dono);
    g_dono = 0;
    g_aberto = false;
    g_mostrado = false;
    phoneScreenShow(0);
    phoneAppRemove(APP);
    if (g_ponte) InterlockedExchange(&g_ponte->app, 0);
    g_ponte = nullptr;
    g_pronto = false;
}
