"""Procura arquivos danificados numa cópia do disco do jogo (ou na pasta instalada). Precisa do Python 3.6 ou mais novo.

Uma cópia feita de um disco riscado pode trazer setores ilegíveis preenchidos com zeros. O jogo não confere os
dados: uma fase assim fica sem som (o jogo desliga todo o áudio quando um efeito sonoro não começa com o
cabeçalho AIFF), com texturas brancas e pode travar num texto vazio. Nenhuma fase (.bze) inteira tem 8 ou mais
setores de 2 KB seguidos só com zeros; as danificadas têm dezenas. Nos áudios (.xa) o silêncio é tudo zero, então
só conta quando os trechos zerados chegam a 10% do arquivo (a música danificada encontrada tinha 39%). No próprio
CD riscado, a leitura costuma dar erro em vez de zeros: esses arquivos aparecem como ilegíveis.

Uso: python verificar_disco.py H:\\        (a letra do disco, ou a pasta do jogo, por exemplo C:\\BBLIT2)
No cmd, não termine o caminho entre aspas com barra ("C:\\Jogos\\" vira C:\\Jogos").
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
    for s in range(0, len(dados) + SETOR, SETOR):      # a volta a mais fecha um trecho que chega ao fim
        bloco = dados[s:s + SETOR]
        zerado = len(bloco) == SETOR and not any(bloco)
        if zerado and inicio is None:
            inicio = s
        elif not zerado and inicio is not None:
            if s - inicio >= minimo * SETOR:
                trechos.append((inicio, s))
            inicio = None
    return trechos


def verificar(raiz):
    """Devolve ([(caminho, tamanho, trechos)] dos .bze e .xa danificados, quantos foram conferidos).

    Um arquivo que não pôde ser lido entra com trechos = None."""
    ruins, conferidos = [], 0
    for pasta, _, arquivos in os.walk(raiz):
        for nome in sorted(arquivos):
            if not nome.lower().endswith(EXTENSOES):
                continue
            caminho = os.path.join(pasta, nome)
            conferidos += 1
            try:
                with open(caminho, 'rb') as f:
                    dados = f.read()
            except OSError:
                ruins.append((caminho, None, None))
                continue
            trechos = blocos_zerados(dados)
            if nome.lower().endswith('.xa') and sum(b - a for a, b in trechos) < FRACAO_AUDIO * len(dados):
                trechos = []
            if trechos:
                ruins.append((caminho, len(dados), trechos))
    return ruins, conferidos


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    raiz = argv[1]
    if not os.path.isdir(raiz):
        print(f'"{raiz}" não é uma pasta. Indique a letra do disco (H:\\) ou a pasta do jogo.')
        return 2
    ruins, conferidos = verificar(raiz)
    if not conferidos:
        print(f'Em "{raiz}" não há nenhum arquivo .bze ou .xa do jogo.')
        return 2
    if not ruins:
        print(f'{conferidos} arquivos conferidos; nenhum danificado.')
        return 0
    for caminho, tamanho, trechos in ruins:
        if trechos is None:
            print(f'ILEGÍVEL: {caminho}')
            continue
        pct = sum(b - a for a, b in trechos) * 100 // tamanho
        parte = f'{pct}%' if pct else 'menos de 1%'
        print(f'DANIFICADO: {caminho}  ({parte} zerado, {len(trechos)} trecho{"s" if len(trechos) > 1 else ""})')
    print(f'\n{conferidos} arquivos conferidos. Copie os danificados de uma cópia íntegra do disco: as fases (.bze) '
          'para a pasta BZE ao lado da pasta bin (por exemplo C:\\BBLIT2\\BZE, que o jogo lê antes do disco), as '
          'músicas para a pasta track do jogo. Para uma fala danificada (pasta SPEECH), use outra cópia do disco.')
    return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
