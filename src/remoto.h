// Controle pelo celular real: uma pagina na rede de casa, aberta pelo QR code.
//
// So responde a enderecos da rede local e a quem mostra a chave que esta no QR. A chave vai na parte do endereco que o
// navegador nao envia sozinho (depois do #). Nada aqui da acesso a arquivos, senhas ou cookies.
#pragma once
#include <windows.h>
#include <string>

struct EstadoRemoto {
    std::string titulo, artista;  // UTF-8
    LONG estado = 0;
    bool jogo = false;     // o jogo esta aberto
    bool estacao = false;  // e com a estacao ligada
    bool janela = false;   // a janela do PC esta aberta
    std::string agora = "null";  // JSON do leitor: a musica, o tempo e o volume
};

// Uma resposta do site. A rota e "GET /estado", por exemplo.
struct Resposta {
    int codigo = 200;
    const char* situacao = "OK";
    const char* tipo = "text/plain";
    std::string corpo, mais;  // mais: outros cabecalhos, cada um com \r\n
};
Resposta responderRota(const std::string& rota, const std::string& corpo);  // sem conferir a chave: isso e com quem chama

// AVISO recebe a mensagem MSG quando chega uma acao.
// LOCAL: so este computador (teste). PASTA guarda a chave.
void prepararRemoto(HWND aviso, UINT msg);  // antes de tudo; nao abre nada na rede
bool iniciarRemoto(const std::wstring& pasta, bool local);
void pararRemoto();
std::string enderecoRemoto();            // com a chave; vazio sem rede
void publicarEstado(const EstadoRemoto& e);
void publicarPagina(const std::string& json);  // o que a pagina mostra, ja em JSON
void publicarFila(const std::string& json);
bool remotoOlhando();                    // algum celular esta com o site aberto
bool tomarAcao(std::string& acao);
