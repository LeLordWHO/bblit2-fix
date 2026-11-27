@echo off
rem B4: abre a página de escolha em http://127.0.0.1:8765 (feche esta janela para parar)
setlocal
call "%~dp0comum.bat"
"%PY%" -u "%CENA%\cena.py" pagina
