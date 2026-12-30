@echo off
rem Compila o mod e testa sem abrir o jogo. Nao copia nada para o jogo. Veja docs\COMPILAR.md.
setlocal
cd /d "%~dp0"
cmake -S . -B build -A x64 || exit /b 1
cmake --build build --config Release || exit /b 1
ctest --test-dir build -C Release --output-on-failure || exit /b 1
build\vhsim\vhsim.exe build\Release\VITube.asi --select "VITube/Sintonizar VITube" --expect "log: [VITube] estacao NAO criada" --expect "toast: VITube: a estacao nao foi criada" || exit /b 1
echo Pronto: build\Release\VITube.asi e build\Release\VITube.exe
