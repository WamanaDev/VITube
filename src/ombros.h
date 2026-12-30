// Com o app do celular aberto: LB e RB (L1 e R1) mudam o volume, LT e RT (L2 e R2) trocam de musica.
// Sem nada do jogo, para o teste rodar fora dele.
#pragma once

class Ombros {
public:
    enum Acao { NADA, MENOS, MAIS, ANTERIOR, PROXIMA };
    static constexpr unsigned LB = 0x100, RB = 0x200;   // como no XInput
    static constexpr int APERTA = 100, SOLTA = 50;      // gatilho, de 0 a 255; a folga evita contar duas vezes
    static constexpr unsigned long long PRIMEIRA = 400, REPETE = 180;  // segurar repete so o volume

    // TROCA: os gatilhos valem. Dirigindo nao: ali eles sao o acelerador e o freio.
    Acao quadro(unsigned botoes, int lt, int rt, bool troca, unsigned long long agora) {
        const bool l = troca && lt >= (lt_ ? SOLTA : APERTA), r = troca && rt >= (rt_ ? SOLTA : APERTA);
        const unsigned ombros = botoes & (LB | RB);
        const bool novoL = l && !lt_, novoR = r && !rt_, novo = ombros != antes_;
        lt_ = l, rt_ = r, antes_ = ombros;
        if (preso_) {  // o que ja estava apertado quando o app abriu precisa ser solto antes
            preso_ = ombros || lt >= SOLTA || rt >= SOLTA;
            return NADA;
        }
        if (novoL != novoR) return novoL ? ANTERIOR : PROXIMA;
        if (ombros != LB && ombros != RB) return NADA;  // nenhum, ou os dois juntos
        if (novo) repete_ = agora + PRIMEIRA;
        else if (agora < repete_) return NADA;
        else repete_ = agora + REPETE;
        return ombros == LB ? MENOS : MAIS;
    }

private:
    bool preso_ = true, lt_ = false, rt_ = false;
    unsigned antes_ = 0;
    unsigned long long repete_ = 0;
};
