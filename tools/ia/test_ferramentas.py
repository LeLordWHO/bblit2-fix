"""ferramentas da pasta C:\\IA: o ampliador e o redesenho, com modelos falsos (os reais só existem no PC do Night)"""
import os, sys
import numpy as np
import pytest
from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'ferramentas'))
import ampliar, redesenhar


class SessaoFalsa:
    """faz o papel do anime6b.onnx: 4x por repetição de pixel, mesma entrada e saída (1, 3, h, w) em 0..1"""
    def __init__(self):
        self.blocos = 0

    def run(self, _, entrada):
        self.blocos += 1
        x = entrada['input']
        return [np.repeat(np.repeat(x, 4, axis=2), 4, axis=3)]


def _img(w, h, alfa=None, semente=0):
    a = np.random.default_rng(semente).integers(0, 256, (h, w, 3), dtype=np.uint8)
    if alfa is None:
        return Image.fromarray(a, 'RGB')
    return Image.fromarray(np.dstack([a, np.full((h, w), alfa, np.uint8)]), 'RGBA')


def test_saida_do_ampliador_fica_ao_lado():
    assert ampliar.saida(os.path.join('pasta', 'pedra.jpg')) == os.path.join('pasta', 'pedra_4x.png')


def test_amplia_4x_sem_transparencia():
    im = _img(10, 7)
    r = ampliar.ampliar_imagem(SessaoFalsa(), im)
    assert r.mode == 'RGB' and r.size == (40, 28)
    assert np.array_equal(np.asarray(r), np.repeat(np.repeat(np.asarray(im), 4, 0), 4, 1))


def test_transparencia_ampliada_a_parte():
    a = np.asarray(_img(8, 8, alfa=255)).copy()
    a[:4, :, 3] = 0
    r = np.asarray(ampliar.ampliar_imagem(SessaoFalsa(), Image.fromarray(a, 'RGBA')))
    assert r.shape == (32, 32, 4)
    assert (r[:16, :, 3] == 0).all() and (r[16:, :, 3] == 255).all()


def test_blocos_montam_a_imagem_inteira():
    im = _img(50, 37)
    s = SessaoFalsa()
    r = ampliar.ampliar_imagem(s, im, bloco=16, margem=4)
    assert s.blocos == 4 * 3
    assert np.array_equal(np.asarray(r), np.repeat(np.repeat(np.asarray(im), 4, 0), 4, 1))


def test_um_arquivo_ruim_nao_para_os_outros(tmp_path, capsys):
    bom = tmp_path / 'bom.png'; _img(6, 6).save(bom)
    codigo = ampliar.main([str(tmp_path / 'nao_existe.png'), str(bom)], sessao=SessaoFalsa())
    assert codigo == 1
    assert Image.open(tmp_path / 'bom_4x.png').size == (24, 24)
    assert 'nao_existe.png' in capsys.readouterr().out


def test_sem_arquivos_mostra_o_uso(capsys):
    assert ampliar.main([], sessao=SessaoFalsa()) == 2
    assert 'Uso' in capsys.readouterr().out


def test_acha_o_ampliador_da_placa():
    """na pasta C:\\IA o esrgan_torch.py fica ao lado; no repositório, em tools/hd_menu"""
    m = ampliar._modulo_gpu()
    assert m is not None and callable(m.sessao_gpu)


def test_abrir_sessao_prefere_a_placa(tmp_path, monkeypatch, capsys):
    class Placa:
        nome = 'placa de vídeo (teste)'

    pedidos = []
    monkeypatch.setenv('IA_AMPLIADORES', str(tmp_path))
    monkeypatch.setattr(ampliar, '_sessao_gpu', lambda pasta: pedidos.append(pasta) or Placa())
    assert isinstance(ampliar.abrir_sessao(), Placa)
    assert pedidos == [str(tmp_path)]
    assert 'placa de vídeo (teste)' in capsys.readouterr().out


def test_abrir_sessao_sem_placa_usa_o_processador(tmp_path, monkeypatch, capsys):
    onnx = pytest.importorskip('onnx')
    pytest.importorskip('onnxruntime')
    from onnx import helper, TensorProto
    g = helper.make_graph([helper.make_node('Identity', ['input'], ['output'])], 'id',
                          [helper.make_tensor_value_info('input', TensorProto.FLOAT, [1, 3, None, None])],
                          [helper.make_tensor_value_info('output', TensorProto.FLOAT, [1, 3, None, None])])
    m = helper.make_model(g, opset_imports=[helper.make_opsetid('', 13)])
    m.ir_version = 8
    onnx.save(m, str(tmp_path / 'anime6b.onnx'))
    monkeypatch.setenv('IA_AMPLIADORES', str(tmp_path))
    monkeypatch.setattr(ampliar, '_sessao_gpu', lambda pasta: None)
    s = ampliar.abrir_sessao()
    assert s.get_providers() == ['CPUExecutionProvider']
    assert 'processador' in capsys.readouterr().out


class _Placa:
    nome = 'placa de vídeo (teste)'

    def __init__(self, saida=None, erro=None):
        self.saida, self.erro = saida, erro

    def run(self, _, entrada):
        if self.erro:
            raise self.erro
        x = entrada['input']
        return [self.saida if self.saida is not None else np.repeat(np.repeat(x, 4, axis=2), 4, axis=3)]


class _Modulo:
    """faz o papel do esrgan_torch para o testar.py"""
    PTH = 'modelo.pth'

    def __init__(self, cuda=True, sessao=None):
        self.cuda, self.sessao = cuda, sessao

    def cuda_ok(self):
        return self.cuda

    def sessao_gpu(self, pasta, baixar=False):
        return self.sessao


def _com_pth(tmp_path):
    (tmp_path / _Modulo.PTH).write_bytes(b'x')
    return str(tmp_path)


def test_testar_ampliador_na_placa_igual_ao_processador(tmp_path):
    import testar
    ok, txt = testar.ampliador_na_placa(_com_pth(tmp_path), modulo=_Modulo(sessao=_Placa()), abrir_cpu=_Placa)
    assert ok and 'placa de vídeo (teste)' in txt and 'igual ao processador' in txt


def test_testar_ampliador_diferente_do_processador_falha(tmp_path):
    import testar
    cpu = lambda: _Placa(saida=np.ones((1, 3, 96, 96), np.float32))
    ok, txt = testar.ampliador_na_placa(_com_pth(tmp_path), modulo=_Modulo(sessao=_Placa()), abrir_cpu=cpu)
    assert not ok and 'diferente' in txt


def test_testar_ampliador_explica_o_motivo(tmp_path):
    import testar
    ok, txt = testar.ampliador_na_placa(str(tmp_path), modulo=None, abrir_cpu=_Placa, achar=lambda: None)
    assert not ok and 'esrgan_torch.py' in txt
    ok, txt = testar.ampliador_na_placa(_com_pth(tmp_path), modulo=_Modulo(cuda=False), abrir_cpu=_Placa)
    assert not ok and 'CUDA' in txt
    ok, txt = testar.ampliador_na_placa(str(tmp_path / 'vazia'), modulo=_Modulo(), abrir_cpu=_Placa)
    assert not ok and 'montar_ia.bat' in txt and 'modelo.pth' in txt
    ok, txt = testar.ampliador_na_placa(_com_pth(tmp_path), modulo=_Modulo(sessao=None), abrir_cpu=_Placa)
    assert not ok and 'mensagem acima' in txt


def test_testar_ampliador_que_falha_ou_erra_o_tamanho(tmp_path):
    import testar
    p = _com_pth(tmp_path)
    m = _Modulo(sessao=_Placa(erro=RuntimeError('sem memória')))
    assert not testar.ampliador_na_placa(p, modulo=m, abrir_cpu=_Placa)[0]
    m = _Modulo(sessao=_Placa(saida=np.zeros((1, 3, 8, 8), np.float32)))
    assert not testar.ampliador_na_placa(p, modulo=m, abrir_cpu=_Placa)[0]


def test_sessao_gpu_sem_o_modulo(monkeypatch):
    monkeypatch.setattr(ampliar, '_modulo_gpu', lambda: None)
    assert ampliar._sessao_gpu('pasta') is None


def test_sessao_gpu_vem_com_o_processador_de_reserva(tmp_path, monkeypatch, capsys):
    m = ampliar._modulo_gpu()
    monkeypatch.setattr(m, 'sessao_gpu', lambda pasta: _Placa(erro=RuntimeError('CUDA out of memory')))
    monkeypatch.setattr(ampliar, '_abrir_cpu', lambda pasta: SessaoFalsa())
    s = ampliar._sessao_gpu(str(tmp_path))
    r = ampliar.ampliar_imagem(s, _img(6, 6))
    assert r.size == (24, 24) and s.nome == 'processador'
    assert 'CUDA out of memory' in capsys.readouterr().out


class PipeFalso:
    def __init__(self):
        self.chamadas = []

    def __call__(self, **k):
        self.chamadas.append(k)

        class R:
            images = [Image.new('RGB', (k['width'], k['height']), (10, 20, 30))]
        return R()


class Semente:
    def __init__(self, s):
        self.semente = s


def test_tamanho_do_redesenho():
    assert redesenhar.tamanho(32, 32) == (1024, 1024)
    assert redesenhar.tamanho(64, 32) == (1024, 512)
    assert redesenhar.tamanho(100, 30) == (1024, 304)
    assert redesenhar.tamanho(30, 100) == (304, 1024)
    assert redesenhar.tamanho(1000, 5) == (1024, 16)


def test_saida_do_redesenho_tem_a_semente():
    assert redesenhar.saida(os.path.join('p', 'casa.png'), 77) == os.path.join('p', 'casa_klein_77.png')


def test_redesenha_com_os_ajustes_do_remaster(tmp_path):
    p = tmp_path / 'casa.png'; _img(64, 32).save(p)
    pipe = PipeFalso()
    assert redesenhar.main([str(p), 'a small house', '7'], pipe=pipe, gerador=Semente) == 0
    k = pipe.chamadas[0]
    assert k['prompt'] == 'a small house' and (k['width'], k['height']) == (1024, 512)
    assert k['guidance_scale'] == 1.0 and k['num_inference_steps'] == 4
    assert k['image'].size == (1024, 512) and k['image'].mode == 'RGB'
    assert k['generator'].semente == 7
    assert Image.open(tmp_path / 'casa_klein_7.png').size == (1024, 512)


def test_sem_semente_sorteia_e_mostra(tmp_path, capsys):
    p = tmp_path / 'casa.png'; _img(16, 16).save(p)
    assert redesenhar.main([str(p), 'a house'], pipe=PipeFalso(), gerador=Semente) == 0
    out = capsys.readouterr().out
    feitos = [f for f in os.listdir(tmp_path) if f.startswith('casa_klein_')]
    assert len(feitos) == 1
    assert feitos[0][len('casa_klein_'):-4] in out


def test_redesenho_sem_descricao_mostra_o_uso(capsys):
    assert redesenhar.main(['so_imagem.png'], pipe=PipeFalso(), gerador=Semente) == 2
    assert 'Uso' in capsys.readouterr().out
