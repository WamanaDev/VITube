// Volume e troca de musica com o app aberto (src/ombros.h), sem o jogo.
#include "ombros.h"
#include <cstdio>
#include <string>
int ruins = 0;
void ve(const char* n, bool ok) { printf("%s %s\n", ok ? "ok   " : "FALHOU", n); ruins += !ok; }
struct Sim {
    Ombros o;
    unsigned long long t = 1000;
    std::string p;
    void anda(int ms, unsigned b = 0, int lt = 0, int rt = 0, bool troca = true) {
        for (int i = 0; i < ms; i += 20) { t += 20; if (const int a = o.quadro(b, lt, rt, troca, t)) p += " -+<>"[a]; }
    }
};
int main() {
    { Sim s; s.anda(500); s.anda(60, Ombros::RB); s.anda(60); s.anda(60, Ombros::LB); ve("um toque em cada: sobe e desce uma vez", s.p == "+-"); }
    { Sim s; s.anda(20); s.anda(1000, Ombros::RB); ve("segurar repete o volume", s.p.size() >= 4 && s.p.find_first_not_of('+') == s.p.npos); }
    { Sim s; s.anda(20); s.anda(2000, 0, 0, 255); ve("segurar RT: uma musica so", s.p == ">"); s.anda(60); s.anda(60, 0, 255); ve("LT: a anterior", s.p == "><"); }
    { Sim s; s.anda(20); s.anda(20, 0, 0, 120); s.anda(20, 0, 0, 80); s.anda(20, 0, 0, 120); ve("gatilho tremendo conta uma vez", s.p == ">"); }
    { Sim s; s.anda(20); s.anda(500, 0, 0, 60); ve("encostar no gatilho nao troca", s.p.empty()); }
    { Sim s; s.anda(20); s.anda(500, 0, 255, 255, false); ve("dirigindo: gatilhos sao do carro", s.p.empty()); s.anda(20, Ombros::RB, 0, 255, false); ve("e o volume funciona acelerando", s.p == "+"); }
    { Sim s; s.anda(500, Ombros::RB, 0, 255); ve("ja apertado ao abrir: nada", s.p.empty()); s.anda(20); s.anda(20, Ombros::RB); ve("depois de soltar, vale", s.p == "+"); }
    { Sim s; s.anda(20); s.anda(500, Ombros::RB | Ombros::LB); ve("os dois juntos: nada", s.p.empty()); }
    return ruins;
}
