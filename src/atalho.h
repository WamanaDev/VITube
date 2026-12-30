// Dirigindo: segurar o circulo e usar o direcional. Cima e baixo mudam o volume; os lados trocam de musica. Um toque
// curto no circulo, sem seta, continua sendo do jogo (farol). Sem nada do jogo, para o teste rodar fora dele.
#pragma once

class Atalho {
public:
    static constexpr unsigned CIRCULO = 0x2000, SETAS = 15;  // como no XInput: cima 1, baixo 2, esquerda 4, direita 8
    static constexpr unsigned long long SEGURAR = 500;       // sem seta, menos que isso ainda pode ser um toque do farol

    bool setasNossas = false;  // circulo apertado: as setas ja nao sao do jogo, mas o circulo ainda e
    bool segurar = false;  // o jogo nao pode ver o direcional nem o circulo neste quadro
    bool ativou = false;   // acabou de ativar: hora de mostrar o volume

    // A seta que vale agora, ou 0.
    unsigned quadro(unsigned botoes, unsigned long long agora) {
        const unsigned setas = botoes & SETAS, novas = setas & ~antes_;
        const bool circulo = (botoes & CIRCULO) != 0;
        antes_ = setas;
        ativou = false;
        if (!circulo) desde_ = 0;
        else if (!desde_) desde_ = agora + 1;
        if (!segurar) {
            // com uma seta ja apertada antes do circulo, ela e do jogo ate ser solta
            const bool doJogo = setas && !(novas && (setasNossas || desde_ == agora + 1));  // seta nova, com o circulo antes ou junto
            setasNossas = circulo && !doJogo;
            if (!setasNossas || (!setas && agora + 1 - desde_ < SEGURAR)) return 0;
            segurar = ativou = true;
        }
        if (!circulo) {
            if (!setas) segurar = setasNossas = false;  // a seta ainda apertada nao abre o celular
            return 0;
        }
        if (!setas) return 0;
        if (novas) {
            repetir_ = agora + 400;
            return novas & (0u - novas);
        }
        const unsigned uma = setas & (0u - setas);
        if (uma <= 2 && agora >= repetir_) {  // so o volume repete
            repetir_ = agora + 150;
            return uma;
        }
        return 0;
    }

private:
    unsigned antes_ = 0;
    unsigned long long desde_ = 0, repetir_ = 0;
};
