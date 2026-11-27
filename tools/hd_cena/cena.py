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


def _fiel(ger, orig, tps):
    rgb = dilate(orig) if 'alfa' in tps else orig[..., :3]
    out = ger.fiel(rgb, 'repete' in tps)
    if 'cinza' in tps:
        out = np.repeat(out.mean(axis=2, keepdims=True), 3, axis=2).astype(np.uint8)
    al = (ger.fiel(np.repeat(orig[..., 3:4], 3, axis=2), False).mean(axis=2).astype(np.uint8) if 'alfa' in tps
          else np.full(out.shape[:2], 255, np.uint8))
    return np.dstack([out, al])


def _klein4x(ger, fiel, txt, semente, w, h, dx=0, dy=0):
    """klein da Fiel deslocada (dx, dy) em 4x, já reduzida a 4x e voltada ao lugar"""
    ref = Image.fromarray(np.roll(fiel[..., :3], (dy, dx), axis=(0, 1)))
    k = ger.klein(ref, txt, semente, tamanho_klein(w, h)).convert('RGB').resize((4 * w, 4 * h), Image.LANCZOS)
    return np.roll(np.asarray(k), (-dy, -dx), axis=(0, 1))


def gerar(trab, rec, ger, so=None):
    cont = collections.Counter()
    for h, e in rec['texturas'].items():
        if so is not None and h not in so:
            continue
        tps = e['tipo']
        if 'pular' in tps:
            cont['pulei'] += 1; continue
        d = os.path.join(trab, h); orig = _orig(trab, h); hh, w = orig.shape[:2]
        fp = os.path.join(d, ARQ['fiel'])
        if not os.path.exists(fp):
            Image.fromarray(_fiel(ger, orig, tps)).save(fp); cont['fiel'] += 1
        fiel = np.asarray(Image.open(fp).convert('RGBA'))
        s = e['semente']; kp = os.path.join(d, ARQ['klein'].format(s=s))
        animada = (e.get('grupo') or {}).get('tipo') == 'animada'
        quer = (so is not None) or not ('pequena' in tps or animada)
        if os.path.exists(kp) or not quer:
            continue
        if not e['descricao']:
            cont['sem_descricao'] += 1; continue
        txt = pedido(rec, trab, h)
        if 'repete' in tps:
            hx, hy = 2 * w, 2 * hh                         # meia textura, em 4x
            partes = [_klein4x(ger, fiel, txt, s, w, hh, dx, dy) for dx, dy in ((0, 0), (hx, 0), (0, hy), (hx, hy))]
            k = juntar_emenda(*partes)
        else:
            k = _klein4x(ger, fiel, txt, s, w, hh)
        final = acabar(Image.fromarray(k), orig, fiel, tps)
        Image.fromarray(final).save(kp)
        cor = corrige(Image.fromarray(final[..., :3]), Image.fromarray(fiel[..., :3]))
        Image.fromarray(acabar(cor, orig, fiel, tps)).save(os.path.join(d, ARQ['klein_cor'].format(s=s)))
        if 'repete' in tps:
            mp = os.path.join(d, 'medidas.json')
            med = json.load(open(mp)) if os.path.exists(mp) else {}
            med[str(s)] = {'emenda_klein': emenda(final[..., :3]), 'emenda_fiel': emenda(fiel[..., :3])}
            with open(mp, 'w') as f:
                json.dump(med, f)
        cont['klein'] += 1
    return dict(cont)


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
    write_bmp32(dst, img)


def aplicar(trab, rec, ger, bin_dir):
    hs = [h for h, e in rec['texturas'].items() if e['escolha'] in ARQ]
    gerar(trab, rec, ger, so=hs)
    for h, e in rec['texturas'].items():
        if e['escolha'] is not None:
            gravar_escolha(bin_dir, trab, rec, h)
    return len(hs)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('comando', choices=['extrair', 'folhas', 'gerar', 'pagina', 'aplicar'])
    ap.add_argument('--dump', default=r'C:\BBLIT2\bin\texdump.bin')
    ap.add_argument('--bin', default=r'C:\BBLIT2\bin')
    ap.add_argument('--trab', default=os.path.join(AQUI, 'trabalho'))
    ap.add_argument('--receita', default=os.path.join(AQUI, 'receita.json'))
    ap.add_argument('--onnx', default=os.path.join(AQUI, 'modelos'))
    ap.add_argument('--so', default='')
    a = ap.parse_args(argv)
    rec = carregar(a.receita)
    so = [x for x in a.so.split(',') if x] or None
    if a.comando == 'extrair':
        os.makedirs(a.trab, exist_ok=True)
        r = extrair(a.dump, a.bin, a.trab, rec); salvar(rec, a.receita); print(r)
    elif a.comando == 'folhas':
        import folhas
        print(folhas.folhas(a.trab, rec, os.path.join(a.trab, 'folhas')))
    elif a.comando == 'pagina':
        import pagina
        from gerador import GeradorReal
        pagina.rodar(a.trab, a.receita, a.bin, GeradorReal(a.onnx))
    else:
        from gerador import GeradorReal
        ger = GeradorReal(a.onnx)
        if a.comando == 'gerar':
            r = gerar(a.trab, rec, ger, so)
        else:
            r = aplicar(a.trab, rec, ger, a.bin)
        salvar(rec, a.receita); print(r)


if __name__ == '__main__':
    main()
