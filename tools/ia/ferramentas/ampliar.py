"""Amplia imagens 4x com o Real-ESRGAN anime 6B (feito para desenho e jogo; foto fica com cara de pintura).

Uso: ampliar.bat imagem1.png imagem2.jpg ...   (ou arraste as imagens em cima do ampliar.bat)
Cada imagem ganha uma <nome>_4x.png ao lado. A transparência, se houver, é ampliada à parte.
Roda na placa de vídeo (PyTorch com CUDA, modelo RealESRGAN_x4plus_anime_6B.pth) e, sem ela, no processador
(onnxruntime, anime6b.onnx). Os dois ficam em %IA_AMPLIADORES% (C:\\IA\\modelos\\ampliadores).
"""
import os
import sys
import numpy as np
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))
MODELO = 'anime6b.onnx'


def saida(caminho):
    return os.path.splitext(caminho)[0] + '_4x.png'


def _blocos(sessao, rgb, bloco, margem):
    """rgb [h, w, 3] uint8 -> [4h, 4w, 3] uint8, em blocos com margem (a memória não estoura e não ficam emendas)"""
    h, w, _ = rgb.shape
    src = np.pad(rgb.astype(np.float32) / 255.0, ((margem, margem), (margem, margem), (0, 0)), mode='reflect')
    out = np.zeros((h * 4, w * 4, 3), np.float32)
    for y0 in range(0, h, bloco):
        for x0 in range(0, w, bloco):
            y1, x1 = min(h, y0 + bloco), min(w, x0 + bloco)
            b = src[y0:y1 + 2 * margem, x0:x1 + 2 * margem].transpose(2, 0, 1)[None]
            r = sessao.run(None, {'input': b})[0][0].transpose(1, 2, 0)
            m = margem * 4
            out[y0 * 4:y1 * 4, x0 * 4:x1 * 4] = r[m:m + (y1 - y0) * 4, m:m + (x1 - x0) * 4]
    return (np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8)


def ampliar_imagem(sessao, im, bloco=160, margem=12):
    """Image -> Image 4x (RGBA se a original tem transparência)"""
    rgba = np.asarray(im.convert('RGBA'))
    rgb = _blocos(sessao, rgba[..., :3], bloco, margem)
    if (rgba[..., 3] < 255).any():
        alfa = _blocos(sessao, np.repeat(rgba[..., 3:4], 3, axis=2), bloco, margem).mean(axis=2)
        return Image.fromarray(np.dstack([rgb, (alfa + 0.5).astype(np.uint8)]), 'RGBA')
    return Image.fromarray(rgb, 'RGB')


def _modulo_gpu():
    """esrgan_torch.py: ao lado deste arquivo em C:\\IA\\ferramentas; no repositório, em tools/hd_menu"""
    for pasta in (AQUI, os.path.normpath(os.path.join(AQUI, '..', '..', 'hd_menu'))):
        if os.path.exists(os.path.join(pasta, 'esrgan_torch.py')):
            if pasta not in (os.path.normpath(p) for p in sys.path):
                sys.path.append(pasta)
            import esrgan_torch
            return esrgan_torch
    return None


def _abrir_cpu(pasta):
    import onnxruntime as ort
    return ort.InferenceSession(os.path.join(pasta, MODELO), providers=['CPUExecutionProvider'])


def _sessao_gpu(pasta):
    """sessão na placa de vídeo, com o processador de reserva se ela falhar no meio; None sem a placa"""
    m = _modulo_gpu()
    s = m.sessao_gpu(pasta) if m else None
    return m.SessaoComReserva(s, lambda: _abrir_cpu(pasta)) if s is not None else None


def abrir_sessao():
    pasta = os.environ.get('IA_AMPLIADORES') or os.path.join(AQUI, '..', 'modelos', 'ampliadores')
    s = _sessao_gpu(pasta)
    if s is not None:
        print('ampliando na %s' % s.nome, flush=True)
        return s
    print('ampliando no processador', flush=True)
    return _abrir_cpu(pasta)


def main(argv, sessao=None):
    if not argv:
        print(__doc__)
        print('Uso: ampliar.bat imagem1.png imagem2.png ...')
        return 2
    if sessao is None:
        sessao = abrir_sessao()
    erros = 0
    for p in argv:
        try:
            with Image.open(p) as im:
                r = ampliar_imagem(sessao, im)
            r.save(saida(p))
            print('ok   %s -> %s (%dx%d)' % (p, saida(p), r.width, r.height))
        except Exception as ex:                                  # noqa: BLE001 — uma imagem ruim não para as outras
            erros += 1
            print('ERRO %s: %s' % (p, ex))
    return 1 if erros else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
