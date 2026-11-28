import json, os
import cena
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
    assert set(med[str(rec['texturas'][H[ONDAS]]['semente'])]) == {'emenda_klein', 'emenda_cor', 'emenda_fiel'}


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


class _GeradorQueMexeNaReceita(GeradorFalso):
    """enquanto o lote roda, a página grava uma escolha no disco"""
    def __init__(self, rp, h):
        super().__init__(); self.rp, self.h = rp, h

    def klein(self, *a):
        r = carregar(self.rp); r['texturas'][self.h]['nota'] = 'da pagina'
        from receita import salvar
        salvar(r, self.rp)
        return super().klein(*a)


class _GeradorQueFalha(GeradorFalso):
    def __init__(self, semente_ruim):
        super().__init__(); self.ruim = semente_ruim

    def klein(self, ref, pedido, semente, tam):
        if semente == self.ruim:
            raise RuntimeError('CUDA out of memory')
        return super().klein(ref, pedido, semente, tam)


def test_main_gerar_nao_apaga_escolha_da_pagina(tmp_path):
    from cena import main
    from receita import salvar
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    rp = tmp_path / 'receita.json'; salvar(rec, rp)
    main(['gerar', '--dump', str(dump), '--bin', str(binp), '--trab', str(trab), '--receita', str(rp)],
         ger=_GeradorQueMexeNaReceita(rp, H[ALTA]))
    assert carregar(rp)['texturas'][H[ALTA]]['nota'] == 'da pagina'


def test_gerar_segue_depois_de_erro(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    r = gerar(trab, rec, _GeradorQueFalha(rec['texturas'][H[COMUM]]['semente']))
    assert r['erro'] == 1
    assert os.path.exists(trab / H[ALTA] / ('klein_%d.png' % rec['texturas'][H[ALTA]]['semente']))


def test_gerar_png_cortado_nao_conta_como_feito(tmp_path, monkeypatch):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    s = rec['texturas'][H[COMUM]]['semente']
    alvo = f'klein_{s}'
    salvar_orig = Image.Image.save

    def corta(self, fp, *a, **k):                        # a janela fechada no meio da gravação
        if alvo in os.path.basename(str(fp)) and '_cor' not in os.path.basename(str(fp)):
            open(fp, 'wb').write(b'lixo'); raise OSError('interrompido')
        return salvar_orig(self, fp, *a, **k)
    monkeypatch.setattr(Image.Image, 'save', corta)
    gerar(trab, rec, GeradorFalso())
    assert not os.path.exists(trab / H[COMUM] / f'{alvo}.png')
    assert not [n for n in os.listdir(trab / H[COMUM]) if 'tmp' in n]
    monkeypatch.setattr(Image.Image, 'save', salvar_orig)
    gerar(trab, rec, GeradorFalso())
    assert Image.open(trab / H[COMUM] / f'{alvo}.png').size == (256, 256)


def test_gerar_refaz_cor_que_falta(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    ger = GeradorFalso(); gerar(trab, rec, ger)
    s = rec['texturas'][H[COMUM]]['semente']; os.remove(trab / H[COMUM] / f'klein_{s}_cor.png')
    antes = ger.chamadas['klein']
    gerar(trab, rec, ger)
    assert os.path.exists(trab / H[COMUM] / f'klein_{s}_cor.png') and ger.chamadas['klein'] == antes


def test_aplicar_nao_roda_klein_para_fiel(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    for e in rec['texturas'].values():
        if 'pular' not in e['tipo']:
            e['escolha'] = 'fiel'
    ger = GeradorFalso()
    assert aplicar(trab, rec, ger, binp) == 3 and ger.chamadas['klein'] == 0


def test_aplicar_escolha_sem_candidata_nao_para(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec)
    rec['texturas'][H[COMUM]]['escolha'] = 'klein'           # sem descrição: a klein não é feita
    rec['texturas'][H[ALTA]]['escolha'] = 'fiel'
    assert aplicar(trab, rec, GeradorFalso(), binp) == 1
    assert os.path.exists(binp / 'hd' / 'cena' / (H[ALTA] + '.bmp'))


def test_pastas_de_trabalho_fora_do_git():
    import subprocess
    raiz = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
    if subprocess.run(['git', '-C', raiz, 'rev-parse'], capture_output=True).returncode:
        import pytest; pytest.skip('fora de um repositório git')
    for p in ('tools/hd_cena/trabalho/0000000000000010/orig.png', 'tools/hd_cena/modelos/anime6b.onnx'):
        assert subprocess.run(['git', '-C', raiz, 'check-ignore', '-q', p]).returncode == 0, p


def test_ampliador_vem_da_pasta_das_ias(monkeypatch, tmp_path):
    ia = tmp_path / 'ampliadores'; ia.mkdir(); (ia / 'anime6b.onnx').write_bytes(b'x')
    monkeypatch.setenv('IA_AMPLIADORES', str(ia))
    assert cena.pasta_ampliadores() == str(ia)
    monkeypatch.delenv('IA_AMPLIADORES')
    assert cena.pasta_ampliadores() == os.path.join(cena.AQUI, 'modelos')


def test_sem_o_modelo_na_pasta_das_ias_usa_o_local(monkeypatch, tmp_path):   # a pasta das IAs pela metade não faz a
    monkeypatch.setenv('IA_AMPLIADORES', str(tmp_path))                       # Fiel baixar e converter o modelo de novo
    assert cena.pasta_ampliadores() == os.path.join(cena.AQUI, 'modelos')
