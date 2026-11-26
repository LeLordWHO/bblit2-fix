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
from menu16x9 import ring_center, label_mask, erase   # noqa: E402

REF_W, REF_H = 1344, 756       # tamanho da imagem de referência (as caixas abaixo estão nessa escala)
BOXES = {
    'titulo': (330, 60, 970, 121),           # embaixo até a borda do painel: sombra das pernas do j, g e q
    'painel': (295, 122, 990, 545),          # borda clara de ~3 px, cantos arredondados (raio ~12)
    'linhas': (340, 168, 960, 270),          # texto, faixa dourada e cenoura
    'seta_cima': (998, 120, 1048, 158), 'seta_baixo': (998, 511, 1048, 548),
    'icone_voltar': (222, 588, 338, 684), 'rotulo_voltar': (220, 688, 334, 732),
    'icone_suprimir': (622, 580, 720, 692), 'rotulo_suprimir': (598, 688, 748, 736),
    'icone_carregar': (950, 564, 1072, 692), 'rotulo_carregar': (932, 690, 1088, 742),
    'cenoura': (896, 180, 962, 250),
}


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
