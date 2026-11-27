@rem variáveis comuns dos atalhos do B4 (chamado pelos outros .bat)
set B2B=C:\BBLIT2\b2b
set PY=%B2B%\venv\Scripts\python.exe
set HF_HOME=%B2B%\hf
set HF_HUB_DISABLE_PROGRESS_BARS=1
set PYTHONIOENCODING=utf-8
set CENA=%~dp0..
if not exist "%CENA%\logs" mkdir "%CENA%\logs"
