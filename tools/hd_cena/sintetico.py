"""Só para os testes: texdump.bin sintético (nenhuma imagem do jogo)."""
import struct
import numpy as np


def escrever_dump(path, entradas):
    """entradas: [(assinatura_int, rgba [h, w, 4] uint8 na ordem do dump, linha 0 = a de baixo)]"""
    with open(path, 'wb') as f:
        for h, a in entradas:
            a = np.ascontiguousarray(a, np.uint8)
            hh, w = a.shape[:2]
            f.write(struct.pack('<8I', 0x31584554, w, hh, 0x1908, 0x1401, 4, h & 0xffffffff, h >> 32))
            f.write(a.tobytes())


def ruido(h, w, semente, alfa=255):
    r = np.random.default_rng(semente)
    a = r.integers(0, 256, (h, w, 4), dtype=np.uint8)
    a[..., 3] = alfa
    return a
