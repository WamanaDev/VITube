# Privacidade e segurança

O VITube não tem servidor, não coleta dados e não envia nada ao autor. Ele conversa apenas com o YouTube e o Google, como um navegador, e com o seu celular na rede de casa, se você pedir.

## O que fica no seu PC

Tudo fica em `%LOCALAPPDATA%\RadioYouTube`, fora da pasta do jogo:

| Item | O que guarda | Compartilhar? |
|---|---|---|
| `perfil` | O navegador do mod, **com o seu login** | Nunca |
| `controle.ini` | A chave do controle pelo celular | Nunca |
| `ultima.ini` | A última música, a lista e a posição | Só se quiser |
| `tocador.log` | O que o programa fez, sem senha nem nome de música | Pode |

O arquivo de download não contém nenhum desses itens. Eles são criados no seu PC quando você usa o mod.

## Login

A senha é digitada na página do Google. O mod não lê senhas nem cookies. Para sair, use a opção da própria página do YouTube Music ou apague a pasta `perfil` com o jogo fechado.

## Controle pelo celular

- A rede fica desligada até você pedir o QR code pela primeira vez. Depois disso, ela liga junto com o mod.
- O programa atende em uma porta de 47810 a 47814, só para endereços de rede local e só com a chave que está no QR code.
- A chave é sorteada no seu PC e continua a mesma. Quem fotografar o código pode controlar a sua música enquanto estiver na mesma rede. A página não dá acesso à sua senha, mas mostra o conteúdo do seu YouTube Music, como a biblioteca.
- A conexão não é criptografada. Não use em Wi-Fi público.

Para trocar a chave e desligar a rede, feche o jogo e apague o `controle.ini`. Uma chave nova é criada no próximo pedido de QR code.

Encontrou uma falha de segurança? Não publique os detalhes em uma issue. Use **Security > Report a vulnerability** neste repositório, se a opção estiver disponível, ou abra uma issue só pedindo contato.
