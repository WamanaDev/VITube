// Quando a estacao toca num radio do cenario (src/ambiente.h), sem o jogo.
#include "ambiente.h"
#include <cstdio>
int ruins = 0;
void ve(const char* n, bool ok) { printf("%s %s\n", ok ? "ok   " : "FALHOU", n); ruins += !ok; }
struct Sim {
    Ambiente a;
    unsigned long long t = 1000;
    bool r = false, sempre = true;
    void anda(int ms, float d) { for (int i = 0; i < ms; i += 20) t += 20, r = a.quadro(t, d), sempre = sempre && r; }
};
int main() {
    { Sim s; s.anda(5000, -1.f); ve("nenhum radio na estacao: silencio", !s.r); }
    { Sim s; s.anda(240, 2.f); ve("passou pela estacao na lista: silencio", !s.r); s.anda(20, -1.f); s.anda(240, 2.f); ve("e o tempo recomeca", !s.r); }
    { Sim s; s.anda(400, 2.f); ve("escolheu o VITube: toca", s.r); s.anda(20, -1.f); ve("desligou ou trocou: para na hora", !s.r); }
    { Sim s; s.anda(5000, 22.f); ve("chegando, a 22 m: ainda nao", !s.r); s.anda(400, 19.f); ve("a 19 m: toca", s.r); }
    { Sim s; s.anda(400, 3.f); s.sempre = true; for (int i = 0; i < 20; ++i) s.anda(100, i % 2 ? 19.f : 23.f); ve("andando na beirada: nao pisca", s.sempre); s.anda(20, 25.f); ve("a 25 m: para", !s.r); s.anda(400, 5.f); ve("voltou: toca de novo", s.r); }
    {
        const auto g = [](float d, float v = 0.75f) { return somDoRadio(0, d, 0, 0, v).ganho; };
        ve("colado: volume inteiro", g(0.5f) > 0.99f);
        bool cai = true;
        for (float d = 1.6f; d < 20.f; d += 0.2f) cai = cai && g(d) < g(d - 0.2f) + 1e-4f;
        ve("andando para longe so diminui, ate zero", cai && g(20.f) == 0.f && g(30.f) == 0.f);
        ve("volume do radio conta, e resposta estranha nao cala", g(1, 0.35f) < 0.5f && g(1, 0.35f) > 0.4f && g(1, -1.f) > 0.99f && g(1, NAN) > 0.99f);
        const auto l = [](float x, float y, float c) { return somDoRadio(x, y, 0, c, 0.75f).lado; };
        ve("olhando para o norte, radio a leste: direita", l(5, 0, 0) > 0.7f);
        ve("virou para o sul: esquerda", l(5, 0, 180) < -0.7f);
        ve("de frente e de costas: centro", std::fabs(l(0, 5, 0)) < 0.01f && std::fabs(l(0, 5, 180)) < 0.01f);
        ve("olhando para o oeste (90), radio ao norte: direita", l(0, 5, 90) > 0.7f);
        ve("em cima do radio: centro", l(0, 0, 0) == 0.f);
    }
    return ruins;
}
