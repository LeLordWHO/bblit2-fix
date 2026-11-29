"""Menu principal em 16:9 a partir de uma imagem ilustrada (a do usuário; nada dela vai para o repositório).

A imagem já traz o logo, os personagens e os ícones no lugar. Este script:
  1. acha o centro dos anéis azuis do fundo;
  2. tira os rótulos escritos e o brilho do item marcado, completando os anéis por baixo (polar, ao longo do ângulo);
  3. recorta cada ícone pelo contorno escuro, para o mod redesenhá-lo maior com brilho quando o item estiver marcado;
  4. desenha os rótulos (Lilita One, maiúsculas, degradê, contorno e sombra) normal e realçado;
  5. grava tudo em bin/hd/menu16x9 com um layout.ini que o mod lê (dinput.dll, menu16_*).

Uso: python menu16x9.py <imagem 16:9> <pasta bin do jogo> [fonte .ttf]
"""
import os
import sys
import numpy as np
import cv2
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hud import write_bmp32   # noqa: E402

REF_W, REF_H = 2730, 1536      # tamanho da imagem de referência (as caixas abaixo estão nessa escala)
# itens do menu principal: nome no jogo (como o jogo escreve), rótulo, caixa do ícone e caixa do rótulo (x0, y0, x1, y1)
ITEMS = [
    ('1 jogador', '1 JOGADOR', (195, 665, 545, 952), (190, 950, 600, 1060)),
    ('2 jogadores', '2 JOGADORES', (560, 1065, 825, 1262), (450, 1262, 945, 1368)),
    ('Carregar Jogo', 'CARREGAR JOGO', (1222, 1203, 1492, 1375), (1068, 1375, 1662, 1468)),
    ('Configuração', 'CONFIGURAÇÃO', (1898, 1083, 2088, 1285), (1702, 1285, 2268, 1398)),
    ('Sair', 'SAIR', (2278, 893, 2557, 1140), (2312, 1140, 2508, 1232)),
]
# o que não é anel (não serve de fonte para completar o fundo): logo e personagens
CONTENT = [(560, 90, 2120, 745), (870, 470, 2190, 1470)]
GLOW_ITEM = 1                  # o item que a imagem mostra marcado (brilho em volta do ícone): o brilho sai do fundo
GOLD = (255, 214, 92)
# tela de ícones com nome (build_screen): referência, itens, o que não é anel, item marcado na imagem, pasta do pacote,
# título redesenhado (None ou text, box, colors), ampliação 2x antes de tudo, prefixo das mensagens
MENU = {'ref': (REF_W, REF_H), 'items': ITEMS, 'content': CONTENT, 'glow_item': GLOW_ITEM, 'out': 'menu16x9',
        'title': None, 'upscale': False, 'log': 'menu 16:9'}


def _scale_box(b, sx, sy):
    return (int(round(b[0] * sx)), int(round(b[1] * sy)), int(round(b[2] * sx)), int(round(b[3] * sy)))


# ---------------------------------------------------------------- fundo
def ring_center(img, exclude, step=40, fine=5, samples=200000, seed=0):
    """centro dos anéis: o ponto em que o brilho varia menos ao longo de cada círculo (só onde exclude é falso)"""
    lum = img[..., :3].astype(np.float32).mean(2)
    ys, xs = np.nonzero(~exclude)
    if len(xs) > samples:
        sel = np.random.default_rng(seed).choice(len(xs), samples, replace=False)
        ys, xs = ys[sel], xs[sel]
    v = lum[ys, xs]

    def score(cx, cy):
        r = np.hypot(xs - cx, ys - cy).astype(int)
        cnt = np.bincount(r)
        s, s2 = np.bincount(r, v), np.bincount(r, v * v)
        ok = cnt > 30
        return (s2[ok] / cnt[ok] - (s[ok] / cnt[ok]) ** 2).mean()
    h, w = lum.shape
    best = min((score(cx, cy), cx, cy) for cx in range(w // 3, 2 * w // 3, step) for cy in range(h // 5, 4 * h // 5, step))
    best = min((score(cx, cy), cx, cy) for cx in range(best[1] - step, best[1] + step + 1, fine)
               for cy in range(best[2] - step, best[2] + step + 1, fine))
    return float(best[1]), float(best[2])


def _to_polar(img, center, nr, rmax, angles, interp):
    """linhas = ângulos, colunas = raios (como o warpPolar); fora da imagem vale 0. O warpPolar do OpenCV deixava
    lixo nesses pontos e cada chamada dava outro resultado."""
    cx, cy = center
    t = (np.arange(angles, dtype=np.float32) * (2 * np.pi / angles))[:, None]
    r = (np.arange(nr, dtype=np.float32) * (rmax / nr))[None, :]
    mx = (cx + r * np.cos(t)).astype(np.float32)
    my = (cy + r * np.sin(t)).astype(np.float32)
    return cv2.remap(img, mx, my, interp, borderMode=cv2.BORDER_CONSTANT, borderValue=0)


def _from_polar(pol, center, nr, rmax, w, h):
    cx, cy = center
    angles = pol.shape[0]
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    rad = np.hypot(x - cx, y - cy) * (nr / rmax)
    ang = (np.arctan2(y - cy, x - cx) % (2 * np.pi)) * (angles / (2 * np.pi))
    wrap = np.concatenate([pol, pol[:1]], 0)              # o ângulo 360 é o 0
    return cv2.remap(wrap, rad.astype(np.float32), ang.astype(np.float32), cv2.INTER_LINEAR,
                     borderMode=cv2.BORDER_REPLICATE)


def polar_fill(img, target, source, center, angles=4096):
    """img com os pixels de target trocados pelo fundo de anéis: em coordenadas polares, cada raio é completado ao
    longo do ângulo a partir dos pixels de source (interpolação circular)"""
    h, w = img.shape[:2]
    cx, cy = center
    rmax = float(np.hypot(max(cx, w - cx), max(cy, h - cy))) + 2
    nr = int(np.ceil(rmax))
    pol = _to_polar(img.astype(np.float32), center, nr, rmax, angles, cv2.INTER_LINEAR)
    # amostra boa só se toda a vizinhança da interpolação é fonte dentro da imagem (perto da borda o linear mistura o 0
    # de fora e escurece)
    ok = _to_polar((source & ~target).astype(np.float32), center, nr, rmax, angles, cv2.INTER_LINEAR) > 0.999
    out = pol.copy()
    t = np.arange(angles, dtype=np.float64)
    for r in range(nr):
        good = ok[:, r]
        n = int(good.sum())
        if n == 0 or n == angles:
            continue
        tg = t[good]
        for c in range(pol.shape[2]):
            out[:, r, c] = np.interp(t, tg, pol[good, r, c], period=angles)
    back = _from_polar(out, center, nr, rmax, w, h)
    res = img.astype(np.float32).copy()
    res[target] = back[target]
    return np.clip(res + 0.5, 0, 255).astype(np.uint8)


def feather(mask, px):
    """máscara 0/1 -> peso suave (borda de px pixels para dentro)"""
    if px <= 0:
        return mask.astype(np.float32)
    d = cv2.distanceTransform(mask.astype(np.uint8), cv2.DIST_L2, 5)
    return np.clip(d / px, 0, 1).astype(np.float32)


def label_mask(img, box, keep, sx=1.0, core=None):
    """pixels do rótulo escrito na imagem, dentro de box: letras e contorno (o vermelho passa do azul do fundo), a
    borda suave em volta e a sombra para baixo. Segue as letras, não a caixa: uma troca em retângulo deixava a
    emenda reta à vista em volta dos rótulos novos. Nunca em keep (ícones)."""
    h, w = img.shape[:2]
    x0, y0, x1, y1 = max(0, box[0]), max(0, box[1]), min(w, box[2]), min(h, box[3])   # caixa cortada à imagem
    rgb = img.astype(np.int16)
    sel = rgb[..., 0] > rgb[..., 2] if core is None else core       # core: letras de outra cor (máscara pronta)
    core = np.zeros((h, w), np.uint8)
    core[y0:y1, x0:x1] = sel[y0:y1, x0:x1]
    core[keep] = 0
    r1, dy, r2 = max(2, int(round(10 * sx))), max(1, int(round(10 * sx))), max(2, int(round(14 * sx)))
    near = cv2.dilate(core, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r1 + 1, 2 * r1 + 1)))
    down = np.zeros_like(core); down[dy:] = core[:-dy]
    shadow = cv2.dilate(down, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r2 + 1, 2 * r2 + 1)))
    mask = (near > 0) | (shadow > 0)
    lim = np.zeros((h, w), bool)
    lim[max(0, y0 - r1):min(h, y1 + dy + r2), max(0, x0 - r2):min(w, x1 + r2)] = True
    return mask & lim & ~keep


def glow_mask(img, box, keep, sx=1.0):
    """brilho amarelo em volta do ícone marcado na imagem, dentro de box: o que puxa para o amarelo (vermelho acima
    do azul) mais a borda que se apaga no fundo; nunca em keep (o próprio ícone)"""
    h, w = img.shape[:2]
    x0, y0, x1, y1 = max(0, box[0]), max(0, box[1]), min(w, box[2]), min(h, box[3])   # caixa cortada à imagem
    rgb = img.astype(np.int16)
    core = np.zeros((h, w), np.uint8)
    core[y0:y1, x0:x1] = rgb[y0:y1, x0:x1, 0] > rgb[y0:y1, x0:x1, 2]
    core[keep] = 0
    g = max(2, int(round(28 * sx)))                     # o brilho some uns 25 px depois do amarelo forte
    mask = cv2.dilate(core, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * g + 1, 2 * g + 1))) > 0
    lim = np.zeros((h, w), bool)
    lim[max(0, y0 - g):min(h, y1 + g), max(0, x0 - g):min(w, x1 + g)] = True
    return mask & lim & ~keep


def rebuild_core(img, center, radius, keep, feather=8, exclude=None):
    """disco do meio dos anéis (raio radius) refeito pelo perfil do centro para fora: em cada raio, a mediana dos
    pixels azuis (o brilho amarelo do item marcado e os nomes não contam) fora de keep; perto do centro, onde o ícone
    cobre todos os ângulos, vale o raio mais próximo com amostras. keep (o ícone) fica como está; a borda do disco se
    mistura em feather pixels. exclude: pixels que também não servem de amostra (textos)"""
    h, w = img.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    r = np.hypot(x - center[0], y - center[1])
    rgb = img.astype(np.int16)
    near = cv2.dilate(keep.astype(np.uint8), np.ones((5, 5), np.uint8)) > 0
    ok = (r < radius) & ~near & (rgb[..., 2] > rgb[..., 0] + 10)
    if exclude is not None:
        ok &= ~exclude
    n = int(np.ceil(radius)) + 1
    ri = np.clip(r.astype(np.int32), 0, n - 1)
    prof = np.full((n, 3), np.nan, np.float32)
    for k in range(n):
        sel = ok & (ri == k)
        if sel.sum() >= 8:
            prof[k] = np.median(img[sel].astype(np.float32), axis=0)
    have = ~np.isnan(prof[:, 0])
    if not have.any():
        return img
    idx = np.arange(n)
    for c in range(3):                                   # sem amostras: o raio com amostras mais próximo
        prof[:, c] = np.interp(idx, idx[have], prof[have, c])
    prof = cv2.blur(prof[:, None, :], (1, 5))[:, 0, :]   # liso ao longo do raio
    disk = prof[ri]
    a = np.clip((radius - r) / max(1.0, feather), 0, 1)[..., None]
    a[keep] = 0
    out = img.astype(np.float32) * (1 - a) + disk * a
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


def erase(img, target, source, center, keep, art, sx=1.0):
    """img com target trocado pelo fundo: os anéis (polar_fill a partir de source) mais a diferença entre a imagem e
    os anéis (as faixas claras da ilustração), completada para dentro a partir da borda de target (inpaint). Na borda
    a diferença é a da imagem, então não fica degrau. Ícones e traços de desenho perto da borda não servem de fonte.
    Fora de target nada muda; a borda de target se mistura em poucos pixels."""
    k = 2 * max(8, int(round(15 * sx))) + 1
    near = cv2.dilate(target.astype(np.uint8), np.ones((k, k), np.uint8)) > 0
    model = polar_fill(img, near, source, center).astype(np.float32)   # anéis também na faixa em volta
    resid = img.astype(np.float32) - model
    unknown = target | (near & (keep | (art & (np.abs(resid).max(2) > 60))))
    fill = np.dstack([cv2.inpaint(np.ascontiguousarray(resid[..., c]), unknown.astype(np.uint8),
                                  max(3, int(round(6 * sx))), cv2.INPAINT_TELEA) for c in range(3)])
    filled = model + fill
    inside = (target | keep).astype(np.uint8)             # sem degradê junto do ícone: o brilho sai inteiro
    fe = max(1.0, 4.0 * sx)
    wgt = (np.clip(cv2.distanceTransform(inside, cv2.DIST_L2, 5) / fe, 0, 1) * target)[..., None]
    return np.clip(img.astype(np.float32) * (1 - wgt) + filled * wgt + 0.5, 0, 255).astype(np.uint8)


# ---------------------------------------------------------------- ícones
def outline_sprite(img, box, dark=70):
    """alfa do ícone dentro de box: o que não é alcançado a partir da borda da caixa sem cruzar o contorno escuro;
    fica a maior região (e o que encosta nela), o resto (pedaços de outros desenhos) sai"""
    x0, y0, x1, y1 = box
    crop = img[y0:y1, x0:x1, :3].astype(np.float32)
    lum = crop.mean(2)
    passable = (lum >= dark).astype(np.uint8)
    h, w = passable.shape
    flood = np.zeros((h + 2, w + 2), np.uint8)
    ext = np.zeros((h, w), bool)
    seeds = [(x, 0) for x in range(w)] + [(x, h - 1) for x in range(w)] + [(0, y) for y in range(h)] + [(w - 1, y) for y in range(h)]
    work = passable.copy()
    for (x, y) in seeds:
        if work[y, x] == 1 and not ext[y, x]:
            m = np.zeros((h + 2, w + 2), np.uint8)
            cv2.floodFill(work, m, (x, y), 2, flags=4 | (255 << 8))
            ext |= m[1:-1, 1:-1] > 0
    interior = ~ext
    n, lab, stats, _ = cv2.connectedComponentsWithStats(interior.astype(np.uint8), 8)
    if n <= 1:
        return np.zeros((h, w), np.float32)
    big = 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA]))
    keep = lab == big
    a = cv2.GaussianBlur(keep.astype(np.float32), (0, 0), 0.7)
    a[keep] = np.maximum(a[keep], 0.5)
    return np.clip(a * 1.6, 0, 1).astype(np.float32)


def _soft(keep):
    """máscara -> alfa com borda suave (a mesma do outline_sprite)"""
    a = cv2.GaussianBlur(keep.astype(np.float32), (0, 0), 0.7)
    a[keep] = np.maximum(a[keep], 0.5)
    return np.clip(a * 1.6, 0, 1).astype(np.float32)


def _outside(free, step=1):
    """o que se alcança a partir da borda andando só por free (4-vizinhos)"""
    h, w = free.shape
    work = free.astype(np.uint8)
    ext = np.zeros((h, w), bool)
    seeds = [(x, 0) for x in range(0, w, step)] + [(x, h - 1) for x in range(0, w, step)] + \
            [(0, y) for y in range(0, h, step)] + [(w - 1, y) for y in range(0, h, step)]
    for (x, y) in seeds:
        if work[y, x] == 1 and not ext[y, x]:
            m = np.zeros((h + 2, w + 2), np.uint8)
            cv2.floodFill(work, m, (x, y), 2, flags=4 | (255 << 8))
            ext |= m[1:-1, 1:-1] > 0
    return ext


def nonblue_sprite(img, box, thr=40):
    """alfa do ícone dentro de box num fundo de anéis azuis escuros: o que não é azul (azul − vermelho < thr), com os
    buracos preenchidos; ficam as partes com pelo menos 2% da maior (pedaços separados do mesmo ícone)"""
    x0, y0, x1, y1 = box
    crop = img[y0:y1, x0:x1, :3].astype(np.int16)
    m = ((crop[..., 2] - crop[..., 0]) < thr).astype(np.uint8)
    m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8)) > 0
    full = ~_outside(~m)
    n, lab, stats, _ = cv2.connectedComponentsWithStats(full.astype(np.uint8), 8)
    if n <= 1:
        return np.zeros(full.shape, np.float32)
    big = stats[1:, cv2.CC_STAT_AREA].max()
    keep = np.zeros(full.shape, bool)
    for k in range(1, n):
        if stats[k, cv2.CC_STAT_AREA] >= 0.02 * big:
            keep |= lab == k
    return _soft(keep)


def wall_sprite(img, box, dark=90, blue=45):
    """como o outline_sprite, mas o contorno é escuro e não azul (lum < dark e azul − vermelho < blue): o fundo azul
    escuro e o brilho em volta do ícone marcado ficam do lado de fora"""
    x0, y0, x1, y1 = box
    crop = img[y0:y1, x0:x1, :3].astype(np.float32)
    wall = (crop.mean(2) < dark) & ((crop[..., 2] - crop[..., 0]) < blue)
    inner = ~_outside(~wall)
    n, lab, stats, _ = cv2.connectedComponentsWithStats(inner.astype(np.uint8), 8)
    if n <= 1:
        return np.zeros(inner.shape, np.float32)
    return _soft(lab == 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA])))


def premul(rgb, a):
    """rgb float/uint8 [h,w,3] e alfa 0..1 -> RGBA uint8 com cor pré-multiplicada (AlphaBlend do Windows)"""
    a = np.clip(a, 0, 1)[..., None]
    c = np.clip(rgb.astype(np.float32) * a + 0.5, 0, 255)
    return np.concatenate([c, a * 255 + 0.5], axis=2).clip(0, 255).astype(np.uint8)


def glow_sprite(alpha, grow, blur, color=GOLD, strength=0.9):
    """brilho em volta de uma silhueta: alfa dilatado e desfocado, numa margem pad em volta"""
    pad = grow + 3 * blur
    h, w = alpha.shape
    a = np.zeros((h + 2 * pad, w + 2 * pad), np.float32)
    a[pad:pad + h, pad:pad + w] = alpha
    k = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * grow + 1, 2 * grow + 1))
    a = cv2.dilate(a, k)
    a = cv2.GaussianBlur(a, (0, 0), blur) * strength
    rgb = np.empty(a.shape + (3,), np.float32); rgb[:] = color
    return premul(rgb, a), pad


# ---------------------------------------------------------------- rótulos
def _words(text, font, space):
    """palavras do texto e o x de cada uma: o espaço da Lilita é estreito ("1JOGADOR"), aqui vale space px"""
    xs, x = [], 0
    for wd in text.split(' '):
        bb = font.getbbox(wd)
        xs.append((wd, x - bb[0])); x += bb[2] - bb[0] + space
    return xs, x - space


def render_label(text, cap_px, font_path, hl=False, max_w=None, colors=None):
    """rótulo cartunizado: degradê de cima para baixo, contorno escuro grosso, sombra suave. Devolve RGBA
    pré-multiplicado e a distância do topo da imagem ao topo das maiúsculas. colors = (topo, base) troca o degradê.
    hl: o mesmo desenho em amarelo claro, sem halo em volta (como o item marcado da arte)"""
    probe = ImageFont.truetype(font_path, 200)
    l, t, r, b = probe.getbbox('H')
    size = max(8, int(round(200 * cap_px / max(1, b - t))))
    font = ImageFont.truetype(font_path, size)
    if max_w:
        while size > 8 and _words(text, font, 0.32 * size * 0.7)[1] > max_w:
            size -= 1
            font = ImageFont.truetype(font_path, size)
    S = 3                                                   # desenho em 3x, reduzido no fim (bordas suaves)
    fontS = ImageFont.truetype(font_path, size * S)
    stroke = max(2, int(round(cap_px * 0.11))) * S
    shadow = max(2, int(round(cap_px * 0.07))) * S
    words, tw = _words(text, fontS, 0.32 * size * S * 0.7)
    vb = fontS.getbbox('ÃÇJgH', stroke_width=stroke)      # altura com acento, cedilha e perna
    pad = stroke + 4 * shadow
    W, H = int(tw) + 2 * pad + 2 * stroke, vb[3] - vb[1] + 2 * pad
    ox, oy = pad + stroke, pad - vb[1]
    m_fill = Image.new('L', (W, H), 0); m_out = Image.new('L', (W, H), 0)
    df, do = ImageDraw.Draw(m_fill), ImageDraw.Draw(m_out)
    for wd, x in words:
        df.text((ox + x, oy), wd, font=fontS, fill=255)
        do.text((ox + x, oy), wd, font=fontS, fill=255, stroke_width=stroke, stroke_fill=255)
    cap_top = oy + fontS.getbbox('H')[1]
    cap_bot = oy + fontS.getbbox('H')[3]
    img, _fill = _cartoon(m_fill, m_out, cap_top, cap_bot, hl, colors, shadow, S)
    return img, cap_top / S


def _cartoon(m_fill, m_out, cap_top, cap_bot, hl, colors, shadow, S, want_fill=False):
    """o desenho dos rótulos (render_label) a partir das máscaras em S vezes: degradê nas letras, contorno escuro e
    sombra suave; reduzido S vezes. Devolve o RGBA pré-multiplicado e, com want_fill, só as letras (sem contorno nem
    sombra), no mesmo quadro"""
    fill = np.asarray(m_fill, np.float32) / 255
    out = np.asarray(m_out, np.float32) / 255
    H, W = fill.shape
    sh = cv2.GaussianBlur(np.roll(np.roll(out, shadow, 0), shadow // 2, 1), (0, 0), shadow)
    y = np.arange(H, dtype=np.float32)[:, None]
    t = np.clip((y - cap_top) / max(1, cap_bot - cap_top), 0, 1)
    if hl:
        top, bot, edge = np.array([255, 251, 200]), np.array([255, 196, 40]), np.array([92, 36, 6])
    else:
        top, bot, edge = np.array([255, 214, 92]), np.array([238, 112, 22]), np.array([74, 22, 6])
    if colors is not None:
        top, bot = np.array(colors[0]), np.array(colors[1])
    grad = top[None, None, :] * (1 - t[..., None]) + bot[None, None, :] * t[..., None]
    shine = np.clip(1 - np.abs(t - 0.18) / 0.12, 0, 1)[..., None] * 0.35          # faixa clara perto do topo
    grad = grad + (255 - grad) * shine
    rgb = np.zeros((H, W, 3), np.float32)
    a = np.zeros((H, W), np.float32)
    shc = np.array([8, 18, 52], np.float32)
    rgb += shc * sh[..., None] * 0.8; a = np.maximum(a, sh * 0.8)                   # sombra
    a_o = out
    rgb = rgb * (1 - a_o[..., None]) + edge * a_o[..., None]; a = a_o + a * (1 - a_o)
    rgb = rgb * (1 - fill[..., None]) + grad * fill[..., None]; a = fill + a * (1 - fill)
    rgb_s = np.where(a[..., None] > 1e-4, rgb / np.maximum(a[..., None], 1e-4), 0)

    def down(pm):
        im = np.array(Image.fromarray(pm, 'RGBA').resize((W // S, H // S), Image.LANCZOS))
        im[..., :3] = np.minimum(im[..., :3], im[..., 3:4])    # o Lanczos passa um pouco da cor do alfa nas bordas
        return im
    return down(premul(rgb_s, a)), (down(premul(np.broadcast_to(grad, (H, W, 3)), fill)) if want_fill else None)


# ---------------------------------------------------------------- pacote
def _over(rgb, pm, x, y):
    """RGBA pré-multiplicado (uint8) por cima de rgb (uint8) com o canto em (x, y), cortando nas bordas"""
    out = rgb.astype(np.float32)
    h, w = rgb.shape[:2]
    x0, y0, x1, y1 = max(0, x), max(0, y), min(w, x + pm.shape[1]), min(h, y + pm.shape[0])
    if x1 <= x0 or y1 <= y0:
        return rgb
    p = pm[y0 - y:y1 - y, x0 - x:x1 - x].astype(np.float32)
    out[y0:y1, x0:x1] = p[..., :3] + out[y0:y1, x0:x1] * (1 - p[..., 3:4] / 255)
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


def build_menu16x9(ref_path, bin_dir, font_path, log=print):
    return build_screen(MENU, ref_path, bin_dir, font_path, log=log)


def build_screen(spec, ref_path, bin_dir, font_path, log=print, cache=None):
    """pacote de uma tela de ícones com nome (menu principal, Configuração) em bin/hd/<spec['out']>"""
    img = np.asarray(Image.open(ref_path).convert('RGB'))
    h, w = img.shape[:2]
    if abs(w / h - 16 / 9) > 0.02:
        raise ValueError('a imagem precisa ser 16:9 (%dx%d)' % (w, h))
    tag = spec['log']
    if spec.get('upscale'):                              # imagem pequena (1344x756): 2x antes de tudo
        from carregar16x9 import upscale2
        sess = None
        if cache:
            from make_pack import get_session
            sess = get_session(cache)
        img = upscale2(img, sess)
        h, w = img.shape[:2]
        log('%s: imagem ampliada para %dx%d' % (tag, w, h))
    bx, by = w / spec['ref'][0], h / spec['ref'][1]      # caixas da referência -> pixels da imagem
    sx = w / REF_W                                       # medidas em pixels (margens, desfoques): ajustadas a 2730
    GLOW_ITEM = spec['glow_item']
    items = [(n, t, _scale_box(ib, bx, by), _scale_box(lb, bx, by)) for n, t, ib, lb in spec['items']]
    title = spec.get('title')
    tbox = _scale_box(title['box'], bx, by) if title else None
    content = np.zeros((h, w), bool)
    for b in spec['content']:
        x0, y0, x1, y1 = _scale_box(b, bx, by); content[y0:y1, x0:x1] = True
    art = content.copy()                                 # logo e personagens (a faixa da emenda não passa por eles)
    for _, _, ib, lb in items:
        for b in (ib, lb):
            content[b[1]:b[3], b[0]:b[2]] = True
    if tbox:
        content[tbox[1]:tbox[3], tbox[0]:tbox[2]] = True
    center = ring_center(img, content)
    log('%s: centro dos anéis em %.0f, %.0f' % (tag, center[0], center[1]))
    sprites, rect_t, icons, glow_t = [], np.zeros((h, w), bool), np.zeros((h, w), bool), np.zeros((h, w), bool)
    m = max(4, int(24 * sx))
    cuts = spec.get('cuts', {})                          # como recortar cada ícone (padrão: pelo contorno escuro)
    for i, (n, t, ib, lb) in enumerate(items):
        cut = cuts.get(i)
        a = outline_sprite(img, ib) if cut is None else nonblue_sprite(img, ib, cut[1]) if cut[0] == 'nonblue' else \
            wall_sprite(img, ib, cut[1], cut[2])
        sprites.append(a)
        icon = np.zeros((h, w), bool); icon[ib[1]:ib[3], ib[0]:ib[2]] = a > (0.5 if i == GLOW_ITEM else 0.05)
        d = 1 if i == GLOW_ITEM else 5                   # no item com brilho, a borda colorida em volta também sai
        icons |= cv2.dilate(icon.astype(np.uint8), np.ones((d, d), np.uint8)) > 0
        rect_t[max(0, lb[1] - m):lb[3] + m, max(0, lb[0] - m):lb[2] + m] = True   # caixas: não servem de fonte
        if i == GLOW_ITEM:                               # brilho do item marcado na imagem
            g = max(4, int(30 * sx))
            glow_t[max(0, ib[1] - g):ib[3] + g, max(0, ib[0] - g):ib[2] + g] = True
    target = np.zeros((h, w), bool)
    if tbox:                                             # título da imagem: sai e volta redesenhado
        rect_t[max(0, tbox[1] - m):tbox[3] + m, max(0, tbox[0] - m):tbox[2] + m] = True
        target |= label_mask(img, tbox, icons, sx)
    for i, (n, t, ib, lb) in enumerate(items):
        target |= label_mask(img, lb, icons, sx)
        if i == GLOW_ITEM:
            g = max(4, int(30 * sx))
            target |= glow_mask(img, (ib[0] - g, ib[1] - g, ib[2] + g, ib[3] + g), icons, sx)
    source = ~content & ~rect_t & ~glow_t
    plate = erase(img, target, source, center, icons, art, sx)
    if spec.get('core'):                                 # disco do meio sem o brilho do item marcado (perfil radial)
        plate = rebuild_core(plate, center, spec['core'] * bx, icons, feather=max(4, int(round(12 * sx))))
    if tbox:
        tw = tbox[2] - tbox[0]
        lab, _ = render_label(title['text'], (tbox[3] - tbox[1]) * 0.62, font_path, False, max_w=tw, colors=title.get('colors'))
        lx = int(round((tbox[0] + tbox[2]) / 2 - lab.shape[1] / 2)); ly = int(round((tbox[1] + tbox[3]) / 2 - lab.shape[0] / 2))
        plate = _over(plate, lab, lx, ly)
    out = os.path.join(bin_dir, 'hd', spec['out'])
    os.makedirs(out, exist_ok=True)
    write_bmp32(os.path.join(out, 'fundo.bmp'), np.concatenate([plate, np.full((h, w, 1), 255, np.uint8)], 2))
    lines = [spec.get('header', '; menu principal 16:9 (tools/hd_menu/menu16x9.py): posições em pixels de fundo.bmp'),
             '[fundo]', 'w=%d' % w, 'h=%d' % h, 'centro=%.0f,%.0f' % center]
    caps = []
    for i, (n, t, ib, lb) in enumerate(items):
        caps.append((lb[3] - lb[1]) * 0.62)
    cap = min(caps)                                      # todos os rótulos com a mesma altura de letra
    for i, (n, t, ib, lb) in enumerate(items):
        a = sprites[i]
        x0, y0, x1, y1 = ib
        icon = premul(img[y0:y1, x0:x1].astype(np.float32), a)
        write_bmp32(os.path.join(out, 'icone_%d.bmp' % i), icon)
        glow, gpad = glow_sprite(a, grow=max(3, int(10 * sx)), blur=max(2, int(14 * sx)), strength=1.0)
        write_bmp32(os.path.join(out, 'brilho_%d.bmp' % i), glow)
        lw = lb[2] - lb[0]
        lbl, ctop = render_label(t, cap, font_path, False, max_w=lw)
        lhl, ctop2 = render_label(t, cap, font_path, True, max_w=lw)
        write_bmp32(os.path.join(out, 'rotulo_%d.bmp' % i), lbl)
        write_bmp32(os.path.join(out, 'rotulo_%d_hl.bmp' % i), lhl)
        lcx, lcy = (lb[0] + lb[2]) / 2, (lb[1] + lb[3]) / 2
        lx, ly = int(round(lcx - lbl.shape[1] / 2)), int(round(lcy - lbl.shape[0] / 2))
        hx, hy = int(round(lcx - lhl.shape[1] / 2)), int(round(lcy - lhl.shape[0] / 2))
        area = (min(ib[0], lb[0]), min(ib[1], lb[1]), max(ib[2], lb[2]), max(ib[3], lb[3]))
        lines += ['[item%d]' % i, 'nome=%s' % n,
                  'icone=%d,%d' % (x0, y0), 'brilho=%d,%d' % (x0 - gpad, y0 - gpad),
                  'rotulo=%d,%d' % (lx, ly), 'rotulo_hl=%d,%d' % (hx, hy), 'area=%d,%d,%d,%d' % area]
    with open(os.path.join(out, 'layout.ini'), 'w', encoding='latin-1', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')
    log('%s: %d itens em %s' % (tag, len(items), out))
    return out


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    fp = sys.argv[3] if len(sys.argv) > 3 else os.path.join(sys.argv[2], 'hd', 'letras', 'LilitaOne-Regular.ttf')
    build_menu16x9(sys.argv[1], sys.argv[2], fp)
