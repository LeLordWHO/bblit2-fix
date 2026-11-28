@echo off
rem Redesenha a imagem arrastada em cima deste arquivo (FLUX.2 klein 4B). Veja o LEIA-ME.txt.
rem Pela linha de comando: redesenhar.bat imagem.png "descricao" [semente]
setlocal
chcp 65001 >nul
call "%~dp0..\caminhos.bat"
set "IMG=%~1"
if "%IMG%"=="" (
  echo Arraste uma imagem em cima do redesenhar.bat.
  pause
  exit /b 2
)
set "DESC=%~2"
if "%DESC%"=="" set /p "DESC=Descreva o que a imagem mostra (em ingles funciona melhor): "
"%PY%" "%~dp0redesenhar.py" "%IMG%" "%DESC%" %3
pause
