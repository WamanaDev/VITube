# Como funciona

São dois programas:

- **`VITube.asi`** roda dentro do jogo. Cria a estação, desenha o app no celular e lê o controle.
- **`VITube.exe`**, o tocador, roda à parte. Abre o YouTube Music em um WebView2, o navegador do Edge. Se ele falhar, o jogo continua.

Os dois conversam por memória compartilhada (`src/ponte.h`). No Linux, o lugar do `VITube.exe` é do `linux/vitube.py`, que usa o navegador da pessoa e conversa por uma conexão local (`src/linux.cpp`); veja o [guia](LINUX.md). Nada do que o mod muda fica gravado nos arquivos do jogo.

## Música

A estação toca um arquivo de silêncio; o som vem do tocador. Quando o jogo liga ou desliga a estação, o tocador toca ou pausa.

## App

O app (`src/site.html`) é um só, no jogo e no celular real. Ele mostra os dados que a página do YouTube Music já tem abertos (`src/leitor.h`) e aciona a própria página para tocar, buscar e navegar.

- **No jogo**, roda em uma segunda página do tocador e chega ao celular como imagem (`src/espelho.cpp`).
- **No celular real**, é servido na rede local (`src/remoto.cpp`).

## Arquivos

| Arquivo | Papel |
|---|---|
| `src/plugin.cpp` | Estação, avisos, menu e atalhos no jogo |
| `src/celular.cpp`, `src/teclado.h` | App, teclado e QR code no celular do jogo |
| `src/atalho.h` | Círculo + direcional |
| `src/ambiente.h`, `src/efeito.h` | Rádios do cenário: quando tocam e como soam |
| `src/ombros.h` | L1, R1, L2 e R2 com o app aberto |
| `src/motor.h` | Decide quando a estação toca, no carro e no fone |
| `src/tocador.cpp` | Janela do YouTube Music e ordens de tocar |
| `src/espelho.cpp` | Imagem da página para o jogo |
| `src/leitor.h` | Leitura dos dados da página |
| `src/remoto.cpp`, `src/qr.h` | Controle pelo celular real |
| `src/ponte.h` | Memória compartilhada |
