"""Testes da tela de Som 16:9 (som16x9.py): python -m pytest tools/hd_menu"""
import os
import numpy as np
import cv2
from PIL import Image

import som16x9 as s
from test_menu16x9 import _rings, FONT, needs_font

INK = (255, 60, 200)                # tinta dos textos sintéticos: vermelho > azul, como os textos da arte; nada parecido no que o script desenha
GOLD = (240, 180, 50)
DARK = (20, 14, 14)


def _bar(img, box, frac):
    """cápsula de contorno escuro, dourada até frac do comprimento e preta depois (como as barras da arte)"""
    x0, y0, x1, y1 = box
    h = y1 - y0
    r = h // 2
    m = np.zeros(img.shape[:2], np.uint8)
    cv2.rectangle(m, (x0 + r, y0), (x1 - r, y1 - 1), 1, -1)
    cv2.circle(m, (x0 + r, y0 + r), r, 1, -1); cv2.circle(m, (x1 - r - 1, y0 + r), r, 1, -1)
    inner = cv2.erode(m, np.ones((5, 5), np.uint8)).astype(bool)
    img[m.astype(bool)] = (60, 40, 20)
    cut = int(x0 + frac * (x1 - x0))
    fill = inner.copy(); fill[:, cut:] = False
    img[inner] = DARK
    img[fill] = GOLD


def _art(tmp_path):
    img = _rings(w=1344, h=756, cx=672.0, cy=430.0, period=110.0)
    x0, y0, x1, y1 = s.SOM['painel']
    img[y0:y1, x0:x1] = (25, 40, 90)
    _bar(img, s.SOM['barras'][0]['barra'], 0.66)
    _bar(img, s.SOM['barras'][1]['barra'], 0.86)
    for b in s.SOM['barras']:
        k = b['puxador']; img[k[1]:k[3], k[0]:k[2]] = (250, 210, 120)
        for key in ('menos', 'mais'):
            q = b[key]; img[q[1] + 6:q[3] - 6, q[0] + 2:q[2] - 2] = GOLD
        lb = b['rotulo']
        cv2.putText(img, 'Xxxxx', (lb[0] + 6, lb[3] - 8), cv2.FONT_HERSHEY_DUPLEX, 1.0, INK, 3, cv2.LINE_AA)
    t = s.SOM['titulo']['box']
    cv2.putText(img, 'XYZ', (t[0] + 20, t[3] - 15), cv2.FONT_HERSHEY_DUPLEX, 2.0, INK, 6, cv2.LINE_AA)
    v = s.SOM['voltar']
    ib = v['icone']; cv2.circle(img, ((ib[0] + ib[2]) // 2, (ib[1] + ib[3]) // 2), 35, (245, 245, 245), -1)
    lb = v['rotulo']; cv2.putText(img, 'Xxxx', (lb[0] + 6, lb[3] - 10), cv2.FONT_HERSHEY_DUPLEX, 1.0, INK, 3, cv2.LINE_AA)
    p = os.path.join(str(tmp_path), 'som.png')
    Image.fromarray(img).save(p)
    return img, p


def test_strips_have_the_full_length(tmp_path):
    img, _ = _art(tmp_path)
    full, empty = s.SOM['barras'][1]['barra'], s.SOM['barras'][0]['barra']
    cheia, vazia = s.bar_strips(img, full, empty, cap=18)
    w, h = full[2] - full[0], full[3] - full[1]
    assert cheia.shape[:2] == (h, w) and vazia.shape[:2] == (h, w)
    mid = cheia[h // 2, w // 2].astype(int)
    assert mid[0] > 200 and mid[2] < 120 and mid[3] == 255                  # miolo dourado, opaco
    end = vazia[h // 2, w - 30].astype(int)
    assert end[:3].max() < 60 and end[3] == 255                            # perto do fim: vazio escuro
    assert cheia[0, 0, 3] == 0 and vazia[h - 1, w - 1, 3] == 0              # cantos fora da cápsula


@needs_font
def test_build_on_synthetic_art(tmp_path):
    _, p = _art(tmp_path)
    out = s.build_som16x9(p, str(tmp_path), FONT, log=lambda *a: None)
    fundo = np.asarray(Image.open(os.path.join(out, 'fundo.bmp')).convert('RGB')).astype(int)
    assert fundo.shape[:2] == (1512, 2688)
    lay = open(os.path.join(out, 'layout.ini'), 'rb').read().decode('latin-1')
    assert '[barra0]' in lay and '[barra1]' in lay and '[voltar]' in lay and 'nome=M\xfasica' in lay
    for f in ('cheia.bmp', 'puxador.bmp', 'puxador_hl.bmp', 'menos.bmp', 'mais_hl.bmp', 'icone.bmp', 'rotulo_hl.bmp'):
        assert os.path.exists(os.path.join(out, f))
    boxes = [s.SOM['titulo']['box']] + [b['rotulo'] for b in s.SOM['barras']]
    for x0, y0, x1, y1 in boxes:
        t = fundo[2 * y0:2 * y1, 2 * x0:2 * x1]
        assert (np.abs(t - np.array(INK)).max(2) < 40).sum() == 0           # os textos da imagem saíram
    x0, y0, x1, y1 = [2 * v for v in s.SOM['barras'][0]['barra']]
    row = fundo[(y0 + y1) // 2, x0 + 40:x1 - 40]
    gold = (row[:, 0] > 200) & (row[:, 1] > 140) & (row[:, 2] < 120)
    assert gold.sum() == 0                                                  # a barra vazia no lugar da cheia


@needs_font
def test_knob_hides_the_strip_ends(tmp_path):
    """volume 0 e 1: o puxador cobre o que sobra da faixa cheia (ou vazia) na ponta; nada de ouro com o volume em 0"""
    _, p = _art(tmp_path)
    out = s.build_som16x9(p, str(tmp_path), FONT, log=lambda *a: None)
    sec, lay = None, {}
    for ln in open(os.path.join(out, 'layout.ini'), encoding='latin-1'):
        ln = ln.strip()
        if ln.startswith('['):
            sec = ln[1:-1]; lay[sec] = {}
        elif '=' in ln and sec:
            k, v = ln.split('=', 1); lay[sec][k] = v
    from hud import read_bmp32
    kw = read_bmp32(os.path.join(out, 'puxador.bmp')).shape[1]
    cw = read_bmp32(os.path.join(out, 'cheia.bmp')).shape[1]
    for k in (0, 1):
        b = lay['barra%d' % k]
        x0, x1, sx = int(b['inicio']), int(b['fim']), int(b['faixa'].split(',')[0])
        assert x0 - sx <= kw // 2                     # volume 0: a faixa cheia vai até o centro do puxador
        assert sx + cw - x1 <= kw // 2                # volume 1: a ponta vazia, do centro do puxador ao fim
