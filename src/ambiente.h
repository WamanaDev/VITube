// Quando a musica toca num radio do cenario, como o da casa: ele esta ligado na nossa estacao e o jogador esta perto.
// Sem nada do jogo, para o teste rodar fora dele.
#pragma once
#include <algorithm>
#include <cmath>

class Ambiente {
public:
    static constexpr float ENTRA = 20.f, SAI = 24.f;  // metros; a partir de ENTRA ja nao se ouve, e a folga evita ligar e desligar
    static constexpr unsigned long long FIRME = 300;  // ms: passar pela estacao na lista nao conta

    // DISTANCIA: ate o radio mais perto que toca a nossa estacao; negativa quando nao ha nenhum.
    bool quadro(unsigned long long agora, float distancia) {
        const bool perto = distancia >= 0.f && distancia <= (tocando_ ? SAI : ENTRA);
        if (perto && !perto_) desde_ = agora;
        perto_ = perto;
        return tocando_ = perto && (tocando_ || agora - desde_ >= FIRME);
    }

private:
    unsigned long long desde_ = 0;
    bool perto_ = false, tocando_ = false;
};

// Como o radio soa de onde o jogador esta. Tudo de 0 a 1, menos LADO, de -1 (esquerda) a 1 (direita).
struct Som {
    float ganho = 0.f, lado = 0.f, longe = 0.f;
};

// X, Y, Z: do jogador ate o radio, em metros. CAMERA: para onde ela olha, em graus. VOLUME: o do proprio radio no jogo.
inline Som somDoRadio(float x, float y, float z, float camera, float volume) {
    constexpr float PERTO = 1.5f, CHEIO = 0.75f, SOME = 8.f;  // ate PERTO, volume inteiro; nos ultimos SOME metros vai a zero
    const float d = std::sqrt(x * x + y * y + z * z), plano = std::sqrt(x * x + y * y), r = camera * 0.01745329f;
    if (!(volume > 0.01f && volume <= 2.f)) volume = CHEIO;  // resposta que nao se entende: o normal
    Som s;
    s.ganho = std::clamp(volume / CHEIO, 0.f, 1.f) * (d <= PERTO ? 1.f : PERTO / (PERTO + 0.45f * (d - PERTO))) *
              std::clamp((Ambiente::ENTRA - d) / SOME, 0.f, 1.f);
    if (plano > 0.05f) s.lado = (x * std::cos(r) + y * std::sin(r)) / plano * 0.8f * std::min(1.f, d / 2.f);
    s.longe = std::clamp(d / Ambiente::ENTRA, 0.f, 1.f);
    return s;
}
