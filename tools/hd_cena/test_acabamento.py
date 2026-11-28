import numpy as np
from PIL import Image
from skimage import color
from acabamento import acabar, corrige, emenda, juntar_emenda, tamanho_klein
from sintetico import ruido


def test_corrige_leva_media_e_contraste():
    r = np.random.default_rng(1)
    ref = r.integers(70, 190, (64, 64, 3), dtype=np.uint8)
    k = np.clip(ref.astype(int) * 1.2 + 25 + r.integers(-10, 10, (64, 64, 3)), 0, 255).astype(np.uint8)
    out = corrige(Image.fromarray(k), Image.fromarray(ref))
    Lo = color.rgb2lab(np.asarray(out) / 255.0)[..., 0]; Lr = color.rgb2lab(ref / 255.0)[..., 0]
    assert abs(Lo.mean() - Lr.mean()) < 1 and abs(Lo.std() - Lr.std()) < 1


def test_tamanho_klein():
    assert tamanho_klein(64, 64) == (1024, 1024)
    assert tamanho_klein(32, 64) == (512, 1024)
    assert tamanho_klein(128, 64) == (1024, 512)
    assert tamanho_klein(48, 64) == (768, 1024)


def test_acabar():
    orig = ruido(64, 32, 1)                                   # 32 de largura, 64 de altura
    fiel = ruido(256, 128, 2); fiel[..., 3] = np.linspace(0, 255, 128).astype(np.uint8)[None, :]
    img = Image.fromarray(ruido(1024, 512, 3)[..., :3])
    out = acabar(img, orig, fiel, [])
    assert out.shape == (256, 128, 4) and (out[..., 3] == 255).all()
    g = acabar(img, orig, fiel, ['cinza'])
    assert (g[..., 0] == g[..., 1]).all() and (g[..., 1] == g[..., 2]).all()
    a = acabar(img, orig, fiel, ['alfa'])
    assert (a[..., 3] == fiel[..., 3]).all()


def _base(n=64):
    y, x = np.mgrid[0:n, 0:n].astype(float)
    return 128 + 40 * np.sin(2 * np.pi * x / n) + 40 * np.cos(2 * np.pi * y / n), x, y


def _com_rampa(t, x, y, n, dx, dy):
    """rampa de 0 a 50 em cada eixo, deslocada: o degrau de 50 fica onde a rampa recomeça"""
    rx = ((x + dx) % n) / n * 50; ry = ((y + dy) % n) / n * 50
    v = np.clip(t + rx + ry - 50, 0, 255)
    return np.repeat(v[..., None], 3, axis=2)


def test_juntar_emenda_diminui_emenda():
    n = 64; t, x, y = _base(n); h = n // 2
    a = _com_rampa(t, x, y, n, 0, 0)                          # degrau nas bordas (a emenda da passada normal)
    bx = _com_rampa(t, x, y, n, h, 0)                         # passada deslocada em x, já desfeito o deslocamento
    by = _com_rampa(t, x, y, n, 0, h)
    bxy = _com_rampa(t, x, y, n, h, h)
    out = juntar_emenda(a, bx, by, bxy)
    assert emenda(out) < emenda(a) and emenda(out) < 1.3, (emenda(out), emenda(a))
    assert np.abs(np.diff(out, axis=1)).mean(axis=(0, 2)).max() < 10    # nenhuma emenda nova no meio
    assert np.abs(np.diff(out, axis=0)).mean(axis=(1, 2)).max() < 10


def test_corrige_sem_emenda_nas_que_repetem():
    n = 64; y, x = np.mgrid[0:n, 0:n].astype(float)
    ref = np.stack([128 + 80 * np.sin(2 * np.pi * x / n), 100 + 60 * np.cos(2 * np.pi * y / n),
                    90 + 50 * np.sin(2 * np.pi * (x + y) / n)], axis=2).astype(np.uint8)
    k = np.clip(ref.astype(int) + 20, 0, 255).astype(np.uint8)
    out = np.asarray(corrige(Image.fromarray(k), Image.fromarray(ref), wrap=True))
    assert emenda(out) < 1.3, emenda(out)
