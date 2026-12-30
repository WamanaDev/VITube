// A logica do atalho do controle (src/atalho.h), sem o jogo.
#include "atalho.h"
#include <cstdio>
int ruins=0; void ve(const char* n,bool ok){ printf("%s %s\n",ok?"ok   ":"FALHOU",n); ruins+=!ok; }
constexpr unsigned C=0x2000; unsigned long long g=1000;
unsigned anda(Atalho& a,unsigned b,int ms,int* quantas=nullptr){ unsigned u=0; for(int i=0;i<ms;i+=20){ g+=20; if(unsigned s=a.quadro(b,g)){u=s; if(quantas)++*quantas;} } return u; }
int main(){
 {Atalho a; ve("toque curto no circulo e do jogo",!anda(a,C,300)&&!a.segurar); anda(a,0,40); ve("e nada fica preso",!a.segurar);}
 {Atalho a; ve("direcional sozinho e do jogo",!anda(a,1,1000)&&!a.segurar);}
 {Atalho a; anda(a,C,600); ve("segurado ativa",a.segurar); ve("cima: volume",anda(a,C|1,20)==1); int n=0; anda(a,C|1,1000,&n); ve("segurar cima repete",n>=3&&n<=6); anda(a,C,40); ve("baixo",anda(a,C|2,20)==2);
  ve("solta o circulo antes da seta: jogo nao ve",!anda(a,2,200)&&a.segurar); anda(a,0,20); ve("solta tudo: livre",!a.segurar);}
 {Atalho a; anda(a,C,600); int n=0; ve("direita: proxima",anda(a,C|8,1000,&n)==8); ve("so uma vez",n==1);}
 {Atalho a; anda(a,4,100); anda(a,C|4,900); ve("seta que ja era do jogo continua dele",!a.segurar); anda(a,C,20); ve("solta a seta: ativa",a.segurar);}
 {Atalho a; int v=0; for(int i=0;i<50;i++){g+=20;a.quadro(C,g);v+=a.ativou;} ve("avisa uma vez ao ativar",v==1);}
 {Atalho a; anda(a,C,20); ve("circulo apertado: o jogo ja nao ve nada",a.setasNossas&&!a.segurar); ve("seta cedo vale na hora",anda(a,C|1,20)==1&&a.segurar); anda(a,C,20); ve("e continua",anda(a,C|8,20)==8);}
 {Atalho a; ve("circulo e seta juntos: volume",anda(a,C|1,20)==1&&a.segurar);}
 {Atalho a; anda(a,C,100); anda(a,0,20); ve("toque curto solta as setas",!a.setasNossas); ve("seta depois do toque e do jogo",!anda(a,1,300)&&!a.setasNossas);}
 {Atalho a; int n=0; auto t=[&](unsigned b,int ms){ for(int i=0;i<ms;i+=20){ g+=20; a.quadro(b,g); n+=a.toque; } };
  t(C,200); t(0,200); ve("toque curto: devolvido uma vez",n==1); t(C,40); ve("bloqueia antes da seta",a.setasNossas); t(C|1,100); t(1,60); t(0,200); ve("depois do atalho: nada a devolver",n==1);
  t(C,900); t(0,200); ve("segurou sem seta: nada a devolver",n==1); t(1,100); t(C|1,100); t(1,60); t(0,100); ve("circulo com a seta do jogo: ele ja viu, nada a devolver",n==1);}
 return ruins; }
