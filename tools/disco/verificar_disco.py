"""Procura arquivos danificados numa cópia do disco do jogo (ou na pasta instalada).

Uma cópia feita de um disco riscado pode trazer setores ilegíveis preenchidos com zeros. O jogo não confere os
dados: uma fase assim fica sem som (o jogo desliga todo o áudio quando um efeito sonoro não começa com o
cabeçalho AIFF), com texturas brancas e pode travar num texto vazio. Nenhuma fase (.bze) inteira tem 8 ou mais
setores de 2 KB seguidos só com zeros; as danificadas têm dezenas. Nos áudios (.xa) o silêncio é tudo zero, então
só conta quando os trechos zerados passam de 10% do arquivo (a música danificada encontrada tinha 39%).

Uso: python verificar_disco.py H:\\        (ou a pasta do jogo, por exemplo C:\\BBLIT2)
"""
import os
import sys

SETOR = 0x800
MINIMO = 8          # setores seguidos zerados a partir dos quais o arquivo é dado como danificado
EXTENSOES = ('.bze', '.xa')
FRACAO_AUDIO = 0.10  # nos .xa, parte zerada (em trechos longos) a partir da qual o arquivo é dado como danificado


def blocos_zerados(dados, minimo=MINIMO):
    """Trechos (início, fim) de pelo menos `minimo` setores de 2 KB seguidos, alinhados, só com zeros."""
    trechos, inicio = [], None
    n = len(dados)
    for s in range(0, n, SETOR):
        bloco = dados[s:s + SETOR]
        zerado = len(bloco) == SETOR and not any(bloco)
        if zerado and inicio is None:
            inicio = s
        elif not zerado and inicio is not None:
            if s - inicio >= minimo * SETOR:
                trechos.append((inicio, s))
            inicio = None
    if inicio is not None and n - inicio >= minimo * SETOR:
        trechos.append((inicio, n - (n - inicio) % SETOR))
    return trechos


def verificar(raiz):
    """Lista (caminho, tamanho, trechos) dos .bze e .xa danificados dentro de `raiz`."""
    ruins = []
    for pasta, _, arquivos in os.walk(raiz):
        for nome in sorted(arquivos):
            if not nome.lower().endswith(EXTENSOES):
                continue
            caminho = os.path.join(pasta, nome)
            with open(caminho, 'rb') as f:
                dados = f.read()
            trechos = blocos_zerados(dados)
            if nome.lower().endswith('.xa') and sum(b - a for a, b in trechos) < FRACAO_AUDIO * len(dados):
                trechos = []
            if trechos:
                ruins.append((caminho, len(dados), trechos))
    return ruins


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    ruins = verificar(argv[1])
    if not ruins:
        print('Nenhum arquivo danificado encontrado.')
        return 0
    for caminho, tamanho, trechos in ruins:
        zerado = sum(b - a for a, b in trechos)
        print(f'DANIFICADO: {caminho}  ({zerado * 100 // tamanho}% zerado, {len(trechos)} trechos)')
    print('\nCopie esses arquivos de uma cópia íntegra do disco: as fases (.bze) para a pasta BZE ao lado da pasta bin '
          '(por exemplo C:\\BBLIT2\\BZE, que o jogo lê antes do disco) e as músicas para a pasta track do jogo.')
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
