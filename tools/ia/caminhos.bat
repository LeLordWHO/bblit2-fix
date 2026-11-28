@rem C:\IA\caminhos.bat: onde ficam as IAs locais. Num .bat, use:  call "C:\IA\caminhos.bat"
@rem (os caminhos saem da posição deste arquivo; o Python de python\ depende do Python 3.12 instalado no Windows:
@rem se a pasta mudar de lugar ou esse Python for desinstalado, rode o montar_ia.bat de novo)
@for %%i in ("%~dp0.") do @set "IA=%%~fi"
@set "PY=%IA%\python\Scripts\python.exe"
@set "UV=%IA%\uv\uv.exe"
@set "UV_CACHE_DIR=%IA%\uv\cache"
@set "HF_HOME=%IA%\modelos\huggingface"
@set "IA_AMPLIADORES=%IA%\modelos\ampliadores"
@set "HF_HUB_DISABLE_PROGRESS_BARS=1"
@set "PYTHONIOENCODING=utf-8"
