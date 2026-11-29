"""HUD com medalhões (0.15): moldura da barra, preenchimento em 6 partes, um medalhão com retrato por personagem e
o relógio de bolso no lugar do espelho. Visual da "Opção 1" do Night (anel dourado, degradê, brilho).

Grava em bin\\hd\\hud\\medalhao, de onde o dinput.dll lê:
  <hash da silhueta>.bmp       a moldura nova no lugar da silhueta (mesmo tamanho do pacote HD: 4x a textura do jogo)
  <hash do preenchimento>.bmp  o preenchimento novo (degradê vermelho -> amarelo, com as 5 divisórias)
  <hash do espelho>.bmp        o relógio de bolso (normal e riscado)
  m_<hash da silhueta>.bmp     o medalhão (512x512) e m_<hash>.txt com "cx cy d e": centro em frações da imagem da
                               silhueta alargada (cx da esquerda, cy de cima), diâmetro / altura dela e quanto o mod
                               alarga o quad da silhueta; o mod desenha o medalhão preso a esse quad.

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
FILLS = {'16463c6abc682e5c': False, '6da516a4789678d7': True}   # preenchimentos (128x8): o 2º é o do Taz (degradê espelhado)
MIRRORS = {'81186b738d5b2629': False, 'c71b14dfca3365ce': True}  # espelho (32x32) e espelho riscado: viram o relógio
MIRROR_PX = (2.796, 4.473)                         # pixels da tela (1440) por texel do espelho (quad de 86,25x138 com s, t 0,018..0,982)
U0, U1 = 0.018, 0.982                              # parte do preenchimento que o PC mapeia na barra
BAR_W, BAR_H = 79 * 3.75, 31.5                     # barra cheia visível na tela em 1440 (o jogo desenha largura - 1)
FILL_QH = 42.0                                     # altura do quad do preenchimento: só as 6 linhas de cima das 8 aparecem
WIDEN = 1.2                                        # o mod alarga o quad da silhueta (as pontas da moldura passam da textura)

COL = dict(outline='#2A1E12', gold_hi='#FFE89A', gold='#F2B630', gold_lo='#B0701A', empty='#2B2533', groove='#4A4058',
           red='#E5392B', orange='#F7931E', yellow='#FFD43A', shine='#FFF6C8', fill_div='#7A2E10',
           blue_c='#8CC4EA', blue_e='#2F6DA6', face='#FFF8E6', hand='#2A1E12', cross='#E8231E',
           rib_hi='#FFF0C6', rib_lo='#E9C47E', rib_tail='#C9934A', rib_fold='#8E5F2A',
           car_hi='#FFA83C', car_lo='#E2621A', car_line='#B5480F', leaf='#5BBF3A', leaf_lo='#2E8B2E',
           leaf_mid='#2DB81A', leaf_hi='#8CEB55')
MEDAL_D = 0.75          # diâmetro do medalhão / altura da silhueta
MEDAL_IN = -0.02        # borda do medalhão em relação à ponta do preenchimento (negativo: um pouco antes, o preenchimento
                        # é desenhado depois do medalhão e não pode passar por cima dele)
DIV_SLANT = 0.20        # inclinação das divisórias ("/": topo para a direita)
BW, BW_OUT = 6.0, 3.0   # borda dourada e contorno escuro da barra (px da tela)
SS = 4                  # amostras por eixo em cada texel
# barra do poder (0.15.1): azul A1 da ponta do medalhão à de fora, faixa de 3/4 da altura visível da vida, 54 px (1440)
# abaixo da linha da vida (registros do jogo: y 0x1f contra 0x16 = 9 unidades x 6 px; medido na captura de VICA01 com
# o poder: a faixa do jogo fica centrada em 308,5 e a ponta azul desenhada a 52,5 ficava 1,5 px acima dela)
POWER_L, POWER_R = np.array([20.0, 70, 200]), np.array([110.0, 215, 255])
POWER_H = 0.75
POWER_DY_PX = 54.0


def _rgb(name):
    c = COL[name]
    return np.array([int(c[i:i + 2], 16) for i in (1, 3, 5)], np.float64)


def _mix(a, b, t):
    t = np.clip(t, 0, 1)[..., None]
    return _rgb(a) * (1 - t) + _rgb(b) * t


def _grid(w, h, sx, sy):
    """coordenadas na tela (px em 1440) das amostras de uma imagem w x h com sx x sy px por pixel: [h*SS, w*SS]"""
    o = (np.arange(SS) + 0.5) / SS
    xs = ((np.arange(w)[:, None] + o[None, :]).ravel()) * sx
    ys = ((np.arange(h)[:, None] + o[None, :]).ravel()) * sy
    return np.meshgrid(xs, ys)


def _down(a, w, h):
    """média das SS x SS amostras de cada pixel (máscara -> cobertura, ou cor por amostra -> cor)"""
    a = np.asarray(a, np.float64)
    return a.reshape(h, SS, w, SS, *a.shape[2:]).mean(axis=(1, 3))


def _layer(rgb, a, mask, col, w, h):
    """pinta `col` (cor única ou cor por amostra) onde `mask`, com borda suave"""
    cov = _down(mask, w, h)
    if np.ndim(col) == 1:
        c = col
    else:   # cor por amostra: média só das amostras cobertas
        m = mask[..., None].astype(np.float64)
        c = _down(col * m, w, h) / np.maximum(_down(m, w, h), 1e-9)
    rgb[...] = rgb * (1 - cov[..., None]) + c * cov[..., None]
    a[...] = a + (1 - a) * cov


def _to_rgba(rgb, a, premul=True):
    """RGBA de 8 bits. _layer guarda a cor já multiplicada pela cobertura: aqui ela volta à cor de verdade (o jogo
    mistura com alfa simples; sem isso a borda suave escurece). premul=False: a cor já é a de verdade."""
    if premul:
        rgb = np.where(a[..., None] > 1e-6, rgb / np.maximum(a, 1e-6)[..., None], 0)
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
def _frame_axes(info):
    """eixos da moldura nova (imagem 4x da silhueta, quad alargado), em px da tela em 1440: X, Y das amostras, U ao
    longo da barra (de dentro para fora), uin (centro do medalhão em U), f1 (ponta de fora do vazio), linha e meia
    altura do vazio da vida (ymid, hh), começo e fim do preenchimento do jogo em X (fx0, fx1)"""
    w, h = info['w'] * 4, info['h'] * 4
    px0, px1 = info['px']
    X, Y = _grid(w, h, px0 * WIDEN / 4, px1 / 4)
    X = X - (WIDEN - 1) / 2 * info['w'] * px0                  # tela em relação ao quad original (o mod alarga)
    fx0, fx1 = info['fill'][0] * px0, info['fill'][1] * px0
    fy0, fy1 = info['fill'][2] * px1, info['fill'][3] * px1
    right = info['side'] == 'right'
    xc = _medal_cx0(info) * info['w'] * px0
    U = -X if right else X
    return dict(w=w, h=h, X=X, Y=Y, U=U, right=right, fx0=fx0, fx1=fx1, uin=-xc if right else xc,
                f1=(-fx0 if right else fx1) + 1, ymid=(fy0 + fy1) / 2, hh=(fy1 - fy0) / 2 + 1)


def _capsule(g, ymid, hh, f1, ext):
    """retângulo de uin até f1 e meia-lua de raio hh + ext depois (a ponta de fora redonda)"""
    U, Y, r = g['U'], g['Y'], hh + ext
    return (U >= g['uin']) & (((U <= f1) & (np.abs(Y - ymid) <= r)) | (np.hypot(np.maximum(U - f1, 0), Y - ymid) <= r))


def frame_texture(info, mirror=False):
    """moldura nova (4x a textura da silhueta): cápsula com borda dourada e contorno escuro, vazio escuro com 5
    divisórias; a ponta de dentro some embaixo do medalhão, a de fora é redonda. mirror = divisórias "\\"."""
    g = _frame_axes(info)
    w, h, X, Y, U, uin, f1, ymid, hh = (g[k] for k in ('w', 'h', 'X', 'Y', 'U', 'uin', 'f1', 'ymid', 'hh'))
    fx0, fx1 = g['fx0'], g['fx1']
    capsule = lambda ext: _capsule(g, ymid, hh, f1, ext)

    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    _layer(rgb, a, capsule(BW + BW_OUT), _rgb('outline'), w, h)
    t = (Y - (ymid - hh - BW)) / (2 * (hh + BW))             # 0 em cima, 1 embaixo da borda
    gold = np.where((t < 0.45)[..., None], _mix('gold_hi', 'gold', t / 0.45), _mix('gold', 'gold_lo', (t - 0.45) / 0.55))
    _layer(rgb, a, capsule(BW), gold, w, h)
    inner = (np.abs(Y - ymid) <= hh) & (U >= uin) & (U <= f1)
    _layer(rgb, a, inner, _rgb('empty'), w, h)
    sd = -DIV_SLANT if mirror else DIV_SLANT
    div = np.zeros_like(inner)
    for k in range(1, 6):
        xk = fx0 + (fx1 - fx0) * k / 6
        div |= np.abs(X - xk - sd * (ymid - Y)) <= 1.0
    _layer(rgb, a, div & inner, _rgb('groove'), w, h)
    return _to_rgba(rgb, a)


# ---------------------------------------------------------------- preenchimento
def fill_texture(mirror=False):
    """preenchimento novo (512x32 = 4x 128x8): degradê vermelho (ponta do medalhão) -> laranja -> amarelo, brilho em
    cima e as 5 divisórias em k/6 da barra cheia (a parte U0..U1 é a que o PC estica na barra). Como no original, só
    os 3/4 de cima aparecem. mirror: vermelho à direita (barra do Taz, ancorada do lado dele)."""
    w, h = 512, 32
    X, Y = _grid(w, h, 1.0, 1.0)
    X = (X / w - U0) / (U1 - U0) * BAR_W
    Y = Y / h * FILL_QH
    s = X / BAR_W
    if mirror:
        s = 1 - s
    col = np.where((s < 0.5)[..., None], _mix('red', 'orange', s / 0.5), _mix('orange', 'yellow', (s - 0.5) / 0.5))
    t = Y / BAR_H
    sh = np.clip(1 - np.abs(t - 0.22) / 0.12, 0, 1) * 0.55
    col = col * (1 - sh[..., None]) + _rgb('shine') * sh[..., None]
    col = col * (1 - 0.18 * np.clip((t - 0.75) / 0.25, 0, 1))[..., None]
    sd = -DIV_SLANT if mirror else DIV_SLANT
    div = np.zeros(X.shape, bool)
    for kk in range(1, 6):
        div |= np.abs(X - BAR_W * kk / 6 - sd * (BAR_H / 2 - Y)) <= 1.0
    col = np.where(div[..., None], _rgb('fill_div'), col)
    rgb = _down(col, w, h)
    return _to_rgba(rgb, _down(Y < BAR_H, w, h), premul=False)



def _power_col(s, tb):
    """cor da barra do poder em s (0 = ponta do medalhão, 1 = de fora) e tb (0 em cima da faixa, 1 embaixo):
    degradê azul com o brilho em cima e um leve escuro embaixo, como o preenchimento da vida"""
    t = np.clip(s, 0, 1)[..., None]
    col = POWER_L * (1 - t) + POWER_R * t
    sh = np.clip(1 - np.abs(tb - 0.22) / 0.12, 0, 1) * 0.45
    col = col * (1 - sh[..., None]) + _rgb('shine') * sh[..., None]
    return col * (1 - 0.18 * np.clip((tb - 0.75) / 0.25, 0, 1))[..., None]


def power_place(info):
    """linha do poder abaixo da linha da vida, em frações da altura da silhueta (p_<hash>.txt)"""
    return POWER_DY_PX / (info['px'][1] * info['h'])


def power_frame_texture(info, mirror=False):
    """moldura da barra do poder (mesmo tamanho e mesmo quad alargado da moldura nova da silhueta): cápsula fina com
    a borda da vida, POWER_DY_PX abaixo dela, sem divisórias; o vazio termina onde o da vida termina (a ponta redonda,
    mais fina, acaba uns 4 px antes da da vida: esticar o vazio deixava o poder cheio com um resto escuro). O
    interior, de baixo do medalhão até o começo da faixa do jogo, já vem azul (a ponta azul): a faixa do jogo começa
    no mesmo x da vida, e ali o medalhão já recuou. mirror não muda nada (sem divisórias); fica pela simetria."""
    g = _frame_axes(info)
    w, h, Y, U = g['w'], g['h'], g['Y'], g['U']
    ymid = g['ymid'] + POWER_DY_PX
    bh = POWER_H * BAR_H
    hh = bh / 2 + 1
    f1 = g['f1']                                             # vazio acaba onde o da vida acaba: poder cheio o enche todo
    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    _layer(rgb, a, _capsule(g, ymid, hh, f1, BW + BW_OUT), _rgb('outline'), w, h)
    t = (Y - (ymid - hh - BW)) / (2 * (hh + BW))
    gold = np.where((t < 0.45)[..., None], _mix('gold_hi', 'gold', t / 0.45), _mix('gold', 'gold_lo', (t - 0.45) / 0.55))
    _layer(rgb, a, _capsule(g, ymid, hh, f1, BW), gold, w, h)
    inner = (np.abs(Y - ymid) <= hh) & (U >= g['uin']) & (U <= f1)
    _layer(rgb, a, inner, _rgb('empty'), w, h)
    start = -g['fx1'] if g['right'] else g['fx0']            # começo da faixa do jogo, em U
    tb = (Y - (ymid - bh / 2)) / bh
    _layer(rgb, a, inner & (U <= start), _power_col(np.zeros_like(U), tb), w, h)
    return _to_rgba(rgb, a)


def power_fill_texture(mirror=False):
    """preenchimento da barra do poder (512x32 = 4x 128x8, mesma faixa U0..U1 do da vida): degradê azul (POWER_L na
    ponta do medalhão -> POWER_R), brilho em cima e sem divisórias. Só uma faixa de POWER_H da altura visível, no meio
    dela, é opaca: a barra fica mais fina sem o mod mexer na geometria. mirror: azul escuro à direita (Taz)."""
    w, h = 512, 32
    X, Y = _grid(w, h, 1.0, 1.0)
    X = (X / w - U0) / (U1 - U0) * BAR_W
    Y = Y / h * FILL_QH
    s = X / BAR_W
    if mirror:
        s = 1 - s
    bh = POWER_H * BAR_H
    tb = (Y - (BAR_H - bh) / 2) / bh                      # 0 em cima da faixa, 1 embaixo
    rgb = _down(_power_col(s, tb), w, h)
    return _to_rgba(rgb, _down((tb >= 0) & (tb < 1), w, h), premul=False)


# ---------------------------------------------------------------- medalhão
R_IN = 0.78             # retrato e fundo azul até R_IN; anel escuro fino, anel dourado até R_GOLD, contorno até 0,99
R_GOLD = 0.955


def _bevel(dx, dy, r):
    """0..1: claro em cima à esquerda, escuro embaixo à direita"""
    return 0.5 + 0.5 * (-(dx + dy) / np.sqrt(2)) / np.maximum(r, 1e-6)


def medal_texture(portrait, size=512):
    """medalhão: contorno escuro, anel dourado com brilho, anel escuro fino, fundo azul em degradê e o retrato (RGBA,
    quadrado) encaixado no círculo de dentro"""
    X, Y = _grid(size, size, 1.0, 1.0)
    c = size / 2
    dx, dy = (X - c) / c, (Y - c) / c
    r = np.hypot(dx, dy)
    rgb = np.zeros((size, size, 3)); a = np.zeros((size, size))
    _layer(rgb, a, r <= 0.99, _rgb('outline'), size, size)
    b = _bevel(dx, dy, r)
    band = np.clip(1 - np.abs(r - 0.88) / 0.035, 0, 1) * 0.35          # filete de brilho no meio do anel
    gold = _mix('gold_lo', 'gold_hi', b) * (1 - band[..., None]) + _rgb('shine') * band[..., None]
    _layer(rgb, a, r <= R_GOLD, gold, size, size)
    _layer(rgb, a, r <= R_IN + 0.025, _rgb('outline'), size, size)
    _layer(rgb, a, r <= R_IN, _mix('blue_c', 'blue_e', (r / R_IN) ** 1.3), size, size)
    # retrato no quadrado do círculo de dentro, recortado nele
    n = int(round(2 * R_IN * c))
    p = cv2.resize(np.ascontiguousarray(portrait), (n, n), interpolation=cv2.INTER_AREA if portrait.shape[0] > n else cv2.INTER_CUBIC)
    big = np.zeros((size, size, 4), np.float64)
    o = (size - n) // 2
    big[o:o + n, o:o + n] = p
    pa = big[..., 3] / 255.0 * _down(r <= R_IN, size, size)
    rgb[...] = rgb * (1 - pa[..., None]) + big[..., :3] * pa[..., None]
    return _to_rgba(rgb, a)


# ---------------------------------------------------------------- relógio de bolso (no lugar do espelho)
def watch_texture(crossed=False, px=MIRROR_PX):
    """relógio de bolso dourado (128x128 = 4x o espelho 32x32), desenhado em pixels da tela para sair redondo; o
    riscado leva um X vermelho como o espelho riscado do jogo"""
    w = h = 128
    X, Y = _grid(w, h, px[0] / 4, px[1] / 4)
    W, H = 32 * px[0], 32 * px[1]
    rc = min(W, H) * 0.40                                  # raio da caixa
    cx, cy = W / 2, H - rc - 24                            # folga embaixo: o relógio fica longe da barra de vida
    dx, dy = X - cx, Y - cy
    r = np.hypot(dx, dy)
    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    # argola e coroa em cima
    by = cy - rc - rc * 0.42
    ring_r, ring_t = rc * 0.30, rc * 0.11
    rr = np.hypot(X - cx, Y - by)
    def crown_box(e):
        return (np.abs(X - cx) <= rc * 0.17 + e) & (Y >= cy - rc - rc * 0.24 - e) & (Y <= cy - rc + 2)
    crown = crown_box(0)
    _layer(rgb, a, (np.abs(rr - ring_r) <= ring_t + 1.6) | crown_box(1.6), _rgb('outline'), w, h)
    gold_s = _mix('gold_lo', 'gold_hi', _bevel(X - cx, Y - by, np.maximum(rr, 1e-6)))
    _layer(rgb, a, np.abs(rr - ring_r) <= ring_t, gold_s, w, h)
    _layer(rgb, a, crown, _mix('gold_hi', 'gold_lo', (Y - (cy - rc - rc * 0.24)) / (rc * 0.3)), w, h)
    # caixa, mostrador e ponteiros
    _layer(rgb, a, r <= rc + 1.6, _rgb('outline'), w, h)
    _layer(rgb, a, r <= rc, _mix('gold_lo', 'gold_hi', _bevel(dx, dy, r)), w, h)
    rf = rc * 0.78
    _layer(rgb, a, r <= rf + 1.2, _rgb('outline'), w, h)
    _layer(rgb, a, r <= rf, _rgb('face'), w, h)
    ang = np.arctan2(dy, dx)
    ticks = np.zeros(r.shape, bool)
    for k in range(12):
        t = k * np.pi / 6
        big = k % 3 == 0
        d = np.abs(np.angle(np.exp(1j * (ang - t)))) * r
        ticks |= (d <= (1.3 if big else 0.8)) & (r >= rf * (0.72 if big else 0.8)) & (r <= rf * 0.93)
    _layer(rgb, a, ticks, _rgb('hand'), w, h)

    def hand(deg, length, width):
        t = np.radians(deg)
        ux, uy = np.cos(t), -np.sin(t)                     # graus do relógio: 90 = 12 h
        along = dx * ux + dy * uy
        across = np.abs(-dx * uy + dy * ux)
        return (along >= -2) & (along <= length) & (across <= width / 2)
    _layer(rgb, a, hand(150, rf * 0.52, 3.2) | hand(60, rf * 0.78, 2.4) | (r <= 2.6), _rgb('hand'), w, h)
    glare = (np.abs(r - rf * 0.72) <= 1.4) & (ang < -np.pi * 0.55) & (ang > -np.pi * 0.9)
    _layer(rgb, a, glare, _rgb('shine'), w, h)
    if crossed:
        s = rc * 0.92
        line = np.zeros(r.shape, bool); edge = np.zeros(r.shape, bool)
        for sgn in (1, -1):
            d = np.abs((X - cx) - sgn * (Y - cy)) / np.sqrt(2)
            box = (np.abs(X - cx) <= s) & (np.abs(Y - cy) <= s)
            edge |= (d <= 4.6) & box
            line |= (d <= 3.0) & box
        _layer(rgb, a, edge, _rgb('outline'), w, h)
        _layer(rgb, a, line, _rgb('cross'), w, h)
    return _to_rgba(rgb, a)


# ---------------------------------------------------------------- menus (M2): fita do título e cursor de cenoura
def ribbon_texture():
    """fita creme com pontas dobradas (512x128). O mod a desenha em 3 partes: as pontas (1/4 de cada lado) no
    tamanho certo e o meio (de 1/4 a 3/4, só com degradê na vertical) esticado até a largura do título."""
    w, h = 512, 128
    X, Y = _grid(w, h, 1, 1)
    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    y0, y1, ol = 24, 96, 4.0                                   # faixa da frente e contorno
    ty0, ty1, notch = 40, 112, 24                              # pontas de trás, mais baixas, com recorte em V
    for side in (0, 1):
        xx = X if side == 0 else w - X                         # distância até a borda do lado
        mid, half = (ty0 + ty1) / 2, (ty1 - ty0) / 2
        cut = xx < notch * (1 - np.abs(Y - mid) / half)
        tail = (xx <= 78) & (Y >= ty0) & (Y <= ty1) & ~cut
        tail_o = (xx <= 78 + ol) & (Y >= ty0 - ol) & (Y <= ty1 + ol) & ~(xx < (notch - ol) * (1 - np.abs(Y - mid) / half))
        _layer(rgb, a, tail_o, _rgb('outline'), w, h)
        _layer(rgb, a, tail, _rgb('rib_tail'), w, h)
        fold = (xx >= 40) & (xx <= 78) & (Y >= y1) & (Y <= ty1) & (Y - y1 <= (xx - 40) * (ty1 - y1) / 38)
        _layer(rgb, a, fold, _rgb('rib_fold'), w, h)
    band_o = (X >= 40 - ol) & (X <= w - 40 + ol) & (Y >= y0 - ol) & (Y <= y1 + ol)
    _layer(rgb, a, band_o, _rgb('outline'), w, h)
    band = (X >= 40) & (X <= w - 40) & (Y >= y0) & (Y <= y1)
    _layer(rgb, a, band, _mix('rib_hi', 'rib_lo', (Y - y0) / (y1 - y0)), w, h)
    shine = (X >= 48) & (X <= w - 48) & (Y >= y0 + 5) & (Y <= y0 + 9)
    _layer(rgb, a, shine, _rgb('shine'), w, h)
    return _to_rgba(rgb, a)


def carrot_texture():
    """cenoura deitada (128x128) apontando para a direita, com folhas à esquerda: o cursor do item escolhido"""
    w = h = 128
    X, Y = _grid(w, h, 1, 1)
    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    cy, xr, xt, rr = 64, 48, 122, 19.0                         # meio, ponta grossa, ponta fina, raio da grossa
    leaves = np.zeros(X.shape, bool); leaves_o = np.zeros(X.shape, bool)
    for deg in (150, 180, 210):
        t = np.radians(deg)
        ux, uy = np.cos(t), -np.sin(t)
        px, py = X - (xr - 6), Y - cy
        along, across = px * ux + py * uy, -px * uy + py * ux
        e = ((along - 15) / 17) ** 2 + (across / 7) ** 2
        leaves |= e <= 1
        leaves_o |= ((along - 15) / 20) ** 2 + (across / 10) ** 2 <= 1
    _layer(rgb, a, leaves_o, _rgb('outline'), w, h)
    _layer(rgb, a, leaves, _mix('leaf', 'leaf_lo', (Y - (cy - 26)) / 52), w, h)
    f = np.clip((X - xr) / (xt - xr), 0, 1)
    half = rr * (1 - f) ** 0.85 + 1.5
    body = ((X >= xr) & (X <= xt) & (np.abs(Y - cy) <= half)) | (np.hypot(X - xr, Y - cy) <= rr)
    body_o = ((X >= xr) & (X <= xt + 3) & (np.abs(Y - cy) <= half + 3.2)) | (np.hypot(X - xr, Y - cy) <= rr + 3.2)
    _layer(rgb, a, body_o, _rgb('outline'), w, h)
    _layer(rgb, a, body, _mix('car_hi', 'car_lo', (Y - (cy - rr)) / (2 * rr)), w, h)
    grooves = np.zeros(X.shape, bool)
    for gx, side in ((64, -1), (78, 1), (92, -1), (104, 1)):
        hx = rr * (1 - (gx - xr) / (xt - xr)) ** 0.85
        grooves |= (np.abs(X - gx) <= 1.2) & (side * (Y - cy) >= 0) & (np.abs(Y - cy) <= hx * 0.75) & (np.abs(Y - cy) >= hx * 0.15)
    _layer(rgb, a, grooves & body, _rgb('car_line'), w, h)
    shine = (np.abs(Y - (cy - rr * 0.55)) <= 1.6) & (X >= xr - 8) & (X <= xr + 30)
    _layer(rgb, a, shine & body, _rgb('shine'), w, h)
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


def preview(out_dir, frames, fills, medals, frac=4 / 6, power=None, pfrac=0.6):
    """prévia em 2560x1440 (só as duas pontas do HUD, como o mod desenha, com a barra em `frac`); power = (molduras
    do poder por silhueta, preenchimentos do poder) mostra também a barra do poder em `pfrac`"""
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
        fill = fills[info['side'] == 'right']
        a, b = int(U0 * fill.shape[1]), int(U1 * fill.shape[1])
        if info['side'] == 'left':
            part = fill[:, a:a + int((b - a) * frac)]; x = ox + fx0 * px0
        else:
            part = fill[:, b - int((b - a) * frac):b]; x = ox + fx1 * px0 - shown
        over(part, x, oy + fy0 * px1, shown, (fy1 - fy0) * px1)
        if power:
            pframes, pfills = power
            over(pframes[h], ox - (WIDEN - 1) / 2 * W, oy, W * WIDEN, H)
            pf = pfills[info['side'] == 'right']
            vis = int(round(BAR_H / FILL_QH * pf.shape[0]))       # linhas que o jogo mostra (3/4 de cima)
            pshown = full * pfrac
            if info['side'] == 'left':
                ppart = pf[:vis, a:a + int((b - a) * pfrac)]; px_ = ox + fx0 * px0
            else:
                ppart = pf[:vis, b - int((b - a) * pfrac):b]; px_ = ox + fx1 * px0 - pshown
            over(ppart, px_, oy + fy0 * px1 + POWER_DY_PX, pshown, BAR_H)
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
    n, frames, medals, pframes = 0, {}, {}, {}
    for h, info in SIL.items():
        frames[h] = frame_texture(info, mirror=info['side'] == 'right')   # divisórias como as do preenchimento do Taz
        write_bmp32(os.path.join(out, h + '.bmp'), frames[h]); n += 1
        medals[h] = medal_texture(portraits[h])
        write_bmp32(os.path.join(out, 'm_%s.bmp' % h), medals[h]); n += 1
        with open(os.path.join(out, 'm_%s.txt' % h), 'w') as f:
            f.write('%.4f %.4f %.4f %.3f\n' % medal_place(info))
        pframes[h] = power_frame_texture(info, mirror=info['side'] == 'right')
        write_bmp32(os.path.join(out, 'p_%s.bmp' % h), pframes[h]); n += 1
        with open(os.path.join(out, 'p_%s.txt' % h), 'w') as f:
            f.write('%.4f\n' % power_place(info))
    for h, mir in FILLS.items():
        write_bmp32(os.path.join(out, h + '.bmp'), fill_texture(mir)); n += 1
        write_bmp32(os.path.join(out, 'q_%s.bmp' % h), power_fill_texture(mir)); n += 1
    for h, crossed in MIRRORS.items():
        write_bmp32(os.path.join(out, h + '.bmp'), watch_texture(crossed)); n += 1
    preview(out, frames, (fill_texture(False), fill_texture(True)), medals,
            power=(pframes, (power_fill_texture(False), power_fill_texture(True))))
    log('HUD com medalhões: %d imagens em %s' % (n, out))
    return n


def build_menu_art(bin_dir, log=print):
    """fita do título e cursor de cenoura dos menus (hd\\menu): não dependem de nenhum arquivo do jogo"""
    out = os.path.join(bin_dir, 'hd', 'menu')
    os.makedirs(out, exist_ok=True)
    write_bmp32(os.path.join(out, 'fita.bmp'), ribbon_texture())
    write_bmp32(os.path.join(out, 'cenoura.bmp'), carrot_texture())
    log('menus: fita e cenoura em %s' % out)
    return 2


# ---------------------------------------------------------------- ícones 3D do HUD (M3): mesma disposição de UV
CLAPPER = '76e79fa1ab5f0475'    # listras da claquete (32x32, opaca)
LEAVES = 'cdfbd6edf13ed09e'     # folhas da cenoura (16x32, com alfa; o corpo laranja é cor de vértice)
COIN = '59f8e33e8c711ede'       # moeda (64x64, cinza: o jogo pinta de dourado pela cor do vértice)


def clapper_texture():
    """listras da claquete em 4x: mesmo passo (11 texels) e mesma fase da original, nítidas e de pé (o quadro preto
    da claquete é um pedaço preto desta mesma textura: listra inclinada o deixaria listrado)"""
    w = h = 128
    X, Y = _grid(w, h, 0.25, 0.25)                             # em texels da original
    f = (X - 4) / 11
    white = np.abs(f - np.round(f)) < 0.25
    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    _layer(rgb, a, np.ones(X.shape, bool), np.array([20.0, 20, 22]), w, h)
    _layer(rgb, a, white, np.array([246.0, 246, 240]), w, h)
    return _to_rgba(rgb, a)


def _smooth_mask(alpha, sigma=0.35):
    """contorno da original (alfa) em 4x com SS amostras por pixel: ampliado, suavizado e cortado no meio"""
    h, w = alpha.shape
    big = cv2.resize(alpha.astype(np.float32) / 255, (w * 4 * SS, h * 4 * SS), interpolation=cv2.INTER_CUBIC)
    big = cv2.GaussianBlur(big, (0, 0), sigma * 4 * SS)
    return big > 0.5


def leaves_texture(src):
    """folhas da cenoura em 4x: o mesmo contorno, verde claro com degradê para o meio (sem borda escura: as folhas
    são finas e ficariam escuras no jogo)"""
    h, w = src.shape[0] * 4, src.shape[1] * 4
    m = _smooth_mask(src[..., 3], 0.6)
    d = cv2.distanceTransform(m.astype(np.uint8), cv2.DIST_L2, 5) / SS          # px da textura nova até a borda
    col = _mix('leaf_mid', 'leaf_hi', d / 6)                                  # verde claro como a original, mais claro no meio
    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    _layer(rgb, a, m, col, w, h)
    return _to_rgba(rgb, a)


def coin_texture(src):
    """moeda em 4x, em cinza como a original: o mesmo contorno de rosácea, aro com relevo (luz de cima), sulco e
    disco do meio com brilho"""
    h, w = src.shape[0] * 4, src.shape[1] * 4
    m = _smooth_mask(src[..., 3], 1.2)
    ys, xs = np.nonzero(m)
    cx, cy = xs.mean(), ys.mean()
    dt = cv2.distanceTransform(m.astype(np.uint8), cv2.DIST_L2, 5)
    rmin = dt[int(round(cy)), int(round(cx))]                                   # raio do círculo que cabe dentro
    Y, X = np.mgrid[0:m.shape[0], 0:m.shape[1]].astype(np.float64)
    dx, dy = X - cx, Y - cy
    r = np.maximum(np.hypot(dx, dy), 1e-6)
    v = 210 - 38 * dy / r - 10 * dx / r                                        # aro: mais claro em cima
    disc = r < 0.62 * rmin
    v = np.where(disc, 192 - 26 * dy / (0.62 * rmin), v)
    v = np.where((r >= 0.62 * rmin) & (r <= 0.67 * rmin), 138, v)
    spec = (((dx + 0.25 * rmin) / (0.28 * rmin)) ** 2 + ((dy + 0.3 * rmin) / (0.14 * rmin)) ** 2) <= 1
    v = np.where(spec & disc, np.minimum(v + 34, 250), v)
    v = np.where(dt < 1.5 * SS, 150, v)                                        # contorno
    col = np.repeat(np.clip(v, 0, 255)[..., None], 3, axis=2)
    rgb = np.zeros((h, w, 3)); a = np.zeros((h, w))
    _layer(rgb, a, m, col, w, h)
    out = _to_rgba(rgb, a)
    g = out[..., :3].astype(int).mean(axis=2).round().astype(np.uint8)          # cinza puro (a média por cobertura
    out[..., 0] = out[..., 1] = out[..., 2] = g                                 # não mistura canais, mas por garantia)
    return out


def build_icons3d(bin_dir, log=print):
    """claquete, folhas da cenoura e moeda novas na pasta dos medalhões (o mod carrega dali).
    As folhas e a moeda partem da textura exportada pelo mod em hd\\hud\\fonte; sem ela, ficam as de antes."""
    out = os.path.join(bin_dir, 'hd', 'hud', 'medalhao')
    os.makedirs(out, exist_ok=True)
    write_bmp32(os.path.join(out, CLAPPER + '.bmp'), clapper_texture()); n = 1
    for h, fn in ((LEAVES, leaves_texture), (COIN, coin_texture)):
        p = os.path.join(bin_dir, 'hd', 'hud', 'fonte', h + '.bmp')
        if not os.path.exists(p):
            log('ícones 3D: %s não exportada ainda (abra uma fase com o mod e gere de novo)' % p)
            continue
        write_bmp32(os.path.join(out, h + '.bmp'), fn(read_bmp32(p))); n += 1
    log('ícones 3D: %d imagens em %s' % (n, out))
    return n
