"""Tela de Vídeo em 16:9 a partir de uma imagem ilustrada (a do usuário; nada dela vai para o repositório).

A imagem (1344x756) é ampliada 2x com o Real-ESRGAN. Saem do fundo o título, os nomes das colunas, o "Brilho", as
caixinhas com os nomes das opções, a barra com o puxador e o nome do Voltar; ficam o painel (refeito pelos próprios
anéis), a TV, a mão, o "–" e o "+". No fundo voltam o título, os nomes das colunas e a barra vazia, nítidos. À parte:
caixinha vazia e marcada (recortadas da arte), os nomes das opções (normal e marcado), os glifos das resoluções (0–9 e
x, em três cores, inteiros e só as letras), a faixa do realce, a faixa cheia, o puxador, o "–" e o "+" acesos e o
Voltar. O mod desenha as marcações que o jogo usa, a linha da resolução do monitor e o Brilho. Tudo em
bin/hd/video16x9 com um layout.ini.

Uso: python video16x9.py <imagem 16:9> <pasta bin do jogo> [fonte .ttf]
"""
import os
import sys
import numpy as np
import cv2
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hud import write_bmp32, read_bmp32   # noqa: E402
from menu16x9 import (ring_center, label_mask, erase, nonblue_sprite, glow_sprite, premul, render_label, _over,   # noqa: E402
                      _cartoon, rebuild_core, polar_fill, REF_W)
from som16x9 import bar_strips, _round_alpha, _brighter, _stack   # noqa: E402
from controles16x9 import fit_label, _fill_box, _band, _scale, read_layout, _ints   # noqa: E402

RES = ['320 X 240', '512 X 384', '640 X 480', '800 X 600', '1024 X 768']   # nomes no jogo
RES_TEXTO = ['320 x 240', '512 x 384', '640 x 480', '800 x 600', '1024 x 768']
OPCOES = ['Com Placa 3D', 'Sem Placa 3D', 'Baixo', 'Médio', 'Alto']
GLIFOS = '0123456789x'

# caixas na imagem de referência (1344x756), medidas na arte; larguras e topos são os das letras (preenchimento, sem o
# contorno escuro)
VID = {
    'ref': (1344, 756),
    'titulo': {'text': 'VÍDEO', 'box': (556, 38, 786, 128), 'x': 567, 'topo': 46, 'largura': 208,
               'colors': ((252, 214, 112), (237, 160, 62))},
    'tv': (228, 32, 382, 224),
    'painel': (238, 140, 1101, 699),                              # com a moldura
    'cabecalhos': [{'text': 'Resolução', 'box': (436, 168, 632, 220), 'x': 444, 'topo': 177, 'largura': 178},
                   {'text': 'Renderização', 'box': (752, 168, 1008, 220), 'x': 760, 'topo': 177, 'largura': 239},
                   {'text': 'Nível de Detalhes', 'box': (752, 358, 1074, 406), 'x': 760, 'topo': 366, 'largura': 306},
                   {'text': 'Brilho', 'box': (612, 590, 730, 636), 'x': 620, 'topo': 598, 'largura': 102}],
    'cor_cabecalhos': ((234, 102, 77), (230, 96, 72)),
    # linhas: canto do quadrado da caixinha e topo das letras
    'res': {'quadrado': [(477, 234), (477, 297), (477, 360), (477, 423), (476, 486), (477, 549)],
            'texto_x': 515, 'topo': [237, 299, 362, 424, 487, 549], 'fim': 766},
    'opcoes': {'quadrado': [(791, 233), (791, 297), (791, 423), (791, 486), (790, 549)],
               'texto_x': 830, 'topo': [237, 299, 424, 487, 549], 'fim': 1082},
    'caixa_vazia': 0,                                             # linha da resolução com a caixinha vazia (320 x 240)
    'caixa_marcada': 4,                                           # e com a marcada (1024 x 768)
    'recorte': (-6, -8, 32, 31),                                  # caixinha: recorte em volta do quadrado (com o "✓")
    'largura_opcao': ('Sem Placa 3D', 234),
    'barra': {'nome': 'Brilho', 'barra': (450, 640, 894, 673), 'puxador': (753, 634, 777, 679),
              'menos': (405, 645, 443, 668), 'mais': (902, 639, 938, 674)},
    'ponta': 16,                                                  # largura das pontas arredondadas da barra
    'voltar': {'nome': 'Voltar', 'icone': (228, 600, 334, 686), 'rotulo': (214, 700, 346, 750), 'x': 224, 'topo': 711,
               'largura': 112},
    'cor_normal': ((255, 255, 255), (238, 240, 246)),
    'cor_on': ((248, 238, 182), (240, 208, 134)),
    'cor_off': ((150, 156, 172), (126, 132, 150)),
}


def glyph_sheet(cap, font_path, colors):
    """glifos 0–9 e x no desenho dos rótulos (render_label), lado a lado, cada um com a pena no mesmo ponto: o inteiro
    (sombra, contorno e letras) e só as letras. O mod desenha os inteiros e depois as letras por cima: o contorno de um
    glifo não cobre a letra do vizinho. Devolve as duas faixas, x, largura e avanço de cada glifo, o avanço do espaço,
    a pena (x) e o topo das maiúsculas (y) dentro de cada glifo"""
    probe = ImageFont.truetype(font_path, 200)
    l, t, r, b = probe.getbbox('H')
    size = max(8, int(round(200 * cap / max(1, b - t))))
    S = 3
    fontS = ImageFont.truetype(font_path, size * S)
    stroke = max(2, int(round(cap * 0.11))) * S
    shadow = max(2, int(round(cap * 0.07))) * S
    vb = fontS.getbbox('ÃÇJgH', stroke_width=stroke)
    pad = stroke + 4 * shadow
    H = vb[3] - vb[1] + 2 * pad
    H -= H % S
    ox, oy = pad + stroke, pad - vb[1]
    cap_top = oy + fontS.getbbox('H')[1]
    cap_bot = oy + fontS.getbbox('H')[3]
    fulls, fills, adv = [], [], []
    for ch in GLIFOS:
        a = fontS.getlength(ch)
        bb = fontS.getbbox(ch)
        W = int(max(a, bb[2])) + 2 * ox
        W += (-W) % S
        m_fill = Image.new('L', (W, H), 0); m_out = Image.new('L', (W, H), 0)
        ImageDraw.Draw(m_fill).text((ox, oy), ch, font=fontS, fill=255)
        ImageDraw.Draw(m_out).text((ox, oy), ch, font=fontS, fill=255, stroke_width=stroke, stroke_fill=255)
        full, fill = _cartoon(m_fill, m_out, cap_top, cap_bot, False, colors, shadow, S, want_fill=True)
        fulls.append(full); fills.append(fill); adv.append(int(round(a / S)))
    xs, x = [], 0
    for im in fulls:
        xs.append(x); x += im.shape[1]
    sheet = np.zeros((fulls[0].shape[0], x, 4), np.uint8); sheet_f = sheet.copy()
    for im, f, x0 in zip(fulls, fills, xs):
        sheet[:, x0:x0 + im.shape[1]] = im; sheet_f[:, x0:x0 + f.shape[1]] = f
    space = int(round(0.32 * size * 0.7))                         # o espaço dos rótulos (render_label)
    return sheet, sheet_f, xs, [im.shape[1] for im in fulls], adv, space, ox // S, cap_top / S


def glyph_text(text, xs, ws, adv, space):
    """(índice, x da pena) de cada glifo de text e o avanço total (a mesma conta de v16_glyphs no mod)"""
    out, pen = [], 0
    for ch in text:
        if ch == ' ':
            pen += space; continue
        i = GLIFOS.index(ch)
        out.append((i, pen)); pen += adv[i]
    return out, pen


def letters_mask(img, box, keep, sx=1.0):
    """letras escritas dentro de box (vermelho/laranja > azul: o preenchimento e o contorno escuro), com uma borda de
    poucos pixels; sem a sombra para baixo (label_mask a inclui)"""
    h, w = img.shape[:2]
    x0, y0, x1, y1 = max(0, box[0]), max(0, box[1]), min(w, box[2]), min(h, box[3])
    rgb = img.astype(np.int16)
    core = np.zeros((h, w), np.uint8)
    core[y0:y1, x0:x1] = rgb[y0:y1, x0:x1, 0] > rgb[y0:y1, x0:x1, 2]
    core[keep] = 0
    r = max(2, int(round(4 * sx)))
    m = cv2.dilate(core, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1, 2 * r + 1))) > 0
    return m & ~keep


def hand_sprite(img, box):
    """alfa da mão do Voltar: o que não é azul, sem a moldura dourada do painel (que passa atrás do polegar), na maior
    parte"""
    a = nonblue_sprite(img, box, 40)
    x0, y0, x1, y1 = box
    c = img[y0:y1, x0:x1].astype(np.int16)
    gold = (c[..., 0] > 120) & (c[..., 0] - c[..., 2] > 50)
    a[gold] = 0
    n, lab, st, _ = cv2.connectedComponentsWithStats((a > 0.5).astype(np.uint8), 8)
    if n > 1:
        big = 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA]))
        a = a * cv2.dilate((lab == big).astype(np.uint8), np.ones((3, 3), np.uint8))
    return a.astype(np.float32)


def local_center(img, source, c0, reach=40, rmin=150, rmax=700):
    """centro dos anéis só pelos pixels de source (o miolo do painel): na arte, os anéis de dentro do painel não são
    concêntricos com os de fora (uns 30 px de diferença na imagem ampliada), e o centro de fora deixava degraus na
    borda do disco escuro onde havia texto"""
    lum = img[..., :3].astype(np.float32).mean(2)
    ys, xs = np.nonzero(source)
    v = lum[ys, xs]

    def score(cx, cy):
        r = np.hypot(xs - cx, ys - cy).astype(np.int64)
        sel = (r >= rmin) & (r < rmax)
        r, vv = r[sel], v[sel]
        cnt = np.bincount(r); s1 = np.bincount(r, vv); s2 = np.bincount(r, vv * vv)
        ok = cnt > 30
        return (s2[ok] / cnt[ok] - (s1[ok] / cnt[ok]) ** 2).mean() if ok.any() else np.inf
    x0, y0 = int(round(c0[0])), int(round(c0[1]))
    best = min((score(cx, cy), cx, cy) for cx in range(x0 - reach, x0 + reach + 1, 3) for cy in range(y0 - reach, y0 + reach + 1, 3))
    best = min((score(cx, cy), cx, cy) for cx in range(best[1] - 3, best[1] + 4) for cy in range(best[2] - 3, best[2] + 4))
    return float(best[1]), float(best[2])


def build_video16x9(ref_path, bin_dir, font_path, log=print, cache=None):
    """pacote bin/hd/video16x9; cache = pasta do modelo Real-ESRGAN (None: Lanczos, para os testes)"""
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
    k = w / VID['ref'][0]
    sx = w / REF_W
    S = lambda b: _scale(b, k)   # noqa: E731
    log('video 16:9: imagem ampliada para %dx%d' % (w, h))
    R, O, B, V = VID['res'], VID['opcoes'], VID['barra'], VID['voltar']
    m = max(4, int(round(8 * k)))

    panel = np.zeros((h, w), np.uint8)
    px0, py0, px1, py1 = S(VID['painel'])
    panel[py0:py1, px0:px1] = 1
    inner = cv2.erode(panel, np.ones((2 * m + 1, 2 * m + 1), np.uint8)).astype(bool)
    panel = panel.astype(bool)
    tv, tbox = S(VID['tv']), S(VID['titulo']['box'])
    vi, vl = S(V['icone']), S(V['rotulo'])
    keep = np.zeros((h, w), bool)                                 # o que fica: TV, mão, "–" e "+"
    keep[tv[1]:tv[3], tv[0]:tv[2]] = nonblue_sprite(img, tv, 40) > 0.5
    hand = hand_sprite(img, vi)
    keep[vi[1]:vi[3], vi[0]:vi[2]] |= hand > 0.3
    for key in ('menos', 'mais'):
        q = S(B[key])
        keep[q[1]:q[3], q[0]:q[2]] |= nonblue_sprite(img, q, 40) > 0.3
    content = panel.copy()
    for b in (tv, tbox, vl):
        content[b[1]:b[3], b[0]:b[2]] = True
    center = ring_center(img, content)
    log('video 16:9: centro dos anéis em %.0f, %.0f' % center)

    # 1) título e nome do Voltar, nos anéis de fora: só as letras com o contorno (os novos ficam no mesmo lugar, do mesmo
    # tamanho); a sombra e o brilho da arte em volta ficam (refeitos, deixavam um arco claro de anel sob o título)
    out_t = letters_mask(img, tbox, keep, sx) | letters_mask(img, vl, keep, sx)
    rect_o = np.zeros((h, w), bool)
    for q in (tbox, vl):
        rect_o[max(0, q[1] - m):q[3] + m, max(0, q[0] - m):q[2] + m] = True
    plate = erase(img, out_t, ~content & ~rect_o, center, keep, np.zeros((h, w), bool), sx)

    # 2) dentro do painel: nomes das colunas, Brilho, caixinhas, nomes das opções, barra com o puxador
    rgb = img.astype(np.int16)
    lum = (rgb[..., 0] * 3 + rgb[..., 1] * 6 + rgb[..., 2]) // 10
    core = (rgb[..., 0] > rgb[..., 2]) | (lum > 140)             # letras vermelhas e brancas, caixinhas laranja
    boxes = [S(c['box']) for c in VID['cabecalhos']]
    for qs, tops, tx, fim in ((R['quadrado'], R['topo'], R['texto_x'], R['fim']), (O['quadrado'], O['topo'], O['texto_x'], O['fim'])):
        for (qx, qy), top in zip(qs, tops):
            boxes.append(S((qx - 8, min(qy, top) - 12, fim, top + 40)))
    bar, knob = S(B['barra']), S(B['puxador'])
    in_t = np.zeros((h, w), bool)
    for b in boxes:
        in_t |= label_mask(plate, b, keep, sx, core=core)
    kt = np.zeros((h, w), bool)                                   # o puxador sai com a sombra; a barra vazia cobre o resto
    kt[knob[1] - 3:knob[3] + max(6, int(round(12 * sx))), knob[0] - 3:knob[2] + 3] = True
    in_t |= kt
    in_t &= inner & ~keep
    near_t = cv2.dilate(in_t.astype(np.uint8), np.ones((2 * m + 1, 2 * m + 1), np.uint8)) > 0
    barz = np.zeros((h, w), bool); barz[bar[1] - m:bar[3] + m, bar[0] - m:bar[2] + m] = True
    src = inner & ~near_t & ~keep & ~barz
    center = local_center(img, src, center)
    log('video 16:9: centro dos anéis do painel em %.0f, %.0f' % center)
    yy, xx = np.mgrid[0:h, 0:w]
    rr = np.hypot(xx - center[0], yy - center[1]).astype(np.int32)
    rmax = int(min(260 * k, rr[~inner].min() - 10 * k)) if (~inner).any() else int(260 * k)
    cnt = np.bincount(rr[src], minlength=rmax + 1)[:rmax + 1]
    circ = np.maximum(1.0, 2 * np.pi * np.arange(rmax + 1))
    poor = np.where(cnt / circ < 0.05)[0]
    if len(poor):                                                 # perto do centro o texto cobre todos os ângulos
        Rc = int(poor.max() + 8 * k)
        plate = rebuild_core(plate, center, Rc, keep | ~inner, feather=max(4, int(8 * k)), exclude=near_t)
        log('video 16:9: disco do meio refeito até o raio %d' % Rc)
    model = polar_fill(plate, in_t, src, center).astype(np.float32)
    fe = max(1.0, 4.0 * sx)
    wgt = (np.clip(cv2.distanceTransform(in_t.astype(np.uint8), cv2.DIST_L2, 5) / fe, 0, 1))[..., None]
    plate = np.clip(plate.astype(np.float32) * (1 - wgt) + model * wgt + 0.5, 0, 255).astype(np.uint8)

    # barra: faixas da barra da arte (ampliada), a vazia no fundo
    cap_b = int(round(VID['ponta'] * k))
    cheia, vazia = bar_strips(img, bar, bar, cap_b)
    plate = _over(plate, vazia, bar[0], bar[1])
    kh, kw = knob[3] - knob[1], knob[2] - knob[0]
    knob_pm = premul(img[knob[1]:knob[3], knob[0]:knob[2]].astype(np.float32), _round_alpha(kh, kw))
    glow, gpad = glow_sprite(knob_pm[..., 3].astype(np.float32) / 255, grow=max(3, int(6 * sx)), blur=max(2, int(10 * sx)))
    knob_hl = _stack(glow, _brighter(knob_pm), gpad, gpad)

    # textos nítidos no fundo: título e nomes das colunas (largura da arte)
    T = VID['titulo']
    lab, _c, fb = fit_label(T['text'], T['largura'] * k, font_path, T['colors'])
    plate = _over(plate, lab, int(round(T['x'] * k - fb[0])), int(round(T['topo'] * k - fb[1])))
    for c in VID['cabecalhos']:
        lab, _c, fb = fit_label(c['text'], c['largura'] * k, font_path, VID['cor_cabecalhos'])
        plate = _over(plate, lab, int(round(c['x'] * k - fb[0])), int(round(c['topo'] * k - fb[1])))

    out = os.path.join(bin_dir, 'hd', 'video16x9')
    os.makedirs(out, exist_ok=True)
    write_bmp32(os.path.join(out, 'fundo.bmp'), np.concatenate([plate, np.full((h, w, 1), 255, np.uint8)], 2))
    lines = ['; Video 16:9 (tools/hd_menu/video16x9.py): posições em pixels de fundo.bmp',
             '[fundo]', 'w=%d' % w, 'h=%d' % h, 'centro=%.0f,%.0f' % center]

    # caixinhas, recortadas da arte no mesmo quadro em volta do quadrado
    rc = VID['recorte']
    def box_sprite(qx, qy):
        cb = S((qx + rc[0], qy + rc[1], qx + rc[2], qy + rc[3]))
        a = nonblue_sprite(img, cb, 40)
        return premul(img[cb[1]:cb[3], cb[0]:cb[2]].astype(np.float32), a)
    write_bmp32(os.path.join(out, 'caixa.bmp'), box_sprite(*R['quadrado'][VID['caixa_vazia']]))
    write_bmp32(os.path.join(out, 'caixa_on.bmp'), box_sprite(*R['quadrado'][VID['caixa_marcada']]))

    # nomes: a mesma letra nas opções e nas resoluções (a das letras de "Sem Placa 3D" na arte)
    ref_t, ref_w = VID['largura_opcao']
    _i, cap, _fb = fit_label(ref_t, ref_w * k, font_path, VID['cor_normal'])
    def row_area(qx, qy, top, fim):
        return S((qx - 8, min(qy, top) - 12, fim, top + 42))
    band_w = 0
    for i, ((qx, qy), top) in enumerate(zip(R['quadrado'], R['topo'])):
        a = row_area(qx, qy, top, R['fim'])
        band_w = max(band_w, a[2] - a[0])
        lines += ['[res%d]' % i] + (['nome=%s' % RES[i]] if i < len(RES) else []) + [
            'caixa=%d,%d' % S((qx + rc[0], qy + rc[1])), 'texto=%d,%d' % S((R['texto_x'], top)),
            'area=%d,%d,%d,%d' % a]
    for i, ((qx, qy), top) in enumerate(zip(O['quadrado'], O['topo'])):
        ims = {}
        for suf, col in (('', VID['cor_normal']), ('_on', VID['cor_on'])):
            ims[suf], ctop = render_label(OPCOES[i], cap, font_path, False, colors=col)
            write_bmp32(os.path.join(out, 'opcao%d%s.bmp' % (i, suf)), ims[suf])
        fb = _fill_box(ims[''])
        a = row_area(qx, qy, top, O['fim'])
        band_w = max(band_w, a[2] - a[0])
        lines += ['[opcao%d]' % i, 'nome=%s' % OPCOES[i], 'caixa=%d,%d' % S((qx + rc[0], qy + rc[1])),
                  'texto=%d,%d' % (int(round(O['texto_x'] * k)) - fb[0], int(round(top * k - ctop))),
                  'area=%d,%d,%d,%d' % a]
    a0 = row_area(*R['quadrado'][0], R['topo'][0], R['fim'])
    write_bmp32(os.path.join(out, 'faixa.bmp'), _band(band_w, a0[3] - a0[1], (255, 255, 255), 0.20))

    # glifos das resoluções, nas três cores
    for suf, col in (('', VID['cor_normal']), ('_on', VID['cor_on']), ('_off', VID['cor_off'])):
        sheet, sheet_f, xs, ws, adv, space, pen_dx, cap_dy = glyph_sheet(cap, font_path, col)
        write_bmp32(os.path.join(out, 'glifos%s.bmp' % suf), sheet)
        write_bmp32(os.path.join(out, 'glifos%s_cor.bmp' % suf), sheet_f)
    lines += ['[glifos]', 'letras=%s' % GLIFOS, 'x=%s' % ','.join(map(str, xs)), 'larg=%s' % ','.join(map(str, ws)),
              'avanco=%s' % ','.join(map(str, adv)), 'espaco=%d' % space, 'origem=%d,%d' % (pen_dx, int(round(cap_dy)))]

    # barra do Brilho
    write_bmp32(os.path.join(out, 'cheia.bmp'), cheia)
    write_bmp32(os.path.join(out, 'puxador.bmp'), knob_pm)
    write_bmp32(os.path.join(out, 'puxador_hl.bmp'), knob_hl)
    for key in ('menos', 'mais'):
        q = S(B[key])
        a = nonblue_sprite(img, q, 40)
        pm = premul(img[q[1]:q[3], q[0]:q[2]].astype(np.float32), a)
        write_bmp32(os.path.join(out, key + '_hl.bmp'), _brighter(pm, 1.3))
    half = kw // 2                                                # valor 0 e 1: o puxador cobre as pontas da faixa
    area = (bar[0], min(bar[1], knob[1]), bar[2], max(bar[3], knob[3]))
    lines += ['[barra]', 'nome=%s' % B['nome'], 'inicio=%d' % (bar[0] + half), 'fim=%d' % (bar[2] - half),
              'faixa=%d,%d' % (bar[0], bar[1]), 'puxador_y=%d' % (bar[1] + (bar[3] - bar[1]) // 2 - kh // 2),
              'area=%d,%d,%d,%d' % area, 'menos=%d,%d,%d,%d' % S(B['menos']), 'mais=%d,%d,%d,%d' % S(B['mais'])]

    # Voltar: a mão fica no fundo; o mod desenha o brilho, a mão 6% maior e o nome
    write_bmp32(os.path.join(out, 'icone.bmp'), premul(img[vi[1]:vi[3], vi[0]:vi[2]].astype(np.float32), hand))
    vg, vpad = glow_sprite(hand, grow=max(3, int(10 * sx)), blur=max(2, int(14 * sx)), strength=1.0)
    write_bmp32(os.path.join(out, 'brilho.bmp'), vg)
    lbl, vcap, vfb = fit_label(V['nome'], V['largura'] * k, font_path, VID['cor_cabecalhos'])
    lhl, _t = render_label(V['nome'], vcap, font_path, True)
    write_bmp32(os.path.join(out, 'rotulo.bmp'), lbl)
    write_bmp32(os.path.join(out, 'rotulo_hl.bmp'), lhl)
    hfb = _fill_box(lhl)
    lcx = (V['x'] + V['largura'] / 2) * k
    ly = min(int(round(V['topo'] * k)), h - (lbl.shape[0] - vfb[1]))   # dentro da tela
    area = (min(vi[0], vl[0]), vi[1], max(vi[2], vl[2]), vl[3])
    lines += ['[voltar]', 'nome=%s' % V['nome'], 'icone=%d,%d' % (vi[0], vi[1]),
              'brilho=%d,%d' % (vi[0] - vpad, vi[1] - vpad),
              'rotulo=%d,%d' % (int(round(lcx - (vfb[0] + vfb[2]) / 2)), ly - vfb[1]),
              'rotulo_hl=%d,%d' % (int(round(lcx - (hfb[0] + hfb[2]) / 2)), ly - hfb[1]),
              'area=%d,%d,%d,%d' % area]
    with open(os.path.join(out, 'layout.ini'), 'w', encoding='latin-1', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')
    log('video 16:9: pacote em %s' % out)
    return out


# ---------------------------------------------------------------- prévia (as mesmas regras do mod)
def previa(pack_dir, res_state, opt_on, nat=(2560, 1440), brilho=0.5, hover=None):
    """a tela como o mod a desenha, no tamanho do fundo. res_state = estado de cada linha da Resolução (6 valores:
    2 marcada, 1 desmarcada, 0 apagada, 3 apagada e marcada, -1 sem a linha); opt_on = as 5 opções marcadas (0/1);
    hover = ('res', k) | ('opt', k) | ('bar',) | ('minus',) | ('plus',) | ('back',)"""
    lay = read_layout(pack_dir)
    ld = lambda f: read_bmp32(os.path.join(pack_dir, f))   # noqa: E731
    rgb = np.asarray(Image.open(os.path.join(pack_dir, 'fundo.bmp')).convert('RGB')).copy()
    G = lay['glifos']
    xs, ws, adv = _ints(G['x']), _ints(G['larg']), _ints(G['avanco'])
    space = int(G['espaco']); pen_dx, cap_dy = _ints(G['origem'])
    faixa = ld('faixa.bmp')

    def row(sec, st, hl):
        r = lay[sec]
        ax0, ay0, ax1, ay1 = _ints(r['area'])
        out = rgb
        if hl:
            out = _over(out, faixa, ax0, (ay0 + ay1) // 2 - faixa.shape[0] // 2)
        box = ld('caixa_on.bmp' if st in (2, 3) else 'caixa.bmp')
        if st in (0, 3):
            box = (box.astype(np.float32) * 0.5).astype(np.uint8)
        bx, by = _ints(r['caixa'])
        if hl:
            big = cv2.resize(box, (int(box.shape[1] * 1.06 + .5), int(box.shape[0] * 1.06 + .5)), interpolation=cv2.INTER_AREA)
            out = _over(out, big, bx + (box.shape[1] - big.shape[1]) // 2, by + (box.shape[0] - big.shape[0]) // 2)
        else:
            out = _over(out, box, bx, by)
        return out

    for i in range(6):
        st = res_state[i]
        if st < 0:
            continue
        hl = hover == ('res', i) and st in (1, 2)
        rgb = row('res%d' % i, st, hl)
        text = RES_TEXTO[i] if i < 5 else '%d x %d' % nat
        suf = {2: '_on', 1: '', 0: '_off', 3: '_off'}[st]
        full, fill = ld('glifos%s.bmp' % suf), ld('glifos%s_cor.bmp' % suf)
        tx, ty = _ints(lay['res%d' % i]['texto'])
        run, _w = glyph_text(text, xs, ws, adv, space)
        for sheet in (full, fill):                               # inteiros, depois só as letras
            for gi, px in run:
                rgb = _over(rgb, sheet[:, xs[gi]:xs[gi] + ws[gi]], tx + px - pen_dx, ty - cap_dy)
    for i in range(5):
        st = 2 if opt_on[i] else 1
        rgb = row('opcao%d' % i, st, hover == ('opt', i))
        x, y = _ints(lay['opcao%d' % i]['texto'])
        rgb = _over(rgb, ld('opcao%d%s.bmp' % (i, '_on' if st == 2 else '')), x, y)
    Bb = lay['barra']
    x0, x1 = int(Bb['inicio']), int(Bb['fim'])
    fx, fy = _ints(Bb['faixa'])
    cheia = ld('cheia.bmp')
    fw = x0 - fx + int(round(min(1, max(0, brilho)) * (x1 - x0)))
    rgb = _over(rgb, cheia[:, :max(0, min(fw, cheia.shape[1]))], fx, fy)
    lit = hover in (('minus',), ('plus',), ('bar',))
    kn = ld('puxador_hl.bmp' if lit else 'puxador.bmp')
    kcx = x0 + int(round(min(1, max(0, brilho)) * (x1 - x0)))
    kcy = int(Bb['puxador_y']) + ld('puxador.bmp').shape[0] // 2
    rgb = _over(rgb, kn, kcx - kn.shape[1] // 2, kcy - kn.shape[0] // 2)
    for key, hv in (('menos', ('minus',)), ('mais', ('plus',))):
        if hover == hv:
            q = _ints(Bb[key]); im = ld(key + '_hl.bmp')
            big = cv2.resize(im, (int(im.shape[1] * 1.1 + .5), int(im.shape[0] * 1.1 + .5)), interpolation=cv2.INTER_AREA)
            rgb = _over(rgb, big, (q[0] + q[2]) // 2 - big.shape[1] // 2, (q[1] + q[3]) // 2 - big.shape[0] // 2)
    V = lay['voltar']
    if hover == ('back',):
        rgb = _over(rgb, ld('brilho.bmp'), *_ints(V['brilho']))
        ic = ld('icone.bmp'); x, y = _ints(V['icone'])
        big = cv2.resize(ic, (int(ic.shape[1] * 1.06 + .5), int(ic.shape[0] * 1.06 + .5)), interpolation=cv2.INTER_AREA)
        rgb = _over(rgb, big, x + (ic.shape[1] - big.shape[1]) // 2, y + (ic.shape[0] - big.shape[0]) // 2)
        rgb = _over(rgb, ld('rotulo_hl.bmp'), *_ints(V['rotulo_hl']))
    else:
        rgb = _over(rgb, ld('rotulo.bmp'), *_ints(V['rotulo']))
    return rgb


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    fp = sys.argv[3] if len(sys.argv) > 3 else os.path.join(sys.argv[2], 'hd', 'letras', 'LilitaOne-Regular.ttf')
    build_video16x9(sys.argv[1], sys.argv[2], fp, cache=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cache'))
