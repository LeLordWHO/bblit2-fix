@rem variáveis comuns dos atalhos do B4 (chamado pelos outros .bat)
@rem as IAs ficam em C:\IA (caminhos.bat dá PY, UV, HF_HOME e IA_AMPLIADORES); sem ela, vale a pasta antiga do B3
if exist "C:\IA\caminhos.bat" goto ia
set "B2B=C:\BBLIT2\b2b"
set "PY=C:\BBLIT2\b2b\venv\Scripts\python.exe"
set "UV=C:\BBLIT2\b2b\uv\uv.exe"
set "HF_HOME=C:\BBLIT2\b2b\hf"
set HF_HUB_DISABLE_PROGRESS_BARS=1
set PYTHONIOENCODING=utf-8
goto fim
:ia
call "C:\IA\caminhos.bat"
:fim
set CENA=%~dp0..
if not exist "%CENA%\logs" mkdir "%CENA%\logs"
