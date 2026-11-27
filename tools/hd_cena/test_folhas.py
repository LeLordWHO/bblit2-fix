import json, os
import pytest
from PIL import Image
from folhas import folhas, ler_descricoes
from receita import carregar, entrada
from sintetico import ruido


def _rec_com(tmp_path, n):
    rec = carregar(tmp_path / 'r.json'); trab = tmp_path / 'trab'
    hs = ['%016x' % (i + 1) for i in range(n)]
    for i, h in enumerate(hs):
        (trab / h).mkdir(parents=True)
        Image.fromarray(ruido(32, 32, i)).save(trab / h / 'orig.png')
        rec['texturas'][h] = entrada(h, (32, 32), ['repete'] if i % 2 else [])
    return rec, trab, hs


def test_folhas_numera_e_pula(tmp_path):
    rec, trab, hs = _rec_com(tmp_path, 47)
    for h in hs[:3]:
        rec['texturas'][h]['descricao'] = 'done'
    for h in hs[3:5]:
        rec['texturas'][h]['tipo'] = ['pular']
    saida = tmp_path / 'folhas'
    pngs = folhas(trab, rec, saida)
    assert len(pngs) == 2 and all(os.path.exists(p) for p in pngs)
    f1 = json.load(open(saida / 'folha_01.json')); f2 = json.load(open(saida / 'folha_02.json'))
    assert sorted(map(int, f1)) == list(range(1, 41)) and len(f2) == 2
    assert not set(hs[:5]) & (set(f1.values()) | set(f2.values()))


def test_ler_descricoes(tmp_path):
    rec, trab, hs = _rec_com(tmp_path, 4)
    rec['texturas'][hs[1]]['escolha'] = 'klein'
    fj = tmp_path / 'folha_01.json'; json.dump({str(i + 1): h for i, h in enumerate(hs)}, open(fj, 'w'))
    rj = tmp_path / 'respostas_01.json'
    json.dump({'1': {'descricao': 'a cartoon rabbit face', 'tipo_extra': ['personagem']},
               '2': {'descricao': 'a shop sign', 'tipo_extra': ['texto']},
               '3': {'descricao': 'grey stone slabs'},
               '4': {'descricao': 'water ripples', 'tipo_extra': ['animada'], 'grupo': {'tipo': 'animada', 'id': 'agua1'}}},
              open(rj, 'w'))
    assert ler_descricoes(rec, fj, rj) == 4
    t = rec['texturas']
    assert t[hs[0]]['descricao'] == 'a cartoon rabbit face' and 'personagem' in t[hs[0]]['tipo'] and t[hs[0]]['escolha'] == 'fiel'
    assert t[hs[1]]['escolha'] == 'klein' and 'texto' in t[hs[1]]['tipo']
    assert t[hs[2]]['escolha'] is None
    assert t[hs[3]]['grupo'] == {'tipo': 'animada', 'id': 'agua1'} and t[hs[3]]['escolha'] == 'fiel'
    json.dump({'9': {'descricao': 'x'}}, open(rj, 'w'))
    with pytest.raises(ValueError):
        ler_descricoes(rec, fj, rj)
