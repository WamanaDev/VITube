// VITube: uma estacao na roda de radios do jogo que toca o YouTube Music do usuario.
//
// A musica sai do tocador (VITube\VITube.exe), um programa separado com o site oficial. Este arquivo cria
// a estacao, avisa o tocador quando ela esta ligada e desenha o cartao e o QR code; o app do celular e o celular.cpp. O ViceHook so toca numa
// estacao de mod os arquivos de uma pasta, entao a pasta dela tem um arquivo de silencio.
//
// Feito com o SDK do ViceHook 0.27.0 e a interface de addons 1.3 do Kerosene.
#include <cmath>
#include <iterator>
#include <mutex>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "natives.h"
#include "kerosene_addon.h"
#include "celular.h"
#include "ambiente.h"
#include "motor.h"
#include "atalho.h"
#include "icone.h"
#include "ponte.h"
#include "linux.h"

#define MOD_ID "wamana.radioyoutube"  // nunca muda: o Kerosene guarda os ajustes por ele
#define MOD_NAME "VITube"
#define MOD_VERSION "0.0.3"

static constexpr ULONGLONG CARTAO_MS = 6000;
static constexpr ULONGLONG TOCADOR_SUMIDO_MS = 5000;
static constexpr ULONGLONG REABRIR_MS = 15000;
static constexpr int MAX_ABERTURAS = 5;
static constexpr ULONGLONG QR_MS = 60000;

enum : LONG { SINTONIZAR = 100, DEVOLVER, MOSTRAR_QR };            // os outros pedidos sao os da ponte

static HMODULE g_modulo;
static uint32_t g_estacao;      // 0: nao criada
static bool g_sintonizada;      // o mod mudou o radio do carro e ainda nao devolveu
static volatile LONG g_pedido;  // os menus so anotam e o laco executa
static Ponte* g_ponte;
static const KeroseneApiV1* volatile g_kerosene;
static LONG g_adiado;           // um pedido a espera do tocador
static ULONGLONG g_adiadoAte;
static ULONGLONG g_qrAte;       // ate quando o QR code fica na tela
static volatile LONG64 g_atalhoAte;  // o atalho do controle esta em uso: o Kerosene tambem segura
static volatile LONG g_kerosenePegou;

static void KEROSENE_CALL pedirNoKerosene(void* qual) {
    InterlockedExchange(&g_pedido, static_cast<LONG>(reinterpret_cast<INT_PTR>(qual)));
}
static void pedirNoViceHook(int, int, int, void* qual) { pedirNoKerosene(qual); }

struct Opcao {
    const char* nome;
    const char* ajuda;
    INT_PTR pedido;
};
static const Opcao OPCOES[] = {
    {"Escolher musica", "Abre a janela do YouTube Music por cima do jogo. Feche a janela para voltar.", PEDIDO_MOSTRAR},
    {"Proxima musica", "Pula para a proxima musica. Dirigindo: segure circulo + direita.", PEDIDO_PROXIMA},
    {"Musica anterior", "Volta para a musica anterior. Dirigindo: segure circulo + esquerda.", PEDIDO_ANTERIOR},
    {"Controlar pelo meu celular", "Mostra um QR code por 1 minuto. Escolha de novo para esconder.", MOSTRAR_QR},
    {"Aumentar volume", "Aumenta o volume do YouTube Music. Dirigindo: segure circulo + cima, ou Page Up.", PEDIDO_MAIS},
    {"Diminuir volume", "Diminui o volume do YouTube Music. Dirigindo: segure circulo + baixo, ou Page Down.", PEDIDO_MENOS},
    {"Sintonizar VITube", "Poe o radio do carro na estacao VITube, sem usar a roda.", SINTONIZAR},
    {"Devolver radio do carro", "O carro volta a escolher a propria estacao.", DEVOLVER},
};

void pedirQr() { InterlockedExchange(&g_pedido, MOSTRAR_QR); }

static std::wstring pastaDoMod() {
    wchar_t caminho[MAX_PATH];
    const DWORD n = GetModuleFileNameW(g_modulo, caminho, MAX_PATH);
    if (!n || n == MAX_PATH) return {};
    std::wstring pasta(caminho, n);
    pasta.resize(pasta.find_last_of(L'\\') + 1);
    return pasta;
}

// ---- o tocador ----

static bool tocadorVivo() {
    const LONG64 b = g_ponte ? g_ponte->batidaTocador : 0;
    return b && static_cast<LONG64>(GetTickCount64()) - b < static_cast<LONG64>(TOCADOR_SUMIDO_MS);
}

// No Windows abre o VITube.exe; no Linux chama o tocador de la.
static void garantirTocador() {
    if (noLinux()) return quererTocadorLinux();
    static ULONGLONG ultima;
    static int aberturas;
    if (!g_ponte || tocadorVivo() || aberturas >= MAX_ABERTURAS) return;
    const ULONGLONG agora = GetTickCount64();
    if (ultima && agora - ultima < REABRIR_MS) return;
    ultima = agora;
    ++aberturas;

    const std::wstring pasta = pastaDoMod() + L"VITube";
    const std::wstring programa = pasta + L"\\VITube.exe";
    std::wstring linha = L"\"" + programa + L"\" --jogo " + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW inicio{sizeof inicio};
    PROCESS_INFORMATION p{};
    if (CreateProcessW(programa.c_str(), linha.data(), nullptr, nullptr, FALSE, 0, nullptr, pasta.c_str(), &inicio, &p)) {
        CloseHandle(p.hThread);
        CloseHandle(p.hProcess);
        logLine("[VITube] tocador aberto");
    } else {
        char erro[96];
        snprintf(erro, sizeof erro, "[VITube] o tocador nao abriu, erro %lu", GetLastError());
        logLine(erro);
    }
}

// ---- o radio esta ligado? ----
// radioStationNow da a estacao escolhida, mesmo com o radio desligado. Quem sabe se ela toca e o ViceHook, que anota
// no ViceHook.log quando comeca e quando para. A funcao do jogo e a reserva, para quando o registro nao abre.

class Registro {
public:
    void abrir(uint32_t estacao) {
        snprintf(toca_, sizeof toca_, "plays on 0x%08X", estacao);
        snprintf(para_, sizeof para_, "0x%08X stops (", estacao);
        arquivo_ = CreateFileW((pastaDoMod() + L"ViceHook.log").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        LARGE_INTEGER zero{};
        if (arquivo_ != INVALID_HANDLE_VALUE) SetFilePointerEx(arquivo_, zero, nullptr, FILE_END);
    }
    void fechar() {
        if (arquivo_ != INVALID_HANDLE_VALUE) CloseHandle(arquivo_);
        arquivo_ = INVALID_HANDLE_VALUE;
    }
    bool aberto() const { return arquivo_ != INVALID_HANDLE_VALUE; }

    bool tocando() {
        const ULONGLONG agora = GetTickCount64();
        if (agora - lido_ < 100) return tocando_;
        lido_ = agora;
        char bloco[8192];
        DWORD n = 0;
        for (int i = 0; i < 8 && ReadFile(arquivo_, bloco, sizeof bloco, &n, nullptr) && n; ++i) resto_.append(bloco, n);
        for (size_t fim; (fim = resto_.find('\n')) != std::string::npos; resto_.erase(0, fim + 1)) {
            const std::string linha = resto_.substr(0, fim);
            if (linha.find("radio: ") == std::string::npos) continue;
            if (linha.find(toca_) != std::string::npos) tocando_ = true;
            else if (linha.find(para_) != std::string::npos) tocando_ = false;
        }
        if (resto_.size() > 65536) resto_.clear();
        return tocando_;
    }

private:
    HANDLE arquivo_ = INVALID_HANDLE_VALUE;
    ULONGLONG lido_ = 0;
    bool tocando_ = false;
    std::string resto_;
    char toca_[32] = "", para_[32] = "";
};
static Registro g_registro;

// O que o proprio jogo responde. Nao verificada: so a reserva de quando o registro nao abre.
static bool jogoDizLigado() {
    const Entity carro = PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(), FALSE);
    return ENTITY::DOES_ENTITY_EXIST(carro) && _UNNAMED::_0x2D6C7D8A73506B74(carro, FALSE);
}

static constexpr uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) h += static_cast<uint8_t>(*s), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}

// O numero do carro, so para saber quando ele muda.
static unsigned long long idDe(const Entity& e) { return e.a ^ (e.b * 0x9E3779B97F4A7C15ull); }

// Se um dos botoes acabou de descer, no controle ou no teclado.
static bool desceu(bool& antes, WORD botao, int vk) {
    VhPad pad{};
    const bool agora = (getPadState(&pad) && (pad.buttons & botao)) || (GetAsyncKeyState(vk) & 0x8000);
    const bool novo = agora && !antes;
    antes = agora;
    return novo;
}

// As quatro funcoes do radio nao tem nome no SDK; os argumentos dele batem com os de um projeto publico que as usa.
static void religar(Passo passo, const Entity& carro) {
    static constexpr uint32_t SYMPHONY = joaat("radio_symphony_fm");
    BOOL estacao = -1, ligou = -1;
    const BOOL antes = _UNNAMED::_0x2D6C7D8A73506B74(carro, FALSE);
    if (passo == Passo::VOLTAR) {
        estacao = radioStationTune(g_estacao);
        if (estacao) g_sintonizada = true;
        else AUDIO::_0xBB4785FF35F169D8(carro, static_cast<int>(g_estacao), FALSE, FALSE);
    } else {
        if (passo != Passo::LIGAR) {
            estacao = AUDIO::_0xBB4785FF35F169D8(carro, static_cast<int>(passo == Passo::BASE ? SYMPHONY : g_estacao), FALSE, FALSE);
        }
        ligou = _UNNAMED::_0x31B01D2DA84EFE7B(carro, FALSE);
    }
    char linha[128];
    snprintf(linha, sizeof linha, "[VITube] religar passo %d: estacao %d, ligou %d, o jogo dizia %d e diz %d", static_cast<int>(passo), estacao, ligou, antes,
             _UNNAMED::_0x2D6C7D8A73506B74(carro, FALSE));
    logLine(linha);
}

static bool g_noCarro;  // a pe, a estacao toca no fone de ouvido

static bool estacaoLigada(bool escolhida) {
    static Motor motor;
    static bool xAntes, tocavaAntes, sentou;
    static ULONGLONG xEm;
    const Entity usado = PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(), FALSE);
    Quadro q;
    q.agora = GetTickCount64();
    q.carro = ENTITY::DOES_ENTITY_EXIST(usado) ? idDe(usado) : 0;
    g_noCarro = q.carro != 0;
    q.nossa = escolhida;
    q.toca = g_registro.aberto() ? g_registro.tocando() : (escolhida && jogoDizLigado());
    q.botao = desceu(xAntes, 0x1000, VK_RETURN) && !appAberto();
    // so o triangulo nao basta: ele tambem e apertado sem sair. Vale quem estava sentado e ja nao esta.
    const bool sentado = q.carro && PED::IS_PED_SITTING_IN_ANY_VEHICLE(PLAYER::PLAYER_PED_ID());
    sentou = q.carro && (sentou || sentado);
    q.saindo = sentou && !sentado;
    if (q.botao) xEm = q.agora;
    if (tocavaAntes && !q.toca && q.carro) {
        char linha[128];
        snprintf(linha, sizeof linha, "[VITube] o radio caiu: X ha %llu ms, saindo %d, o jogo diz %d", xEm ? q.agora - xEm : 0, q.saindo,
                 _UNNAMED::_0x2D6C7D8A73506B74(usado, FALSE));
        logLine(linha);
    }
    tocavaAntes = q.toca;
    const bool ligada = motor.quadro(q);
    if (motor.passo != Passo::NADA) religar(motor.passo, usado);
    return ligada;
}

// ---- os radios do cenario ----
// O ViceHook so acompanha o radio do jogador. Os scripts do jogo perguntam a estacao de cada radio que da para usar, e
// assim o mod fica sabendo quais existem; dai em diante ele mesmo pergunta, enquanto o jogador estiver perto.
// As tres funcoes nao tem nome no SDK. Vistas em jogo com o radio da casa: ligado ou nao, a estacao e o volume.

static constexpr uint64_t ESTACAO_DE = 0x383462BD52AD0E50ull, VOLUME_DE = 0x93D7D93C96518E53ull;
static std::mutex g_radiosTranca;
static Entity g_radios[8];
static int g_radiosProximo;

// Roda nas linhas de execucao do jogo: so guarda quem e.
static void aoPerguntarEstacao(uint64_t, const uint64_t* args, int argc, const uint64_t*) {
    if (argc < 2) return;
    Entity e;
    e.a = args[0], e.b = args[1];
    if (!e.valid()) return;
    std::lock_guard<std::mutex> t(g_radiosTranca);
    for (const Entity& r : g_radios)
        if (r == e) return;
    g_radios[g_radiosProximo++ % 8] = e;
}

// Ate o radio mais perto ligado na nossa estacao, em metros; negativa quando nao ha nenhum. SOM: como ele soa daqui.
static float distanciaDoRadio(Som& som) {
    Entity radios[8];
    {
        std::lock_guard<std::mutex> t(g_radiosTranca);
        std::copy(std::begin(g_radios), std::end(g_radios), radios);
    }
    float menor = -1.f;
    const Vector3 eu = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE);
    for (const Entity& r : radios) {
        // o fone e o carro tambem aparecem aqui, e ja sao do Motor
        if (!r.valid() || !ENTITY::DOES_ENTITY_EXIST(r) || ENTITY::IS_ENTITY_A_PED(r) || ENTITY::IS_ENTITY_A_VEHICLE(r)) continue;
        const Vector3 dele = ENTITY::GET_ENTITY_COORDS(r, TRUE);
        const float x = dele.x - eu.x, y = dele.y - eu.y, z = dele.z - eu.z, d = std::sqrt(x * x + y * y + z * z);
        if (d > Ambiente::SAI || (menor >= 0.f && d >= menor)) continue;
        if (!_UNNAMED::_0x2D6C7D8A73506B74(r, FALSE)) continue;
        if (vh::invoke<uint32_t>(ESTACAO_DE, r) != g_estacao) continue;
        menor = d;
        som = somDoRadio(x, y, z, CAM::GET_GAMEPLAY_CAM_ROT(2).z, vh::invoke<float>(VOLUME_DE, r));
    }
    return menor;
}

static bool ambienteLigado(Som& som) {
    static Ambiente ambiente;
    static ULONGLONG lido;
    static float distancia = -1.f;
    static Som ultimo;
    static bool antes;
    const ULONGLONG agora = GetTickCount64();
    if (agora - lido >= 100) lido = agora, distancia = g_noCarro ? -1.f : distanciaDoRadio(ultimo);
    som = ultimo;
    const bool ligado = ambiente.quadro(agora, distancia);
    if (ligado != antes) {
        char linha[96];
        snprintf(linha, sizeof linha, "[VITube] radio do cenario %s, a %.1f m", ligado ? "ligado" : "parou", distancia);
        logLine(linha);
        antes = ligado;
    }
    return ligado;
}

// ---- o cartao ----

struct Texto {
    char titulo[256];
    char artista[256];
};

// Copia inteira, ou nada se o tocador estiver escrevendo.
static bool lerTexto(Texto& t) {
    const LONG antes = InterlockedCompareExchange(&g_ponte->serie, 0, 0);
    if (antes & 1) return false;
    memcpy(t.titulo, g_ponte->titulo, sizeof t.titulo);
    memcpy(t.artista, g_ponte->artista, sizeof t.artista);
    t.titulo[sizeof t.titulo - 1] = t.artista[sizeof t.artista - 1] = '\0';
    return InterlockedCompareExchange(&g_ponte->serie, 0, 0) == antes;
}

// Ate MAX caracteres (nao bytes) de um texto UTF-8.
static std::string encurtar(const char* s, int max) {
    const char* p = s;
    int n = 0;
    while (*p) {
        if ((static_cast<unsigned char>(*p) & 0xC0) != 0x80 && n++ == max) return std::string(s, p) + "...";
        ++p;
    }
    return s;
}

// Abaixo da bussola e das estacoes da roda, para nao cobrir nenhuma das duas.
// Pequeno, no canto do minimapa: logo acima da linha em que o jogo mostra a direcao do GPS.
static constexpr float AVISO_X = 0.018f, AVISO_Y = 0.655f, AVISO_L = 0.165f, AVISO_A = 0.050f;

static void desenharCartao(const char* titulo, const char* artista) {
    const std::string t = encurtar(titulo, 30), a = encurtar(artista, 36);
    const float texto = std::max(getTextWidth(t.c_str(), 0.0185f), getTextWidth(a.c_str(), 0.0155f));
    drawRect(AVISO_X, AVISO_Y, std::clamp(texto + 0.017f, 0.06f, AVISO_L), AVISO_A, 0x101010B8);
    drawRect(AVISO_X, AVISO_Y, 0.0025f, AVISO_A, 0xFF0033FF);
    drawText(t.c_str(), AVISO_X + 0.009f, AVISO_Y + 0.005f, 0.0185f, 0xFFFFFFFF, 0);
    drawText(a.c_str(), AVISO_X + 0.009f, AVISO_Y + 0.027f, 0.0155f, 0xC8C8C8FF, 0);
}

// ---- volume no teclado ----
// Page Up e Page Down, livres no jogo e nos outros mods. So valem com a estacao tocando; fora disso o jogo recebe as duas.

static volatile LONG g_ligada;
static volatile LONG64 g_volumeAte;  // ate quando o volume fica na tela

static void aoTeclarVolume(DWORD vk, WORD, BYTE, BOOL, BOOL, BOOL, BOOL solta) {
    static ULONGLONG ultima;
    if (solta || !g_ligada || !g_ponte || (vk != VK_PRIOR && vk != VK_NEXT)) return;
    const ULONGLONG agora = GetTickCount64();
    if (agora - ultima < 120) return;  // tecla segurada: sem encher a fila do tocador
    ultima = agora;
    enviarPedido(g_ponte, vk == VK_PRIOR ? PEDIDO_MAIS : PEDIDO_MENOS);
    InterlockedExchange64(&g_volumeAte, static_cast<LONG64>(agora + 1500));
}

// O que o direcional faz no jogo. O ViceHook e o Kerosene so seguram as setas junto com o circulo, e segurar o circulo
// cedo demais viraria um toque no farol: ate la, cada acao e desligada pelo nome. Nome que o jogo nao tenha e ignorado.
static constexpr const char* ACOES_SETAS[] = {
    "INPUT_PHONE", "INPUT_CAMERA_SWITCH", "INPUT_PHOTO_MODE", "INPUT_CHARACTER_WHEEL", "INPUT_OPEN_WHEEL_MENU", "INPUT_SELECT_ITEM_WHEEL",
    "INPUT_INTERACTION_MENU", "INPUT_PLAYER_MENU", "INPUT_OPEN_SATCHEL_MENU", "INPUT_QUICK_USE_ITEM", "INPUT_QUICK_EQUIP_ITEM",
    "INPUT_HUD_SPECIAL", "INPUT_REVEAL_HUD", "INPUT_VEH_ROOF", "INPUT_VEH_RADIO_WHEEL", "INPUT_VEH_NEXT_RADIO", "INPUT_VEH_PREV_RADIO",
    "INPUT_VEH_SELECT_NEXT_WEAPON", "INPUT_VEH_SELECT_PREV_WEAPON", "INPUT_SCRIPT_PAD_UP", "INPUT_SCRIPT_PAD_DOWN",
    "INPUT_SCRIPT_PAD_LEFT", "INPUT_SCRIPT_PAD_RIGHT", "INPUT_FRONTEND_UP", "INPUT_FRONTEND_DOWN", "INPUT_FRONTEND_LEFT", "INPUT_FRONTEND_RIGHT"};
static constexpr const char* ACOES_FAROL[] = {"INPUT_VEH_HEADLIGHT", "INPUT_VEH_HEADLIGHT_NEXT"};

template <size_t N>
static void desligarAcoes(const char* const (&acoes)[N]) {
    for (const char* a : acoes)
        for (int controle = 0; controle < 3; ++controle) PAD::DISABLE_CONTROL_ACTION(controle, joaat(a), FALSE);
}

static constexpr const char* ACOES_OMBROS[] = {
    "INPUT_COVER", "INPUT_NEXT_WEAPON", "INPUT_PREV_WEAPON", "INPUT_SELECT_WEAPON", "INPUT_SELECT_NEXT_WEAPON", "INPUT_SELECT_PREV_WEAPON",
    "INPUT_OPEN_WHEEL_MENU", "INPUT_SELECT_NEXT_WHEEL", "INPUT_SELECT_ITEM_WHEEL", "INPUT_WEAPON_WHEEL_NEXT", "INPUT_WEAPON_WHEEL_PREV",
    "INPUT_WEAPON_SPECIAL", "INPUT_WEAPON_SPECIAL_TWO", "INPUT_VEH_SELECT_NEXT_WEAPON", "INPUT_VEH_SELECT_PREV_WEAPON", "INPUT_VEH_AIM",
    "INPUT_VEH_CAR_AIM", "INPUT_VEH_PASSENGER_AIM", "INPUT_VEH_ATTACK", "INPUT_VEH_PASSENGER_ATTACK", "INPUT_THROW", "INPUT_THROW_GRENADE",
    "INPUT_QUICK_THROW_AIM"};
static constexpr const char* ACOES_GATILHOS[] = {
    "INPUT_AIM", "INPUT_ACCURATE_AIM", "INPUT_ATTACK", "INPUT_ATTACK2", "INPUT_INTERACT_LOCKON", "INPUT_MELEE_ATTACK", "INPUT_MELEE_ATTACK_LIGHT",
    "INPUT_MELEE_ATTACK_HEAVY", "INPUT_MELEE_ATTACK_ALTERNATE", "INPUT_MELEE_BLOCK", "INPUT_MELEE_GRAPPLE", "INPUT_MELEE_GRAPPLE_ATTACK"};

bool segurarOmbros() {
    desligarAcoes(ACOES_OMBROS);
    if (!g_noCarro) desligarAcoes(ACOES_GATILHOS);
    return g_noCarro;
}

// Para saber pelo log se alguma seta do atalho ainda chegou ao jogo, e por qual acao.
static void anotarSeta(unsigned seta) {
    static int linhas;
    if (linhas >= 12) return;
    ++linhas;
    std::string l = "[VITube] atalho, seta " + std::to_string(seta) + ", Kerosene " + std::to_string(g_kerosenePegou) + ", o jogo viu:";
    for (const char* a : ACOES_SETAS)
        if (PAD::IS_CONTROL_PRESSED(0, joaat(a))) l += std::string(" ") + (a + 6);
    logLine(l.c_str());
}

// Devolve ao jogo o toque curto no circulo, que o atalho segurou para ver se vinha uma seta.
static void devolverToque(bool toque, ULONGLONG agora) {
    static constexpr const char* ACOES[] = {"INPUT_VEH_HEADLIGHT", "INPUT_FRONTEND_CANCEL"};
    static ULONGLONG desde;
    static int linhas;
    if (toque) desde = agora;
    if (!desde) return;
    if (agora - desde < 80) return desligarAcoes(ACOES_FAROL);  // o pedaco do toque real que ele ainda possa ter visto nao conta
    if (agora - desde < 160) {
        for (const char* a : ACOES) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat(a), 1.f);
        return;
    }
    if (linhas < 5) ++linhas, logLine(PAD::IS_CONTROL_PRESSED(0, joaat(ACOES[0])) ? "[VITube] toque no circulo devolvido, o jogo viu" : "[VITube] toque no circulo devolvido");
    desde = 0;
}

static void atalhoNoControle(bool ligada) {
    static Atalho atalho;
    VhPad p{};
    if (!ligada || appAberto() || phoneScreenOpen() || !getPadState(&p)) {
        atalho = Atalho{};
        g_atalhoAte = 0;
        return;
    }
    const ULONGLONG agora = GetTickCount64();
    const unsigned seta = atalho.quadro(p.buttons, agora);
    if (seta) anotarSeta(seta);
    devolverToque(atalho.toque, agora);
    if (atalho.setasNossas || atalho.segurar) {
        desligarAcoes(ACOES_SETAS);
        desligarAcoes(ACOES_FAROL);
        blockGameInput(VH_BLOCK_PAD_NAV);
        InterlockedExchange64(&g_atalhoAte, static_cast<LONG64>(agora + 100));
    }
    if (atalho.ativou || (seta && seta <= 2)) InterlockedExchange64(&g_volumeAte, static_cast<LONG64>(agora + 1500));
    if (!seta) return;
    enviarPedido(g_ponte, seta == 1 ? PEDIDO_MAIS : seta == 2 ? PEDIDO_MENOS : seta == 4 ? PEDIDO_ANTERIOR : PEDIDO_PROXIMA);
}

static void desenharVolume(LONG volume) {
    constexpr float L = 0.115f, barra = L - 0.018f;
    char texto[32];
    snprintf(texto, sizeof texto, "Volume %ld%%", volume);
    drawRect(AVISO_X, AVISO_Y, L, AVISO_A, 0x101010B8);
    drawText(texto, AVISO_X + 0.009f, AVISO_Y + 0.007f, 0.0185f, 0xFFFFFFFF, 0);
    drawRect(AVISO_X + 0.009f, AVISO_Y + 0.034f, barra, 0.005f, 0x606060FF);
    if (volume > 0) drawRect(AVISO_X + 0.009f, AVISO_Y + 0.034f, barra * static_cast<float>(volume) / 100.f, 0.005f, 0xFF0033FF);
}

// So com a estacao ligada: ao ligar, ao trocar de musica e enquanto houver um aviso.
static void cartao(bool ligada) {
    static Texto mostrado;
    static ULONGLONG ate;
    static bool antes;
    const ULONGLONG agora = GetTickCount64();
    if (ligada && !antes) ate = agora + CARTAO_MS;
    antes = ligada;
    if (!ligada) return;
    if (static_cast<LONG64>(agora) < g_volumeAte && g_ponte->volume > 0) return desenharVolume(g_ponte->volume - 1);

    const LONG estado = tocadorVivo() ? g_ponte->estado : static_cast<LONG>(ESTADO_ABRINDO);
    if (estado == ESTADO_TOCANDO || estado == ESTADO_PAUSADO) {
        Texto t{};
        if (lerTexto(t) && (strcmp(t.titulo, mostrado.titulo) || strcmp(t.artista, mostrado.artista))) {
            mostrado = t;
            ate = agora + CARTAO_MS;
        }
        if (agora < ate && mostrado.titulo[0]) desenharCartao(mostrado.titulo, mostrado.artista);
        return;
    }
    if (agora >= ate) return;
    if (faltaPrepararLinux() && !tocadorVivo()) desenharCartao("Falta preparar o VITube", "Rode o vitube.py uma vez no Linux");
    else if (estado == ESTADO_SEM_NAVEGADOR) desenharCartao("Falta um navegador", "Instale o Chrome ou o Chromium");
    else if (estado == ESTADO_SEM_MUSICA) desenharCartao("Nenhuma música escolhida", "Escolha no app VITube do celular");
    else if (estado == ESTADO_ERRO) desenharCartao("O YouTube Music não abriu", "Confira a internet e tente de novo");
    else desenharCartao("Abrindo o YouTube Music...", "A primeira vez demora alguns segundos");
}

// ---- o QR code do celular real ----

int qrNoCelular() {
    if (GetTickCount64() >= g_qrAte) return 0;
    if (tocadorVivo() && InterlockedCompareExchange(&g_ponte->temQr, 0, 0)) return 3;
    return g_qrAte - GetTickCount64() < 40000 ? 2 : 1;  // ja se passaram 20 segundos
}

void fecharQr() { g_qrAte = 0; }

// Com o app aberto o QR code fica dentro dele (celular.cpp). Aqui, so quando e pedido pelo menu.
static void desenharQr() {
    static int textura = -1;
    static std::string doEndereco;
    if (GetTickCount64() >= g_qrAte || appAberto()) return;
    drawRect(0.33f, 0.15f, 0.34f, 0.125f, 0x101010E8);
    drawText("Aponte a câmera do seu celular", 0.5f, 0.17f, 0.030f, 0xFFFFFFFF, 1);
    if (!tocadorVivo() || !InterlockedCompareExchange(&g_ponte->temQr, 0, 0)) {
        const bool demorou = g_qrAte - GetTickCount64() < 40000;  // ja se passaram 20 segundos
        drawText(demorou ? "Não abriu. Confira se o PC está na rede." : "Preparando...", 0.5f, 0.22f, 0.024f, 0xC8C8C8FF, 1);
        return;
    }
    drawText("Mesma rede Wi-Fi. Se o Windows perguntar, permita.", 0.5f, 0.22f, 0.024f, 0xC8C8C8FF, 1);
    if (doEndereco != g_ponte->endereco) {
        doEndereco = g_ponte->endereco;
        constexpr int PONTO = 8, BORDA = 4, LADO = (QR_LADO + 2 * BORDA) * PONTO;
        std::vector<uint32_t> px(LADO * LADO, 0xFFFFFFFF);
        for (int y = 0; y < QR_LADO * PONTO; ++y)
            for (int x = 0; x < QR_LADO * PONTO; ++x)
                if (g_ponte->qr[y / PONTO * QR_LADO + x / PONTO]) px[(y + BORDA * PONTO) * LADO + x + BORDA * PONTO] = 0xFF000000;
        if (textura < 0) textura = createTextureFromPixels(px.data(), LADO, LADO);
        else setTexturePixels(textura, px.data(), LADO, LADO);
    }
    if (textura >= 0) drawImage(textura, 0.4f, 0.3f, 0.2f, 0.f, 1.f);
}

// ---- o laco ----

static void atender(LONG pedido) {
    if (pedido < SINTONIZAR) {
        if (!g_ponte) return;
        if (pedido == PEDIDO_MOSTRAR) AllowSetForegroundWindow(ASFW_ANY);
        if (tocadorVivo()) return enviarPedido(g_ponte, pedido);
        g_adiado = pedido;  // o tocador ainda vai abrir e ignora o que veio antes dele
        g_adiadoAte = GetTickCount64() + 20000;
        return;
    }
    if (pedido == MOSTRAR_QR) {
        if (!g_ponte) return;
        garantirTocador();
        InterlockedExchange(&g_ponte->querQr, 1);
        g_qrAte = GetTickCount64() < g_qrAte ? 0 : GetTickCount64() + QR_MS;
        return;
    }
    if (!g_estacao) {
        showNotification("VITube: a estacao nao foi criada");
        return;
    }
    const bool sintonizar = pedido == SINTONIZAR;
    const BOOL ok = radioStationTune(sintonizar ? g_estacao : 0);
    if (ok) g_sintonizada = sintonizar;
    logLine(ok ? "[VITube] pedido de sintonia aceito" : "[VITube] pedido de sintonia recusado");
}

// Ao descarregar: para a musica, devolve o radio e tira a estacao. O tocador fecha sozinho com o jogo.
static void aoDescarregar() {
    keyboardHandlerUnregister(aoTeclarVolume);
    InterlockedExchange(&g_ligada, 0);
    encerrarCelular();
    encerrarLinux();
    if (g_ponte) InterlockedExchange(&g_ponte->tocar, 0);
    if (g_sintonizada) radioStationTune(0);
    if (g_estacao) radioStationRemove(g_estacao);
    g_sintonizada = false;
    g_estacao = 0;
    g_registro.fechar();
    fecharPonte(g_ponte);
    g_ponte = nullptr;
}

static bool quadro() {
    static bool antes, escolhidaAntes;
    const bool escolhida = radioStationNow() == g_estacao;
    Som som;
    const bool doJogador = estacaoLigada(escolhida), doCenario = ambienteLigado(som);
    const bool ligada = doJogador || doCenario;
    if (escolhida || doCenario) garantirTocador();
    if (ligada != antes || escolhida != escolhidaAntes) {
        char linha[128];
        snprintf(linha, sizeof linha, "[VITube] escolhida %d, ligada %d, %s", escolhida, ligada, g_noCarro ? "no carro" : "a pe");
        logLine(linha);
        antes = ligada;
        escolhidaAntes = escolhida;
    }
    if (!g_ponte) return false;
    // no fone ou no carro a musica e do jogador, e o efeito sai
    InterlockedExchange(&g_ponte->radioLado, std::lround(som.lado * 1000.f));
    InterlockedExchange(&g_ponte->radioLonge, std::lround(som.longe * 1000.f));
    InterlockedExchange(&g_ponte->radioGanho, doCenario && !doJogador ? std::lround(som.ganho * 1000.f) + 1 : 0);
    InterlockedExchange(&g_ponte->tocar, ligada);
    InterlockedExchange(&g_ligada, ligada);
    if (ligada) blockGameKey(VK_PRIOR), blockGameKey(VK_NEXT);
    atalhoNoControle(ligada && g_noCarro);  // a pe, o circulo e as setas continuam sendo do jogo
    cartao(ligada);
    return ligada;
}

static void scriptMain() {
    const int pagina = menuPageAdd(g_modulo, MOD_NAME);
    for (const Opcao& o : OPCOES) {
        VhMenuItem linha{sizeof(VhMenuItem)};
        linha.kind = VH_ITEM_ACTION;
        linha.label = o.nome;
        linha.callback = pedirNoViceHook;
        linha.ctx = reinterpret_cast<void*>(o.pedido);
        menuItemAdd(pagina, &linha);
    }

    g_ponte = abrirPonte();
    if (!g_ponte) logLine("[VITube] sem memoria compartilhada: a estacao fica muda");
    const std::wstring pasta = pastaDoMod();
    g_estacao = pasta.empty() ? 0 : radioStationAdd("radio_wamana_youtube", "VITube", (pasta + L"VITube\\silencio").c_str());
    logLine(g_estacao ? "[VITube] estacao criada" : "[VITube] estacao NAO criada");
    if (g_estacao) g_registro.abrir(g_estacao);
    if (g_estacao && !nativeWatch(ESTACAO_DE, aoPerguntarEstacao)) logLine("[VITube] sem os radios do cenario");
    iniciarCelular(g_modulo, g_ponte);
    if (noLinux()) {
        logLine("[VITube] sistema: Linux");
        iniciarLinux(g_ponte, pasta + L"VITube\\linux\\", [](const char* t) { logLine(t); });
    }
    keyboardHandlerRegister(aoTeclarVolume);
    for (const int vk : {VK_PRIOR, VK_NEXT}) inputClaim(g_modulo, MOD_NAME, &vk, 1, vk == VK_PRIOR ? "VITube: aumentar volume" : "VITube: diminuir volume");
    if (g_estacao) logLine(radioStationIcon(g_estacao, ICONE_NOME) ? "[VITube] icone posto na roda" : "[VITube] icone NAO posto na roda");

    for (;;) {
        if (g_ponte) {
            InterlockedExchange64(&g_ponte->batida, static_cast<LONG64>(GetTickCount64()));
            InterlockedExchange(&g_ponte->jogo, static_cast<LONG>(GetCurrentProcessId()));
        }
        if (const LONG pedido = InterlockedExchange(&g_pedido, 0)) atender(pedido);
        const bool ligada = g_estacao && quadro();
        if (g_ponte) {
            if (celular(ligada)) garantirTocador();
            if (g_adiado) {
                garantirTocador();
                if (tocadorVivo()) {
                    if (g_adiado == PEDIDO_MOSTRAR) AllowSetForegroundWindow(ASFW_ANY);
                    enviarPedido(g_ponte, g_adiado);
                    g_adiado = 0;
                } else if (GetTickCount64() > g_adiadoAte) {
                    g_adiado = 0;
                }
            }
            desenharQr();
        }
        WAIT(0);
    }
}

// Com o app do celular aberto ou no atalho do controle, as setas, A e B sao do mod. O ViceHook ja segura; o Kerosene cobre os controles que ele nao ve.
static void KEROSENE_CALL segurarControle(void*, double) {
    static uint32_t anotado = ~0u;
    const KeroseneApiV1* k = g_kerosene;
    if (!k) return;
    if (!appAberto()) {
        if (static_cast<LONG64>(GetTickCount64()) < g_atalhoAte)
            InterlockedExchange(&g_kerosenePegou, static_cast<LONG>(k->input_capture(k->context, KEROSENE_CAPTURE_PAD_NAV)));
        return;
    }
    const uint32_t deu = k->input_capture(k->context, KEROSENE_CAPTURE_PAD_NAV | (appEditando() ? KEROSENE_CAPTURE_KEYBOARD : 0));
    if (deu == anotado) return;
    anotado = deu;
    char l[80];
    snprintf(l, sizeof l, "[VITube] o Kerosene segurou %u", deu);
    logLine(l);
}

// "Turn Everything Off": o carro volta a escolher a propria estacao.
static void KEROSENE_CALL aoDesligarTudo(void*, const KeroEventV1*) { InterlockedExchange(&g_pedido, DEVOLVER); }

KEROSENE_ADDON_MANIFEST(MOD_ID, MOD_NAME, MOD_VERSION, 3);

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = 3;
    snprintf(out->id, sizeof out->id, "%s", MOD_ID);
    snprintf(out->name, sizeof out->name, "%s", MOD_NAME);
    snprintf(out->version, sizeof out->version, "%s", MOD_VERSION);
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* api) {
    if (api->abi_major != KEROSENE_ADDON_ABI_MAJOR) return KEROSENE_UNSUPPORTED_ABI;
    const KeroMenu pagina = api->menu_create(api->context, MOD_NAME);
    for (const Opcao& o : OPCOES)
        api->add_action(api->context, pagina, o.nome, o.ajuda, pedirNoKerosene, reinterpret_cast<void*>(o.pedido));
    api->subscribe(api->context, KEROSENE_EVENT_EFFECTS_OFF, aoDesligarTudo, nullptr);
    if (api->abi_minor >= 3) {
        g_kerosene = api;
        api->register_tick(api->context, segurarControle, nullptr);
    }
    return KEROSENE_OK;
}

KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown(void) { g_kerosene = nullptr; }
}

BOOL APIENTRY DllMain(HMODULE modulo, DWORD motivo, LPVOID) {
    if (motivo == DLL_PROCESS_ATTACH) {
        g_modulo = modulo;
        unloadHandlerRegister(modulo, aoDescarregar);
        scriptRegister(modulo, scriptMain);
    } else if (motivo == DLL_PROCESS_DETACH) {
        scriptUnregister(modulo);
    }
    return TRUE;
}
