# Problemas comuns

No Linux, veja o [guia do Linux](LINUX.md#problemas-comuns).

| O que acontece | O que fazer |
|---|---|
| A estação não aparece na roda | Confira se `VITube.asi` está na mesma pasta do `ViceHook.dll` e se o ViceHook é 0.27.0 ou mais novo |
| A estação aparece, mas não há som | Abra `mods\VITube\VITube.exe` com o jogo fechado e veja se a música toca. Confira também o volume do VITube no misturador do Windows |
| O rádio da casa fica mudo no VITube | Atualize para a 0.0.2. A música some a partir de 20 metros do rádio |
| O app fica em "Abrindo" | Veja se a pasta `VITube` foi extraída junto e se o [WebView2 Runtime](https://developer.microsoft.com/microsoft-edge/webview2/) está instalado |
| A biblioteca está vazia ou pede para entrar | Entre na conta pela janela do PC: **F4 > Addons > VITube > Escolher musica** |
| O rádio desliga sozinho ao entrar no carro | Confira se o rádio dos carros está ligado nas configurações de áudio do jogo |
| O ícone do app está cinza | Falta o `vicerpf_mods.dll` ou a pasta `loose\VITube` em `mods` |
| Uma seta do atalho chega ao jogo | Aperte primeiro o círculo. Com controle de PlayStation por Bluetooth, instale o Kerosene |
| O QR code não abre no celular | Os dois aparelhos precisam estar na mesma rede, sem ser rede de convidados. No Firewall do Windows, o VITube precisa estar permitido em redes privadas |
| Não dá para substituir os arquivos | O `VITube.exe` ainda está aberto. Feche o jogo e a janela do YouTube Music |
| Uma tela do app parou de funcionar de repente | O YouTube pode ter mudado o site. Veja se há uma versão nova do mod |

## Pedir ajuda

Abra uma issue contando a versão do VITube, do ViceHook e do jogo, o tipo de controle e o que você fez antes do problema.

Podem ajudar as linhas com `[VITube]` do `mods\ViceHook.log` e o arquivo `%LOCALAPPDATA%\RadioYouTube\tocador.log`. Leia antes de colar.

**Nunca envie** a pasta `perfil`, que guarda o seu login, nem o `controle.ini` ou uma foto do QR code, que têm a chave do controle.
