"""Tela de Controles em 16:9 a partir de uma imagem ilustrada (a do usuário; nada dela vai para o repositório).

A imagem (1344x756) é ampliada 2x com o Real-ESRGAN. Saem do fundo o título, os rótulos, as opções com as caixinhas, os
nomes das ações e as teclas; ficam o painel em degrau com a moldura e o joystick. O título volta nítido no fundo; os
rótulos, as opções (marcada, desmarcada e apagada), os nomes das ações (normal e dourado), as caixinhas, as faixas e o
Voltar viram imagens à parte. O mod escreve as teclas que o jogo usa e escolhe o que mostrar em cada uma das três
telas (Jogador 1 e 2 no teclado, joystick). Tudo em bin/hd/controles16x9 com um layout.ini.

Uso: python controles16x9.py <imagem 16:9> <pasta bin do jogo> [fonte .ttf]
"""
import os
import sys
import numpy as np
import cv2
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hud import write_bmp32, read_bmp32   # noqa: E402
from menu16x9 import (ring_center, label_mask, erase, nonblue_sprite, glow_sprite, premul, render_label, _over,   # noqa: E402
                      rebuild_core, polar_fill, REF_W)

ACOES = ['Correr', 'Recuar', 'Esquerda', 'Direita', 'Saltar', 'Chutar', 'Ponta dos pés / Careta', 'Chamar Herói',
         'Mudar de Herói', 'Ação', 'Visão Primeira Pessoa', 'Câmera para a esquerda', 'Câmera para a direita']
OPCOES = ['Jogador 1', 'Jogador 2', 'Teclado', 'Joystick']
ROTULOS = ['Jogador configurar:', 'Tipo de controle:']

# caixas na imagem de referência (1344x756), medidas na arte; as larguras e os topos são os das letras (preenchimento, sem o
# contorno escuro)
CTL = {
    'ref': (1344, 756),
    'titulo': {'text': 'CONTROLES', 'box': (518, 16, 826, 70), 'topo': 22, 'largura': 294,
               'colors': ((248, 204, 112), (226, 152, 70))},
    'joystick': (218, 40, 402, 226),
    'painel': [(136, 172, 1208, 598), (494, 80, 1208, 721)],      # as duas partes do degrau, com a moldura
    'rotulos': [{'nome': ROTULOS[0], 'box': (170, 249, 494, 297), 'x': 176, 'topo': 255},
                {'nome': ROTULOS[1], 'box': (170, 424, 442, 471), 'x': 176, 'topo': 430}],
    'rotulo_largura': 312,                                        # "Jogador configurar:" 
    'opcoes': [{'nome': OPCOES[0], 'caixa': (208, 282, 262, 336), 'texto': (258, 292, 420, 342), 'quadrado': (225, 299)},
               {'nome': OPCOES[1], 'caixa': (208, 338, 262, 384), 'texto': (258, 343, 424, 392), 'quadrado': (226, 347)},
               {'nome': OPCOES[2], 'caixa': (208, 458, 262, 512), 'texto': (258, 466, 392, 512), 'quadrado': (225, 475)},
               {'nome': OPCOES[3], 'caixa': (208, 514, 262, 560), 'texto': (258, 518, 400, 566), 'quadrado': (226, 522)}],
    'quadrado': 24,                                               # lado da caixinha
    'opcao_x': 263, 'opcao_largura': 154, 'opcao_topo': (304, 351, 478, 525),   # "Jogador 2"; topo das letras
    'voltar': {'nome': 'Voltar', 'icone': (228, 600, 336, 688), 'rotulo': (218, 706, 332, 748), 'topo': 713, 'largura': 99},
    'linhas': {'nome_x': 578, 'y0': 114.0, 'passo': 47.4, 'tecla_fim': 1128, 'tecla_x0': 985, 'faixa': (562, 1150),
               'area': (568, 94, 1142, 712), 'largura_nome': 380, 'largura_tecla': 104},   # "Câmera para a esquerda", "DOWN"
    'aviso': {'centro': (852, 737), 'largura': 700},
    'cor_nomes': ((248, 202, 120), (240, 188, 104)),
    'cor_nomes_hl': ((255, 240, 140), (255, 196, 50)),
    'cor_rotulos': ((233, 125, 100), (226, 114, 94)),
    'cor_on': ((122, 232, 248), (104, 220, 240)),
    'cor_normal': ((255, 255, 255), (238, 240, 246)),
    'cor_off': ((150, 156, 172), (126, 132, 150)),
    'cor_voltar': ((236, 102, 76), (230, 92, 68)),
}


def _fill_box(pm):
    """caixa (x0, y0, x1, y1) das letras (o preenchimento claro, sem o contorno escuro) de um RGBA pré-multiplicado"""
    a = pm[..., 3].astype(np.float32)
    rgb = pm[..., :3].astype(np.float32) / np.maximum(a[..., None], 1) * 255
    lum = rgb.max(2)
    ys, xs = np.where((a > 160) & (lum > 110))
    if not len(xs):
        return 0, 0, pm.shape[1], pm.shape[0]
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1


def fit_label(text, target, font_path, colors, hl=False, by='w'):
    """rótulo cujas letras (o preenchimento, sem o contorno) têm target px de largura (by='w') ou de altura (by='h');
    devolve a imagem, a letra (cap) usada e a caixa das letras na imagem. A largura medida na arte é a medida mais
    firme (a altura muda com acento, perna e brilho)"""
    i = 2 if by == 'w' else 3
    cap = target * (0.75 if by == 'h' else 0.12)
    for _ in range(3):
        img, _top = render_label(text, cap, font_path, hl, colors=colors)
        fb = _fill_box(img)
        size = fb[i] - fb[i - 2]
        if size <= 0:
            break
        cap *= target / size
    img, _top = render_label(text, cap, font_path, hl, colors=colors)
    return img, cap, _fill_box(img)


def key_cap(font_path, text, width):
    """altura da maiúscula (H) da fonte em que text tem as letras com width px de largura (as teclas do mod)"""
    probe = ImageFont.truetype(font_path, 200)
    l, t, r, b = probe.getbbox(text)
    size = 200 * width / max(1, r - l)
    font = ImageFont.truetype(font_path, max(6, int(round(size))))
    hb = font.getbbox('H')
    return hb[3] - hb[1]


def _band(w, h, rgb, alpha):
    """faixa de cantos redondos (RGBA pré-multiplicado), alfa máximo alpha, borda suave"""
    r = h / 2.0
    y, x = np.mgrid[0:h, 0:w].astype(np.float32) + 0.5
    cx = np.clip(x, r, w - r)
    d = np.hypot(x - cx, y - r)
    a = np.clip(r - d + 0.5, 0, 1) * alpha
    a *= np.clip(np.minimum(x, w - x) / (0.15 * w), 0, 1) * 0.5 + 0.5   # some um pouco nas pontas
    return premul(np.full((h, w, 3), rgb, np.float32), a)


def _scale(b, s):
    return tuple(int(round(v * s)) for v in b)


def build_controles16x9(ref_path, bin_dir, font_path, log=print, cache=None):
    """pacote bin/hd/controles16x9; cache = pasta do modelo Real-ESRGAN (None: Lanczos, para os testes)"""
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
    k = w / CTL['ref'][0]                                         # da referência para o fundo (2 na arte 1344)
    sx = w / REF_W
    S = lambda b: _scale(b, k)   # noqa: E731
    log('controles 16:9: imagem ampliada para %dx%d' % (w, h))

    # máscaras: painel (com a moldura), miolo do painel, joystick
    panel = np.zeros((h, w), np.uint8)
    for b in CTL['painel']:
        x0, y0, x1, y1 = S(b)
        panel[y0:y1, x0:x1] = 1
    m = max(4, int(round(8 * k)))
    inner = cv2.erode(panel, np.ones((2 * m + 1, 2 * m + 1), np.uint8)).astype(bool)
    panel = panel.astype(bool)
    jb = S(CTL['joystick'])
    keep = np.zeros((h, w), bool)
    ja = nonblue_sprite(img, jb, 40) > 0.5
    keep[jb[1]:jb[3], jb[0]:jb[2]] = ja
    tbox, vi, vl = S(CTL['titulo']['box']), S(CTL['voltar']['icone']), S(CTL['voltar']['rotulo'])
    content = panel.copy()
    for b in (jb, tbox, vi, vl):
        content[b[1]:b[3], b[0]:b[2]] = True
    center = ring_center(img, content)
    log('controles 16:9: centro dos anéis em %.0f, %.0f' % center)

    rgb = img.astype(np.int16)
    lum = (rgb[..., 0] * 3 + rgb[..., 1] * 6 + rgb[..., 2]) // 10
    core = (rgb[..., 0] > rgb[..., 2]) | (lum > 140)            # letras laranja, vermelhas, brancas e azul-claro
    # 1) título e nome do Voltar, nos anéis de fora
    out_t = label_mask(img, tbox, keep, sx) | label_mask(img, vl, keep, sx)
    rect_o = np.zeros((h, w), bool)
    for q in (tbox, vl):
        rect_o[max(0, q[1] - m):q[3] + m, max(0, q[0] - m):q[2] + m] = True
    plate = erase(img, out_t, ~content & ~rect_o, center, keep, np.zeros((h, w), bool), sx)
    # 2) dentro do painel: rótulos, opções com as caixinhas, nomes e teclas
    boxes = [S(r['box']) for r in CTL['rotulos']] + [S(o['caixa']) for o in CTL['opcoes']] + \
            [S(o['texto']) for o in CTL['opcoes']] + [S(CTL['linhas']['area'])]
    in_t = np.zeros((h, w), bool)
    busy = np.zeros((h, w), bool)
    for b in boxes:
        in_t |= label_mask(plate, b, keep, sx, core=core)
        busy[max(0, b[1] - m):b[3] + m, max(0, b[0] - m):b[2] + m] = True
    in_t &= inner
    # fonte: o miolo do painel entre as linhas de texto (as caixas cobrem quase todo o painel, e perto do centro dos
    # anéis um raio sem fonte nenhuma ficaria como estava)
    near_t = cv2.dilate(in_t.astype(np.uint8), np.ones((2 * m + 1, 2 * m + 1), np.uint8)) > 0
    src = inner & ~near_t & ~keep
    del busy
    # perto do centro dos anéis o texto cobre todos os ângulos de um raio (sem fonte, o polar deixaria o texto): o
    # disco do meio é refeito pelo perfil dos anéis (mediana dos pixels azuis de cada raio)
    yy, xx = np.mgrid[0:h, 0:w]
    rr = np.hypot(xx - center[0], yy - center[1]).astype(np.int32)
    rmax = int(min(260 * k, rr[~inner].min() - 10 * k)) if (~inner).any() else int(260 * k)
    cnt = np.bincount(rr[src], minlength=rmax + 1)[:rmax + 1]
    circ = np.maximum(1.0, 2 * np.pi * np.arange(rmax + 1))
    poor = np.where(cnt / circ < 0.05)[0]
    if len(poor):
        R = int(poor.max() + 8 * k)
        plate = rebuild_core(plate, center, R, keep | ~inner, feather=max(4, int(8 * k)))
        log('controles 16:9: disco do meio refeito até o raio %d' % R)
    # só os anéis (o polar segue a luz ao longo de cada anel); a diferença completada por inpaint, como no erase,
    # deixava blocos no painel onde as linhas de texto eram compridas
    model = polar_fill(plate, in_t, src, center).astype(np.float32)
    fe = max(1.0, 4.0 * sx)
    wgt = (np.clip(cv2.distanceTransform(in_t.astype(np.uint8), cv2.DIST_L2, 5) / fe, 0, 1))[..., None]
    plate = np.clip(plate.astype(np.float32) * (1 - wgt) + model * wgt + 0.5, 0, 255).astype(np.uint8)

    # título nítido no fundo
    T = CTL['titulo']
    lab, _cap, fb = fit_label(T['text'], T['largura'] * k, font_path, T['colors'])
    cx = (tbox[0] + tbox[2]) / 2
    plate = _over(plate, lab, int(round(cx - (fb[0] + fb[2]) / 2)), int(round(T['topo'] * k - fb[1])))

    out = os.path.join(bin_dir, 'hd', 'controles16x9')
    os.makedirs(out, exist_ok=True)
    write_bmp32(os.path.join(out, 'fundo.bmp'), np.concatenate([plate, np.full((h, w, 1), 255, np.uint8)], 2))

    L = CTL['linhas']
    name_x, pitch = int(round(L['nome_x'] * k)), L['passo'] * k
    y0 = int(round(L['y0'] * k))
    lines = ['; Controles 16:9 (tools/hd_menu/controles16x9.py): posições em pixels de fundo.bmp',
             '[fundo]', 'w=%d' % w, 'h=%d' % h, 'centro=%.0f,%.0f' % center]
    # nomes das ações: a mesma letra para todos ("Câmera para a esquerda" na largura da arte), cap no meio da vaga
    _i, ncap, _fb = fit_label(ACOES[11], L['largura_nome'] * k, font_path, CTL['cor_nomes'])
    acts = []
    for a, nome in enumerate(ACOES):
        im, top = render_label(nome, ncap, font_path, False, colors=CTL['cor_nomes'])
        hl, _t = render_label(nome, ncap, font_path, False, colors=CTL['cor_nomes_hl'])
        fb = _fill_box(im)
        write_bmp32(os.path.join(out, 'acao%02d.bmp' % a), im)
        write_bmp32(os.path.join(out, 'acao%02d_hl.bmp' % a), hl)
        acts.append((nome, -fb[0], -int(round(ncap / 2 + top))))
    band_h = int(round(pitch * 0.9))
    bx0, bx1 = int(round(L['faixa'][0] * k)), int(round(L['faixa'][1] * k))
    write_bmp32(os.path.join(out, 'faixa.bmp'), _band(bx1 - bx0, band_h, (255, 255, 255), 0.22))
    write_bmp32(os.path.join(out, 'faixa_dourada.bmp'), _band(bx1 - bx0, band_h, (255, 196, 60), 0.50))
    kcap = key_cap(font_path, 'DOWN', L['largura_tecla'] * k)     # a mesma largura do "DOWN" da arte
    lines += ['[linhas]', 'nome_x=%d' % name_x, 'tecla_x0=%d' % int(round(L['tecla_x0'] * k)),
              'tecla_fim=%d' % int(round(L['tecla_fim'] * k)), 'y=%d' % y0, 'passo=%d' % int(round(pitch)),
              'letra=%d' % kcap, 'faixa=%d,%d,%d' % (bx0, bx1, band_h)]
    for a, (nome, dx, dy) in enumerate(acts):
        lines += ['[acao%d]' % a, 'nome=%s' % nome, 'desloc=%d,%d' % (dx, dy)]

    # rótulos (mesma letra para os dois)
    _i, rcap, _fb = fit_label(ROTULOS[0], CTL['rotulo_largura'] * k, font_path, CTL['cor_rotulos'])
    for i, r in enumerate(CTL['rotulos']):
        im, top = render_label(r['nome'], rcap, font_path, False, colors=CTL['cor_rotulos'])
        fb = _fill_box(im)
        write_bmp32(os.path.join(out, 'rotulo%d.bmp' % i), im)
        lines += ['[rotulo%d]' % i, 'nome=%s' % r['nome'],
                  'pos=%d,%d' % (int(round(r['x'] * k)) - fb[0], int(round(r['topo'] * k)) - fb[1])]

    # caixinhas: a vazia da opção 1, a marcada da opção 0, no mesmo recorte em volta do quadrado
    q = CTL['quadrado']
    def box_sprite(o):
        sx0, sy0 = o['quadrado']
        cb = S((sx0 - 6, sy0 - 10, sx0 + q + 10, sy0 + q + 12))   # sem a perna do g do rótulo de cima
        a = nonblue_sprite(img, cb, 40)
        cut = S((sx0 + 12, sy0 - 4))                              # acima e à esquerda do quadrado: só o rótulo de
        a[:max(0, cut[1] - cb[1]), :max(0, cut[0] - cb[0])] = 0    # cima (o traço do "✓" sobe à direita)
        return premul(img[cb[1]:cb[3], cb[0]:cb[2]].astype(np.float32), a), cb
    on, _cb = box_sprite(CTL['opcoes'][0])
    off, _cb = box_sprite(CTL['opcoes'][1])
    write_bmp32(os.path.join(out, 'caixa_on.bmp'), on)
    write_bmp32(os.path.join(out, 'caixa.bmp'), off)
    _i, ocap, _fb = fit_label(OPCOES[1], CTL['opcao_largura'] * k, font_path, CTL['cor_normal'])
    for i, o in enumerate(CTL['opcoes']):
        ims = {}
        for suf, col in (('', CTL['cor_normal']), ('_on', CTL['cor_on']), ('_off', CTL['cor_off'])):
            ims[suf], top = render_label(o['nome'], ocap, font_path, False, colors=col)
            write_bmp32(os.path.join(out, 'opcao%d%s.bmp' % (i, suf)), ims[suf])
        fb = _fill_box(ims[''])
        sx0, sy0 = o['quadrado']
        ty = int(round(CTL['opcao_topo'][i] * k))                 # topo das letras na arte
        tx = int(round(CTL['opcao_x'] * k))
        box = S((sx0 - 6, sy0 - 10, sx0 + q + 10, sy0 + q + 12))
        area = (box[0], min(box[1], ty) - 4, tx + (fb[2] - fb[0]) + 8, max(box[3], ty + (fb[3] - fb[1])) + 4)
        lines += ['[opcao%d]' % i, 'nome=%s' % o['nome'], 'caixa=%d,%d' % (box[0], box[1]),
                  'texto=%d,%d' % (tx - fb[0], ty - fb[1]), 'area=%d,%d,%d,%d' % area]

    # aviso de espera
    A = CTL['aviso']
    lines += ['[aviso]', 'centro=%d,%d' % _scale(A['centro'], k), 'letra=%d' % int(round(kcap * 0.82)),
              'largura=%d' % int(round(A['largura'] * k))]

    # Voltar: como no Som
    V = CTL['voltar']
    a = nonblue_sprite(img, vi, 40)
    write_bmp32(os.path.join(out, 'icone.bmp'), premul(img[vi[1]:vi[3], vi[0]:vi[2]].astype(np.float32), a))
    vg, vpad = glow_sprite(a, grow=max(3, int(10 * sx)), blur=max(2, int(14 * sx)), strength=1.0)
    write_bmp32(os.path.join(out, 'brilho.bmp'), vg)
    lbl, vcap, vfb = fit_label(V['nome'], V['largura'] * k, font_path, CTL['cor_voltar'])
    lhl, _t = render_label(V['nome'], vcap, font_path, True)
    write_bmp32(os.path.join(out, 'rotulo.bmp'), lbl)
    write_bmp32(os.path.join(out, 'rotulo_hl.bmp'), lhl)
    hfb = _fill_box(lhl)
    lcx = (vl[0] + vl[2]) / 2
    ly = int(round(V['topo'] * k))
    ly = min(ly, h - (lbl.shape[0] - vfb[1]))                     # dentro da tela
    area = (min(vi[0], vl[0]), vi[1], max(vi[2], vl[2]), vl[3])
    lines += ['[voltar]', 'nome=%s' % V['nome'], 'icone=%d,%d' % (vi[0], vi[1]),
              'brilho=%d,%d' % (vi[0] - vpad, vi[1] - vpad),
              'rotulo=%d,%d' % (int(round(lcx - (vfb[0] + vfb[2]) / 2)), ly - vfb[1]),
              'rotulo_hl=%d,%d' % (int(round(lcx - (hfb[0] + hfb[2]) / 2)), ly - hfb[1]),
              'area=%d,%d,%d,%d' % area]
    with open(os.path.join(out, 'layout.ini'), 'w', encoding='latin-1', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')
    log('controles 16:9: pacote em %s' % out)
    return out


# ---------------------------------------------------------------- prévia (as mesmas regras do mod)
def read_layout(pack_dir):
    lay, sec = {}, None
    for ln in open(os.path.join(pack_dir, 'layout.ini'), encoding='latin-1'):
        ln = ln.strip()
        if not ln or ln.startswith(';'):
            continue
        if ln.startswith('['):
            sec = ln[1:-1]; lay[sec] = {}
        elif '=' in ln and sec:
            kk, v = ln.split('=', 1); lay[sec][kk] = v
    return lay


def _ints(v):
    return [int(x) for x in v.split(',')]


def _put(rgb, pm, x, y):
    return _over(rgb, pm, int(x), int(y))


def _text(rgb, text, cap, font_path, right=None, cx=None, cy=0, max_w=None, color=(255, 255, 255)):
    """texto com contorno escuro (como o mod: GDI com 8 deslocamentos), cap = altura da maiúscula"""
    probe = ImageFont.truetype(font_path, 200)
    l, t, r, b = probe.getbbox('H')
    size = max(6, int(round(200 * cap / max(1, b - t))))
    font = ImageFont.truetype(font_path, size)
    tw = font.getlength(text)
    if max_w and tw > max_w:
        size = max(6, int(size * max_w / tw)); font = ImageFont.truetype(font_path, size); tw = font.getlength(text)
        cap = cap * size / max(1, int(round(200 * cap / max(1, b - t))))
    ht = font.getbbox('H')
    x = (right - tw) if right is not None else (cx - tw / 2)
    y = cy - (ht[1] + ht[3]) / 2
    im = Image.fromarray(rgb)
    d = ImageDraw.Draw(im)
    o = max(1, int(round(cap / 12)))
    for dx in (-o, 0, o):
        for dy in (-o, 0, o):
            if dx or dy:
                d.text((x + dx, y + dy), text, font=font, fill=(16, 20, 44))
    d.text((x, y), text, font=font, fill=color)
    return np.asarray(im)


def previa(pack_dir, keys, menu, hover=None, waiting=None, warn=None, font_path=None):
    """a tela como o mod a desenha, no tamanho do fundo. keys = tecla de cada vaga (em ordem); menu 2, 5 ou 6;
    hover = ('row', vaga) | ('opt', k) | ('back',); waiting = vaga esperando a tecla; warn = aviso do jogo"""
    lay = read_layout(pack_dir)
    ld = lambda f: read_bmp32(os.path.join(pack_dir, f))   # noqa: E731
    rgb = np.asarray(Image.open(os.path.join(pack_dir, 'fundo.bmp')).convert('RGB')).copy()
    L = lay['linhas']
    y0, pitch, cap = int(L['y']), int(L['passo']), int(L['letra'])
    bx0, bx1, bh = _ints(L['faixa'])
    name_x, kx0, kend = int(L['nome_x']), int(L['tecla_x0']), int(L['tecla_fim'])
    first = 4 if menu == 6 else 0
    nrows = 13 - first
    wait_ok = waiting is not None and warn
    for s in range(nrows):
        a, cy = first + s, y0 + s * pitch
        hl = wait_ok and s == waiting
        if hl:
            rgb = _put(rgb, ld('faixa_dourada.bmp'), bx0, cy - bh // 2)
        elif hover == ('row', s) and a != 10:
            rgb = _put(rgb, ld('faixa.bmp'), bx0, cy - bh // 2)
        dx, dy = _ints(lay['acao%d' % a]['desloc'])
        rgb = _put(rgb, ld('acao%02d%s.bmp' % (a, '_hl' if hl else '')), name_x + dx, cy + dy)
        if s < len(keys) and keys[s] and font_path:
            rgb = _text(rgb, keys[s], cap, font_path, right=kend, cy=cy, max_w=kend - kx0)
    for i in range(2):
        x, y = _ints(lay['rotulo%d' % i]['pos'])
        rgb = _put(rgb, ld('rotulo%d.bmp' % i), x, y)
    for i in range(4):
        o = lay['opcao%d' % i]
        on = {2: (0, 2), 5: (1, 2), 6: (0, 3)}.get(menu, ())
        vis = not (menu == 5 and i == 3)
        st = 0 if not vis else (2 if i in on else 1)
        bx, by = _ints(o['caixa'])
        box = ld('caixa_on.bmp' if st == 2 else 'caixa.bmp')
        if st == 0:
            box = (box.astype(np.float32) * 0.5).astype(np.uint8)
        rgb = _put(rgb, box, bx, by)
        tx, ty = _ints(o['texto'])
        rgb = _put(rgb, ld('opcao%d%s.bmp' % (i, {2: '_on', 1: '', 0: '_off'}[st])), tx, ty)
    V = lay['voltar']
    if hover == ('back',):
        rgb = _put(rgb, ld('brilho.bmp'), *_ints(V['brilho']))
    if hover == ('back',):                                         # a mão fica no fundo; realçada, 6% maior por cima
        ic = ld('icone.bmp'); x, y = _ints(V['icone'])
        big = cv2.resize(ic, (int(ic.shape[1] * 1.06 + .5), int(ic.shape[0] * 1.06 + .5)), interpolation=cv2.INTER_AREA)
        rgb = _put(rgb, big, x + (ic.shape[1] - big.shape[1]) // 2, y + (ic.shape[0] - big.shape[0]) // 2)
    rgb = _put(rgb, ld('rotulo_hl.bmp' if hover == ('back',) else 'rotulo.bmp'), *_ints(V[('rotulo_hl' if hover == ('back',) else 'rotulo')]))
    if wait_ok and font_path:
        A = lay['aviso']
        cx, cy = _ints(A['centro'])
        rgb = _text(rgb, warn, int(A['letra']), font_path, cx=cx, cy=cy, max_w=int(A['largura']), color=(255, 236, 150))
    return rgb


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    fp = sys.argv[3] if len(sys.argv) > 3 else os.path.join(sys.argv[2], 'hd', 'letras', 'LilitaOne-Regular.ttf')
    build_controles16x9(sys.argv[1], sys.argv[2], fp, cache=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cache'))
