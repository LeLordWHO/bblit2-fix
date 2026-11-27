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
rem 3. ampliador
copy /y "C:\BBLIT2\remaster\hd_cena\modelos\anime6b.onnx" "%DESTINO%\modelos\ampliadores\" >> "%LOG%" 2>&1
rem 4. caminhos, LEIA-ME e ferramentas
copy /y "%ORIGEM%caminhos.bat" "%DESTINO%\" >> "%LOG%" 2>&1
copy /y "%ORIGEM%LEIA-ME.txt" "%DESTINO%\" >> "%LOG%" 2>&1
copy /y "%ORIGEM%ferramentas\*.*" "%DESTINO%\ferramentas\" >> "%LOG%" 2>&1
call "%DESTINO%\caminhos.bat"
rem 5. Python novo com as mesmas bibliotecas do antigo (o PyTorch vem do indice da NVIDIA CUDA 12.8)
if exist "%DESTINO%\python\instalado.txt" goto conferir
"%UV%" pip freeze --python "%ANTIGO%\venv\Scripts\python.exe" > "%DESTINO%\requisitos.txt" 2>> "%LOG%"
findstr /i /b "torch==" "%DESTINO%\requisitos.txt" > "%DESTINO%\logs\req_torch.txt"
findstr /i /v /b "torch==" "%DESTINO%\requisitos.txt" > "%DESTINO%\logs\req_resto.txt"
"%UV%" venv --python 3.12 "%DESTINO%\python" >> "%LOG%" 2>&1
"%UV%" pip install --python "%PY%" -r "%DESTINO%\logs\req_torch.txt" --index-url https://download.pytorch.org/whl/cu128 >> "%LOG%" 2>&1
"%UV%" pip install --python "%PY%" -r "%DESTINO%\logs\req_resto.txt" >> "%LOG%" 2>&1
"%PY%" -c "import torch, diffusers, onnxruntime; assert torch.cuda.is_available()" >> "%LOG%" 2>&1 && echo ok > "%DESTINO%\python\instalado.txt"
:conferir
rem 6. conferencia
"%PY%" "%DESTINO%\ferramentas\testar.py" >> "%LOG%" 2>&1
echo ==== fim %date% %time% >> "%LOG%"
copy /y "%LOG%" "%DESTINO%\logs\montar_ia.txt" >nul
echo pronto > "%ORIGEM%montar_ia_pronto.txt"
