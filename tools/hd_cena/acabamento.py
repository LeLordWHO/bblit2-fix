"""Acabamento das candidatas: tamanho 4x, cinza, recorte da Fiel, correção de cor e conserto da emenda."""
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter
from skimage import color


def corrige(k, ref, sigma=10, wrap=False):
    """luz: média e contraste do original com o detalhe do klein; cor (a, b): a do original, borrada, + metade da
    variação fina do klein (do B3, b2c_sheet.py). wrap: o borrão dá a volta (texturas que se repetem, sem emenda)"""
    modo = 'wrap' if wrap else 'reflect'
    K = color.rgb2lab(np.asarray(k.convert('RGB')) / 255.0); R = color.rgb2lab(np.asarray(ref.convert('RGB')) / 255.0)
    o = K.copy()
    o[..., 0] = (K[..., 0] - K[..., 0].mean()) / (K[..., 0].std() + 1e-6) * R[..., 0].std() + R[..., 0].mean()
    for c in (1, 2):
        o[..., c] = (gaussian_filter(R[..., c], sigma, mode=modo)
                     + (K[..., c] - gaussian_filter(K[..., c], sigma, mode=modo)) * 0.5)
    return Image.fromarray((np.clip(color.lab2rgb(o), 0, 1) * 255 + .5).astype(np.uint8))


def tamanho_klein(w, h):
    """lado maior com 1024, o outro na proporção, múltiplos de 16"""
    s = 1024 / max(w, h)
    return int(round(w * s / 16)) * 16, int(round(h * s / 16)) * 16


def acabar(img, orig, fiel, tps):
    """-> RGBA uint8 em 4x da original: cinza quando a original é cinza (o jogo pinta por cima), alfa da Fiel"""
    h, w = orig.shape[:2]
    im = img.convert('RGB').resize((4 * w, 4 * h), Image.LANCZOS)
    if 'cinza' in tps:
        im = im.convert('L').convert('RGB')
    rgb = np.asarray(im)
    al = fiel[..., 3] if 'alfa' in tps else np.full((4 * h, 4 * w), 255, np.uint8)
    return np.dstack([rgb, al]).astype(np.uint8)


def emenda(rgb):
    """diferença média através da borda (o que a repetição mostra) / diferença média entre vizinhos no meio"""
    a = np.asarray(rgb, np.float32)
    wrap = (np.abs(a[:, 0] - a[:, -1]).mean() + np.abs(a[0] - a[-1]).mean()) / 2
    inner = (np.abs(np.diff(a, axis=1)).mean() + np.abs(np.diff(a, axis=0)).mean()) / 2
    return float(wrap / (inner + 1e-6))


def _perto_da_borda(n, largura):
    """1 na borda, 0 a partir de largura*n dela, em rampa suave"""
    t = np.arange(n, dtype=np.float32)
    d = np.minimum(t + 0.5, n - 0.5 - t) / max(largura * n, 1e-6)
    s = np.clip(d, 0, 1)
    return 1 - s * s * (3 - 2 * s)


def juntar_emenda(a, bx, by, bxy, largura=0.25):
    """quatro passadas do klein (da Fiel, e da Fiel deslocada meia textura em x, em y e nas duas; as deslocadas já
    voltadas ao lugar): cada uma pesa zero onde está a emenda dela (a: bordas; bx: meio em x e bordas em y; by: o
    contrário; bxy: o meio nos dois eixos), então a mistura não tem emenda em lugar nenhum"""
    h, w = a.shape[:2]
    wx = _perto_da_borda(w, largura)[None, :, None]; wy = _perto_da_borda(h, largura)[:, None, None]
    f = [np.asarray(x, np.float32) for x in (a, bx, by, bxy)]
    out = (1 - wx) * (1 - wy) * f[0] + wx * (1 - wy) * f[1] + (1 - wx) * wy * f[2] + wx * wy * f[3]
    return np.clip(out + .5, 0, 255).astype(np.uint8) if np.asarray(a).dtype == np.uint8 else out
