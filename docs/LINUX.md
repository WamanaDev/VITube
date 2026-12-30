# VITube no Linux (em teste)

O mod percebe sozinho em que sistema está. No Windows ele abre o `VITube.exe`; no Linux, chama um tocador feito para o Linux, que usa o navegador que você já tem.

**Esta parte ainda não foi testada dentro do jogo.** O tocador passou nos testes fora dele, no Ubuntu e com o Chrome do Windows. Falta alguém confirmar no jogo, com Proton.

## O que você precisa

- O jogo já abrindo no Linux, com o [ViceHook](https://github.com/0x000NULL/vicehook/releases) 0.27.0 ou mais novo.
- Google Chrome, Chromium, Brave ou Microsoft Edge. Pode ser pacote da distribuição, Flatpak ou o Chromium em Snap do Ubuntu. O Firefox não serve.
- Python 3.8 ou mais novo, que já vem na maioria das distribuições.

Não precisa de `sudo`, de WebView2 nem de instalar pacotes do Python.

## Instalar

1. Feche o jogo.
2. Baixe o zip mais novo marcado como teste em [Releases](https://github.com/WamanaDev/VITube/releases) e extraia **tudo** na pasta `mods` do jogo, a mesma do `ViceHook.dll`.
3. Abra um terminal na pasta `mods/VITube/linux` e rode, sem `sudo`:

   ```sh
   python3 vitube.py
   ```

4. Uma janela do navegador abre no YouTube Music. Entre na sua conta e **feche a janela**. A conta é opcional, mas sem ela não há biblioteca.
5. Abra o jogo, entre em um carro e escolha **VITube** na roda de rádios.

O comando é uma vez só. Rode de novo se mudar a pasta do jogo de lugar.

### Se o seu sistema não usa systemd

O programa avisa e fica aberto no terminal. Nesse caso, rode `python3 vitube.py --manual` antes de cada partida e deixe o terminal aberto.

### Escolher outro navegador

```sh
python3 vitube.py --navegador brave
```

Vale o nome do programa ou o do Flatpak, como `com.google.Chrome`.

## Diferenças para o Windows

- Enquanto a música toca, há uma janela do navegador minimizada. Não feche essa janela: se fechar, a música para e ela abre outra vez.
- **Escolher musica**, no menu F4, abre a janela para entrar na conta. A música para enquanto ela estiver aberta. Para escolher músicas, use o app no celular do jogo.
- Para o controle pelo seu celular, libere as portas TCP 47810 a 47814 na rede local, se o seu sistema tiver firewall.

## O que testar

Marque o que funcionou. Se algo falhar, pare ali e conte o que apareceu na tela.

1. [ ] `python3 vitube.py` abriu a janela e o login foi aceito.
2. [ ] O VITube aparece na roda de rádios.
3. [ ] A música toca no carro. Na primeira vez pode levar uns 20 segundos.
4. [ ] O jogo não perde o foco nem minimiza quando a música começa.
5. [ ] Trocar de estação pausa; voltar para o VITube continua de onde parou.
6. [ ] Os atalhos de volume e de troca de música funcionam.
7. [ ] O app abre no celular do jogo, com imagem, busca e biblioteca.
8. [ ] A música toca no fone de ouvido, a pé.
9. [ ] Um rádio do cenário, como o da casa, toca com som ambiente.
10. [ ] O QR code abre o controle no seu celular.
11. [ ] Fechar o jogo fecha também o navegador da música, em até 20 segundos.

## Mandar o resultado

Abra uma [issue](https://github.com/WamanaDev/VITube/issues/new/choose) com a lista acima e:

- o que este comando mostra:

  ```sh
  python3 vitube.py --diagnostico
  ```

- as linhas com `[VITube]` do `mods/ViceHook.log`;
- a versão do Proton e do jogo.

Leia antes de colar. **Nunca envie** a pasta `navegador`, `vitube` ou `perfil`, que guardam o seu login, nem os arquivos `chave.txt` e `ajustes.json`.

## Problemas comuns

| O que aparece | O que fazer |
|---|---|
| "Falta preparar o VITube" no jogo | Rode `python3 vitube.py` na pasta `mods/VITube/linux` que o jogo está usando |
| "Falta um navegador" | Instale o Chrome ou o Chromium e rode `python3 vitube.py` de novo |
| O Google não aceita o login | Feche a janela e tente com outro navegador, usando `--navegador`. Conte na issue |
| "Abrindo" que não termina | Rode o diagnóstico e envie o resultado |

## Remover

```sh
python3 vitube.py --remover --apagar-login
```

Depois apague `VITube.asi` e a pasta `VITube` de `mods`.

## Como funciona

O `vitube.py` espera o jogo em uma porta que só existe dentro do computador (127.0.0.1:47820) e só atende quem tem a chave gravada ao lado do mod. O systemd abre o programa quando o jogo chama; ele fecha sozinho depois que o jogo fecha.

A janela do login é uma janela comum do navegador, sem nenhum controle do VITube. O perfil é separado do seu navegador do dia a dia.
