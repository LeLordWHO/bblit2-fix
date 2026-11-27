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

    def subir(muda=None):
        if muda:
            muda(rec)
        salvar(rec, rp)
        srv = criar_servidor(trab, rp, binp, ger, porta=0)
        threading.Thread(target=srv.serve_forever, daemon=True).start()
        pag.srvs.append(srv)
        return srv
    pag.srvs = []
    yield subir, rp, binp / 'hd' / 'cena', trab
    for s in pag.srvs:
        s.shutdown(); s.server_close()


def _req(srv, metodo, caminho, corpo=None):
    url = 'http://127.0.0.1:%d%s' % (srv.server_address[1], caminho)
    dados = json.dumps(corpo).encode() if corpo is not None else None
    r = urllib.request.Request(url, data=dados, method=metodo, headers={'Content-Type': 'application/json'})
    try:
        with urllib.request.urlopen(r) as resp:
            return resp.status, json.loads(resp.read() or b'null') if 'json' in resp.headers.get('Content-Type', '') else None
    except urllib.error.HTTPError as e:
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
