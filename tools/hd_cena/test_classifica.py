import numpy as np
from classifica import ICONES, donos, tipos, vizinhas
from sintetico import ruido


def _ondas(n=32):
    """padrão que se repete: ondas com período igual ao lado (a borda continua do outro lado)"""
    y, x = np.mgrid[0:n, 0:n].astype(float)
    a = np.zeros((n, n, 4), np.uint8); a[..., 3] = 255
    a[..., 0] = 128 + 80 * np.sin(2 * np.pi * x / n); a[..., 1] = 100 + 60 * np.cos(2 * np.pi * y / n); a[..., 2] = 90
    return a


def test_tipos():
    assert 'pular' in tipos(ruido(4, 4, 1))
    g = ruido(64, 64, 2); g[..., 1] = g[..., 0]; g[..., 2] = g[..., 0]
    assert 'cinza' in tipos(g)
    al = ruido(64, 64, 3); al[5, 5, 3] = 0
    assert 'alfa' in tipos(al) and 'repete' not in tipos(al)
    assert 'repete' in tipos(_ondas())
    assert 'pequena' in tipos(ruido(16, 64, 4))
    lisa = np.full((64, 64, 4), 120, np.uint8); lisa[..., 3] = 255
    assert 'pular' in tipos(lisa)
    y, x = np.mgrid[0:32, 0:32]                               # brilho/faísca: cor lisa, o desenho está no alfa
    brilho = np.full((32, 32, 4), 200, np.uint8); brilho[..., 3] = np.clip(255 - 12 * np.hypot(x - 16, y - 16), 1, 255)
    assert 'pular' not in tipos(brilho) and 'alfa' in tipos(brilho)
    y, x = np.mgrid[0:64, 0:64]
    grad = np.zeros((64, 64, 4), np.uint8); grad[..., 0] = x * 4; grad[..., 1] = y * 2; grad[..., 3] = 255
    t = tipos(grad)
    assert 'repete' not in t and 'pular' not in t and 'pequena' not in t


def test_donos(tmp_path):
    for p in ('hd/letras/0123456789abcdef.bmp', 'hd/hud/medalhao/m_fedcba9876543210.bmp',
              'hd/letras/LilitaOne-Regular.ttf', 'hd/hud/fonte/00000000000000ff.bmp'):
        (tmp_path / p).parent.mkdir(parents=True, exist_ok=True); (tmp_path / p).write_bytes(b'x')
    d = donos(tmp_path)
    assert {'0123456789abcdef', 'fedcba9876543210', '00000000000000ff'} <= d
    assert d - ICONES == {'0123456789abcdef', 'fedcba9876543210', '00000000000000ff'}
    assert len(ICONES) == 9 and '079f890026d2ae47' in ICONES


def test_vizinhas_acha_imagem_cortada():
    y, x = np.mgrid[0:32, 0:64]
    img = np.zeros((32, 64, 4), np.uint8); img[..., 3] = 255
    img[..., 0] = x * 3 + 20; img[..., 1] = (60 + 40 * np.sin(y / 5)).astype(np.uint8); img[..., 2] = 90
    texs = {'00000000000000a1': img[:, :32].copy(), '00000000000000b2': img[:, 32:].copy(),
            '00000000000000c3': ruido(32, 32, 5), '00000000000000d4': ruido(32, 32, 6)}
    v = vizinhas(texs)
    assert ('00000000000000a1', '00000000000000b2', 'direita') in [x[:3] for x in v]
    assert not [x for x in v if {'00000000000000c3', '00000000000000d4'} & {x[0], x[1]}]
