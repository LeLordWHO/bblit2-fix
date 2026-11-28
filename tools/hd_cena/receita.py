"""A receita do remaster das texturas: texto, vai para o GitHub (nenhuma imagem do jogo)."""
import json, os

STRICT = ('Redraw this low-resolution game texture at high resolution as a crisp hand-painted cartoon texture. '
          'This is a texture map: every element must stay exactly where it is in the input, with the same size and '
          'shape. Do not add frames, borders, objects, branches, trunks, sky or anything that is not in the input, and '
          'do not remove anything. Keep the same colors and brightness as the input{pal}. Only add fine surface detail '
          'and clean sharp edges. The texture shows {what}.')          # o pedido rígido do B3 (b2c.py), sem mudar nada
MODELO = {'klein': 'black-forest-labs/FLUX.2-klein-4B', 'fiel': 'RealESRGAN_x4plus_anime_6B'}
ESCOLHAS = ('original', 'fiel', 'klein', 'klein_cor')


def semente_de(assinatura):
    return int(assinatura[-8:], 16) & 0x7fffffff


def entrada(assinatura, tam, tipos):
    return {'tam': [int(tam[0]), int(tam[1])], 'tipo': list(tipos), 'descricao': '', 'cores': False,
            'semente': semente_de(assinatura), 'escolha': None, 'grupo': None, 'nota': ''}


def carregar(path):
    if not os.path.exists(path):
        return {'versao': 1, 'modelo': dict(MODELO), 'pedido': STRICT, 'texturas': {}}
    with open(path, encoding='utf-8') as f:
        return json.load(f)


def salvar(receita, path):
    """grava num .tmp e troca de uma vez: a página e o lote nunca deixam a receita pela metade"""
    tmp = str(path) + '.tmp'
    with open(tmp, 'w', encoding='utf-8') as f:
        json.dump(receita, f, ensure_ascii=False, indent=1, sort_keys=True)
        f.write('\n')
    os.replace(tmp, path)


def juntar(receita, novas):
    """acrescenta só as assinaturas que faltam; o que já está na receita (descrição, semente, escolha) não muda"""
    n = 0
    for h, e in novas.items():
        if h not in receita['texturas']:
            receita['texturas'][h] = e; n += 1
    return n
