"""Confere a pasta C:\\IA: Python, bibliotecas, placa de vídeo, modelos e espaço livre (ferramentas\\testar.bat)."""
import importlib
import os
import shutil
import sys


def linha(ok, txt):
    print(('ok     ' if ok else 'FALTA  ') + txt)
    return ok


def ampliador_na_placa(pasta, abrir=None):
    """(ok, texto): o Real-ESRGAN abre na placa de vídeo e amplia um bloco pequeno"""
    import numpy as np
    if abrir is None:
        import ampliar
        abrir = ampliar._sessao_gpu
    try:
        s = abrir(pasta)
        if s is None:
            return False, ('ampliador na placa de vídeo: indisponível (sem CUDA ou sem o RealESRGAN_x4plus_anime_6B.pth '
                           'em %s); rode o montar_ia.bat de novo' % pasta)
        y = s.run(None, {'input': np.zeros((1, 3, 8, 8), np.float32)})[0]
        if y.shape != (1, 3, 32, 32):
            return False, 'ampliador na placa de vídeo: saída com tamanho errado %s' % (y.shape,)
        return True, 'ampliador Real-ESRGAN na %s' % s.nome
    except Exception as ex:                                      # noqa: BLE001
        return False, 'ampliador na placa de vídeo: %s' % ex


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
    amp = os.environ.get('IA_AMPLIADORES', os.path.join(ia, 'modelos', 'ampliadores'))
    onnx = os.path.join(amp, 'anime6b.onnx')
    tudo = linha(os.path.exists(onnx), 'ampliador Real-ESRGAN anime 6B (processador): %s' % onnx) and tudo
    tudo = linha(*ampliador_na_placa(amp)) and tudo
    hf = os.path.join(os.environ.get('HF_HOME', os.path.join(ia, 'modelos', 'huggingface')), 'hub',
                      'models--black-forest-labs--FLUX.2-klein-4B')
    tudo = linha(os.path.isdir(hf), 'FLUX.2 klein 4B: %s' % hf) and tudo
    livre = shutil.disk_usage(ia).free / 2 ** 30
    linha(livre > 20, 'espaço livre no disco de %s: %.0f GB' % (ia, livre))
    print('TUDO CERTO' if tudo else 'ALGO FALTANDO (veja as linhas com FALTA)')
    return 0 if tudo else 1


if __name__ == '__main__':
    sys.exit(main())
