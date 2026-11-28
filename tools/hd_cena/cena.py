"""B4: remaster das texturas do cenário. Comandos: extrair, folhas, gerar, pagina, aplicar (veja o README)."""
import argparse, collections, json, os, sys
import numpy as np
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, '..', 'hd_menu'))
from hud import write_bmp32                                       # noqa: E402
from acabamento import acabar, corrige, emenda, juntar_emenda, tamanho_klein   # noqa: E402
from classifica import dilate, donos, tipos, vizinhas            # noqa: E402
from dump import ler_dump                                         # noqa: E402
from receita import carregar, entrada, juntar, salvar            # noqa: E402

ARQ = {'fiel': 'fiel.png', 'klein': 'klein_{s}.png', 'klein_cor': 'klein_{s}_cor.png'}


def _orig(trab, h):
    return np.asarray(Image.open(os.path.join(trab, h, 'orig.png')).convert('RGBA'))


def extrair(dump, bin_dir, trab, rec):
    texs, avisos = ler_dump(dump)
    dn = donos(bin_dir)
    novas, n_donos, livres = {}, 0, {}
    for h, a in texs.items():
        if h in dn:
            n_donos += 1; continue
        livres[h] = a
        d = os.path.join(trab, h); os.makedirs(d, exist_ok=True)
        if not os.path.exists(os.path.join(d, 'orig.png')):
            Image.fromarray(a).save(os.path.join(d, 'orig.png'))
        novas[h] = entrada(h, (a.shape[1], a.shape[0]), tipos(a))
    n = juntar(rec, novas)
    with open(os.path.join(trab, 'vizinhas.json'), 'w') as f:
        json.dump(vizinhas(livres), f)
    return {'novas': n, 'donos': n_donos, 'avisos': avisos}


def pedido(rec, trab, h):
    e = rec['texturas'][h]
    pal = ''
    if e['cores']:
        o = _orig(trab, h)
        px = o[o[..., 3] > 0][:, :3]
        comuns = collections.Counter(map(tuple, px)).most_common(5)
        pal = '; use exactly these main colors: ' + ', '.join('#%02x%02x%02x' % c for c, _ in comuns)
    return rec['pedido'].format(pal=pal, what=e['descricao'])


def _gravar_png(img, path):
    """grava num .tmp e troca de uma vez: uma gravação interrompida (janela fechada) não deixa PNG cortado"""
    tmp = path + '.tmp'
    try:
        (img if isinstance(img, Image.Image) else Image.fromarray(img)).save(tmp, format='PNG')
        os.replace(tmp, path)
    except BaseException:
        if os.path.exists(tmp):
            os.remove(tmp)
        raise


def _fiel(ger, orig, tps):
    rgb = dilate(orig) if 'alfa' in tps else orig[..., :3]
    out = ger.fiel(rgb, 'repete' in tps)
    if 'cinza' in tps:
        out = np.repeat(out.mean(axis=2, keepdims=True), 3, axis=2).astype(np.uint8)
    al = (ger.fiel(np.repeat(orig[..., 3:4], 3, axis=2), False).mean(axis=2).astype(np.uint8) if 'alfa' in tps
          else np.full(out.shape[:2], 255, np.uint8))
    return np.dstack([out, al])


def _garantir_fiel(trab, h, e, ger, cont):
    fp = os.path.join(trab, h, ARQ['fiel'])
    if not os.path.exists(fp):
        _gravar_png(_fiel(ger, _orig(trab, h), e['tipo']), fp); cont['fiel'] += 1
    return np.asarray(Image.open(fp).convert('RGBA'))


def _klein4x(ger, fiel, txt, semente, w, h, dx=0, dy=0):
    """klein da Fiel deslocada (dx, dy) em 4x, já reduzida a 4x e voltada ao lugar"""
    ref = Image.fromarray(np.roll(fiel[..., :3], (dy, dx), axis=(0, 1)))
    k = ger.klein(ref, txt, semente, tamanho_klein(w, h)).convert('RGB').resize((4 * w, 4 * h), Image.LANCZOS)
    return np.roll(np.asarray(k), (-dy, -dx), axis=(0, 1))


def _gerar_uma(trab, rec, ger, h, e, forcar, cont):
    tps = e['tipo']
    if 'pular' in tps:
        cont['pulei'] += 1; return 'pulada'
    d = os.path.join(trab, h); orig = _orig(trab, h); hh, w = orig.shape[:2]
    fiel = _garantir_fiel(trab, h, e, ger, cont)
    s = e['semente']
    kp, cp = os.path.join(d, ARQ['klein'].format(s=s)), os.path.join(d, ARQ['klein_cor'].format(s=s))
    rep = 'repete' in tps
    if os.path.exists(kp):
        if not os.path.exists(cp):                          # a klein existe e a de cor não: refaz só a cor, sem placa
            final = np.asarray(Image.open(kp).convert('RGBA'))
            cor = corrige(Image.fromarray(final[..., :3]), Image.fromarray(fiel[..., :3]), wrap=rep)
            _gravar_png(acabar(cor, orig, fiel, tps), cp); cont['cor'] += 1
        return 'pronta'
    animada = (e.get('grupo') or {}).get('tipo') == 'animada'
    if not forcar and ('pequena' in tps or animada):
        return 'só Fiel'
    if not e['descricao']:
        cont['sem_descricao'] += 1; return 'sem descrição'
    txt = pedido(rec, trab, h)
    if rep:
        hx, hy = 2 * w, 2 * hh                             # meia textura, em 4x
        partes = [_klein4x(ger, fiel, txt, s, w, hh, dx, dy) for dx, dy in ((0, 0), (hx, 0), (0, hy), (hx, hy))]
        k = juntar_emenda(*partes)
    else:
        k = _klein4x(ger, fiel, txt, s, w, hh)
    final = acabar(Image.fromarray(k), orig, fiel, tps)
    cor = acabar(corrige(Image.fromarray(final[..., :3]), Image.fromarray(fiel[..., :3]), wrap=rep), orig, fiel, tps)
    _gravar_png(cor, cp)                                   # a de cor antes: klein no disco quer dizer as duas prontas
    _gravar_png(final, kp)
    if rep:
        mp = os.path.join(d, 'medidas.json')
        med = json.load(open(mp)) if os.path.exists(mp) else {}
        med[str(s)] = {'emenda_klein': emenda(final[..., :3]), 'emenda_cor': emenda(cor[..., :3]),
                       'emenda_fiel': emenda(fiel[..., :3])}
        with open(mp + '.tmp', 'w') as f:
            json.dump(med, f)
        os.replace(mp + '.tmp', mp)
    cont['klein'] += 1
    return 'klein feita'


def gerar(trab, rec, ger, so=None, log=lambda *a: None):
    """uma textura com erro (memória da placa, arquivo ruim) não para o lote: conta em 'erro' e segue"""
    cont, msgs = collections.Counter(), []
    hs = [h for h in rec['texturas'] if so is None or h in so]
    for n, h in enumerate(hs, 1):
        try:
            r = _gerar_uma(trab, rec, ger, h, rec['texturas'][h], so is not None, cont)
            log(f'{n}/{len(hs)} {h} {r}')
        except Exception as ex:                          # noqa: BLE001 — o lote da noite segue
            cont['erro'] += 1; msgs.append(f'{h}: {ex}')
            log(f'{n}/{len(hs)} {h} ERRO {ex}')
    out = dict(cont)
    if msgs:
        out['mensagens'] = msgs
    return out


def escolhida(trab, rec, h):
    """-> RGBA 4x da escolha (None para original ou vazia); FileNotFoundError se a candidata não existe"""
    e = rec['texturas'][h]
    if e['escolha'] in (None, 'original'):
        return None
    p = os.path.join(trab, h, ARQ[e['escolha']].format(s=e['semente']))
    if not os.path.exists(p):
        raise FileNotFoundError(p)
    return np.asarray(Image.open(p).convert('RGBA'))


def gravar_escolha(bin_dir, trab, rec, h):
    img = escolhida(trab, rec, h)
    dst = os.path.join(bin_dir, 'hd', 'cena', h + '.bmp')
    if img is None:
        if os.path.exists(dst):
            os.remove(dst)
        return
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    write_bmp32(dst + '.tmp', img)
    os.replace(dst + '.tmp', dst)


def aplicar(trab, rec, ger, bin_dir, log=lambda *a: None):
    """refaz o que faltar das escolhidas (a klein só para quem escolheu klein) e grava os BMPs; devolve quantos"""
    cont = collections.Counter()
    klein = [h for h, e in rec['texturas'].items() if e['escolha'] in ('klein', 'klein_cor')]
    gerar(trab, rec, ger, so=klein, log=log)
    feitos = 0
    for h, e in rec['texturas'].items():
        if e['escolha'] is None:
            continue
        try:
            if e['escolha'] == 'fiel':
                _garantir_fiel(trab, h, e, ger, cont)
            gravar_escolha(bin_dir, trab, rec, h)
            feitos += e['escolha'] != 'original'
        except Exception as ex:                          # noqa: BLE001
            log(f'{h} {e["escolha"]}: sem a candidata ({ex})')
    return feitos


def pasta_ampliadores():
    """onde fica o anime6b.onnx: na pasta das IAs locais (C:\\IA, pelo caminhos.bat) ou, sem ela, ao lado da ferramenta"""
    ia = os.environ.get('IA_AMPLIADORES')
    if ia and os.path.exists(os.path.join(ia, 'anime6b.onnx')):
        return ia
    return os.path.join(AQUI, 'modelos')


def main(argv=None, ger=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('comando', choices=['extrair', 'folhas', 'gerar', 'pagina', 'aplicar'])
    ap.add_argument('--dump', default=r'C:\BBLIT2\bin\texdump.bin')
    ap.add_argument('--bin', default=r'C:\BBLIT2\bin')
    ap.add_argument('--trab', default=os.path.join(AQUI, 'trabalho'))
    ap.add_argument('--receita', default=os.path.join(AQUI, 'receita.json'))
    ap.add_argument('--onnx', default=pasta_ampliadores())
    ap.add_argument('--so', default='')
    a = ap.parse_args(argv)
    rec = carregar(a.receita)
    so = [x for x in a.so.split(',') if x] or None
    log = lambda *m: print(*m, flush=True)                  # noqa: E731
    if ger is None and a.comando in ('gerar', 'aplicar', 'pagina'):
        from gerador import GeradorReal
        ger = GeradorReal(a.onnx, os.environ.get('HF_HOME'))
    if a.comando == 'extrair':
        os.makedirs(a.trab, exist_ok=True)
        r = extrair(a.dump, a.bin, a.trab, rec); salvar(rec, a.receita); print(r)
    elif a.comando == 'folhas':
        import folhas
        print(folhas.folhas(a.trab, rec, os.path.join(a.trab, 'folhas')))
    elif a.comando == 'pagina':
        import pagina
        pagina.rodar(a.trab, a.receita, a.bin, ger)
    elif a.comando == 'gerar':                          # gerar e aplicar não mudam a receita: não gravam por cima da
        print(gerar(a.trab, rec, ger, so, log=log))     # página, que pode estar aberta ao mesmo tempo
    else:
        print(aplicar(a.trab, rec, ger, a.bin, log=log), 'BMPs gravados')


if __name__ == '__main__':
    main()
