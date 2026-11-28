@echo off
rem Monta C:\IA, a pasta permanente das IAs locais. Rodar uma vez, com a pagina e a rodada do B4 fechadas.
rem Move os modelos de C:\BBLIT2\b2b (mesmo disco: instantaneo), recria o Python com as mesmas bibliotecas e copia
rem as ferramentas e o LEIA-ME. O Python antigo (b2b\venv) fica onde esta ate o Night mandar apagar.
rem Pode rodar de novo: o que ja foi feito e pulado.
setlocal
set "ORIGEM=%~dp0"
set "DESTINO=C:\IA"
set "ANTIGO=C:\BBLIT2\b2b"
set "LOG=%ORIGEM%montar_ia.txt"
if exist "%ORIGEM%montar_ia_pronto.txt" del "%ORIGEM%montar_ia_pronto.txt"
echo ==== inicio %date% %time% >> "%LOG%"
powershell -NoProfile -Command "if (Get-Process python -ErrorAction SilentlyContinue | Where-Object { $_.Path -like 'C:\BBLIT2\b2b\*' }) { exit 1 }"
if errorlevel 1 (
  echo PARADO: um Python da pasta b2b esta aberto ^(pagina ou rodada do B4^) >> "%LOG%"
  echo PARADO: feche a pagina do B4 e espere a rodada terminar; depois rode de novo.
  pause
  exit /b 1
)
for %%d in ("" "\uv" "\logs" "\modelos" "\modelos\ampliadores" "\ferramentas") do if not exist "%DESTINO%%%~d" mkdir "%DESTINO%%%~d"
rem 1. modelos do Hugging Face (FLUX.2 klein): move, no mesmo disco
if not exist "%DESTINO%\modelos\huggingface" if exist "%ANTIGO%\hf" move "%ANTIGO%\hf" "%DESTINO%\modelos\huggingface" >> "%LOG%" 2>&1
rem 2. uv e o cache de pacotes
copy /y "%ANTIGO%\uv\*.exe" "%DESTINO%\uv\" >> "%LOG%" 2>&1
if not exist "%DESTINO%\uv\cache" if exist "%ANTIGO%\uvcache" move "%ANTIGO%\uvcache" "%DESTINO%\uv\cache" >> "%LOG%" 2>&1
rem 3. ampliador: anime6b.onnx (processador) e o .pth do Real-ESRGAN (placa de video, pelo PyTorch), baixado uma vez
copy /y "%ORIGEM%..\hd_cena\modelos\anime6b.onnx" "%DESTINO%\modelos\ampliadores\" >> "%LOG%" 2>&1
set "PTH=%DESTINO%\modelos\ampliadores\RealESRGAN_x4plus_anime_6B.pth"
if not exist "%PTH%" if exist "%ORIGEM%..\hd_cena\modelos\RealESRGAN_x4plus_anime_6B.pth" copy /y "%ORIGEM%..\hd_cena\modelos\RealESRGAN_x4plus_anime_6B.pth" "%PTH%" >> "%LOG%" 2>&1
if not exist "%PTH%" powershell -NoProfile -Command "$ProgressPreference='SilentlyContinue'; $ErrorActionPreference='Stop'; $t='%PTH%.parcial'; try { Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.2.4/RealESRGAN_x4plus_anime_6B.pth' -OutFile $t; Move-Item -Force $t '%PTH%' } catch { Remove-Item -Force $t -ErrorAction SilentlyContinue; Write-Output ('FALHOU o download do .pth: ' + $_); exit 1 }" >> "%LOG%" 2>&1
copy /y "%ORIGEM%..\hd_menu\esrgan_torch.py" "%DESTINO%\ferramentas\" >> "%LOG%" 2>&1
rem 4. caminhos, LEIA-ME e ferramentas
copy /y "%ORIGEM%caminhos.bat" "%DESTINO%\" >> "%LOG%" 2>&1
copy /y "%ORIGEM%LEIA-ME.txt" "%DESTINO%\" >> "%LOG%" 2>&1
copy /y "%ORIGEM%ferramentas\*.*" "%DESTINO%\ferramentas\" >> "%LOG%" 2>&1
call "%DESTINO%\caminhos.bat"
rem 5. Python novo com as mesmas bibliotecas do antigo: o que tem "+cu" (PyTorch para CUDA 12.8) vem do indice da
rem NVIDIA, o resto do PyPI. O B4 so passa a usar C:\IA depois do python\instalado.txt (comum.bat)
if exist "%DESTINO%\python\instalado.txt" goto conferir
if not exist "%DESTINO%\requisitos.txt" "%UV%" pip freeze --python "%ANTIGO%\venv\Scripts\python.exe" > "%DESTINO%\logs\requisitos_novo.txt" 2>> "%LOG%"
if not exist "%DESTINO%\requisitos.txt" findstr /c:"torch==" "%DESTINO%\logs\requisitos_novo.txt" >nul && copy /y "%DESTINO%\logs\requisitos_novo.txt" "%DESTINO%\requisitos.txt" >nul
if not exist "%DESTINO%\requisitos.txt" (
  echo FALHOU: nao consegui listar as bibliotecas do Python antigo ^(b2b\venv^) >> "%LOG%"
  goto conferir
)
findstr /i /c:"+cu" "%DESTINO%\requisitos.txt" > "%DESTINO%\logs\req_cuda.txt"
findstr /i /v /c:"+cu" "%DESTINO%\requisitos.txt" > "%DESTINO%\logs\req_resto.txt"
"%UV%" venv --python 3.12 "%DESTINO%\python" >> "%LOG%" 2>&1
"%UV%" pip install --python "%PY%" -r "%DESTINO%\logs\req_cuda.txt" --index-url https://download.pytorch.org/whl/cu128 >> "%LOG%" 2>&1
"%UV%" pip install --python "%PY%" -r "%DESTINO%\logs\req_resto.txt" >> "%LOG%" 2>&1
"%PY%" -c "import torch, diffusers, onnxruntime; assert torch.cuda.is_available()" >> "%LOG%" 2>&1 && echo ok > "%DESTINO%\python\instalado.txt"
:conferir
rem 6. conferencia: o resultado vai para o log, para a tela e para montar_ia_pronto.txt (pronto ou FALHOU)
set "RESULTADO=FALHOU"
if exist "%PY%" "%PY%" "%DESTINO%\ferramentas\testar.py" >> "%LOG%" 2>&1 && set "RESULTADO=pronto"
echo ==== fim (%RESULTADO%) %date% %time% >> "%LOG%"
copy /y "%LOG%" "%DESTINO%\logs\montar_ia.txt" >nul
echo %RESULTADO% > "%ORIGEM%montar_ia_pronto.txt"
echo.
if "%RESULTADO%"=="pronto" (echo C:\IA montada e conferida: TUDO CERTO.) else (echo ALGO DEU ERRADO: veja %LOG%)
pause
