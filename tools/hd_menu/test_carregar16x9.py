"""Testes da tela de carregar em 16:9 (carregar16x9.py): python -m pytest tools/hd_menu"""
import numpy as np
import cv2

import carregar16x9 as c
from test_menu16x9 import _rings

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
