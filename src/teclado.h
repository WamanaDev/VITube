// O teclado na tela do celular, para quem joga no controle. Sem nada do jogo, para o teste rodar fora dele.
#pragma once

struct Tecla {
    const char* nome;  // UTF-8
    long letra;        // UTF-16; 8 apaga, 13 busca, 27 fecha
    float x, largura;  // de 0 a 1, na tela
};

class Teclado {
public:
    static constexpr int LINHAS = 5, MAX = 10;

    static int quantas(int l) {
        static constexpr int N[LINHAS] = {10, 10, 10, 8, 3};
        return N[l];
    }
    static Tecla tecla(int l, int c) {
        static constexpr const char* NOMES[LINHAS][MAX] = {
            {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
            {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
            {"a", "s", "d", "f", "g", "h", "j", "k", "l", "\xC3\xA7"},
            {"z", "x", "c", "v", "b", "n", "m", "Apagar"},
            {"Fechar", "Espa\xC3\xA7o", "Buscar"},
        };
        constexpr float M = 0.02f, U = 0.096f;
        const char* nome = NOMES[l][c];
        if (l == 4) {
            static constexpr long LETRAS[3] = {27, 32, 13};
            static constexpr float X[3] = {0.f, 2.5f, 7.5f}, L[3] = {2.5f, 5.f, 2.5f};
            return {nome, LETRAS[c], M + U * X[c], U * L[c]};
        }
        if (l == 3 && c == 7) return {nome, 8, M + U * 7, U * 3};
        return {nome, l == 2 && c == 9 ? 0xE7L : static_cast<long>(nome[0]), M + U * c, U};
    }

    int linha = 1, coluna = 0;

    void inicio() { linha = 1, coluna = 0; }

    // Falso: subiu alem da primeira linha, para a lista de sugestoes.
    bool mover(int dx, int dy) {
        if (dx) {
            const int n = quantas(linha);
            coluna = (coluna + dx + n) % n;
            return true;
        }
        if (linha + dy < 0) return false;
        const Tecla de = tecla(linha, coluna);
        const float meio = de.x + de.largura / 2;
        linha = (linha + dy) % LINHAS;
        coluna = quantas(linha) - 1;
        for (int c = 0; c < quantas(linha); ++c) {
            const Tecla t = tecla(linha, c);
            if (meio < t.x + t.largura - 0.001f) {
                coluna = c;
                break;
            }
        }
        return true;
    }
    long letra() const { return tecla(linha, coluna).letra; }
};
