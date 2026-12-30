// O espelho: a pagina do app (site.html) desenhada no tamanho de uma tela de celular, em imagens, para o celular do jogo.
// So existe enquanto o app esta aberto. E as teclas, no caminho de volta.
#pragma once
#include <windows.h>
#include <string>
#include "WebView2.h"
#include "ponte.h"

static constexpr int CSS_L = 360, CSS_A = 675;  // o tamanho que a pagina acha que tem (TELA_L x TELA_A na mesma proporcao)

void prepararEspelho(ICoreWebView2* pagina, Ponte* ponte);
void espelhar(bool sim);
bool espelhando();
void tiqueEspelho();  // entrega a imagem mais nova; chamar com frequencia
void digitar(wchar_t letra);                                   // 8 apaga, 13 confirma, 27 sai
void tecla(const char* nome, int codigo);
