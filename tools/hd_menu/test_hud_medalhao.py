# Testes do HUD com medalhões (rodam no Linux, só com imagens sintéticas): python3 -m pytest tools/hd_menu -q
import os, sys, tempfile
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hud_medalhao as hm


def _hex(c):
    return np.array([int(c[i:i + 2], 16) for i in (1, 3, 5)], np.int32)


def _near(px, col, tol=12):
    return np.abs(px[:3].astype(np.int32) - _hex(col)).max() <= tol


def _dark_runs(row, col, tol=12):
    """trechos seguidos de pixels perto de `col` numa linha -> lista de (início, fim)"""
    m = np.abs(row[:, :3].astype(np.int32) - _hex(col)).max(1) <= tol
    runs, start = [], None
    for i, v in enumerate(m):
        if v and start is None: start = i
        if not v and start is not None: runs.append((start, i - 1)); start = None
    if start is not None: runs.append((start, len(m) - 1))
    return runs


def test_frame_interior_matches_fill():
    for h, info in hm.SIL.items():
        img = hm.frame_texture(info, mirror=info['side'] == 'right')
        assert img.shape == (info['h'] * 4, info['w'] * 4, 4)
        x0, x1, y0, y1 = hm.fill_tex_rect(info)
        # longe das divisórias: entre a 1ª e a 2ª (1/12 e 3/12 da barra fica perto de uma; 1,5/6 = meio do 2º trecho)
        cx, cy = int(x0 + (x1 - x0) * 1.5 / 6), int((y0 + y1) / 2)
        assert img[cy, cx, 3] == 255 and _near(img[cy, cx], hm.COL['empty']), (h, img[cy, cx])
        above = img[int(y0 - 5), cx]                                       # ~5 px acima: borda dourada
        assert above[3] == 255 and above[0] > 180 and above[1] > 120 and int(above[2]) < int(above[1]) - 40, (h, above)
        far_x = 2 if info['side'] == 'right' else img.shape[1] - 3          # canto do lado oposto ao medalhão
        assert img[2, far_x, 3] == 0 and img[-3, far_x, 3] == 0


def test_frame_dividers():
    for h, info in hm.SIL.items():
        img = hm.frame_texture(info, mirror=info['side'] == 'right')
        x0, x1, y0, y1 = hm.fill_tex_rect(info)
        cy = int(round((y0 + y1) / 2))
        row = img[cy, int(x0):int(x1)]
        runs = _dark_runs(row, hm.COL['groove'])
        assert len(runs) == 5, (h, runs)
        for k, (a, b) in enumerate(runs, 1):
            assert abs((a + b) / 2 - (x1 - x0) * k / 6) <= 8, (h, k, a, b)


def test_fill_texture():
    img = hm.fill_texture()
    assert img.shape == (32, 512, 4)
    a, b = int(np.ceil(hm.U0 * 512)), int(hm.U1 * 512)
    assert (img[:24, a:b, 3] == 255).all() and (img[24:, :, 3] == 0).all()   # como o original: só 6 das 8 linhas
    col = int(a + (b - a) * 1.5 / 6)
    assert int(img[2, col, 1]) > int(img[22, col, 1])                      # brilho em cima
    lo, hi = img[12, a + 8].astype(int), img[12, b - 8].astype(int)
    assert lo[1] < hi[1] - 60                                              # vermelho na ponta do medalhão, amarelo na outra
    m = hm.fill_texture(mirror=True)[12]
    assert m[b - 8, 1] < m[a + 8, 1] - 60                                  # espelhado (Taz)
    runs = _dark_runs(img[12, a:b], hm.COL['fill_div'])
    assert len(runs) == 5, runs
    for k, (p, q) in enumerate(runs, 1):
        assert abs((p + q) / 2 - (b - a) * k / 6) <= 4, (k, p, q)


def _portrait(n=200, rgb=(200, 60, 60)):
    p = np.zeros((n, n, 4), np.uint8)
    p[n // 4:3 * n // 4, n // 4:3 * n // 4] = rgb + (255,)                 # quadrado opaco no meio, resto transparente
    return p


def test_medal_texture_shape():
    img = hm.medal_texture(_portrait())
    assert img.shape == (512, 512, 4)
    for y, x in ((0, 0), (0, 511), (511, 0), (511, 511)):
        assert img[y, x, 3] == 0
    assert img[256, 256, 3] == 255
    assert _near(img[256, 256], '#C83C3C', 20)                             # retrato opaco no centro
    r = int(0.6 * 256)
    edge = img[256, 256 + r]                                               # raio 0,6: fora do quadrado do retrato
    assert edge[3] == 255 and edge[2] > edge[0] + 40, edge                 # fundo azul
    mid, rim = img[256 + int(0.45 * 256), 256].astype(int), img[256 + int(0.75 * 256), 256].astype(int)
    assert mid[:3].sum() > rim[:3].sum() + 30                              # degradê: mais claro no meio
    ring = img[256, 256 + int(0.88 * 256)]                                 # anel dourado
    assert ring[3] == 255 and ring[0] > 150 and ring[1] > 90 and ring[2] < 110, ring
    d = int(0.88 * 256 / 1.414)
    tl, br = img[256 - d, 256 - d, :3].astype(int).sum(), img[256 + d, 256 + d, :3].astype(int).sum()
    assert tl > br + 60, (tl, br)                                          # brilho em cima à esquerda


def test_medal_place():
    for h, want in (('6153c0570df99ae9', (0.216, 0.543)), ('3ff28889dc2f9625', (0.946, 0.586))):   # raio 105 px = 49,8 e 30,1 texels; borda 2% antes da barra
        cx, cy, d, e = hm.medal_place(hm.SIL[h])
        assert e == hm.WIDEN and d == 0.75
        assert abs(cx * e - (e - 1) / 2 - want[0]) <= 0.005 and abs(cy - want[1]) <= 0.005   # no quad sem alargar


def test_fill_tex_rect_widened():
    info = hm.SIL['6153c0570df99ae9']
    x0, x1, y0, y1 = hm.fill_tex_rect(info)
    W = info['w'] * 4
    assert abs(x0 - (106.19 / 256 + (hm.WIDEN - 1) / 2) / hm.WIDEN * W) < 0.01
    assert abs((x1 - x0) - (246.51 - 106.19) / 256 / hm.WIDEN * W) < 0.01
    assert abs(y0 - 31.13 * 4) < 0.01 and abs(y1 - 38.33 * 4) < 0.01


def test_key_blue():
    px = np.array([[[40, 110, 200], [170, 170, 175], [120, 80, 40], [10, 10, 15], [20, 40, 110]]], np.uint8)
    a = hm.key_blue(px)[0]
    assert a[0] < 0.1 and a[4] < 0.1                                       # anel e sombra azul-escura: fundo
    assert a[1] > 0.9 and a[2] > 0.9 and a[3] > 0.9                         # cinza, marrom, contorno preto: personagem


def test_build_pack_files():
    with tempfile.TemporaryDirectory() as d:
        data, binp = os.path.join(d, 'data'), os.path.join(d, 'bin')
        os.makedirs(data); os.makedirs(binp)
        bg = np.zeros((93, 102, 3), np.uint8); bg[...] = (40, 110, 200); bg[20:80, 30:90] = (170, 170, 175)
        Image.fromarray(bg).save(os.path.join(data, 'PLAY1.BMP'))
        tl = np.zeros((480, 640, 3), np.uint8); tl[...] = (40, 110, 200); tl[200:340, 340:470] = (120, 80, 40)
        Image.fromarray(tl).save(os.path.join(data, 'brazilian.bmp'))
        n = hm.build_medalhao_pack(binp, data, None, log=lambda *a: None)
        out = os.path.join(binp, 'hd', 'hud', 'medalhao')
        names = set(os.listdir(out))
        for h in list(hm.SIL) + list(hm.FILLS) + list(hm.MIRRORS):
            assert h + '.bmp' in names
        for h in hm.SIL:
            assert 'm_%s.bmp' % h in names
            vals = open(os.path.join(out, 'm_%s.txt' % h)).read().split()
            assert len(vals) == 4 and all(np.isfinite(float(v)) for v in vals)
        for h in hm.SIL:
            assert 'p_%s.bmp' % h in names
            assert abs(float(open(os.path.join(out, 'p_%s.txt' % h)).read()) - hm.power_place(hm.SIL[h])) < 1e-4
        for h in hm.FILLS:
            assert 'q_%s.bmp' % h in names
        assert n == len(hm.SIL) * 3 + len(hm.FILLS) * 2 + len(hm.MIRRORS)


def test_build_pack_without_portraits():
    with tempfile.TemporaryDirectory() as d:
        n = hm.build_medalhao_pack(d, d, None, log=lambda *a: None)       # sem Play1/brazilian: nada (fica o HUD de antes)
        assert n == 0 and not os.path.isdir(os.path.join(d, 'hd', 'hud', 'medalhao'))


def test_watch_texture():
    for crossed in (False, True):
        img = hm.watch_texture(crossed)
        assert img.shape == (128, 128, 4)
        for y, x in ((0, 0), (0, 127), (127, 0), (127, 127)):
            assert img[y, x, 3] == 0
        c = img[72, 64]                                                    # mostrador (abaixo do meio por causa da argola)
        assert c[3] == 255
        assert (img[-12:, :, 3] == 0).all()                                # folga embaixo: o relógio não encosta na barra
        red = (img[..., 0] > 200) & (img[..., 1] < 80) & (img[..., 2] < 80) & (img[..., 3] > 200)
        assert red.sum() > 300 if crossed else red.sum() == 0
    gold = hm.watch_texture(False)
    g = (gold[..., 0] > 180) & (gold[..., 1] > 120) & (gold[..., 2] < 110) & (gold[..., 3] > 200)
    assert g.sum() > 600                                                   # caixa dourada


def test_ribbon_texture():
    img = hm.ribbon_texture()
    assert img.shape == (128, 512, 4)
    mid = img[64, 256].astype(int)
    assert mid[3] == 255 and mid[0] > 200 and mid[1] > 180 and mid[2] > 130            # creme no meio
    assert img[0, 256, 3] == 0 and img[127, 256, 3] == 0                                # folga em cima e embaixo
    assert img[64, 2, 3] == 0 or img[64, 2, 3] < 255                                    # ponta em V (recorte)
    assert (img[:, 128:384, 3] > 200).any(axis=0).all()                                 # o meio (que estica) é contínuo


def test_carrot_texture():
    img = hm.carrot_texture()
    assert img.shape == (128, 128, 4) and img[0, 0, 3] == 0 and img[127, 127, 3] == 0
    op = img[..., 3] > 200
    orange = op & (img[..., 0] > 200) & (img[..., 1] > 80) & (img[..., 1] < 170) & (img[..., 2] < 80)
    green = op & (img[..., 1] > 120) & (img[..., 0] < 140) & (img[..., 2] < 120)
    assert orange.sum() > 800 and green.sum() > 200


def test_build_menu_art(tmp_path):
    assert hm.build_menu_art(str(tmp_path), log=lambda *a: None) == 2
    f = hm.read_bmp32(str(tmp_path / 'hd' / 'menu' / 'fita.bmp')); c = hm.read_bmp32(str(tmp_path / 'hd' / 'menu' / 'cenoura.bmp'))
    assert f.shape == (128, 512, 4) and c.shape == (128, 128, 4)


def _leaf_src():
    a = np.zeros((32, 16, 4), np.uint8)
    a[2:30, 7:9] = (17, 189, 7, 255); a[8:20, 3:13] = (17, 189, 7, 255)
    return a


def _coin_src():
    yy, xx = np.mgrid[0:64, 0:64]
    r = np.hypot(xx - 31.5, yy - 31.5)
    a = np.zeros((64, 64, 4), np.uint8)
    a[r <= 30] = (200, 200, 200, 255); a[r <= 19] = (188, 188, 188, 255)
    return a


def test_clapper_texture():                    # claquete: listras nítidas, de pé como as da original (o quadro preto da
    img = hm.clapper_texture()                 # claquete usa um pedaço preto da mesma textura), passo de 11 texels
    assert img.shape == (128, 128, 4) and (img[..., 3] == 255).all()
    for y in (8, 64, 120):
        assert img[y, 16, 0] > 230 and img[y, 38, 0] < 30 and img[y, 60, 0] > 230


def test_leaves_texture():                     # folhas da cenoura: mesmo contorno da original, verdes, com borda escura
    src = _leaf_src()
    img = hm.leaves_texture(src)
    assert img.shape == (128, 64, 4)
    big = np.kron(src[..., 3] > 128, np.ones((4, 4), bool))
    got = img[..., 3] > 128
    assert (got ^ big).sum() < 0.15 * big.sum()
    c = img[got].astype(int)
    assert (c[:, 1] > c[:, 0]).mean() > 0.95 and (c[:, 1] > c[:, 2]).mean() > 0.95
    assert (c[:, 1] >= 140).mean() > 0.95                                              # verde claro como a original, sem borda escura


def test_coin_texture():                       # moeda: contorno da original, cinza (o jogo pinta de dourado), aro com relevo
    src = _coin_src()
    img = hm.coin_texture(src)
    assert img.shape == (256, 256, 4)
    big = np.kron(src[..., 3] > 128, np.ones((4, 4), bool))
    got = img[..., 3] > 128
    assert (got ^ big).sum() < 0.08 * big.sum()
    c = img[got].astype(int)
    assert np.abs(c[:, 0] - c[:, 1]).max() <= 2 and np.abs(c[:, 1] - c[:, 2]).max() <= 2
    assert img[40, 128, 0] > img[216, 128, 0] + 15                                   # aro mais claro em cima (luz de cima)


def test_build_icons3d(tmp_path):
    fonte = tmp_path / 'hd' / 'hud' / 'fonte'; fonte.mkdir(parents=True)
    hm.write_bmp32(str(fonte / (hm.COIN + '.bmp')), _coin_src())           # folhas faltando: fica a de antes
    assert hm.build_icons3d(str(tmp_path), log=lambda *a: None) == 2
    med = tmp_path / 'hd' / 'hud' / 'medalhao'
    assert (med / (hm.CLAPPER + '.bmp')).exists() and (med / (hm.COIN + '.bmp')).exists() and not (med / (hm.LEAVES + '.bmp')).exists()


def test_soft_edges_not_dark():                # borda suave com a cor de verdade (alfa não multiplicado na cor)
    img = hm.leaves_texture(_leaf_src())
    edge = (img[..., 3] >= 64) & (img[..., 3] <= 192)
    assert edge.sum() > 20 and img[edge][:, 1].min() >= 140
    rib = hm.ribbon_texture()
    e2 = (rib[..., 3] >= 64) & (rib[..., 3] <= 192)
    assert e2.sum() > 20 and (rib[e2][:, :3].astype(int) >= np.array([0x2A, 0x1E, 0x12]) - 12).all()        # nada mais escuro que o contorno


def test_fill_edge_keeps_colour():             # o preenchimento já guarda a cor de verdade: a borda de baixo não clareia
    img = hm.fill_texture()
    row = img[:, 256]
    part = (row[:, 3] > 0) & (row[:, 3] < 255)
    full = row[(row[:, 3] == 255)]
    if part.any():
        assert row[part][:, :3].astype(int).max() <= full[:, :3].astype(int).max() + 2


def test_power_fill_texture():                  # barra do poder (0.15.1): azul, sem divisórias, faixa de 3/4 no meio
    for mir in (False, True):
        im = hm.power_fill_texture(mir)
        assert im.shape == (32, 512, 4)
        a = im[..., 3]
        rows = np.nonzero(a[:, 256] > 128)[0]                     # faixa opaca no meio da barra
        vis = hm.BAR_H / hm.FILL_QH * 32                           # linhas visíveis do quad (3/4 de cima)
        assert abs(len(rows) - hm.POWER_H * vis) <= 2             # 3/4 da altura visível
        assert abs((rows[0] + rows[-1]) / 2 - vis / 2) <= 1.5     # centrada na parte visível
        assert a[0, 256] == 0 and a[31, 256] == 0                  # transparente em cima e embaixo
        mid = int((rows[0] + rows[-1]) / 2) + 2                    # abaixo do brilho
        x0, x1 = int(hm.U0 * 512) + 4, int(hm.U1 * 512) - 4
        near, far = (x1, x0) if mir else (x0, x1)                  # ponta do medalhão
        assert im[mid, near, 2] > im[mid, near, 0] + 100           # azul
        assert im[mid, far, 1] > im[mid, near, 1] + 60             # clareia para ciano na ponta de fora
        g = im[mid, x0:x1, :3].astype(int).sum(1)
        assert np.all(np.abs(np.diff(g)) < 12)                     # sem divisórias: degradê contínuo


def test_power_place():
    for h, info in hm.SIL.items():
        assert abs(hm.power_place(info) - 54.0 / 280) < 1e-4              # 9 unidades x 6 px (medido: faixa do jogo 54 px abaixo)


def test_power_frame_texture():                 # moldura do poder: fina, sem divisórias, ponta azul, ponta de fora da vida
    for h, info in hm.SIL.items():
        right = info['side'] == 'right'
        fr, pf = hm.frame_texture(info, mirror=right), hm.power_frame_texture(info, mirror=right)
        assert pf.shape == fr.shape
        y_life = int(round((info['fill'][2] + info['fill'][3]) / 2 * 4))       # linha da vida na imagem 4x
        y_pow = y_life + int(round(hm.power_place(info) * info['h'] * 4))
        assert pf[y_life, :, 3].max() == 0                                     # nada na linha da vida
        row = pf[y_pow]
        op = np.nonzero(row[:, 3] > 128)[0]
        lr = np.nonzero(fr[y_life, :, 3] > 128)[0]
        outer_p, outer_l = (op[0], lr[0]) if right else (op[-1], lr[-1])
        assert abs(int(outer_p) - int(outer_l)) <= 8                           # ponta de fora alinhada com a da vida
        col = pf[:, (op[0] + op[-1]) // 2]
        inner = np.nonzero(np.abs(col[:, :3].astype(int) - _hex(hm.COL['empty'])).max(1) <= 12)[0]   # interior vazio (cor da vida)
        assert abs(len(inner) / 4 - hm.POWER_H * hm.BAR_H / 4.375) <= 2        # 3/4 da altura visível (em texels)
        fx0, fx1, _, _ = hm.fill_tex_rect(info)                                # começo da faixa do jogo (4x)
        stub = row[int(fx1) + 6] if right else row[int(fx0) - 6]               # logo antes da faixa, já sob a moldura
        assert stub[3] > 200 and stub[2] > stub[0] + 100                       # ponta azul
        opq = row[row[:, 3] > 200]                                              # borda cortada sob o medalhão é semitransparente
        assert not any(np.abs(opq[:, :3].astype(int) - _hex(hm.COL['groove'])).max(1) <= 12)   # sem divisórias


def test_power_frame_full_reaches_end():         # poder cheio: o preenchimento do jogo chega ao fim do vazio, como na vida
    for h, info in hm.SIL.items():
        right = info['side'] == 'right'
        fr, pf = hm.frame_texture(info, mirror=right), hm.power_frame_texture(info, mirror=right)
        y_life = int(round((info['fill'][2] + info['fill'][3]) / 2 * 4))
        y_pow = y_life + int(round(hm.power_place(info) * info['h'] * 4))
        def empty(row):
            m = (np.abs(row[:, :3].astype(int) - _hex(hm.COL['empty'])).max(1) <= 12) & (row[:, 3] > 200)
            return np.nonzero(m)[0]
        le, pe = empty(fr[y_life]), empty(pf[y_pow])
        end_l, end_p = (le[0], pe[0]) if right else (le[-1], pe[-1])           # ponta de fora do vazio
        assert abs(int(end_p) - int(end_l)) <= 1
