// Um QR code pequeno: versao 4, correcao L, ate 78 bytes. So o que o endereco do controle precisa.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>

inline bool gerarQr(const std::string& texto, uint8_t (&saida)[33 * 33]) {
    constexpr int N = 33, DADOS = 80, CORRECAO = 20;
    if (texto.size() > 78) return false;

    // os dados: modo byte, tamanho, texto, fim e enchimento
    uint8_t c[DADOS + CORRECAO] = {};
    int bits = 0;
    const auto por = [&](unsigned v, int n) {
        while (n--) {
            if (v >> n & 1) c[bits / 8] |= static_cast<uint8_t>(0x80 >> bits % 8);
            ++bits;
        }
    };
    por(4, 4);
    por(static_cast<unsigned>(texto.size()), 8);
    for (const char l : texto) por(static_cast<unsigned char>(l), 8);
    for (int i = static_cast<int>(texto.size()) + 2, k = 0; i < DADOS; ++i, ++k) c[i] = k % 2 ? 0x11 : 0xEC;

    // a correcao de erros (Reed-Solomon em GF(256))
    const auto vezes = [](uint8_t a, uint8_t b) {
        int r = 0;
        for (int i = 7; i >= 0; --i) r = (r << 1) ^ ((r >> 7) * 0x11D) ^ ((b >> i & 1) * a);
        return static_cast<uint8_t>(r);
    };
    uint8_t gerador[CORRECAO] = {};
    gerador[CORRECAO - 1] = 1;
    uint8_t raiz = 1;
    for (int i = 0; i < CORRECAO; ++i, raiz = vezes(raiz, 2))
        for (int j = 0; j < CORRECAO; ++j)
            gerador[j] = static_cast<uint8_t>(vezes(gerador[j], raiz) ^ (j + 1 < CORRECAO ? gerador[j + 1] : 0));
    uint8_t* resto = c + DADOS;
    for (int i = 0; i < DADOS; ++i) {
        const uint8_t f = static_cast<uint8_t>(c[i] ^ resto[0]);
        memmove(resto, resto + 1, CORRECAO - 1);
        resto[CORRECAO - 1] = 0;
        for (int j = 0; j < CORRECAO; ++j) resto[j] ^= vezes(gerador[j], f);
    }

    // os desenhos fixos
    bool fixo[N][N] = {}, preto[N][N] = {};
    const auto marcar = [&](int l, int k, bool p) {
        if (l >= 0 && l < N && k >= 0 && k < N) fixo[l][k] = true, preto[l][k] = p;
    };
    const auto anel = [](int a, int b) { a = a < 0 ? -a : a, b = b < 0 ? -b : b; return a > b ? a : b; };
    for (int i = 0; i < N; ++i) marcar(6, i, i % 2 == 0), marcar(i, 6, i % 2 == 0);
    const int cantos[3][2] = {{3, 3}, {3, N - 4}, {N - 4, 3}};
    for (const auto& q : cantos)
        for (int a = -4; a <= 4; ++a)
            for (int b = -4; b <= 4; ++b) marcar(q[0] + a, q[1] + b, anel(a, b) != 2 && anel(a, b) != 4);
    for (int a = -2; a <= 2; ++a)
        for (int b = -2; b <= 2; ++b) marcar(26 + a, 26 + b, anel(a, b) != 1);
    const unsigned FORMATO = 0x77C4;  // correcao L, mascara 0
    const auto bit = [=](int i) { return (FORMATO >> i & 1) != 0; };
    for (int i = 0; i <= 5; ++i) marcar(i, 8, bit(i));
    marcar(7, 8, bit(6)), marcar(8, 8, bit(7)), marcar(8, 7, bit(8));
    for (int i = 9; i < 15; ++i) marcar(8, 14 - i, bit(i));
    for (int i = 0; i < 8; ++i) marcar(8, N - 1 - i, bit(i));
    for (int i = 8; i < 15; ++i) marcar(N - 15 + i, 8, bit(i));
    marcar(N - 8, 8, true);

    // os dados em zigue-zague, com a mascara 0
    int k = 0;
    for (int direita = N - 1; direita >= 1; direita -= 2) {
        if (direita == 6) direita = 5;
        for (int v = 0; v < N; ++v)
            for (int j = 0; j < 2; ++j) {
                const int col = direita - j;
                const int lin = (direita + 1) & 2 ? v : N - 1 - v;
                if (fixo[lin][col]) continue;
                bool p = k < (DADOS + CORRECAO) * 8 && (c[k / 8] >> (7 - k % 8) & 1);
                ++k;
                preto[lin][col] = p != ((lin + col) % 2 == 0);
            }
    }
    for (int l = 0; l < N; ++l)
        for (int q = 0; q < N; ++q) saida[l * N + q] = preto[l][q];
    return true;
}
