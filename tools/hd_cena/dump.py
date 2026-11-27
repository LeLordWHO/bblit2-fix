"""Leitura do texdump.bin do mod (só leitura): cabeçalho TEX1 de 8 DWORDs e os pixels RGBA."""
import struct
import numpy as np

MAGIC = 0x31584554


def ler_dump(path):
    """-> ({assinatura: RGBA [h, w, 4] uint8 de pé}, avisos). Cada assinatura entra uma vez (o dump repete as
    texturas a cada sessão); uma entrada cortada no fim (o jogo gravando ou caído no meio) é deixada de fora."""
    d = open(path, 'rb').read()
    out, avisos, p, mudou = {}, [], 0, set()
    while p < len(d):
        if p + 32 > len(d):
            avisos.append(f'dump cortado no fim: sobram {len(d) - p} bytes de um cabeçalho'); break
        magic, w, h, _f, _t, _i, lo, hi = struct.unpack_from('<8I', d, p)
        if magic != MAGIC:
            avisos.append(f'dump desalinhado no byte {p}: leitura parada aqui'); break
        n = w * h * 4
        if p + 32 + n > len(d):
            avisos.append(f'dump cortado no fim: a textura {(hi << 32 | lo):016x} está incompleta'); break
        hs = '%016x' % (hi << 32 | lo)
        a = np.frombuffer(d, np.uint8, n, p + 32).reshape(h, w, 4)[::-1].copy()
        if hs not in out:
            out[hs] = a
        elif hs not in mudou and (out[hs].shape != a.shape or (out[hs] != a).any()):
            mudou.add(hs)                                  # uma textura que muda de imagem avisa uma vez só
            avisos.append(f'assinatura {hs} repetida com pixels diferentes: fica a primeira')
        p += 32 + n
    return out, avisos
