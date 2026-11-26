"""Tela "Carregar Jogo" em 16:9 a partir de uma imagem ilustrada (a do usuário; nada dela vai para o repositório).

A imagem traz os anéis, o título, o painel de vidro com a lista, as setas e os três botões. Este script:
  1. tira o que está escrito (título, linhas, faixa da linha escolhida, cenoura, setas e rótulos dos botões),
     completando os anéis por fora do painel e o vidro por dentro;
  2. amplia o fundo 2x (Real-ESRGAN anime, como o pacote HD dos menus) e redesenha a borda do painel nítida;
  3. recorta os ícones e a cenoura, desenha rótulos, título, setas e a faixa em alta resolução;
  4. grava tudo em bin/hd/carregar16x9 com um layout.ini que o mod lê (dinput.dll, l16_*).

Uso: python carregar16x9.py <imagem 16:9> <pasta bin do jogo> [fonte .ttf]
"""
import os
import sys
import numpy as np
import cv2
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from menu16x9 import ring_center, label_mask, erase, outline_sprite, premul, glow_sprite, render_label   # noqa: E402
from hud import write_bmp32   # noqa: E402

REF_W, REF_H = 1344, 756       # tamanho da imagem de referência (as caixas abaixo estão nessa escala)
BOXES = {
    'titulo': (330, 60, 970, 121),           # embaixo até a borda do painel: sombra das pernas do j, g e q
    'painel': (295, 122, 990, 545),          # borda clara de ~3,5 px, cantos arredondados (raio ~17)
    'linhas': (340, 168, 960, 270),          # texto, faixa dourada e cenoura
    'seta_cima': (998, 120, 1048, 158), 'seta_baixo': (998, 511, 1048, 548),
    'icone_voltar': (222, 588, 338, 684), 'rotulo_voltar': (220, 688, 334, 732),
    'icone_suprimir': (622, 580, 720, 692), 'rotulo_suprimir': (598, 688, 748, 736),
    'icone_carregar': (950, 564, 1072, 692), 'rotulo_carregar': (932, 690, 1088, 742),
    'cenoura': (896, 180, 962, 250),
}
ROWS = {'x': 372, 'margem': 11}       # início do texto; folga em cima e embaixo dentro do painel (pixels da referência)
LIST_ROWS = 10                          # linhas que a lista do jogo mostra (222 px / 22): o painel mostra todas
TITLE = 'Selecione o jogo salvo e clique em Carregar'
BUTTONS = [   # nome no jogo, caixa do ícone, caixa do rótulo, cores (None = laranja do menu principal)
    ('Voltar', 'icone_voltar', 'rotulo_voltar', None),
    ('Suprimir', 'icone_suprimir', 'rotulo_suprimir', ((150, 235, 255), (40, 170, 230))),
    ('Carregar', 'icone_carregar', 'rotulo_carregar', None),
]
CREAM, GOLD_BAR = (245, 235, 210), (225, 170, 70)


def scaled(name, sx, sy):
    b = BOXES[name]
    return (int(round(b[0] * sx)), int(round(b[1] * sy)), int(round(b[2] * sx)), int(round(b[3] * sy)))


# ---------------------------------------------------------------- fundo
def panel_content_mask(img, panel, sx=1.0):
    """o que está escrito dentro do painel de vidro (linhas, faixa dourada, cenoura): o que difere do próprio vidro
    (o vidro é liso) ou puxa para o vermelho, crescido uns pixels; a borda do painel fica"""
    h, w = img.shape[:2]
    inset = max(2, int(round(8 * sx)))
    x0, y0, x1, y1 = panel[0] + inset, panel[1] + inset, panel[2] - inset, panel[3] - inset
    rgb = img.astype(np.int16)
    smooth = cv2.medianBlur(img, 31).astype(np.int16)
    core = (np.abs(rgb - smooth).max(2) > 18) | (rgb[..., 0] > rgb[..., 2])
    inside = np.zeros((h, w), bool)
    inside[max(0, y0):min(h, y1), max(0, x0):min(w, x1)] = True
    g = max(1, int(round(3 * sx)))
    m = cv2.dilate((core & inside).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * g + 1, 2 * g + 1)))
    return (m > 0) & inside


def clean_panel(img, panel, regions, center, sx=1.0):
    """dentro do painel, tira o que está nas caixas regions (linhas, faixa, cenoura) e o que mais estiver escrito:
    o vidro é anel escurecido por igual, então os anéis vêm do próprio vidro (polar só com fonte dentro dele) mais a
    diferença local (erase). Um inpaint direto espalhava o dourado da faixa. Fora do painel nada muda."""
    h, w = img.shape[:2]
    inset = max(2, int(round(6 * sx)))
    inner = np.zeros((h, w), bool)
    inner[panel[1] + inset:panel[3] - inset, panel[0] + inset:panel[2] - inset] = True
    target = panel_content_mask(img, panel, sx)
    for x0, y0, x1, y1 in regions:
        target[max(0, y0):y1, max(0, x0):x1] = True
    target &= inner
    return erase(img, target, inner & ~target, center, ~inner, np.zeros((h, w), bool), sx)


def _cyan_core(img):
    """letras ciano (o "Suprimir"): o verde chega perto do azul e é claro, ao contrário dos anéis"""
    rgb = img.astype(np.int16)
    return (rgb[..., 1] > rgb[..., 2] - 40) & (rgb[..., 1] > 150) & (rgb[..., 0] < rgb[..., 1])


def clean_background(img):
    """img sem título, linhas, faixa, cenoura, setas e rótulos dos botões; ícones e painel ficam"""
    h, w = img.shape[:2]
    sx, sy = w / REF_W, h / REF_H
    pan = scaled('painel', sx, sy)
    content = np.zeros((h, w), bool)
    for k in BOXES:
        x0, y0, x1, y1 = scaled(k, sx, sy)
        content[max(0, y0):y1, max(0, x0):x1] = True
    center = ring_center(img, content)
    icons = np.zeros((h, w), bool)
    for k in ('icone_voltar', 'icone_suprimir', 'icone_carregar'):
        x0, y0, x1, y1 = scaled(k, sx, sy)
        icons[y0:y1, x0:x1] = True
    target = np.zeros((h, w), bool)
    for k in ('titulo', 'seta_cima', 'seta_baixo', 'rotulo_voltar', 'rotulo_carregar'):
        target |= label_mask(img, scaled(k, sx, sy), icons, sx)
    sel = (img.astype(np.int16).mean(2) > 170)                  # setas e título claros (creme)
    for k in ('seta_cima', 'seta_baixo', 'titulo'):
        target |= label_mask(img, scaled(k, sx, sy), icons, sx, core=sel)
    target |= label_mask(img, scaled('rotulo_suprimir', sx, sy), icons, sx, core=_cyan_core(img))
    inpan = np.zeros((h, w), bool); inpan[pan[1]:pan[3], pan[0]:pan[2]] = True
    target &= ~inpan                                             # dentro do painel, o vidro (abaixo)
    source = ~content
    out = erase(img, target, source, center, icons, np.zeros((h, w), bool), sx)
    return clean_panel(out, pan, [scaled('linhas', sx, sy), scaled('cenoura', sx, sy)], center, sx)


def upscale2(rgb, sess):
    """2x: Real-ESRGAN 4x reduzido por área (sess=None: Lanczos, para os testes)"""
    h, w = rgb.shape[:2]
    if sess is None:
        return cv2.resize(rgb, (2 * w, 2 * h), interpolation=cv2.INTER_LANCZOS4)
    from make_pack import esrgan
    return cv2.resize(esrgan(sess, rgb), (2 * w, 2 * h), interpolation=cv2.INTER_AREA)


def redraw_panel_border(img, panel, color, radius, width):
    """borda clara do painel desenhada por cima, nítida (retângulo de cantos arredondados, linha de width px)"""
    x0, y0, x1, y1 = panel
    S = 4                                                        # em 4x, reduzida no fim (borda suave)
    h, w = img.shape[:2]
    m = np.zeros((h * S, w * S), np.uint8)
    r, t = radius * S, width * S
    def rrect(mm, a0, b0, a1, b1, rr, v):
        cv2.rectangle(mm, (a0 + rr, b0), (a1 - rr, b1), v, -1)
        cv2.rectangle(mm, (a0, b0 + rr), (a1, b1 - rr), v, -1)
        for cx, cy in ((a0 + rr, b0 + rr), (a1 - rr, b0 + rr), (a0 + rr, b1 - rr), (a1 - rr, b1 - rr)):
            cv2.circle(mm, (cx, cy), rr, v, -1)
    rrect(m, x0 * S, y0 * S, x1 * S - 1, y1 * S - 1, r, 255)
    rrect(m, x0 * S + t, y0 * S + t, x1 * S - 1 - t, y1 * S - 1 - t, max(0, r - t), 0)
    a = cv2.resize(m.astype(np.float32) / 255, (w, h), interpolation=cv2.INTER_AREA)[..., None]
    out = img.astype(np.float32) * (1 - a) + np.array(color, np.float32) * a
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


# ---------------------------------------------------------------- peças desenhadas
def bar_sprite(w, h, color=GOLD_BAR, alpha=0.55, fade=0.18, edge=6):
    """faixa da linha escolhida: dourada, alfa cheio no meio e caindo a 0 nas pontas, bordas suaves em cima e embaixo"""
    x = np.linspace(0, 1, w, dtype=np.float32)
    ax = np.clip(np.minimum(x, 1 - x) / fade, 0, 1)
    ax = ax * ax * (3 - 2 * ax)
    y = np.arange(h, dtype=np.float32)
    ay = np.clip(np.minimum(y + 0.5, h - 0.5 - y) / max(1, edge), 0, 1)
    a = alpha * ay[:, None] * ax[None, :]
    rgb = np.empty((h, w, 3), np.float32); rgb[:] = color
    return premul(rgb, a)


def arrow_sprite(w, h, up, fill=CREAM, edge=(60, 30, 12), line=3, alpha=1.0):
    """seta (triângulo) creme com contorno escuro, desenhada em 4x e reduzida"""
    S = 4
    m_out = np.zeros((h * S, w * S), np.uint8); m_in = np.zeros_like(m_out)
    pad = line * S
    top, bot = pad, h * S - 1 - pad
    tip, base = (top, bot) if up else (bot, top)
    pts = np.array([[pad, base], [w * S - 1 - pad, base], [w * S // 2, tip]], np.int32)
    cv2.fillPoly(m_out, [pts], 255)
    cv2.polylines(m_out, [pts], True, 255, line * S * 2)
    cv2.fillPoly(m_in, [pts], 255)
    a_o = cv2.resize(m_out.astype(np.float32) / 255, (w, h), interpolation=cv2.INTER_AREA)
    a_i = cv2.resize(m_in.astype(np.float32) / 255, (w, h), interpolation=cv2.INTER_AREA)
    rgb = np.array(edge, np.float32) * (1 - a_i[..., None]) + np.array(fill, np.float32) * a_i[..., None]
    rgb = np.where(a_o[..., None] > 1e-4, rgb * np.maximum(a_i, a_o)[..., None] / np.maximum(a_o, 1e-4)[..., None], 0)
    return premul(rgb, a_o * alpha)


def bright_alpha(crop, sx=1.0):
    """alfa de um desenho claro sobre o vidro escuro (a cenoura): o que é laranja ou claro, sem buracos, mais o
    contorno fino em volta (o contorno escuro não se separa do vidro pelo traço)"""
    rgb = crop.astype(np.int16)
    m = ((rgb[..., 0] > rgb[..., 2] + 25) | (rgb.mean(2) > 95)).astype(np.uint8)
    m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
    ff = np.zeros((m.shape[0] + 2, m.shape[1] + 2), np.uint8); fill = m.copy()
    cv2.floodFill(fill, ff, (0, 0), 1); m = m | (1 - fill)          # buracos fechados
    g = max(1, int(round(2 * sx)))
    m = cv2.dilate(m, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * g + 1, 2 * g + 1)))
    return np.clip(cv2.GaussianBlur(m.astype(np.float32), (0, 0), 0.7) * 1.3, 0, 1)


def cut_sprite(img, box, sess, bright=False):
    """ícone recortado pelo contorno escuro (bright: pelo que é claro, ver bright_alpha) e ampliado 2x (cor pelo
    upscale2, alfa por Lanczos)"""
    x0, y0, x1, y1 = box
    a = bright_alpha(img[y0:y1, x0:x1], img.shape[1] / REF_W) if bright else outline_sprite(img, box)
    rgb = upscale2(np.ascontiguousarray(img[y0:y1, x0:x1]), sess)
    a2 = np.clip(cv2.resize(a, (rgb.shape[1], rgb.shape[0]), interpolation=cv2.INTER_LANCZOS4), 0, 1)
    return premul(rgb, a2), a2


def _off(rgba, alpha):
    out = rgba.astype(np.float32) * alpha
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


# ---------------------------------------------------------------- pacote
def build_carregar16x9(ref_path, bin_dir, font_path, log=print, cache=None):
    """pacote bin/hd/carregar16x9 a partir da imagem; cache = pasta do modelo Real-ESRGAN (None: Lanczos)"""
    img = np.asarray(Image.open(ref_path).convert('RGB'))
    h, w = img.shape[:2]
    if abs(w / h - 16 / 9) > 0.02:
        raise ValueError('a imagem precisa ser 16:9 (%dx%d)' % (w, h))
    sx, sy = w / REF_W, h / REF_H
    X, Y = 2 * sx, 2 * sy                                       # caixas da referência -> pixels do fundo novo
    sess = None
    if cache:
        from make_pack import get_session
        sess = get_session(cache)
    out = os.path.join(bin_dir, 'hd', 'carregar16x9')
    os.makedirs(out, exist_ok=True)
    pan = scaled('painel', sx, sy)
    edge = img[pan[1] + 20:pan[3] - 20, pan[0]:pan[0] + 4].astype(np.float32)
    lum = edge.mean(2)
    bcol = tuple(int(v) for v in np.median(edge[np.arange(lum.shape[0]), lum.argmax(1)], 0))
    plate = upscale2(clean_background(img), sess)
    pan2 = tuple(2 * v for v in pan)
    plate = redraw_panel_border(plate, pan2, bcol, int(round(34 * sx)), max(2, int(round(7 * sx))))   # medidos: raio 17, linha 3,5
    H2, W2 = plate.shape[:2]
    write_bmp32(os.path.join(out, 'fundo.bmp'), np.concatenate([plate, np.full((H2, W2, 1), 255, np.uint8)], 2))
    R = lambda v, k: int(round(v * k))                          # noqa: E731
    # as 10 linhas do jogo cabem no painel (na imagem cabiam 2, com 46 px entre elas: a letra fica um pouco menor)
    mg = R(ROWS['margem'], Y)
    pas = (pan2[3] - pan2[1] - 2 * mg) // LIST_ROWS
    rx, ry, cap, n = R(ROWS['x'], X), pan2[1] + mg + pas // 2, int(round(pas * 22 / 46)), LIST_ROWS
    cb = scaled('cenoura', sx, sy)
    fim = R(cb[0] - 14 * sx, 2)
    margin = R(30, X)
    bar = bar_sprite(fim - rx + 2 * margin, pas, edge=max(2, R(3, Y)))
    write_bmp32(os.path.join(out, 'faixa.bmp'), bar)
    car, _ = cut_sprite(img, cb, sess, bright=True)
    k = pas / (2 * 46 * sy)                                     # a cenoura acompanha a altura da linha
    if k < 0.999:
        car = np.asarray(Image.fromarray(car, 'RGBA').resize((max(1, int(car.shape[1] * k)), max(1, int(car.shape[0] * k))), Image.LANCZOS)).copy()
        car[..., :3] = np.minimum(car[..., :3], car[..., 3:4])
    write_bmp32(os.path.join(out, 'cenoura.bmp'), car)
    cx, cy = R(cb[0], 2), ry - car.shape[0] // 2
    tb = scaled('titulo', sx, sy)
    tit, _ = render_label(TITLE, R(26, Y), font_path, False, max_w=2 * (tb[2] - tb[0]), colors=(CREAM, (232, 214, 176)))
    write_bmp32(os.path.join(out, 'titulo.bmp'), tit)
    tx, ty = R(tb[0] + tb[2], 1) - tit.shape[1] // 2, R(tb[1] + tb[3], 1) - tit.shape[0] // 2 - R(4, Y)
    arrows = {}
    for k, up in (('seta_cima', True), ('seta_baixo', False)):
        a0, b0, a1, b1 = scaled(k, sx, sy)
        spr = arrow_sprite(2 * (a1 - a0), 2 * (b1 - b0), up, line=max(2, R(2, X)))
        write_bmp32(os.path.join(out, k + '.bmp'), spr)
        write_bmp32(os.path.join(out, k + '_off.bmp'), _off(spr, 0.35))
        arrows[k] = (2 * a0, 2 * b0)
    lines = ['; tela de carregar 16:9 (tools/hd_menu/carregar16x9.py): posicoes em pixels de fundo.bmp',
             '[fundo]', 'w=%d' % W2, 'h=%d' % H2,
             '[painel]', 'ret=%d,%d,%d,%d' % pan2,
             '[linhas]', 'x=%d' % rx, 'fim=%d' % fim, 'y=%d' % ry, 'passo=%d' % pas, 'n=%d' % n, 'letra=%d' % cap,
             'faixa=%d,%d' % (rx - margin, ry - pas // 2), 'cenoura=%d,%d' % (cx, cy),
             '[titulo]', 'pos=%d,%d' % (tx, ty),
             '[setas]', 'cima=%d,%d' % arrows['seta_cima'], 'baixo=%d,%d' % arrows['seta_baixo']]
    lcap = R(0.62 * min(BOXES[b[2]][3] - BOXES[b[2]][1] for b in BUTTONS), Y)   # mesma altura nos três
    for k, (name, ik, lk, cols) in enumerate(BUTTONS):
        ib, lb = scaled(ik, sx, sy), scaled(lk, sx, sy)
        icon, a2 = cut_sprite(img, ib, sess)
        write_bmp32(os.path.join(out, 'icone_%d.bmp' % k), icon)
        glow, gpad = glow_sprite(a2, grow=max(3, R(10, X)), blur=max(2, R(14, X)), strength=1.0)
        write_bmp32(os.path.join(out, 'brilho_%d.bmp' % k), glow)
        lw = 2 * (lb[2] - lb[0]) + R(40, X)
        lbl, _ = render_label(name, lcap, font_path, False, max_w=lw, colors=cols)
        lhl, _ = render_label(name, lcap, font_path, True, max_w=lw)
        write_bmp32(os.path.join(out, 'rotulo_%d.bmp' % k), lbl)
        write_bmp32(os.path.join(out, 'rotulo_%d_hl.bmp' % k), lhl)
        lcx, lcy = lb[0] + lb[2], lb[1] + lb[3]                 # centro em 2x
        pos = lambda im: (lcx - im.shape[1] // 2, lcy - im.shape[0] // 2)   # noqa: E731
        area = (2 * min(ib[0], lb[0]), 2 * min(ib[1], lb[1]), 2 * max(ib[2], lb[2]), 2 * max(ib[3], lb[3]))
        lines += ['[botao%d]' % k, 'nome=%s' % name, 'icone=%d,%d' % (2 * ib[0], 2 * ib[1]),
                  'brilho=%d,%d' % (2 * ib[0] - gpad, 2 * ib[1] - gpad), 'rotulo=%d,%d' % pos(lbl),
                  'rotulo_hl=%d,%d' % pos(lhl), 'area=%d,%d,%d,%d' % area]
        if k == 1:
            off, _ = render_label(name, lcap, font_path, False, max_w=lw, colors=((95, 120, 150), (70, 90, 120)))
            write_bmp32(os.path.join(out, 'rotulo_1_off.bmp'), off)
            lines.append('rotulo_off=%d,%d' % pos(off))
    with open(os.path.join(out, 'layout.ini'), 'w', encoding='latin-1', newline='\r\n') as f:
        f.write('\n'.join(lines) + '\n')
    log('tela de carregar 16:9: %d linhas, fundo %dx%d em %s' % (n, W2, H2, out))
    return out


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    fp = sys.argv[3] if len(sys.argv) > 3 else os.path.join(sys.argv[2], 'hd', 'letras', 'LilitaOne-Regular.ttf')
    build_carregar16x9(sys.argv[1], sys.argv[2], fp, cache=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cache'))
