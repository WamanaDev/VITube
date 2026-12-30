// O app do YouTube Music no celular do jogo: o icone na tela inicial e a tela com a pagina que o tocador desenha.
#pragma once
#include <windows.h>
#include "ponte.h"

// Chamar no comeco do scriptMain. MODULO e o deste .asi.
void iniciarCelular(HMODULE modulo, Ponte* ponte);
// Uma vez por quadro. LIGADA: a estacao esta tocando. True enquanto o app esta aberto.
bool celular(bool ligada);
void encerrarCelular();
void pedirQr();       // do plugin.cpp: mostra ou esconde o QR code do controle pelo celular real
int qrNoCelular();    // idem: 0 nao pedido, 1 preparando, 2 demorando, 3 pronto
void fecharQr();

// O jogo nao pode usar LB, RB, LT e RT neste quadro. Dirigindo, os gatilhos continuam dele. Verdadeiro: no carro.
bool segurarOmbros();      // idem
bool appAberto();     // qualquer thread
bool appEditando();   // ha um campo de texto esperando letras
