"""Confere a pasta C:\\IA: Python, bibliotecas, placa de vídeo, modelos e espaço livre (ferramentas\\testar.bat)."""
import importlib
import os
import shutil
import sys


def linha(ok, txt):
    print(('ok     ' if ok else 'FALTA  ') + txt)
    return ok


def main():
    ia = os.environ.get('IA') or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    tudo = linha(True, 'Python %s em %s' % (sys.version.split()[0], sys.executable))
    for nome in ('torch', 'diffusers', 'transformers', 'onnxruntime', 'PIL', 'numpy'):
        try:
            m = importlib.import_module(nome)
            tudo = linha(True, '%s %s' % (nome, getattr(m, '__version__', ''))) and tudo
        except Exception as ex:                                  # noqa: BLE001
            tudo = linha(False, '%s: %s' % (nome, ex)) and tudo
    try:
        import torch
        cuda = torch.cuda.is_available()
        tudo = linha(cuda, 'placa de vídeo: %s' % (torch.cuda.get_device_name(0) if cuda else 'CUDA indisponível')) and tudo
    except Exception:                                            # noqa: BLE001 — já contado acima
        pass
    onnx = os.path.join(os.environ.get('IA_AMPLIADORES', os.path.join(ia, 'modelos', 'ampliadores')), 'anime6b.onnx')
    tudo = linha(os.path.exists(onnx), 'ampliador Real-ESRGAN anime 6B: %s' % onnx) and tudo
    hf = os.path.join(os.environ.get('HF_HOME', os.path.join(ia, 'modelos', 'huggingface')), 'hub',
                      'models--black-forest-labs--FLUX.2-klein-4B')
    tudo = linha(os.path.isdir(hf), 'FLUX.2 klein 4B: %s' % hf) and tudo
    livre = shutil.disk_usage(ia).free / 2 ** 30
    linha(livre > 20, 'espaço livre no disco de %s: %.0f GB' % (ia, livre))
    print('TUDO CERTO' if tudo else 'ALGO FALTANDO (veja as linhas com FALTA)')
    return 0 if tudo else 1


if __name__ == '__main__':
    sys.exit(main())
