import io, os, tempfile, unittest
from contextlib import redirect_stdout
from unittest import mock
import verificar_disco
from verificar_disco import blocos_zerados, verificar, main

S = 0x800

def arquivo(pasta, nome, dados):
    os.makedirs(os.path.dirname(os.path.join(pasta, nome)), exist_ok=True)
    with open(os.path.join(pasta, nome), 'wb') as f:
        f.write(dados)

class Testes(unittest.TestCase):
    def test_arquivo_inteiro_nao_tem_trecho(self):
        dados = bytes((i * 7 + 1) % 251 + 1 for i in range(40 * S))
        self.assertEqual(blocos_zerados(dados), [])

    def test_poucos_setores_zerados_sao_normais(self):
        # as fases inteiras têm alguns setores zerados de verdade, soltos
        dados = bytearray(b'\x11' * (40 * S))
        dados[4 * S:6 * S] = bytes(2 * S)
        self.assertEqual(blocos_zerados(dados), [])

    def test_trecho_de_8_setores_zerados_e_dano(self):
        dados = bytearray(b'\x11' * (40 * S))
        dados[10 * S:18 * S] = bytes(8 * S)
        dados[30 * S:39 * S] = bytes(9 * S)
        self.assertEqual(blocos_zerados(dados), [(10 * S, 18 * S), (30 * S, 39 * S)])

    def test_zeros_fora_do_alinhamento_de_setor_nao_contam(self):
        dados = bytearray(b'\x11' * (40 * S))
        dados[10 * S + 1:19 * S - 1] = bytes(9 * S - 2)   # só 7 setores inteiros ficam zerados
        self.assertEqual(blocos_zerados(dados), [])

    def test_verificar_lista_so_os_danificados(self):
        with tempfile.TemporaryDirectory() as d:
            bom = b'\x22' * (20 * S)
            ruim = bytearray(bom); ruim[2 * S:12 * S] = bytes(10 * S)
            arquivo(d, os.path.join('Datas', 'BZE', 'BOA.bze'), bom)
            arquivo(d, os.path.join('Datas', 'BZE', 'RUIM.bze'), bytes(ruim))
            arquivo(d, os.path.join('Datas', 'TRACK', 'track1.xa'), bom)
            r, n = verificar(d)
            self.assertEqual(n, 3)
            self.assertEqual([os.path.basename(c) for c, _, _ in r], ['RUIM.bze'])
            caminho, tamanho, trechos = r[0]
            self.assertEqual(tamanho, 20 * S)
            self.assertEqual(trechos, [(2 * S, 12 * S)])

    def test_silencio_nas_falas_nao_e_dano(self):
        # nas falas (.xa) um silêncio é tudo zero: um trecho curto no meio ou no fim é normal
        with tempfile.TemporaryDirectory() as d:
            fala = bytearray(b'\x33' * (100 * S)); fala[40 * S:48 * S] = bytes(8 * S)
            arquivo(d, os.path.join('Datas', 'SPEECH', '05', 'Speech27.xa'), bytes(fala))
            musica = bytearray(b'\x33' * (100 * S))
            for i in range(4):
                musica[(10 + 20 * i) * S:(18 + 20 * i) * S] = bytes(8 * S)
            arquivo(d, os.path.join('Datas', 'TRACK', 'track22.xa'), bytes(musica))
            self.assertEqual([os.path.basename(c) for c, _, _ in verificar(d)[0]], ['track22.xa'])

    def test_pasta_que_nao_existe_e_erro(self):
        # um caminho errado (no cmd, "C:\\Jogos\\" vira C:\\Jogos") não pode dizer que está tudo bem
        out = io.StringIO()
        with redirect_stdout(out):
            self.assertEqual(main(['x', '/nao/existe/mesmo']), 2)
        self.assertIn('não é uma pasta', out.getvalue())

    def test_pasta_sem_arquivos_do_jogo_e_erro(self):
        with tempfile.TemporaryDirectory() as d, redirect_stdout(io.StringIO()) as out:
            self.assertEqual(main(['x', d]), 2)
        self.assertIn('nenhum arquivo .bze ou .xa', out.getvalue())

    def test_arquivo_ilegivel_aparece_como_danificado(self):
        # num CD riscado de verdade a leitura dá erro em vez de zeros
        with tempfile.TemporaryDirectory() as d:
            arquivo(d, os.path.join('Datas', 'BZE', 'BOA.bze'), b'\x22' * (20 * S))
            arquivo(d, os.path.join('Datas', 'BZE', 'RISCADA.bze'), b'\x22' * (20 * S))
            real = open
            def falso(caminho, *a, **k):
                if str(caminho).endswith('RISCADA.bze'):
                    raise OSError(23, 'Erro de dados (verificação cíclica de redundância)')
                return real(caminho, *a, **k)
            with mock.patch('builtins.open', falso):
                r, n = verificar(d)
            self.assertEqual(n, 2)
            self.assertEqual([(os.path.basename(c), t) for c, _, t in r], [('RISCADA.bze', None)])

    def test_resumo_mostra_trecho_pequeno(self):
        with tempfile.TemporaryDirectory() as d:
            grande = bytearray(b'\x22' * (1000 * S)); grande[10 * S:18 * S] = bytes(8 * S)
            arquivo(d, os.path.join('Datas', 'BZE', 'GRANDE.bze'), bytes(grande))
            with redirect_stdout(io.StringIO()) as out:
                self.assertEqual(main(['x', d]), 1)
        self.assertIn('menos de 1% zerado, 1 trecho)', out.getvalue())

if __name__ == '__main__':
    unittest.main()
