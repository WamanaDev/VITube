// Quando o jogo roda no Linux (Proton ou Wine), o tocador e o linux/vitube.py, um programa do proprio Linux.
// A memoria compartilhada do Windows nao chega ate ele: aqui a mesma ponte e levada por uma conexao local.
#pragma once
#include <windows.h>
#include <string>
#include "ponte.h"

// O sistema de verdade por baixo do jogo. No Windows e sempre falso.
bool noLinux();

// Prepara a conversa; nada abre ainda. PASTA: a do vitube.py, com barra no fim.
void iniciarLinux(Ponte* ponte, const std::wstring& pasta, void (*anotar)(const char*));
// O jogo precisa do tocador: conecta e, se cair, tenta de novo. Barato: pode chamar a cada quadro.
void quererTocadorLinux();
// Verdadeiro: a preparacao (vitube.py) ainda nao foi feita, ou o tocador nao atende.
bool faltaPrepararLinux();
void encerrarLinux();
