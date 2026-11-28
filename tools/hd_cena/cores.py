"""B6: grava hd\\cena\\cores.txt com as cores exatas da original que cada BMP refaz.

A assinatura do mod é do desenho e não vê as cores: duas texturas com o mesmo desenho e paletas diferentes têm a mesma.
Para cada BMP de hd\\cena, a linha "<assinatura> <rgba_hash>" diz as cores da original curada no B4 (a primeira daquela
assinatura no texdump.bin, a mesma regra de dump.py). No jogo, a mesma assinatura com outras cores fica com a original.

Uso: python cores.py <texdump.bin> <pasta hd\\cena>
"""
import os
import re
import struct
import sys

MAGIC = 0x31584554
NOME = re.compile(r'^([0-9a-fA-F]{16})\.bmp$', re.IGNORECASE)


def rgba_hash(b):
    """FNV-1a 64 dos bytes RGBA, igual a rgba_hash do mod (hud_math.c)."""
    h = 1469598103934665603
    for x in b:
        h = ((h ^ x) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def cores_do_dump(d, sigs):
    """-> ({assinatura: rgba_hash da primeira}, {assinaturas que aparecem com outros pixels}), só das assinaturas em
    sigs; um registro cortado no fim fica de fora."""
    out, variantes, p = {}, set(), 0
    while p + 32 <= len(d):
        magic, w, h, _f, _t, _i, lo, hi = struct.unpack_from('<8I', d, p)
        if magic != MAGIC:
            break
        n = w * h * 4
        if p + 32 + n > len(d):
            break
        s = hi << 32 | lo
        if s in sigs:
            c = rgba_hash(d[p + 32:p + 32 + n])
            if s not in out:
                out[s] = c
            elif out[s] != c:
                variantes.add(s)
        p += 32 + n
    return out, variantes


def gravar(dump, pasta):
    """Grava pasta\\cores.txt. -> (linhas gravadas, BMPs sem a original no dump, assinaturas com variantes de cor)."""
    sigs = {int(m.group(1), 16) for m in (NOME.match(f) for f in os.listdir(pasta)) if m}
    c, variantes = cores_do_dump(open(dump, 'rb').read(), sigs)
    linhas = ['# B6: assinatura e cores exatas (rgba_hash) da original que cada BMP refaz; gerado por cores.py']
    linhas += ['%016x %016x' % (s, c[s]) for s in sorted(c)]
    with open(os.path.join(pasta, 'cores.txt'), 'w', newline='\n') as f:
        f.write('\n'.join(linhas) + '\n')
    return len(c), len(sigs) - len(c), len(variantes)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    n, sem, var = gravar(argv[1], argv[2])
    print(f'cores.txt: {n} texturas; {sem} BMPs sem a original no dump; {var} com outra variante de cor no dump')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
