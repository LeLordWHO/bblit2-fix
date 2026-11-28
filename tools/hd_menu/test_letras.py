# Testes das letras novas dos menus (só imagens e fonte sintéticas): python3 -m pytest tools/hd_menu -q
import os, sys, tempfile
import numpy as np
import pytest
from PIL import ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import letras
import hud


def FONT(size):
    return ImageFont.load_default(size)


LILITA = os.environ.get('BBLIT2_FONT', '/tmp/fonts/LilitaOne-Regular.ttf')
needs_lilita = pytest.mark.skipif(not os.path.exists(LILITA), reason='Lilita One não encontrada (BBLIT2_FONT)')


def ACC_FONT(size):                                    # fonte com acentos de verdade: a padrão do PIL desenha Í e Î como
    return ImageFont.truetype(LILITA, size)            # um quadrado (os testes de acento não viam acento nenhum)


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


def _rows(out, aspect):
    """linhas (em unidades da tela: 1 coluna de textura = 1) do miolo claro de uma letra em 4x"""
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    ys = np.nonzero(core.any(1))[0]
    return ys.min() / 4 * aspect, (ys.max() + 1) / 4 * aspect


def test_tall_cedilla_quad_as_measured_in_game():     # medido em capturas a 2560x1440 (OPÇÕES e CONFIGURAÇÃO): o jogo
    sp = letras.SPECIAL['dcd166d99a4b576d']            # desenha a textura de 16x32 do Ç num quadro de 18 linhas das letras
    cap, base = sp['metrics']                          # (103,5 px contra 91,5 do O, mesmo topo), não de 16
    assert abs(sp['aspect'] - letras.GLYPH_ASPECT * 18 / 32) < 1e-6, sp['aspect']
    assert abs(base * sp['aspect'] - 14 * letras.GLYPH_ASPECT) < 1e-6      # linha de base das maiúsculas (22,4)
    assert abs((base - cap) * sp['aspect'] - 7 * letras.GLYPH_ASPECT) < 1e-6   # linha de cima das maiúsculas (11,2)


def test_tall_cedilla_texture_matches_c():           # Ç de 16x32 (o jogo desenha com metade da altura): uma letra nessa
    sp = letras.SPECIAL['dcd166d99a4b576d']            # textura fica na mesma linha de cima e de base que o C de 16x16, e o
    tall = np.zeros((32, 16, 4), np.uint8)             # que desce da linha de base (a cedilha) fica embaixo, dentro da textura
    tall[14:26, 0:8] = (255, 255, 255, 255); tall[26:30, 3:5] = (255, 255, 255, 255)   # (o C com o dobro de linhas)
    top_c, base_c = _rows(letras.render_glyph('C', _src(box=(0, 7, 8, 14)), FONT, (7, 14)), letras.GLYPH_ASPECT)
    top_t, base_t = _rows(letras.render_glyph('C', tall, FONT, sp['metrics'], sp['aspect']), sp['aspect'])
    assert abs(top_t - top_c) <= 0.3 and abs(base_t - base_c) <= 0.3, (top_c, base_c, top_t, base_t)   # antes: 2 acima
    g = letras.render_glyph('g', tall, FONT, sp['metrics'], sp['aspect'])  # a fonte dos testes não tem Ç: o g faz a cauda
    assert _rows(g, sp['aspect'])[1] > base_c + 0.5


def test_descender_keeps_outline_inside_texture():     # cauda no conjunto grande (Q), vírgula e cauda na textura alta do Ç:
    tall = np.pad(_src(box=(0, 7, 8, 14)), ((16, 0), (0, 0), (0, 0)))[:32]   # contorno e sombra cabem, sem corte embaixo
    for ch, src, met, asp in (('g', _src(box=(0, 4, 12, 14)), (10, 14), letras.GLYPH_ASPECT),   # (a fonte dos testes tem
                              (',', _src(box=(0, 12, 3, 14)), (10, 14), letras.GLYPH_ASPECT),   # a cauda do Q curta: o g faz
                                                                                                # o papel dela)
                              ('g', tall, (14, 28), letras.GLYPH_ASPECT / 2)):
        out = letras.render_glyph(ch, src, FONT, met, asp)
        assert out[-2:, :, 3].max() < 40, (ch, out[-2:, :, 3].max())      # as duas últimas linhas (4x) vazias
        core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
        dark = (out[..., 3] > 128) & (out[..., :3].max(-1) < 90)
        assert np.nonzero(dark.any(1))[0].max() > np.nonzero(core.any(1))[0].max(), ch   # contorno escuro embaixo do miolo


def test_big_otilde_in_big_set():                      # o Õ 455b tem o corpo das linhas 4 a 13, como o O grande
    assert '455b345b63177fb0' in letras.BIG and letras.CHARS['455b345b63177fb0'] == 'Õ'


def _accented(sx, acc):                               # I acentuado como os do jogo: haste de 3 colunas nas linhas 7-13
    a = np.zeros((16, 16, 4), np.uint8)                # (a partir da coluna sx) e acento mais largo nas linhas 2-5
    a[7:14, sx:sx + 3] = 255; a[2:6, acc[0]:acc[1]] = 255
    return a


def test_accented_i_keeps_i_stem():                    # Ì Í Î Ï: haste da largura do I, no lugar da haste da original
    def core_cols(out):                                # (antes a haste enchia a caixa toda, mais larga por causa do acento)
        core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
        rows = [np.nonzero(r)[0] for r in core[46:54] if r.any()]
        return np.median([r.max() + 1 - r.min() for r in rows]), np.median([(r.max() + 1 + r.min()) / 2 for r in rows])
    wi, ci = core_cols(letras.render_glyph('I', _accented(0, (0, 0)), FONT, (7, 14)))
    for ch, sx, acc in (('Í', 0, (0, 4)), ('Ì', 1, (0, 4)), ('Î', 1, (0, 6)), ('Ï', 1, (0, 5))):
        wa, ca = core_cols(letras.render_glyph(ch, _accented(sx, acc), FONT, (7, 14)))
        assert abs(wa - wi) <= 2, (ch, wa, wi)                             # 2 px na textura 4x = meia coluna
        assert abs(ca - (ci + 4 * sx)) <= 2, (ch, ca, ci + 4 * sx)         # haste no lugar da original
    def ink_w(out, y0, y1):                            # largura da tinta (com contorno) entre as linhas y0 e y1 da textura 4x
        cols = np.nonzero((out[y0:y1, :, 3] > 128).any(0))[0]
        return cols.max() + 1 - cols.min()
    o = letras.render_glyph('Î', _accented(1, (0, 6)), FONT, (7, 14))     # circunflexo: mais largo que a haste, como na
    assert ink_w(o, 0, 40) > ink_w(o, 46, 54) + 4, (ink_w(o, 0, 40), ink_w(o, 46, 54))   # fonte (não espremido nela)


def _left_alpha(out):                                  # alfa na 1ª coluna da textura 4x (o jogo mostra a partir de 0,3 texel:
    return int(out[:, 0, 3].max())                    # o contorno começa depois disso, como nas outras letras)


@needs_lilita
def test_wide_accent_stays_in_box():                   # acento mais largo que a haste encostada na coluna 0 (Î com a haste
    for ch, acc in (('Î', (0, 6)), ('Í', (0, 4))):     # na coluna 0): o acento anda para dentro, o miolo dele começa depois
        out = letras.render_glyph(ch, _accented(0, acc), ACC_FONT, (7, 14))   # do recorte do jogo (0,3) e do contorno (0,3)
        core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
        acc_core = core[:4 * (14 - 7)]                 # linhas acima das maiúsculas: só o acento
        assert acc_core.any(), ch
        assert np.nonzero(acc_core.any(0))[0].min() >= 2, (ch, np.nonzero(acc_core.any(0))[0].min())


def test_slash_stays_in_box():                         # a barra engrossada continua dentro da caixa da original, como
    def ext(ch):                                       # uma letra comum no mesmo espaço (sombra incluída)
        out = letras.render_glyph(ch, _src(box=(0, 4, 7, 14)), FONT, (10, 14))
        cols = np.nonzero((out[..., 3] > 40).any(0))[0]
        return _left_alpha(out), cols.min(), cols.max()
    sl, hl = ext('/'), ext('H')
    assert sl[0] < 40 and sl[1] >= hl[1] and sl[2] <= hl[2], (sl, hl)


def test_digits_keep_round_bottoms():                  # o ajuste das caudas é só das letras: o 0 do HUD desce um pouco abaixo
    src = np.zeros((32, 32, 4), np.uint8); src[2:30, 2:30] = 255   # do 1, como na fonte (sem achatar a curva)
    def bottom(ch):
        out = letras.digit_texture(ch, src, FONT)
        return np.nonzero((out[..., 3] > 128).any(1))[0].max()
    assert bottom('0') >= bottom('1') + 2, (bottom('0'), bottom('1'))


def test_punctuation_and_arrows_mapped():              # ponto, dois-pontos, apóstrofo e as setas das dicas saíam no estilo antigo
    m = letras.CHARS
    assert m['3390e8fa8e7291ce'] == '.' and m['4f9ad6b9e366c682'] == '.'
    assert m['5ef749858b0c5889'] == ':' and m['75cc4f48bee38bac'] == ':'
    assert m['83ccf82caee5e12a'] == '\u2019'
    assert m['0a533baf0b80483e'] == '\u25ba' and m['ce70b68de0f583d4'] == '\u25c4'


def test_arrows_point_the_right_way():                 # a Lilita não tem as setas: triângulos no mesmo estilo das letras
    src = _src(box=(0, 7, 7, 14))
    for ch, left_tall in (('\u25ba', True), ('\u25c4', False)):
        out = letras.render_glyph(ch, src, FONT, (7, 14))
        assert out is not None, ch
        core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
        h = core.sum(0); cols = np.nonzero(h)[0]
        lh, rh = h[cols[:3]].mean(), h[cols[-3:]].mean()
        assert (lh > rh) == left_tall, (ch, lh, rh)
        dark = (out[..., 3] > 128) & (out[..., :3].max(-1) < 90)
        assert dark.sum() > 30, ch                                         # contorno escuro, como as letras


def test_slash_has_letter_weight():                    # a barra da fonte é fina demais ao lado das letras: no meio, o traço
    out = letras.render_glyph('/', _src(box=(0, 4, 7, 14)), FONT, (10, 14))   # claro tem pelo menos 2 colunas
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    ys = np.nonzero(core.any(1))[0]
    row = core[(ys.min() + ys.max()) // 2]
    assert row.sum() >= 2 * 4, row.sum()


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
            x1 = min(16, box[2] + (letras.I_EXTRA if ch == 'I' else 0))           # o I ganha o texel que o mod abre
            cols = np.nonzero((out[..., 3] > 16).any(0))[0]
            assert cols.min() >= box[0] * 4 + 1 and cols.max() < (x1 + 1) * 4, (box, ch, cols.min(), cols.max())
            body = np.nonzero((out[..., 3] > 200).any(0))[0]                       # o contorno usa no máximo meia coluna
            assert body.max() < x1 * 4 + 4, (box, ch, body.max())                  # da sombra da original
            core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)              # e tem miolo claro (não vira mancha)
            assert core.any(), (box, ch)


def test_thin_i_keeps_light_body():                    # I de 3 texels: miolo claro de pelo menos 2 texels (em 1080p o I
    src = _src(box=(0, 7, 3, 14))                      # com contorno grosso virava um risco escuro)
    out = letras.render_glyph('I', src, FONT, (7, 14))
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    widths = [np.ptp(np.nonzero(r)[0]) + 1 for r in core if r.any()]
    assert np.median(widths) >= 2 * 4, np.median(widths)


def test_i_body_as_wide_as_stems():                    # o Night via o I "afinado": com o contorno dentro da caixa de 3
    src = _src(box=(0, 7, 3, 14))                      # texels, o miolo ficava em ~2,3 texels (9 px na 4x) contra 11 a 17
    for ch in ('I', 'Í'):                              # das pernas do N; agora pelo menos 2,75 texels, como as pernas
        out = letras.render_glyph(ch, src, FONT, (7, 14))
        core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
        rows = [r for r in core[-(7 * 4) // 2:] if r.any()]                  # metade de baixo: o corpo, sem o acento
        widths = [np.ptp(np.nonzero(r)[0]) + 1 for r in rows]
        assert np.median(widths) >= 2.75 * 4, (ch, np.median(widths))


def _dark_bands(out, win=6):
    """borda escura opaca em volta do miolo (px da 4x, numa janela de win px colada nele): à esquerda e à direita na
    linha do meio, embaixo na coluna do meio"""
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    dark = (out[..., 3] > 128) & (out[..., :3].max(-1) < 90)
    ys, xs = np.nonzero(core)
    y = int(np.median(ys)); x = int(np.median(xs[ys == y]))
    c = np.nonzero(core[y])[0]; r = np.nonzero(core[:, x])[0]
    return (int(dark[y, max(0, c.min() - win):c.min()].sum()), int(dark[y, c.max() + 1:c.max() + 1 + win].sum()),
            int(dark[r.max() + 1:r.max() + 1 + win, x].sum()))


def _top_border(out):
    """borda escura acima do miolo, na coluna do meio (soma do alfa dos pixels escuros, em px da 4x): lá não há sombra"""
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    ink = out[..., 3] / 255 * (out[..., :3].max(-1) < 120)
    ys, xs = np.nonzero(core)
    y = int(np.median(ys)); x = int(np.median(xs[ys == y]))
    r = np.nonzero(core[:, x])[0]
    return float(ink[max(0, r.min() - 6):r.min(), x].sum())


def test_i_has_outline_and_shadow_like_other_letters():   # o Night viu o I "sem sombra": o contorno pedido de 0,3 texel saía
    i = _dark_bands(letras.render_glyph('I', _src(box=(0, 7, 3, 14)), FONT, (7, 14)))   # com 0,19 (o anel arredonda
    n = _dark_bands(letras.render_glyph('L', _src(box=(0, 7, 10, 14)), FONT, (7, 14)))  # para baixo), 1/3 do das outras
    assert i[0] >= 1, i                                    # contorno dos lados de verdade (0,3 texel)
    assert i[1] >= 3, i                                    # à direita, contorno + sombra escura: 0,75 texel, perto do N
    assert i[2] >= n[2], (i, n)                            # embaixo há espaço: pelo menos a borda das outras letras


def test_i_top_border_like_other_letters():            # em cima e embaixo o I tem o anel das outras letras (0,56 texel), não
    ti = _top_border(letras.render_glyph('I', _src(box=(0, 7, 3, 14)), FONT, (7, 14)))   # o fino dos lados
    tl = _top_border(letras.render_glyph('L', _src(box=(0, 7, 10, 14)), FONT, (7, 14)))
    assert ti >= tl - 0.1, (ti, tl)


@needs_lilita
def test_accented_i_has_outline_and_shadow_like_i():   # Í, Ì, Î e Ï (haste no ramo do acento) com a mesma borda e sombra do I
    i = _dark_bands(letras.render_glyph('I', _src(box=(0, 7, 3, 14)), ACC_FONT, (7, 14)))
    for ch, acc in (('Í', (0, 4)), ('Î', (0, 6)), ('Ì', (0, 4)), ('Ï', (0, 6))):
        b = _dark_bands(letras.render_glyph(ch, _accented(0, acc), ACC_FONT, (7, 14)))
        assert b[1] >= i[1] and b[2] >= i[2], (ch, b, i)


@needs_lilita
def test_thin_i_trim_only_removes_filter_tails(monkeypatch):   # o recorte da coluna do I só tira o rastro do filtro de redução
    monkeypatch.setattr(letras, 'I_EXTRA', 0)                  # (alfa baixo), nunca um pedaço do contorno ou da sombra; vale
    seen = []                                                  # para o I estreito (sem o avanço novo do mod)
    orig = letras._trim_column

    def spy(rgba, c0, c1):
        a = rgba[..., 3]
        seen.append(max(int(a[:, :c0].max(initial=0)), int(a[:, c1:].max(initial=0))))
        return orig(rgba, c0, c1)
    monkeypatch.setattr(letras, '_trim_column', spy)
    for ch, src in (('I', _src(box=(0, 7, 3, 14))), ('Í', _accented(0, (0, 4))), ('Î', _accented(0, (0, 6)))):
        letras.render_glyph(ch, src, ACC_FONT, (7, 14))
    assert len(seen) == 3 and max(seen) <= 25, seen


def test_thin_exclamation_keeps_half_shadow():         # só a família do I ganhou sombra opaca: o ! de 3 texels continua com a
    out = letras.render_glyph('!', _src(box=(0, 7, 3, 14)), FONT, (7, 14))   # sombra a meio-tom das outras letras
    a = out[..., 3]
    core = (a > 200) & (out[..., :3].min(-1) > 150)
    ys, xs = np.nonzero(core); y = int(np.median(ys)); c = np.nonzero(core[y])[0]
    right = a[y, c.max() + 2:c.max() + 6]
    assert right.max() < 180 and right.max() > 60, right


def test_box_at_right_edge_keeps_outline():            # tinta até a última coluna da textura: não há sombra à direita, o
    out = letras.render_glyph('M', _src(box=(6, 7, 16, 14)), FONT, (7, 14))   # contorno da direita tem de caber nela (revisão)
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
    dark = (out[..., 3] > 128) & (out[..., :3].max(-1) < 90)
    assert np.nonzero(dark.any(0))[0].max() > np.nonzero(core.any(0))[0].max()
    assert np.nonzero((out[..., 3] > 200).any(0))[0].max() < round((16 - letras.FIT_MARGIN) * 4)  # o jogo corta em 0,982


# ---- I largo: o mod dá ao I (e ao Í) 2 de avanço a mais na tabela do jogo, como as outras letras têm: 1 texel a mais
# de letra e 1 de folga. A letra nova usa esse texel com o contorno e a sombra das outras (o Night achou o I fino).

def test_i_largo_usa_o_texel_que_o_mod_da():
    assert letras.I_EXTRA == 1
    out = letras.render_glyph('I', _src(box=(0, 7, 3, 14)), FONT, (7, 14))
    body = np.nonzero((out[..., 3] > 200).any(0))[0]
    assert 4 * 4 <= body.max() < 4 * 4 + 4, body.max()                   # contorno até a meia coluna depois do texel novo
    tudo = np.nonzero((out[..., 3] > 16).any(0))[0]
    assert tudo.max() < (4 + 1) * 4, tudo.max()                           # sombra até 1 coluna depois (sobra 1 de folga)


def test_i_largo_tem_miolo_das_pernas_das_outras():
    out = letras.render_glyph('I', _src(box=(0, 7, 3, 14)), FONT, (7, 14))
    core = (out[..., 3] > 200) & (out[..., :3].min(-1) >= 100)            # meia altura do miolo (225): a borda conta
    widths = [np.ptp(np.nonzero(r)[0]) + 1 for r in core if r.any()]
    assert np.median(widths) >= 3 * 4, np.median(widths)                  # 3 texels (o estreito dava 2,6: 11 px)


def test_i_largo_tem_contorno_e_sombra_iguais_aos_das_outras():
    i = _dark_bands(letras.render_glyph('I', _src(box=(0, 7, 3, 14)), FONT, (7, 14)))
    l = _dark_bands(letras.render_glyph('L', _src(box=(0, 7, 10, 14)), FONT, (7, 14)))
    assert i[0] >= l[0] and all(abs(a - b) <= 1 for a, b in zip(i, l)), (i, l)   # o contorno fino de 0,3 acabou
    out = letras.render_glyph('I', _src(box=(0, 7, 3, 14)), FONT, (7, 14))        # e a sombra é a meio-tom das outras
    a = out[..., 3]
    core = (a > 200) & (out[..., :3].min(-1) > 150)
    ys, xs = np.nonzero(core); y = int(np.median(ys)); c = np.nonzero(core[y])[0]
    lado = a[y, c.max() + 1 + 3:c.max() + 1 + 6]                                  # depois do contorno (0,6 = 2,4 px)
    assert 60 < lado.max() < 180, lado


@needs_lilita
def test_i_acentuado_largo_como_o_i():
    def miolo(out):
        core = (out[..., 3] > 200) & (out[..., :3].min(-1) > 150)
        return np.median([np.ptp(np.nonzero(r)[0]) + 1 for r in core[46:54] if r.any()])
    wi = miolo(letras.render_glyph('I', _src(box=(0, 7, 3, 14)), ACC_FONT, (7, 14)))
    for ch, acc in (('Í', (0, 4)), ('Î', (0, 6))):
        out = letras.render_glyph(ch, _accented(0, acc), ACC_FONT, (7, 14))
        assert abs(miolo(out) - wi) <= 2 and miolo(out) >= 11, (ch, miolo(out), wi)
        b, i = _dark_bands(out), _dark_bands(letras.render_glyph('I', _src(box=(0, 7, 3, 14)), ACC_FONT, (7, 14)))
        assert all(abs(x - y) <= 1 for x, y in zip(b, i)), (ch, b, i)


def test_pacote_avisa_o_mod_do_i_largo():
    with tempfile.TemporaryDirectory() as d:
        fl = os.path.join(d, 'hd', 'letras', 'fonte'); os.makedirs(fl)
        for h, c in letras.CHARS.items():                                 # os dois I (conjunto pequeno e grande)
            if c == 'I':
                hud.write_bmp32(os.path.join(fl, h + '.bmp'), _src(box=(0, 7, 3, 14)))
        letras.build_letras_pack(d, FONT, log=lambda *a: None)
        assert open(os.path.join(d, 'hd', 'letras', 'i_largo.txt')).read().strip() == '2'   # avanço a mais


def test_pacote_sem_os_dois_i_nao_avisa_e_limpa_o_aviso_velho(monkeypatch):
    with tempfile.TemporaryDirectory() as d:
        fl = os.path.join(d, 'hd', 'letras', 'fonte'); os.makedirs(fl)
        h_ii = next(h for h, c in letras.CHARS.items() if c == 'Í')
        hud.write_bmp32(os.path.join(fl, h_ii + '.bmp'), _src(box=(0, 2, 4, 14)))
        marca = os.path.join(d, 'hd', 'letras', 'i_largo.txt')
        open(marca, 'w').write('2\n')                                      # de um pacote anterior
        letras.build_letras_pack(d, FONT, log=lambda *a: None)
        assert not os.path.exists(marca)                                     # sem os dois I, o mod não alarga nada
        for h, c in letras.CHARS.items():
            if c == 'I':
                hud.write_bmp32(os.path.join(fl, h + '.bmp'), _src(box=(0, 7, 3, 14)))
        monkeypatch.setattr(letras, 'I_EXTRA', 0)
        open(marca, 'w').write('2\n')
        letras.build_letras_pack(d, FONT, log=lambda *a: None)
        assert not os.path.exists(marca)                                     # I estreito: avanço original


def test_codigos_do_mod_cobrem_a_familia_do_i():                          # o mod alarga o avanço destes caracteres (Latin-1);
    c = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'src', 'glyph_adv.c')).read()   # cada letra
    linha = next(l for l in c.splitlines() if 'I_CHARS[' in l and '=' in l)                                         # alargada
    cods = set()                                                                                                     # aqui
    for t in linha.split('{')[1].split('}')[0].split(','):                                                           # precisa
        t = t.strip()
        cods.add(ord(t[1]) if t.startswith("'") else int(t, 16))
    assert {ord('I'), ord('i'), ord('Í'), ord('í'), ord('ì'), ord('î'), ord('ï')} <= cods, sorted(cods)   # ì î ï: as
                                                                       # texturas de Ì Î Ï do pacote são desenhadas por eles
