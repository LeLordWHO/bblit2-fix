"""Testes da tela de Configuração 16:9 (config16x9.py): python -m pytest tools/hd_menu"""
import os
import numpy as np
import cv2
import pytest
from PIL import Image

import config16x9 as c
from test_menu16x9 import _rings, FONT, needs_font

TITLE_INK = (40, 230, 240)          # cor do título sintético: nada parecido no título redesenhado nem nos anéis


def test_names_are_the_games():
    assert [i[0] for i in c.CONFIG['items']] == ['Controles', 'Vídeo', 'Som', 'Voltar']


def test_boxes_inside_and_labels_below_icons():
    W, H = c.CONFIG['ref']
    boxes = [c.CONFIG['title']['box']] + [b for it in c.CONFIG['items'] for b in it[2:]]
    for x0, y0, x1, y1 in boxes:
        assert 0 <= x0 < x1 <= W and 0 <= y0 < y1 <= H
    for _, _, ib, lb in c.CONFIG['items']:
        assert lb[1] >= ib[3] - 4                                  # o nome embaixo do ícone


def _synthetic_art(tmp_path):
    img = _rings(w=1344, h=756, cx=672.0, cy=430.0, period=110.0)
    for _, _, ib, lb in c.CONFIG['items']:
        cx, cy, r = (ib[0] + ib[2]) // 2, (ib[1] + ib[3]) // 2, min(ib[2] - ib[0], ib[3] - ib[1]) // 2 - 6
        cv2.circle(img, (cx, cy), r, (230, 180, 40), -1); cv2.circle(img, (cx, cy), r, (20, 15, 10), 4)
        cv2.putText(img, 'Xxx', (lb[0] + 8, lb[3] - 12), cv2.FONT_HERSHEY_DUPLEX, 1.1, (250, 150, 40), 3, cv2.LINE_AA)
    x0, y0, x1, y1 = c.CONFIG['title']['box']
    cv2.putText(img, 'Configur', (x0 + 20, y1 - 35), cv2.FONT_HERSHEY_DUPLEX, 2.2, TITLE_INK, 6, cv2.LINE_AA)
    p = os.path.join(str(tmp_path), 'arte.png')
    Image.fromarray(img).save(p)
    return p


@needs_font
def test_build_on_synthetic_art(tmp_path):
    out = c.build_config16x9(_synthetic_art(tmp_path), str(tmp_path), FONT, log=lambda *a: None)
    fundo = np.asarray(Image.open(os.path.join(out, 'fundo.bmp')).convert('RGB')).astype(int)
    assert fundo.shape[:2] == (1512, 2688)                         # ampliado 2x
    lay = open(os.path.join(out, 'layout.ini'), 'rb').read().decode('latin-1')
    assert 'w=2688' in lay and lay.count('[item') == 4 and 'nome=V\xeddeo' in lay
    x0, y0, x1, y1 = [2 * v for v in c.CONFIG['title']['box']]
    t = fundo[y0:y1, x0:x1]
    ink = (np.abs(t - np.array(TITLE_INK)).max(2) < 40)
    assert ink.sum() == 0                                          # o título da arte saiu
    gold = (t[..., 0] > 200) & (t[..., 1] > 150) & (t[..., 2] < 120)
    assert gold.sum() > 2000                                       # e o novo, em Lilita One, está lá
