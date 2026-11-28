"""Tela de Som em 16:9 a partir de uma imagem ilustrada (a do usuário; nada dela vai para o repositório).

A imagem (1344x756) é ampliada 2x com o Real-ESRGAN. Das duas barras da imagem saem a faixa cheia e a vazia, no
comprimento total, e o puxador; o título, os nomes das barras, o nome do Voltar e as barras (com o puxador) saem do
fundo; no fundo vão as faixas vazias, o título e os nomes redesenhados em Lilita One. O mod desenha a faixa cheia até
o volume do jogo, o puxador, o realce de "–", "+" e do Voltar. Tudo em bin/hd/som16x9 com um layout.ini.

Uso: python som16x9.py <imagem 16:9> <pasta bin do jogo> [fonte .ttf]
"""
import os
import sys
import numpy as np
import cv2
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hud import write_bmp32   # noqa: E402
from menu16x9 import (ring_center, label_mask, erase, nonblue_sprite, glow_sprite, premul, render_label,   # noqa: E402
                      _over, _scale_box, REF_W)

# caixas na imagem de referência (1344x756)
SOM = {
    'ref': (1344, 756),
    'titulo': {'text': 'SOM', 'box': (585, 82, 760, 155), 'colors': ((252, 216, 110), (226, 135, 55))},
    'corneta': (180, 45, 415, 180),
    'painel': (368, 282, 978, 570),
    'barras': [
        {'nome': 'Música', 'rotulo': (612, 318, 733, 354), 'barra': (448, 361, 896, 400),
         'puxador': (748, 356, 772, 406), 'menos': (402, 366, 436, 394), 'mais': (904, 360, 943, 400)},
        {'nome': 'Efeitos Sonoros', 'rotulo': (543, 447, 802, 482), 'barra': (448, 489, 896, 528),
         'puxador': (820, 483, 844, 533), 'menos': (402, 494, 436, 522), 'mais': (904, 488, 943, 528)},
    ],
    'faixas_de': 0,                # as duas faixas saem da mesma barra (a da Música): as duas da imagem diferem
                                   # 2 px na altura, e faixas de barras diferentes não se encaixavam uma na outra
    'voltar': {'nome': 'Voltar', 'icone': (226, 600, 336, 694), 'rotulo': (218, 693, 336, 742)},
    'cor_nomes': ((250, 165, 110), (228, 92, 70)),
    'ponta': 20,                   # largura das pontas arredondadas da barra
    'letra_titulo': 0.80,          # altura da letra em relação à caixa do texto na imagem
    'letra_nomes': 0.78,           # nomes das barras e o Voltar
}


def _capsule(h, w):
    """alfa de uma cápsula h x w (pontas redondas), borda suave"""
    r = h / 2.0
    y, x = np.mgrid[0:h, 0:w].astype(np.float32) + 0.5
    cx = np.clip(x, r, w - r)
    d = np.hypot(x - cx, y - r)
    return np.clip(r - d + 0.5, 0, 1).astype(np.float32)


def bar_strips(img, full_box, empty_box, cap):
    """faixa cheia e vazia (RGBA pré-multiplicado, tamanho da caixa) a partir das barras da imagem: na cheia, a ponta
    esquerda e uma coluna do miolo dourado repetida, ponta direita espelhada; na vazia, a ponta direita e uma coluna
    do miolo escuro repetida, ponta esquerda espelhada"""
    def strip(box, left):
        x0, y0, x1, y1 = box
        crop = img[y0:y1, x0:x1, :3].astype(np.float32)
        h, w = crop.shape[:2]
        out = np.zeros((h, w, 3), np.float32)
        if left:
            end = crop[:, :cap]
            col = crop[:, int(cap + 0.3 * (w - 2 * cap))][:, None, :]
            out[:, :cap] = end
            out[:, w - cap:] = end[:, ::-1]
        else:
            end = crop[:, w - cap:]
            col = crop[:, w - cap - max(4, cap // 3)][:, None, :]
            out[:, w - cap:] = end
            out[:, :cap] = end[:, ::-1]
        out[:, cap:w - cap] = col
        return premul(out, _capsule(h, w))
    return strip(full_box, True), strip(empty_box, False)


def _round_alpha(h, w, frac=0.35):
    r = max(1.0, min(h, w) * frac)
    y, x = np.mgrid[0:h, 0:w].astype(np.float32) + 0.5
    dx = np.maximum(np.maximum(r - x, x - (w - r)), 0)
    dy = np.maximum(np.maximum(r - y, y - (h - r)), 0)
    return np.clip(r - np.hypot(dx, dy) + 0.5, 0, 1).astype(np.float32)


def _brighter(pm, k=1.25):
    out = pm.astype(np.float32)
    out[..., :3] = np.minimum(out[..., :3] * k, out[..., 3:4])
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


def _stack(back, front, x, y):
    """RGBA pré-multiplicado front por cima de back (os dois uint8) com o canto em (x, y)"""
    out = back.astype(np.float32)
    f = front.astype(np.float32)
    h, w = f.shape[:2]
    reg = out[y:y + h, x:x + w]
    reg[:] = f + reg * (1 - f[..., 3:4] / 255)
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


def build_som16x9(ref_path, bin_dir, font_path, log=print, cache=None):
    """pacote bin/hd/som16x9; cache = pasta do modelo Real-ESRGAN (None: Lanczos, para os testes)"""
    img = np.asarray(Image.open(ref_path).convert('RGB'))
    if abs(img.shape[1] / img.shape[0] - 16 / 9) > 0.02:
        raise ValueError('a imagem precisa ser 16:9 (%dx%d)' % (img.shape[1], img.shape[0]))
    from carregar16x9 import upscale2
    sess = None
    if cache:
        from make_pack import get_session
        sess = get_session(cache)
    img = upscale2(img, sess)
    h, w = img.shape[:2]
    bx, by = w / SOM['ref'][0], h / SOM['ref'][1]
    sx = w / REF_W
    S = lambda b: _scale_box(b, bx, by)   # noqa: E731
    log('som 16:9: imagem ampliada para %dx%d' % (w, h))
    bars = [{k: (S(v) if isinstance(v, tuple) else v) for k, v in b.items()} for b in SOM['barras']]
    panel, horn, tbox = S(SOM['painel']), S(SOM['corneta']), S(SOM['titulo']['box'])
    vi, vl = S(SOM['voltar']['icone']), S(SOM['voltar']['rotulo'])
    cap = int(round(SOM['ponta'] * bx))

    # peças das barras, da imagem ampliada
    src = bars[SOM['faixas_de']]['barra']
    cheia, vazia = bar_strips(img, src, src, cap)
    kb = bars[0]['puxador']
    kh, kw = kb[3] - kb[1], kb[2] - kb[0]
    knob = premul(img[kb[1]:kb[3], kb[0]:kb[2]].astype(np.float32), _round_alpha(kh, kw))
    glow, gpad = glow_sprite(knob[..., 3].astype(np.float32) / 255, grow=max(3, int(6 * sx)), blur=max(2, int(10 * sx)))
    knob_hl = _stack(glow, _brighter(knob), gpad, gpad)

    # fundo: título e textos saem; as barras com o puxador dão lugar à faixa vazia
    content = np.zeros((h, w), bool)
    for b in (panel, horn, tbox, vi, vl):
        content[b[1]:b[3], b[0]:b[2]] = True
    center = ring_center(img, content)
    log('som 16:9: centro dos anéis em %.0f, %.0f' % center)
    keep = np.zeros((h, w), bool)
    m = max(4, int(12 * sx))
    inner = np.zeros((h, w), bool)                      # miolo do painel, sem a moldura
    inner[panel[1] + 3 * m:panel[3] - 3 * m, panel[0] + 3 * m:panel[2] - 3 * m] = True
    busy = np.zeros((h, w), bool)                       # o que não serve de fonte dentro do painel
    bars_k = np.zeros((h, w), bool)                     # barras e botões: nunca entram no que se apaga nem na
    for b in bars:                                      # cor que se espalha para dentro (o dourado da barra vazava)
        for key in ('barra', 'puxador', 'menos', 'mais', 'rotulo'):
            q = b[key]
            busy[max(0, q[1] - m):q[3] + m, max(0, q[0] - m):q[2] + m] = True
        for key in ('barra', 'menos', 'mais'):
            q = b[key]
            bars_k[q[1] - 2:q[3] + 2, q[0] - 2:q[2] + 2] = True
    # 1) título e Voltar, nos anéis de fora
    out_t = label_mask(img, tbox, keep, sx) | label_mask(img, vl, keep, sx)
    rect_o = np.zeros((h, w), bool)
    for q in (tbox, vl):
        rect_o[max(0, q[1] - m):q[3] + m, max(0, q[0] - m):q[2] + m] = True
    src_o = ~content & ~rect_o
    plate = erase(img, out_t, src_o, center, keep, np.zeros((h, w), bool), sx)
    # 2) nomes e pontas do puxador, dentro do painel
    in_t = np.zeros((h, w), bool)
    for b in bars:
        in_t |= label_mask(plate, b['rotulo'], bars_k, sx)
        q, r = b['puxador'], b['barra']             # o puxador sai, com a sombra embaixo; dentro da barra a faixa
        knob_t = np.zeros((h, w), bool)             # vazia cobre
        knob_t[q[1] - 3:q[3] + max(6, int(round(12 * sx))), q[0] - 3:q[2] + 3] = True
        knob_t[r[1]:r[3], r[0]:r[2]] = False
        in_t |= knob_t
    plate = erase(plate, in_t, inner & ~busy, center, bars_k, np.zeros((h, w), bool), sx)
    for b in bars:
        r = b['barra']
        plate = _over(plate, vazia, r[0], r[1])
    # títulos redesenhados
    tw = tbox[2] - tbox[0]
    lab, _ = render_label(SOM['titulo']['text'], (tbox[3] - tbox[1]) * SOM['letra_titulo'], font_path, False, max_w=tw + 4 * m,
                          colors=SOM['titulo']['colors'])
    plate = _over(plate, lab, int(round((tbox[0] + tbox[2]) / 2 - lab.shape[1] / 2)),
                  int(round((tbox[1] + tbox[3]) / 2 - lab.shape[0] / 2)))
    ncap = min((b['rotulo'][3] - b['rotulo'][1]) for b in bars) * SOM['letra_nomes']
    for b in bars:
        lb = b['rotulo']
        lab, _ = render_label(b['nome'], ncap, font_path, False, max_w=lb[2] - lb[0] + 4 * m, colors=SOM['cor_nomes'])
        plate = _over(plate, lab, int(round((lb[0] + lb[2]) / 2 - lab.shape[1] / 2)),
                      int(round((lb[1] + lb[3]) / 2 - lab.shape[0] / 2)))

    out = os.path.join(bin_dir, 'hd', 'som16x9')
    os.makedirs(out, exist_ok=True)
    write_bmp32(os.path.join(out, 'fundo.bmp'), np.concatenate([plate, np.full((h, w, 1), 255, np.uint8)], 2))
    write_bmp32(os.path.join(out, 'cheia.bmp'), cheia)
    write_bmp32(os.path.join(out, 'puxador.bmp'), knob)
    write_bmp32(os.path.join(out, 'puxador_hl.bmp'), knob_hl)
    for key, name in (('menos', 'menos'), ('mais', 'mais')):
        q = bars[0][key]
        a = nonblue_sprite(img, q, 40)
        pm = premul(img[q[1]:q[3], q[0]:q[2]].astype(np.float32), a)
        write_bmp32(os.path.join(out, name + '.bmp'), pm)
        write_bmp32(os.path.join(out, name + '_hl.bmp'), _brighter(pm, 1.3))
    # Voltar: como os itens do menu
    a = nonblue_sprite(img, vi, 40)
    write_bmp32(os.path.join(out, 'icone.bmp'), premul(img[vi[1]:vi[3], vi[0]:vi[2]].astype(np.float32), a))
    vg, vpad = glow_sprite(a, grow=max(3, int(10 * sx)), blur=max(2, int(14 * sx)), strength=1.0)
    write_bmp32(os.path.join(out, 'brilho.bmp'), vg)
    vcap = ncap                                         # o Voltar com a mesma letra dos nomes
    lbl, _ = render_label(SOM['voltar']['nome'], vcap, font_path, False, max_w=vl[2] - vl[0] + 4 * m, colors=SOM['cor_nomes'])
    lhl, _ = render_label(SOM['voltar']['nome'], vcap, font_path, True, max_w=vl[2] - vl[0] + 4 * m)
    write_bmp32(os.path.join(out, 'rotulo.bmp'), lbl)
    write_bmp32(os.path.join(out, 'rotulo_hl.bmp'), lhl)
    lcx, lcy = (vl[0] + vl[2]) / 2, min((vl[1] + vl[3]) / 2, h - max(lbl.shape[0], lhl.shape[0]) / 2)  # dentro da tela
    lines = ['; Som 16:9 (tools/hd_menu/som16x9.py): posições em pixels de fundo.bmp',
             '[fundo]', 'w=%d' % w, 'h=%d' % h, 'centro=%.0f,%.0f' % center]
    for k, b in enumerate(bars):
        r, q = b['barra'], b['puxador']
        half = kw // 2                              # volume 0 e 1: o puxador encosta nas pontas e cobre o resto
        area = (r[0], min(r[1], q[1]), r[2], max(r[3], q[3]))   # da faixa (antes sobrava um fio de ouro no volume 0)
        lines += ['[barra%d]' % k, 'nome=%s' % b['nome'], 'inicio=%d' % (r[0] + half), 'fim=%d' % (r[2] - half),
                  'faixa=%d,%d' % (r[0], r[1]), 'puxador_y=%d' % (r[1] + (r[3] - r[1]) // 2 - kh // 2),
                  'area=%d,%d,%d,%d' % area, 'menos=%d,%d,%d,%d' % b['menos'], 'mais=%d,%d,%d,%d' % b['mais']]
    area = (min(vi[0], vl[0]), vi[1], max(vi[2], vl[2]), vl[3])
    lines += ['[voltar]', 'nome=%s' % SOM['voltar']['nome'], 'icone=%d,%d' % (vi[0], vi[1]),
              'brilho=%d,%d' % (vi[0] - vpad, vi[1] - vpad),
              'rotulo=%d,%d' % (int(round(lcx - lbl.shape[1] / 2)), int(round(lcy - lbl.shape[0] / 2))),
              'rotulo_hl=%d,%d' % (int(round(lcx - lhl.shape[1] / 2)), int(round(lcy - lhl.shape[0] / 2))),
              'area=%d,%d,%d,%d' % area]
    with open(os.path.join(out, 'layout.ini'), 'w', encoding='latin-1', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')
    log('som 16:9: pacote em %s' % out)
    return out


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    fp = sys.argv[3] if len(sys.argv) > 3 else os.path.join(sys.argv[2], 'hd', 'letras', 'LilitaOne-Regular.ttf')
    build_som16x9(sys.argv[1], sys.argv[2], fp, cache=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cache'))
