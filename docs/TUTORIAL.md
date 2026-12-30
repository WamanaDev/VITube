# Tutorial

Os nomes dos botões são do controle de PlayStation, com o equivalente do Xbox entre parênteses.

## 1. Instalar

1. Confira os [requisitos](../README.md#requisitos). O jogo já precisa abrir com o ViceHook funcionando.
2. Feche o jogo.
3. Baixe o `VITube-x.y.zip` em [Releases](../../../releases/latest).
4. Extraia tudo na pasta `mods`, a que tem o `ViceHook.dll`. Deve ficar assim:

```text
mods\
  ViceHook.dll                 (já estava aí)
  vicerpf_mods.dll             (carrega o ícone)
  VITube.asi
  VITube\
    VITube.exe
    silencio\silencio.wav
  loose\VITube\stream\wamana_vitube.ztd
```

Se já houver um `vicerpf_mods.dll` na pasta, mantenha o mais novo dos dois.

O arquivo não tem assinatura digital, então o Windows pode avisar que o programa é desconhecido. Baixe só pela página de Releases deste repositório e, se quiser, confira o arquivo com o `SHA256SUMS.txt` publicado junto.

## 2. Entrar na conta

Isso só é preciso uma vez.

1. Com o jogo fechado, abra `mods\VITube\VITube.exe`.
2. Na janela do YouTube Music, clique em **Fazer login** e entre com a sua conta Google.
3. Feche a janela.

Também dá para fazer pelo jogo: **F4 > Addons > VITube > Escolher musica**.

Você digita a senha na página do próprio Google. O mod não lê nem envia a senha.

## 3. Ouvir no carro e no fone

1. Entre em um carro e abra a roda de rádios.
2. Escolha **VITube**. A última música continua de onde parou.
3. O nome da música e do artista aparece por alguns segundos acima do minimapa.

A pé, com o fone de ouvido do jogo, escolha a estação **VITube** do mesmo jeito. Sem o fone, a música fica pausada.

Nos rádios do cenário, como o da casa, ligue e escolha **VITube**. A música sai do rádio: fica mais baixa quando você se afasta e some a uns 20 metros.

Com o app aberto no celular do jogo, **L1 / R1** mudam o volume e, a pé, **L2 / R2** trocam de música.

Não é preciso deixar o `VITube.exe` aberto: o mod abre e fecha o programa junto com o jogo.

## 4. Usar os atalhos

Dirigindo, com a estação ligada, segure **círculo (B)** e use o direcional:

- **Cima ou baixo:** volume. Pode manter apertado.
- **Direita ou esquerda:** próxima música ou anterior.

Aperte primeiro o círculo e depois a seta. No teclado, Page Up e Page Down mudam o volume.

## 5. Usar o app no celular do jogo

1. Abra o celular do jogo e escolha **VITube**.
2. Ande com o direcional, escolha com **X (A)** e volte com **círculo (B)**.
3. **Segure X (A)** para abrir os controles: volume, pausar, buscar, QR code e outros.
4. Ao buscar, um teclado aparece na tela. No PC, você também pode digitar direto.

Dá para escolher a música a pé, mas ela só toca no carro, no fone ou num rádio do cenário, na estação VITube.

## 6. Controlar pelo seu celular

1. Conecte o celular à mesma rede do PC.
2. No app do jogo, segure **X (A)** e escolha **QR code**.
3. Se o Windows perguntar sobre o firewall, permita só em **redes privadas**.
4. Aponte a câmera do celular para o código e abra o endereço.

O código fica 1 minuto na tela, e a página aberta continua funcionando depois disso. Use apenas em uma rede de confiança: quem tiver o código controla a sua música. Veja [Privacidade](PRIVACIDADE.md).

## 7. Menu F4

Em **F4 > Addons > VITube**, com o Kerosene:

| Opção | O que faz |
|---|---|
| Escolher musica | Abre a janela do YouTube Music por cima do jogo |
| Proxima musica / Musica anterior | Troca de música |
| Controlar pelo meu celular | Mostra ou esconde o QR code |
| Aumentar volume / Diminuir volume | Muda só o volume do YouTube Music |
| Sintonizar VITube | Põe o rádio do carro na estação sem usar a roda |
| Devolver radio do carro | O carro volta a escolher a própria estação |

## 8. Atualizar

Feche o jogo, espere o `VITube.exe` fechar e extraia a versão nova por cima. O seu login continua valendo.

Se você usou uma versão chamada **Radio YouTube**, apague antes `RadioYouTube.asi`, a pasta `RadioYouTube` e `loose\RadioYouTube` da pasta `mods`.

## 9. Remover

Com o jogo fechado, apague da pasta `mods`: `VITube.asi`, a pasta `VITube` e `loose\VITube`. Apague o `vicerpf_mods.dll` só se nenhum outro mod usar.

Para apagar também o seu login deste PC, apague a pasta `%LOCALAPPDATA%\RadioYouTube`.
