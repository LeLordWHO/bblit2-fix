# Testes das letras novas dos menus (só imagens e fonte sintéticas): python3 -m pytest tools/hd_menu -q
import os, sys, tempfile
import numpy as np
from PIL import ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import letras
import hud


def FONT(size):
    return ImageFont.load_default(size)


def _src(w=16, h=16, box=(3, 4, 13, 12)):
    """letra falsa: miolo branco em box (x0, y0, x1, y1, exclusivo) e sombra escura 1 texel embaixo à direita"""
    a = np.zeros((h, w, 4), np.uint8)
    x0, y0, x1, y1 = box
    a[y0 + 1:y1 + 1, x0 + 1:x1 + 1] = (20, 20, 20, 255)
    a[y0:y1, x0:x1] = (255, 255, 255, 255)
    return a


def test_ink_box():
    assert letras.ink_box(_src()) == (3, 4, 13, 12)
    assert letras.ink_box(np.zeros((16, 16, 4), np.uint8)) is None


def test_glyph_fits_original_box():
    out = letras.render_glyph('H', _src(), FONT)
    assert out.shape == (64, 64, 4)
    ys, xs = np.nonzero(out[..., 3] > 40)
    assert xs.min() >= (3 - 1) * 4 and xs.max() <= (13 + 1) * 4          # dentro da caixa da original (+1 texel)
    assert ys.min() >= (4 - 1) * 4 and ys.max() <= (12 + 1) * 4
    assert out[0, 0, 3] == 0 and out[63, 63, 3] == 0                       # fundo transparente


def test_glyph_dark_outline_light_core():
    out = letras.render_glyph('H', _src(), FONT).astype(int)
    op = out[..., 3] > 200
    lum = out[..., :3].mean(-1)
    assert (lum[op] > 200).sum() > 50                                     # miolo claro (o jogo pinta pela cor do vértice)
    assert (lum[op] < 70).sum() > 50                                      # contorno escuro


def test_wide_glyph_is_narrowed():
    src = _src(box=(5, 4, 11, 12))                                        # caixa estreita (6 texels)
    out = letras.render_glyph('W', src, FONT)
    xs = np.nonzero(out[..., 3] > 40)[1]
    assert xs.max() - xs.min() <= (6 + 2) * 4                             # não passa da largura (+ contorno)


def test_digit_texture():
    src = _src(32, 32, (6, 4, 26, 28))
    out = letras.digit_texture('5', src, FONT)
    assert out.shape == (128, 128, 4) and out[0, 0, 3] == 0
    op = out[..., 3] > 200
    yel = (out[..., 0] > 200) & (out[..., 1] > 140) & (out[..., 2] < 120) & op
    assert yel.sum() > 300                                                # amarelo
    assert ((out[..., :3].astype(int).mean(-1) < 70) & op).sum() > 100    # contorno escuro


def test_build_pack():
    with tempfile.TemporaryDirectory() as d:
        fl = os.path.join(d, 'hd', 'letras', 'fonte'); os.makedirs(fl)
        fh = os.path.join(d, 'hd', 'hud', 'fonte'); os.makedirs(fh)
        h_a = next(h for h, c in letras.CHARS.items() if c == 'A')
        hud.write_bmp32(os.path.join(fl, h_a + '.bmp'), _src())
        hud.write_bmp32(os.path.join(fl, 'ffffffffffffffff.bmp'), _src())  # sem rótulo: fica de fora
        h5 = letras.DIGITS[5]
        hud.write_bmp32(os.path.join(fh, h5 + '.bmp'), _src(32, 32, (6, 4, 26, 28)))
        n = letras.build_letras_pack(d, FONT, log=lambda *a: None)
        assert n == 2
        assert os.path.exists(os.path.join(d, 'hd', 'letras', h_a + '.bmp'))
        assert not os.path.exists(os.path.join(d, 'hd', 'letras', 'ffffffffffffffff.bmp'))
        assert hud.read_bmp32(os.path.join(d, 'hd', 'hud', 'medalhao', h5 + '.bmp')).shape == (128, 128, 4)


def test_narrow_letter_keeps_width():                 # I fino da fonte nova não deixa buraco: com o contorno (que agora fica
    src = _src(box=(4, 4, 12, 12))                     # dentro da caixa da original), pelo menos 60% da largura dela
    out = letras.render_glyph('I', src, FONT)
    xs = np.nonzero(out[..., 3] > 200)[1]
    assert xs.max() - xs.min() >= 0.6 * 8 * 4


def test_tall_cedilla_layout():                        # Ç de 16x32: corpo até a linha 26, cedilha embaixo
    src = np.zeros((32, 16, 4), np.uint8)
    src[14:26, 0:8] = (255, 255, 255, 255); src[26:30, 3:5] = (255, 255, 255, 255)
    out = letras.render_glyph('Ç', src, FONT, letras.SPECIAL['dcd166d99a4b576d']['metrics'], letras.SPECIAL['dcd166d99a4b576d']['aspect'])
    ys = np.nonzero(out[..., 3] > 200)[0]
    assert ys.min() >= 10 * 4 and ys.max() <= 31 * 4                      # fica na parte de baixo da textura alta


def test_letter_i_is_plain_bar():                     # o I da fonte nova tem serifa; no jogo ele vira "ı": barra lisa, como a original
    m = np.zeros((40, 20), np.uint8)
    m[0:6, :] = 255; m[34:40, :] = 255; m[6:34, 7:13] = 255             # I com serifa em cima e embaixo
    m[0:2, 2] = 0                                                          # e o resto da letra (acento) fica como está
    out = letras.solid_stem(m, 30)
    assert (out[10:40] == 255).all()                                       # corpo inteiro na largura das serifas
    assert (out[0:10] == m[0:10]).all()


def test_install_font(tmp_path):                       # a fonte (e a licença) vão para hd\letras: o mod usa no menu principal
    cache = tmp_path / 'cache'; cache.mkdir()
    (cache / letras.FONT_FILE).write_bytes(b'ttf'); (cache / letras.FONT_LICENSE).write_bytes(b'ofl')
    assert letras.install_font(str(tmp_path / 'bin'), str(cache)) == 2
    out = tmp_path / 'bin' / 'hd' / 'letras'
    assert (out / letras.FONT_FILE).read_bytes() == b'ttf' and (out / letras.FONT_LICENSE).read_bytes() == b'ofl'


def test_glyph_inside_original_box():                 # letra nova (com contorno) dentro da caixa da original: o jogo põe as
    for box in ((0, 7, 10, 14), (0, 7, 3, 14), (0, 4, 13, 14), (6, 7, 7, 14), (6, 7, 8, 14)):   # letras no espaço delas; a
        src = _src(box=box)                                                        # sombra só até 1 coluna depois. O jogo
        for ch in ('D', 'I', 'M', '.', '1'):                                       # mostra a textura a partir de 0,3 texel:
            out = letras.render_glyph(ch, src, FONT, (7, 14))                      # a borda da esquerda fica depois disso
            cols = np.nonzero((out[..., 3] > 16).any(0))[0]
            assert cols.min() >= box[0] * 4 + 1 and cols.max() < (box[2] + 1) * 4, (box, ch, cols.min(), cols.max())
            body = np.nonzero((out[..., 3] > 200).any(0))[0]                       # o contorno usa no máximo meia coluna
            assert body.max() < box[2] * 4 + 4, (box, ch, body.max())              # da sombra da original
            core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)              # e tem miolo claro (não vira mancha)
            assert core.any(), (box, ch)


def test_thin_i_keeps_light_body():                    # I de 3 texels: miolo claro de pelo menos 2 texels (em 1080p o I
    src = _src(box=(0, 7, 3, 14))                      # com contorno grosso virava um risco escuro)
    out = letras.render_glyph('I', src, FONT, (7, 14))
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    widths = [np.ptp(np.nonzero(r)[0]) + 1 for r in core if r.any()]
    assert np.median(widths) >= 2 * 4, np.median(widths)


def test_box_at_right_edge_keeps_outline():            # tinta até a última coluna da textura: não há sombra à direita, o
    out = letras.render_glyph('M', _src(box=(6, 7, 16, 14)), FONT, (7, 14))   # contorno da direita tem de caber nela (revisão)
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    dark = (out[..., 3] > 128) & (out[..., :3].max(-1) < 90)
    assert np.nonzero(dark.any(0))[0].max() > np.nonzero(core.any(0))[0].max()
    assert np.nonzero((out[..., 3] > 200).any(0))[0].max() < round((16 - letras.FIT_MARGIN) * 4)  # o jogo corta em 0,982
