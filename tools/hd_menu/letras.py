"""Letras novas dos menus (Opção 1): cada letra do jogo (uma textura de 16x16, branca com sombra, que o jogo pinta
pela cor do vértice) redesenhada na fonte Lilita One, com contorno escuro e degradê, no mesmo lugar e tamanho da
original; e os números amarelos do HUD no mesmo estilo.

O mod exporta as originais para bin\\hd\\letras\\fonte (e as do HUD para bin\\hd\\hud\\fonte); este módulo grava
bin\\hd\\letras\\<hash>.bmp (4x) e os números em bin\\hd\\hud\\medalhao. A fonte (licença OFL) é baixada para a pasta
cache, com o OFL.txt ao lado; ela não vai para o repositório.
"""
import os
import shutil
import urllib.request
import numpy as np
from PIL import Image, ImageDraw, ImageFont

from hud import read_bmp32, write_bmp32

FONT_URL = 'https://raw.githubusercontent.com/google/fonts/main/ofl/lilitaone/'
FONT_FILE, FONT_LICENSE = 'LilitaOne-Regular.ttf', 'OFL.txt'
FIT_MARGIN = 0.3        # o jogo desenha cada letra com s de 0,018 a 0,982: a coluna 0 da textura aparece pela metade
GLYPH_ASPECT = 1.6               # na tela, cada linha da textura de letra é 1,6x mais alta que uma coluna é larga
DIGIT_ASPECT = 4.084 / 2.796     # números do HUD (quad de 86,25x126 em 1440)
INK, SHADOW = (30, 26, 42), (0, 0, 0)
I_OUTLINE = 0.3                # contorno do I de 3 texels: com 0,35, o miolo ficava mais fino que as pernas do N (9 px contra 11)
I_SHADOW_ALPHA = 1.0           # sombra do I de 3 texels opaca: do lado ela só tem meia coluna e a meio-tom sumia (opção B do Night)
I_EXTRA = 1                    # I largo: o mod dá ao I e ao Í I_AVANCO a mais na tabela de avanço do jogo (eram 4 e 6, com
I_AVANCO = 2                   # 1 de folga contra 2 das outras letras): 1 texel a mais de letra e 1 de folga; com isso o
                               # I tem o contorno e a sombra das outras. O pacote grava hd\letras\i_largo.txt para o mod
WIDEN_X = 1.25                 # a Lilita é mais estreita que a letra do jogo: alarga até 25% (sem passar da original)
# Ç de 16x32: o jogo desenha a textura num quadro de 18 linhas das letras de 16x16 (medido em capturas a 2560x1440:
# 103,5 px contra 91,5 do O, com o mesmo topo), então cada linha dela vale 18/32 de uma linha normal. A linha de cima e a
# de base das maiúsculas (7 e 14 nas letras de 16x16) caem nas linhas 12,44 e 24,89 dela; a cedilha vai embaixo
TALL_ROWS = 18
SPECIAL = {'dcd166d99a4b576d': dict(aspect=GLYPH_ASPECT * TALL_ROWS / 32, metrics=(7 * 32 / TALL_ROWS, 14 * 32 / TALL_ROWS))}

# hash de desenho da textura -> caractere (montado do despejo da versão PT-BR; as letras que não estão aqui ficam no xBR)
CHARS = {
    '455b345b63177fb0': 'Õ', 'c50ebc7bed24c0f8': 'Õ',
    '564c98084158291f': '0', 'ab7e49f8e5c9978a': '1', 'b4f2a4ef7ad79896': '2', 'b9e5017491cd6bd5': '3',
    'c6622c013d5cb515': '4', '90f156bd20a70ee7': '5', '4e782ae4a5e5aa16': '6', '2af594735f0939b3': '7',
    '053433e4b2ec2089': '8', 'cc5dc467b1f36752': '9', 'de79efc1187854cb': 'A', '35c2c5150b74b0ea': 'B',
    'e15c4b1849d82390': 'C', '9ab410dd2ec32d95': 'D', '64da2ddc2dc0c20f': 'E', '7bfb007a033fcfcb': 'F',
    'cef62c3b523bca08': 'G', '550cd72b17915a6f': 'H', 'c5363aa3dd02343a': 'I', 'df776ca73b3f49ba': 'J',
    'db2316d9be39d826': 'K', '283fc4277130b429': 'L', '9353e13cd13d3d26': 'M', 'db893ad4aed1e0dd': 'N',
    'd61e820769ad6ef9': 'O', '52404156074102ee': 'P', '55d13c075fbc8ad2': 'Q', 'a0239ce51e365752': 'R',
    '3e3984257d7f505a': 'S', '1831bfeeaf582b53': 'T', '4c1b97f6b6f77249': 'U', '9e67d847c1b96678': 'V',
    '0cd96f880397140e': 'W', '9ad00533accb12b2': 'X', '8bba8b66fc8286db': 'Y', '139d09e0a1221af1': 'Z',
    '75483015d52c4802': '!', '56b65736a62fa453': '?', '0301d9c626521068': ',', 'c410d9cf05561cb7': ';',
    '5e5ef1e7c52a58a8': "'", 'd3727e38ef56f24e': 'H', 'f7eeee695f2cadd8': 'I', 'd98e2397ab08ae38': 'J',
    'ba8bc21808321dd7': 'K', '0c2d3c4a4be7c8c8': 'L', '1244c0c5ad1cf26e': 'M', 'f4070c09d2c559dc': 'N',
    'a4c0af7ed2b2c95b': 'O', '3976d58b79b04030': 'P', 'e77f01975c84d402': 'Q', 'd834c77f430011b4': 'R',
    '8a6f24338165a487': 'S', '2394d92b3345ca55': 'T', 'f9116385d1b888e3': 'U', '7b922a218f546b7f': 'V',
    '115f6b07e5b398cf': 'W', 'e89d91b7a472ef99': 'X', '8fd84f5e07fadca0': 'Y', 'a1099bbeaffa0693': 'Z',
    '324e7c9d068e0a71': '"', '252b1b44d340ce34': '%', '277a86b012af02b5': '(', '4d131c8ecf566382': ')',
    '22fc0536c8641f08': '*', '7273c113187a5441': '+', '0a9945d47d1e74dc': '-', '37ba6833ec45134a': '/',
    '839627140482a809': ':', '55c077bd77cc11ee': '?', 'dcd166d99a4b576d': 'Ç', 'c0a22ec388f2bd23': 'Ü',
    '8e5c0efda9ae0b24': 'É', '1f549588991b3e03': 'Â', 'ac249a5eceea0e7e': 'Ä', 'd1cd3b1eed4c0abe': 'À',
    '1133637f906822d7': 'Å', 'd36d78d6e72fd9c2': 'Ê', '11e7d4253dc0f27d': 'Ë', 'e9a22e515cd4c17e': 'È',
    '287c486ff2ba69e6': 'Ï', 'a938f8c51a176782': 'Î', '56793acc501f39b4': 'Ì', '12564ad76d9f35ec': 'Ô',
    '37549199b3ed3353': 'Ö', '7d8d41fe7a61e850': 'Ò', '8812b8ce92add9b7': 'Û', 'c0bd46e6152bc4ba': 'Ù',
    '20d674438ca46896': 'Á', '34b05d1a3cbbb422': 'Í', '28b75e2c6863a939': 'Ó', '66085af0d71d90d2': 'Ú',
    'd33b8759d616831c': 'Ã', '78d8db723ff9d23f': 'Ñ', 'f7844ad6589cfc2b': '¿', 'e3c0d45605988aea': '¡',
    'ec486b43c48aa0b3': '&', '7759b001f2a635e1': '«', 'dbae5673e5fc5661': '»', '7a3aab6ff9988113': '[',
    '71aa86f8f34baaa3': ']',
    '3390e8fa8e7291ce': '.', '4f9ad6b9e366c682': '.', '5ef749858b0c5889': ':', '75cc4f48bee38bac': ':',
    '83ccf82caee5e12a': '\u2019', '0a533baf0b80483e': '\u25ba', 'ce70b68de0f583d4': '\u25c4',   # ’ e as setas das dicas
}
ARROWS = '\u25ba\u25c4'               # a Lilita não tem as setas: triângulos desenhados, no mesmo estilo
I_FAMILY = 'IÍÌÎÏ'
BIG = {'0a9945d47d1e74dc', '0c2d3c4a4be7c8c8', '115f6b07e5b398cf', '1244c0c5ad1cf26e', '22fc0536c8641f08', '2394d92b3345ca55', '252b1b44d340ce34', '277a86b012af02b5', '324e7c9d068e0a71', '37ba6833ec45134a', '3976d58b79b04030', '4d131c8ecf566382', '55c077bd77cc11ee', '7273c113187a5441', '7b922a218f546b7f', '839627140482a809', '8a6f24338165a487', '8fd84f5e07fadca0', 'a1099bbeaffa0693', 'a4c0af7ed2b2c95b', 'ba8bc21808321dd7', 'd3727e38ef56f24e', 'd834c77f430011b4', 'd98e2397ab08ae38', 'e77f01975c84d402', 'e89d91b7a472ef99', 'f4070c09d2c559dc', 'f7eeee695f2cadd8', 'f9116385d1b888e3',
       '455b345b63177fb0'}   # conjunto maior (H-Z, símbolos e o Õ com corpo nas linhas 4-13)
DIGITS = ['8a24a8a3dc058391', 'db0a957bf8a45c7e', '5e0ceaf077778bb8', '1cdb8f624aa4c960', '92580ff79274a8f4',
          '593232224dc3f8c3', '08757f739ab6f819', '4f1dd2973af8b13e', 'e72f6db3dc68fc82', 'f07de88f84ea054a']
PERCENT = '88d23ca06bc73a6c'


def get_font(cache, log=print):
    """caminho da Lilita One na pasta cache (baixa na primeira vez, com a licença)"""
    os.makedirs(cache, exist_ok=True)
    p = os.path.join(cache, FONT_FILE)
    for name in (FONT_FILE, FONT_LICENSE):
        q = os.path.join(cache, name)
        if not os.path.exists(q):
            log('baixando %s' % name)
            urllib.request.urlretrieve(FONT_URL + name, q)
    return lambda size: ImageFont.truetype(p, size)


def ink_box(src):
    """caixa (x0, y0, x1, y1, exclusiva) da tinta clara da letra original, sem a sombra; None se não houver"""
    lum = src[..., :3].astype(np.float64).mean(-1) / 255
    ink = (src[..., 3] > 127) & (lum > 0.55)
    if not ink.any():
        return None
    ys, xs = np.nonzero(ink)
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1


def solid_stem(m, body_h):
    """I sem serifa: as últimas body_h linhas (o corpo) ficam cheias de ponta a ponta da tinta; o acento, se houver,
    fica como está. Com serifa, o I fino vira "ı" no jogo (o miolo some entre as duas serifas)."""
    out = np.array(m, np.uint8)
    body = out[max(0, out.shape[0] - int(body_h)):]
    cols = np.nonzero((body > 0).any(axis=0))[0]
    if len(cols):
        body[:, cols[0]:cols[-1] + 1] = 255
    return out


def _render(ch, box, w, h, aspect, font, top, bottom, outline, shadow, inset, metrics=None, fit=True, stem=None, ref_aspect=None):
    """desenho em 4x: miolo com degradê (top -> bottom), contorno e sombra; a letra fica na linha de base e na altura
    das maiúsculas do conjunto (metrics = (altura, base) em texels; sem ele, a caixa da própria letra), centrada na
    caixa da original e estreitada se passar da largura dela. Tudo num canvas em unidades da tela (16 px por unidade)
    reduzido depois para a textura. O recuo (inset) e a sombra valem em linhas de ref_aspect (as letras de 16x16): a
    textura alta do Ç tem linhas de metade da altura, e sem isso ela sairia com o recuo e a sombra pela metade.
    stem: colunas (x0, x1) da haste da original (Í, Ì, Î, Ï): a haste nova tem a largura da do I, no lugar dela."""
    S = 16
    outline0 = outline
    ra = aspect if ref_aspect is None else ref_aspect
    CW, CH = int(round(w * S)), int(round(h * aspect * S))
    x0, y0, x1, y1 = box
    cap, base = metrics if metrics else (y1 - y0, y1)
    tcap = (cap * aspect - 2 * inset * ra) * S             # altura das maiúsculas, em px do canvas (unidades da tela x 16)
    baseline = (base * aspect - inset * ra) * S
    if tcap <= 1 or x1 <= x0:
        return None
    if ch in ARROWS:                                       # seta: triângulo na altura das maiúsculas
        hh = int(round(tcap)); ww = max(2, int(round(tcap * 0.62)))
        m = Image.new('L', (ww, hh))
        pts = [(0, 0), (ww - 1, (hh - 1) / 2), (0, hh - 1)] if ch == '\u25ba' else [(ww - 1, 0), (0, (hh - 1) / 2), (ww - 1, hh - 1)]
        ImageDraw.Draw(m).polygon(pts, fill=255)
        top_off = -hh                                      # a base do triângulo na linha de base
    else:
        P = 400
        hb = font(P).getbbox('H', anchor='ls')
        size = max(4, int(round(P * tcap / max(1, -hb[1]))))
        f = font(size)
        l, t, r, b = f.getbbox(ch, anchor='ls')
        if r <= l or b <= t:
            return None
        m = Image.new('L', (r - l + 8, b - t + 8))
        ImageDraw.Draw(m).text((4 - l, 4 - t), ch, font=f, fill=255, anchor='ls')
        bb = m.getbbox()
        if not bb:
            return None
        m = m.crop(bb)
        top_off = t + bb[1] - 4                            # topo da tinta em relação à linha de base
    left, cx = x0, (x0 + x1) / 2
    thin = False                                           # I fino: contorno de 0,3 dos lados, o das outras em cima e embaixo
    if fit:                                                # letra do menu: o jogo a põe no espaço da original, nada passa dela
        left = x0 + FIT_MARGIN                             # o jogo mostra a textura a partir de 0,3 texel (s = 0,018)
        right = min(x1 + 0.5, w - FIT_MARGIN)              # o contorno pode usar meia coluna da sombra da original (se houver)
        if right - left < 5 and not (ch in I_FAMILY and I_EXTRA):   # letra fina (!, I sem o texel a mais): contorno mais fino
            outline = min(outline, I_OUTLINE if ch in I_FAMILY else 0.35)
            thin = ch in I_FAMILY
        outline = min(outline, 0.25 * (right - left))
        fw = max((right - left - 2 * outline), 0.5 * (right - left)) * S   # corpo: a caixa menos o contorno dos dois lados
        cx = (left + right) / 2
        gw = min(m.width * WIDEN_X, fw)
    else:                                                  # número do HUD: o quad mostra a textura inteira
        fw = (x1 - x0 - 2 * inset) * S
        gw = min(m.width * WIDEN_X, fw * 1.05)
    if ch.isalnum():
        gw = max(gw, fw * 0.7)                             # a fina (I) não deixa buraco no espaçamento do jogo
    if fit and ch in I_FAMILY and stem is not None:       # I acentuado: a caixa da original é mais larga por causa do acento;
        sl, sr = stem[0] + FIT_MARGIN, min(stem[1] + 0.5, w - FIT_MARGIN)   # a haste segue a regra do I, nas colunas dela,
        thin = sr - sl < 5 and not I_EXTRA                 # e o acento fica com a largura da fonte, sobre a haste
        outline = min(min(outline0, I_OUTLINE) if thin else outline0, 0.25 * (sr - sl))
        sw = int(round(max(sr - sl - 2 * outline, 0.5 * (sr - sl)) * S))
        a = np.asarray(m); nb = min(a.shape[0], int(round(tcap)))
        body, acc = a[a.shape[0] - nb:], a[:a.shape[0] - nb]
        bc = np.nonzero((body > 127).any(0))[0]; b0, b1 = bc.min(), bc.max() + 1
        ac = np.nonzero((acc > 127).any(0))[0] if acc.size else np.zeros(0, int)
        parts = [(Image.fromarray(np.ascontiguousarray(body[:, b0:b1])).resize((max(1, sw), nb), Image.LANCZOS),
                  0.0, a.shape[0] - nb)]               # (imagem, centro x em relação ao centro da haste, linha de cima)
        if len(ac):
            a0, a1 = ac.min(), ac.max() + 1
            aw = int(round(min((a1 - a0) * WIDEN_X, fw)))
            parts.append((Image.fromarray(np.ascontiguousarray(acc[:, a0:a1])).resize((max(1, aw), acc.shape[0]), Image.LANCZOS),
                          ((a0 + a1) / 2 - (b0 + b1) / 2) * WIDEN_X, 0))
            p, d, y = parts[-1]                            # o acento fica dentro da caixa da original (com o contorno): na
            sc = (sl + sr) / 2 * S                         # haste encostada na coluna 0, ele anda para dentro
            dmin = (left + outline) * S - sc + p.width / 2
            dmax = (right - outline) * S - sc - p.width / 2
            parts[-1] = (p, min(max(d, dmin), dmax) if dmin <= dmax else (dmin + dmax) / 2, y)
        lo = min(d - p.width / 2 for p, d, _ in parts); hi = max(d + p.width / 2 for p, d, _ in parts)
        mm = Image.new('L', (int(np.ceil(hi - lo)) + 1, a.shape[0]))
        for p, d, y in parts:
            mm.paste(p, (int(round(d - p.width / 2 - lo)), y), p)
        m = mm
        cx = ((sl + sr) / 2 * S + (lo + hi) / 2) / S       # centro da haste no centro das colunas da haste original
    else:
        if fit and ch in I_FAMILY:
            gw = fw                                        # I sem a caixa do I do conjunto: barra na largura do espaço
        if abs(gw - m.width) >= 1:
            m = m.resize((max(1, int(round(gw))), m.height), Image.LANCZOS)
    if ch in I_FAMILY:
        m = Image.fromarray(solid_stem(np.asarray(m), min(m.height, tcap)))
    if ch == '/':                                          # a barra da fonte é fina ao lado das letras: engrossa até 2,25 colunas
        a = np.asarray(m).copy(); row = a[a.shape[0] // 2] > 127
        need = int(round(2.25 * S)) - int(row.sum())
        if need > 1:
            pad = need // 2 + 1
            a = np.pad(a, ((0, 0), (pad, pad))); d = a.copy()
            for k in range(1, pad + 1):
                d[:, k:] = np.maximum(d[:, k:], a[:, :-k]); d[:, :-k] = np.maximum(d[:, :-k], a[:, k:])
            m = Image.fromarray(d).crop(Image.fromarray(d).getbbox())
            if m.width > fw:                               # engrossada, ainda cabe no espaço da original
                m = m.resize((max(1, int(round(fw))), m.height), Image.LANCZOS)
    o = max(1, int(round(outline * S)))
    o0 = max(1, int(round(outline0 * S)))
    ring_r = o0 // 2 + max(0, o0 // 2 - 1)                 # raio que o anel das outras letras tem de fato (0,6 -> 9 px, 0,56)
    by0 = baseline + top_off                               # topo da tinta, com a linha de base no lugar
    limit = CH - (max(o, ring_r) if thin else o) - shadow * ra * S - 0.5 * aspect * S   # contorno e sombra cabem na textura (cauda do Q, cedilha), com
                                                           # 2 linhas livres na textura 4x (o filtro bilinear não corta)
    if fit and by0 + m.height > limit:                    # (só as letras: os números do HUD ficam como eram)
        k = int(round(baseline - by0))                     # linhas de m acima da linha de base
        if 0 < k < m.height and limit - baseline >= 2:
            a = np.asarray(m)
            low = Image.fromarray(a[k:]).resize((m.width, int(limit - baseline)), Image.LANCZOS)
            mm = Image.new('L', (m.width, k + low.height)); mm.paste(Image.fromarray(a[:k]), (0, 0)); mm.paste(low, (0, k))
            m = mm
    gh = m.height
    fill = Image.new('L', (CW, CH))
    fill.paste(m, (int(round(cx * S - m.width / 2)), int(round(by0))))
    from PIL import ImageFilter
    if thin:                                               # o anel abaixo arredondava 0,3 para 0,19 texel: o I ficava sem borda
        rg = _dilate(np.asarray(fill), o, ring_r)
        rg[:, :int(np.ceil(left * S))] = 0                 # e não passa da faixa que o jogo mostra (o arredondamento da posição
        rg[:, int(np.floor(right * S)):] = 0               # da haste do Î a empurrava 1 px para a coluna cortada)
        ring = Image.fromarray(rg)
    else:
        ring = fill.filter(ImageFilter.MaxFilter(2 * (o // 2) + 1))
        for _ in range(max(0, o // 2 - 1)):
            ring = ring.filter(ImageFilter.MaxFilter(3))
    sh = Image.new('L', (CW, CH))
    sh.paste(ring, (int(round(shadow * S)), int(round(shadow * ra * S))))
    yy = (np.arange(CH)[:, None] - by0) / max(gh, 1)
    t = np.clip(yy, 0, 1)
    col = (np.array(top, float)[None, None] * (1 - t[..., None]) + np.array(bottom, float)[None, None] * t[..., None])
    col = np.broadcast_to(col, (CH, CW, 3))
    out = np.zeros((CH, CW, 4))

    def over(mask, rgb, alpha=1.0):
        a = np.asarray(mask, np.float64)[..., None] / 255 * alpha
        out[..., :3] = out[..., :3] * (1 - a) + np.broadcast_to(rgb, (CH, CW, 3)) * a
        out[..., 3:] = out[..., 3:] + (1 - out[..., 3:]) * a
    over(sh, np.array(SHADOW, float), I_SHADOW_ALPHA if thin else 0.5)
    over(ring, np.array(INK, float))
    over(fill, col)
    img = Image.fromarray(np.clip(out[..., :3] / np.maximum(out[..., 3:], 1e-6), 0, 255).astype(np.uint8))
    al = Image.fromarray(np.clip(out[..., 3] * 255 + 0.5, 0, 255).astype(np.uint8))
    img = img.resize((w * 4, h * 4), Image.LANCZOS); al = al.resize((w * 4, h * 4), Image.LANCZOS)
    rgba = np.dstack([np.asarray(img), np.asarray(al)])
    if thin:                                               # I fino: o contorno e a sombra encostam nos limites da coluna; o rastro
        rgba = _trim_column(rgba, int(left * 4), min(int(round((x1 + 1) * 4)), w * 4))   # do filtro sairia dela
    rgba[rgba[..., 3] == 0, :3] = 0
    return rgba


def _trim_column(rgba, c0, c1):
    """zera as colunas da textura 4x fora de [c0, c1): o rastro do filtro de redução (alfa ~20) na coluna que o jogo
    corta e no vão antes da letra seguinte"""
    rgba = rgba.copy()
    rgba[:, :c0] = 0
    rgba[:, c1:] = 0
    return rgba


def _dilate(a, rx, ry):
    """máximo num retângulo de (2*rx+1) x (2*ry+1) px: anel com uma espessura dos lados e outra em cima e embaixo"""
    h = a.copy()
    for k in range(1, rx + 1):
        h[:, k:] = np.maximum(h[:, k:], a[:, :-k]); h[:, :-k] = np.maximum(h[:, :-k], a[:, k:])
    v = h.copy()
    for k in range(1, ry + 1):
        v[k:] = np.maximum(v[k:], h[:-k]); v[:-k] = np.maximum(v[:-k], h[k:])
    return v


def render_glyph(ch, src, font, metrics=None, aspect=GLYPH_ASPECT):
    """letra nova (4x) para a textura original src (RGBA, de pé): branca com degradê, contorno escuro e sombra"""
    box = ink_box(src)
    if box is None:
        return None
    h, w = src.shape[:2]
    stem = None
    if ch in I_FAMILY[1:] and metrics:                     # haste de Í, Ì, Î e Ï: colunas das linhas do corpo da original
        cap, base = metrics
        stem = ink_box(src[max(0, base - cap):base])
        stem = (stem[0], stem[2] + I_EXTRA) if stem else None
    if ch in I_FAMILY and I_EXTRA:                         # o texel a mais que o avanço novo do mod abre à direita
        box = (box[0], box[1], min(w, box[2] + I_EXTRA), box[3])
    return _render(ch, box, w, h, aspect, font, (255, 255, 255), (206, 206, 214), 0.6, 0.5, 0.3, metrics,
                   stem=stem, ref_aspect=GLYPH_ASPECT)


def digit_texture(ch, src, font):
    """número do HUD (4x): amarelo com degradê, contorno escuro grosso e sombra, na caixa do original"""
    box = ink_box(src)
    if box is None:
        return None
    h, w = src.shape[:2]
    return _render(ch, box, w, h, DIGIT_ASPECT, font, (255, 240, 122), (255, 168, 28), 1.6, 1.0, 0.8, fit=False)


def build_letras_pack(bin_dir, font, log=print):
    """grava as letras novas (bin\\hd\\letras) e os números do HUD (bin\\hd\\hud\\medalhao); devolve quantas"""
    n = 0
    src_dir, out_dir = os.path.join(bin_dir, 'hd', 'letras', 'fonte'), os.path.join(bin_dir, 'hd', 'letras')
    if os.path.isdir(src_dir):
        i_feitos = set()
        metrics = {}                                       # altura das maiúsculas e linha de base de cada conjunto (do H)
        for hh in (BIG, set(CHARS) - BIG):
            ref = None
            for k in hh:
                p = os.path.join(src_dir, k + '.bmp')
                if CHARS[k] == 'H' and os.path.exists(p):
                    bx = ink_box(read_bmp32(p))
                    if bx:
                        ref = (bx[3] - bx[1], bx[3])
            for k in hh:
                if ref:
                    metrics[k] = ref
        for f in sorted(os.listdir(src_dir)):
            h = f[:16].lower()
            if not f.lower().endswith('.bmp') or h not in CHARS:
                continue
            src = read_bmp32(os.path.join(src_dir, f))
            if h in SPECIAL:
                out = render_glyph(CHARS[h], src, font, SPECIAL[h]['metrics'], SPECIAL[h]['aspect'])
            else:
                out = render_glyph(CHARS[h], src, font, metrics.get(h) if src.shape[0] == 16 else None)
            if out is not None:
                write_bmp32(os.path.join(out_dir, h + '.bmp'), out); n += 1
                if CHARS[h] == 'I':
                    i_feitos.add(h)
        marca = os.path.join(out_dir, 'i_largo.txt')   # o mod só alarga o avanço com os dois I (pequeno e grande) largos
        if I_EXTRA and i_feitos == {k for k, c in CHARS.items() if c == 'I'}:
            with open(marca, 'w') as f:
                f.write('%d\n' % I_AVANCO)
        elif os.path.exists(marca):                        # aviso de um pacote anterior: o I deste é o estreito
            os.remove(marca)
    hsrc, hout = os.path.join(bin_dir, 'hd', 'hud', 'fonte'), os.path.join(bin_dir, 'hd', 'hud', 'medalhao')
    for ch, h in list(zip('0123456789', DIGITS)) + [('%', PERCENT)]:
        p = os.path.join(hsrc, h + '.bmp')
        if os.path.exists(p):
            out = digit_texture(ch, read_bmp32(p), font)
            if out is not None:
                write_bmp32(os.path.join(hout, h + '.bmp'), out); n += 1
    if n:
        log('letras novas: %d imagens' % n)
    return n


def install_font(bin_dir, cache):
    """copia a Lilita One (e a licença) para hd\\letras: o mod a usa no texto do menu principal e da
    Configuração, que o jogo desenha pelo Windows e não por texturas"""
    out = os.path.join(bin_dir, 'hd', 'letras')
    os.makedirs(out, exist_ok=True)
    for name in (FONT_FILE, FONT_LICENSE):
        shutil.copyfile(os.path.join(cache, name), os.path.join(out, name))
    return 2
