"""Testes do menu principal 16:9 (menu16x9.py): python -m pytest tools/hd_menu"""
import os
import numpy as np
import cv2
import pytest
from PIL import Image

import menu16x9 as m

FONT = os.environ.get('BBLIT2_FONT', '/tmp/fonts/LilitaOne-Regular.ttf')
needs_font = pytest.mark.skipif(not os.path.exists(FONT), reason='Lilita One não encontrada')


def _rings(w=480, h=270, cx=250.0, cy=140.0, period=90.0):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    r = np.hypot(x - cx, y - cy)
    v = (np.sin(r / period * 2 * np.pi) * 0.5 + 0.5)
    img = np.zeros((h, w, 3), np.uint8)
    img[..., 0] = (40 + 30 * v).astype(np.uint8)
    img[..., 1] = (90 + 60 * v).astype(np.uint8)
    img[..., 2] = (160 + 80 * v).astype(np.uint8)
    return img


def test_ring_center_found():
    img = _rings()
    cx, cy = m.ring_center(img, np.zeros(img.shape[:2], bool), step=20, fine=2)
    assert abs(cx - 250) <= 4 and abs(cy - 140) <= 4


def test_polar_fill_restores_rings_under_a_label():
    img = _rings()
    dirty = img.copy()
    dirty[200:230, 60:200] = (230, 120, 20)                  # "rótulo" laranja por cima dos anéis
    target = np.zeros(img.shape[:2], bool); target[195:235, 55:205] = True
    out = m.polar_fill(dirty, target, ~target, (250.0, 140.0))
    err = np.abs(out[target].astype(int) - img[target].astype(int)).mean()
    assert err < 6, err
    assert (out[~target] == dirty[~target]).all()            # fora da área nada muda


def _streaks(img):
    """faixas claras na diagonal, como as da ilustração (o modelo dos anéis não as tem)"""
    h, w = img.shape[:2]
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    s = (np.sin((x + 0.6 * y) / 23.0) * 0.5 + 0.5) ** 4 * 45
    return np.clip(img.astype(np.float32) + s[..., None] * np.array([0.6, 0.8, 1.0]), 0, 255).astype(np.uint8)


def _old_label(img, text='SAIR', org=(70, 228)):
    """rótulo como os da ilustração: sombra escura borrada para baixo, contorno vermelho escuro e miolo laranja"""
    out = img.astype(np.float32)
    sh = np.zeros(img.shape[:2], np.uint8)
    cv2.putText(sh, text, (org[0] + 2, org[1] + 9), cv2.FONT_HERSHEY_DUPLEX, 1.4, 255, 12, cv2.LINE_AA)
    sh = cv2.GaussianBlur(sh.astype(np.float32) / 255, (0, 0), 3)[..., None]
    out = out * (1 - 0.55 * sh) + np.array([10, 20, 50]) * 0.55 * sh
    out = out.astype(np.uint8)
    cv2.putText(out, text, org, cv2.FONT_HERSHEY_DUPLEX, 1.4, (110, 25, 20), 11, cv2.LINE_AA)
    cv2.putText(out, text, org, cv2.FONT_HERSHEY_DUPLEX, 1.4, (250, 160, 60), 4, cv2.LINE_AA)
    return out


LABEL_BOX = (60, 190, 200, 240)


def test_label_mask_follows_the_letters_not_the_box():
    clean = _streaks(_rings())
    dirty = _old_label(clean)
    keep = np.zeros(clean.shape[:2], bool)
    mask = m.label_mask(dirty, LABEL_BOX, keep)
    changed = np.abs(dirty.astype(int) - clean.astype(int)).max(2) > 12
    assert (changed & ~mask).sum() <= 0.01 * changed.sum()           # letras, contorno e sombra
    x0, y0, x1, y1 = LABEL_BOX
    assert mask.sum() < 0.75 * (x1 - x0 + 48) * (y1 - y0 + 48)        # não é a caixa inteira
    assert not mask[y0 - 20, x0 - 20] and not mask[y0 - 20, x1 + 20]  # cantos de cima da caixa ficam como estão


def test_label_mask_skips_kept_pixels_and_art_outside_the_box():
    clean = _streaks(_rings())
    dirty = _old_label(clean)
    cv2.circle(dirty, (230, 200), 12, (200, 120, 60), -1)            # desenho marrom encostado, fora da caixa
    keep = np.zeros(clean.shape[:2], bool); keep[200:215, 100:130] = True
    mask = m.label_mask(dirty, LABEL_BOX, keep)
    assert not mask[keep].any()
    assert not mask[200, 230]


def test_erase_changes_only_the_label_and_fills_it():
    clean = _streaks(_rings())
    dirty = _old_label(clean)
    keep = np.zeros(clean.shape[:2], bool)
    target = m.label_mask(dirty, LABEL_BOX, keep)
    out = m.erase(dirty, target, ~target, (250.0, 140.0), keep, keep)
    assert (out[~target] == dirty[~target]).all()                    # nenhuma emenda reta fora das letras
    err = np.abs(out[target].astype(int) - clean[target].astype(int)).mean()
    assert err < 8, err


def test_erase_carries_the_local_shade_into_the_hole():
    """o rótulo está numa faixa mais escura que os anéis de longe: o buraco fica como em volta (sem a diferença
    local, o miolo ficava com a cor dos anéis de longe e a forma das letras antigas aparecia)"""
    clean = _rings().astype(np.int16)
    lit = np.zeros(clean.shape[:2], np.uint8); cv2.circle(lit, (130, 215), 110, 1, -1)
    clean = np.clip(clean - 25 * lit[..., None], 0, 255).astype(np.uint8)
    dirty = _old_label(clean)
    keep = np.zeros(clean.shape[:2], bool)
    target = m.label_mask(dirty, LABEL_BOX, keep)
    out = m.erase(dirty, target, lit == 0, (250.0, 140.0), keep, keep)
    err = np.abs(out[target].astype(int) - clean[target].astype(int)).mean()
    assert err < 5, err


def test_glow_mask_takes_the_halo_not_the_icon():
    clean = _streaks(_rings())
    img = clean.copy()
    halo = np.zeros(img.shape[:2], np.float32); cv2.circle(halo, (120, 120), 30, 1.0, -1)
    halo = cv2.GaussianBlur(halo, (0, 0), 5)[..., None]
    img = (img * (1 - 0.8 * halo) + np.array([255, 214, 92]) * 0.8 * halo).astype(np.uint8)
    cv2.circle(img, (120, 120), 20, (200, 200, 200), -1)
    cv2.circle(img, (120, 120), 20, (10, 10, 10), 2)
    icon = np.zeros(img.shape[:2], bool); cv2.circle(icon.view(np.uint8), (120, 120), 21, 1, -1)
    mask = m.glow_mask(img, (90, 90, 150, 150), icon)
    changed = (np.abs(img.astype(int) - clean.astype(int)).max(2) > 12) & ~icon
    assert (changed & ~mask).sum() <= 0.01 * changed.sum()
    assert not mask[icon].any()
    assert not mask[40, 40] and not mask[200, 200]                   # longe do brilho, nada


def test_polar_fill_is_repeatable_with_center_off_the_middle():
    """os anéis passam da borda da imagem (centro perto de um canto): fora dela não há amostra, e o resultado é
    sempre o mesmo (o warpPolar do OpenCV deixava lixo fora da imagem e cada chamada dava outro fundo)"""
    img = _old_label(_streaks(_rings()))
    target = np.zeros(img.shape[:2], bool); target[180:260, 40:220] = True
    src = np.ones(img.shape[:2], bool); src[100:270, 0:240] = False
    outs = [m.polar_fill(img, target, src, (430.0, 40.0)) for _ in range(4)]
    for o in outs[1:]:
        assert (o == outs[0]).all()


def test_polar_fill_ignores_samples_cut_by_the_image_edge():
    """anéis lisos: um buraco encostado na borda volta com a cor certa (amostras meio fora da imagem não contam)"""
    img = np.full((270, 480, 3), 200, np.uint8)
    target = np.zeros(img.shape[:2], bool); target[100:140, 440:480] = True
    out = m.polar_fill(img, target, ~target, (250.0, 140.0))
    assert np.abs(out[target].astype(int) - 200).max() <= 3


def test_label_mask_box_past_the_left_edge():
    clean = _streaks(_rings())
    dirty = _old_label(clean, org=(4, 228))
    keep = np.zeros(clean.shape[:2], bool)
    mask = m.label_mask(dirty, (-20, 190, 140, 240), keep)
    changed = np.abs(dirty.astype(int) - clean.astype(int)).max(2) > 12
    changed[:, 160:] = False
    assert (changed & ~mask).sum() <= 0.02 * changed.sum()


def test_outline_sprite_keeps_the_icon_drops_the_glow():
    img = _rings()
    cv2.circle(img, (120, 120), 30, (250, 230, 120), -1)      # brilho amarelo em volta
    cv2.circle(img, (120, 120), 20, (200, 200, 200), -1)      # ícone cinza
    cv2.circle(img, (120, 120), 20, (10, 10, 10), 2)          # contorno escuro
    a = m.outline_sprite(img, (70, 70, 170, 170))
    assert a[50, 50] > 0.9                                    # centro do ícone
    assert a[50, 50 + 26] < 0.1                               # no brilho, fora do contorno
    assert a[5, 5] < 0.1


@needs_font
def test_label_keeps_accents_and_cedilla_inside():
    lbl, cap_top = m.render_label('CONFIGURAÇÃO', 60, FONT)
    a = lbl[..., 3]
    rows = np.nonzero((a > 8).any(1))[0]
    cols = np.nonzero((a > 8).any(0))[0]
    assert rows.min() > 0 and rows.max() < a.shape[0] - 1     # nada encosta na borda: til e cedilha inteiros
    assert cols.min() > 0 and cols.max() < a.shape[1] - 1
    assert cap_top > rows.min() + 5                           # há tinta acima das maiúsculas (o til do Ã)


@needs_font
def test_label_word_gap_is_visible():
    lbl, _ = m.render_label('1 JOGADOR', 60, FONT)
    a = lbl[..., 3]
    fill = (lbl[..., :3].max(2) > 150) & (a > 200)            # miolo claro das letras
    cols = fill.any(0)
    gaps, run = [], 0
    for c in cols[np.argmax(cols):]:
        if not c:
            run += 1
        elif run:
            gaps.append(run); run = 0
    assert gaps and max(gaps) >= 0.25 * 60                    # o espaço entre "1" e "JOGADOR" aparece


@needs_font
def test_label_fits_max_width():
    lbl, _ = m.render_label('CARREGAR JOGO', 80, FONT, max_w=300)
    a = lbl[..., 3]
    cols = np.nonzero((a > 128).any(0))[0]
    assert cols.max() - cols.min() <= 300 + 2 * 0.11 * 80 + 8   # largura do texto + contorno


def test_premul_and_glow():
    a = np.zeros((10, 10), np.float32); a[3:7, 3:7] = 1
    g, pad = m.glow_sprite(a, grow=2, blur=2)
    assert g.shape[0] == 10 + 2 * pad and g[..., 3].max() > 100
    assert (g[..., :3].astype(int) <= g[..., 3:4].astype(int) + 1).all()   # cor pré-multiplicada


@needs_font
def test_highlight_changes_only_the_colors():
    # o rótulo realçado é o mesmo desenho com outras cores: sem halo em volta (o Night viu uma auréola clara nos nomes)
    n, _ = m.render_label('1 JOGADOR', 60, FONT)
    h, _ = m.render_label('1 JOGADOR', 60, FONT, True)
    assert n.shape == h.shape
    assert np.abs(n[..., 3].astype(int) - h[..., 3].astype(int)).max() <= 2
    core = n[..., 3] > 250                                     # miolo das letras: o realçado é mais claro (amarelo)
    assert h[core][:, :3].astype(int).mean() > n[core][:, :3].astype(int).mean() + 15


def _two_item_spec():
    return {'ref': (1344, 756), 'items': [('A', 'A', (300, 300, 420, 420), (290, 430, 430, 480)),
                                          ('B', 'BB', (900, 300, 1020, 420), (890, 430, 1030, 480))],
            'content': [], 'glow_item': None, 'out': 'teste16x9', 'title': None, 'upscale': False, 'log': 'teste 16:9'}


@needs_font
def test_build_screen_writes_the_pack(tmp_path):
    img = _rings(w=1344, h=756, cx=672.0, cy=378.0, period=120.0)
    sp = _two_item_spec()
    for _, _, ib, lb in sp['items']:
        cx, cy = (ib[0] + ib[2]) // 2, (ib[1] + ib[3]) // 2
        cv2.circle(img, (cx, cy), 45, (230, 180, 40), -1); cv2.circle(img, (cx, cy), 45, (20, 15, 10), 4)
        cv2.putText(img, 'Xx', (lb[0] + 20, lb[3] - 10), cv2.FONT_HERSHEY_DUPLEX, 1.2, (250, 150, 40), 3, cv2.LINE_AA)
    p = os.path.join(str(tmp_path), 'ref.png'); Image.fromarray(img).save(p)
    out = m.build_screen(sp, p, str(tmp_path), FONT, log=lambda *a: None)
    lay = open(os.path.join(out, 'layout.ini'), encoding='latin-1').read()
    assert '[item0]' in lay and '[item1]' in lay and 'nome=A' in lay and 'w=1344' in lay
    for f in ('fundo.bmp', 'icone_0.bmp', 'brilho_1.bmp', 'rotulo_1_hl.bmp'):
        assert os.path.exists(os.path.join(out, f))


def _blue_bg(h=200, w=240):
    img = np.zeros((h, w, 3), np.uint8); img[...] = (20, 45, 110)       # anel escuro: azul, mais escuro que 70
    return img


def test_nonblue_sprite_takes_a_light_icon_with_a_broken_outline():
    img = _blue_bg()
    cv2.circle(img, (110, 100), 60, (245, 245, 245), -1)                # mão branca
    cv2.circle(img, (110, 100), 60, (120, 120, 120), 3)                  # contorno cinza claro, com falhas
    img[40:60, 105:115] = (245, 245, 245)
    cv2.circle(img, (200, 40), 12, (230, 180, 40), -1)                  # pedaço dourado separado, pequeno
    a = m.nonblue_sprite(img, (0, 0, 240, 200), 40)
    assert a[100, 110] > 0.9 and a[100, 60] > 0.9                        # o miolo inteiro, também junto da falha
    assert a[10, 10] < 0.1 and a[190, 230] < 0.1                         # o fundo azul fica fora
    assert a[40, 200] > 0.5                                              # um pedaço do ícone separado continua


def test_wall_sprite_takes_the_icon_not_its_glow():
    img = _blue_bg()
    cv2.circle(img, (120, 100), 85, (200, 170, 70), -1)                 # brilho amarelo em volta
    cv2.rectangle(img, (80, 60), (160, 140), (170, 175, 180), -1)       # TV prateada
    cv2.rectangle(img, (80, 60), (160, 140), (55, 55, 50), 3)           # contorno escuro
    a = m.wall_sprite(img, (0, 0, 240, 200), 90, 45)
    assert a[100, 120] > 0.9                                             # a TV
    assert a[100, 50] < 0.1 and a[30, 120] < 0.1                         # o brilho e o fundo, fora


def test_rebuild_core_takes_the_glow_and_keeps_the_icon():
    clean = _rings(w=480, h=270, cx=240.0, cy=135.0, period=90.0)
    y, x = np.mgrid[0:270, 0:480]
    r = np.hypot(x - 240, y - 135)
    disk = r < 100                                                      # disco do meio, liso (como na arte)
    clean[disk] = (np.array([30, 60, 140]) + (r[disk] / 100.0)[:, None] * np.array([6, 10, 20])).astype(np.uint8)
    img = clean.copy()
    keep = np.zeros(img.shape[:2], bool)
    cv2.circle(img, (240, 135), 70, (230, 200, 120), -1)               # brilho em volta do ícone marcado
    img[105:165, 210:270] = (170, 175, 180); keep[105:165, 210:270] = True   # o ícone
    img[190:205, 215:265] = (250, 150, 40)                              # um rótulo abaixo, dentro do disco
    out = m.rebuild_core(img, (240.0, 135.0), 90, keep, feather=6)
    assert (out[keep] == img[keep]).all()                               # o ícone fica como está
    inner = (r < 84) & ~cv2.dilate(keep.astype(np.uint8), np.ones((9, 9), np.uint8)).astype(bool)
    assert np.abs(out[inner].astype(int) - clean[inner].astype(int)).max(1).mean() < 8   # volta aos anéis
    far = r > 100
    assert (out[far] == img[far]).all()                                 # fora do disco, nada muda
