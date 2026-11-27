@echo off
rem Confere se a pasta C:\IA esta completa: Python, bibliotecas, placa de video e modelos.
setlocal
chcp 65001 >nul
call "%~dp0..\caminhos.bat"
"%PY%" "%~dp0testar.py"
pause
