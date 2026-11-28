import os
from receita import STRICT, carregar, entrada, juntar, salvar, semente_de


def test_semente_de():
    assert semente_de('2fe67270ecd1a29f') == 0x0ecd1a29f & 0x7fffffff


def test_receita_ida_e_volta(tmp_path):
    p = tmp_path / 'receita.json'
    r = carregar(p)
    assert r['versao'] == 1 and r['texturas'] == {}
    r['texturas']['00000000000000aa'] = entrada('00000000000000aa', (64, 32), ['repete'])
    salvar(r, p)
    assert carregar(p) == r
    assert not any(n.endswith('.tmp') for n in os.listdir(tmp_path))


def test_entrada_valores_iniciais():
    e = entrada('2fe67270ecd1a29f', (128, 128), ['cinza'])
    assert e == {'tam': [128, 128], 'tipo': ['cinza'], 'descricao': '', 'cores': False,
                 'semente': semente_de('2fe67270ecd1a29f'), 'escolha': None, 'grupo': None, 'nota': ''}


def test_juntar_nao_mexe_no_que_existe():
    r = carregar('/nao/existe.json')
    velha = entrada('00000000000000aa', (64, 64), [])
    velha.update(descricao='grey stone', semente=7, escolha='fiel')
    r['texturas']['00000000000000aa'] = dict(velha)
    n = juntar(r, {'00000000000000aa': entrada('00000000000000aa', (64, 64), ['repete']),
                   '00000000000000bb': entrada('00000000000000bb', (32, 32), [])})
    assert n == 1
    assert r['texturas']['00000000000000aa'] == velha
    assert '00000000000000bb' in r['texturas']


def test_strict_igual_ao_b3():
    assert STRICT.startswith('Redraw this low-resolution game texture')
    assert '{pal}' in STRICT and '{what}' in STRICT
