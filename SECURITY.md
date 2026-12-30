# Segurança

## Contar uma falha

Não abra issue nem pull request. Use **[Report a vulnerability](https://github.com/WamanaDev/VITube/security/advisories/new)**, na aba Security. Só quem mantém o projeto lê.

Conte a versão, como repetir a falha e o que alguém conseguiria fazer com ela. Não envie a sua pasta `perfil`, senhas, cookies ou o QR code. Por favor, espere a correção antes de divulgar.

Interessam principalmente falhas que permitam:

- acessar o login ou os dados de quem joga;
- usar o controle pelo celular sem a chave ou de fora da rede local;
- executar programas no PC.

Os limites já conhecidos, como a conexão sem criptografia na rede local, estão em [Privacidade e segurança](docs/PRIVACIDADE.md).

## Versões

Só a versão mais recente recebe correções.

## Baixar com segurança

O único download oficial é a página de [Releases](https://github.com/WamanaDev/VITube/releases) deste repositório. Cada versão traz um `SHA256SUMS.txt`. Para conferir, no PowerShell:

```powershell
Get-FileHash .\VITube-0.0.2.zip
```

O mod nunca pede a sua senha fora da página do Google.
