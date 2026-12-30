// Quando a estacao toca, no carro e no fone (src/motor.h), sem o jogo.
#include "motor.h"
#include <cstdio>
#include <string>
int ruins=0; void ve(const char* n,bool ok){ printf("%s %s\n",ok?"ok   ":"FALHOU",n); ruins+=!ok; }
struct Sim{ Motor m; Quadro q; std::string p; bool r=false, sempre=true; Sim(){q.agora=1000;q.carro=7;q.nossa=true;}
 void anda(int ms){ for(int i=0;i<ms;i+=20){ q.agora+=20; r=m.quadro(q); q.botao=false; if(!r)sempre=false; if(m.passo!=Passo::NADA)p+=char('0'+(int)m.passo);} } };
int main(){
 {Sim s; s.anda(5000); ve("radio desligado: silencio e nenhum pedido",!s.r&&s.p.empty());}
 {Sim s; s.q.toca=true; s.anda(100); s.q.toca=false; s.anda(3000); ve("pisca ao passar na roda",!s.r&&s.p.empty());}
 {Sim s; s.q.toca=true; s.anda(4000); s.sempre=true; s.q.toca=false; s.anda(200); s.q.toca=true; s.anda(5000); ve("motor liga, 1o passo resolve, musica nao para",s.sempre&&s.p=="1");}
 {Sim s; s.q.toca=true; s.anda(4000); s.sempre=true; s.q.toca=false; s.anda(9000); ve("nada segura: 4 passos, uma vez, musica segue",s.sempre&&s.p=="1234");}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.toca=false; s.anda(1600); s.q.nossa=false; s.anda(200); ve("na base a estacao muda e a musica segue",s.r&&s.p=="123"); s.anda(200); s.q.nossa=true; s.q.toca=true; s.anda(5000); ve("volta da base, sem parar no caminho",s.r&&s.p=="1234");}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.botao=true; s.anda(100); s.q.toca=false; s.anda(3000); ve("desligou com X: respeita",!s.r&&s.p.empty());}
 {Sim s; s.anda(500); s.q.botao=true; s.anda(60); s.q.toca=true; s.anda(40); s.q.toca=false; s.anda(500); ve("ligou com X e caiu em 40 ms: religa",s.r&&s.p[0]=='1');}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.saindo=true; s.anda(500); s.q.toca=false; s.anda(1000); ve("saindo do carro: nao religa",!s.r&&s.p.empty());}
 {Sim s; s.q.toca=true; s.anda(4000); s.sempre=true; s.q.toca=false; s.anda(160); s.q.toca=true; s.anda(40); s.q.botao=true; s.anda(20); s.q.toca=false; s.anda(4000); ve("X no meio do religar: vai ate o fim, sem parar",s.sempre&&s.p=="1234");}
 {Sim s; s.q.toca=true; s.anda(4000); s.sempre=true; for(int i=0;i<3;i++){ s.q.toca=false; s.anda(i?640:160); s.q.toca=true; s.anda(40);} s.q.toca=false; s.anda(4000); ve("cada passo pisca 40 ms: vai ate o fim, sem parar",s.sempre&&s.p=="1234");}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.toca=false; s.anda(300); s.q.saindo=true; s.anda(40); ve("levantou no meio do religar: para",!s.r); auto n=s.p.size(); s.anda(3000); ve("e nao pede mais nada",s.p.size()==n);}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.toca=false; s.anda(200); s.q.toca=true; s.anda(4000); s.q.botao=true; s.anda(60); s.q.toca=false; s.anda(3000); ve("depois de firmar, o X volta a desligar",!s.r&&s.p=="1");}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.toca=false; s.anda(300); s.q.carro=0; s.anda(100); ve("a pe: para",!s.r);}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.toca=false; s.anda(300); s.q.nossa=false; s.anda(100); ve("trocou de estacao: para",!s.r);}
 {Sim s; for(int i=0;i<20;i++){s.q.toca=true;s.anda(4000);s.q.toca=false;s.anda(200);} ve("quedas sem fim: no maximo 6 pedidos",s.p.size()==6);}
 {Sim s; s.q.carro=0; s.q.toca=true; s.anda(280); ve("fone: pisca nao toca",!s.r); s.anda(5000); ve("fone: toca, sem mexer no radio",s.r&&s.p.empty());}
 {Sim s; s.q.carro=0; s.q.toca=true; s.anda(4000); s.q.toca=false; s.anda(20); ve("fone desligado: para na hora, sem religar",!s.r&&s.p.empty()); s.anda(3000); ve("e continua parado",!s.r&&s.p.empty()); s.q.toca=true; s.anda(400); ve("fone ligado de novo: volta",s.r);}
 {Sim s; s.q.carro=0; s.q.toca=true; s.anda(4000); s.q.nossa=false; s.anda(20); ve("fone em outra estacao: para",!s.r);}
 {Sim s; s.q.carro=0; s.anda(5000); ve("a pe sem fone: silencio",!s.r&&s.p.empty());}
 {Sim s; s.q.carro=0; s.q.toca=true; s.anda(4000); s.sempre=true; s.q.carro=7; s.anda(4000); ve("do fone para o carro sem parar",s.sempre&&s.p.empty()); s.q.carro=0; s.anda(4000); ve("do carro para o fone sem parar",s.sempre&&s.p.empty());}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.carro=0; s.q.toca=false; s.anda(20); ve("saiu do carro sem fone: para",!s.r&&s.p.empty());}
 {Sim s; s.q.toca=true; s.anda(4000); s.q.toca=false; s.anda(900); s.q.carro=0; s.anda(400); ve("caiu ao sair: a pe nao insiste",!s.r&&s.p.size()<3); s.q.toca=true; s.anda(400); ve("e o fone assume",s.r);}
 return ruins; }
