import os, tempfile, unittest
from verificar_disco import blocos_zerados, verificar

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
            r = verificar(d)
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
            self.assertEqual([os.path.basename(c) for c, _, _ in verificar(d)], ['track22.xa'])

if __name__ == '__main__':
    unittest.main()
