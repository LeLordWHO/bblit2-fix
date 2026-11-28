"""Classificação das texturas do dump: o que pular, o que é cinza, tem recorte, se repete; quem já tem dono; vizinhas."""
import os, re
import numpy as np

LISA = 2.0                      # desvio do RGB opaco e do alfa abaixo disso: cor lisa, não vale refazer (tarefa 6:
                                # 50 texturas do dump com desvio 0; com 0,7 a 3 já há desenho, quase sempre no alfa)
ICONES = frozenset({            # ícones de botão que o mod já troca (k_icon_tex em src/bbfix.c)
    '079f890026d2ae47', '72807a011ac598af', '17d83bb848a1fdbd', 'a145955d605231e4', 'b9e89ce9a01b0e7c',
    '6098e087052818c0', 'c195fc291c0c4324', '0f3e3e1a4d624fca', '1d1b9916169e0d2f'})
PASTAS_DONOS = (('hd', 'letras'), ('hd', 'letras', 'fonte'), ('hd', 'hud'), ('hd', 'hud', 'fonte'),
                ('hd', 'hud', 'medalhao'))
_NOME = re.compile(r'^(?:m_)?([0-9a-f]{16})\.(?:bmp|txt)$')


def tileable(rgb):
    """bordas que continuam do outro lado: a diferença entre a última e a primeira coluna/linha é parecida com a
    diferença entre colunas vizinhas do meio (do B2)"""
    a = rgb.astype(np.float32)
    inner = (np.abs(np.diff(a, axis=1)).mean() + np.abs(np.diff(a, axis=0)).mean()) / 2
    wrap = (np.abs(a[:, 0] - a[:, -1]).mean() + np.abs(a[0] - a[-1]).mean()) / 2
    return wrap < 1.6 * inner + 2


def dilate(rgba):
    """cor dos pixels transparentes vem dos vizinhos opacos (o modelo não espalha o fundo nas bordas; do B2)"""
    rgb = rgba[..., :3].astype(np.float32); m = rgba[..., 3] > 0
    if m.all() or not m.any():
        return rgba[..., :3].copy()
    for _ in range(64):
        if m.all():
            break
        acc = np.zeros_like(rgb); cnt = np.zeros(m.shape, np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, 1), (-1, 1), (1, -1)):
            sm = np.roll(np.roll(m, dy, 0), dx, 1); sr = np.roll(np.roll(rgb, dy, 0), dx, 1)
            acc += sr * sm[..., None]; cnt += sm
        new = (~m) & (cnt > 0)
        rgb[new] = acc[new] / cnt[new][:, None]; m = m | new
    return np.clip(rgb + .5, 0, 255).astype(np.uint8)


def tipos(rgba):
    h, w = rgba.shape[:2]
    rgb = rgba[..., :3].astype(np.float32); op = rgba[..., 3] > 0
    t = []
    lisa = rgb[op].std(axis=0).max() < LISA and rgba[..., 3].astype(np.float32).std() < LISA   # brilhos e faíscas:
    if min(w, h) < 8 or not op.any() or lisa:                                                   # o desenho é o alfa
        t.append('pular')
    if min(w, h) < 32:
        t.append('pequena')
    if op.any() and np.ptp(rgb[op], axis=1).max() < 8:
        t.append('cinza')
    if (rgba[..., 3] < 255).any():
        t.append('alfa')
    elif tileable(rgb):
        t.append('repete')
    return t


def donos(bin_dir):
    """assinaturas que já têm pacote (letras, HUD, medalhão) e os ícones de botão"""
    out = set(ICONES)
    for p in PASTAS_DONOS:
        d = os.path.join(bin_dir, *p)
        if os.path.isdir(d):
            out |= {m.group(1) for m in map(_NOME.match, os.listdir(d)) if m}
    return out


def vizinhas(texs):
    """pares (a, b, 'direita'|'baixo', medida) de texturas diferentes cujas bordas continuam uma na outra: a diferença
    na junção é como a diferença entre vizinhos do meio, e a textura não continua nela mesma"""
    ok = {k: v[..., :3].astype(np.float32) for k, v in texs.items()
          if (v[..., 3] == 255).all() and min(v.shape[:2]) >= 16 and v[..., :3].astype(np.float32).std() > 6}
    out = []
    for lado, eixo in (('direita', 1), ('baixo', 0)):
        borda = (lambda a: a[:, -1], lambda a: a[:, 0]) if eixo == 1 else (lambda a: a[-1], lambda a: a[0])
        for ka, A in ok.items():
            ia = np.abs(np.diff(A, axis=eixo)).mean()
            proprio = np.abs(borda[0](A) - borda[1](A)).mean()
            for kb, B in ok.items():
                if kb == ka or A.shape[1 - eixo] != B.shape[1 - eixo]:
                    continue
                cruz = np.abs(borda[0](A) - borda[1](B)).mean()
                ib = np.abs(np.diff(B, axis=eixo)).mean()
                if cruz < 0.9 * min(ia, ib) + 1 and cruz < 0.5 * proprio + 1e-3:
                    out.append((ka, kb, lado, round(float(cruz), 2)))
    return out
