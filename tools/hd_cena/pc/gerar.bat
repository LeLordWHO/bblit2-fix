@echo off
rem B4: gera as candidatas (Fiel e klein). Sem argumentos: todas as que faltam. Com "--so h1,h2": só essas.
rem Precisa do jogo e do Steam fechados (o Steam toma memória da placa e cada textura passa de 14 s para minutos).
setlocal
call "%~dp0comum.bat"
for /f %%t in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd_HHmm"') do set QUANDO=%%t
set LOG=%CENA%\logs\gerar_%QUANDO%.txt
if exist "%CENA%\logs\pronto.txt" del "%CENA%\logs\pronto.txt"
tasklist /fi "imagename eq bblit2.exe" | find /i "bblit2.exe" >nul && (echo o jogo esta aberto: feche e rode de novo >> "%LOG%" & exit /b 1)
tasklist /fi "imagename eq steam.exe" | find /i "steam.exe" >nul && (echo fechando o Steam >> "%LOG%" & taskkill /im steam.exe >> "%LOG%" 2>&1 & timeout /t 15 /nobreak >nul)
start "" /min powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0acordado.ps1"
echo ==== inicio %date% %time% >> "%LOG%"
nvidia-smi --query-gpu=name,memory.used,memory.total --format=csv >> "%LOG%" 2>&1
"%PY%" -u "%CENA%\cena.py" gerar %* >> "%LOG%" 2>&1
"%PY%" -u "%CENA%\cena.py" aplicar >> "%LOG%" 2>&1
echo ==== fim %date% %time% >> "%LOG%"
echo pronto > "%CENA%\logs\pronto.txt"
