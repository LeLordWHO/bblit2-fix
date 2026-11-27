import json, os, threading, urllib.error, urllib.request
import pytest
from hud import read_bmp32
from cena import extrair, gerar
from gerador import GeradorFalso
from pagina import criar_servidor
from receita import carregar, salvar
from test_cena import ALTA, COMUM, H, PEQ, _cenario, _descrever


@pytest.fixture
def pag(tmp_path):
    dump, binp, trab, rec, _ = _cenario(tmp_path)
    extrair(dump, binp, trab, rec); _descrever(rec)
    ger = GeradorFalso(); gerar(trab, rec, ger)
    rp = tmp_path / 'receita.json'

    def subir(muda=None, outro_ger=None):
        if muda:
            muda(rec)
        salvar(rec, rp)
        srv = criar_servidor(trab, rp, binp, outro_ger or ger, porta=0)
        threading.Thread(target=srv.serve_forever, daemon=True).start()
        pag.srvs.append(srv)
        return srv
    pag.srvs = []
    yield subir, rp, binp / 'hd' / 'cena', trab
    for s in pag.srvs:
        s.shutdown(); s.server_close()


def _req(srv, metodo, caminho, corpo=None, tipo='application/json', host=None):
    url = 'http://127.0.0.1:%d%s' % (srv.server_address[1], caminho)
    dados = json.dumps(corpo).encode() if corpo is not None else None
    cab = {'Content-Type': tipo}
    if host:
        cab['Host'] = host
    r = urllib.request.Request(url, data=dados, method=metodo, headers=cab)
    try:
        with urllib.request.urlopen(r) as resp:
            return resp.status, json.loads(resp.read() or b'null') if 'json' in resp.headers.get('Content-Type', '') else None
    except urllib.error.HTTPError as e:
        corpo = e.read()
        try:
            return e.code, json.loads(corpo)
        except ValueError:
            return e.code, None


def test_escolher_grava_receita_e_bmp(pag):
    subir, rp, cena, _ = pag; srv = subir()
    assert _req(srv, 'POST', '/api/escolher', {'h': H[COMUM], 'escolha': 'klein'})[0] == 200
    assert carregar(rp)['texturas'][H[COMUM]]['escolha'] == 'klein'
    assert read_bmp32(str(cena / (H[COMUM] + '.bmp'))).shape == (256, 256, 4)


def test_escolher_candidata_que_falta(pag):
    subir, rp, cena, _ = pag; srv = subir()
    assert _req(srv, 'POST', '/api/escolher', {'h': H[PEQ], 'escolha': 'klein'})[0] == 409
    assert carregar(rp)['texturas'][H[PEQ]]['escolha'] is None
    assert not os.path.exists(cena / (H[PEQ] + '.bmp'))


def test_pular_e_desfazer(pag):
    subir, rp, cena, _ = pag; srv = subir()
    bmp = cena / (H[COMUM] + '.bmp')
    _req(srv, 'POST', '/api/escolher', {'h': H[COMUM], 'escolha': 'fiel'}); assert os.path.exists(bmp)
    assert _req(srv, 'POST', '/api/pular', {'h': H[COMUM]})[0] == 200
    assert not os.path.exists(bmp) and carregar(rp)['texturas'][H[COMUM]]['escolha'] == 'original'
    assert _req(srv, 'POST', '/api/desfazer', {})[0] == 200
    assert os.path.exists(bmp) and carregar(rp)['texturas'][H[COMUM]]['escolha'] == 'fiel'


def test_refazer_nova_semente(pag):
    subir, rp, _, _ = pag; srv = subir()
    s = carregar(rp)['texturas'][H[COMUM]]['semente']
    assert _req(srv, 'POST', '/api/refazer', {'h': H[COMUM]})[0] == 200
    assert carregar(rp)['texturas'][H[COMUM]]['semente'] == s + 1
    st, t = _req(srv, 'GET', '/api/textura/' + H[COMUM])
    assert st == 200 and f'klein_{s + 1}.png' in t['candidatas']


def test_grupo_vizinhas(pag):
    subir, rp, _, _ = pag; srv = subir()
    assert _req(srv, 'POST', '/api/grupo', {'h': H[COMUM], 'outro': H[ALTA], 'tipo': 'vizinhas'})[0] == 200
    t = carregar(rp)['texturas']
    assert t[H[COMUM]]['grupo'] == t[H[ALTA]]['grupo'] and t[H[COMUM]]['grupo']['tipo'] == 'vizinhas'
    assert t[H[ALTA]]['escolha'] == 'fiel'


def test_animada_escolhe_o_grupo_todo(pag):
    subir, rp, cena, _ = pag

    def junta(rec):
        for k in (COMUM, ALTA, PEQ):
            rec['texturas'][H[k]]['grupo'] = {'tipo': 'animada', 'id': 'agua1'}
    srv = subir(junta)
    assert _req(srv, 'POST', '/api/escolher', {'h': H[COMUM], 'escolha': 'fiel'})[0] == 200
    t = carregar(rp)['texturas']
    for k in (COMUM, ALTA, PEQ):
        assert t[H[k]]['escolha'] == 'fiel' and os.path.exists(cena / (H[k] + '.bmp'))


def test_lista_pendentes(pag):
    subir, _, _, _ = pag; srv = subir()
    _req(srv, 'POST', '/api/escolher', {'h': H[COMUM], 'escolha': 'fiel'})
    st, l = _req(srv, 'GET', '/api/lista?filtro=pendentes')
    hs = [x['h'] for x in l]
    assert st == 200 and H[COMUM] not in hs and H[ALTA] in hs and H[0x40] not in hs   # a 4x4 (pular) não é pendente


def test_img_nao_sai_da_pasta(pag):
    subir, _, _, _ = pag; srv = subir()
    assert _req(srv, 'GET', '/img/%s/../receita.json' % H[COMUM])[0] == 404
    assert _req(srv, 'GET', '/img/%s/fiel.png' % H[COMUM])[0] == 200


def test_escuta_so_local(pag):
    subir, _, _, _ = pag; srv = subir()
    assert srv.server_address[0] == '127.0.0.1'


def test_pagina_le_receita_mudada_por_fora(pag):
    subir, rp, _, _ = pag; srv = subir()
    r = carregar(rp); r['texturas'][H[ALTA]]['descricao'] = 'mudou por fora'; salvar(r, rp)   # extrair, folhas...
    assert _req(srv, 'POST', '/api/escolher', {'h': H[COMUM], 'escolha': 'fiel'})[0] == 200
    t = carregar(rp)['texturas']
    assert t[H[ALTA]]['descricao'] == 'mudou por fora' and t[H[COMUM]]['escolha'] == 'fiel'


def test_refazer_escolhida_limpa_escolha_e_bmp(pag):
    subir, rp, cena, _ = pag; srv = subir()
    s = carregar(rp)['texturas'][H[COMUM]]['semente']; bmp = cena / (H[COMUM] + '.bmp')
    _req(srv, 'POST', '/api/escolher', {'h': H[COMUM], 'escolha': 'klein'}); assert os.path.exists(bmp)
    assert _req(srv, 'POST', '/api/refazer', {'h': H[COMUM]})[0] == 200
    e = carregar(rp)['texturas'][H[COMUM]]
    assert e['escolha'] is None and e['semente'] == s + 1 and not os.path.exists(bmp)
    assert _req(srv, 'POST', '/api/desfazer', {})[0] == 200
    e = carregar(rp)['texturas'][H[COMUM]]
    assert e['escolha'] == 'klein' and e['semente'] == s and os.path.exists(bmp)


def test_escolher_bmp_falha_nao_muda_receita(pag):
    subir, rp, cena, _ = pag; srv = subir()
    (cena / (H[COMUM] + '.bmp')).mkdir(parents=True)          # o BMP não pode ser gravado
    st, j = _req(srv, 'POST', '/api/escolher', {'h': H[COMUM], 'escolha': 'fiel'})
    assert st == 500 and j and j.get('erro')
    assert _req(srv, 'POST', '/api/escolher', {'h': H[ALTA], 'escolha': 'fiel'})[0] == 200
    t = carregar(rp)['texturas']
    assert t[H[COMUM]]['escolha'] is None and t[H[ALTA]]['escolha'] == 'fiel'


class _Falha(GeradorFalso):
    def klein(self, *a):
        raise RuntimeError('CUDA out of memory')


def test_refazer_com_erro_responde_500(pag):
    subir, _, _, _ = pag; srv = subir(outro_ger=_Falha())
    st, j = _req(srv, 'POST', '/api/refazer', {'h': H[COMUM]})
    assert st == 500 and 'CUDA' in j['erro']


def test_post_de_outro_site_recusado(pag):
    subir, rp, _, _ = pag; srv = subir()
    assert _req(srv, 'POST', '/api/pular', {'h': H[COMUM]}, tipo='text/plain')[0] == 415
    assert _req(srv, 'POST', '/api/pular', {'h': H[COMUM]}, host='exemplo.com')[0] == 403
    assert carregar(rp)['texturas'][H[COMUM]]['escolha'] is None


def test_porta_nao_reaproveitada(pag):
    subir, _, _, _ = pag; srv = subir()
    assert srv.allow_reuse_address is False


def test_lista_descritas(pag):
    subir, _, _, _ = pag

    def so_uma(rec):
        for h, e in rec['texturas'].items():
            e['descricao'] = 'stone' if h == H[ALTA] else ''
    srv = subir(so_uma)
    st, l = _req(srv, 'GET', '/api/lista?filtro=descritas')
    assert st == 200 and [x['h'] for x in l] == [H[ALTA]]
