# Como participar

Ideias, relatos de problemas e código são bem-vindos. Só @WamanaDev aprova mudanças e publica versões.

## Antes de começar

- **Problema ou ideia:** procure nas issues se alguém já contou. Se não, abra uma.
- **Falha de segurança:** não abra issue. Siga o [SECURITY.md](SECURITY.md).
- **Mudança grande:** abra uma issue e combine antes de escrever o código. Correções pequenas podem ir direto.

## Enviar código

1. Faça um fork e crie um ramo a partir da `main`.
2. Mude uma coisa por vez. Pull request com assuntos misturados volta para ser dividido.
3. Rode o `build.cmd`, como explica o [COMPILAR.md](docs/COMPILAR.md).
4. Abra o pull request e preencha o modelo, dizendo o que testou e o que não testou no jogo.

Prefira código simples, no estilo dos arquivos vizinhos, com comentários em português. Pode usar IA, desde que você diga no pull request, entenda o que está enviando e tenha testado.

## O que não é aceito

- Arquivos do jogo, material vazado, endereços de memória ou chaves do jogo.
- Programas prontos, como `.exe`, `.dll`, `.asi` e `.zip`. Os downloads saem só da página de Releases.
- Baixar músicas, bloquear anúncios ou contornar as regras do YouTube.
- Ler, guardar ou enviar senhas, cookies ou dados de quem joga.
- Código escondido, ofuscado ou que baixe e execute outros programas.
- Trapaça ou vantagem no modo online.
- Dados pessoais, seus ou de outras pessoas, em código, imagens ou registros.

## Como é a análise

Todo pull request é lido por inteiro antes de ser compilado. Mudanças em rede, login, `build.cmd`, `CMakeLists.txt`, `empacotar.ps1` ou dependências passam por uma análise mais rigorosa e precisam de uma issue antes.

A análise pode demorar, e um pull request pode ser recusado mesmo funcionando, se não combinar com o projeto. Pull request malicioso é fechado, e a conta é bloqueada e denunciada ao GitHub.

## Forks

A [licença MIT](LICENSE) permite copiar, modificar e distribuir, mantendo o aviso de direitos autorais. Se publicar a sua versão, pedimos que:

- use outro nome e outro ícone, para ninguém confundir com o VITube oficial;
- diga que é uma versão modificada e aponte para este repositório;
- troque o `MOD_ID` em `src/plugin.cpp`, para os dois mods não se misturarem.

Não damos suporte a versões modificadas.

## Licença das contribuições

Ao enviar código, você confirma que pode compartilhá-lo e aceita que ele seja publicado sob a licença MIT deste projeto.

A convivência segue o [código de conduta](CODE_OF_CONDUCT.md).
