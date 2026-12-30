// O jogo desliga o radio na nossa estacao quando o motor liga; nas dele, nao. Aqui se decide quando religar.
// A pe, a estacao toca no fone de ouvido: ali o jogo manda, e o mod so acompanha.
// Sem nada do jogo, para o teste rodar fora dele.
#pragma once

enum class Passo { NADA, LIGAR, REPOR, BASE, VOLTAR };

struct Quadro {
    unsigned long long agora = 0;  // ms
    unsigned long long carro = 0;  // 0 a pe
    bool nossa = false;            // a estacao escolhida e a nossa
    bool toca = false;             // o radio do jogo toca a nossa estacao
    bool botao = false;            // X ou Enter acabou de descer: liga e desliga o radio na roda
    bool saindo = false;           // ja levantou do banco para sair do carro
};

class Motor {
public:
    static constexpr unsigned long long FIRME = 300, ESPERA = 700, TROCA = 400, ESTAVEL = 3000, BOTAO = 700;
    static constexpr int MAX_QUEDAS = 6;  // por carro: se o jogo insiste, o mod para de insistir

    Passo passo = Passo::NADA;  // o que fazer neste quadro

    // Verdadeiro: a musica toca.
    bool quadro(const Quadro& q) {
        passo = Passo::NADA;
        if (q.carro != carro_ || (!q.nossa && !naBase_)) {
            const unsigned long long carro = q.carro;
            const int quedas = carro == carro_ ? quedas_ : 0;
            const bool segue = firme_ && q.nossa && q.toca;  // do fone para o carro, ou o contrario, sem parar no caminho
            *this = Motor{};
            carro_ = carro;
            quedas_ = quedas;
            if (!q.nossa) return false;
            if (segue) tocava_ = firme_ = true, desde_ = q.agora;
        }
        if (!q.carro) {
            if (q.toca && !tocava_) desde_ = q.agora;
            tocava_ = q.toca;
            return firme_ = q.toca && (firme_ || q.agora - desde_ >= FIRME);
        }
        // religando, o radio pisca sozinho e o X tambem e o freio de mao: ali ele nao quer dizer "desligar"
        if (q.botao && !religando_) (tocava_ ? desligou_ : ligou_) = q.agora;

        if (q.toca) {
            if (!tocava_) desde_ = q.agora;
            tocava_ = true;
            if (q.agora - desde_ >= FIRME) firme_ = true;
            if (q.agora - desde_ >= ESTAVEL) religando_ = false, tentativa_ = 0;
            return firme_ || religando_;
        }
        if (tocava_) {  // caiu agora
            tocava_ = false;
            // sem isso, foi so o pisca de passar pela estacao. Religando, cada passo tambem pisca, e nao e para desistir
            const bool queria = firme_ || religando_ || recente(ligou_, q.agora, 1500);
            const bool deProposito = recente(desligou_, q.agora, BOTAO) || q.saindo;
            firme_ = false;
            if (deProposito || !queria) {
                religando_ = false;
            } else if (!religando_) {
                if (++quedas_ > MAX_QUEDAS) return false;
                religando_ = true;
                tentativa_ = 0;
                proxima_ = q.agora + 100;
            }
        }
        if (!religando_) return false;
        if (q.saindo) return religando_ = naBase_ = false;
        if (q.agora >= proxima_) {
            naBase_ = false;
            proxima_ = q.agora + ESPERA;
            switch (tentativa_++) {
                case 0: passo = Passo::LIGAR; break;
                case 1: passo = Passo::REPOR; break;
                case 2: passo = Passo::BASE, naBase_ = true, proxima_ = q.agora + TROCA; break;
                case 3: passo = Passo::VOLTAR, naBase_ = true; break;
                default: tentativa_ = 5; break;  // nada segurou: a musica segue ate sair do carro ou trocar de estacao
            }
        }
        return true;
    }

private:
    static bool recente(unsigned long long quando, unsigned long long agora, unsigned long long prazo) { return quando && agora - quando < prazo; }

    unsigned long long carro_ = 0, desde_ = 0, proxima_ = 0, ligou_ = 0, desligou_ = 0;
    bool tocava_ = false, firme_ = false, religando_ = false, naBase_ = false;
    int tentativa_ = 0, quedas_ = 0;
};
