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


def polar_fill(img, target, source, center, angles=4096):
    """img com os pixels de target trocados pelo fundo de anéis: em coordenadas polares, cada raio é completado ao
    longo do ângulo a partir dos pixels de source (interpolação circular)"""
    h, w = img.shape[:2]
    cx, cy = center
    rmax = float(np.hypot(max(cx, w - cx), max(cy, h - cy))) + 2
    nr = int(np.ceil(rmax))
    flags = cv2.WARP_POLAR_LINEAR | cv2.INTER_LINEAR
    pol = cv2.warpPolar(img.astype(np.float32), (nr, angles), (cx, cy), rmax, flags)
    ok = cv2.warpPolar((source & ~target).astype(np.float32), (nr, angles), (cx, cy), rmax, cv2.WARP_POLAR_LINEAR | cv2.INTER_NEAREST) > 0.5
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
    back = cv2.warpPolar(out, (w, h), (cx, cy), rmax, flags | cv2.WARP_INVERSE_MAP)
    res = img.astype(np.float32).copy()
    res[target] = back[target]
    return np.clip(res + 0.5, 0, 255).astype(np.uint8)


def feather(mask, px):
    """máscara 0/1 -> peso suave (borda de px pixels para dentro)"""
    if px <= 0:
        return mask.astype(np.float32)
    d = cv2.distanceTransform(mask.astype(np.uint8), cv2.DIST_L2, 5)
    return np.clip(d / px, 0, 1).astype(np.float32)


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


def render_label(text, cap_px, font_path, hl=False, max_w=None):
    """rótulo cartunizado: degradê de cima para baixo, contorno escuro grosso, sombra suave. Devolve RGBA
    pré-multiplicado e a distância do topo da imagem ao topo das maiúsculas"""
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
    fill = np.asarray(m_fill, np.float32) / 255
    out = np.asarray(m_out, np.float32) / 255
    sh = cv2.GaussianBlur(np.roll(np.roll(out, shadow, 0), shadow // 2, 1), (0, 0), shadow)
    cap_top = oy + fontS.getbbox('H')[1]
    cap_bot = oy + fontS.getbbox('H')[3]
    y = np.arange(H, dtype=np.float32)[:, None]
    t = np.clip((y - cap_top) / max(1, cap_bot - cap_top), 0, 1)
    if hl:
        top, bot, edge = np.array([255, 251, 200]), np.array([255, 196, 40]), np.array([92, 36, 6])
    else:
        top, bot, edge = np.array([255, 214, 92]), np.array([238, 112, 22]), np.array([74, 22, 6])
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
    if hl:                                                                        # realce: halo dourado em volta
        halo = cv2.GaussianBlur(out, (0, 0), 3 * shadow) * 0.9
        ha = halo * (1 - a)
        rgb = rgb + np.array(GOLD, np.float32) * ha[..., None]
        a = a + ha
    rgb_s = np.where(a[..., None] > 1e-4, rgb / np.maximum(a[..., None], 1e-4), 0)
    pm = premul(rgb_s, a)
    img = Image.fromarray(pm, 'RGBA').resize((W // S, H // S), Image.LANCZOS)
    return np.asarray(img), cap_top / S


# ---------------------------------------------------------------- pacote
def build_menu16x9(ref_path, bin_dir, font_path, log=print):
    img = np.asarray(Image.open(ref_path).convert('RGB'))
    h, w = img.shape[:2]
    if abs(w / h - 16 / 9) > 0.02:
        raise ValueError('a imagem precisa ser 16:9 (%dx%d)' % (w, h))
    sx, sy = w / REF_W, h / REF_H
    items = [(n, t, _scale_box(ib, sx, sy), _scale_box(lb, sx, sy)) for n, t, ib, lb in ITEMS]
    content = np.zeros((h, w), bool)
    for b in CONTENT:
        x0, y0, x1, y1 = _scale_box(b, sx, sy); content[y0:y1, x0:x1] = True
    art = content.copy()                                 # logo e personagens (a faixa da emenda não passa por eles)
    for _, _, ib, lb in items:
        for b in (ib, lb):
            content[b[1]:b[3], b[0]:b[2]] = True
    center = ring_center(img, content)
    log('menu 16:9: centro dos anéis em %.0f, %.0f' % center)
    sprites, rect_t, icons, glow_t = [], np.zeros((h, w), bool), np.zeros((h, w), bool), np.zeros((h, w), bool)
    m = max(4, int(24 * sx))
    for i, (n, t, ib, lb) in enumerate(items):
        a = outline_sprite(img, ib)
        sprites.append(a)
        icon = np.zeros((h, w), bool); icon[ib[1]:ib[3], ib[0]:ib[2]] = a > (0.5 if i == GLOW_ITEM else 0.05)
        d = 1 if i == GLOW_ITEM else 5                   # no item com brilho, a borda colorida em volta também sai
        icons |= cv2.dilate(icon.astype(np.uint8), np.ones((d, d), np.uint8)) > 0
        rect_t[max(0, lb[1] - m):lb[3] + m, max(0, lb[0] - m):lb[2] + m] = True
        if i == GLOW_ITEM:                               # brilho do item marcado na imagem: tudo fora do ícone na caixa
            g = max(4, int(30 * sx))
            glow_t[max(0, ib[1] - g):ib[3] + g, max(0, ib[0] - g):ib[2] + g] = True
    rect_t &= ~icons; glow_t &= ~icons
    source = ~content & ~rect_t & ~glow_t
    model = polar_fill(img, rect_t | glow_t, source, center).astype(np.float32)    # anéis sem nada por cima
    diff = np.abs(img.astype(np.float32) - model).max(2)
    lab = cv2.dilate(((diff > 14) & rect_t).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (41, 41))) > 0
    target = (lab & ~icons) | glow_t
    # emenda: a diferença entre a imagem e o modelo numa faixa em volta da área trocada é levada para dentro dela
    band = (cv2.dilate(target.astype(np.uint8), np.ones((61, 61), np.uint8)) > 0) & ~target & ~icons & ~art
    dimg = (img.astype(np.float32) - model) * band[..., None]
    num = cv2.GaussianBlur(dimg, (0, 0), 18)
    den = cv2.GaussianBlur(band.astype(np.float32), (0, 0), 18)[..., None]
    corr = np.where(den > 1e-3, num / np.maximum(den, 1e-3), 0)
    filled = model + corr
    inside = (target | icons).astype(np.uint8)            # sem degradê junto do ícone: o brilho sai inteiro
    wgt = (np.clip(cv2.distanceTransform(inside, cv2.DIST_L2, 5) / 10.0, 0, 1) * target)[..., None]
    plate = np.clip(img.astype(np.float32) * (1 - wgt) + filled * wgt + 0.5, 0, 255).astype(np.uint8)
    out = os.path.join(bin_dir, 'hd', 'menu16x9')
    os.makedirs(out, exist_ok=True)
    write_bmp32(os.path.join(out, 'fundo.bmp'), np.concatenate([plate, np.full((h, w, 1), 255, np.uint8)], 2))
    lines = ['; menu principal 16:9 (tools/hd_menu/menu16x9.py): posições em pixels de fundo.bmp',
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
    log('menu 16:9: %d itens em %s' % (len(items), out))
    return out


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    fp = sys.argv[3] if len(sys.argv) > 3 else os.path.join(sys.argv[2], 'hd', 'letras', 'LilitaOne-Regular.ttf')
    build_menu16x9(sys.argv[1], sys.argv[2], fp)
