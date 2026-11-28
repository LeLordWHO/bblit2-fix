"""Tela de Configuração em 16:9 a partir de uma imagem ilustrada (a do usuário; nada dela vai para o repositório).

Mesmo caminho do menu principal (menu16x9.build_screen): a imagem (1344x756) é ampliada 2x com o Real-ESRGAN, os
nomes, o brilho em volta do item marcado e o título saem do fundo (anéis completados por baixo), o título volta
redesenhado em Lilita One e os ícones e nomes (normal e realçado) vão para bin/hd/config16x9 com um layout.ini.

Uso: python config16x9.py <imagem 16:9> <pasta bin do jogo> [fonte .ttf]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from menu16x9 import build_screen   # noqa: E402

# caixas na imagem de referência (1344x756): nome do item no jogo, nome escrito, caixa do ícone, caixa do nome
CONFIG = {
    'ref': (1344, 756),
    'items': [
        ('Controles', 'Controles', (292, 310, 448, 504), (270, 528, 444, 584)),
        ('Vídeo', 'Vídeo', (592, 297, 756, 506), (616, 526, 747, 584)),
        ('Som', 'Som', (866, 344, 1092, 498), (932, 530, 1020, 580)),
        ('Voltar', 'Voltar', (220, 596, 340, 692), (212, 700, 332, 752)),
    ],
    # o fundo é azul escuro (mais escuro que o contorno que o menu principal usa para recortar): os ícones claros saem
    # pelo que não é azul; a TV, com o brilho amarelo em volta, pelo contorno escuro que não é azul
    'cuts': {0: ('nonblue', 40), 1: ('wall', 90, 45), 2: ('nonblue', 40), 3: ('nonblue', 40)},
    'content': [],                 # fora das caixas, tudo é anel
    'glow_item': 1,                # a imagem mostra o Vídeo marcado: o brilho colado na TV sai do fundo
    'core': 154,                   # e o disco escuro do meio (até a linha clara em r = 158) é refeito sem a luz dela
    'title': {'text': 'Configurações', 'box': (385, 65, 960, 182), 'colors': ((255, 236, 150), (245, 190, 55))},
    'upscale': True,
    'out': 'config16x9',
    'log': 'configuracao 16:9',
    'header': '; Configuração 16:9 (tools/hd_menu/config16x9.py): posições em pixels de fundo.bmp',
}


def build_config16x9(ref_path, bin_dir, font_path, log=print, cache=None):
    """pacote bin/hd/config16x9; cache = pasta do modelo Real-ESRGAN (None: Lanczos, para os testes)"""
    return build_screen(CONFIG, ref_path, bin_dir, font_path, log=log, cache=cache)


if __name__ == '__main__':
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    fp = sys.argv[3] if len(sys.argv) > 3 else os.path.join(sys.argv[2], 'hd', 'letras', 'LilitaOne-Regular.ttf')
    build_config16x9(sys.argv[1], sys.argv[2], fp, cache=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cache'))
