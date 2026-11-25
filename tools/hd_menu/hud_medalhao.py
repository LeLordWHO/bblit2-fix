"""HUD com medalhões (0.15): moldura da barra, preenchimento em 6 partes e um medalhão com retrato por personagem.

Grava em bin\\hd\\hud\\medalhao, de onde o dinput.dll lê com [hud] style=1:
  <hash da silhueta>.bmp     a moldura nova no lugar da silhueta (mesmo tamanho do pacote HD: 4x a textura do jogo)
  <hash do preenchimento>.bmp  o preenchimento novo (amarelo e laranja, com as 5 divisórias)
  m_<hash da silhueta>.bmp   o medalhão (512x512) e m_<hash>.txt com "cx cy d": centro em frações da imagem da
                             silhueta (cx da esquerda, cy de cima) e diâmetro / altura dela; o mod desenha o medalhão
                             preso ao quad da silhueta.

As formas são calculadas em pixels da tela em 2560x1440 (as texturas do HUD aparecem esticadas de modo diferente na
horizontal e na vertical) com 4x4 amostras por texel. Os retratos vêm das imagens do próprio jogo: o Pernalonga do
ícone "1 jogador" (Play1.bmp) e o Taz da tela de título (brazilian.bmp), com o fundo azul tirado e ampliados pelo
Real-ESRGAN quando a sessão do ONNX é passada.
"""
import os
import numpy as np
import cv2

from hud import read_bmp32, write_bmp32   # noqa: F401  (read_bmp32 para quem importar daqui)

# silhuetas do HUD da versão PT-BR: tamanho da textura, pixels da tela (1440) por texel (do quad que o mod registra:
# 540x280 e 446,7x280), retângulo do preenchimento da barra cheia em texels (x0, x1, y0, y1; parte visível, medida numa
# captura em 2560x1440) e de que lado fica o medalhão
SIL = {
    '6153c0570df99ae9': dict(w=256, h=64, px=(2.1094, 4.375), fill=(106.19, 246.51, 31.13, 38.33), side='left'),   # Pernalonga
    '3ff28889dc2f9625': dict(w=128, h=64, px=(3.4896, 4.375), fill=(5.53, 90.36, 33.87, 41.07), side='right'),     # Taz
}
FILLS = ('16463c6abc682e5c', '6da516a4789678d7')   # preenchimentos das barras (128x8)
U0, U1 = 0.018, 0.982                              # parte do preenchimento que o PC mapeia na barra
BAR_W, BAR_H = 79 * 3.75, 31.5                     # barra cheia visível na tela em 1440 (o jogo desenha largura - 1)
FILL_QH = 42.0                                     # altura do quad do preenchimento: só as 6 linhas de cima das 8 aparecem
TAZ_MIRROR = False                                 # divisórias do Taz espelhadas ("\") — segue o preenchimento do jogo
WIDEN = 1.2                                        # o mod alarga o quad da silhueta (as pontas da moldura passam da textura)

COL = dict(dark='#1F2233', light='#F6EBD3', empty='#3A3445', yellow='#FCC22E', shine='#FFE07A', orange='#F39A1E',
           divider='#14162A', cream='#F6E7C9', blue='#6E9AB5', dots='#5A84A0', ring='#262A40')
MEDAL_D = 0.75          # diâmetro do medalhão / altura da silhueta
MEDAL_IN = 0.10         # quanto do raio do medalhão passa por cima da ponta do preenchimento
SLANT = 0.25            # inclinação da ponta de fora da barra (dx / dy)
DIV_SLANT = 0.25        # inclinação das divisórias ("/": topo para a direita)
DIV_W = 3.0             # largura das divisórias (px da tela)
BW_TOP, BW_BOT, BW_OUT = 8.0, 11.0, 5.0  # filete claro em cima e embaixo, contorno escuro (px da tela)
SS = 4                  # amostras por eixo em cada texel


def _rgb(name):
    c = COL[name]
    return np.array([int(c[i:i + 2], 16) for i in (1, 3, 5)], np.float64)


def _grid(w, h, sx, sy):
    """coordenadas na tela (px em 1440) das amostras de uma imagem w x h com sx x sy px por pixel: [h*SS, w*SS]"""
    o = (np.arange(SS) + 0.5) / SS
    xs = ((np.arange(w)[:, None] + o[None, :]).ravel()) * sx
    ys = ((np.arange(h)[:, None] + o[None, :]).ravel()) * sy
    return np.meshgrid(xs, ys)


def _cover(mask, w, h):
    return mask.reshape(h, SS, w, SS).mean(axis=(1, 3))


def _paint(rgb, a, cov, col):
    rgb[...] = rgb * (1 - cov[..., None]) + col * cov[..., None]
    a[...] = a + (1 - a) * cov


def _to_rgba(rgb, a):
    return np.dstack([np.clip(rgb + 0.5, 0, 255), np.clip(a * 255 + 0.5, 0, 255)]).astype(np.uint8)


# ---------------------------------------------------------------- medalhão: lugar em relação à silhueta
def _medal_cx0(info):
    """centro do medalhão em frações da silhueta sem alargar"""
    x0, x1 = info['fill'][:2]
    r = MEDAL_D * info['h'] * info['px'][1] / 2 / info['px'][0]          # raio em texels na horizontal
    return ((x0 - (1 - MEDAL_IN) * r) if info['side'] == 'left' else (x1 + (1 - MEDAL_IN) * r)) / info['w']


def medal_place(info):
    """(cx, cy, d, e) do .txt: centro na linha do meio do preenchimento, borda de dentro MEDAL_IN do raio sobre a
    ponta dele; cx em frações do quad já alargado por e = WIDEN"""
    y0, y1 = info['fill'][2:]
    return (_medal_cx0(info) + (WIDEN - 1) / 2) / WIDEN, (y0 + y1) / 2 / info['h'], MEDAL_D, WIDEN


def fill_tex_rect(info):
    """retângulo do preenchimento cheio na moldura nova (pixels da imagem 4x, quad alargado): x0, x1, y0, y1"""
    x0, x1, y0, y1 = info['fill']
    W = info['w'] * 4
    fx = lambda x: (x / info['w'] + (WIDEN - 1) / 2) / WIDEN * W
    return fx(x0), fx(x1), y0 * 4, y1 * 4


# ---------------------------------------------------------------- moldura da barra
def frame_texture(info, mirror=False):
    """moldura nova (4x a textura da silhueta): cápsula escura com filete claro, vazio escuro e 5 divisórias; a ponta
    de dentro some embaixo do medalhão, a de fora é inclinada. mirror = divisórias "\\" em vez de "/"."""
    w, h = info['w'] * 4, info['h'] * 4
    px0, px1 = info['px']
    X, Y = _grid(w, h, px0 * WIDEN / 4, px1 / 4)
    X = X - (WIDEN - 1) / 2 * info['w'] * px0                  # tela em relação ao quad original (o mod alarga)
    fx0, fx1 = info['fill'][0] * px0, info['fill'][1] * px0
    fy0, fy1 = info['fill'][2] * px1, info['fill'][3] * px1
    right = info['side'] == 'right'
    xc = _medal_cx0(info) * info['w'] * px0
    U = -X if right else X                                   # ao longo da barra, de dentro para fora
    f1 = -fx0 if right else fx1
    uin = -xc if right else xc
    ymid, hh = (fy0 + fy1) / 2, (fy1 - fy0) / 2 + 1
    up = ymid - Y                                            # > 0 acima da linha do meio

    def body(top, bot, end):
        iny = (Y >= ymid - hh - top) & (Y <= ymid + hh + bot)
        edge = f1 + 1 + end + SLANT * (up + hh + bot)        # embaixo da camada: `end` além do vazio; em cima, mais
        return iny & (U >= uin) & (U <= edge)

    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    _paint(rgb, a, _cover(body(BW_TOP + BW_OUT, BW_BOT + BW_OUT, BW_TOP + BW_OUT), w, h), _rgb('dark'))
    _paint(rgb, a, _cover(body(BW_TOP, BW_BOT, BW_TOP), w, h), _rgb('light'))
    inner = (np.abs(Y - ymid) <= hh) & (U >= uin) & (U <= f1 + 1)
    _paint(rgb, a, _cover(inner, w, h), _rgb('empty'))
    sd = -DIV_SLANT if mirror else DIV_SLANT
    div = np.zeros_like(inner)
    for k in range(1, 6):
        xk = fx0 + (fx1 - fx0) * k / 6
        div |= np.abs(X - xk - sd * up) <= DIV_W / 2
    _paint(rgb, a, _cover(div & inner, w, h), _rgb('divider'))
    return _to_rgba(rgb, a)


# ---------------------------------------------------------------- preenchimento
def fill_texture(mirror=False):
    """preenchimento novo (512x32 = 4x 128x8): amarelo com faixa laranja embaixo e as 5 divisórias em k/6 da barra
    cheia (a parte U0..U1 da textura é a que o PC estica na barra). Como no original, só os 3/4 de cima aparecem."""
    w, h = 512, 32
    X, Y = _grid(w, h, 1.0, 1.0)
    X = (X / w - U0) / (U1 - U0) * BAR_W
    Y = Y / h * FILL_QH
    t = Y / BAR_H
    k = np.clip((t - 0.70) / 0.06, 0, 1)[..., None]
    col = _rgb('yellow') * (1 - k) + _rgb('orange') * k
    sh = (np.clip(1 - np.abs(t - 0.17) / 0.06, 0, 1) * 0.45)[..., None]
    col = col * (1 - sh) + _rgb('shine') * sh
    sd = -DIV_SLANT if mirror else DIV_SLANT
    div = np.zeros(X.shape, bool)
    for kk in range(1, 6):
        div |= np.abs(X - BAR_W * kk / 6 - sd * (BAR_H / 2 - Y)) <= DIV_W / 2
    cov = div.astype(np.float64)[..., None]
    col = col * (1 - cov) + _rgb('divider') * cov
    rgb = col.reshape(h, SS, w, SS, 3).mean(axis=(1, 3))
    return _to_rgba(rgb, _cover(Y < BAR_H, w, h))


# ---------------------------------------------------------------- medalhão
R_IN, R_RING = 0.735, 0.775          # retrato até R_IN, anel escuro até R_RING, creme até a borda ondulada


def _edge(theta):
    return 0.88 + 0.06 * np.abs(np.cos(7 * theta)) ** 0.7            # 14 pontas arredondadas


def medal_texture(portrait, size=512):
    """medalhão: borda ondulada creme com contorno escuro, anel escuro, fundo azul com pontos e o retrato (RGBA,
    quadrado) encaixado no círculo de dentro"""
    X, Y = _grid(size, size, 1.0, 1.0)
    c = size / 2
    dx, dy = (X - c) / c, (Y - c) / c
    r, th = np.hypot(dx, dy), np.arctan2(dy, dx)
    e = _edge(th)
    rgb = np.zeros((size, size, 3)); a = np.zeros((size, size))
    _paint(rgb, a, _cover(r <= e + 0.04, size, size), _rgb('dark'))
    _paint(rgb, a, _cover(r <= e, size, size), _rgb('cream'))
    _paint(rgb, a, _cover(r <= R_RING, size, size), _rgb('ring'))
    inside = r <= R_IN
    _paint(rgb, a, _cover(inside, size, size), _rgb('blue'))
    pitch = size / 28.0
    gx, gy = (X % pitch) - pitch / 2, (Y % pitch) - pitch / 2
    dots = np.hypot(gx, gy) <= pitch * 0.2
    _paint(rgb, a, _cover(dots & inside, size, size), _rgb('dots'))
    # retrato no quadrado do círculo de dentro, recortado nele
    n = int(round(2 * R_IN * c))
    p = cv2.resize(np.ascontiguousarray(portrait), (n, n), interpolation=cv2.INTER_AREA if portrait.shape[0] > n else cv2.INTER_CUBIC)
    big = np.zeros((size, size, 4), np.float64)
    o = (size - n) // 2
    big[o:o + n, o:o + n] = p
    clip = _cover(inside, size, size)
    pa = big[..., 3] / 255.0 * clip
    rgb[...] = rgb * (1 - pa[..., None]) + big[..., :3] * pa[..., None]
    return _to_rgba(rgb, a)


# ---------------------------------------------------------------- retratos
def key_blue(rgb):
    """alfa 0..1 do personagem sobre o fundo azul dos anéis (e a sombra azul-escura): azul saturado = fundo"""
    hsv = cv2.cvtColor(np.ascontiguousarray(rgb, np.uint8), cv2.COLOR_RGB2HSV).astype(np.float64)
    hue, s, v = hsv[..., 0] * 2, hsv[..., 1] / 255, hsv[..., 2] / 255
    blue = np.clip(1 - np.maximum(np.maximum(180 - hue, hue - 255), 0) / 15, 0, 1)
    bg = blue * np.clip((s - 0.30) / 0.15, 0, 1) * np.clip((v - 0.08) / 0.10, 0, 1)
    return 1 - bg


def _clean(rgb, alpha):
    """cor das bordas = a do personagem mais próximo (tira o azul que vaza nas bordas meio transparentes)"""
    from scipy import ndimage
    core = alpha >= 0.95
    out = rgb.copy()
    if core.any() and not core.all():
        _, (iy, ix) = ndimage.distance_transform_edt(~core, return_indices=True)
        out = rgb[iy, ix]
    return np.dstack([out, np.clip(alpha * 255 + 0.5, 0, 255).astype(np.uint8)])


def _upscale(sess, rgba):
    if sess is None:
        h, w = rgba.shape[:2]
        return cv2.resize(rgba, (w * 4, h * 4), interpolation=cv2.INTER_CUBIC)
    from make_pack import esrgan
    up = esrgan(sess, np.ascontiguousarray(rgba[..., :3]))
    h, w = rgba.shape[:2]
    al = cv2.resize(rgba[..., 3], (w * 4, h * 4), interpolation=cv2.INTER_CUBIC)
    return np.dstack([up, al])


def portrait_bugs(rgb, sess=None):
    """cabeça do Pernalonga do ícone "1 jogador": fundo tirado, quadrado em volta da cabeça, ampliado"""
    al = key_blue(rgb)
    rgba = _clean(rgb, al)
    ys, xs = np.nonzero(al > 0.5)
    if not len(xs):
        return _upscale(sess, rgba)
    side = max(xs.max() - xs.min(), ys.max() - ys.min())
    cx, cy = (xs.min() + xs.max()) / 2 + 0.04 * side, (ys.min() + ys.max()) / 2 + 0.04 * side   # puxa para o rosto
    return _upscale(sess, _square(rgba, cx, cy, side))


TAZ_C, TAZ_R, TAZ_CUT_X, TAZ_CUT_Y = (405, 268), 92, 320, 184   # na tela de título (640x480): rosto do Taz; à esquerda
                                                                # de x = 320 é o Pernalonga, acima de y = 184 o título
TAZ_CUT_BOX = (427, 176, 450, 200)                              # pé do "P" de "TEMPO", que desce até perto do cabelo


def portrait_taz(rgb, sess=None):
    al = key_blue(rgb)
    yy, xx = np.indices(al.shape)
    al = al * (xx >= TAZ_CUT_X) * (yy >= TAZ_CUT_Y)
    bx0, by0, bx1, by1 = TAZ_CUT_BOX
    al = al * ~((xx >= bx0) & (xx < bx1) & (yy >= by0) & (yy < by1))
    rgba = _clean(rgb, al)
    return _upscale(sess, _square(rgba, TAZ_C[0], TAZ_C[1], 2 * TAZ_R))


def _square(rgba, cx, cy, side):
    """quadrado de lado `side` centrado em (cx, cy), com transparente onde passa da imagem"""
    n = int(round(side)); x0, y0 = int(round(cx - side / 2)), int(round(cy - side / 2))
    out = np.zeros((n, n, 4), np.uint8)
    h, w = rgba.shape[:2]
    sx0, sy0, sx1, sy1 = max(x0, 0), max(y0, 0), min(x0 + n, w), min(y0 + n, h)
    if sx1 > sx0 and sy1 > sy0:
        out[sy0 - y0:sy1 - y0, sx0 - x0:sx1 - x0] = rgba[sy0:sy1, sx0:sx1]
    return out


# ---------------------------------------------------------------- pacote
def _find(data_dir, name):
    try:
        for f in os.listdir(data_dir):
            if f.lower() == name.lower():
                return os.path.join(data_dir, f)
    except OSError:
        pass
    return None


def _load_rgb(path):
    from PIL import Image
    return np.asarray(Image.open(path).convert('RGB'))


def preview(out_dir, frames, fill, medals, frac=4 / 6):
    """prévia em 2560x1440 (só as duas pontas do HUD, como o mod desenha, com a barra em `frac`)"""
    rows = []
    for h, info in SIL.items():
        px0, px1 = info['px']
        W, H = int(round(info['w'] * px0)), int(round(info['h'] * px1))
        bg = np.zeros((H + 120, W + 240, 3)); bg[...] = (120, 135, 90)
        ox, oy = 120, 60

        def over(img, x, y, w, h):
            im = cv2.resize(img, (max(int(round(w)), 1), max(int(round(h)), 1)), interpolation=cv2.INTER_AREA).astype(np.float64)
            x, y = int(round(x)), int(round(y))
            hh, ww = im.shape[:2]
            a0, b0 = max(x, 0), max(y, 0); a1, b1 = min(x + ww, bg.shape[1]), min(y + hh, bg.shape[0])
            if a1 <= a0 or b1 <= b0: return
            sub = im[b0 - y:b1 - y, a0 - x:a1 - x]
            al = sub[..., 3:4] / 255
            bg[b0:b1, a0:a1] = bg[b0:b1, a0:a1] * (1 - al) + sub[..., :3] * al
        over(frames[h], ox - (WIDEN - 1) / 2 * W, oy, W * WIDEN, H)
        fx0, fx1, fy0, fy1 = info['fill']
        full = (fx1 - fx0) * px0; shown = full * frac
        a, b = int(U0 * fill.shape[1]), int(U1 * fill.shape[1])
        if info['side'] == 'left':
            part = fill[:, a:a + int((b - a) * frac)]; x = ox + fx0 * px0
        else:
            part = fill[:, b - int((b - a) * frac):b]; x = ox + fx1 * px0 - shown
        over(part, x, oy + fy0 * px1, shown, (fy1 - fy0) * px1)
        cx, cy, d, e = medal_place(info)
        side = d * H
        over(medals[h], ox - (e - 1) / 2 * W + cx * W * e - side / 2, oy + cy * H - side / 2, side, side)
        rows.append(bg)
    Wm = max(r.shape[1] for r in rows)
    img = np.concatenate([np.pad(r, ((0, 0), (0, Wm - r.shape[1]), (0, 0))) for r in rows], 0)
    cv2.imwrite(os.path.join(out_dir, 'medalhao_previa.png'), np.clip(img + 0.5, 0, 255).astype(np.uint8)[..., ::-1])


def build_medalhao_pack(bin_dir, data_dir, sess, log=print):
    """grava o pacote dos medalhões; sem os retratos (Play1.bmp e brazilian.bmp na pasta data) não grava nada"""
    p1, pt = _find(data_dir, 'Play1.bmp'), _find(data_dir, 'brazilian.bmp')
    if not p1 or not pt:
        log('HUD com medalhões: Play1.bmp ou brazilian.bmp não encontrado em %s (fica o HUD de antes)' % data_dir)
        return 0
    portraits = {'6153c0570df99ae9': portrait_bugs(_load_rgb(p1), sess), '3ff28889dc2f9625': portrait_taz(_load_rgb(pt), sess)}
    out = os.path.join(bin_dir, 'hd', 'hud', 'medalhao')
    os.makedirs(out, exist_ok=True)
    n, frames, medals = 0, {}, {}
    for h, info in SIL.items():
        frames[h] = frame_texture(info, mirror=TAZ_MIRROR and info['side'] == 'right')
        write_bmp32(os.path.join(out, h + '.bmp'), frames[h]); n += 1
        medals[h] = medal_texture(portraits[h])
        write_bmp32(os.path.join(out, 'm_%s.bmp' % h), medals[h]); n += 1
        with open(os.path.join(out, 'm_%s.txt' % h), 'w') as f:
            f.write('%.4f %.4f %.4f %.3f\n' % medal_place(info))
    fill = fill_texture()
    for h in FILLS:
        write_bmp32(os.path.join(out, h + '.bmp'), fill); n += 1
    preview(out, frames, fill, medals)
    log('HUD com medalhões: %d imagens em %s' % (n, out))
    return n
