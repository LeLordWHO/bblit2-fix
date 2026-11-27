import json, os
import numpy as np
from PIL import Image
from hud import read_bmp32
from cena import aplicar, escolhida, extrair, gerar, pedido
from gerador import GeradorFalso
from receita import carregar
from sintetico import escrever_dump, ruido

COMUM, ALTA, PEQ, MINI, ONDAS = 0x10, 0x20, 0x30, 0x40, 0x50
H = {k: '%016x' % k for k in (COMUM, ALTA, PEQ, MINI, ONDAS)}


def _gradiente(h, w, semente):
    y, x = np.mgrid[0:h, 0:w]
    a = ruido(h, w, semente).astype(int) // 8
    a[..., 0] += x * 150 // w; a[..., 1] += y * 150 // h; a[..., 2] += 60
    a[..., 3] = 255
    return a.astype(np.uint8)


def _ondas(n=64):
    y, x = np.mgrid[0:n, 0:n].astype(float)
    a = np.zeros((n, n, 4), np.uint8); a[..., 3] = 255
    a[..., 0] = 128 + 80 * np.sin(2 * np.pi * x / n); a[..., 1] = 100 + 60 * np.cos(2 * np.pi * y / n); a[..., 2] = 90
    return a


def _cenario(tmp_path, com_ondas=False):
    dump = tmp_path / 'texdump.bin'
    ent = [(COMUM, _gradiente(64, 64, 1)), (ALTA, _gradiente(64, 32, 2)), (PEQ, _gradiente(16, 16, 3)),
           (MINI, ruido(4, 4, 4))]
    if com_ondas:
        ent.append((ONDAS, _ondas()))
    escrever_dump(dump, ent)
    binp, trab = tmp_path / 'bin', tmp_path / 'trab'
    binp.mkdir(); trab.mkdir()
    rec = carregar(tmp_path / 'receita.json')
    return dump, binp, trab, rec, dict(ent)


def _descrever(rec):
    for h in rec['texturas']:
        rec['texturas'][h]['descricao'] = 'a test texture'


def test_extrair_grava_originais_e_receita(tmp_path):
    dump, binp, trab, rec, ent = _cenario(tmp_path)
    r = extrair(dump, binp, trab, rec)
    assert r['novas'] == 4 and len(rec['texturas']) == 4
    assert 'pular' in rec['texturas'][H[MINI]]['tipo']
    assert rec['texturas'][H[ALTA]]['tam'] == [32, 64]
    o = np.asarray(Image.open(trab / H[COMUM] / 'orig.png'))
    assert (o == ent[COMUM][::-1]).all()                       # de pé
    assert os.path.exists(trab / 'vizinhas.json')


def test_extrair_ignora_donos(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    (binp / 'hd' / 'letras').mkdir(parents=True)
    (binp / 'hd' / 'letras' / (H[COMUM] + '.bmp')).write_bytes(b'x')
    r = extrair(dump, binp, trab, rec)
    assert H[COMUM] not in rec['texturas'] and r['donos'] == 1


def test_gerar_cria_candidatas(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    ger = GeradorFalso()
    gerar(trab, rec, ger)
    s = rec['texturas'][H[COMUM]]['semente']
    for n in ('fiel.png', f'klein_{s}.png', f'klein_{s}_cor.png'):
        assert Image.open(trab / H[COMUM] / n).size == (256, 256)
    sa = rec['texturas'][H[ALTA]]['semente']
    assert (512, 1024) in [p[2] for p in ger.pedidos]
    assert Image.open(trab / H[ALTA] / f'klein_{sa}.png').size == (128, 256)
    assert sorted(os.listdir(trab / H[PEQ])) == ['fiel.png', 'orig.png']
    assert sorted(os.listdir(trab / H[MINI])) == ['orig.png']


def test_gerar_repete_usa_quatro_passadas(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path, com_ondas=True)
    extrair(dump, binp, trab, rec); _descrever(rec)
    assert 'repete' in rec['texturas'][H[ONDAS]]['tipo']
    ger = GeradorFalso()
    gerar(trab, rec, ger, so=[H[ONDAS]])
    assert ger.chamadas['klein'] == 4
    med = json.load(open(trab / H[ONDAS] / 'medidas.json'))
    assert set(med[str(rec['texturas'][H[ONDAS]]['semente'])]) == {'emenda_klein', 'emenda_fiel'}


def test_rodar_de_novo_nao_refaz_nem_apaga(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    ger = GeradorFalso(); gerar(trab, rec, ger)
    antes = dict(ger.chamadas)
    rec['texturas'][H[COMUM]].update(descricao='grey stone', escolha='fiel')
    extrair(dump, binp, trab, rec); gerar(trab, rec, ger)
    assert ger.chamadas == antes
    assert rec['texturas'][H[COMUM]]['descricao'] == 'grey stone' and rec['texturas'][H[COMUM]]['escolha'] == 'fiel'


def test_refazer_com_so(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    ger = GeradorFalso(); gerar(trab, rec, ger)
    s = rec['texturas'][H[COMUM]]['semente']
    rec['texturas'][H[COMUM]]['semente'] = s + 1
    gerar(trab, rec, ger, so=[H[COMUM]])
    assert os.path.exists(trab / H[COMUM] / f'klein_{s}.png') and os.path.exists(trab / H[COMUM] / f'klein_{s + 1}.png')


def test_pedido_com_e_sem_cores(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec)
    rec['texturas'][H[COMUM]]['descricao'] = 'grey stone slabs'
    p = pedido(rec, trab, H[COMUM])
    assert p.endswith('The texture shows grey stone slabs.') and '#' not in p
    rec['texturas'][H[COMUM]]['cores'] = True
    assert pedido(rec, trab, H[COMUM]).count('#') == 5


def test_aplicar_grava_bmp_4x(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    rec['texturas'][H[COMUM]]['escolha'] = 'klein_cor'
    rec['texturas'][H[ALTA]]['escolha'] = 'original'
    dst = binp / 'hd' / 'cena'; dst.mkdir(parents=True)
    (dst / (H[ALTA] + '.bmp')).write_bytes(b'velho')
    n = aplicar(trab, rec, GeradorFalso(), binp)
    assert n == 1
    assert read_bmp32(str(dst / (H[COMUM] + '.bmp'))).shape == (256, 256, 4)
    assert not os.path.exists(dst / (H[ALTA] + '.bmp'))
    assert escolhida(trab, rec, H[ALTA]) is None
