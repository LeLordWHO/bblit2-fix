"""Testes do cores.py: python3 -m unittest tools/hd_cena/test_cores.py"""
import os, struct, sys, tempfile, unittest
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cores


def registro(sig, w, h, pixels):
    return struct.pack('<8I', 0x31584554, w, h, 0x1908, 0x1401, 4, sig & 0xffffffff, sig >> 32) + \
        b''.join(struct.pack('<I', p) for p in pixels)


class TesteCores(unittest.TestCase):
    def test_hash_igual_ao_do_mod(self):
        # rgba_hash({0x01020304, 0xff00ff00}) do mod (hud_math.c), conferido com o C
        self.assertEqual(cores.rgba_hash(struct.pack('<2I', 0x01020304, 0xff00ff00)), 0x22fa91f0d453fc2b)

    def test_primeira_de_cada_assinatura(self):
        d = registro(0xAA, 2, 1, [0x01020304, 0xff00ff00]) + registro(0xAA, 2, 1, [5, 6]) + \
            registro(0xBB, 1, 1, [7]) + registro(0xCC, 1, 1, [8])[:-2]           # a última cortada no fim
        c, variantes = cores.cores_do_dump(d, {0xAA, 0xCC})
        self.assertEqual(c, {0xAA: 0x22fa91f0d453fc2b})                          # 0xBB não tem BMP; 0xCC cortada
        self.assertEqual(variantes, {0xAA})

    def test_grava_cores_txt(self):
        with tempfile.TemporaryDirectory() as tmp:
            dump = os.path.join(tmp, 'texdump.bin')
            open(dump, 'wb').write(registro(0x0046662713ca5455, 2, 1, [0x01020304, 0xff00ff00]))
            pasta = os.path.join(tmp, 'cena'); os.mkdir(pasta)
            open(os.path.join(pasta, '0046662713ca5455.bmp'), 'wb').write(b'x')
            open(os.path.join(pasta, 'leia.txt'), 'w').write('x')
            n, sem, var = cores.gravar(dump, pasta)
            self.assertEqual((n, sem, var), (1, 0, 0))
            linhas = open(os.path.join(pasta, 'cores.txt')).read().splitlines()
            self.assertIn('0046662713ca5455 22fa91f0d453fc2b', linhas)


if __name__ == '__main__':
    unittest.main()
