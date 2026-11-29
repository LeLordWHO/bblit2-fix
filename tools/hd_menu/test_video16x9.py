"""Testes da tela de Vídeo 16:9 (video16x9.py): python -m pytest tools/hd_menu"""
import os
import numpy as np
import cv2
from PIL import Image

import video16x9 as v
from hud import read_bmp32
from controles16x9 import read_layout, _ints
from test_menu16x9 import _rings, FONT, needs_font

INK = (255, 60, 200)                # tinta dos textos sintéticos (vermelho > azul, como os textos da arte)
GOLD = (240, 180, 50)
DARK = (20, 14, 14)


def _bar(img, box, frac):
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


def _text_boxes():
    """caixas (na referência) onde a arte sintética tem texto: nomes das colunas e das linhas"""
    out = [c['box'] for c in v.VID['cabecalhos']]
    for col in (v.VID['res'], v.VID['opcoes']):
        for top in col['topo']:
            out.append((col['texto_x'], top, col['texto_x'] + 140, top + 30))
    return out


def _art(tmp_path):
    img = _rings(w=1344, h=756, cx=672.0, cy=420.0, period=110.0)
    x0, y0, x1, y1 = v.VID['painel']
    img[y0:y1, x0:x1] = (25, 40, 90)
    cv2.rectangle(img, (x0, y0), (x1 - 1, y1 - 1), GOLD, 3)           # moldura dourada (passa atrás da mão)
    tv = v.VID['tv']; img[tv[1] + 20:tv[3] - 20, tv[0] + 20:tv[2] - 20] = (190, 190, 200)
    for b in _text_boxes():
        cv2.putText(img, 'Xxxx', (b[0] + 4, b[1] + 28), cv2.FONT_HERSHEY_DUPLEX, 0.9, INK, 3, cv2.LINE_AA)
    for col in (v.VID['res'], v.VID['opcoes']):
        for qx, qy in col['quadrado']:
            cv2.rectangle(img, (qx, qy), (qx + 24, qy + 24), (240, 150, 60), 3)
    qx, qy = v.VID['res']['quadrado'][v.VID['caixa_marcada']]               # a marcada da arte: cheia de creme
    img[qy + 3:qy + 22, qx + 3:qx + 22] = (250, 240, 200)
    B = v.VID['barra']
    _bar(img, B['barra'], 0.7)
    k = B['puxador']; img[k[1]:k[3], k[0]:k[2]] = (250, 210, 120)
    for key in ('menos', 'mais'):
        q = B[key]; img[q[1] + 8:q[3] - 8, q[0] + 4:q[2] - 4] = GOLD
    V = v.VID['voltar']
    ib = V['icone']; cv2.circle(img, ((ib[0] + ib[2]) // 2 + 8, (ib[1] + ib[3]) // 2), 32, (245, 245, 245), -1)
    lb = V['rotulo']; cv2.putText(img, 'Xxxx', (lb[0] + 8, lb[3] - 12), cv2.FONT_HERSHEY_DUPLEX, 1.0, INK, 3, cv2.LINE_AA)
    t = v.VID['titulo']['box']
    cv2.putText(img, 'XYZ', (t[0] + 20, t[3] - 20), cv2.FONT_HERSHEY_DUPLEX, 2.0, INK, 6, cv2.LINE_AA)
    p = os.path.join(str(tmp_path), 'video.png')
    Image.fromarray(img).save(p)
    return img, p


@needs_font
def test_build_on_synthetic_art(tmp_path):
    _, p = _art(tmp_path)
    out = v.build_video16x9(p, str(tmp_path), FONT, log=lambda *a: None)
    fundo = np.asarray(Image.open(os.path.join(out, 'fundo.bmp')).convert('RGB')).astype(int)
    assert fundo.shape[:2] == (1512, 2688)
    for x0, y0, x1, y1 in _text_boxes() + [v.VID['titulo']['box'], v.VID['voltar']['rotulo']]:
        t = fundo[2 * y0:2 * y1, 2 * x0:2 * x1]
        assert (np.abs(t - np.array(INK)).max(2) < 40).sum() == 0           # os textos da imagem saíram
    lay = read_layout(out)
    for sec in ['res%d' % i for i in range(6)] + ['opcao%d' % i for i in range(5)] + ['glifos', 'barra', 'voltar']:
        assert sec in lay, sec
    assert lay['res4']['nome'] == '1024 X 768' and 'nome' not in lay['res5'] and lay['opcao3']['nome'] == 'Médio'
    for f in ('caixa.bmp', 'caixa_on.bmp', 'faixa.bmp', 'opcao0.bmp', 'opcao4_on.bmp', 'glifos.bmp', 'glifos_cor.bmp',
              'glifos_on.bmp', 'glifos_off_cor.bmp', 'cheia.bmp', 'puxador_hl.bmp', 'menos_hl.bmp', 'mais_hl.bmp',
              'icone.bmp', 'brilho.bmp', 'rotulo.bmp', 'rotulo_hl.bmp'):
        assert os.path.exists(os.path.join(out, f)), f


@needs_font
def test_boxes_and_bar_leave_the_background(tmp_path):
    _, p = _art(tmp_path)
    out = v.build_video16x9(p, str(tmp_path), FONT, log=lambda *a: None)
    fundo = np.asarray(Image.open(os.path.join(out, 'fundo.bmp')).convert('RGB')).astype(int)
    for col in (v.VID['res'], v.VID['opcoes']):
        for qx, qy in col['quadrado']:
            q = fundo[2 * qy:2 * (qy + 25), 2 * qx:2 * (qx + 25)]
            orange = (q[..., 0] > 200) & (q[..., 1] > 110) & (q[..., 2] < 100)
            assert orange.sum() == 0                                          # sem a caixinha da arte
    x0, y0, x1, y1 = [2 * c for c in v.VID['barra']['barra']]
    row = fundo[(y0 + y1) // 2, x0 + 40:x1 - 40]
    gold = (row[:, 0] > 200) & (row[:, 1] > 140) & (row[:, 2] < 120)
    assert gold.sum() == 0                                                  # a barra vazia no lugar da cheia


@needs_font
def test_glyph_layout(tmp_path):
    _, p = _art(tmp_path)
    out = v.build_video16x9(p, str(tmp_path), FONT, log=lambda *a: None)
    G = read_layout(out)['glifos']
    xs, ws, adv = _ints(G['x']), _ints(G['larg']), _ints(G['avanco'])
    assert G['letras'] == v.GLIFOS and len(xs) == len(ws) == len(adv) == 11
    sheet = read_bmp32(os.path.join(out, 'glifos.bmp'))
    fill = read_bmp32(os.path.join(out, 'glifos_cor.bmp'))
    assert sheet.shape == fill.shape and sheet.shape[1] == xs[-1] + ws[-1]
    for i in range(11):                                                     # cada glifo tem letra e contorno
        cell, cf = sheet[:, xs[i]:xs[i] + ws[i], 3], fill[:, xs[i]:xs[i] + ws[i], 3]
        assert (cf > 200).sum() > 50 and (cell > 200).sum() > (cf > 200).sum()
    run, width = v.glyph_text('2560 x 1440', xs, ws, adv, int(G['espaco']))
    assert [g for g, _x in run] == [2, 5, 6, 0, 10, 1, 4, 4, 0]
    assert run[4][1] == adv[2] + adv[5] + adv[6] + adv[0] + int(G['espaco'])
    assert width == sum(adv[g] for g, _x in run) + 2 * int(G['espaco'])


def test_hand_sprite_drops_the_border():
    img = np.zeros((100, 120, 3), np.uint8); img[:] = (20, 40, 110)
    img[:, 20:24] = GOLD                                                    # moldura do painel
    cv2.circle(img, (45, 50), 30, (245, 245, 245), -1)                      # a mão, com o polegar por cima da moldura
    a = v.hand_sprite(img, (0, 0, 120, 100))
    assert a[50, 45] > 0.9 and a[50, 21] > 0.9                             # a mão inteira, também sobre a moldura
    assert a[5, 21] == 0 and a[95, 22] == 0                                 # a moldura acima e abaixo dela, não


@needs_font
def test_previa_follows_the_states(tmp_path):
    _, p = _art(tmp_path)
    out = v.build_video16x9(p, str(tmp_path), FONT, log=lambda *a: None)
    base = v.previa(out, [0, 0, 1, 1, 1, 2], [1, 0, 0, 0, 1])
    other = v.previa(out, [0, 0, 1, 1, 2, 1], [1, 0, 0, 0, 1])
    assert base.shape == (1512, 2688, 3)
    r4, r5 = read_layout(out)['res4'], read_layout(out)['res5']
    for r in (r4, r5):                                                      # marcada x desmarcada: a linha muda
        x0, y0, x1, y1 = _ints(r['area'])
        assert np.abs(base[y0:y1, x0:x1].astype(int) - other[y0:y1, x0:x1]).max() > 60
    lit = v.previa(out, [0, 0, 1, 1, 1, 2], [1, 0, 0, 0, 1], hover=('bar',))   # ponteiro na barra: o puxador acende
    Bb = read_layout(out)['barra']
    x0, y0, x1, y1 = _ints(Bb['area'])
    assert np.abs(lit[y0:y1, x0:x1].astype(int) - base[y0:y1, x0:x1]).max() > 40
    hid = v.previa(out, [3, 0, 1, 1, 1, 1], [1, 0, 0, 0, 1])                 # escondida e marcada: a marca, apagada
    x0, y0, x1, y1 = _ints(read_layout(out)['res0']['area'])
    assert np.abs(hid[y0:y1, x0:x1].astype(int) - base[y0:y1, x0:x1]).max() > 30
    none = v.previa(out, [0, 0, 1, 1, 1, -1], [1, 0, 0, 0, 1])               # sem a linha do monitor
    x0, y0, x1, y1 = _ints(r5['area'])
    plate = np.asarray(Image.open(os.path.join(out, 'fundo.bmp')).convert('RGB'))
    assert (none[y0:y1, x0:x1] == plate[y0:y1, x0:x1]).all()
