@echo off
rem Amplia 4x as imagens arrastadas em cima deste arquivo (Real-ESRGAN anime 6B). Veja o LEIA-ME.txt.
setlocal
chcp 65001 >nul
call "%~dp0..\caminhos.bat"
"%PY%" "%~dp0ampliar.py" %*
pause
