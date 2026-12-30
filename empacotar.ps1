# Monta o zip da release: extrair na pasta mods do jogo e pronto. So entram os arquivos desta lista.
param(
    [Parameter(Mandatory)][string]$Versao,
    [Parameter(Mandatory)][string]$Vicerpf,  # pasta do vicerpf, com o vicerpf_mods.dll
    [string]$Programas = (Join-Path $PSScriptRoot 'build\Release')
)
$ErrorActionPreference = 'Stop'
$saida = Join-Path $PSScriptRoot 'pacote'
$raiz = Join-Path $saida "VITube-$Versao"
if (Test-Path $raiz) { throw "$raiz ja existe. Apague antes de montar de novo." }
$lista = [ordered]@{
    'VITube.asi'                              = Join-Path $Programas 'VITube.asi'
    'vicerpf_mods.dll'                        = Join-Path $Vicerpf 'vicerpf_mods.dll'
    'VITube\VITube.exe'                       = Join-Path $Programas 'VITube.exe'
    'VITube\silencio\silencio.wav'            = Join-Path $PSScriptRoot 'silencio\silencio.wav'
    'VITube\TUTORIAL.md'                      = Join-Path $PSScriptRoot 'docs\TUTORIAL.md'
    'VITube\LICENSE'                          = Join-Path $PSScriptRoot 'LICENSE'
    'VITube\AVISOS-DE-TERCEIROS.md'           = Join-Path $PSScriptRoot 'AVISOS-DE-TERCEIROS.md'
    'loose\VITube\stream\wamana_vitube.ztd'  = Join-Path $PSScriptRoot 'icone\stream\wamana_vitube.ztd'
}
foreach ($destino in $lista.Keys) {
    $para = Join-Path $raiz $destino
    New-Item -ItemType Directory -Force (Split-Path $para) | Out-Null
    Copy-Item $lista[$destino] $para
}
$zip = Join-Path $saida "VITube-$Versao.zip"
Compress-Archive -Path (Join-Path $raiz '*') -DestinationPath $zip -Force
"$((Get-FileHash $zip).Hash.ToLower())  VITube-$Versao.zip" | Set-Content (Join-Path $saida 'SHA256SUMS.txt') -Encoding ascii
Write-Host "Pronto: $zip"
