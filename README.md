<p align="center"><img src="icone/icone.png" width="96" alt="Ícone do VITube"></p>

# VITube

Uma estação de rádio para GTA VI no PC que toca o seu YouTube Music no carro, no fone de ouvido e nos rádios do cenário. Você escolhe a música pelo celular do jogo, pelo controle ou pelo seu celular de verdade.

**[Baixar a versão mais recente](../../releases/latest)** · [Tutorial](docs/TUTORIAL.md) · [Problemas comuns](docs/PROBLEMAS.md) · [Privacidade](docs/PRIVACIDADE.md)

<p align="center"><img src="docs/imagens/capa-app.jpg" width="720" alt="VITube no celular do jogo, dentro do carro"></p>

## O que faz

- **Estação VITube na roda de rádios.** Funciona no carro, no fone de ouvido e nos rádios do cenário, como o da casa. Ao sintonizar, a música volta de onde parou. Ao trocar de estação ou desligar o rádio, ela pausa.
- **App no celular do jogo.** Início, busca, biblioteca, fila e player, com teclado na tela para quem joga no controle.
- **Controle pelo seu celular.** Leia o QR code e abra a mesma tela no navegador, sem instalar nada.
- **Atalhos dirigindo.** Volume e troca de música sem tirar os olhos da rua.
- **Som ambiente.** Num rádio do cenário, a música soa como se saísse dele: muda com a distância, com o lado e com o volume do rádio.
- **Aviso discreto.** O nome da música aparece pequeno, acima do minimapa.

O som sai do site oficial do YouTube Music, aberto em segundo plano no seu PC. O mod não baixa músicas e não mexe em anúncios. Funciona com ou sem Premium; sem Premium, os anúncios tocam normalmente.

## Requisitos

| O quê | Detalhe |
|---|---|
| Windows 10 ou 11, 64 bits | Testado no Windows 11 |
| Ou Linux, com Proton | **Em teste.** Usa o Chrome ou o Chromium no lugar do WebView2. Siga o [guia do Linux](docs/LINUX.md) |
| GTA VI no PC com mods | Testado no VODKA-Continued. O mod não inclui nem fornece o jogo |
| [ViceHook](https://github.com/0x000NULL/vicehook/releases) | 0.27.0 ou mais novo. Testado na 0.38.0 |
| [Kerosene](https://github.com/ACDevkit/Kerosene/releases) | Recomendado. Dá o menu F4 e é o que segura os botões do controle de PlayStation por Bluetooth. Testado na 0.15.5-alpha |
| [Microsoft Edge WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/) | Já vem no Windows 11 e na maioria dos Windows 10 |
| Internet e conta Google | A conta é opcional, mas sem ela não há biblioteca |
| Para usar o seu celular | PC e celular na mesma rede |

Consumo medido fora do jogo: cerca de 600 MB de memória, 7,5% de um núcleo do processador só com música e 22% com a tela do app aberta.

## Instalação rápida

1. Feche o jogo.
2. Baixe o `VITube-x.y.zip` em [Releases](../../releases/latest).
3. Extraia **tudo** dentro da pasta `mods` do jogo, a mesma onde está o `ViceHook.dll`.
4. Abra `mods\VITube\VITube.exe`, entre na sua conta e feche a janela.
5. Abra o jogo, entre em um carro e escolha **VITube** na roda de rádios.

O passo a passo completo está no [tutorial](docs/TUTORIAL.md). No Linux, a instalação é [esta](docs/LINUX.md).

## Controles

| Ação | Controle | Teclado |
|---|---|---|
| Aumentar ou diminuir o volume, dirigindo | Segurar círculo (B) + cima ou baixo | Page Up / Page Down |
| Próxima música ou anterior, dirigindo | Segurar círculo (B) + direita ou esquerda | Menu F4 |
| Navegar no app do celular | Direcional | Setas |
| Escolher | X (A) | Enter |
| Voltar | Círculo (B) | Backspace |
| Volume, com o app aberto | L1 / R1 (LB / RB) | Page Up / Page Down |
| Música anterior ou próxima, com o app aberto e a pé | L2 / R2 (LT / RT) | Menu F4 |
| Volume, pausar, buscar, QR code e mais, no app | Segurar X (A) | Menu F4 |

Os atalhos só valem com a estação VITube ligada. A pé, com o fone, use o app do celular do jogo ou Page Up e Page Down. Um toque curto no círculo continua sendo do jogo.

## Limites desta versão

- Nos rádios do cenário, as paredes ainda não abafam o som.
- No Linux, ainda não foi testado dentro do jogo.
- Foi testado em um único PC e com controle de PlayStation 4. Outros controles compatíveis com o ViceHook devem funcionar, mas não foram testados.
- O YouTube pode mudar o site e quebrar alguma parte do app até o mod ser atualizado.

## Para quem programa

[Como compilar](docs/COMPILAR.md) · [Como funciona](docs/COMO-FUNCIONA.md) · [Mudanças de cada versão](CHANGELOG.md)

## Participar

Leia [como participar](CONTRIBUTING.md) antes de abrir uma issue ou um pull request. Falhas de segurança vão pelo [canal privado](SECURITY.md). Forks são permitidos; as regras estão no mesmo guia.

## Licença e avisos

Código sob a [licença MIT](LICENSE). Os componentes de outros autores estão em [AVISOS-DE-TERCEIROS.md](AVISOS-DE-TERCEIROS.md).

Projeto de fã, sem ligação com Rockstar Games, Take-Two, Google ou YouTube. As marcas são dos seus donos. Nenhum arquivo do jogo faz parte deste repositório.
