"""Testes da tela de carregar em 16:9 (carregar16x9.py): python -m pytest tools/hd_menu"""
import os
import struct
import numpy as np
import cv2
from PIL import Image

import carregar16x9 as c
from test_menu16x9 import _rings, FONT, needs_font

PANEL = (60, 40, 420, 230)


def _area(b):
    return (b[2] - b[0]) * (b[3] - b[1])


def _panel_scene():
    """anéis com um painel de vidro escuro (60%) por cima; nele, a faixa dourada e duas linhas de texto"""
    glass = _rings().astype(np.float32)
    x0, y0, x1, y1 = PANEL
    glass[y0:y1, x0:x1] = glass[y0:y1, x0:x1] * 0.4 + np.array([10, 20, 50]) * 0.6
    clean = glass.astype(np.uint8)
    img = clean.astype(np.float32)
    img[78:102, 90:330] = img[78:102, 90:330] * 0.5 + np.array([225, 170, 70]) * 0.5
    img = img.astype(np.uint8)
    cv2.putText(img, 'granwich, 0%', (100, 97), cv2.FONT_HERSHEY_DUPLEX, 0.7, (250, 205, 90), 2, cv2.LINE_AA)
    cv2.putText(img, 'granwich, 0%', (100, 127), cv2.FONT_HERSHEY_DUPLEX, 0.7, (255, 255, 255), 2, cv2.LINE_AA)
    return img, clean


def test_panel_content_mask_takes_text_and_bar_not_glass():
    img, clean = _panel_scene()
    m = c.panel_content_mask(img, PANEL)
    changed = np.abs(img.astype(int) - clean.astype(int)).max(2) > 12
    assert (changed & ~m).sum() <= 0.01 * changed.sum()
    assert m.sum() < 0.25 * _area(PANEL)                      # o vidro fica


ROWS = (85, 70, 340, 135)


def test_clean_panel_rebuilds_the_glass_rings():
    """dentro do painel, o vidro volta com os anéis escurecidos (a faixa dourada larga não espalha cor)"""
    img, clean = _panel_scene()
    out = c.clean_panel(img, PANEL, [ROWS], (250.0, 140.0))
    x0, y0, x1, y1 = ROWS
    reg = np.zeros(img.shape[:2], bool); reg[y0:y1, x0:x1] = True
    assert np.abs(out[reg].astype(int) - clean[reg].astype(int)).mean() < 6
    px0, py0, px1, py1 = PANEL
    outside = np.ones(img.shape[:2], bool); outside[py0:py1, px0:px1] = False
    assert (out[outside] == img[outside]).all()                  # fora do painel nada muda


def test_upscale2_shape_and_range():
    up = c.upscale2(np.full((10, 12, 3), 128, np.uint8), None)
    assert up.shape == (20, 24, 3) and abs(int(up.mean()) - 128) <= 1


def test_border_redraw_is_crisp():
    img = np.zeros((200, 300, 3), np.uint8)
    out = c.redraw_panel_border(img, (20, 20, 280, 180), (150, 170, 200), 12, 3)
    assert out[100, 21].max() >= 140 and out[100, 30].max() == 0   # linha fina na borda, miolo intacto
    assert out[20, 20].max() < 60                                   # canto arredondado: o vértice fica de fora


# ---------------------------------------------------------------- pacote
def _synthetic_ref(tmp_path):
    """imagem 1344x756 com o layout da referência: anéis, painel de vidro, título, linhas, setas e botões"""
    img = _rings(w=1344, h=756, cx=668.0, cy=396.0, period=120.0).astype(np.float32)
    x0, y0, x1, y1 = c.BOXES['painel']
    img[y0:y1, x0:x1] = img[y0:y1, x0:x1] * 0.4 + np.array([10, 20, 50]) * 0.6
    img = img.astype(np.uint8)
    cv2.rectangle(img, (x0, y0), (x1, y1), (150, 170, 200), 3)
    cv2.putText(img, 'Selecione o jogo', (360, 100), cv2.FONT_HERSHEY_DUPLEX, 1.2, (245, 235, 210), 3, cv2.LINE_AA)
    cv2.putText(img, 'granwich, 0%', (372, 210), cv2.FONT_HERSHEY_DUPLEX, 1.0, (250, 205, 90), 2, cv2.LINE_AA)
    cv2.putText(img, 'granwich, 0%', (372, 255), cv2.FONT_HERSHEY_DUPLEX, 1.0, (255, 255, 255), 2, cv2.LINE_AA)
    for k, col in (('seta_cima', (245, 235, 210)), ('seta_baixo', (245, 235, 210))):
        a0, b0, a1, b1 = c.BOXES[k]
        cv2.fillPoly(img, [np.array([[a0 + 6, b1 - 6], [a1 - 6, b1 - 6], [(a0 + a1) // 2, b0 + 6]])], col)
    for k, col in (('icone_voltar', (240, 240, 240)), ('icone_suprimir', (200, 60, 60)), ('icone_carregar', (230, 180, 40)),
                   ('cenoura', (240, 140, 30))):
        a0, b0, a1, b1 = c.BOXES[k]
        cx, cy, r = (a0 + a1) // 2, (b0 + b1) // 2, min(a1 - a0, b1 - b0) // 2 - 8
        cv2.circle(img, (cx, cy), r, col, -1); cv2.circle(img, (cx, cy), r, (20, 15, 10), 3)
    for k, col in (('rotulo_voltar', (250, 150, 40)), ('rotulo_suprimir', (90, 215, 245)), ('rotulo_carregar', (250, 150, 40))):
        a0, b0, a1, b1 = c.BOXES[k]
        cv2.putText(img, 'Xxxx', (a0 + 10, b1 - 10), cv2.FONT_HERSHEY_DUPLEX, 1.0, col, 3, cv2.LINE_AA)
    p = os.path.join(str(tmp_path), 'ref.png')
    Image.fromarray(img).save(p)
    return p


def _read_ini(path):
    out, sec = {}, None
    for line in open(path, encoding='latin-1'):
        line = line.split(';')[0].strip()
        if not line:
            continue
        if line.startswith('['):
            sec = line[1:-1]; out[sec] = {}
            continue
        k, v = line.split('=', 1)
        vals = v.split(',')
        try:
            out[sec][k] = int(vals[0]) if len(vals) == 1 else tuple(int(x) for x in vals)
        except ValueError:
            out[sec][k] = v
    return out


def _read_bmp32(path):
    b = open(path, 'rb').read()
    off = struct.unpack_from('<I', b, 10)[0]; w, h = struct.unpack_from('<ii', b, 18)
    a = np.frombuffer(b, np.uint8, offset=off, count=w * abs(h) * 4).reshape(abs(h), w, 4)
    return (a[::-1] if h > 0 else a)[..., [2, 1, 0, 3]]


@needs_font
def test_layout_has_every_key_and_rows_fit_the_panel(tmp_path):
    out = c.build_carregar16x9(_synthetic_ref(tmp_path), str(tmp_path), FONT, log=lambda *a: None)
    L = _read_ini(os.path.join(out, 'layout.ini'))
    assert (L['fundo']['w'], L['fundo']['h']) == (2688, 1512)
    x0, y0, x1, y1 = L['painel']['ret']
    assert x0 < L['linhas']['x'] < L['linhas']['fim'] < L['linhas']['cenoura'][0] < x1
    assert y0 < L['linhas']['y'] - L['linhas']['passo'] // 2
    assert L['linhas']['y'] + (L['linhas']['n'] - 0.5) * L['linhas']['passo'] <= y1
    assert L['linhas']['n'] == c.LIST_ROWS == 10           # as linhas que a lista do jogo mostra (222 px / 22)
    assert [L['botao%d' % k]['nome'] for k in range(3)] == ['Voltar', 'Suprimir', 'Carregar']
    assert 'rotulo_off' in L['botao1']


@needs_font
def test_sprites_are_premultiplied(tmp_path):
    out = c.build_carregar16x9(_synthetic_ref(tmp_path), str(tmp_path), FONT, log=lambda *a: None)
    for n in ('faixa', 'cenoura', 'seta_cima', 'seta_baixo_off', 'titulo', 'rotulo_1_off', 'icone_2', 'brilho_0'):
        a = _read_bmp32(os.path.join(out, n + '.bmp'))
        assert a[..., 3].max() > 0
        assert (a[..., :3].astype(int) <= a[..., 3:4].astype(int) + 1).all()
