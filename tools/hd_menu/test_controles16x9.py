"""Testes da tela de Controles 16:9 (controles16x9.py): python -m pytest tools/hd_menu"""
import os
import numpy as np
import cv2
from PIL import Image

import controles16x9 as c
from test_menu16x9 import _rings, FONT, needs_font

INK = (255, 60, 200)                # tinta dos textos sintéticos (vermelho > azul, como os textos da arte)
GOLD = (236, 180, 96)
PANEL = (28, 38, 92)


def _art(tmp_path):
    """arte sintética: anéis, o painel em degrau escuro com moldura dourada, textos em INK nas caixas do CTL,
    caixinhas douradas e o joystick"""
    img = _rings(w=1344, h=756, cx=672.0, cy=430.0, period=110.0)
    m = np.zeros(img.shape[:2], np.uint8)
    for x0, y0, x1, y1 in c.CTL['painel']:
        cv2.rectangle(m, (x0, y0), (x1 - 1, y1 - 1), 1, -1)
    edge = (m - cv2.erode(m, np.ones((7, 7), np.uint8))).astype(bool)
    img[m.astype(bool)] = PANEL
    img[edge] = GOLD
    j = c.CTL['joystick']
    cv2.circle(img, ((j[0] + j[2]) // 2, (j[1] + j[3]) // 2), 50, (220, 40, 40), -1)
    t = c.CTL['titulo']['box']
    cv2.putText(img, 'XXXXXXX', (t[0] + 10, t[3] - 10), cv2.FONT_HERSHEY_DUPLEX, 1.6, INK, 5, cv2.LINE_AA)
    for r in c.CTL['rotulos']:
        b = r['box']; cv2.putText(img, 'Xxxxxx xxxxx', (b[0] + 4, b[3] - 8), cv2.FONT_HERSHEY_DUPLEX, 0.9, INK, 3, cv2.LINE_AA)
    for o in c.CTL['opcoes']:
        q = o['caixa']; cv2.rectangle(img, (q[0] + 4, q[1] + 4), (q[2] - 4, q[3] - 4), GOLD, 2)
        b = o['texto']; cv2.putText(img, 'Xxxxxx', (b[0] + 4, b[3] - 8), cv2.FONT_HERSHEY_DUPLEX, 0.9, INK, 3, cv2.LINE_AA)
    L = c.CTL['linhas']
    for s in range(13):
        cy = int(round(L['y0'] + s * L['passo']))
        cv2.putText(img, 'Xxxxxxx', (L['nome_x'] + 2, cy + 10), cv2.FONT_HERSHEY_DUPLEX, 0.9, INK, 3, cv2.LINE_AA)
        cv2.putText(img, 'XX', (L['tecla_fim'] - 40, cy + 10), cv2.FONT_HERSHEY_DUPLEX, 0.9, INK, 3, cv2.LINE_AA)
    v = c.CTL['voltar']
    ib = v['icone']; cv2.circle(img, ((ib[0] + ib[2]) // 2, (ib[1] + ib[3]) // 2), 35, (245, 245, 245), -1)
    lb = v['rotulo']; cv2.putText(img, 'Xxxx', (lb[0] + 6, lb[3] - 8), cv2.FONT_HERSHEY_DUPLEX, 0.9, INK, 3, cv2.LINE_AA)
    p = os.path.join(str(tmp_path), 'controles.png')
    Image.fromarray(img).save(p)
    return img, p


def _ink(a):
    return (np.abs(a.astype(int) - np.array(INK)).max(-1) < 40).sum()


def _build(tmp_path):
    _, p = _art(tmp_path)
    return c.build_controles16x9(p, str(tmp_path), FONT, log=lambda *a: None)


@needs_font
def test_build_on_synthetic_art(tmp_path):
    out = _build(tmp_path)
    fundo = np.asarray(Image.open(os.path.join(out, 'fundo.bmp')).convert('RGB'))
    assert fundo.shape[:2] == (1512, 2688)
    lay = open(os.path.join(out, 'layout.ini'), 'rb').read().decode('latin-1')
    for sec in ('[fundo]', '[linhas]', '[acao12]', '[rotulo1]', '[opcao3]', '[aviso]', '[voltar]'):
        assert sec in lay
    assert 'nome=Ponta dos p\xe9s / Careta' in lay and 'nome=Jogador configurar:' in lay and 'nome=Joystick' in lay
    boxes = [c.CTL['titulo']['box'], c.CTL['voltar']['rotulo']] + [r['box'] for r in c.CTL['rotulos']] + \
            [o['texto'] for o in c.CTL['opcoes']] + [c.CTL['linhas']['area']]
    for x0, y0, x1, y1 in boxes:
        assert _ink(fundo[2 * y0:2 * y1, 2 * x0:2 * x1]) == 0          # os textos da arte saíram
    x0, y0, x1, y1 = c.CTL['painel'][0]
    px = fundo[2 * (y0 + y1) // 2, 2 * x0 + 4].astype(int)               # a moldura dourada ficou
    assert px[0] > 180 and px[0] - px[2] > 60
    for k in range(13):
        for suf in ('', '_hl'):
            assert os.path.exists(os.path.join(out, 'acao%02d%s.bmp' % (k, suf)))
    for f in ('caixa.bmp', 'caixa_on.bmp', 'faixa.bmp', 'faixa_dourada.bmp', 'opcao3_off.bmp', 'opcao0_on.bmp',
              'rotulo0.bmp', 'icone.bmp', 'rotulo_hl.bmp'):
        assert os.path.exists(os.path.join(out, f))


@needs_font
def test_previa_joystick_starts_at_the_top(tmp_path):
    out = _build(tmp_path)
    fundo = np.asarray(Image.open(os.path.join(out, 'fundo.bmp')).convert('RGB')).astype(int)
    keys = ['B%d' % (k + 1) for k in range(9)]
    img = c.previa(out, keys, 6, font_path=FONT).astype(int)
    lay = c.read_layout(out)
    L = lay['linhas']
    y, p, h = int(L['y']), int(L['passo']), int(L['faixa'].split(',')[2])
    x0, x1 = int(L['tecla_x0']), int(L['tecla_fim'])

    def keyband(s):
        cy = y + s * p
        return np.abs(img[cy - h // 2:cy + h // 2, x0:x1] - fundo[cy - h // 2:cy + h // 2, x0:x1]).max()
    assert keyband(0) > 100                                               # a 1ª tecla do joystick na 1ª vaga
    assert keyband(8) > 100
    for s in range(9, 13):
        assert keyband(s) < 8                                             # vagas de baixo vazias


@needs_font
def test_previa_waiting(tmp_path):
    out = _build(tmp_path)
    keys = ['K'] * 13
    calm = c.previa(out, keys, 2, font_path=FONT).astype(int)
    img = c.previa(out, keys, 2, waiting=4, warn='Configure uma tecla ou clique em Voltar para cancelar!',
                   font_path=FONT).astype(int)
    lay = c.read_layout(out)
    L = lay['linhas']
    y, p, h = int(L['y']), int(L['passo']), int(L['faixa'].split(',')[2])
    cy = y + 4 * p
    patch = img[cy - h // 2 + 4:cy + h // 2 - 4, 1500:1600]                # meio da faixa, sem letras
    base = calm[cy - h // 2 + 4:cy + h // 2 - 4, 1500:1600]
    d = (patch - base).mean((0, 1))
    assert d[0] > 25 and d[0] > d[2] + 15                                  # a faixa dourada na vaga 4
    for s in (3, 5):                                                       # as outras vagas não mudam
        cs = y + s * p
        assert np.abs(img[cs - p // 2 + 2:cs + p // 2 - 2] - calm[cs - p // 2 + 2:cs + p // 2 - 2]).max() == 0
    A = lay['aviso']
    ax, ay = [int(v) for v in A['centro'].split(',')]
    assert np.abs(img[ay - 10:ay + 10, ax - 200:ax + 200] - calm[ay - 10:ay + 10, ax - 200:ax + 200]).max() > 100   # o aviso
