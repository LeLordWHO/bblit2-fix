import numpy as np
from dump import ler_dump
from sintetico import escrever_dump, ruido

A, B = 0x1, 0x2_0000_0003


def _arquivo(tmp_path, entradas):
    p = tmp_path / 'texdump.bin'
    escrever_dump(p, entradas)
    return p


def test_le_dump_sintetico(tmp_path):
    a, b = ruido(2, 2, 1), ruido(2, 4, 2)
    out, avisos = ler_dump(_arquivo(tmp_path, [(A, a), (B, b), (A, a)]))
    assert sorted(out) == ['0000000000000001', '0000000200000003']
    assert out['0000000200000003'].shape == (2, 4, 4)
    assert (out['0000000200000003'][0] == b[1]).all()          # de pé: a linha 0 do dump é a de baixo
    assert avisos == []


def test_dump_cortado_no_fim(tmp_path):
    a, b = ruido(2, 2, 1), ruido(2, 4, 2)
    p = _arquivo(tmp_path, [(A, a), (B, b), (A, a)])
    p.write_bytes(p.read_bytes()[:-5])
    out, avisos = ler_dump(p)
    assert sorted(out) == ['0000000000000001', '0000000200000003']
    assert any('cortado' in x for x in avisos)


def test_mesma_assinatura_pixels_diferentes(tmp_path):
    a1, a2 = ruido(2, 2, 1), ruido(2, 2, 9)
    out, avisos = ler_dump(_arquivo(tmp_path, [(A, a1), (A, a2), (A, ruido(2, 2, 10)), (A, a2)]))
    assert (out['0000000000000001'] == a1[::-1]).all()
    assert len([x for x in avisos if '0000000000000001' in x]) == 1     # um aviso por assinatura, não um por sessão
