"""A página no navegador de verdade (Chrome sem janela): teclas, trava enquanto gera, foco do filtro, ordem das
respostas. Pulado quando não há Playwright ou Chrome."""
import os, time
import pytest
from gerador import GeradorFalso
from receita import carregar
from test_cena import ALTA, COMUM, H
from test_pagina import pag  # noqa: F401  (fixture)

sync = pytest.importorskip('playwright.sync_api')
CHROME = '/usr/bin/google-chrome'
pytestmark = pytest.mark.skipif(not os.path.exists(CHROME), reason='sem Chrome')


@pytest.fixture(scope='module')
def navegador():
    with sync.sync_playwright() as p:
        b = p.chromium.launch(executable_path=CHROME, args=['--no-sandbox'])
        yield b
        b.close()


def _abrir(navegador, srv):
    pg = navegador.new_page(viewport={'width': 1300, 'height': 850})
    pg.erros = []
    pg.on('pageerror', lambda e: pg.erros.append(str(e)))
    pg.goto('http://127.0.0.1:%d/' % srv.server_address[1]); pg.wait_for_selector('.cand')
    return pg


def _esperar(cond, t=6):
    fim = time.time() + t
    while time.time() < fim:
        if cond():
            return True
        time.sleep(0.1)
    return False


class _Lento(GeradorFalso):
    def klein(self, *a):
        time.sleep(1.5); return super().klein(*a)


def test_ctrl_p_nao_pula(pag, navegador):
    subir, rp, cena, _ = pag; srv = subir(); pg = _abrir(navegador, srv)
    h = pg.inner_text('#hash')
    pg.keyboard.press('Control+p'); pg.keyboard.press('Alt+p'); time.sleep(0.6)
    assert carregar(rp)['texturas'][h]['escolha'] is None and not os.path.exists(cena / (h + '.bmp'))


def test_tecla_segurada_escolhe_uma_so(pag, navegador):
    subir, rp, _, _ = pag; srv = subir(); pg = _abrir(navegador, srv)
    for _ in range(4):
        pg.keyboard.down('2'); time.sleep(0.15)
    pg.keyboard.up('2'); time.sleep(0.8)
    assert sum(e['escolha'] == 'fiel' for e in carregar(rp)['texturas'].values()) == 1


def test_ocupado_ignora_teclas_e_avisa(pag, navegador):
    subir, rp, _, _ = pag; srv = subir(outro_ger=_Lento()); pg = _abrir(navegador, srv)
    h = pg.inner_text('#hash'); s = carregar(rp)['texturas'][h]['semente']
    pg.keyboard.press('r'); time.sleep(0.2)
    assert 'gerando' in pg.inner_text('#status')
    pg.keyboard.press('r'); pg.keyboard.press('3')
    assert _esperar(lambda: pg.inner_text('#status') == '')
    e = carregar(rp)['texturas'][h]
    assert e['semente'] == s + 1 and e['escolha'] is None


def test_filtro_solta_o_foco(pag, navegador):
    subir, _, _, _ = pag; srv = subir(); pg = _abrir(navegador, srv)
    pg.focus('#filtro'); pg.select_option('#filtro', 'escolhidas'); time.sleep(0.4)
    pg.keyboard.press('p'); pg.keyboard.press('ArrowDown'); time.sleep(0.4)
    assert pg.eval_on_selector('#filtro', 'e => e.value') == 'escolhidas'


def test_andar_rapido_mostra_a_textura_certa(pag, navegador, monkeypatch):
    """a animação da textura de antes não pode continuar pintando a tela da seguinte"""
    import pagina
    subir, _, _, _ = pag

    def anima(rec):
        for k in (COMUM, ALTA):
            rec['texturas'][H[k]]['grupo'] = {'tipo': 'animada', 'id': 'a1'}
    srv = subir(anima)
    orig = pagina.Estado.textura

    def textura(self, h):
        if h == H[ALTA]:
            time.sleep(0.6)                                  # a resposta da segunda chega devagar
        return orig(self, h)
    monkeypatch.setattr(pagina.Estado, 'textura', textura)
    pg = _abrir(navegador, srv)
    pg.keyboard.press('ArrowRight'); time.sleep(0.1); pg.keyboard.press('ArrowRight'); time.sleep(1.5)
    terceira = H[0x30]
    assert pg.inner_text('#hash') == terceira
    vistos = set()
    for _ in range(8):
        vistos |= set(pg.eval_on_selector_all('.quadro', 'qs => qs.map(q => q.style.backgroundImage)')); time.sleep(0.1)
    assert vistos and all(terceira in v for v in vistos), vistos


def test_tecla_a_volta_a_semente(pag, navegador):
    subir, rp, _, _ = pag; ger = GeradorFalso(); srv = subir(outro_ger=ger); pg = _abrir(navegador, srv)
    h = pg.inner_text('#hash'); s = carregar(rp)['texturas'][h]['semente']
    pg.keyboard.press('r'); assert _esperar(lambda: carregar(rp)['texturas'][h]['semente'] == s + 1)
    time.sleep(0.5); n = ger.chamadas['klein']
    pg.keyboard.press('a'); assert _esperar(lambda: carregar(rp)['texturas'][h]['semente'] == s)
    assert ger.chamadas['klein'] == n and not pg.erros
