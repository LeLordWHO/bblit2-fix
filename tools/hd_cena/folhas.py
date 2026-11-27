"""Folhas numeradas das texturas ainda sem descrição (para eu descrever) e a leitura das descrições de volta."""
import json, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

CEL, COLS, TOPO = 192, 8, 18
EXTRAS = ('texto', 'personagem', 'animada')


def _celula(trab, h, e):
    o = Image.open(os.path.join(trab, h, 'orig.png')).convert('RGBA')
    if 'repete' in e['tipo']:
        t = Image.new('RGBA', (o.width * 2, o.height * 2))
        for dx in (0, o.width):
            for dy in (0, o.height):
                t.paste(o, (dx, dy))
        o = t
    s = min((CEL - 4) / o.width, (CEL - TOPO - 4) / o.height)
    o = o.resize((max(1, int(o.width * s)), max(1, int(o.height * s))), Image.NEAREST)
    xad = Image.new('RGBA', o.size, (90, 90, 90, 255))
    a = np.asarray(xad).copy(); y, x = np.mgrid[0:o.height, 0:o.width]
    a[((x // 8 + y // 8) % 2) == 1, :3] = 130
    fundo = Image.fromarray(a); fundo.alpha_composite(o)
    return fundo.convert('RGB')


def folhas(trab, rec, saida, por_folha=40):
    """-> caminhos dos folha_NN.png; ao lado, folha_NN.json {número: assinatura}"""
    os.makedirs(saida, exist_ok=True)
    hs = [h for h, e in sorted(rec['texturas'].items()) if not e['descricao'] and 'pular' not in e['tipo']]
    fonte = ImageFont.load_default(14)
    out = []
    for k in range(0, len(hs), por_folha):
        parte = hs[k:k + por_folha]
        linhas = (len(parte) + COLS - 1) // COLS
        im = Image.new('RGB', (COLS * CEL, linhas * CEL), (30, 30, 34)); d = ImageDraw.Draw(im)
        mapa = {}
        for i, h in enumerate(parte):
            e = rec['texturas'][h]; x, y = (i % COLS) * CEL, (i // COLS) * CEL
            im.paste(_celula(trab, h, e), (x + 2, y + TOPO))
            d.text((x + 4, y + 2), f"{i + 1}  {e['tam'][0]}x{e['tam'][1]}", fill=(255, 230, 0), font=fonte)
            mapa[str(i + 1)] = h
        n = k // por_folha + 1
        p = os.path.join(saida, f'folha_{n:02d}.png'); im.save(p); out.append(p)
        with open(os.path.join(saida, f'folha_{n:02d}.json'), 'w') as f:
            json.dump(mapa, f, indent=1)
    return out


def ler_descricoes(rec, folha_json, respostas_json):
    """respostas: {número: {"descricao", "tipo_extra"?, "grupo"?}}. Placas, personagens e animações começam com a
    Fiel (quando ainda não há escolha)."""
    mapa = json.load(open(folha_json)); resp = json.load(open(respostas_json))
    ruins = [n for n in resp if n not in mapa]
    if ruins:
        raise ValueError(f'números que não estão na folha: {ruins}')
    for n, r in resp.items():
        extras = r.get('tipo_extra', [])
        if set(extras) - set(EXTRAS):
            raise ValueError(f'tipo desconhecido no número {n}: {extras}')
    for n, r in resp.items():
        e = rec['texturas'][mapa[n]]
        e['descricao'] = r['descricao'].strip()
        for t in r.get('tipo_extra', []):
            if t not in e['tipo']:
                e['tipo'].append(t)
        if r.get('grupo'):
            e['grupo'] = r['grupo']
        if set(e['tipo']) & set(EXTRAS) and e['escolha'] is None:
            e['escolha'] = 'fiel'
    return len(resp)
