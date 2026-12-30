# Compilar

Você não precisa do jogo para compilar nem para rodar os testes.

## O que instalar

- Visual Studio ou Build Tools com **Desenvolvimento para desktop com C++** e CMake 3.21 ou mais novo. Testado com a versão 2026.
- **SDK do ViceHook 0.27.0:** baixe `ViceHook-0.27.0-windows-x64.zip` nas [releases do ViceHook](https://github.com/0x000NULL/vicehook/releases/tag/v0.27.0) e extraia em `deps\vicehook`.
- **SDK do WebView2 1.0.4443.33:** baixe o [pacote do NuGet](https://www.nuget.org/packages/Microsoft.Web.WebView2/1.0.4443.33), troque a extensão `.nupkg` por `.zip` e extraia em `deps\webview2`.

Devem existir `deps\vicehook\SDK\inc\main.h` e `deps\webview2\build\native\include\WebView2.h`. A interface do Kerosene já vem em `terceiros`.

Para usar outras pastas, passe `-DVICEHOOK_SDK=...` e `-DWEBVIEW2=...` ao CMake. Não use um SDK mais novo que o ViceHook instalado no jogo.

## Compilar e testar

No **Developer Command Prompt** do Visual Studio:

```bat
build.cmd
```

O script compila tudo, testa a lógica do atalho e do rádio e carrega o mod no simulador do ViceHook. O simulador não tem rádio nem celular, por isso ele espera a mensagem "estacao NAO criada".

O resultado fica em `build\Release`: `VITube.asi` e `VITube.exe`. Para testar no jogo, troque os dois arquivos juntos.

## Montar o download

Baixe o [vicerpf](https://github.com/0x000NULL/vicerpf/releases) e, no PowerShell:

```powershell
.\empacotar.ps1 -Versao 0.0.2 -Vicerpf C:\caminho\do\vicerpf
```

O zip e o `SHA256SUMS.txt` saem em `pacote`.

## Testar sem o jogo

`VITube.exe` aceita `--perfil PASTA` (usa outro perfil, sem mexer no seu login), `--mudo` (nunca faz som) e `--local` (o controle atende só este PC).

## Ícone

`icone\stream\wamana_vitube.ztd` é feito a partir de `icone\icone.png` com o [vicerpf](https://github.com/0x000NULL/vicerpf), pelo comando `vicerpf mod pack --loose`.
