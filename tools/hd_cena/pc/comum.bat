@rem variáveis comuns dos atalhos do B4 (chamado pelos outros .bat)
@rem as IAs ficam em C:\IA (caminhos.bat dá PY, UV, HF_HOME e IA_AMPLIADORES), mas só depois que o Python de lá foi
@rem instalado e conferido (python\instalado.txt); antes disso vale a pasta antiga do B3, com os modelos onde estiverem
if exist "C:\IA\python\instalado.txt" goto ia
set "B2B=C:\BBLIT2\b2b"
set "PY=C:\BBLIT2\b2b\venv\Scripts\python.exe"
set "UV=C:\BBLIT2\b2b\uv\uv.exe"
set "HF_HOME=C:\BBLIT2\b2b\hf"
if not exist "C:\BBLIT2\b2b\hf" if exist "C:\IA\modelos\huggingface" set "HF_HOME=C:\IA\modelos\huggingface"
if not exist "C:\BBLIT2\b2b\uv\uv.exe" if exist "C:\IA\uv\uv.exe" set "UV=C:\IA\uv\uv.exe"
set HF_HUB_DISABLE_PROGRESS_BARS=1
set PYTHONIOENCODING=utf-8
goto fim
:ia
call "C:\IA\caminhos.bat"
:fim
set CENA=%~dp0..
if not exist "%CENA%\logs" mkdir "%CENA%\logs"
