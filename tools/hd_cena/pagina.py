"""Página de escolha do B4: servidor só em 127.0.0.1 no PC do Night; cada escolha grava a receita e o BMP na hora."""
import json, os, re, threading, webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

from cena import ARQ, gerar, gravar_escolha
from receita import ESCOLHAS, carregar, salvar

AQUI = os.path.dirname(os.path.abspath(__file__))
_H = re.compile(r'^[0-9a-f]{16}$')
_IMG = re.compile(r'^[a-z0-9_]+\.png$')


class Conflito(Exception):
    pass


class Falha(Exception):
    pass


class Servidor(ThreadingHTTPServer):
    allow_reuse_address = False                        # no Windows, duas páginas na mesma porta gravariam por cima


class Estado:
    def __init__(self, trab, receita_path, bin_dir, ger):
        self.trab, self.rp, self.bin, self.ger = str(trab), str(receita_path), str(bin_dir), ger
        self.rec, self._mt = None, None
        self.lock = threading.Lock()
        self.hist = []                                 # [{assinatura: (escolha, semente) de antes}], da sessão
        self.recarregar()

    def _mtime(self):
        return os.stat(self.rp).st_mtime_ns if os.path.exists(self.rp) else None

    def recarregar(self):
        """a receita pode ter mudado por fora (extrair, descrições): relê antes de cada pedido"""
        mt = self._mtime()
        if self.rec is None or mt != self._mt:
            self.rec, self._mt = carregar(self.rp), mt

    def _salvar(self):
        salvar(self.rec, self.rp)
        self._mt = self._mtime()

    def _bmp(self, k):
        return os.path.join(self.bin, 'hd', 'cena', k + '.bmp')

    def _voltar(self, antes):
        """põe escolha e semente de volta e regrava (ou apaga) os BMPs"""
        for k, (esc, sem) in antes.items():
            e = self.t(k); e['escolha'], e['semente'] = esc, sem
            if esc is None:
                if os.path.exists(self._bmp(k)):
                    os.remove(self._bmp(k))
            else:
                gravar_escolha(self.bin, self.trab, self.rec, k)

    def t(self, h):
        return self.rec['texturas'][h]                 # KeyError -> 404

    def grupo_de(self, h):
        g = self.t(h).get('grupo')
        if g and g.get('tipo') == 'animada':
            return [k for k, e in self.rec['texturas'].items() if e.get('grupo') == g]
        return [h]

    def candidatas(self, h):
        self.t(h)
        d = os.path.join(self.trab, h)
        return sorted(n for n in os.listdir(d) if _IMG.match(n)) if os.path.isdir(d) else []

    def _existe(self, h, escolha):
        if escolha == 'original':
            return True
        return os.path.exists(os.path.join(self.trab, h, ARQ[escolha].format(s=self.t(h)['semente'])))

    def escolher(self, h, escolha):
        if escolha not in ESCOLHAS:
            raise ValueError(escolha)
        hs = self.grupo_de(h)
        falta = [k for k in hs if not self._existe(k, escolha)]
        if falta:
            raise Conflito(f'sem a candidata {escolha} em {falta}')
        antes = {k: (self.t(k)['escolha'], self.t(k)['semente']) for k in hs}
        try:
            for k in hs:
                self.t(k)['escolha'] = escolha
                gravar_escolha(self.bin, self.trab, self.rec, k)
        except Exception as ex:
            for k, (esc, sem) in antes.items():         # nada da escolha que falhou fica na receita
                self.t(k)['escolha'], self.t(k)['semente'] = esc, sem
            try:
                self._voltar(antes)
            except Exception:                            # noqa: BLE001
                pass
            raise Falha(f'não consegui gravar o BMP: {ex}')
        self.hist.append(antes)
        self._salvar()

    def desfazer(self):
        if not self.hist:
            raise Conflito('nada para desfazer')
        self._voltar(self.hist.pop())
        self._salvar()

    def refazer(self, h, semente=None, descricao=None, cores=None):
        hs = self.grupo_de(h)
        nova = int(semente) if semente is not None else self.t(h)['semente'] + 1
        if nova < 0:
            raise ValueError('semente negativa')
        antes = {k: (self.t(k)['escolha'], self.t(k)['semente']) for k in hs}
        if any(esc in ('klein', 'klein_cor') for esc, _ in antes.values()):
            self.hist.append(antes)                      # a klein escolhida era a da semente velha: a escolha volta a
            for k in hs:                                 # ficar vazia e o BMP sai (Z desfaz)
                if self.t(k)['escolha'] in ('klein', 'klein_cor'):
                    self.t(k)['escolha'] = None
                    if os.path.exists(self._bmp(k)):
                        os.remove(self._bmp(k))
        for k in hs:
            e = self.t(k); e['semente'] = nova
            if descricao is not None:
                e['descricao'] = str(descricao).strip()
            if cores is not None:
                e['cores'] = bool(cores)
        self._salvar()
        r = gerar(self.trab, self.rec, self.ger, so=hs)
        if r.get('erro'):
            raise Falha('; '.join(r.get('mensagens', [])))
        return r

    def agrupar(self, h, outro, tipo):
        if tipo not in ('vizinhas', 'animada'):
            raise ValueError(tipo)
        g = self.t(h).get('grupo') or {'tipo': tipo, 'id': f'{tipo}_{h[:8]}'}
        for k in (h, outro):
            e = self.t(k); e['grupo'] = g
            if e['escolha'] is None and self._existe(k, 'fiel'):
                e['escolha'] = 'fiel'
                gravar_escolha(self.bin, self.trab, self.rec, k)
        self._salvar()

    def _medidas(self, h):
        p = os.path.join(self.trab, h, 'medidas.json')
        return json.load(open(p)) if os.path.exists(p) else {}

    def _aviso(self, h):
        m = self._medidas(h).get(str(self.t(h)['semente']))
        return bool(m and m['emenda_klein'] > m['emenda_fiel'])

    def lista(self, filtro='pendentes'):
        out = []
        for h, e in sorted(self.rec['texturas'].items()):
            if filtro == 'pendentes' and (e['escolha'] is not None or 'pular' in e['tipo']):
                continue
            if filtro == 'escolhidas' and e['escolha'] is None:
                continue
            if filtro == 'descritas' and (not e['descricao'] or e['escolha'] is not None or 'pular' in e['tipo']):
                continue
            if filtro.startswith('tipo:') and filtro[5:] not in e['tipo']:
                continue
            if filtro == 'aviso' and not self._aviso(h):
                continue
            out.append({'h': h, 'tam': e['tam'], 'tipo': e['tipo'], 'escolha': e['escolha']})
        return out

    def textura(self, h):
        p = os.path.join(self.trab, 'vizinhas.json')
        viz = [v for v in (json.load(open(p)) if os.path.exists(p) else []) if h in (v[0], v[1])]
        return {'h': h, 'entrada': self.t(h), 'candidatas': self.candidatas(h), 'medidas': self._medidas(h),
                'vizinhas': viz, 'grupo': self.grupo_de(h), 'aviso': self._aviso(h),
                'pendentes': len(self.lista('pendentes'))}


class Pedido(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def _json(self, code, obj=None):
        b = json.dumps(obj if obj is not None else {'ok': code == 200}, ensure_ascii=False).encode()
        self.send_response(code); self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)

    def _arquivo(self, path, tipo):
        b = open(path, 'rb').read()
        self.send_response(200); self.send_header('Content-Type', tipo); self.send_header('Content-Length', str(len(b)))
        self.send_header('Cache-Control', 'no-store'); self.end_headers(); self.wfile.write(b)

    def _host_ok(self):
        porta = self.server.server_address[1]
        return self.headers.get('Host', '') in ('127.0.0.1:%d' % porta, 'localhost:%d' % porta)

    def _rodar(self, f):
        est = self.server.estado
        try:
            with est.lock:
                est.recarregar()
                r = f(est)
            self._json(200, r)
        except KeyError:
            self._json(404)
        except Conflito as e:
            self._json(409, {'erro': str(e)})
        except (ValueError, TypeError) as e:
            self._json(400, {'erro': str(e)})
        except Exception as e:                           # noqa: BLE001 — erro da placa, disco: a página mostra
            self._json(500, {'erro': str(e)})

    def do_GET(self):
        if not self._host_ok():
            return self._json(403)
        u = urlparse(self.path); partes = [p for p in u.path.split('/') if p]
        if not partes:
            return self._arquivo(os.path.join(AQUI, 'pagina.html'), 'text/html; charset=utf-8')
        if partes == ['api', 'lista']:
            filtro = parse_qs(u.query).get('filtro', ['pendentes'])[0]
            return self._rodar(lambda e: e.lista(filtro))
        if len(partes) == 3 and partes[:2] == ['api', 'textura'] and _H.match(partes[2]):
            return self._rodar(lambda e: e.textura(partes[2]))
        if len(partes) == 3 and partes[0] == 'img' and _H.match(partes[1]) and _IMG.match(partes[2]):
            p = os.path.join(self.server.estado.trab, partes[1], partes[2])
            if os.path.isfile(p):
                return self._arquivo(p, 'image/png')
        self._json(404)

    def do_POST(self):
        if not self._host_ok():                          # só a própria página: outro site aberto no navegador não
            return self._json(403)                       # consegue mandar pedido (Host diferente ou corpo sem JSON)
        if not self.headers.get('Content-Type', '').startswith('application/json'):
            return self._json(415)
        try:
            n = int(self.headers.get('Content-Length') or 0)
            c = json.loads(self.rfile.read(n) or b'{}')
        except ValueError:
            return self._json(400)
        rotas = {
            '/api/escolher': lambda e: e.escolher(c['h'], c['escolha']),
            '/api/pular': lambda e: e.escolher(c['h'], 'original'),
            '/api/desfazer': lambda e: e.desfazer(),
            '/api/refazer': lambda e: e.refazer(c['h'], c.get('semente'), c.get('descricao'), c.get('cores')),
            '/api/grupo': lambda e: e.agrupar(c['h'], c['outro'], c['tipo']),
        }
        f = rotas.get(urlparse(self.path).path)
        if f is None:
            return self._json(404)
        self._rodar(f)


def criar_servidor(trab, receita_path, bin_dir, ger, porta=8765):
    srv = Servidor(('127.0.0.1', porta), Pedido)
    srv.estado = Estado(trab, receita_path, bin_dir, ger)
    return srv


def rodar(trab, receita_path, bin_dir, ger, porta=8765):
    srv = criar_servidor(trab, receita_path, bin_dir, ger, porta)
    url = 'http://127.0.0.1:%d/' % srv.server_address[1]
    print('página em', url, '(feche esta janela para parar)')
    webbrowser.open(url)
    srv.serve_forever()
