"""Testes do menu principal 16:9 (menu16x9.py): python -m pytest tools/hd_menu"""
import os
import numpy as np
import cv2
import pytest

import menu16x9 as m

FONT = os.environ.get('BBLIT2_FONT', '/tmp/fonts/LilitaOne-Regular.ttf')
needs_font = pytest.mark.skipif(not os.path.exists(FONT), reason='Lilita One não encontrada')


def _rings(w=480, h=270, cx=250.0, cy=140.0, period=90.0):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    r = np.hypot(x - cx, y - cy)
    v = (np.sin(r / period * 2 * np.pi) * 0.5 + 0.5)
    img = np.zeros((h, w, 3), np.uint8)
    img[..., 0] = (40 + 30 * v).astype(np.uint8)
    img[..., 1] = (90 + 60 * v).astype(np.uint8)
    img[..., 2] = (160 + 80 * v).astype(np.uint8)
    return img


def test_ring_center_found():
    img = _rings()
    cx, cy = m.ring_center(img, np.zeros(img.shape[:2], bool), step=20, fine=2)
    assert abs(cx - 250) <= 4 and abs(cy - 140) <= 4


def test_polar_fill_restores_rings_under_a_label():
    img = _rings()
    dirty = img.copy()
    dirty[200:230, 60:200] = (230, 120, 20)                  # "rótulo" laranja por cima dos anéis
    target = np.zeros(img.shape[:2], bool); target[195:235, 55:205] = True
    out = m.polar_fill(dirty, target, ~target, (250.0, 140.0))
    err = np.abs(out[target].astype(int) - img[target].astype(int)).mean()
    assert err < 6, err
    assert (out[~target] == dirty[~target]).all()            # fora da área nada muda


def test_outline_sprite_keeps_the_icon_drops_the_glow():
    img = _rings()
    cv2.circle(img, (120, 120), 30, (250, 230, 120), -1)      # brilho amarelo em volta
    cv2.circle(img, (120, 120), 20, (200, 200, 200), -1)      # ícone cinza
    cv2.circle(img, (120, 120), 20, (10, 10, 10), 2)          # contorno escuro
    a = m.outline_sprite(img, (70, 70, 170, 170))
    assert a[50, 50] > 0.9                                    # centro do ícone
    assert a[50, 50 + 26] < 0.1                               # no brilho, fora do contorno
    assert a[5, 5] < 0.1


@needs_font
def test_label_keeps_accents_and_cedilla_inside():
    lbl, cap_top = m.render_label('CONFIGURAÇÃO', 60, FONT)
    a = lbl[..., 3]
    rows = np.nonzero((a > 8).any(1))[0]
    cols = np.nonzero((a > 8).any(0))[0]
    assert rows.min() > 0 and rows.max() < a.shape[0] - 1     # nada encosta na borda: til e cedilha inteiros
    assert cols.min() > 0 and cols.max() < a.shape[1] - 1
    assert cap_top > rows.min() + 5                           # há tinta acima das maiúsculas (o til do Ã)


@needs_font
def test_label_word_gap_is_visible():
    lbl, _ = m.render_label('1 JOGADOR', 60, FONT)
    a = lbl[..., 3]
    fill = (lbl[..., :3].max(2) > 150) & (a > 200)            # miolo claro das letras
    cols = fill.any(0)
    gaps, run = [], 0
    for c in cols[np.argmax(cols):]:
        if not c:
            run += 1
        elif run:
            gaps.append(run); run = 0
    assert gaps and max(gaps) >= 0.25 * 60                    # o espaço entre "1" e "JOGADOR" aparece


@needs_font
def test_label_fits_max_width():
    lbl, _ = m.render_label('CARREGAR JOGO', 80, FONT, max_w=300)
    a = lbl[..., 3]
    cols = np.nonzero((a > 128).any(0))[0]
    assert cols.max() - cols.min() <= 300 + 2 * 0.11 * 80 + 8   # largura do texto + contorno


def test_premul_and_glow():
    a = np.zeros((10, 10), np.float32); a[3:7, 3:7] = 1
    g, pad = m.glow_sprite(a, grow=2, blur=2)
    assert g.shape[0] == 10 + 2 * pad and g[..., 3].max() > 100
    assert (g[..., :3].astype(int) <= g[..., 3:4].astype(int) + 1).all()   # cor pré-multiplicada
