"""Confere a pasta C:\\IA: Python, bibliotecas, placa de vídeo, modelos e espaço livre (ferramentas\\testar.bat)."""
import importlib
import os
import shutil
import sys


def linha(ok, txt):
    print(('ok     ' if ok else 'FALTA  ') + txt)
    return ok


def ampliador_na_placa(pasta, modulo=None, abrir_cpu=None, achar=None):
    """(ok, texto): o Real-ESRGAN amplia um bloco na placa de vídeo e dá o mesmo resultado que no processador"""
    import numpy as np
    import ampliar
    m = modulo or (achar or ampliar._modulo_gpu)()
    nome = 'ampliador na placa de vídeo: '
    if m is None:
        return False, nome + 'falta o esrgan_torch.py em ferramentas; rode o montar_ia.bat de novo'
    if not m.cuda_ok():
        return False, nome + 'o PyTorch não enxerga uma placa com CUDA'
    pth = os.path.join(pasta, m.PTH)
    if not os.path.exists(pth):
        return False, nome + 'falta o %s; rode o montar_ia.bat de novo' % pth
    try:
        s = m.sessao_gpu(pasta)
        if s is None:
            return False, nome + 'não abriu (veja a mensagem acima)'
        x = np.random.default_rng(0).random((1, 3, 24, 24), dtype=np.float32)
        y = s.run(None, {'input': x})[0]
        if y.shape != (1, 3, 96, 96):
            return False, nome + 'saída com tamanho errado %s' % (y.shape,)
        ref = (abrir_cpu or (lambda: ampliar._abrir_cpu(pasta)))().run(None, {'input': x})[0]
        d = float(np.abs(y - ref).max())
        if d > 1e-3:
            return False, nome + 'resultado diferente do processador (diferença máxima %.2g)' % d
        return True, 'ampliador Real-ESRGAN na %s (igual ao processador: diferença máxima %.1g)' % (s.nome, d)
    except Exception as ex:                                      # noqa: BLE001
        return False, nome + str(ex)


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
