@echo off
rem B4: põe no Python das IAs (C:\IA ou, sem ela, C:\BBLIT2\b2b\venv) o que a ferramenta usa além do klein
setlocal
call "%~dp0comum.bat"
set LOG=%CENA%\logs\instalar.txt
echo ==== %date% %time% >> "%LOG%"
"%UV%" pip install --python "%PY%" scipy scikit-image onnxruntime opencv-python-headless >> "%LOG%" 2>&1
"%PY%" -c "import scipy, skimage, onnxruntime, cv2, diffusers, torch; print('ok', skimage.__version__, onnxruntime.__version__, diffusers.__version__, torch.cuda.is_available())" >> "%LOG%" 2>&1
echo ==== fim %date% %time% >> "%LOG%"
